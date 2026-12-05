#include "src/leeds/leeds_world_placement_identity.h"
#include "src/storyland/storyland_texture_identity.h"
#include "src/graphics/storyland_native_graphics.h"
#include "src/leeds/leeds_archive.h"
#include "src/leeds/leeds_half_float.h"
#include "src/re/reVCS/modloader/Modloader.h"
#include "src/re/reLCS2/core/DynamicPlacement.h"
#include "src/re/reLCS2/core/SectorSelection.h"
#include "src/storyland/storyland_area_names.h"
#include "src/storyland/storyland_vcs_sector_selection.h"
#include "src/storyland/storyland_atomic_io.h"
#include "src/validation/storyland_dma_validator.h"
#include "src/leeds/leeds_model.h"
#include "src/leeds/leeds_anim.h"
#include "src/leeds/leeds_psp_texture.h"
#include "src/leeds/leeds_texture.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cwctype>
#include <filesystem>
#include <cmath>
#include <cstring>
#include <limits>
#include <iterator>
#include <set>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>
#include <deque>

#include <zlib.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#endif

namespace {

static constexpr uint32_t TEX_IDENT  = 0x00746578; // "tex\0"
static constexpr uint32_t MDL_IDENT  = 0x006D646C; // "ldm\0" little endian bytes
static constexpr uint32_t WRLD_IDENT = 0x57524C44; // "DLRW"
static constexpr uint32_t AREA_IDENT = 0x41455241; // "AREA"
static constexpr uint32_t AERA_IDENT = 0x41524541; // "AERA" fallback for reversed/debug dumps
static constexpr uint32_t GTAG_IDENT = 0x47544147;
static constexpr uint64_t STORYLAND_MAX_ARCHIVE_FILE_BYTES = 2ull * 1024ull * 1024ull * 1024ull;
static constexpr size_t STORYLAND_MAX_LVZ_INFLATED_BYTES = 1024ull * 1024ull * 1024ull;

static std::string narrowForMessage(const std::wstring& text) {
    std::string out;
    out.reserve(text.size());
    for (wchar_t ch : text) {
        if (ch >= 32 && ch < 127) out.push_back(char(ch));
        else out.push_back('?');
    }
    return out;
}

#ifdef _WIN32
static std::string windowsErrorMessage(DWORD errorCode) {
    wchar_t* buffer = nullptr;
    DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
    DWORD length = FormatMessageW(
        flags,
        nullptr,
        errorCode,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buffer),
        0,
        nullptr
    );

    std::wstring wide;
    if (length != 0 && buffer != nullptr) {
        wide.assign(buffer, buffer + length);
        while (!wide.empty() && (wide.back() == L'\r' || wide.back() == L'\n' || wide.back() == L' ' || wide.back() == L'\t')) {
            wide.pop_back();
        }
    }

    if (buffer != nullptr) {
        LocalFree(buffer);
    }

    if (wide.empty()) {
        return "Windows error " + std::to_string(errorCode);
    }

    return narrowForMessage(wide) + " (GetLastError=" + std::to_string(errorCode) + ")";
}
#endif

static uint32_t readU32(const std::vector<uint8_t>& bytes, size_t offset) {
    if (offset + 4 > bytes.size()) return 0;
    return uint32_t(bytes[offset + 0]) |
           (uint32_t(bytes[offset + 1]) << 8) |
           (uint32_t(bytes[offset + 2]) << 16) |
           (uint32_t(bytes[offset + 3]) << 24);
}

static uint16_t readU16(const std::vector<uint8_t>& bytes, size_t offset) {
    if (offset + 2 > bytes.size()) return 0;
    return uint16_t(bytes[offset + 0]) |
           uint16_t(uint16_t(bytes[offset + 1]) << 8);
}

static void writeU32(std::vector<uint8_t>& bytes, size_t offset, uint32_t value) {
    if (offset + 4 > bytes.size()) return;
    bytes[offset + 0] = uint8_t(value & 0xFF);
    bytes[offset + 1] = uint8_t((value >> 8) & 0xFF);
    bytes[offset + 2] = uint8_t((value >> 16) & 0xFF);
    bytes[offset + 3] = uint8_t((value >> 24) & 0xFF);
}

static void writeU16(std::vector<uint8_t>& bytes, size_t offset, uint16_t value) {
    if (offset + 2 > bytes.size()) return;
    bytes[offset + 0] = uint8_t(value & 0xFF);
    bytes[offset + 1] = uint8_t((value >> 8) & 0xFF);
}

static void writeF32(std::vector<uint8_t>& bytes, size_t offset, float value) {
    if (offset + 4 > bytes.size()) return;
    uint32_t raw = 0u;
    std::memcpy(&raw, &value, sizeof(raw));
    writeU32(bytes, offset, raw);
}

static std::wstring lowerWide(const std::wstring& text) {
    std::wstring out = text;
    std::transform(out.begin(), out.end(), out.begin(), [](wchar_t c) { return wchar_t(std::towlower(c)); });
    return out;
}

static std::wstring getFileStemPart(const std::wstring& path) {
    size_t slash = path.find_last_of(L"\\/");
    size_t start = slash == std::wstring::npos ? 0 : slash + 1;
    size_t dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos || dot < start) dot = path.size();
    return path.substr(start, dot - start);
}

static std::wstring getExtensionLower(const std::wstring& path) {
    size_t dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos) return L"";
    return lowerWide(path.substr(dot));
}

static bool isAreaIdent(uint32_t ident) {
    return ident == AREA_IDENT || ident == AERA_IDENT;
}

static bool isWorldLikeIdent(uint32_t ident) {
    return ident == WRLD_IDENT || isAreaIdent(ident);
}

static const char* literalForIdent(uint32_t ident) {
    if (ident == WRLD_IDENT) return "DLRW";
    if (ident == AREA_IDENT) return "AREA";
    if (ident == AERA_IDENT) return "AERA";
    if (ident == MDL_IDENT) return "ldm";
    if (ident == TEX_IDENT) return "tex";
    if (ident == GTAG_IDENT) return "GTAG";
    return "????";
}

static std::string extensionForIdent(uint32_t ident) {
    if (ident == MDL_IDENT) return ".mdl";
    if (ident == TEX_IDENT) return ".xtx";
    if (ident == WRLD_IDENT) return ".wrld";
    if (isAreaIdent(ident)) return ".area";
    if (ident == GTAG_IDENT) return ".dtz";
    return ".bin";
}

static const char* labelForIdent(uint32_t ident) {
    if (ident == MDL_IDENT) return "mdl";
    if (ident == TEX_IDENT) return "texture";
    if (ident == WRLD_IDENT) return "world";
    if (isAreaIdent(ident)) return "area";
    if (ident == GTAG_IDENT) return "gtag";
    return "chunk";
}

static bool knownChunkIdent(uint32_t ident) {
    return ident == MDL_IDENT || ident == TEX_IDENT || ident == WRLD_IDENT || isAreaIdent(ident) || ident == GTAG_IDENT;
}


struct StorylandMasterResourceTableInfo {
    uint32_t tableOffset = 0;
    uint32_t count = 0;
    uint32_t stride = 12;
    uint32_t dataEnd = 0;
};

static uint32_t readWorldPointer(const std::vector<uint8_t>& bytes,size_t offset,bool wide) {
    if(offset>bytes.size()||bytes.size()-offset<(wide?8u:4u))return UINT32_MAX;
    if(wide&&readU32(bytes,offset+4u)!=0u)return UINT32_MAX;
    return readU32(bytes,offset);
}

static bool isLcs64WorldHeader(const std::vector<uint8_t>& bytes,uint32_t base=0) {
    if(uint64_t(base)+0x4D8u>bytes.size()||readU32(bytes,base)!=WRLD_IDENT)return false;
    const uint32_t table=readWorldPointer(bytes,size_t(base)+0x20u,true);
    const uint32_t count=readU32(bytes,size_t(base)+0x318u);
    if(table<0x4D8u||count==0u||count>65536u||uint64_t(base)+table+uint64_t(count)*24u>bytes.size())return false;
    uint32_t previous=0;
    for(uint32_t row=0;row<47u;++row) {
        const size_t at=size_t(base)+0x28u+size_t(row)*16u;
        const uint32_t pointer=readWorldPointer(bytes,at,true),start=readU32(bytes,at+8u);
        if(pointer<0x4D8u||start>40u||pointer<previous||(row>0u&&(pointer-previous)%0x20u!=0u)||
            uint64_t(base)+pointer+0x20u>bytes.size())return false;
        if(row<46u&&readU32(bytes,size_t(base)+pointer)!=WRLD_IDENT)return false;
        previous=pointer;
    }
    return true;
}

static bool locateMasterResourceTable(const std::vector<uint8_t>& bytes, StorylandMasterResourceTableInfo& outInfo) {
    outInfo = {};
    if (bytes.size() < 0x28u || readU32(bytes, 0u) != WRLD_IDENT) return false;
    uint32_t dataEnd = readU32(bytes, 0x0Cu);
    if (dataEnd < 0x28u || dataEnd > bytes.size()) dataEnd = uint32_t(bytes.size());
    const bool wide=isLcs64WorldHeader(bytes);
    const uint32_t table = readWorldPointer(bytes, 0x20u,wide);
    if (table < 0x40u || table >= dataEnd || (table & 3u) != 0u) return false;

    size_t directoryEnd = wide?0x28u:0x24u;
    uint32_t rowCount = 0u;
    uint32_t tableEnd = dataEnd;
    while (directoryEnd + (wide?16u:8u) <= dataEnd && rowCount < 256u) {
        if(wide&&rowCount==47u)break;
        const uint32_t header = readWorldPointer(bytes, directoryEnd,wide);
        if (header < 0x20u || uint64_t(header) + 0x20u > dataEnd || (header & 3u) != 0u) break;
        const uint32_t tag = readU32(bytes, header);
        if (tag != WRLD_IDENT && tag != TEX_IDENT && !isAreaIdent(tag)) break;
        if (header > table) tableEnd = std::min(tableEnd, header);
        ++rowCount;
        directoryEnd += wide?16u:8u;
    }
    const uint32_t declaredCount = readU32(bytes, directoryEnd);
    auto validTable = [&](uint32_t count, uint32_t stride) {
        if (count == 0u || count > 65536u ||
            uint64_t(table) + uint64_t(count) * stride > tableEnd) return false;
        const uint32_t samples = wide?count:std::min(count, 256u);
        uint32_t good = 0u;
        for (uint32_t index = 0; index < samples; ++index) {
            const size_t row = size_t(table) + size_t(index) * stride;
            const uint32_t pointer = readWorldPointer(bytes, row,wide);
            const bool pointerOk = (!wide||readU32(bytes,row+4u)==0u)&&
                (pointer == 0u || pointer == 0xFFFFFFFFu ||
                (pointer >= 0x40u && pointer < dataEnd && (pointer & 3u) == 0u));
            const bool idOk = wide?readU32(bytes,row+16u)<=1u:
                stride == 8u || readU32(bytes, row + 8u) == index || readU32(bytes, row + 8u) == 0xFFFFFFFFu;
            if (pointerOk && idOk) ++good;
        }
        return wide?good==samples:good * 5u >= samples * 4u;
    };
    uint32_t stride = wide?24u:rowCount == 47u ? 8u : 12u;
    uint32_t count = declaredCount;
    if (!validTable(count, stride)) {
        if (rowCount == 47u) return false;
        if (rowCount == 37u) {
            // LCS PSP has 36 camera rows and a sentinel, like VCS, but its
            // master resources are {pointer, runtime word} rather than indexed.
            if (!validTable(count, 8u)) return false;
            bool populated = false;
            for (uint32_t i = 0; i < count; ++i) {
                const size_t row = size_t(table) + size_t(i) * 8u;
                const uint32_t pointer = readU32(bytes, row);
                if (readU32(bytes, row + 4u) != 0u ||
                    (pointer != 0u && (pointer < 0x40u || pointer >= dataEnd || (pointer & 3u)))) return false;
                populated |= pointer != 0u;
            }
            if (!populated) return false;
        }
        if (validTable(count, 8u)) stride = 8u;
        else {
            // Older WRLD variants without a complete directory retain indexed 12-byte rows.
            count = readU32(bytes, 0x14Cu);
            if (!validTable(count, 12u)) return false;
            stride = 12u;
        }
    }
    outInfo.tableOffset = table;
    outInfo.count = count;
    outInfo.stride = stride;
    outInfo.dataEnd = dataEnd;
    return true;
}

static bool masterResourceRow(const std::vector<uint8_t>& bytes, uint32_t resourceId,
                              StorylandMasterResourceTableInfo& tableInfo,
                              size_t& rowOffset, uint32_t& pointer) {
    if (!locateMasterResourceTable(bytes, tableInfo) || resourceId >= tableInfo.count) return false;
    rowOffset = size_t(tableInfo.tableOffset) + size_t(resourceId) * size_t(tableInfo.stride);
    if (rowOffset + tableInfo.stride > tableInfo.dataEnd) return false;
    pointer = readWorldPointer(bytes, rowOffset,tableInfo.stride==24u);
    return true;
}

static size_t masterResourcePayloadEnd(const std::vector<uint8_t>& bytes,
                                       const StorylandMasterResourceTableInfo& tableInfo,
                                       uint32_t pointer) {
    size_t end = tableInfo.dataEnd;
    for (uint32_t i = 0; i < tableInfo.count; ++i) {
        const size_t row = size_t(tableInfo.tableOffset) + size_t(i) * size_t(tableInfo.stride);
        if (row + tableInfo.stride > tableInfo.dataEnd) break;
        const uint32_t candidate = readWorldPointer(bytes, row,tableInfo.stride==24u);
        if (candidate > pointer && candidate < end && candidate < tableInfo.dataEnd) end = candidate;
    }
    return end;
}

static bool appendPayloadToMasterResourceSlot(
    std::vector<uint8_t>& lvzBytes,
    uint32_t resourceId,
    const std::vector<uint8_t>& payload,
    uint32_t& outPayloadOffset,
    std::string& errorMessage,
    std::initializer_list<uint32_t> payloadRelativePointerFields = {}
) {
    outPayloadOffset = 0u;
    if (payload.empty()) {
        errorMessage = "Converted master Resource[] payload is empty.";
        return false;
    }

    StorylandMasterResourceTableInfo tableInfo;
    size_t rowOffset = 0u;
    uint32_t oldPointer = 0u;
    if (!masterResourceRow(lvzBytes, resourceId, tableInfo, rowOffset, oldPointer)) {
        errorMessage = "The master WRLD Resource[] table is missing or the requested resource id is outside it.";
        return false;
    }
    if(tableInfo.stride==24u) {
        errorMessage="You can open and view 64-bit LCS world archives. Editing them is not supported yet.";
        return false;
    }

    const uint32_t relocationOffset = readU32(lvzBytes, 0x0Cu);
    const uint32_t relocationOffset2 = readU32(lvzBytes, 0x10u);
    const uint32_t relocationCount = readU32(lvzBytes, 0x14u);
    if (relocationOffset != relocationOffset2 || relocationOffset != tableInfo.dataEnd ||
        uint64_t(relocationOffset) + uint64_t(relocationCount) * 4ull != lvzBytes.size()) {
        errorMessage = "The LVZ relocation table is not in the retail end-of-file layout required for safe Resource[] insertion.";
        return false;
    }

    std::vector<uint32_t> relocations;
    relocations.reserve(size_t(relocationCount) + 1u);
    for (uint32_t i = 0; i < relocationCount; ++i) {
        relocations.push_back(readU32(lvzBytes, size_t(relocationOffset) + size_t(i) * 4u));
    }

    std::vector<uint8_t> data(lvzBytes.begin(), lvzBytes.begin() + relocationOffset);
    while ((data.size() & 0x0Fu) != 0u) data.push_back(0u);
    if (data.size() > 0xFFFFFFFFull || payload.size() > 0xFFFFFFFFull - data.size()) {
        errorMessage = "The converted Resource[] payload would exceed the 32-bit LVZ address space.";
        return false;
    }

    const uint32_t payloadOffset = uint32_t(data.size());
    data.insert(data.end(), payload.begin(), payload.end());
    while ((data.size() & 3u) != 0u) data.push_back(0u);

    // Resource[] rows are {pointer, unknown/flags, resource id}.  Empty retail
    // rows are {0, 0, 0xFFFFFFFF}; activation only changes the pointer/id.
    writeU32(data, rowOffset + 0u, payloadOffset);
    writeU32(data, rowOffset + 4u, 0u);
    if (tableInfo.stride == 12u) writeU32(data, rowOffset + 8u, resourceId);

    const uint32_t pointerFieldOffset = uint32_t(rowOffset);
    if (std::find(relocations.begin(), relocations.end(), pointerFieldOffset) == relocations.end()) {
        relocations.push_back(pointerFieldOffset);
    }

    // Some master Resource[] payloads contain internal pointer fields.  The
    // caller supplies their offsets relative to the newly appended payload.
    // Convert the payload-local value into the decompressed-LVZ absolute
    // address used by Leeds and add the pointer field itself to the relocation
    // table.  Plain model payloads pass no extra pointer fields.
    for (uint32_t relativeField : payloadRelativePointerFields) {
        const uint64_t field64 = uint64_t(payloadOffset) + uint64_t(relativeField);
        if (field64 + 4ull > uint64_t(data.size())) {
            errorMessage = "A Resource[] internal pointer field lies outside the appended payload.";
            return false;
        }
        const size_t field = size_t(field64);
        const uint32_t relativeTarget = readU32(data, field);
        if (relativeTarget != 0u && relativeTarget != 0xFFFFFFFFu) {
            if (uint64_t(payloadOffset) + uint64_t(relativeTarget) > 0xFFFFFFFFull) {
                errorMessage = "A Resource[] internal pointer target exceeds the 32-bit LVZ address space.";
                return false;
            }
            writeU32(data, field, payloadOffset + relativeTarget);
        }
        const uint32_t relocationField = uint32_t(field);
        if (std::find(relocations.begin(), relocations.end(), relocationField) == relocations.end()) {
            relocations.push_back(relocationField);
        }
    }

    std::sort(relocations.begin(), relocations.end());
    relocations.erase(std::unique(relocations.begin(), relocations.end()), relocations.end());

    const uint32_t newRelocationOffset = uint32_t(data.size());
    for (uint32_t relocation : relocations) {
        data.push_back(uint8_t(relocation & 0xFFu));
        data.push_back(uint8_t((relocation >> 8) & 0xFFu));
        data.push_back(uint8_t((relocation >> 16) & 0xFFu));
        data.push_back(uint8_t((relocation >> 24) & 0xFFu));
    }

    if (data.size() > 0xFFFFFFFFull) {
        errorMessage = "The rebuilt LVZ exceeds the 32-bit file-size field.";
        return false;
    }

    writeU32(data, 0x08u, uint32_t(data.size()));
    writeU32(data, 0x0Cu, newRelocationOffset);
    writeU32(data, 0x10u, newRelocationOffset);
    writeU32(data, 0x14u, uint32_t(relocations.size()));

    lvzBytes.swap(data);
    outPayloadOffset = payloadOffset;
    return true;
}

static bool mobileLcsRwChunkHeaderValid(const std::vector<uint8_t>& bytes, size_t offset, size_t limit,
                                        uint32_t expectedType = 0xFFFFFFFFu) {
    if (offset + 12u > limit || limit > bytes.size()) return false;
    uint32_t type = readU32(bytes, offset + 0u);
    uint32_t size = readU32(bytes, offset + 4u);
    uint32_t version = readU32(bytes, offset + 8u);
    if (expectedType != 0xFFFFFFFFu && type != expectedType) return false;
    if (version != 0x00000310u && version != 0x1003FFFFu) return false;
    if (size > limit - offset - 12u) return false;
    return true;
}

static bool mobileLcsRawClumpAt(const std::vector<uint8_t>& bytes, size_t offset, size_t& outSize) {
    outSize = 0;
    if (!mobileLcsRwChunkHeaderValid(bytes, offset, bytes.size(), 0x10u)) return false;
    uint32_t payloadSize = readU32(bytes, offset + 4u);
    size_t clumpEnd = offset + 12u + size_t(payloadSize);
    if (payloadSize < 32u || clumpEnd > bytes.size()) return false;

    size_t child = offset + 12u;
    if (!mobileLcsRwChunkHeaderValid(bytes, child, clumpEnd, 0x01u)) return false;
    uint32_t structSize = readU32(bytes, child + 4u);
    if (structSize != 4u && structSize != 12u) return false;
    child += 12u + size_t(structSize);
    if (!mobileLcsRwChunkHeaderValid(bytes, child, clumpEnd, 0x0Eu)) return false;

    outSize = 12u + size_t(payloadSize);
    return true;
}

static std::string mobileLcsSanitizeEntryStem(std::string value) {
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '.')) value.pop_back();
    for (char& ch : value) {
        unsigned char byte = static_cast<unsigned char>(ch);
        if (!(std::isalnum(byte) || ch == '_' || ch == '-')) ch = '_';
    }
    while (!value.empty() && value.front() == '_') value.erase(value.begin());
    if (value.size() > 80u) value.resize(80u);
    return value;
}

static std::string mobileLcsFrameNameFromClump(const std::vector<uint8_t>& bytes, size_t offset, size_t size) {
    const uint32_t frameNamePlugin = 0x0253F2FEu;
    size_t end = std::min(bytes.size(), offset + size);
    std::string first;
    std::string preferred;
    for (size_t probe = offset + 12u; probe + 12u <= end; ++probe) {
        if (readU32(bytes, probe) != frameNamePlugin) continue;
        uint32_t payloadSize = readU32(bytes, probe + 4u);
        uint32_t version = readU32(bytes, probe + 8u);
        if (version != 0x00000310u || payloadSize == 0u || payloadSize > 128u || probe + 12u + payloadSize > end) continue;
        std::string name;
        for (size_t i = 0; i < payloadSize; ++i) {
            unsigned char ch = bytes[probe + 12u + i];
            if (ch == 0) break;
            if (ch < 32 || ch >= 127) { name.clear(); break; }
            name.push_back(char(ch));
        }
        name = mobileLcsSanitizeEntryStem(name);
        if (name.empty()) continue;
        if (first.empty()) first = name;
        std::string lower = name;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (lower != "root" && lower != "scene_root" && lower.find("dummy") == std::string::npos) {
            preferred = name;
            break;
        }
    }
    return preferred.empty() ? first : preferred;
}

static bool mobileLcsRwStringChunk(
    const std::vector<uint8_t>& bytes,
    size_t offset,
    size_t limit,
    std::string& textOut,
    size_t& nextOffsetOut
) {
    textOut.clear();
    nextOffsetOut = offset;
    if (!mobileLcsRwChunkHeaderValid(bytes, offset, limit, 0x02u)) return false;

    uint32_t payloadSize = readU32(bytes, offset + 4u);
    if (payloadSize > 1024u) return false;
    size_t payloadOffset = offset + 12u;
    size_t payloadEnd = payloadOffset + size_t(payloadSize);
    for (size_t cursor = payloadOffset; cursor < payloadEnd; ++cursor) {
        unsigned char ch = bytes[cursor];
        if (ch == 0u) break;
        if (ch < 32u || ch >= 127u) {
            textOut.clear();
            return false;
        }
        textOut.push_back(char(ch));
    }

    nextOffsetOut = payloadEnd;
    return true;
}

static bool mobileLcsRawTextureDictionaryAt(
    const std::vector<uint8_t>& bytes,
    size_t offset,
    size_t& outSize,
    std::vector<std::string>& textureNamesOut
) {
    outSize = 0u;
    textureNamesOut.clear();
    if (offset + 12u > bytes.size()) return false;
    if (!mobileLcsRwChunkHeaderValid(bytes, offset, bytes.size(), 0x16u)) return false;

    size_t limit = std::min(bytes.size(), offset + size_t(0x04000000u));
    size_t cursor = offset + 12u;
    if (!mobileLcsRwChunkHeaderValid(bytes, cursor, limit, 0x01u)) return false;
    uint32_t dictionaryStructSize = readU32(bytes, cursor + 4u);
    if (dictionaryStructSize < 4u || dictionaryStructSize > 32u) return false;
    uint32_t textureCount = readU16(bytes, cursor + 12u);
    if (textureCount > 4096u) return false;
    cursor += 12u + size_t(dictionaryStructSize);

    textureNamesOut.reserve(textureCount);
    for (uint32_t textureIndex = 0u; textureIndex < textureCount; ++textureIndex) {
        if (cursor + 12u > limit) return false;
        if (!mobileLcsRwChunkHeaderValid(bytes, cursor, limit, 0x15u)) return false;

        size_t child = cursor + 12u;
        if (!mobileLcsRwChunkHeaderValid(bytes, child, limit, 0x01u)) return false;
        uint32_t platformStructSize = readU32(bytes, child + 4u);
        if (platformStructSize < 8u || platformStructSize > 64u) return false;
        if (child + 12u + 4u > limit) return false;
        const uint32_t platform = readU32(bytes, child + 12u);
        if (platform != 0x00505350u && platform != 0x00325350u) return false;
        child += 12u + size_t(platformStructSize);

        std::string textureName;
        size_t nextChild = child;
        if (!mobileLcsRwStringChunk(bytes, child, limit, textureName, nextChild)) return false;
        child = nextChild;

        std::string maskName;
        if (!mobileLcsRwStringChunk(bytes, child, limit, maskName, nextChild)) return false;
        child = nextChild;

        if (!mobileLcsRwChunkHeaderValid(bytes, child, limit, 0x01u)) return false;
        size_t rasterChild = child + 12u;
        if (!mobileLcsRwChunkHeaderValid(bytes, rasterChild, limit, 0x01u)) return false;
        if (readU32(bytes, rasterChild + 4u) < 20u) return false;
        rasterChild += 12u + size_t(readU32(bytes, rasterChild + 4u));
        if (!mobileLcsRwChunkHeaderValid(bytes, rasterChild, limit, 0x01u)) return false;
        const size_t rasterContainerEnd = rasterChild + 12u + size_t(readU32(bytes, rasterChild + 4u));

        textureName = mobileLcsSanitizeEntryStem(textureName);
        if (textureName.empty()) {
            char fallback[48] = {};
            std::snprintf(fallback, sizeof(fallback), "texture_%04u", textureIndex);
            textureName = fallback;
        }
        textureNamesOut.push_back(textureName);

        cursor = rasterContainerEnd;
        if (mobileLcsRwChunkHeaderValid(bytes, cursor, limit, 0x03u)) {
            cursor += 12u + size_t(readU32(bytes, cursor + 4u));
        }
    }

    if (mobileLcsRwChunkHeaderValid(bytes, cursor, limit, 0x03u)) {
        cursor += 12u + size_t(readU32(bytes, cursor + 4u));
    }

    if (cursor <= offset || cursor > limit) return false;
    outSize = cursor - offset;
    return true;
}

static std::vector<std::string> mobileLcsTextureNameHintsFromClump(
    const std::vector<uint8_t>& bytes,
    size_t offset,
    size_t size
) {
    std::vector<std::string> hints;
    std::set<std::string> seen;
    size_t end = std::min(bytes.size(), offset + size);

    for (size_t probe = offset + 12u; probe + 12u <= end; ++probe) {
        if (readU32(bytes, probe + 0u) != 0x02u || readU32(bytes, probe + 8u) != 0x00000310u) continue;
        uint32_t payloadSize = readU32(bytes, probe + 4u);
        if (payloadSize == 0u || payloadSize > 128u || probe + 12u + payloadSize > end) continue;

        std::string value;
        for (uint32_t i = 0u; i < payloadSize; ++i) {
            unsigned char ch = bytes[probe + 12u + i];
            if (ch == 0u) break;
            if (ch < 32u || ch >= 127u) {
                value.clear();
                break;
            }
            value.push_back(char(ch));
        }
        if (value.empty()) continue;
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (seen.insert(value).second) hints.push_back(value);
    }
    return hints;
}

static std::string mobileLcsTextureMatchKey(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) value.pop_back();
    return value;
}

static std::string mobileLcsTextureLooseKey(std::string value) {
    value = mobileLcsTextureMatchKey(std::move(value));
    const char* prefixes[] = {"xv_", "veh_", "vehicle_", "lcs_"};
    for (const char* prefix : prefixes) {
        size_t length = std::strlen(prefix);
        if (value.size() > length && value.compare(0u, length, prefix) == 0) {
            value.erase(0u, length);
            break;
        }
    }
    return value;
}

static float readF32(const std::vector<uint8_t>& bytes, size_t offset) {
    if (offset + 4 > bytes.size()) return 0.0f;
    float value = 0.0f;
    std::memcpy(&value, bytes.data() + offset, sizeof(float));
    return value;
}

static float halfToFloat(uint16_t value) {
    uint32_t sign = uint32_t(value & 0x8000) << 16;
    uint32_t exponent = (value >> 10) & 0x1F;
    uint32_t mantissa = value & 0x03FF;
    uint32_t out = 0;

    if (exponent == 0) {
        if (mantissa == 0) {
            out = sign;
        } else {
            exponent = 1;
            while ((mantissa & 0x0400) == 0) {
                mantissa <<= 1;
                exponent--;
            }
            mantissa &= 0x03FF;
            uint32_t fexp = exponent + (127 - 15);
            out = sign | (fexp << 23) | (mantissa << 13);
        }
    } else if (exponent == 0x1F) {
        out = sign | 0x7F800000 | (mantissa << 13);
    } else {
        uint32_t fexp = exponent + (127 - 15);
        out = sign | (fexp << 23) | (mantissa << 13);
    }

    float result = 0.0f;
    std::memcpy(&result, &out, sizeof(float));
    return result;
}

static bool finiteReasonable(float value, float limit) {
    return std::isfinite(value) && std::fabs(value) <= limit;
}

static bool readWorldInstanceMatrix(const std::vector<uint8_t>& bytes, size_t offset,
                                    uint32_t matrixOffset, bool psp, std::array<float,16>& matrix) {
    matrix = {};
    if (psp) {
        // A PSP instance embeds a GE world-matrix display list. Matrix words
        // retain the upper 24 bits of each IEEE float, below opcode 0x3B.
        if (offset > bytes.size() || bytes.size() - offset < 68u ||
            readU32(bytes, offset + 12u) != 0x3A000000u ||
            readU32(bytes, offset + 64u) != 0x0B000000u) return false;
        for (size_t component = 0; component < 12u; ++component) {
            const uint32_t command = readU32(bytes, offset + 16u + component * 4u);
            if ((command >> 24) != 0x3Bu) return false;
            const uint32_t bits = command << 8;
            float value = 0.0f;
            std::memcpy(&value, &bits, sizeof(value));
            matrix[(component / 3u) * 4u + component % 3u] = value;
        }
        matrix[15] = 1.0f;
    } else {
        if (offset > bytes.size() || uint64_t(offset) + matrixOffset + 64u > bytes.size()) return false;
        for (size_t component = 0; component < matrix.size(); ++component)
            matrix[component] = readF32(bytes, offset + matrixOffset + component * 4u);
    }
    for (float value : matrix) if (!finiteReasonable(value, 100000.0f)) return false;
    return true;
}

using PspPlacementIntervals = std::array<std::array<float,2>,3>;

static PspPlacementIntervals pspPlacementPositionIntervals(const std::vector<uint8_t>& bytes,
    size_t offset, const std::array<float,3>& origin) {
    PspPlacementIntervals intervals{};
    for (size_t axis = 0; axis < 3u; ++axis) {
        const uint32_t lowerBits = readU32(bytes, offset+52u+axis*4u) << 8;
        const uint32_t upperBits = lowerBits+0x100u;
        float lower = 0.0f, upper = 0.0f;
        std::memcpy(&lower, &lowerBits, sizeof(lower));
        std::memcpy(&upper, &upperBits, sizeof(upper));
        intervals[axis] = {std::min(lower,upper)+origin[axis], std::max(lower,upper)+origin[axis]};
    }
    return intervals;
}

static bool looksLikeImgInstanceRow(const std::vector<uint8_t>& img, size_t offset,
                                   uint32_t maxResourceId, uint32_t matrixOffset=0x10u, bool psp=false,
                                   bool nativeLcs=false) {
    std::array<float,16> matrix;
    if (!readWorldInstanceMatrix(img, offset, matrixOffset, psp, matrix)) return false;
    const uint16_t resource = readU16(img, offset + 2u);
    if ((!nativeLcs && resource == 0u) || resource == 0xFFFFu || (maxResourceId > 0u && resource >= maxResourceId)) return false;
    for (size_t component = 0; component < 4u; ++component) {
        const float bound = halfToFloat(readU16(img, offset + 4u + component * 2u));
        if (!finiteReasonable(bound, 100000.0f)) return false;
    }
    for (size_t column = 0; column < 3u; ++column) {
        const size_t start = column * 4u;
        const float scale = std::sqrt(matrix[start] * matrix[start] +
            matrix[start+1u] * matrix[start+1u] + matrix[start+2u] * matrix[start+2u]);
        if (!finiteReasonable(scale, 10000.0f) || (!nativeLcs && scale < 0.00001f)) return false;
    }
    return true;
}

static int detectWorldGameRowCount(size_t rowCount) {
    if (rowCount == 47) return 47;
    if (rowCount == 37) return 37;
    return rowCount >= 42 ? 47 : 37;
}

static void sectorOriginForXY(int rowCount, uint32_t sectorX, uint32_t sectorY,
    float& outX, float& outY, float& outZ, bool nativeLcs = false, bool lcsPsp = false) {
    bool lcs = rowCount == 47;
    float xinc = lcs ? 100.0f : 125.0f;
    // VCS serializes sector-local translations with a 108.25-unit row pitch.
    // Both games serialize rounded row pitches, not an exact hexagon height.
    const float yinc = lcs ? 86.6f : 108.25f;
    float xstart = lcs || lcsPsp ? -2000.0f : -2400.0f;
    float ystart = -2000.0f;

    outX = xstart + (xinc * 0.5f) + (xinc * float(sectorX)) - ((sectorY & 1u) ? xinc * 0.5f : 0.0f);
    // LCS PS2 serializes translations against the float32 row centre after
    // one final rounding. Rounding the intermediate product shifts repeated
    // IPLs differently in each WRLD and defeats their shared identity.
    outY = lcs && nativeLcs ? storylandLcsSerializedSectorOriginY(sectorY) :
        ystart + (yinc * 0.5f) + (yinc * float(sectorY));
    outZ = 0.0f;
}

static const char* passNameForIndex(int rowCount, size_t passIndex) {
    static const char* vcsNames[] = {
        "SUPERLOD", "UNDERWATER", "LOD", "ROADS", "NORMAL", "NOZWRITE", "LIGHTS", "TRANSPARENT"
    };
    static const char* lcsNames[] = {
        "SUPERLOD", "LOD", "ROADS", "NORMAL", "NOZWRITE", "LIGHTS", "TRANSPARENT"
    };
    if (rowCount == 47) {
        return passIndex < (sizeof(lcsNames) / sizeof(lcsNames[0])) ? lcsNames[passIndex] : "PASS";
    }
    return passIndex < (sizeof(vcsNames) / sizeof(vcsNames[0])) ? vcsNames[passIndex] : "PASS";
}

static bool passIsLod(const char* name) {
    return std::strcmp(name, "SUPERLOD") == 0 || std::strcmp(name, "LOD") == 0;
}

static bool resolveWorldRowHeaderAddress(const std::vector<uint8_t>& lvz, uint32_t masterBase, uint32_t rawAddress, uint32_t& resolvedAddress) {
    if (rawAddress == 0 || rawAddress == 0xFFFFFFFFu) return false;

    uint32_t candidates[2] = {
        rawAddress,
        rawAddress <= 0x7FFFFFFFu && masterBase <= 0x7FFFFFFFu ? masterBase + rawAddress : rawAddress
    };

    for (uint32_t candidate : candidates) {
        if ((candidate & 3u) != 0) continue;
        if (uint64_t(candidate) + 0x20ull > lvz.size()) continue;

        uint32_t ident = readU32(lvz, candidate);
        if (!isWorldLikeIdent(ident)) continue;

        uint32_t fileSize = readU32(lvz, candidate + 0x08);
        if (fileSize < 0x20 || fileSize > 0x08000000u) continue;

        resolvedAddress = candidate;
        return true;
    }

    return false;
}

static bool tryReadSectorRowsFromWorldHeaderAt(const std::vector<uint8_t>& lvz, uint32_t masterBase, std::vector<std::pair<uint32_t, uint32_t>>& rows) {
    if(isLcs64WorldHeader(lvz,masterBase)) {
        rows.clear();
        for(uint32_t index=0;index<47u;++index) {
            const size_t row=size_t(masterBase)+0x28u+size_t(index)*16u;
            rows.push_back({masterBase+readWorldPointer(lvz,row,true),readU32(lvz,row+8u)});
        }
        return true;
    }
    rows.clear();

    if (uint64_t(masterBase) + 0x24ull > lvz.size()) return false;
    uint32_t masterIdent = readU32(lvz, masterBase);
    if (!isWorldLikeIdent(masterIdent)) return false;

    size_t cursor = size_t(masterBase) + 0x24u;
    while (cursor + 8 <= lvz.size()) {
        uint32_t rawHeaderAddress = readU32(lvz, cursor + 0);
        uint32_t startOff = readU32(lvz, cursor + 4);

        uint32_t resolvedHeaderAddress = 0;
        if (!resolveWorldRowHeaderAddress(lvz, masterBase, rawHeaderAddress, resolvedHeaderAddress)) {
            // The terminal row is an end pointer, not another chunk header.
            // MALL places ordinary raster data immediately after its sector headers.
            const uint64_t terminal = uint64_t(masterBase) + rawHeaderAddress;
            const uint32_t resourceCount = readU32(lvz, cursor+8u);
            if ((rows.size() == 36u || rows.size() == 46u) && startOff == 0u &&
                cursor+12u <= lvz.size() && resourceCount > 0u && resourceCount <= 65536u &&
                terminal >= rows.back().first && terminal <= lvz.size() &&
                (terminal-rows.back().first)%32u == 0u) {
                rows.push_back({uint32_t(terminal), startOff});
            }
            break;
        }

        // VCS AREA may sit in the same header stream as WRLD.  Keep it in the
        // row list so sector traversal does not silently stop when the AREA
        // linked chunk is encountered before/around regular WRLD rows.
        rows.push_back({resolvedHeaderAddress, startOff});

        cursor += 8;
        if (rows.size() > 96) break;
    }

    return rows.size() >= 2;
}

static bool readSectorRowsFromLvz(const std::vector<uint8_t>& lvz, std::vector<std::pair<uint32_t, uint32_t>>& rows, uint32_t* masterOffset=nullptr) {
    rows.clear();
    if (lvz.size() < 0x24) return false;
    if(isWorldLikeIdent(readU32(lvz,0))&&tryReadSectorRowsFromWorldHeaderAt(lvz,0,rows)) {
        if(masterOffset)*masterOffset=0;
        return true;
    }

    std::vector<uint32_t> candidates;

    uint32_t topIdent = readU32(lvz, 0);
    if (isWorldLikeIdent(topIdent)) candidates.push_back(0);

    // VCS can wrap/precede normal WRLD data with AREA.  Do not assume the master
    // WRLD row table begins at offset zero; scan early LVZ memory for a valid
    // master-like WRLD/AREA header and validate by following its row directory.
    size_t scanLimit = std::min<size_t>(lvz.size(), 2u * 1024u * 1024u);
    for (size_t offset = 0; offset + 0x24 <= scanLimit; offset += 4) {
        uint32_t ident = readU32(lvz, offset);
        if (!isWorldLikeIdent(ident)) continue;

        uint32_t typeOrFlags = readU32(lvz, offset + 0x04);
        if (ident == WRLD_IDENT && typeOrFlags != 1u && offset != 0) {
            // Slave/triggered WRLD headers also appear everywhere.  Prioritize
            // master headers, but still allow offset 0 because old LCS/VCS LVZ
            // files start with the master WRLD there.
            continue;
        }

        candidates.push_back(uint32_t(offset));
    }

    std::sort(candidates.begin(), candidates.end());
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());

    for (uint32_t base : candidates) {
        if (tryReadSectorRowsFromWorldHeaderAt(lvz, base, rows)) {
            if(masterOffset)*masterOffset=base;
            return true;
        }
    }

    return false;
}

static int16_t readI16(const std::vector<uint8_t>& bytes, size_t offset) {
    return int16_t(readU16(bytes, offset));
}

static int32_t readI32(const std::vector<uint8_t>& bytes, size_t offset) {
    return int32_t(readU32(bytes, offset));
}

static size_t alignUp4Size(size_t value) {
    return (value + 3u) & ~size_t(3u);
}

static size_t alignDown4Size(size_t value) {
    return value & ~size_t(3u);
}

static size_t findUnpackNear(
    const std::vector<uint8_t>& bytes,
    size_t offset,
    size_t maxEnd,
    size_t window = 0x90u,
    bool allowBackward = true
) {
    const size_t n = std::min(maxEnd, bytes.size());
    if (n < 4u) return SIZE_MAX;
    const size_t requested = std::min(offset, n - 1u);

    auto validUnpack = [&](size_t position) -> bool {
        if (position + 4u > n || (position & 3u) != 0u) return false;
        if (!allowBackward && position < requested) return false;
        return readU32(bytes, position) == 0x6C018000u;
    };

    static const int preferredDeltas[] = {
        0,
        0x50, -0x50,
        0x4C, 0x54, 0x48, 0x58, 0x44, 0x5C, 0x40, 0x60,
        -12, 12, -16, 16, -8, 8, -4, 4,
        -20, 20, -24, 24, -28, 28, -32, 32, -36, 36, -40, 40
    };
    for (int delta : preferredDeltas) {
        if (!allowBackward && delta < 0) continue;
        const int64_t candidate64 = int64_t(requested) + int64_t(delta);
        if (candidate64 < 0) continue;
        const size_t candidate = size_t(candidate64);
        if (validUnpack(candidate)) return candidate;
    }

    const size_t searchWindow = std::max<size_t>(window, 0x90u);
    const size_t start = allowBackward && requested > searchWindow ? requested - searchWindow : requested;
    const size_t stop = std::min(n - 4u, requested + searchWindow);
    size_t best = SIZE_MAX;
    size_t bestDistance = (std::numeric_limits<size_t>::max)();
    for (size_t cursor = alignDown4Size(start); cursor <= stop; cursor += 4u) {
        if (!validUnpack(cursor)) {
            if (stop - cursor < 4u) break;
            continue;
        }
        const size_t distance = cursor > requested ? cursor - requested : requested - cursor;
        if (distance < bestDistance || (distance == bestDistance && cursor < best)) {
            best = cursor;
            bestDistance = distance;
        }
        if (stop - cursor < 4u) break;
    }
    return best;
}

static bool isPspCompiledWorld(const std::vector<uint8_t>& lvz, const std::vector<uint8_t>& img) {
    std::vector<std::pair<uint32_t,uint32_t>> rows;
    if (!readSectorRowsFromLvz(lvz, rows) || rows.size() != 37u) return false;
    for (size_t row = 0; row + 1u < rows.size(); ++row) {
        const uint32_t first = rows[row].first, end = rows[row+1u].first;
        if (end <= first || end > lvz.size() || (end-first) / 32u > 256u) continue;
        for (uint32_t header = first; uint64_t(header)+32u <= end; header += 32u) {
            const uint32_t base = readU32(lvz, size_t(header)+24u);
            const uint32_t size = readU32(lvz, size_t(header)+8u);
            if (size < 76u || uint64_t(base)+size-32u > img.size()) continue;
            for (size_t pass = 0; pass < 8u; ++pass) {
                const uint32_t start = readU32(img, size_t(base)+8u+pass*4u);
                const uint32_t stop = readU32(img, size_t(base)+12u+pass*4u);
                if (start < 32u || stop <= start || stop > size || (stop-start)%68u != 0u) continue;
                std::array<float,16> matrix;
                if (readWorldInstanceMatrix(img, size_t(base)+start-32u, 16u, true, matrix)) return true;
            }
        }
    }
    return false;
}

struct ParsedWorldMaterial {
    uint32_t textureId = 0xFFFFFFFFu;
    uint32_t stripByteBudget = 0;
    float uScale = 1.0f;
    float vScale = 1.0f;
};

struct ParsedWorldMaterialList {
    std::vector<ParsedWorldMaterial> materials;
    size_t streamStart = 0;
    size_t listEnd = 0;
    uint32_t rowLength = 0;
};

struct ParsedWorldStrip {
    std::vector<StorylandWorldMeshVertex> vertices;
    uint32_t streamBytes = 0;
    uint32_t textureId = 0xFFFFFFFFu;
};

static bool parseWorldMaterialList(
    const std::vector<uint8_t>& bytes,
    size_t base,
    size_t maxEnd,
    ParsedWorldMaterialList& outList,
    uint32_t preferredRowLength = 0u
) {
    outList = {};
    if (base + 4 > maxEnd || maxEnd > bytes.size()) return false;

    uint32_t count = readU16(bytes, base + 0);
    uint32_t sizeBytes = readU16(bytes, base + 2);
    // The native count is u16. Real INDUST/SUBURB resources have 279/520
    // materials; the validated descriptor-size limit bounds allocation.
    if (count == 0) return false;
    if (sizeBytes < count * 22u || sizeBytes > 0x4000u) return false;
    if (base + 4u + sizeBytes > maxEnd) return false;

    const uint32_t expected24 = ((4u + count * 24u + 15u) & ~15u) - 4u;
    const uint32_t expected22 = ((4u + count * 22u + 15u) & ~15u) - 4u;
    uint32_t rowLength = 0;
    if (sizeBytes == expected24 && sizeBytes != expected22) rowLength = 24u;
    else if (sizeBytes == expected22 && sizeBytes != expected24) rowLength = 22u;
    else if (sizeBytes == expected24 && sizeBytes == expected22) {
        auto scoreRows = [&](uint32_t stride) -> int {
            int score = 0;
            const uint32_t testCount = std::min<uint32_t>(count, 8u);
            for (uint32_t index = 0; index < testCount; ++index) {
                const size_t row = base + 4u + size_t(index) * stride;
                if (row + stride > maxEnd) return -100000;
                uint32_t packetSize = 0;
                float uScale = 1.0f;
                float vScale = 1.0f;
                if (stride == 24u) {
                    packetSize = readU32(bytes, row) >> 1;
                    uScale = halfToFloat(readU16(bytes, row + 6u));
                    vScale = halfToFloat(readU16(bytes, row + 8u));
                    score += packetSize > 0u && packetSize <= 0x40000u ? 12 : -10;
                } else {
                    packetSize = readU16(bytes, row + 2u) & 0x7FFFu;
                    uScale = halfToFloat(readU16(bytes, row + 4u));
                    vScale = halfToFloat(readU16(bytes, row + 6u));
                    score += packetSize > 0u && packetSize <= 0x8000u ? 8 : -6;
                }
                score += std::isfinite(uScale) && std::isfinite(vScale) &&
                         std::fabs(uScale) <= 256.0f && std::fabs(vScale) <= 256.0f ? 8 : -30;
            }
            return score;
        };
        rowLength = scoreRows(24u) >= scoreRows(22u) ? 24u : 22u;
    } else {
        if (sizeBytes >= count * 24u && sizeBytes - count * 24u < 16u) rowLength = 24u;
        else if (sizeBytes >= count * 22u && sizeBytes - count * 22u < 16u) rowLength = 22u;
        else return false;
    }

    if (preferredRowLength != 0u) {
        if (preferredRowLength != 22u && preferredRowLength != 24u) return false;
        const uint32_t expected = ((4u + count * preferredRowLength + 15u) & ~15u) - 4u;
        if (sizeBytes != expected && sizeBytes != count * preferredRowLength) return false;
        rowLength = preferredRowLength;
    }

    size_t rowsBase = base + 4u;
    for (uint32_t index = 0; index < count; ++index) {
        size_t row = rowsBase + size_t(index) * rowLength;
        if (row + rowLength > maxEnd) return false;

        ParsedWorldMaterial material;
        if (rowLength == 24) {
            uint32_t packetRaw = readU32(bytes, row + 0);
            material.stripByteBudget = packetRaw >> 1;
            material.textureId = readU16(bytes, row + 4);
            material.uScale = halfToFloat(readU16(bytes, row + 6));
            material.vScale = halfToFloat(readU16(bytes, row + 8));
        } else {
            material.textureId = readU16(bytes, row + 0);
            uint32_t packetRaw = readU16(bytes, row + 2);
            material.stripByteBudget = packetRaw & 0x7FFFu;
            material.uScale = halfToFloat(readU16(bytes, row + 4));
            material.vScale = halfToFloat(readU16(bytes, row + 6));
        }
        if (!std::isfinite(material.uScale) || std::fabs(material.uScale) > 4096.0f || material.uScale == 0.0f) material.uScale = 1.0f;
        if (!std::isfinite(material.vScale) || std::fabs(material.vScale) > 4096.0f || material.vScale == 0.0f) material.vScale = 1.0f;
        outList.materials.push_back(material);
    }

    outList.rowLength = rowLength;
    outList.listEnd = base + 4u + sizeBytes;
    size_t cursor = outList.listEnd;
    while (cursor < maxEnd && bytes[cursor] == 0xAA && cursor - outList.listEnd < 0x1000u) cursor++;
    outList.streamStart = alignUp4Size(cursor);
    return !outList.materials.empty();
}

static StorylandDmaTlbReport validateWorldPacketPayload(const std::vector<uint8_t>& bytes,
    size_t start, size_t end, const std::string& label, uint32_t preferredRowLength = 0u) {
    ParsedWorldMaterialList materials;
    if (!parseWorldMaterialList(bytes, start, end, materials, preferredRowLength))
        return storylandValidatePs2DmaTlb(bytes, label);
    return storylandValidatePs2WorldResource(bytes, start, end, materials.rowLength, label);
}

static bool parseOneWorldVifStrip(
    const std::vector<uint8_t>& bytes,
    size_t requestedOffset,
    size_t maxEnd,
    ParsedWorldStrip& outStrip,
    bool allowBackward = true
) {
    outStrip = {};
    size_t pos = findUnpackNear(bytes, alignDown4Size(requestedOffset), maxEnd, 0x90u, allowBackward);
    if (pos == SIZE_MAX || pos + 20 > maxEnd) return false;

    uint32_t vertexCount = readU32(bytes, pos + 16) & 0x7FFFu;
    if (vertexCount < 3 || vertexCount > 8192) return false;

    size_t cursor = pos + 20;
    if (cursor + 8 > maxEnd || readU32(bytes, cursor) != 0x20000000u) return false;
    cursor += 8;
    if (cursor + 20 > maxEnd || readU32(bytes, cursor) != 0x30000000u) return false;
    cursor += 20;
    uint32_t positionHeader = readU32(bytes, cursor);
    if (((positionHeader >> 24) & 0x7Fu) != 0x79u) return false;
    cursor += 4;

    size_t positionBytes = size_t(vertexCount) * 6u;
    if (cursor + positionBytes > maxEnd) return false;

    outStrip.vertices.resize(vertexCount);
    for (uint32_t vertexIndex = 0; vertexIndex < vertexCount; ++vertexIndex) {
        size_t vertexOffset = cursor + size_t(vertexIndex) * 6u;
        outStrip.vertices[vertexIndex].x = float(readI16(bytes, vertexOffset + 0)) / 32767.5f;
        outStrip.vertices[vertexIndex].y = float(readI16(bytes, vertexOffset + 2)) / 32767.5f;
        outStrip.vertices[vertexIndex].z = float(readI16(bytes, vertexOffset + 4)) / 32767.5f;
    }
    cursor = alignUp4Size(cursor + positionBytes);

    if (cursor + 8 > maxEnd || readU32(bytes, cursor) != 0x20000000u) return false;
    cursor += 8;
    if (cursor + 20 > maxEnd || readU32(bytes, cursor) != 0x30000000u) return false;
    cursor += 20;
    uint32_t uvHeader = readU32(bytes, cursor);
    if (((uvHeader >> 24) & 0x7Fu) != 0x76u) return false;
    cursor += 4;

    size_t uvBytes = size_t(vertexCount) * 2u;
    if (cursor + uvBytes > maxEnd) return false;
    for (uint32_t vertexIndex = 0; vertexIndex < vertexCount; ++vertexIndex) {
        size_t uvOffset = cursor + size_t(vertexIndex) * 2u;
        outStrip.vertices[vertexIndex].u = float(bytes[uvOffset + 0]) / 128.0f;
        outStrip.vertices[vertexIndex].v = float(bytes[uvOffset + 1]) / 128.0f;
    }
    cursor = alignUp4Size(cursor + uvBytes);

    if (cursor + 4 > maxEnd) return false;
    uint32_t colorHeader = readU32(bytes, cursor);
    if (((colorHeader >> 24) & 0x7Fu) != 0x6Fu) return false;
    cursor += 4;
    size_t colorBytes = size_t(vertexCount) * 2u;
    if (cursor + colorBytes > maxEnd) return false;
    for(uint32_t vertexIndex=0;vertexIndex<vertexCount;++vertexIndex) {
        const uint16_t packed=readU16(bytes,cursor+size_t(vertexIndex)*2);
        const auto color=storylandGraphicsDecode5551(packed,StorylandGraphicsPlatform::Ps2);
        auto& vertex=outStrip.vertices[vertexIndex];
        vertex.red=color[0];vertex.green=color[1];vertex.blue=color[2];vertex.alpha=color[3];vertex.hasPrelight=true;
        vertex.ps2Color={uint8_t((packed&31u)<<3u),uint8_t(((packed>>5u)&31u)<<3u),
            uint8_t(((packed>>10u)&31u)<<3u),uint8_t((packed&0x8000u)?128u:0u)};
        vertex.hasPs2Color=true;
    }
    cursor = alignUp4Size(cursor + colorBytes);

    if (cursor + 4 <= maxEnd && readU32(bytes, cursor) == 0x14000006u) {
        cursor += 4;
    } else if (cursor + 8 <= maxEnd && readU32(bytes, cursor + 4) == 0x14000006u) {
        cursor += 8;
    }
    while (cursor + 4 <= maxEnd && readU32(bytes, cursor) == 0) cursor += 4;

    outStrip.streamBytes = uint32_t(cursor - pos);
    return true;
}

static bool parseWorldOverlayMesh(
    const std::vector<uint8_t>& bytes,
    size_t rawOffset,
    size_t maxEnd,
    uint32_t sectorIndex,
    uint32_t resourceIndex,
    StorylandWorldMesh& outMesh,
    uint32_t preferredRowLength = 0u,
    bool zeroPaddedEmpty = false
) {
    outMesh = {};
    if (maxEnd > bytes.size()) return false;
    // Retail empty sBuildingGeometry records are 16 bytes including padding.
    // They represent a deliberate absence of geometry, not a failed decode.
    if (rawOffset + 16u <= maxEnd && readU16(bytes, rawOffset) == 0u &&
        readU16(bytes, rawOffset + 2u) == 12u &&
        (std::all_of(bytes.begin() + rawOffset + 4u, bytes.begin() + rawOffset + 16u,
                    [](uint8_t byte) { return byte == 0xAAu; })||
         (zeroPaddedEmpty&&std::all_of(bytes.begin() + rawOffset + 4u, bytes.begin() + rawOffset + 16u,
                    [](uint8_t byte) { return byte == 0u; })))) {
        outMesh.sectorIndex = sectorIndex; outMesh.resourceIndex = resourceIndex;
        outMesh.rawOffset = rawOffset; outMesh.emptyGeometry = true;
        return true;
    }
    ParsedWorldMaterialList materialList;
    if (!parseWorldMaterialList(bytes, rawOffset, maxEnd, materialList, preferredRowLength)) return false;

    std::vector<ParsedWorldStrip> strips;
    size_t cursor = materialList.streamStart;

    uint64_t totalStripBudget = 0;
    bool stripBudgetValid = !materialList.materials.empty();
    for (const ParsedWorldMaterial& material : materialList.materials) {
        if (material.stripByteBudget == 0u || material.stripByteBudget > 0x400000u) {
            stripBudgetValid = false;
            break;
        }
        totalStripBudget += material.stripByteBudget;
        if (totalStripBudget > 0x2000000ull) {
            stripBudgetValid = false;
            break;
        }
    }

    size_t stripSearchLimit = std::min(maxEnd, rawOffset + 0x200000u);
    if (stripBudgetValid && totalStripBudget > 0u) {
        const uint64_t budgetEnd64 = uint64_t(materialList.streamStart) + totalStripBudget;
        const size_t budgetEnd = size_t(std::min<uint64_t>(uint64_t(maxEnd), budgetEnd64));
        stripSearchLimit = std::min(stripSearchLimit, budgetEnd);
    }

    uint32_t totalVertices = 0;

    // SUBURB's actual resource 2786 has 713 VIF strips. Keep the independent
    // byte/vertex bounds below rather than truncating that resource at 512.
    for (uint32_t groupIndex = 0; groupIndex < 4096 && cursor < stripSearchLimit; ++groupIndex) {
        const bool allowBackward = groupIndex == 0u;
        size_t unpack = findUnpackNear(bytes, cursor, stripSearchLimit, 0x90u, allowBackward);
        if (unpack == SIZE_MAX) break;
        ParsedWorldStrip strip;
        if (!parseOneWorldVifStrip(bytes, unpack, stripSearchLimit, strip, false)) break;
        if (strip.vertices.empty()) break;
        if (unpack + strip.streamBytes > stripSearchLimit) break;
        totalVertices += uint32_t(strip.vertices.size());
        if (totalVertices > 250000u) break;
        strips.push_back(std::move(strip));
        cursor = unpack + strips.back().streamBytes;
    }
    if (strips.empty()) return false;

    uint32_t materialIndex = 0;
    uint32_t materialBudget = materialList.materials.empty() ? 0 : materialList.materials[0].stripByteBudget;
    uint32_t accumulatedBytes = 0;

    outMesh.sectorIndex = sectorIndex;
    outMesh.resourceIndex = resourceIndex;
    outMesh.rawOffset = rawOffset;
    outMesh.materialCount = uint32_t(materialList.materials.size());

    size_t vertexCount = 0;
    size_t triangleCount = 0;
    for (const ParsedWorldStrip& strip : strips) {
        vertexCount += strip.vertices.size();
        if (strip.vertices.size() >= 3u) triangleCount += strip.vertices.size() - 2u;
    }
    std::vector<StorylandWorldMeshVertex>& meshVertices = outMesh.vertices;
    std::vector<StorylandWorldMeshTriangle>& meshTriangles = outMesh.triangles;
    meshVertices.reserve(vertexCount);
    meshTriangles.reserve(triangleCount);

    for (const ParsedWorldStrip& strip : strips) {
        while (materialIndex + 1 < materialList.materials.size() && materialBudget > 0 && accumulatedBytes >= materialBudget) {
            materialIndex++;
            materialBudget = materialList.materials[materialIndex].stripByteBudget;
            accumulatedBytes = 0;
        }

        uint32_t textureId = 0xFFFFFFFFu;
        float uScale = 1.0f;
        float vScale = 1.0f;
        if (materialIndex < materialList.materials.size()) {
            textureId = materialList.materials[materialIndex].textureId;
            uScale = materialList.materials[materialIndex].uScale;
            vScale = materialList.materials[materialIndex].vScale;
        }

        uint32_t baseVertex = uint32_t(meshVertices.size());
        for (StorylandWorldMeshVertex vertex : strip.vertices) {
            vertex.u *= uScale;
            vertex.v *= vScale;
            meshVertices.push_back(vertex);
        }

        if (strip.vertices.size() >= 3) {
            for (uint32_t index = 0; index + 2 < strip.vertices.size(); ++index) {
                StorylandWorldMeshTriangle tri;
                if (index & 1u) {
                    tri.a = baseVertex + index + 1;
                    tri.b = baseVertex + index + 0;
                    tri.c = baseVertex + index + 2;
                } else {
                    tri.a = baseVertex + index + 0;
                    tri.b = baseVertex + index + 1;
                    tri.c = baseVertex + index + 2;
                }
                tri.textureId = textureId;
                meshTriangles.push_back(tri);
            }
        }

        accumulatedBytes += strip.streamBytes;
    }

    outMesh.bounds = storylandMeshBounds(outMesh.vertices);
    return !outMesh.vertices.empty() && !outMesh.triangles.empty();
}

struct PspWorldGeometryLayout {
    uint32_t materialCount = 0;
    size_t materialBytes = 0;
    size_t verticesStart = 0;
    size_t vertexBytes = 0;
};

static bool readPspWorldGeometryLayout(const std::vector<uint8_t>& bytes, size_t start,
    size_t end, bool lcs, PspWorldGeometryLayout& layout) {
    layout = {};
    if (end > bytes.size() || start > end || end - start < 8u) return false;
    layout.materialCount = readU32(bytes, start);
    const float radius = readF32(bytes, start + 4u);
    if (!std::isfinite(radius) || radius < 0.0f || (!lcs && radius != 0.0f) ||
        layout.materialCount > 4096u) return false;
    if (!layout.materialCount) return lcs && end - start == 8u;
    // LCS resources with no bounding sphere also omit the per-strip extent
    // and six s16 bounding coordinates. The vertex record is identical.
    layout.materialBytes = lcs && radius == 0.0f ? 10u : 24u;
    if (size_t(layout.materialCount) * layout.materialBytes > end - start - 8u) return false;
    layout.verticesStart = start + 8u + size_t(layout.materialCount) * layout.materialBytes;
    for (uint32_t material = 0; material < layout.materialCount; ++material) {
        const size_t descriptor = start + 8u + size_t(material) * layout.materialBytes;
        const unsigned count = readU16(bytes, descriptor + 2u) & 0x7FFFu;
        const float uScale = halfToFloat(readU16(bytes, descriptor + 4u));
        const float vScale = halfToFloat(readU16(bytes, descriptor + 6u));
        const uint16_t slope = readU16(bytes, descriptor + 8u);
        // Retail LCS stores +infinity for a degenerate projected strip. Its
        // saturated LOD still selects the last mip; a NaN is not a valid slope.
        if (count < 3u || !finiteReasonable(uScale, 4096.0f) || uScale == 0.0f ||
            !finiteReasonable(vScale, 4096.0f) || vScale == 0.0f ||
            (!std::isfinite(halfToFloat(slope)) && !(lcs && slope == 0x7C00u))) return false;
        if (layout.materialBytes == 24u) {
            const float extent = halfToFloat(readU16(bytes, descriptor + 10u));
            if (!std::isfinite(extent) || extent < 0.0f || (!lcs && extent != 0.0f)) return false;
            for (size_t axis = 0; axis < 3u; ++axis)
                if (readI16(bytes, descriptor + 12u + axis * 2u) >
                    readI16(bytes, descriptor + 18u + axis * 2u)) return false;
        }
        layout.vertexBytes += size_t(count) * 10u;
        if (layout.vertexBytes > end - layout.verticesStart) return false;
    }
    return true;
}

static bool parsePspWorldOverlayMesh(const std::vector<uint8_t>& bytes, size_t rawOffset,
    size_t maxEnd, uint32_t sectorIndex, uint32_t resourceIndex, StorylandWorldMesh& outMesh,
    bool lcs = false) {
    PspWorldGeometryLayout layout;
    if (!readPspWorldGeometryLayout(bytes, rawOffset, maxEnd, lcs, layout)) return false;
    StorylandWorldMesh mesh;
    mesh.sectorIndex = sectorIndex;
    mesh.resourceIndex = resourceIndex;
    mesh.rawOffset = rawOffset;
    mesh.materialCount = layout.materialCount;
    mesh.emptyGeometry = layout.materialCount == 0u;
    mesh.vertices.reserve(layout.vertexBytes/10u);
    mesh.pspStrips.reserve(layout.materialCount);
    size_t cursor = layout.verticesStart;
    for (uint32_t material = 0; material < layout.materialCount; ++material) {
        const size_t descriptor = rawOffset+8u+size_t(material)*layout.materialBytes;
        const uint32_t texture = readU16(bytes, descriptor);
        const uint32_t count = readU16(bytes, descriptor+2u)&0x7FFFu;
        const float uScale = halfToFloat(readU16(bytes, descriptor+4u));
        const float vScale = halfToFloat(readU16(bytes, descriptor+6u));
        StorylandWorldPspStripState state;
        const uint16_t slope = readU16(bytes, descriptor+8u);
        state.textureLodSlope = slope == 0x7C00u ? std::numeric_limits<float>::max() : halfToFloat(slope);
        state.cullBackFaces = (readU16(bytes, descriptor+2u) & 0x8000u) != 0;
        state.depthCenterOffset = state.cullBackFaces;
        mesh.pspStrips.push_back(state);
        const uint32_t first = uint32_t(mesh.vertices.size());
        for (uint32_t index = 0; index < count; ++index, cursor += 10u) {
            StorylandWorldMeshVertex vertex;
            float* axes[] = {&vertex.x, &vertex.y, &vertex.z};
            for (size_t axis = 0; axis < 3u; ++axis) {
                const int16_t position = readI16(bytes, cursor+4u+axis*2u);
                if (layout.materialBytes == 24u &&
                    (position < readI16(bytes, descriptor+12u+axis*2u) ||
                     position > readI16(bytes, descriptor+18u+axis*2u))) return false;
                *axes[axis] = float(position)/32768.0f;
            }
            vertex.u = float(bytes[cursor])*uScale/128.0f;
            vertex.v = float(bytes[cursor+1u])*vScale/128.0f;
            const auto color = storylandGraphicsDecode5551(readU16(bytes, cursor+2u), StorylandGraphicsPlatform::Psp);
            vertex.red=color[0]; vertex.green=color[1]; vertex.blue=color[2]; vertex.alpha=color[3];
            vertex.hasPrelight=true;
            mesh.vertices.push_back(vertex);
        }
        for (uint32_t index = 0; index+2u < count; ++index) {
            StorylandWorldMeshTriangle triangle;
            triangle.a = first+index+(index&1u);
            triangle.b = first+index+1u-(index&1u);
            triangle.c = first+index+2u;
            triangle.textureId = texture;
            triangle.pspStripIndex = material;
            mesh.triangles.push_back(triangle);
        }
    }
    mesh.bounds = storylandMeshBounds(mesh.vertices);
    outMesh = std::move(mesh);
    return true;
}

static bool parseWorldOverlayMeshNear(
    const std::vector<uint8_t>& bytes,
    size_t rawOffset,
    size_t maxEnd,
    uint32_t sectorIndex,
    uint32_t resourceIndex,
    StorylandWorldMesh& outMesh,
    size_t& descriptorOffset,
    uint32_t preferredRowLength = 0u,
    bool zeroPaddedEmpty = false, bool lcsPsp = false
) {
    descriptorOffset = rawOffset;
    if (lcsPsp) return parsePspWorldOverlayMesh(bytes, rawOffset, maxEnd, sectorIndex, resourceIndex, outMesh, true);
    if (parsePspWorldOverlayMesh(bytes, rawOffset, maxEnd, sectorIndex, resourceIndex, outMesh)) return true;
    if (parseWorldOverlayMesh(bytes, rawOffset, maxEnd, sectorIndex, resourceIndex, outMesh, preferredRowLength,zeroPaddedEmpty)) return true;
    size_t searchEnd = std::min(maxEnd, rawOffset + 0x180u);
    for (size_t offset = alignUp4Size(rawOffset + 4u); offset + 4u <= searchEnd; offset += 4u) {
        if (!parseWorldOverlayMesh(bytes, offset, maxEnd, sectorIndex, resourceIndex, outMesh, preferredRowLength)) continue;
        descriptorOffset = offset;
        return true;
    }
    return false;
}


static void appendWorldPayloadU16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(uint8_t(value & 0xFF));
    out.push_back(uint8_t((value >> 8) & 0xFF));
}

static void appendWorldPayloadI16(std::vector<uint8_t>& out, int16_t value) {
    appendWorldPayloadU16(out, uint16_t(value));
}

static void appendWorldPayloadU32(std::vector<uint8_t>& out, uint32_t value) {
    out.push_back(uint8_t(value & 0xFF));
    out.push_back(uint8_t((value >> 8) & 0xFF));
    out.push_back(uint8_t((value >> 16) & 0xFF));
    out.push_back(uint8_t((value >> 24) & 0xFF));
}

static void alignWorldPayload4(std::vector<uint8_t>& out) {
    while (out.size() & 3u) out.push_back(0);
}

static uint8_t clampByteFromUnit(float value) {
    if (!std::isfinite(value)) return 0;
    value = std::max(0.0f, std::min(1.0f, value));
    return uint8_t(std::round(value * 128.0f));
}

static int16_t clampI16FromUnitSigned(float value) {
    if (!std::isfinite(value)) return 0;
    value = std::max(-1.0f, std::min(1.0f, value));
    return int16_t(std::round(value * 32767.0f));
}

static void appendGeneratedWorldVifStrip(std::vector<uint8_t>& out, const ParsedWorldStrip& strip) {
    uint32_t vertexCount = uint32_t(std::min<size_t>(strip.vertices.size(), 255));
    if (vertexCount < 3) return;

    appendWorldPayloadU32(out, 0x6C018000u);
    appendWorldPayloadU32(out, 0x00000000u);
    appendWorldPayloadU32(out, 0x00000000u);
    appendWorldPayloadU32(out, 0x00000000u);
    appendWorldPayloadU32(out, vertexCount);

    appendWorldPayloadU32(out, 0x20000000u);
    appendWorldPayloadU32(out, 0x00000000u);

    appendWorldPayloadU32(out, 0x30000000u);
    appendWorldPayloadU32(out, 0x00000000u);
    appendWorldPayloadU32(out, 0x00000000u);
    appendWorldPayloadU32(out, 0x00000000u);
    appendWorldPayloadU32(out, 0x00000000u);

    appendWorldPayloadU32(out, (0x79u << 24) | ((vertexCount & 0xFFu) << 16) | 0x4000u);
    for (uint32_t i = 0; i < vertexCount; ++i) {
        appendWorldPayloadI16(out, clampI16FromUnitSigned(strip.vertices[i].x));
        appendWorldPayloadI16(out, clampI16FromUnitSigned(strip.vertices[i].y));
        appendWorldPayloadI16(out, clampI16FromUnitSigned(strip.vertices[i].z));
    }
    alignWorldPayload4(out);

    appendWorldPayloadU32(out, 0x20000000u);
    appendWorldPayloadU32(out, 0x00000000u);

    appendWorldPayloadU32(out, 0x30000000u);
    appendWorldPayloadU32(out, 0x00000000u);
    appendWorldPayloadU32(out, 0x00000000u);
    appendWorldPayloadU32(out, 0x00000000u);
    appendWorldPayloadU32(out, 0x00000000u);

    appendWorldPayloadU32(out, (0x76u << 24) | ((vertexCount & 0xFFu) << 16) | 0x4000u);
    for (uint32_t i = 0; i < vertexCount; ++i) {
        appendWorldPayloadU16(out, uint16_t(clampByteFromUnit(strip.vertices[i].u)) | (uint16_t(clampByteFromUnit(strip.vertices[i].v)) << 8));
    }
    alignWorldPayload4(out);

    appendWorldPayloadU32(out, (0x6Fu << 24) | ((vertexCount & 0xFFu) << 16) | 0x4000u);
    for (uint32_t i = 0; i < vertexCount; ++i) {
        appendWorldPayloadU16(out, 0x7FFFu);
    }
    alignWorldPayload4(out);

    appendWorldPayloadU32(out, 0x14000006u);
    alignWorldPayload4(out);
}

static bool stripFallbackHasShape(const ParsedWorldStrip& strip) {
    if (strip.vertices.size() < 3) return false;

    float minX = strip.vertices[0].x;
    float minY = strip.vertices[0].y;
    float minZ = strip.vertices[0].z;
    float maxX = minX;
    float maxY = minY;
    float maxZ = minZ;

    for (const StorylandWorldMeshVertex& vertex : strip.vertices) {
        if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y) || !std::isfinite(vertex.z)) return false;
        minX = std::min(minX, vertex.x); maxX = std::max(maxX, vertex.x);
        minY = std::min(minY, vertex.y); maxY = std::max(maxY, vertex.y);
        minZ = std::min(minZ, vertex.z); maxZ = std::max(maxZ, vertex.z);
    }

    float span = std::fabs(maxX - minX) + std::fabs(maxY - minY) + std::fabs(maxZ - minZ);
    return std::isfinite(span) && span > 0.0001f;
}

static bool tryReadLeedsMarkerFallbackStrip(
    const std::vector<uint8_t>& bytes,
    size_t markerOffset,
    ParsedWorldStrip& outStrip
) {
    outStrip = {};
    if (markerOffset + 0x34 > bytes.size()) return false;
    if (readU32(bytes, markerOffset) != 0x6C018000u) return false;

    uint32_t vertexCount = bytes[markerOffset + 0x32];
    if (vertexCount < 3 || vertexCount > 128) return false;

    size_t vertexDataOffset = markerOffset + 0x34;
    size_t vertexDataBytes = size_t(vertexCount) * 6u;
    if (vertexDataOffset + vertexDataBytes > bytes.size()) return false;

    outStrip.vertices.reserve(vertexCount);
    for (uint32_t vertexIndex = 0; vertexIndex < vertexCount; ++vertexIndex) {
        size_t vertexOffset = vertexDataOffset + size_t(vertexIndex) * 6u;

        StorylandWorldMeshVertex vertex;
        vertex.x = float(readI16(bytes, vertexOffset + 0));
        vertex.y = float(readI16(bytes, vertexOffset + 2));
        vertex.z = float(readI16(bytes, vertexOffset + 4));

        // Best-effort UV fallback.  Some MDL strip blocks put UV after a small
        // VIF row/column prelude; this generic path does not rely on that.
        // It is better to accept the MDL and preserve/replace the resource than
        // refuse the file or make the WRLD disappear.
        vertex.u = (vertexIndex & 1u) ? 1.0f : 0.0f;
        vertex.v = (vertexIndex & 2u) ? 1.0f : 0.0f;

        outStrip.vertices.push_back(vertex);
    }

    if (!stripFallbackHasShape(outStrip)) return false;

    outStrip.streamBytes = uint32_t(0x34u + vertexDataBytes);
    return true;
}

static void normalizeFallbackStripsToWorldUnit(std::vector<ParsedWorldStrip>& strips) {
    if (strips.empty()) return;

    bool haveAny = false;
    float minX = 0.0f, minY = 0.0f, minZ = 0.0f;
    float maxX = 0.0f, maxY = 0.0f, maxZ = 0.0f;

    for (const ParsedWorldStrip& strip : strips) {
        for (const StorylandWorldMeshVertex& vertex : strip.vertices) {
            if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y) || !std::isfinite(vertex.z)) continue;

            if (!haveAny) {
                minX = maxX = vertex.x;
                minY = maxY = vertex.y;
                minZ = maxZ = vertex.z;
                haveAny = true;
            } else {
                minX = std::min(minX, vertex.x); maxX = std::max(maxX, vertex.x);
                minY = std::min(minY, vertex.y); maxY = std::max(maxY, vertex.y);
                minZ = std::min(minZ, vertex.z); maxZ = std::max(maxZ, vertex.z);
            }
        }
    }

    if (!haveAny) return;

    float centerX = (minX + maxX) * 0.5f;
    float centerY = (minY + maxY) * 0.5f;
    float centerZ = (minZ + maxZ) * 0.5f;

    float spanX = std::fabs(maxX - minX);
    float spanY = std::fabs(maxY - minY);
    float spanZ = std::fabs(maxZ - minZ);
    float span = std::max(spanX, std::max(spanY, spanZ));
    float scale = span > 0.0001f ? (2.0f / span) : (1.0f / 32767.0f);

    for (ParsedWorldStrip& strip : strips) {
        for (StorylandWorldMeshVertex& vertex : strip.vertices) {
            vertex.x = (vertex.x - centerX) * scale;
            vertex.y = (vertex.y - centerY) * scale;
            vertex.z = (vertex.z - centerZ) * scale;

            vertex.x = std::max(-1.0f, std::min(1.0f, vertex.x));
            vertex.y = std::max(-1.0f, std::min(1.0f, vertex.y));
            vertex.z = std::max(-1.0f, std::min(1.0f, vertex.z));
        }
    }
}

static bool collectFallbackLeedsMarkerStrips(const std::vector<uint8_t>& bytes, std::vector<ParsedWorldStrip>& strips) {
    strips.clear();
    if (bytes.size() < 0x40) return false;

    size_t cursor = 0;
    if (bytes.size() >= 0x20 && knownChunkIdent(readU32(bytes, 0x00))) cursor = 0x20;

    uint32_t totalVertices = 0;

    while (cursor + 0x34 <= bytes.size() && strips.size() < 4096) {
        if ((cursor & 3u) != 0 || readU32(bytes, cursor) != 0x6C018000u) {
            cursor += 4;
            continue;
        }

        ParsedWorldStrip strip;
        if (tryReadLeedsMarkerFallbackStrip(bytes, cursor, strip)) {
            totalVertices += uint32_t(strip.vertices.size());
            if (totalVertices > 250000u) break;

            size_t nextCursor = cursor + strip.streamBytes;
            strips.push_back(std::move(strip));
            cursor = std::max(cursor + 4, alignUp4Size(nextCursor));
            continue;
        }

        cursor += 4;
    }

    if (strips.empty()) return false;
    normalizeFallbackStripsToWorldUnit(strips);
    return true;
}

static bool collectLeedsStripsFromAnyChunk(const std::vector<uint8_t>& bytes, std::vector<ParsedWorldStrip>& strips) {
    strips.clear();
    if (bytes.size() < 0x40) return false;

    size_t start = 0;
    if (bytes.size() >= 0x20 && knownChunkIdent(readU32(bytes, 0x00))) start = 0x20;

    size_t maxEnd = bytes.size();
    size_t cursor = start;
    uint32_t totalVertices = 0;

    while (cursor + 0x80 <= maxEnd && strips.size() < 4096) {
        size_t unpack = findUnpackNear(bytes, cursor, maxEnd, 16);
        if (unpack == SIZE_MAX) break;

        ParsedWorldStrip strip;
        if (parseOneWorldVifStrip(bytes, unpack, maxEnd, strip) && strip.vertices.size() >= 3) {
            totalVertices += uint32_t(strip.vertices.size());
            if (totalVertices > 250000u) break;
            strips.push_back(std::move(strip));
            cursor = unpack + strips.back().streamBytes;
        } else {
            cursor = unpack + 4;
        }
    }

    if (!strips.empty()) return true;

    // Normal MDLs are not sector payloads.  They often still contain the Leeds
    // split marker layout used by the MDL viewer: 0x6C018000, vertex count at
    // +0x32, and packed xyz at +0x34.  Accept that too and convert it into the
    // sector payload Storyland needs instead of refusing the .mdl.
    return collectFallbackLeedsMarkerStrips(bytes, strips);
}

struct LeedsExactStripSpan {
    size_t offset = 0;
    size_t size = 0;
    uint32_t vertexCount = 0;
};

static bool collectExactLeedsStripSpansFromAnyChunk(const std::vector<uint8_t>& bytes, std::vector<LeedsExactStripSpan>& spans) {
    spans.clear();
    if (bytes.size() < 0x40) return false;

    size_t start = 0;
    if (bytes.size() >= 0x20 && knownChunkIdent(readU32(bytes, 0x00))) start = 0x20;

    size_t maxEnd = bytes.size();
    size_t cursor = start;
    uint32_t totalVertices = 0;

    while (cursor + 0x80 <= maxEnd && spans.size() < 4096) {
        size_t unpack = findUnpackNear(bytes, cursor, maxEnd, 16);
        if (unpack == SIZE_MAX) break;

        ParsedWorldStrip strip;
        if (parseOneWorldVifStrip(bytes, unpack, maxEnd, strip) && strip.vertices.size() >= 3 && strip.streamBytes >= 0x40) {
            if (unpack + strip.streamBytes > maxEnd) break;

            totalVertices += uint32_t(strip.vertices.size());
            if (totalVertices > 250000u) break;

            LeedsExactStripSpan span;
            span.offset = unpack;
            span.size = strip.streamBytes;
            span.vertexCount = uint32_t(strip.vertices.size());
            spans.push_back(span);

            cursor = unpack + strip.streamBytes;
        } else {
            cursor = unpack + 4;
        }
    }

    return !spans.empty();
}

static bool buildWorldSectorMeshPayloadFromExactLeedsStripBytes(
    const std::vector<uint8_t>& sourceBytes,
    uint32_t fallbackTextureId,
    std::vector<uint8_t>& outPayload,
    uint16_t materialRowBytes = 24u
) {
    outPayload.clear();

    std::vector<LeedsExactStripSpan> spans;
    if (!collectExactLeedsStripSpansFromAnyChunk(sourceBytes, spans)) return false;

    size_t totalStreamBytes = 0;
    for (const LeedsExactStripSpan& span : spans) {
        if (span.offset + span.size > sourceBytes.size()) return false;
        if (span.size > 0x7FFFu) return false;
        totalStreamBytes += alignUp4Size(span.size);
        if (totalStreamBytes > 0x7FFFFFFFu) return false;
    }

    uint16_t materialCount = uint16_t(std::min<size_t>(spans.size(), 0xFFFFu));
    uint32_t materialSizeBytes = ((4u + uint32_t(materialCount) * materialRowBytes + 15u) & ~15u) - 4u;
    if (materialSizeBytes > 0xFFFFu) return false;

    appendWorldPayloadU16(outPayload, materialCount);
    appendWorldPayloadU16(outPayload, uint16_t(materialSizeBytes));

    for (const LeedsExactStripSpan& span : spans) {
        const uint16_t textureId = uint16_t(fallbackTextureId == 0xFFFFFFFFu ? 0 : fallbackTextureId);
        if (materialRowBytes == 22u) {
            appendWorldPayloadU16(outPayload, textureId);
            appendWorldPayloadU16(outPayload, uint16_t(span.size));
        } else {
            appendWorldPayloadU32(outPayload, uint32_t(span.size) << 1u);
            appendWorldPayloadU16(outPayload, textureId);
        }
        appendWorldPayloadU16(outPayload, 0x3C00u);
        appendWorldPayloadU16(outPayload, 0x3C00u);
        for (int i = 0; i < int(materialRowBytes) - (materialRowBytes == 22u ? 8 : 10); ++i) {
            outPayload.push_back(0);
        }
    }

    outPayload.resize(4u + materialSizeBytes, 0xAAu);

    for (const LeedsExactStripSpan& span : spans) {
        outPayload.insert(outPayload.end(), sourceBytes.begin() + span.offset, sourceBytes.begin() + span.offset + span.size);
        alignWorldPayload4(outPayload);
    }

    StorylandWorldMesh testMesh;
    return parseWorldOverlayMesh(outPayload, 0, outPayload.size(), 0, 0, testMesh, materialRowBytes) &&
           !testMesh.vertices.empty() &&
           !testMesh.triangles.empty();
}

static bool buildWorldSectorMeshPayloadFromLeedsChunk(
    const std::vector<uint8_t>& sourceBytes,
    uint32_t fallbackTextureId,
    std::vector<uint8_t>& outPayload,
    uint16_t materialRowBytes = 24u
) {
    outPayload.clear();

    // First choice: do not decode/re-encode the MDL VIF. Copy the exact Leeds
    // strip packets from the MDL into a sector-resource sBuildingGeometry-style
    // wrapper. Re-encoding was the TLB/VIF risk path.
    if (buildWorldSectorMeshPayloadFromExactLeedsStripBytes(sourceBytes, fallbackTextureId, outPayload, materialRowBytes)) {
        return true;
    }

    // Fallback for odd files where the viewer can recover vertices but exact VIF
    // packet spans are not laid out cleanly. This is kept as a last resort only.
    std::vector<ParsedWorldStrip> strips;
    if (!collectLeedsStripsFromAnyChunk(sourceBytes, strips)) return false;

    std::vector<uint8_t> stream;
    for (const ParsedWorldStrip& strip : strips) {
        appendGeneratedWorldVifStrip(stream, strip);
    }
    if (stream.empty()) return false;

    appendWorldPayloadU16(outPayload, 1);
    appendWorldPayloadU16(outPayload, 28u);

    const uint16_t textureId = uint16_t(fallbackTextureId == 0xFFFFFFFFu ? 0 : fallbackTextureId);
    if (materialRowBytes == 22u) {
        if (stream.size() > 0x7FFFu) return false;
        appendWorldPayloadU16(outPayload, textureId);
        appendWorldPayloadU16(outPayload, uint16_t(stream.size()));
    } else {
        appendWorldPayloadU32(outPayload, uint32_t(stream.size()) << 1u);
        appendWorldPayloadU16(outPayload, textureId);
    }
    appendWorldPayloadU16(outPayload, 0x3C00u);
    appendWorldPayloadU16(outPayload, 0x3C00u);
    for (int i = 0; i < int(materialRowBytes) - (materialRowBytes == 22u ? 8 : 10); ++i) outPayload.push_back(0);

    outPayload.resize(32u, 0xAAu);
    outPayload.insert(outPayload.end(), stream.begin(), stream.end());
    alignWorldPayload4(outPayload);

    StorylandWorldMesh testMesh;
    return parseWorldOverlayMesh(outPayload, 0, outPayload.size(), 0, 0, testMesh, materialRowBytes);
}


static bool sourceLooksLikeLeedsChunk(const std::vector<uint8_t>& bytes) {
    if (bytes.size() < 0x20) return false;
    uint32_t ident = readU32(bytes, 0x00);
    uint32_t fileSize = readU32(bytes, 0x08);
    if (!knownChunkIdent(ident) && !isAreaIdent(ident)) return false;
    if (fileSize < 0x20 || fileSize > bytes.size()) return false;
    return true;
}

static uint32_t sourceChunkIdentOrMdl(const std::vector<uint8_t>& bytes) {
    if (sourceLooksLikeLeedsChunk(bytes)) return readU32(bytes, 0x00);
    return MDL_IDENT;
}

static std::vector<uint8_t> sourceChunkPayloadForLvzStyle(const std::vector<uint8_t>& bytes) {
    if (sourceLooksLikeLeedsChunk(bytes)) {
        uint32_t fileSize = readU32(bytes, 0x08);
        return std::vector<uint8_t>(bytes.begin() + 0x20, bytes.begin() + fileSize);
    }
    return bytes;
}

static std::vector<uint8_t> sourceChunkHeaderForLvzStyle(const std::vector<uint8_t>& bytes, uint32_t ident, uint64_t imgPayloadOffset, size_t payloadSize) {
    std::vector<uint8_t> header(0x20, 0);

    if (sourceLooksLikeLeedsChunk(bytes)) {
        std::copy(bytes.begin(), bytes.begin() + 0x20, header.begin());
    }

    uint32_t fileSize = uint32_t(payloadSize + 0x20u);
    writeU32(header, 0x00, ident);
    writeU32(header, 0x08, fileSize);

    uint32_t dataSize = readU32(header, 0x0C);
    if (dataSize == 0 || dataSize > fileSize) {
        writeU32(header, 0x0C, uint32_t(payloadSize));
    }

    // LVZ+IMG chunk headers keep the payload byte offset in IMG here.
    writeU32(header, 0x18, uint32_t(imgPayloadOffset));
    return header;
}

static void appendLvzStyleChunkHeader(std::vector<uint8_t>& lvzBytes, const std::vector<uint8_t>& header) {
    while (lvzBytes.size() & 3u) lvzBytes.push_back(0);
    lvzBytes.insert(lvzBytes.end(), header.begin(), header.end());

    if (lvzBytes.size() >= 0x0C) {
        writeU32(lvzBytes, 0x08, uint32_t(lvzBytes.size()));
    }
}

static bool buildPreviewMeshFromLeedsStrips(
    const std::vector<uint8_t>& bytes,
    size_t rawOffset,
    size_t maxEnd,
    uint32_t sectorIndex,
    uint32_t resourceIndex,
    StorylandWorldMesh& outMesh
) {
    outMesh = {};
    if (rawOffset >= maxEnd || maxEnd > bytes.size()) return false;

    std::vector<uint8_t> local(bytes.begin() + rawOffset, bytes.begin() + maxEnd);
    std::vector<ParsedWorldStrip> strips;
    if (!collectLeedsStripsFromAnyChunk(local, strips)) return false;

    outMesh.sectorIndex = sectorIndex;
    outMesh.resourceIndex = resourceIndex;
    outMesh.rawOffset = rawOffset;
    outMesh.materialCount = 0;

    for (const ParsedWorldStrip& strip : strips) {
        if (strip.vertices.size() < 3) continue;

        uint32_t baseVertex = uint32_t(outMesh.vertices.size());
        for (const StorylandWorldMeshVertex& vertex : strip.vertices) {
            outMesh.vertices.push_back(vertex);
        }

        for (uint32_t index = 0; index + 2 < strip.vertices.size(); ++index) {
            StorylandWorldMeshTriangle tri;
            if (index & 1u) {
                tri.a = baseVertex + index + 1;
                tri.b = baseVertex + index + 0;
                tri.c = baseVertex + index + 2;
            } else {
                tri.a = baseVertex + index + 0;
                tri.b = baseVertex + index + 1;
                tri.c = baseVertex + index + 2;
            }
            tri.textureId = 0xFFFFFFFFu;
            outMesh.triangles.push_back(tri);
        }
    }

    outMesh.bounds = storylandMeshBounds(outMesh.vertices);
    return !outMesh.vertices.empty() && !outMesh.triangles.empty();
}



static uint32_t directTextureSwizzlePs2Index(int x, int y, int logw) {
    uint32_t nx = uint32_t(x & 7) ^ (uint32_t(((y >> 1) ^ (y >> 2)) << 2));
    nx = (nx & 7) | (uint32_t((x >> 1) & ~7));
    uint32_t ny = uint32_t(y & 1) | uint32_t((y >> 1) & ~1);
    uint32_t n = uint32_t((y >> 1) & 1) | (uint32_t((x >> 3) & 1) << 1);
    return n | (nx << 2) | (ny << uint32_t(logw - 1 + 2));
}

static int directTextureLog2Width(int width) {
    int logw = 0;
    int value = 1;
    while (value < width) {
        value <<= 1;
        ++logw;
    }
    return logw;
}

static std::vector<uint8_t> directTextureExpandNibblesLoFirst(const uint8_t* bytes, size_t byteCount, size_t pixelCount) {
    std::vector<uint8_t> indices(pixelCount, 0);
    for (size_t i = 0; i < pixelCount; ++i) {
        if (i / 2 >= byteCount) break;
        uint8_t b = bytes[i / 2];
        indices[i] = (i & 1) ? uint8_t(b >> 4) : uint8_t(b & 0x0F);
    }
    return indices;
}

static std::vector<uint8_t> directTextureUnswizzlePs2Indices(const std::vector<uint8_t>& indices, int width, int height) {
    std::vector<uint8_t> out(size_t(width) * size_t(height), 0);
    if (indices.empty()) return out;
    int logw = directTextureLog2Width(width);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint32_t source = directTextureSwizzlePs2Index(x, y, logw);
            out[size_t(y) * size_t(width) + size_t(x)] = indices[source % indices.size()];
        }
    }
    return out;
}

struct StorylandDirectTextureLayout {
    size_t dataStart = 0;
    size_t rasterBytes = 0;
    size_t paletteBytes = 0;
    size_t paletteOffset = 0;
    int width = 0;
    int height = 0;
    int bpp = 0;
    bool swizzled = false;
    unsigned mipCount = 1;
    uint8_t swizzleMask = 0;
    StorylandPspTextureLayout psp;
};

static bool directPaletteLooksUseful(const std::vector<uint8_t>& bytes, size_t paletteStart, size_t paletteBytes) {
    if (paletteBytes == 0) return true;
    if (paletteStart + paletteBytes > bytes.size()) return false;

    uint32_t first = readU32(bytes, paletteStart);
    int meaningful = 0;
    int varied = 0;

    for (size_t offset = 0; offset + 4 <= paletteBytes; offset += 4) {
        uint32_t value = readU32(bytes, paletteStart + offset);
        if (value != 0x00000000u && value != 0xAAAAAAAAu && value != 0xCCCCCCCCu && value != 0xFFFFFFFFu) {
            meaningful++;
        }
        if (value != first) {
            varied++;
        }
    }

    // This deliberately rejects filler/padding blobs that matched the small
    // direct-texture header pattern by accident and showed up as coloured lines.
    return meaningful >= 2 && varied >= 2;
}

static bool directRasterLooksUseful(const std::vector<uint8_t>& bytes, size_t rasterStart, size_t rasterBytes) {
    if (rasterBytes == 0) return false;
    if (rasterStart + rasterBytes > bytes.size()) return false;

    uint8_t first = bytes[rasterStart];
    int nonPad = 0;
    int varied = 0;
    size_t sampleBytes = std::min<size_t>(rasterBytes, 4096);

    for (size_t offset = 0; offset < sampleBytes; ++offset) {
        uint8_t value = bytes[rasterStart + offset];
        if (value != 0x00 && value != 0xAA && value != 0xCC && value != 0xFF) nonPad++;
        if (value != first) varied++;
    }

    return nonPad > 0 || varied > 0;
}

static bool resolveDirectTextureLayout(
    const std::vector<uint8_t>& bytes,
    size_t addr,
    size_t baseStart,
    size_t baseEnd,
    StorylandDirectTextureLayout& outLayout,
    bool omittedWorldHeader = false,
    bool lcsHeader = false, bool lcsPsp = false
) {
    if (baseEnd > bytes.size()) baseEnd = bytes.size();
    outLayout = {};
    if (addr < baseStart || addr > baseEnd || baseEnd - addr < 8u || (addr & 3u)) return false;
    const uint32_t compactFlags = readU32(bytes, addr);
    const unsigned pspFormat = compactFlags & 7u;
    // On LCS PSP this is a 16-bit flag field followed by two padding bytes.
    lcsPsp = lcsPsp && lcsHeader;
    if ((pspFormat == 4u || pspFormat == 5u) && (lcsPsp ||
        (((compactFlags >> 16u) & 15u) == 2u && !(compactFlags & 0xFFE00000u)))) {
        // GE texture addresses discard their low four bits. Retail shared
        // rasters retain nonzero bits there, including MAINLA resources 518/520.
        const uint32_t pointer = readU32(bytes, addr + 4u) & ~15u;
        if (pointer < (omittedWorldHeader ? 0x20u : 1u)) return false;
        const uint64_t dataOffset = uint64_t(baseStart) + pointer - (omittedWorldHeader ? 0x20u : 0u);
        if ((!lcsPsp && dataOffset < addr + 8u) || dataOffset < baseStart ||
            dataOffset > baseEnd || (dataOffset & 15u)) return false;
        // The LCS compact header finishes at bit 15; the next halfword is
        // allocator fill. The raster and palette are allocated separately.
        const uint32_t flags = lcsPsp ? (compactFlags & 0xFFFFu) | 0x20000u : compactFlags;
        if (!storylandResolvePspCompactTextureLayout(size_t(dataOffset), flags,
                baseEnd, outLayout.psp)) return false;
        outLayout.dataStart = outLayout.psp.dataOffset;
        outLayout.rasterBytes = outLayout.psp.pixelBytes;
        outLayout.paletteBytes = outLayout.psp.bpp == 4u ? 64u : 1024u;
        outLayout.paletteOffset = outLayout.psp.paletteOffset - outLayout.psp.dataOffset;
        outLayout.width = outLayout.psp.width;
        outLayout.height = outLayout.psp.height;
        outLayout.bpp = int(outLayout.psp.bpp);
        outLayout.swizzled = outLayout.psp.swizzled;
        return true;
    }
    if (lcsPsp) return false;
    const size_t headerBytes = lcsHeader ? 8u : 16u;
    if (addr < baseStart || addr + headerBytes > baseEnd || (addr & 3u) != 0) return false;
    if (!lcsHeader && readU32(bytes, addr + 0) != 0xCCCCCCCCu) return false;

    uint16_t widthHalf = lcsHeader ? 0u : readU16(bytes, addr + 4);
    uint16_t formatFlags = lcsHeader ? 0u : readU16(bytes, addr + 6);
    uint32_t dataPointer = readU32(bytes, addr + (lcsHeader ? 0u : 8u));
    uint32_t rasterFlags = readU32(bytes, addr + (lcsHeader ? 4u : 12u));

    uint16_t lowFlag = formatFlags & 0x00FFu;
    uint16_t highFlag = formatFlags & 0xFF00u;
    if (!lcsHeader && lowFlag != 0x25u && lowFlag != 0x45u) return false;
    if (!lcsHeader && (highFlag & 0xC000u) != 0xC000u) return false;
    if (lcsHeader && dataPointer == 0u) return false;

    int logw = int(rasterFlags & 0x3Fu);
    int logh = int((rasterFlags >> 6) & 0x3Fu);
    int depth = int((rasterFlags >> 12) & 0x3Fu);
    int mipmaps = int((rasterFlags >> 20) & 0x0Fu);
    int swizzleMask = int((rasterFlags >> 24) & 0xFFu);

    if (logw < 1 || logh < 1 || logw > 12 || logh > 12) return false;
    if (depth != 4 && depth != 8 && depth != 16 && depth != 32) return false;
    if (mipmaps > 8) return false;

    int width = 1 << logw;
    int height = 1 << logh;
    if (width <= 0 || height <= 0 || width > 2048 || height > 2048) return false;
    if (depth == 4 && widthHalf != 0 && width != int(widthHalf) && width != int(widthHalf) * 2) return false;

    size_t pixelCount = size_t(width) * size_t(height);
    size_t rasterBytes = (pixelCount * size_t(depth) + 7u) / 8u;
    size_t paletteBytes = depth == 4 ? 64 : depth == 8 ? 1024 : 0;
    // PS2 stores all mip levels before the CLUT (both LCS and VCS).
    // A zero mip count is retained for authored single-level resources.
    size_t paletteOffset = 0u;
    for (int level = 0; level < std::max(1, mipmaps); ++level) {
        const size_t pixels = size_t(std::max(1, width >> level)) * size_t(std::max(1, height >> level));
        paletteOffset += (pixels * size_t(depth) + 7u) / 8u;
    }
    if (paletteOffset < rasterBytes) return false;

    struct DirectTextureDataCandidate {
        size_t offset = 0;
        bool pointerBacked = false;
    };
    std::vector<DirectTextureDataCandidate> candidates;
    auto addCandidate = [&](size_t value, bool pointerBacked) {
        for (const DirectTextureDataCandidate& existing : candidates) {
            if (existing.offset == value) return;
        }
        candidates.push_back({value, pointerBacked});
    };

    if (dataPointer != 0) {
        // AERA stores this pointer relative to the AERA chunk base.  Master LVZ
        // direct textures usually store an absolute decompressed-LVZ offset.
        // A pointer-backed raster is allowed to be a single palette index across
        // the entire image.  Zero-filled indexed rasters are valid solid-colour
        // textures; rejecting them made newly-added emissive/blank textures
        // impossible to rediscover after insertion.
        if (omittedWorldHeader) {
            if (dataPointer >= 0x20u) addCandidate(baseStart + size_t(dataPointer) - 0x20u, true);
        } else {
            addCandidate(baseStart + size_t(dataPointer), true);
        }
    }
    if (!lcsHeader) addCandidate(addr + headerBytes, false);

    for (const DirectTextureDataCandidate& candidate : candidates) {
        const size_t dataStart = candidate.offset;
        if (!lcsHeader && dataStart < addr + headerBytes) continue;
        if (dataStart < baseStart || dataStart + paletteOffset + paletteBytes > baseEnd) continue;
        if (!candidate.pointerBacked && !directRasterLooksUseful(bytes, dataStart, rasterBytes)) continue;
        if (!candidate.pointerBacked && !directPaletteLooksUseful(bytes, dataStart + paletteOffset, paletteBytes)) continue;

        outLayout.dataStart = dataStart;
        outLayout.rasterBytes = rasterBytes;
        outLayout.paletteBytes = paletteBytes;
        outLayout.paletteOffset = paletteOffset;
        outLayout.width = width;
        outLayout.height = height;
        outLayout.bpp = depth;
        outLayout.swizzled = (swizzleMask & 1) != 0;
        outLayout.mipCount = unsigned(std::max(1, mipmaps));
        outLayout.swizzleMask = uint8_t(swizzleMask);
        return true;
    }

    return false;
}

static bool looksLikeDirectLvzTextureCandidate(
    const std::vector<uint8_t>& bytes,
    size_t addr,
    size_t baseStart,
    size_t baseEnd
) {
    StorylandDirectTextureLayout layout;
    return resolveDirectTextureLayout(bytes, addr, baseStart, baseEnd, layout);
}

template<class Image> static void writeDirectTexturePixel(
    Image& outTexture,
    int x,
    int y,
    uint8_t r,
    uint8_t g,
    uint8_t b,
    uint8_t a
) {
    int width = outTexture.width;
    int height = outTexture.height;
    if (x < 0 || y < 0 || x >= width || y >= height) return;
    size_t dst = size_t(y) * size_t(width) + size_t(x);
    outTexture.rgba[dst * 4 + 0] = r;
    outTexture.rgba[dst * 4 + 1] = g;
    outTexture.rgba[dst * 4 + 2] = b;
    outTexture.rgba[dst * 4 + 3] = uint8_t(std::min(255u, unsigned(a) * 255u / 128u));
    outTexture.ps2Alpha[dst] = a;
}

template<bool packedNibbles, bool swizzled> static void decodeDirectIndexedTextureMip(
    const std::vector<uint8_t>& bytes,
    size_t dataStart,
    const std::array<std::array<uint8_t, 4>, 256>& palette,
    const std::array<uint8_t, 256>& rawAlpha,
    RgbaMipLevel& mip
) {
    const size_t width = size_t(mip.width);
    const size_t pixelCount = width * size_t(mip.height);
    const int logWidth = directTextureLog2Width(mip.width);
    const uint8_t* raster = bytes.data() + dataStart;
    uint8_t* rgba = mip.rgba.data();
    uint8_t* alpha = mip.ps2Alpha.data();
    for (int y = 0; y < mip.height; ++y) {
        const size_t destinationRow = size_t(y) * width;
        for (int x = 0; x < mip.width; ++x) {
            size_t source = size_t(y) * width + size_t(x);
            if constexpr (swizzled) {
                source = directTextureSwizzlePs2Index(x, y, logWidth) & (pixelCount - 1u);
            }
            uint8_t index;
            if constexpr (packedNibbles) {
                index = uint8_t((raster[source / 2u] >> ((source & 1u) * 4u)) & 15u);
            } else {
                index = raster[source];
            }
            const size_t destination = destinationRow + size_t(x);
            std::copy_n(palette[index].data(), 4u, rgba + destination * 4u);
            alpha[destination] = rawAlpha[index];
        }
    }
}

static bool decodeDirectTexture(
    const std::vector<uint8_t>& bytes,
    size_t addr,
    size_t baseStart,
    size_t baseEnd,
    StorylandDirectTextureResource& outTexture,
    bool omittedWorldHeader = false,
    bool lcsHeader = false, bool lcsPsp = false
) {
    StorylandDirectTextureLayout layout;
    if (!resolveDirectTextureLayout(bytes, addr, baseStart, baseEnd, layout, omittedWorldHeader, lcsHeader, lcsPsp)) return false;

    outTexture.mipLevels.clear();
    outTexture.ps2Alpha.clear();
    outTexture.ps2FiveBitColor = false;
    outTexture.pspClampU = false;
    outTexture.pspClampV = false;
    if (layout.psp.width) {
        RgbaImage image = storylandDecodePspTexture(bytes, layout.psp);
        if (image.rgba.empty()) return false;
        outTexture.headerOffset = uint32_t(addr);
        outTexture.dataOffset = uint32_t(layout.dataStart);
        outTexture.rasterFlags = readU32(bytes, addr);
        outTexture.widthHalf = 0;
        outTexture.formatFlags = 0;
        outTexture.width = image.width;
        outTexture.height = image.height;
        outTexture.bpp = layout.bpp;
        outTexture.storageBytes = uint32_t(layout.psp.storageBytes);
        outTexture.pspRaster = image.pspRaster;
        outTexture.pspClampU = image.pspClampU;
        outTexture.pspClampV = image.pspClampV;
        outTexture.rgba = std::move(image.rgba);
        outTexture.mipLevels = std::move(image.mipLevels);
        return true;
    }

    uint16_t widthHalf = lcsHeader ? 0u : readU16(bytes, addr + 4);
    uint16_t formatFlags = lcsHeader ? 0u : readU16(bytes, addr + 6);
    uint32_t rasterFlags = readU32(bytes, addr + (lcsHeader ? 4u : 12u));

    outTexture.headerOffset = uint32_t(addr);
    outTexture.dataOffset = uint32_t(layout.dataStart);
    outTexture.rasterFlags = rasterFlags;
    outTexture.widthHalf = widthHalf;
    outTexture.formatFlags = formatFlags;
    outTexture.width = layout.width;
    outTexture.height = layout.height;
    outTexture.bpp = layout.bpp;
    outTexture.storageBytes = uint32_t(layout.paletteOffset + layout.paletteBytes);
    outTexture.pspRaster = false;
    outTexture.mipLevels.reserve(layout.mipCount - 1u);
    size_t dataStart = layout.dataStart;
    const size_t paletteStart = layout.dataStart + layout.paletteOffset;
    std::array<std::array<uint8_t, 4>, 256> palette{};
    std::array<uint8_t, 256> rawAlpha{};
    const size_t paletteCount = layout.bpp == 4 ? 16u : layout.bpp == 8 ? 256u : 0u;
    for (size_t index = 0; index < paletteCount; ++index) {
        const size_t nativeIndex = layout.bpp == 8
            ? (index & 0xE7u) | ((index & 0x08u) << 1u) | ((index & 0x10u) >> 1u)
            : index;
        const size_t source = paletteStart + nativeIndex * 4u;
        const uint8_t alpha = bytes[source + 3u];
        palette[index] = {bytes[source], bytes[source + 1u], bytes[source + 2u],
            uint8_t(std::min(255u, unsigned(alpha) * 255u / 128u))};
        rawAlpha[index] = alpha;
    }
    for (unsigned level = 0; level < layout.mipCount; ++level) {
        RgbaMipLevel mip;
        mip.width = std::max(1, layout.width >> level);
        mip.height = std::max(1, layout.height >> level);
        const size_t pixelCount = size_t(mip.width) * size_t(mip.height);
        const size_t rasterBytes = (pixelCount * size_t(layout.bpp) + 7u) / 8u;
        const bool swizzled = (unsigned(layout.swizzleMask) & (1u << level)) != 0;
        mip.rgba.resize(pixelCount * 4u);
        mip.ps2Alpha.resize(pixelCount);
        if (layout.bpp == 4) {
            if (swizzled) decodeDirectIndexedTextureMip<true, true>(bytes, dataStart, palette, rawAlpha, mip);
            else decodeDirectIndexedTextureMip<true, false>(bytes, dataStart, palette, rawAlpha, mip);
        } else if (layout.bpp == 8) {
            if (swizzled) decodeDirectIndexedTextureMip<false, true>(bytes, dataStart, palette, rawAlpha, mip);
            else decodeDirectIndexedTextureMip<false, false>(bytes, dataStart, palette, rawAlpha, mip);
        } else if (layout.bpp == 16) {
            mip.ps2FiveBitColor = true;
            for (int y = 0; y < mip.height; ++y) {
                for (int x = 0; x < mip.width; ++x) {
                    const size_t source = dataStart + (size_t(y) * size_t(mip.width) + size_t(x)) * 2u;
                    const uint16_t value = readU16(bytes, source);
                    writeDirectTexturePixel(mip, x, y,
                        uint8_t((value & 31u) * 255u / 31u),
                        uint8_t(((value >> 5u) & 31u) * 255u / 31u),
                        uint8_t(((value >> 10u) & 31u) * 255u / 31u),
                        value & 0x8000u ? 128u : 0u);
                }
            }
        } else if (layout.bpp == 32) {
            for (int y = 0; y < mip.height; ++y) {
                for (int x = 0; x < mip.width; ++x) {
                    const size_t source = dataStart + (size_t(y) * size_t(mip.width) + size_t(x)) * 4u;
                    writeDirectTexturePixel(mip, x, y,
                        bytes[source], bytes[source + 1u], bytes[source + 2u], bytes[source + 3u]);
                }
            }
        } else return false;
        if (level == 0) {
            outTexture.rgba = std::move(mip.rgba);
            outTexture.ps2Alpha = std::move(mip.ps2Alpha);
            outTexture.ps2FiveBitColor = mip.ps2FiveBitColor;
        } else outTexture.mipLevels.push_back(std::move(mip));
        dataStart += rasterBytes;
    }
    return true;
}

static bool decodeLegacyTextureReference(
    const std::vector<uint8_t>& bytes,
    size_t start,
    size_t end,
    StorylandDirectTextureResource& outTexture
) {
    if (end > bytes.size()) end = bytes.size();
    if (start + 64 >= end || end - start > 32u * 1024u * 1024u) return false;
    size_t indexBytes = end - start - 64u;
    size_t pixels = indexBytes * 2u;
    int chosenW = 0, chosenH = 0;
    const int dims[] = {16, 32, 64, 128, 256, 512, 1024};
    for (int width : dims) {
        if (pixels % size_t(width) != 0) continue;
        size_t height = pixels / size_t(width);
        if (height > 1024) continue;
        bool supportedHeight = std::find(std::begin(dims), std::end(dims), int(height)) != std::end(dims);
        if (!supportedHeight) continue;
        if (chosenW == 0 || std::abs(width - int(height)) < std::abs(chosenW - chosenH)) {
            chosenW = width;
            chosenH = int(height);
        }
    }
    if (chosenW <= 0 || chosenH <= 0) return false;
    if (!directRasterLooksUseful(bytes, start, indexBytes) || !directPaletteLooksUseful(bytes, end - 64u, 64u)) return false;

    std::vector<uint8_t> indices = directTextureExpandNibblesLoFirst(bytes.data() + start, indexBytes, pixels);
    indices = directTextureUnswizzlePs2Indices(indices, chosenW, chosenH);
    outTexture.headerOffset = uint32_t(start);
    outTexture.dataOffset = uint32_t(start);
    outTexture.width = chosenW;
    outTexture.height = chosenH;
    outTexture.bpp = 4;
    outTexture.legacyRaw4bpp = true;
    outTexture.mipLevels.clear();
    outTexture.ps2FiveBitColor = false;
    outTexture.ps2Alpha.resize(size_t(chosenW) * size_t(chosenH));
    outTexture.rgba.assign(size_t(chosenW) * size_t(chosenH) * 4u, 255);
    size_t palette = end - 64u;
    for (int y = 0; y < chosenH; ++y) {
        for (int x = 0; x < chosenW; ++x) {
            size_t pixel = size_t(y) * size_t(chosenW) + size_t(x);
            size_t pal = palette + size_t(indices[pixel] & 0x0Fu) * 4u;
            writeDirectTexturePixel(outTexture, x, y,
                bytes[pal], bytes[pal + 1], bytes[pal + 2], bytes[pal + 3]);
        }
    }
    return true;
}

}

void StorylandArchiveBrowser::clear() {
    originalHydrantMeshes.clear();
    pumpkinTextureIndex = SIZE_MAX;
    nativeScenery = false;
    currentImgPath.clear();
    currentLvzPath.clear();
    currentImgSize = 0;
    currentLevelSummary.clear();
    worldPacketError.clear();
    currentImgKind = StorylandImgKind::None;
    currentLvzBytes.clear();
    currentImgBytes.clear();
    archiveEntries.clear();
    worldPlacements.clear();
    worldSectors.clear();
    compiledSectorLod=false;
    lcsNativeSectorSelection=false;
    worldBuildingSwaps.clear();
    lcsPlacementConditions.clear();lcsSectorConditions.clear();lcsWorldLayout=false;lcsPspWorldLayout=false;
    decodedWorldMeshKeys.clear();
    resetBuildingSwaps();
    worldMeshCache.clear();
    pspWorldMeshPreview = false;
    masterMeshResourceIdCache.clear();
    directTextureCache.clear();
    imgResourceRowCache.clear();
    resourceResolutionCache.clear();
    archiveNameOverrides.clear();
    masterResourceNameOverrides.clear();
    verifiedWorldResourceNames.clear();
}

bool StorylandArchiveBrowser::readWholeFile(const std::wstring& path, std::vector<uint8_t>& outBytes, std::string& errorMessage) const {
    FILE* file = nullptr;
#ifdef _WIN32
    if (_wfopen_s(&file, path.c_str(), L"rb") != 0 || file == nullptr) {
        errorMessage = "Could not open file.";
        return false;
    }
    if (_fseeki64(file, 0, SEEK_END) != 0) {
        fclose(file);
        errorMessage = "Could not seek file.";
        return false;
    }
    const __int64 signedFileSize = _ftelli64(file);
    if (signedFileSize < 0 || _fseeki64(file, 0, SEEK_SET) != 0) {
        fclose(file);
        errorMessage = "Could not read file size.";
        return false;
    }
    const uint64_t fileSize = static_cast<uint64_t>(signedFileSize);
#else
    file = fopen(std::filesystem::path(path).u8string().c_str(), "rb");
    if (file == nullptr) {
        errorMessage = "Could not open file.";
        return false;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        errorMessage = "Could not seek file.";
        return false;
    }
    const long signedFileSize = ftell(file);
    if (signedFileSize < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        errorMessage = "Could not read file size.";
        return false;
    }
    const uint64_t fileSize = static_cast<uint64_t>(signedFileSize);
#endif

    if (fileSize > STORYLAND_MAX_ARCHIVE_FILE_BYTES || fileSize > uint64_t((std::numeric_limits<size_t>::max)())) {
        fclose(file);
        errorMessage = "File is too large to load safely.";
        return false;
    }

    outBytes.assign(static_cast<size_t>(fileSize), uint8_t(0));
    if (!outBytes.empty()) {
        const size_t readCount = fread(outBytes.data(), 1, outBytes.size(), file);
        if (readCount != outBytes.size()) {
            fclose(file);
            outBytes.clear();
            errorMessage = "Could not read complete file.";
            return false;
        }
    }

    fclose(file);
    return true;
}


bool StorylandArchiveBrowser::writeWholeFile(const std::wstring& path, const std::vector<uint8_t>& bytes, std::string& errorMessage) const {
    if (path.empty()) {
        errorMessage = "Output path is empty.";
        return false;
    }

    std::error_code fsError;
    std::filesystem::path outputPath(path);
    std::filesystem::path parentPath = outputPath.parent_path();
    if (!parentPath.empty() && !std::filesystem::exists(parentPath, fsError)) {
        fsError.clear();
        if (!std::filesystem::create_directories(parentPath, fsError) && fsError) {
            errorMessage =
                "Could not create output directory:\r\n" +
                narrowForMessage(parentPath.wstring()) +
                "\r\nReason: " + fsError.message();
            return false;
        }
    }

#ifdef _WIN32
    DWORD existingAttributes = GetFileAttributesW(path.c_str());
    if (existingAttributes != INVALID_FILE_ATTRIBUTES && (existingAttributes & FILE_ATTRIBUTE_READONLY)) {
        SetFileAttributesW(path.c_str(), existingAttributes & ~FILE_ATTRIBUTE_READONLY);
    }

    HANDLE file = CreateFileW(
        path.c_str(),
        GENERIC_WRITE,
        FILE_SHARE_READ,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (file == INVALID_HANDLE_VALUE) {
        DWORD errorCode = GetLastError();
        errorMessage =
            "Could not open output file:\r\n" +
            narrowForMessage(path) +
            "\r\nReason: " + windowsErrorMessage(errorCode) +
            "\r\n\r\nMost common causes: the file is open/locked by another program, the folder is read-only/protected, "
            "or the current output path is invalid.";
        return false;
    }

    uint64_t writtenTotal = 0;
    while (writtenTotal < bytes.size()) {
        DWORD chunkSize = DWORD(std::min<uint64_t>(bytes.size() - writtenTotal, 64ull * 1024ull * 1024ull));
        DWORD writtenNow = 0;
        BOOL ok = WriteFile(
            file,
            bytes.data() + writtenTotal,
            chunkSize,
            &writtenNow,
            nullptr
        );

        if (!ok || writtenNow != chunkSize) {
            DWORD errorCode = GetLastError();
            CloseHandle(file);
            errorMessage =
                "Could not write complete output file:\r\n" +
                narrowForMessage(path) +
                "\r\nWritten bytes: " + std::to_string(writtenTotal + writtenNow) +
                " / " + std::to_string(bytes.size()) +
                "\r\nReason: " + windowsErrorMessage(errorCode);
            return false;
        }

        writtenTotal += writtenNow;
    }

    if (!FlushFileBuffers(file)) {
        DWORD errorCode = GetLastError();
        CloseHandle(file);
        errorMessage =
            "Could not flush output file:\r\n" +
            narrowForMessage(path) +
            "\r\nReason: " + windowsErrorMessage(errorCode);
        return false;
    }

    CloseHandle(file);
    return true;
#else
    FILE* file = fopen(std::filesystem::path(path).u8string().c_str(), "wb");
    if (file == nullptr) {
        errorMessage =
            "Could not open output file:\r\n" +
            narrowForMessage(path) +
            "\r\nReason: " + std::strerror(errno);
        return false;
    }

    if (!bytes.empty()) {
        size_t written = fwrite(bytes.data(), 1, bytes.size(), file);
        if (written != bytes.size()) {
            fclose(file);
            errorMessage =
                "Could not write complete output file:\r\n" +
                narrowForMessage(path) +
                "\r\nWritten bytes: " + std::to_string(written) +
                " / " + std::to_string(bytes.size()) +
                "\r\nReason: " + std::strerror(errno);
            return false;
        }
    }

    fclose(file);
    return true;
#endif
}


bool StorylandArchiveBrowser::inflateLvzBytes(
    const std::vector<uint8_t>& packed,
    std::vector<uint8_t>& unpacked,
    std::string& errorMessage
) const {
    unpacked.clear();
    errorMessage.clear();
    if (packed.empty()) {
        errorMessage = "LVZ is empty.";
        return false;
    }

    if (packed.size() >= 4 &&
        packed[0] == 'D' && packed[1] == 'L' && packed[2] == 'R' && packed[3] == 'W') {
        if (packed.size() > STORYLAND_MAX_LVZ_INFLATED_BYTES) {
            errorMessage = "LVZ is too large (1 GiB limit).";
            return false;
        }
        unpacked = packed;
        return true;
    }

    auto hasZlibHeader = [&packed](size_t offset) {
        if (offset > packed.size() || packed.size() - offset < 2) return false;
        const unsigned cmf = packed[offset];
        const unsigned flg = packed[offset + 1];
        return (cmf & 0x0Fu) == 8u && (cmf >> 4u) <= 7u &&
               ((cmf << 8u) | flg) % 31u == 0u;
    };

    size_t startOffset = 0;
    if (!hasZlibHeader(0)) {
        if (hasZlibHeader(4)) {
            startOffset = 4;
        } else {
            errorMessage = "LVZ has no valid zlib header. The file may be damaged or not an LVZ.";
            return false;
        }
    }

    z_stream stream = {};
    int status = inflateInit(&stream);
    if (status != Z_OK) {
        errorMessage = "Couldn't start the LVZ decompressor (" + std::to_string(status) + ").";
        return false;
    }

    std::array<uint8_t, 65536> buffer{};
    size_t inputOffset = startOffset;
    while (status != Z_STREAM_END) {
        if (stream.avail_in == 0u && inputOffset < packed.size()) {
            const size_t available = packed.size() - inputOffset;
            const size_t feed = std::min<size_t>(available, (std::numeric_limits<uInt>::max)());
            stream.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(packed.data() + inputOffset));
            stream.avail_in = static_cast<uInt>(feed);
            inputOffset += feed;
        }

        stream.next_out = reinterpret_cast<Bytef*>(buffer.data());
        stream.avail_out = static_cast<uInt>(buffer.size());
        const uLong previousInput = stream.total_in;
        const uLong previousOutput = stream.total_out;
        status = inflate(&stream, Z_NO_FLUSH);

        const size_t produced = buffer.size() - size_t(stream.avail_out);
        if (produced != 0u) {
            if (produced > STORYLAND_MAX_LVZ_INFLATED_BYTES ||
                unpacked.size() > STORYLAND_MAX_LVZ_INFLATED_BYTES - produced) {
                inflateEnd(&stream);
                unpacked.clear();
                errorMessage = "LVZ is too large after unpacking (1 GiB limit).";
                return false;
            }
            unpacked.insert(unpacked.end(), buffer.data(), buffer.data() + produced);
        }

        if (status != Z_OK && status != Z_STREAM_END) {
            const std::string detail = stream.msg ? stream.msg : zError(status);
            const size_t failedAt = inputOffset - size_t(stream.avail_in);
            inflateEnd(&stream);
            unpacked.clear();
            errorMessage = "Can't unpack LVZ at byte " + std::to_string(failedAt) +
                " (zlib " + std::to_string(status) + ": " + detail + ").";
            return false;
        }

        const bool advanced = stream.total_in != previousInput || stream.total_out != previousOutput;
        if (status != Z_STREAM_END && !advanced && stream.avail_in == 0u && inputOffset == packed.size()) {
            inflateEnd(&stream);
            unpacked.clear();
            errorMessage = "LVZ ended before it was fully unpacked. Check the original file.";
            return false;
        }
    }

    inflateEnd(&stream);
    if (unpacked.empty()) {
        errorMessage = "LVZ is empty after unpacking.";
        return false;
    }
    return true;
}

bool StorylandArchiveBrowser::deflateLvzBytes(const std::vector<uint8_t>& unpacked, std::vector<uint8_t>& packed, std::string& errorMessage) const {
    packed.clear();
    if (unpacked.empty()) {
        errorMessage = "LVZ input is empty.";
        return false;
    }
    if (unpacked.size() > STORYLAND_MAX_LVZ_INFLATED_BYTES) {
        errorMessage = "LVZ input exceeds the safe 1 GiB limit.";
        return false;
    }

    z_stream stream = {};
    int status = deflateInit(&stream, Z_BEST_COMPRESSION);
    if (status != Z_OK) {
        errorMessage = "Could not start compressing the LVZ file.";
        return false;
    }

    std::array<uint8_t, 65536> temp{};
    size_t inputOffset = 0;
    bool finishing = false;
    while (status != Z_STREAM_END) {
        if (!finishing && stream.avail_in == 0u && inputOffset < unpacked.size()) {
            const size_t feed = std::min<size_t>(unpacked.size() - inputOffset, (std::numeric_limits<uInt>::max)());
            stream.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(unpacked.data() + inputOffset));
            stream.avail_in = static_cast<uInt>(feed);
            inputOffset += feed;
        }
        if (stream.avail_in == 0u && inputOffset >= unpacked.size()) finishing = true;

        stream.next_out = reinterpret_cast<Bytef*>(temp.data());
        stream.avail_out = static_cast<uInt>(temp.size());
        status = deflate(&stream, finishing ? Z_FINISH : Z_NO_FLUSH);
        if (status != Z_OK && status != Z_STREAM_END) {
            deflateEnd(&stream);
            packed.clear();
            errorMessage = "Could not compress the LVZ file.";
            return false;
        }

        const size_t produced = temp.size() - static_cast<size_t>(stream.avail_out);
        if (produced != 0u) packed.insert(packed.end(), temp.data(), temp.data() + produced);
        if (packed.size() > STORYLAND_MAX_ARCHIVE_FILE_BYTES) {
            deflateEnd(&stream);
            packed.clear();
            errorMessage = "Compressed LVZ exceeds the safe file limit.";
            return false;
        }
    }

    deflateEnd(&stream);
    if (packed.empty()) {
        errorMessage = "Compressing the LVZ file produced no data.";
        return false;
    }
    return true;
}


bool StorylandArchiveBrowser::autoFindCompanionImgForLvz(const std::wstring& lvzPath, std::wstring& outImgPath) {
    std::error_code ec;
    std::filesystem::path lvz(lvzPath);
    std::filesystem::path folder = lvz.parent_path();
    std::wstring stem = lvz.stem().wstring();

    std::vector<std::filesystem::path> candidates;
    candidates.push_back(folder / (stem + L".img"));
    candidates.push_back(folder / (stem + L".IMG"));
    for (const auto& base : {folder, folder.parent_path(), folder.parent_path().parent_path()}) {
        if (base.empty()) continue;
        for (const wchar_t* imageFolder : {L"IMG", L"img", L"IMAGES", L"images"}) {
            candidates.push_back(base / imageFolder / (stem + L".img"));
            candidates.push_back(base / imageFolder / (stem + L".IMG"));
        }
    }

    for (const auto& candidate : candidates) {
        if (std::filesystem::exists(candidate, ec) && std::filesystem::is_regular_file(candidate, ec)) {
            outImgPath = candidate.wstring();
            return true;
        }
    }

    for (const auto& item : std::filesystem::directory_iterator(folder, ec)) {
        if (ec) break;
        if (!item.is_regular_file(ec)) continue;
        if (getExtensionLower(item.path().wstring()) == L".img") {
            if (lowerWide(item.path().stem().wstring()) == lowerWide(stem)) {
                outImgPath = item.path().wstring();
                return true;
            }
        }
    }

    std::filesystem::path renamedMatch;
    const auto canonical=storylandAreaStem(stem);
    if(canonical==L"mainla"||canonical==L"beach"||canonical==L"mall") {
        ec.clear();
        for(const auto& item:std::filesystem::directory_iterator(folder,ec)) {
            if(ec)break;
            if(!item.is_regular_file(ec)||getExtensionLower(item.path().wstring())!=L".img")continue;
            if(storylandAreaStem(item.path().stem().wstring())!=canonical)continue;
            if(!renamedMatch.empty())return false;
            renamedMatch=item.path();
        }
        if(!renamedMatch.empty()) {outImgPath=renamedMatch.wstring();return true;}
    }
    return false;
}

bool StorylandArchiveBrowser::autoFindCompanionLvzForImg(const std::wstring& imgPath, std::wstring& outLvzPath) const {
    std::error_code ec;
    std::filesystem::path img(imgPath);
    std::filesystem::path folder = img.parent_path();
    std::wstring stem = img.stem().wstring();

    std::vector<std::filesystem::path> candidates;
    candidates.push_back(folder / (stem + L".lvz"));
    candidates.push_back(folder / (stem + L".LVZ"));
    for (const auto& base : {folder, folder.parent_path(), folder.parent_path().parent_path()}) {
        if (base.empty()) continue;
        for (const wchar_t* lvzFolder : {L"LVZ", L"lvz", L"LEVELS", L"levels"}) {
            candidates.push_back(base / lvzFolder / (stem + L".lvz"));
            candidates.push_back(base / lvzFolder / (stem + L".LVZ"));
        }
    }

    for (const auto& candidate : candidates) {
        if (std::filesystem::exists(candidate, ec) && std::filesystem::is_regular_file(candidate, ec)) {
            outLvzPath = candidate.wstring();
            return true;
        }
    }

    for (const auto& item : std::filesystem::directory_iterator(folder, ec)) {
        if (ec) break;
        if (!item.is_regular_file(ec)) continue;
        if (getExtensionLower(item.path().wstring()) == L".lvz") {
            if (lowerWide(item.path().stem().wstring()) == lowerWide(stem)) {
                outLvzPath = item.path().wstring();
                return true;
            }
        }
    }

    const auto canonical=storylandAreaStem(stem);
    std::filesystem::path renamedMatch;
    if(canonical==L"mainla"||canonical==L"beach"||canonical==L"mall") {
        ec.clear();
        for(const auto& item:std::filesystem::directory_iterator(folder,ec)) {
            if(ec)break;
            if(!item.is_regular_file(ec)||getExtensionLower(item.path().wstring())!=L".lvz")continue;
            if(storylandAreaStem(item.path().stem().wstring())!=canonical)continue;
            if(!renamedMatch.empty())return false;
            renamedMatch=item.path();
        }
        if(!renamedMatch.empty()) {outLvzPath=renamedMatch.wstring();return true;}
    }
    return false;
}


void StorylandArchiveBrowser::buildDirectTexturesFromLvz() {
    directTextureCache.clear();

    std::vector<std::pair<uint32_t, uint32_t>> textureSectorRows;
    const bool haveTextureSectorRows = readSectorRowsFromLvz(currentLvzBytes, textureSectorRows);
    const bool wide=nativeWorldUses64BitPointers();
    const bool lcsTextures = lcsPspWorldLayout || (haveTextureSectorRows && textureSectorRows.size() == 47u);
    const char* standaloneTextureExtension = lcsTextures ? ".chk" : ".xtx";

    std::set<StorylandTextureStorageKey> seenHeaders;
    std::set<std::pair<StorylandTextureStorageKey,int32_t>> seenBindings;
    std::map<StorylandTextureStorageKey,size_t> decodedHeaders;
    std::vector<std::pair<int32_t, uint32_t>> legacyTextureReferences;
    std::vector<uint32_t> masterAllocationStarts;
    size_t masterTextureDataEnd = currentLvzBytes.size();

    // Deduplicate each raster before retaining it, bounding peak decode memory.
    std::map<size_t, std::vector<size_t>> rastersByHash;
    const auto internRaster = [&](StorylandDirectTextureResource& texture) {
        const auto& pixels = std::as_const(texture).rgba;
        if (pixels.empty()) return;
        const size_t hash = std::hash<std::string_view>{}(std::string_view(
            reinterpret_cast<const char*>(pixels.data()), pixels.size()));
        auto& candidates = rastersByHash[hash];
        for (const size_t previous : candidates) {
            const auto& existing = std::as_const(directTextureCache)[previous];
            if (storylandSameDirectTextureImage(texture, existing)) {
                texture.rgba = existing.rgba;
                texture.mipLevels = existing.mipLevels;
                texture.ps2Alpha = existing.ps2Alpha;
                return;
            }
        }
        candidates.push_back(directTextureCache.size());
    };

    auto appendTexture = [&](const std::vector<uint8_t>& bytes, size_t offset, size_t baseStart, size_t baseEnd,
                             const char* prefix, int32_t materialId, const char* source,
                             int32_t scopeCellX = 0, int32_t scopeCellY = 0, bool hasScopeCell = false, bool omittedWorldHeader = false, bool lcsHeader = false) {
        const auto key=storylandTextureStorageKey(&bytes==&currentImgBytes,baseStart,offset);
        if (materialId >= 0) {
            if (seenBindings.find({key, materialId}) != seenBindings.end()) return;
        } else if (seenHeaders.find(key) != seenHeaders.end()) {
            return;
        }

        StorylandDirectTextureResource texture;
        const auto decoded = decodedHeaders.find(key);
        if (decoded != decodedHeaders.end()) texture = directTextureCache[decoded->second];
        else if (!decodeDirectTexture(bytes, offset, baseStart, baseEnd, texture, omittedWorldHeader, lcsHeader, lcsPspWorldLayout)) return;

        texture.index = uint32_t(directTextureCache.size());
        texture.materialId = materialId;
        texture.storedInImg = (&bytes == &currentImgBytes);
        texture.baseOffset = uint32_t(baseStart);
        texture.scopeCellX = scopeCellX;
        texture.scopeCellY = scopeCellY;
        texture.hasScopeCell = hasScopeCell;
        texture.source = source != nullptr ? source : "scan";
        if (materialId >= 0) texture.name = "texture" + std::to_string(materialId) + standaloneTextureExtension;
        else texture.name = "texture" + std::to_string(texture.index) + standaloneTextureExtension;

        if (decoded == decodedHeaders.end()) internRaster(texture);
        directTextureCache.push_back(std::move(texture));
        decodedHeaders.emplace(key,directTextureCache.size()-1u);
        seenHeaders.insert(key);
        if (materialId >= 0) seenBindings.insert({key, materialId});
    };

    // Retail master WRLD Resource[] recovery.  The Resource[] count is stored
    // after the game-specific sector directory; +0x14 is the relocation-entry
    // count and must not be used as a resource count.
    StorylandMasterResourceTableInfo masterTableInfo;
    if (locateMasterResourceTable(currentLvzBytes, masterTableInfo)) {
        const uint32_t table = masterTableInfo.tableOffset;
        const uint32_t count = masterTableInfo.count;
        const uint32_t stride = masterTableInfo.stride;
        masterTextureDataEnd = masterTableInfo.dataEnd;

        for (uint32_t i = 0; i < count; ++i) {
            const size_t row = size_t(table) + size_t(i) * stride;
            const uint32_t pointer = readWorldPointer(currentLvzBytes, row,masterTableInfo.stride==24u);
            if (pointer < 0x40u || uint64_t(pointer) + 16ull > masterTableInfo.dataEnd) continue;

            masterAllocationStarts.push_back(pointer);
            appendTexture(currentLvzBytes, pointer, 0, masterTableInfo.dataEnd,
                          "lvz_res_texture", int32_t(i), "master Resource[]", 0, 0, false, false, lcsTextures);

            // LCS records already contain their raster pointer and flags.
            // The raster pointer is not a TEX_REF to another texture header.
            if (lcsTextures || (!directTextureCache.empty() &&
                directTextureCache.back().headerOffset == pointer &&
                !directTextureCache.back().storedInImg && directTextureCache.back().pspRaster)) continue;

            // TEX_REF rows point at a shared texture record and retain the
            // referring Resource[] index as the material binding id.
            const uint32_t referenced = readU32(currentLvzBytes, pointer);
            if (referenced >= 0x40u && uint64_t(referenced) + 16ull <= masterTableInfo.dataEnd) {
                if (looksLikeDirectLvzTextureCandidate(currentLvzBytes, referenced, 0, masterTableInfo.dataEnd)) {
                    appendTexture(currentLvzBytes, referenced, 0, masterTableInfo.dataEnd,
                                  "lvz_ref_texture", int32_t(i), "master Resource[] TEX_REF");
                } else {
                    legacyTextureReferences.push_back({int32_t(i), referenced});
                }
            }
        }
    }

    if (!legacyTextureReferences.empty()) {
        std::vector<uint32_t> starts = masterAllocationStarts;
        for (const auto& reference : legacyTextureReferences) starts.push_back(reference.second);
        std::sort(starts.begin(), starts.end());
        starts.erase(std::unique(starts.begin(), starts.end()), starts.end());
        for (const auto& reference : legacyTextureReferences) {
            uint32_t materialId = uint32_t(reference.first);
            uint32_t start = reference.second;
            auto next = std::upper_bound(starts.begin(), starts.end(), start);
            size_t end = next == starts.end() ? masterTextureDataEnd : size_t(*next);
            StorylandDirectTextureResource texture;
            if (!decodeLegacyTextureReference(currentLvzBytes, start, end, texture)) continue;
            texture.index = uint32_t(directTextureCache.size());
            texture.materialId = int32_t(materialId);
            texture.storedInImg = false;
            texture.baseOffset = 0u;
            texture.storageBytes = uint32_t((size_t(texture.width) * size_t(texture.height) + 1u) / 2u + 64u);
            texture.source = "master Resource[] TEX_REF legacy 4bpp";
            texture.name = "texture" + std::to_string(materialId) + standaloneTextureExtension;
            internRaster(texture);
        directTextureCache.push_back(std::move(texture));
        }
    }

    // Slave WRLD Resource[] bindings are independent of the master/AREA pools.
    std::vector<StorylandWorldSector> textureContainers = worldSectors;
    std::set<uint64_t> textureContainerStarts;
    for (const auto& sector : worldSectors) textureContainerStarts.insert(sector.imgOffset);
    for (size_t header = 0x20u; header + 0x20u <= currentLvzBytes.size(); header += 4u) {
        if (readU32(currentLvzBytes, header) != WRLD_IDENT) continue;
        const uint32_t size = readU32(currentLvzBytes, header + 8u);
        const uint32_t dataEnd = readU32(currentLvzBytes, header + 12u);
        const uint32_t reloc = readU32(currentLvzBytes, header + 16u);
        const uint32_t relocCount = readU32(currentLvzBytes, header + 20u);
        const uint64_t base = readU32(currentLvzBytes, header + 24u);
        if (size < 0x28u || size > 0x04000000u || dataEnd < 0x20u || dataEnd > size ||
            reloc < dataEnd || uint64_t(reloc) + uint64_t(relocCount) * 4u > size ||
            base + size - 0x20u > currentImgBytes.size()) continue;
        if (!textureContainerStarts.insert(base).second) continue;
        StorylandWorldSector sector;
        sector.sectorIndex = 0xB0000000u + uint32_t(header);
        sector.imgOffset = base; sector.byteSize = dataEnd - 0x20u;
        textureContainers.push_back(sector);
    }
    for (const auto& sector : textureContainers) {
        const size_t base = size_t(sector.imgOffset);
        const size_t end = size_t(std::min<uint64_t>(currentImgBytes.size(), sector.imgOffset + sector.byteSize));
        if (base + 8u > end) continue;
        const uint32_t pointer = readWorldPointer(currentImgBytes, base,wide);
        const uint32_t count = readU16(currentImgBytes, base + (wide?8u:4u));
        const size_t stride = wide?16u:8u; // OverlayResource is {id, pointer} in both games.
        if (pointer < 0x20u || count == 0u || count > 4096u) continue;
        const uint64_t table64 = uint64_t(base) + pointer - 0x20u;
        if (table64 < base || table64 + uint64_t(count) * stride > end) continue;
        const size_t table = size_t(table64);
        std::vector<std::pair<int32_t, size_t>> bindings;
        std::vector<size_t> starts;
        for (uint32_t index = 0; index < count; ++index) {
            const size_t row = table + size_t(index) * stride;
            const int32_t id = readI32(currentImgBytes, row + (stride == 8u ? 0u : 8u));
            const uint32_t resourcePointer = readWorldPointer(currentImgBytes, row + (stride == 8u ? 4u : 0u),wide);
            if (id < 0 || resourcePointer < 0x20u) continue;
            const uint64_t offset = uint64_t(base) + resourcePointer - 0x20u;
            if (offset < base || offset + 4u > end || (offset & 3u) != 0u) continue;
            bindings.push_back({id, size_t(offset)});
            starts.push_back(size_t(offset));
        }
        std::sort(starts.begin(), starts.end());
        starts.erase(std::unique(starts.begin(), starts.end()), starts.end());
        for (const auto& binding : bindings) {
            const auto next = std::upper_bound(starts.begin(), starts.end(), binding.second);
            const size_t allocationEnd = next == starts.end() ? end : *next;
            const size_t before = directTextureCache.size();
            // Slave pointers include the 0x20-byte header omitted from IMG.
            // Raster pointers use the same omitted-header coordinate system.
            appendTexture(currentImgBytes, binding.second, base, allocationEnd,
                          "sector_texture", binding.first, "sector Resource[]", 0, 0, false, true, lcsTextures);
            if (directTextureCache.size() > before) {
                directTextureCache.back().scopeSectorIndex = sector.sectorIndex;
            }
        }
    }

    // Bind direct textures stored in official AreaInfo[] -> AERA Resource[]
    // rows.  A raw AREA scan can decode their pixels, but only this table keeps
    // the RES id required by world-mesh materials.
    std::vector<std::tuple<uint32_t, int16_t, int16_t, uint32_t, uint32_t>> bestTextureAreas;
    int bestTextureAreaScore = -1;
    for (size_t pairOffset = 0x150; !lcsTextures && pairOffset + 8 <= std::min<size_t>(currentLvzBytes.size(), 0x508); pairOffset += 4) {
        uint32_t count = readU32(currentLvzBytes, pairOffset);
        uint32_t table = readU32(currentLvzBytes, pairOffset + 4);
        if (count == 0 || count > 1024 || table < 0x20 || uint64_t(table) + uint64_t(count) * 16ull > currentLvzBytes.size()) continue;
        std::vector<std::tuple<uint32_t, int16_t, int16_t, uint32_t, uint32_t>> areas;
        for (uint32_t i = 0; i < count; ++i) {
            size_t row = size_t(table) + size_t(i) * 16u;
            int16_t cellX = readI16(currentLvzBytes, row + 0);
            int16_t cellY = readI16(currentLvzBytes, row + 2);
            uint32_t base = readU32(currentLvzBytes, row + 4);
            uint32_t fileSize = readU32(currentLvzBytes, row + 8);
            if (fileSize < 0x28 || uint64_t(base) + fileSize > currentImgBytes.size()) continue;
            if (!isAreaIdent(readU32(currentImgBytes, base))) continue;
            areas.emplace_back(i, cellX, cellY, base, fileSize);
        }
        if (areas.size() < std::min<size_t>(count, 3u)) continue;
        int score = int(areas.size() * 1000u) - std::abs(int(count) - int(areas.size()));
        if (pairOffset == 0x2F0) score += 100;
        if (score > bestTextureAreaScore) { bestTextureAreaScore = score; bestTextureAreas = std::move(areas); }
    }
    for (const auto& area : bestTextureAreas) {
        uint32_t areaIndex, base, fileSize;
        int16_t cellX, cellY;
        std::tie(areaIndex, cellX, cellY, base, fileSize) = area;
        int32_t resourceCount = readI32(currentImgBytes, size_t(base) + 0x20);
        uint32_t resourcePointer = readU32(currentImgBytes, size_t(base) + 0x24);
        if (resourceCount <= 0 || resourceCount > 4096) continue;
        uint64_t table = uint64_t(base) + resourcePointer;
        uint32_t reloc = readU32(currentImgBytes, size_t(base) + 0x10);
        size_t dataEnd = size_t(base) + ((reloc >= 0x20 && reloc <= fileSize) ? reloc : fileSize);
        dataEnd = std::min(dataEnd, currentImgBytes.size());
        if (table + uint64_t(resourceCount) * 8ull > uint64_t(base) + fileSize) continue;

        struct AreaResourcePointer {
            int16_t resourceId = -1;
            size_t rawOffset = 0;
        };
        std::vector<AreaResourcePointer> resourcePointers;
        resourcePointers.reserve(size_t(resourceCount));
        for (int32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
            const size_t row = size_t(table) + size_t(rowIndex) * 8u;
            const int16_t resourceId = readI16(currentImgBytes, row);
            const uint32_t pointer = readU32(currentImgBytes, row + 4);
            if (resourceId < 0 || pointer < 0x20) continue;
            const size_t rawOffset = size_t(base) + size_t(pointer);
            if (rawOffset >= dataEnd) continue;
            resourcePointers.push_back({resourceId, rawOffset});
        }
        std::sort(resourcePointers.begin(), resourcePointers.end(), [](const AreaResourcePointer& a, const AreaResourcePointer& b) {
            if (a.rawOffset != b.rawOffset) return a.rawOffset < b.rawOffset;
            return a.resourceId < b.resourceId;
        });

        for (size_t pointerIndex = 0; pointerIndex < resourcePointers.size(); ++pointerIndex) {
            const int16_t resourceId = resourcePointers[pointerIndex].resourceId;
            const size_t rawOffset = resourcePointers[pointerIndex].rawOffset;
            const auto nextPointer = std::upper_bound(resourcePointers.begin(), resourcePointers.end(), rawOffset,
                [](size_t value, const AreaResourcePointer& pointer) { return value < pointer.rawOffset; });
            const size_t nextOffset = nextPointer == resourcePointers.end() ? dataEnd : nextPointer->rawOffset;
            if (rawOffset + 16u > dataEnd || nextOffset <= rawOffset) continue;

            const size_t before = directTextureCache.size();
            char prefix[64] = {};
            std::snprintf(prefix, sizeof(prefix), "aera_%04u_RES_%d_texture", areaIndex, int(resourceId));
            appendTexture(currentImgBytes, rawOffset, base, dataEnd, prefix, resourceId, "official AERA Resource[]",
                          int32_t(cellX), int32_t(cellY), true);

            // LCS PS2 AREA Resource[] tables can point directly at the indexed
            // raster+CLUT allocation instead of the VCS-style 0xCCCCCCCC runtime
            // header.  Recover that payload using the next Resource[] pointer as
            // its exact allocation boundary.  Do this only when the normal direct
            // texture decoder did not accept the resource, which keeps VCS on its
            // established path and avoids turning ordinary model payloads into
            // fake textures.
            if (lcsTextures && directTextureCache.size() == before) {
                StorylandDirectTextureResource texture;
                if (decodeLegacyTextureReference(currentImgBytes, rawOffset, nextOffset, texture)) {
                    texture.index = uint32_t(directTextureCache.size());
                    texture.materialId = int32_t(resourceId);
                    texture.storedInImg = true;
                    texture.baseOffset = base;
                    texture.scopeCellX = int32_t(cellX);
                    texture.scopeCellY = int32_t(cellY);
                    texture.hasScopeCell = true;
                    texture.storageBytes = uint32_t(std::min<size_t>(uint32_t(-1), nextOffset - rawOffset));
                    texture.source = "AERA indexed texture";
                    texture.name = "texture" + std::to_string(resourceId) + standaloneTextureExtension;
                    internRaster(texture);
        directTextureCache.push_back(std::move(texture));
                }
            }
        }
    }

    for (size_t offset = 0x40; offset + 80 <= currentLvzBytes.size(); offset += 4) {
        if (readU32(currentLvzBytes, offset) != 0xCCCCCCCCu) continue;
        appendTexture(currentLvzBytes, offset, 0, currentLvzBytes.size(), "lvz_direct_texture", -1, "unbound LVZ scan");
        if (directTextureCache.size() > 8192) break;
    }

    // VCS AREA chunks are stored in the IMG as AERA headers referenced by a
    // master-WRLD table.  Their texture blobs use the same 0xCCCCCCCC direct
    // texture header, but the data pointer is relative to the AERA chunk base.
    for (const StorylandArchiveEntry& entry : archiveEntries) {
        if (!isAreaIdent(entry.chunkIdent)) continue;
        size_t baseStart = size_t(entry.byteOffset);
        size_t baseEnd = size_t(std::min<uint64_t>(currentImgBytes.size(), entry.byteOffset + entry.byteSize));
        if (baseStart >= currentImgBytes.size() || baseStart + 0x20 > baseEnd) continue;

        char prefix[64] = {};
        std::snprintf(prefix, sizeof(prefix), "area_%04u_direct_texture", entry.index);

        for (size_t offset = baseStart + 0x20; offset + 80 <= baseEnd; offset += 4) {
            if (readU32(currentImgBytes, offset) != 0xCCCCCCCCu) continue;
            appendTexture(currentImgBytes, offset, baseStart, baseEnd, prefix, -1, "unbound AREA scan");
            if (directTextureCache.size() > 16384) break;
        }
    }
    std::map<int32_t, std::vector<size_t>> texturesByMaterial;
    for (size_t index = 0; index < directTextureCache.size(); ++index) {
        if (directTextureCache[index].materialId >= 0) {
            texturesByMaterial[directTextureCache[index].materialId].push_back(index);
        }
    }
    for (const auto& binding : texturesByMaterial) {
        const auto& first = directTextureCache[binding.second.front()];
        bool identical = true;
        for (size_t index : binding.second) {
            const auto& texture = directTextureCache[index];
            if (!storylandSameDirectTextureImage(texture, first)) {
                identical = false;
                break;
            }
        }
        for (size_t index : binding.second) directTextureCache[index].unambiguousMaterialBinding = identical;
    }

}

void StorylandArchiveBrowser::buildWorldSectorsAndPlacements() {
    worldSectors.clear();
    compiledSectorLod=false;
    lcsNativeSectorSelection=false;
    worldBuildingSwaps.clear();
    lcsPlacementConditions.clear();lcsSectorConditions.clear();lcsWorldLayout=false;lcsPspWorldLayout=false;
    resetBuildingSwaps();
    worldPlacements.clear();

    std::vector<std::pair<uint32_t, uint32_t>> rows;
    uint32_t masterOffset=0;
    if (!readSectorRowsFromLvz(currentLvzBytes, rows, &masterOffset)) return;

    int rowCount = detectWorldGameRowCount(rows.size());
    const bool wide=isLcs64WorldHeader(currentLvzBytes,masterOffset);
    const uint32_t pointerBytes=wide?8u:4u,passTableOffset=wide?16u:8u;
    const bool psp = isPspCompiledWorld(currentLvzBytes, currentImgBytes);
    const uint32_t instanceBytes=wide?120u:psp?68u:80u,matrixOffset=wide?56u:16u;
    // Do not clamp sGeomInstance.resId to the archive browser entry count here.
    // The WRLD Resource[] table index space is not the same thing as the sorted
    // browser entry index space, and clamping it made valid map rows disappear.
    uint32_t maxResourceId = 0;

    // Native managers populate Resource[] before rewriting instance visibility.
    // LCS uses the master and current WRLD overlays; VCS also has AERA chunks.
    // Serialised 0x8000 bits are initial runtime state, not permanent hiding.
    StorylandMasterResourceTableInfo nativeResources;
    const bool hasNativeResources=locateMasterResourceTable(currentLvzBytes,nativeResources);
    lcsPspWorldLayout = rowCount == 37 && psp && hasNativeResources && nativeResources.stride == 8u;
    lcsWorldLayout = rowCount == 47 || lcsPspWorldLayout;
    lcsNativeSectorSelection = lcsPspWorldLayout;
    if(rowCount==47&&!wide&&hasNativeResources&&nativeResources.stride==8u) {
        // The 22-byte PS2 material list distinguishes this path from PSP and
        // wide LCS archives, whose existing selection behavior is retained.
        for(uint32_t resource=0;resource<nativeResources.count&&!lcsNativeSectorSelection;++resource) {
            const size_t row=size_t(nativeResources.tableOffset)+size_t(resource)*nativeResources.stride;
            const uint32_t pointer=readU32(currentLvzBytes,row);
            ParsedWorldMaterialList materials;
            if(pointer>=0x40u&&pointer<nativeResources.dataEnd)
                lcsNativeSectorSelection=parseWorldMaterialList(currentLvzBytes,pointer,
                    nativeResources.dataEnd,materials,22u);
        }
    }
    compiledSectorLod=hasNativeResources&&(rowCount==37||lcsNativeSectorSelection);
    std::vector<uint8_t> masterAvailable;
    std::map<std::pair<uint32_t,uint32_t>,std::vector<uint32_t>> areaResources;
    if(compiledSectorLod) {
        masterAvailable.resize(nativeResources.count,0);
        for(uint32_t resource=0;resource<nativeResources.count;++resource) {
            const size_t row=size_t(nativeResources.tableOffset)+size_t(resource)*nativeResources.stride;
            const uint32_t pointer=readU32(currentLvzBytes,row);
            masterAvailable[resource]=pointer>=0x40u&&pointer<nativeResources.dataEnd;
        }
    }
    if(compiledSectorLod&&!lcsWorldLayout&&rowCount==37) {
        const uint32_t count=readU32(currentLvzBytes,size_t(masterOffset)+0x2F0u);
        const uint64_t table=uint64_t(masterOffset)+readU32(currentLvzBytes,size_t(masterOffset)+0x2F4u);
        if(count<=1024u&&table+uint64_t(count)*16u<=currentLvzBytes.size())
            for(uint32_t index=0;index<count;++index) {
                const size_t row=size_t(table)+size_t(index)*16u;
                const int32_t x=readI16(currentLvzBytes,row),y=readI16(currentLvzBytes,row+2u);
                const uint32_t base=readU32(currentLvzBytes,row+4u),size=readU32(currentLvzBytes,row+8u);
                if(x<0||y<0||size<0x28u||uint64_t(base)+size>currentImgBytes.size()||
                    !isAreaIdent(readU32(currentImgBytes,base)))continue;
                const uint32_t resources=readU32(currentImgBytes,size_t(base)+0x20u);
                const uint64_t entries=uint64_t(base)+readU32(currentImgBytes,size_t(base)+0x24u);
                if(resources>4096u||entries<uint64_t(base)+0x20u||
                    entries+uint64_t(resources)*8u>uint64_t(base)+size)continue;
                auto& available=areaResources[{uint32_t(x),uint32_t(y)}];
                for(uint32_t resource=0;resource<resources;++resource) {
                    const size_t entry=size_t(entries)+size_t(resource)*8u;
                    const int32_t id=readI16(currentImgBytes,entry);
                    const uint32_t pointer=readU32(currentImgBytes,entry+4u);
                    if(id>=0&&uint32_t(id)<nativeResources.count&&pointer>=0x20u&&pointer<size)
                        available.push_back(uint32_t(id));
                }
            }
        const uint32_t conditions=readU32(currentLvzBytes,size_t(masterOffset)+0x2D8u);
        const uint64_t conditionTable=uint64_t(masterOffset)+readU32(currentLvzBytes,size_t(masterOffset)+0x2DCu);
        if(conditions<=32768u&&conditionTable+uint64_t(conditions)*4u<=currentLvzBytes.size())
            for(uint32_t index=0;index<conditions;++index) {
                const size_t row=size_t(conditionTable)+size_t(index)*4u;
                const uint32_t id=readU16(currentLvzBytes,row+2u)&0x7FFFu;
                lcsPlacementConditions[id]={currentLvzBytes[row],currentLvzBytes[row+1u]};
            }
    }

    std::map<std::array<uint32_t, 17>,size_t> seenPlacements;
    struct PspPlacementIdentity {
        size_t index = 0;
        PspPlacementIntervals intervals{};
    };
    std::map<std::array<uint32_t,17>,std::vector<PspPlacementIdentity>> seenPspPlacements;
    struct LcsPlacementIdentity {
        size_t index = 0;
        StorylandWorldPositionIntervals intervals{};
    };
    std::map<std::array<uint32_t,17>,std::vector<LcsPlacementIdentity>> seenLcsPlacements;
    uint32_t sectorIndex = 0;

    const auto readLcsOverlayResources=[&](uint32_t header,const auto& append) {
        if(uint64_t(header)+0x20u>currentLvzBytes.size()||
            readU32(currentLvzBytes,header)!=WRLD_IDENT)return;
        const uint32_t size=readU32(currentLvzBytes,size_t(header)+8u);
        const uint32_t dataEnd=readU32(currentLvzBytes,size_t(header)+12u);
        const uint32_t base=readU32(currentLvzBytes,size_t(header)+24u);
        if(size<0x28u||dataEnd<0x28u||dataEnd>size||
            uint64_t(base)+size-0x20u>currentImgBytes.size())return;
        const uint32_t pointer=readU32(currentImgBytes,base);
        const uint32_t count=readU16(currentImgBytes,size_t(base)+4u);
        const uint64_t table=uint64_t(base)+pointer-0x20u;
        const uint64_t end=uint64_t(base)+dataEnd-0x20u;
        if(pointer<0x20u||count>4096u||table+uint64_t(count)*8u>end)return;
        for(uint32_t index=0;index<count;++index) {
            const size_t row=size_t(table)+size_t(index)*8u;
            const uint32_t resource=readU32(currentImgBytes,row);
            const uint32_t payload=readU32(currentImgBytes,row+4u);
            if(resource<nativeResources.count&&payload>=0x20u&&
                uint64_t(base)+payload-0x20u<end)append(resource);
        }
    };

    const auto parseSector = [&](uint32_t headerAddress, uint32_t sectorX, uint32_t sectorY,
        float originX, float originY, float originZ, bool conditional=false, uint8_t group=0, uint8_t state=0) {
        uint32_t fileSize = readU32(currentLvzBytes, headerAddress + 0x08);
        uint32_t globalTab = readU32(currentLvzBytes, headerAddress + 0x18);
        if (fileSize < 0x20) return;
        if (globalTab >= currentImgBytes.size()) return;

        uint64_t sectorEnd = uint64_t(globalTab) + uint64_t(fileSize - 0x20u);
        if (sectorEnd > currentImgBytes.size()) sectorEnd = currentImgBytes.size();
        if (sectorEnd <= globalTab + 0x30u) return;

        StorylandWorldSector sector;
        sector.conditional=conditional;sector.swapGroup=group;sector.swapState=state;
        sector.sectorIndex = sectorIndex;
        sector.sectorX = sectorX;
        sector.sectorY = sectorY;
        sector.headerOffset = headerAddress;
        sector.imgOffset = globalTab;
        sector.byteSize = uint64_t(fileSize - 0x20u);
        sector.originX = originX;
        sector.originY = originY;
        sector.originZ = originZ;
        worldSectors.push_back(sector);

        int passCount = lcsWorldLayout ? 8 : 9;
        if (globalTab + passTableOffset + uint32_t(passCount) * pointerBytes > currentImgBytes.size()) {
            sectorIndex++;
            return;
        }

        std::vector<uint32_t> passPointers;
        passPointers.reserve(size_t(passCount));
        bool validPointers = true;
        for (int passIndex = 0; passIndex < passCount; ++passIndex) {
            uint32_t pointer = readWorldPointer(currentImgBytes, globalTab + passTableOffset + uint32_t(passIndex) * pointerBytes,wide);
            if (pointer < 0x20 || (pointer & 3u) != 0) validPointers = false;
            if (!passPointers.empty() && pointer < passPointers.back()) validPointers = false;
            if((wide||psp)&&!passPointers.empty()&&(pointer-passPointers.back())%instanceBytes!=0u)validPointers=false;
            if (uint64_t(globalTab) + uint64_t(pointer) - 0x20ull > sectorEnd) validPointers = false;
            passPointers.push_back(pointer);
        }

        if (!validPointers) {
            sectorIndex++;
            return;
        }

        std::vector<uint8_t> available=masterAvailable;
        std::map<uint32_t,std::vector<WorldSwapCondition>> conditionalResources;
        if(compiledSectorLod) {
            const auto area=areaResources.find({sectorX/3u,sectorY/3u});
            if(area!=areaResources.end())for(uint32_t id:area->second)available[id]=1;
            const uint32_t pointer=readU32(currentImgBytes,globalTab);
            const uint32_t count=readU16(currentImgBytes,size_t(globalTab)+4u);
            const uint64_t entries=uint64_t(globalTab)+pointer-0x20u;
            if(pointer>=0x20u&&count<=4096u&&entries>=globalTab&&entries+uint64_t(count)*8u<=sectorEnd)
                for(uint32_t index=0;index<count;++index) {
                    const size_t row=size_t(entries)+size_t(index)*8u;
                    const uint32_t id=readU32(currentImgBytes,row),resource=readU32(currentImgBytes,row+4u);
                    if(id<available.size()&&resource>=0x20u&&uint64_t(globalTab)+resource-0x20u<sectorEnd)
                        available[id]=1;
                }
            if(lcsNativeSectorSelection) {
                const uint32_t conditionCount=readU16(currentImgBytes,size_t(globalTab)+0x28u);
                const uint32_t conditionPointer=readU32(currentImgBytes,size_t(globalTab)+0x2Cu);
                const uint64_t conditionTable=uint64_t(globalTab)+conditionPointer-0x20u;
                if(conditionPointer>=0x20u&&conditionCount<=32768u&&
                    conditionTable+uint64_t(conditionCount)*4u<=sectorEnd) {
                    // 0x1FF8F0 visits the primary WRLD's extra requests in reverse.
                    // These chunks supply resources, never a second instance list.
                    for(uint32_t index=conditionCount;index>0u;--index) {
                        const size_t row=size_t(conditionTable)+size_t(index-1u)*4u;
                        const WorldSwapCondition condition{currentImgBytes[row],currentImgBytes[row+1u]};
                        const uint64_t header=uint64_t(rows.front().first)+
                            uint64_t(readU16(currentImgBytes,row+2u))*0x20u;
                        if(header>UINT32_MAX)continue;
                        readLcsOverlayResources(uint32_t(header),[&](uint32_t resource) {
                            if(condition.selector==0xFFu)available[resource]=1;
                            else conditionalResources[resource].push_back(condition);
                        });
                    }
                }
            }
        }

        const auto addMembership=[&](StorylandWorldPlacement& placement) {
            const uint32_t resource=placement.resourceIndex;
            if(!compiledSectorLod||(resource<available.size()&&available[resource])) {
                auto& memberships=placement.visibilitySectors;
                if(std::find(memberships.begin(),memberships.end(),sectorIndex)==memberships.end())
                    memberships.push_back(sectorIndex);
                return;
            }
            const auto conditions=conditionalResources.find(resource);
            if(conditions!=conditionalResources.end())for(const auto& condition:conditions->second)
                placement.conditionalVisibilitySectors.push_back({sectorIndex,condition.selector,condition.state});
        };

        for (int passIndex = 0; passIndex + 1 < passCount; ++passIndex) {
            uint32_t startPointer = passPointers[size_t(passIndex)];
            uint32_t stopPointer = passPointers[size_t(passIndex + 1)];
            if (stopPointer <= startPointer) continue;

            uint64_t spanStart64 = std::max<uint64_t>(globalTab, uint64_t(globalTab) + uint64_t(startPointer) - 0x20ull);
            uint64_t spanStop64 = std::min<uint64_t>(sectorEnd, uint64_t(globalTab) + uint64_t(stopPointer) - 0x20ull);
            if (spanStop64 <= spanStart64) continue;

            const char* passName = passNameForIndex(lcsWorldLayout ? 47 : rowCount, size_t(passIndex));


            uint64_t rowOffset64 = spanStart64;
            while (rowOffset64 + instanceBytes <= spanStop64) {
                size_t rowOffset = size_t(rowOffset64);
                if (!looksLikeImgInstanceRow(currentImgBytes, rowOffset, maxResourceId,matrixOffset,psp,lcsNativeSectorSelection)) {
                    rowOffset64 += instanceBytes;
                    continue;
                }

                uint16_t iplRaw = readU16(currentImgBytes, rowOffset + 0x00);
                uint16_t resourceId = readU16(currentImgBytes, rowOffset + 0x02);
                uint32_t iplId = uint32_t(iplRaw & 0x7FFFu);

                float boundX = halfToFloat(readU16(currentImgBytes, rowOffset + 0x04));
                float boundY = halfToFloat(readU16(currentImgBytes, rowOffset + 0x06));
                float boundZ = halfToFloat(readU16(currentImgBytes, rowOffset + 0x08));
                float boundR = halfToFloat(readU16(currentImgBytes, rowOffset + 0x0A));

                std::array<float,16> identityMatrix;
                if (!readWorldInstanceMatrix(currentImgBytes, rowOffset, matrixOffset, psp, identityMatrix)) {
                    rowOffset64 += instanceBytes;
                    continue;
                }
                const float rightX=identityMatrix[0], rightY=identityMatrix[1], rightZ=identityMatrix[2];
                const float upX=identityMatrix[4], upY=identityMatrix[5], upZ=identityMatrix[6];
                const float atX=identityMatrix[8], atY=identityMatrix[9], atZ=identityMatrix[10];

                // Retail rows repeat across sectors; retain the complete basis
                // and world position when identifying the same instance.
                auto dedupeKey=storylandWorldPlacementKey(iplId,resourceId,uint32_t(passIndex),
                    readU32(currentImgBytes,rowOffset+4),readU32(currentImgBytes,rowOffset+8),
                    identityMatrix.data(),{originX,originY,originZ});
                size_t existingIndex = SIZE_MAX;
                PspPlacementIntervals intervals{};
                StorylandWorldPositionIntervals lcsIntervals{};
                if (psp) {
                    // The same instance is quantized independently in each sector.
                    // Merge only intersecting native float24 position intervals.
                    dedupeKey[14]=dedupeKey[15]=dedupeKey[16]=0u;
                    intervals=pspPlacementPositionIntervals(currentImgBytes,rowOffset,{originX,originY,originZ});
                    const auto candidates=seenPspPlacements.find(dedupeKey);
                    if (candidates!=seenPspPlacements.end()) for (auto& candidate:candidates->second) {
                        bool overlaps=true;
                        for(size_t axis=0;axis<3u;++axis)
                            overlaps=overlaps&&intervals[axis][0]<=candidate.intervals[axis][1]&&
                                candidate.intervals[axis][0]<=intervals[axis][1];
                        if (!overlaps) continue;
                        existingIndex=candidate.index;
                        for(size_t axis=0;axis<3u;++axis) {
                            candidate.intervals[axis][0]=std::max(candidate.intervals[axis][0],intervals[axis][0]);
                            candidate.intervals[axis][1]=std::min(candidate.intervals[axis][1],intervals[axis][1]);
                        }
                        break;
                    }
                } else if (lcsNativeSectorSelection) {
                    // The same IPL is rounded independently relative to each
                    // WRLD origin. Merge only identical native identities whose
                    // float32 source-position intervals still intersect.
                    dedupeKey[14]=dedupeKey[15]=dedupeKey[16]=0u;
                    lcsIntervals=storylandWorldFloat32PositionIntervals(identityMatrix.data(),
                        {originX,originY,originZ});
                    const auto candidates=seenLcsPlacements.find(dedupeKey);
                    if(candidates!=seenLcsPlacements.end())for(auto& candidate:candidates->second) {
                        if(!storylandIntersectWorldPositionIntervals(candidate.intervals,lcsIntervals))continue;
                        existingIndex=candidate.index;
                        break;
                    }
                } else {
                    const auto existing=seenPlacements.find(dedupeKey);
                    if(existing!=seenPlacements.end()) existingIndex=existing->second;
                }
                if(existingIndex!=SIZE_MAX) {
                    addMembership(worldPlacements[existingIndex]);
                    rowOffset64 += instanceBytes;
                    continue;
                }

                float posX = identityMatrix[12] + originX;
                float posY = identityMatrix[13] + originY;
                float posZ = identityMatrix[14] + originZ;

                if (!finiteReasonable(posX, 1000000.0f) ||
                    !finiteReasonable(posY, 1000000.0f) ||
                    !finiteReasonable(posZ, 1000000.0f)) {
                    rowOffset64 += instanceBytes;
                    continue;
                }

                StorylandWorldPlacement placement;
                placement.resourceIndex = resourceId;
                placement.iplId = iplId;
                placement.iplRaw = iplRaw;
                placement.sectorIndex = sectorIndex;
                placement.sectorX = sectorX;
                placement.sectorY = sectorY;
                placement.passIndex = uint32_t(passIndex);
                placement.imgOffset = rowOffset64;
                placement.x = posX;
                placement.y = posY;
                placement.z = posZ;
                placement.boundX = boundX;
                placement.boundY = boundY;
                placement.boundZ = boundZ;
                placement.boundRadius = std::isfinite(boundR) && boundR > 0.01f ? boundR : 1.0f;
                placement.scaleX = std::sqrt(rightX * rightX + rightY * rightY + rightZ * rightZ);
                placement.scaleY = std::sqrt(upX * upX + upY * upY + upZ * upZ);
                placement.scaleZ = std::sqrt(atX * atX + atY * atY + atZ * atZ);
                for (int matrixIndex = 0; matrixIndex < 16; ++matrixIndex) {
                    placement.matrix[matrixIndex] = identityMatrix[size_t(matrixIndex)];
                }
                placement.matrix[12] += originX;
                placement.matrix[13] += originY;
                placement.matrix[14] += originZ;
                placement.passName = passName;
                placement.compiledSectorVisibility=compiledSectorLod;
                placement.nativeSectorSelection=lcsNativeSectorSelection;
                addMembership(placement);
                if (psp) seenPspPlacements[dedupeKey].push_back({worldPlacements.size(),intervals});
                else if(lcsNativeSectorSelection)
                    seenLcsPlacements[dedupeKey].push_back({worldPlacements.size(),lcsIntervals});
                else seenPlacements.emplace(dedupeKey,worldPlacements.size());
                worldPlacements.push_back(std::move(placement));

                rowOffset64 += instanceBytes;
            }
        }

        sectorIndex++;
    };
    std::set<uint32_t> parsedHeaders;
    for (size_t rowIndex = 0; rowIndex + 1 < rows.size(); ++rowIndex) {
        const uint32_t firstHeader = rows[rowIndex].first;
        const uint32_t nextHeader = rows[rowIndex + 1].first;
        if (nextHeader <= firstHeader) continue;
        const uint32_t count = (nextHeader - firstHeader) / 0x20u;
        if (count > 256u) continue;
        for (uint32_t index = 0; index < count; ++index) {
            const uint32_t header = firstHeader + index * 0x20u;
            if (uint64_t(header) + 0x20u > currentLvzBytes.size() ||
                !isWorldLikeIdent(readU32(currentLvzBytes, header))) break;
            float x = 0, y = 0, z = 0;
            sectorOriginForXY(rowCount, rows[rowIndex].second + index, uint32_t(rowIndex),
                x, y, z,lcsNativeSectorSelection,lcsPspWorldLayout);
            parseSector(header, rows[rowIndex].second + index, uint32_t(rowIndex), x, y, z);
            parsedHeaders.insert(header);
        }
    }

    if(lcsWorldLayout) {
        // LCS names compiled render variants by their instance IDs and native
        // swap slots. Model-info IDs belong to the separate collision world.
        const auto nativeTable=[&](uint32_t pointer,uint64_t bytes) -> size_t {
            const uint64_t address=uint64_t(masterOffset)+pointer;
            return pointer>=0x20u&&address+bytes<=currentLvzBytes.size()?size_t(address):SIZE_MAX;
        };
        // PSP omits ten 8-byte rows from this header.
        const uint32_t shift = lcsPspWorldLayout ? 0x50u : 0u;
        if(uint64_t(masterOffset)+(wide?0x4C8u:0x338u-shift)<=currentLvzBytes.size()) {
            const uint32_t count=readU32(currentLvzBytes,size_t(masterOffset)+(wide?0x49Cu:0x320u-shift));
            const size_t table=nativeTable(readWorldPointer(currentLvzBytes,size_t(masterOffset)+(wide?0x4A0u:0x324u-shift),wide),uint64_t(count)*4u);
            if(count<=32768u&&table!=SIZE_MAX)for(uint32_t index=0;index<count;++index) {
                const size_t row=table+size_t(index)*4u;
                const int32_t id=readI16(currentLvzBytes,row+2u);
                if(id>=0)lcsPlacementConditions[uint32_t(id)]={currentLvzBytes[row],currentLvzBytes[row+1u]};
            }
            const uint32_t interiorCount=readU32(currentLvzBytes,size_t(masterOffset)+(wide?0x4B8u:0x330u-shift));
            const size_t interiors=nativeTable(readWorldPointer(currentLvzBytes,size_t(masterOffset)+(wide?0x4C0u:0x334u-shift),wide),uint64_t(interiorCount)*6u);
            if(interiorCount<=32768u&&interiors!=SIZE_MAX)for(uint32_t index=0;index<interiorCount;++index) {
                const size_t row=interiors+size_t(index)*6u;
                const uint32_t x=currentLvzBytes[row],y=currentLvzBytes[row+1u];
                const uint32_t nativeSector=readU16(currentLvzBytes,row+4u);
                const uint64_t header=uint64_t(rows.front().first)+uint64_t(nativeSector)*0x20u;
                if(y>=rows.size()-1u||x>=(lcsPspWorldLayout?32u:40u)||header+0x20u>currentLvzBytes.size()||
                    readU32(currentLvzBytes,size_t(header))!=WRLD_IDENT||parsedHeaders.count(uint32_t(header)))continue;
                float xOrigin=0,yOrigin=0,zOrigin=0;
                sectorOriginForXY(rowCount,x,y,xOrigin,yOrigin,zOrigin,lcsNativeSectorSelection,lcsPspWorldLayout);
                parseSector(uint32_t(header),x,y,xOrigin,yOrigin,zOrigin,true,
                    currentLvzBytes[row+2u],currentLvzBytes[row+3u]);
                parsedHeaders.insert(uint32_t(header));
            }
        }
        if(lcsNativeSectorSelection) {
            for(size_t index=0;index<worldSectors.size();++index) {
                const auto& sector=worldSectors[index];
                if(sector.conditional&&worldSwapGroups[sector.swapGroup]==sector.swapState) {
                    activeSwapSector=int32_t(index);
                    break;
                }
            }
            return;
        }
        std::set<uint32_t> parsedContainers;
        for(const auto& sector:worldSectors)parsedContainers.insert(uint32_t(sector.imgOffset));
        // Linked WRLD variants retain the same instance identities and sector-local
        // matrices as the normal world. Shared instances establish their origin.
        using PlacementKey = std::array<uint32_t, 14>;
        const auto placementKey = [&](size_t offset, uint32_t pass) {
            PlacementKey key{};
            key[0] = readU16(currentImgBytes, offset) & 0x7FFFu;
            key[1] = readU16(currentImgBytes, offset + 2u);
            key[2] = pass;
            key[3] = readU32(currentImgBytes, offset + 4u);
            key[4] = readU32(currentImgBytes, offset + 8u);
            size_t cell = 5;
            for (size_t column = 0; column < 3; ++column)
                for (size_t row = 0; row < 3; ++row)
                    key[cell++] = readU32(currentImgBytes, offset + matrixOffset + column * 16u + row * 4u);
            return key;
        };
        std::map<PlacementKey, std::array<float, 3>> anchors;
        for (const auto& placement : worldPlacements)
            anchors.emplace(placementKey(size_t(placement.imgOffset), placement.passIndex),
                std::array<float, 3>{placement.x, placement.y, placement.z});
        const unsigned passCount = rowCount == 47 ? 8u : 9u;
        for (size_t header = 0x20u; header + 0x20u <= currentLvzBytes.size(); header += 4u) {
            if (readU32(currentLvzBytes, header) != WRLD_IDENT || parsedHeaders.count(uint32_t(header))) continue;
            const uint32_t size = readU32(currentLvzBytes, header + 8u);
            const uint32_t dataEnd = readU32(currentLvzBytes, header + 12u);
            const uint32_t reloc = readU32(currentLvzBytes, header + 16u);
            const uint32_t relocCount = readU32(currentLvzBytes, header + 20u);
            const uint32_t base = readU32(currentLvzBytes, header + 24u);
            if (parsedContainers.count(base) || size < 0x20u + passTableOffset + passCount * pointerBytes ||
                dataEnd < 0x20u + passTableOffset + passCount * pointerBytes || dataEnd > size || reloc < dataEnd ||
                uint64_t(reloc) + uint64_t(relocCount) * 4u > size ||
                uint64_t(base) + size - 0x20u > currentImgBytes.size()) continue;
            std::vector<uint32_t> pointers;
            bool valid = true;
            for (unsigned pass = 0; pass < passCount; ++pass) {
                const uint32_t pointer = readWorldPointer(currentImgBytes, size_t(base) + passTableOffset + pass * pointerBytes,wide);
                if (pointer < 0x20u || pointer > dataEnd || (pointer & 3u) ||
                    (!pointers.empty() && pointer < pointers.back())) valid = false;
                pointers.push_back(pointer);
            }
            if (!valid) continue;
            struct OriginVote { unsigned count = 0; std::array<double, 3> sum{}; };
            std::map<std::array<int64_t, 3>, OriginVote> votes;
            unsigned matched = 0;
            for (unsigned pass = 0; pass + 1 < passCount; ++pass) {
                const uint64_t stop = uint64_t(base) + pointers[pass + 1] - 0x20u;
                for (uint64_t offset = uint64_t(base) + pointers[pass] - 0x20u; offset + instanceBytes <= stop; offset += instanceBytes) {
                    if (!looksLikeImgInstanceRow(currentImgBytes, size_t(offset), 0,matrixOffset)) continue;
                    const auto anchor = anchors.find(placementKey(size_t(offset), pass));
                    if (anchor == anchors.end()) continue;
                    std::array<double, 3> origin{};
                    std::array<int64_t, 3> key{};
                    for (size_t axis = 0; axis < 3; ++axis) {
                        origin[axis] = double(anchor->second[axis]) - readF32(currentImgBytes, size_t(offset) + matrixOffset + 0x30u + axis * 4u);
                        key[axis] = std::llround(origin[axis] * 16.0);
                    }
                    auto& vote = votes[key];
                    ++vote.count; ++matched;
                    for (size_t axis = 0; axis < 3; ++axis) vote.sum[axis] += origin[axis];
                }
            }
            if (votes.empty()) continue;
            const auto best = std::max_element(votes.begin(), votes.end(),
                [](const auto& left, const auto& right) { return left.second.count < right.second.count; });
            const auto& vote = best->second;
            if (vote.count < 3u || uint64_t(vote.count) * 5u < uint64_t(matched) * 4u) continue;
            const float x = float(vote.sum[0] / vote.count), y = float(vote.sum[1] / vote.count);
            const float z = float(vote.sum[2] / vote.count);
            const float step = rowCount == 47 ? 100.0f : 125.0f;
            const float pitch = rowCount == 47 ? 86.6f : 108.25f;
            const long sectorY = std::lround((y + 2000.0f - pitch * 0.5f) / pitch);
            const long sectorX = std::lround((x + (rowCount == 47 ? 2000.0f : 2400.0f) - step * 0.5f +
                ((sectorY & 1) ? step * 0.5f : 0.0f)) / step);
            if (sectorX < 0 || sectorY < 0 || sectorY >= rowCount - 1 || sectorX > 255) continue;
            parsedContainers.insert(base);
            parseSector(uint32_t(header), uint32_t(sectorX), uint32_t(sectorY), x, y, z);
            parsedHeaders.insert(uint32_t(header));
        }
        std::map<uint32_t,uint32_t> sectorByHeader;
        for(const auto& sector:worldSectors)sectorByHeader[sector.headerOffset]=sector.sectorIndex;
        for(const auto& sector:worldSectors) {
            const size_t base=size_t(sector.imgOffset);
            if(uint64_t(base)+(wide?0x60u:0x30u)>currentImgBytes.size())continue;
            const int32_t count=readI16(currentImgBytes,base+(wide?0x50u:0x28u));
            const uint32_t pointer=readWorldPointer(currentImgBytes,base+(wide?0x58u:0x2Cu),wide);
            if(count<=0||count>32768||pointer<0x20u)continue;
            const uint64_t table=uint64_t(base)+pointer-0x20u;
            if(table+uint64_t(count)*4u>std::min<uint64_t>(currentImgBytes.size(),sector.imgOffset+sector.byteSize))continue;
            for(int32_t index=0;index<count;++index) {
                const size_t row=size_t(table)+size_t(index)*4u;
                const int32_t target=readI16(currentImgBytes,row+2u);
                if(target<0)continue;
                const uint64_t header=uint64_t(rows.front().first)+uint64_t(target)*0x20u;
                if(header>UINT32_MAX)continue;
                const auto found=sectorByHeader.find(uint32_t(header));
                if(found!=sectorByHeader.end())
                    lcsSectorConditions[found->second]={currentImgBytes[row],currentImgBytes[row+1u]};
            }
        }
        return;
    }

    // VCS master tables: 28-byte building swaps and six-byte sector selectors.
    if(rowCount!=37||uint64_t(masterOffset)+0x2E8u>currentLvzBytes.size())return;
    const auto tableAddress=[&](uint32_t raw,uint64_t length) -> size_t {
        const uint64_t address=uint64_t(masterOffset)+raw;
        return raw>=0x20u&&address+length<=currentLvzBytes.size()?size_t(address):SIZE_MAX;
    };
    const uint32_t swapCount=readU32(currentLvzBytes,size_t(masterOffset)+0x2D0u);
    const size_t swapTable=tableAddress(readU32(currentLvzBytes,size_t(masterOffset)+0x2D4u),uint64_t(swapCount)*28u);
    if(swapCount<=65536u&&swapTable!=SIZE_MAX)for(uint32_t index=0;index<swapCount;++index) {
        const size_t row=swapTable+size_t(index)*28u;
        StorylandBuildingSwap swap;
        swap.buildingIndex=readU32(currentLvzBytes,row);
        swap.hash=readU32(currentLvzBytes,row+4u);
        swap.state=readU32(currentLvzBytes,row+8u);
        swap.originalModel=readU32(currentLvzBytes,row+12u);
        swap.replacementModel=readU32(currentLvzBytes,row+16u);
        swap.group=readU32(currentLvzBytes,row+20u);
        if(swap.buildingIndex<200000u&&swap.state<=255u&&swap.group<256u&&
            swap.originalModel<65536u&&swap.replacementModel<65536u)worldBuildingSwaps.push_back(swap);
    }
    const uint32_t selectorCount=readU32(currentLvzBytes,size_t(masterOffset)+0x2E0u);
    const size_t selectors=tableAddress(readU32(currentLvzBytes,size_t(masterOffset)+0x2E4u),uint64_t(selectorCount)*6u);
    if(selectorCount>65536u||selectors==SIZE_MAX)return;
    const uint32_t firstHeader=rows.front().first;
    for(uint32_t index=0;index<selectorCount;++index) {
        const size_t row=selectors+size_t(index)*6u;
        const uint32_t x=currentLvzBytes[row],y=currentLvzBytes[row+1u];
        const uint8_t group=currentLvzBytes[row+2u],state=currentLvzBytes[row+3u];
        const uint32_t nativeSector=readU16(currentLvzBytes,row+4u);
        const uint64_t header=uint64_t(firstHeader)+uint64_t(nativeSector)*0x20u;
        if(y>=uint32_t(rowCount-1)||header+0x20u>currentLvzBytes.size()||
            readU32(currentLvzBytes,size_t(header))!=WRLD_IDENT||parsedHeaders.count(uint32_t(header)))continue;
        float xOrigin=0,yOrigin=0,zOrigin=0;
        sectorOriginForXY(rowCount,x,y,xOrigin,yOrigin,zOrigin);
        parseSector(uint32_t(header),x,y,xOrigin,yOrigin,zOrigin,true,group,state);
        parsedHeaders.insert(uint32_t(header));
    }
}

void StorylandArchiveBrowser::resetBuildingSwaps() {
    for(const auto& entry:originalScriptPlacements)
        if(entry.first<worldPlacements.size())worldPlacements[entry.first]=entry.second;
    originalScriptPlacements.clear();hiddenScriptPlacements.clear();
    if(nativeDynamicBasePlacementCount!=SIZE_MAX&&nativeDynamicBasePlacementCount<worldPlacements.size())
        worldPlacements.resize(nativeDynamicBasePlacementCount);
    if(nativeDynamicBaseMeshCount!=SIZE_MAX&&nativeDynamicBaseMeshCount<worldMeshCache.size()) {
        worldMeshCache.resize(nativeDynamicBaseMeshCount);
        // Runtime props must not leave successful-decode entries behind after
        // their geometry is removed on exiting Play Test.
        decodedWorldMeshKeys.clear();
        for(const auto& mesh:worldMeshCache)
            if(mesh.emptyGeometry||(!mesh.vertices.empty()&&!mesh.triangles.empty()))
                decodedWorldMeshKeys.insert((uint64_t(mesh.sectorIndex)<<32)|mesh.resourceIndex);
    }
    nativeDynamicBasePlacementCount=nativeDynamicBaseMeshCount=SIZE_MAX;
    worldSwapGroups.fill(0);
    activeSwapSector=-1;
    placementModelSwaps.clear();
}

uint32_t StorylandArchiveBrowser::nativeWorldMasterOffset(bool includeVcs) const {
    std::vector<std::pair<uint32_t,uint32_t>> rows;
    uint32_t offset=0;
    if(!readSectorRowsFromLvz(currentLvzBytes,rows,&offset))return UINT32_MAX;
    const int count=detectWorldGameRowCount(rows.size());
    return lcsPspWorldLayout||count==47||(includeVcs&&count==37)?offset:UINT32_MAX;
}

bool StorylandArchiveBrowser::nativeWorldTextureName(uint32_t resource,std::string& name) const {
    name.clear();
    StorylandMasterResourceTableInfo table;size_t row=0;uint32_t pointer=0;
    if(!nativeWorldUses64BitPointers()||!masterResourceRow(currentLvzBytes,resource,table,row,pointer)||
        table.stride!=24u||readU32(currentLvzBytes,row+16u)!=1u||
        uint64_t(pointer)+16u>=table.dataEnd)return false;
    const size_t end=masterResourcePayloadEnd(currentLvzBytes,table,pointer);
    // The wide runtime texture has two pointer slots followed by its authored
    // dictionary/raster name. A zero runtime raster pointer is not pixel data.
    for(size_t index=0;index<128u&&size_t(pointer)+16u+index<end;++index) {
        const uint8_t character=currentLvzBytes[size_t(pointer)+16u+index];
        if(!character)return !name.empty();
        if(character<32u||character>126u) {name.clear();return false;}
        name.push_back(char(character));
    }
    name.clear();return false;
}

bool StorylandArchiveBrowser::decodeLcsDynamicModel(uint32_t model,StorylandLcsDynamicGeometry& geometry,
    std::string& error) const {
    geometry={};
    if(nativeWorldMasterOffset(true)==UINT32_MAX) {
        error="Open a valid Stories world archive to read these objects.";return false;
    }
    std::vector<StorylandLcsDynamicModel> definitions;
    if(!storylandDecodeLcsDynamicModels(*this,definitions,error))return false;
    const auto definition=std::find_if(definitions.begin(),definitions.end(),
        [model](const auto& candidate){return candidate.model==model;});
    if(definition==definitions.end()) {
        error="No movable object mesh was found for model "+std::to_string(model)+".";return false;
    }
    StorylandLcsDynamicGeometry decoded;
    decoded.scale=definition->scale;decoded.offset=definition->offset;
    for(unsigned pass=0;pass<2;++pass) {
        const int32_t resource=pass?definition->transparentResource:definition->resource;
        if(resource<=0)continue;
        StorylandMasterResourceTableInfo master;size_t row=0;uint32_t pointer=0;
        if(!masterResourceRow(currentLvzBytes,uint32_t(resource),master,row,pointer)||
            pointer<0x40||pointer>=master.dataEnd||(master.stride==24u&&readU32(currentLvzBytes,row+16u)!=0u)) {
            error="Movable object model "+std::to_string(model)+" has no mesh in the main resource list.";return false;
        }
        const size_t end=masterResourcePayloadEnd(currentLvzBytes,master,pointer);size_t descriptor=pointer;
        StorylandWorldMesh mesh;
        if(!parseWorldOverlayMeshNear(currentLvzBytes,pointer,end,UINT32_MAX,uint32_t(resource),mesh,descriptor,lcsWorldLayout?22u:24u,nativeWorldUses64BitPointers(),lcsPspWorldLayout)||
            (!mesh.emptyGeometry&&(mesh.vertices.empty()||mesh.triangles.empty()))) {
            error="Movable object model "+std::to_string(model)+" has mesh data Storyland could not read.";return false;
        }
        mesh.rawOffset=descriptor;mesh.textureScopeOffset=0;mesh.textureScopeInImg=false;
        mesh.nativeModelInfoId=int32_t(model);
        decoded.parts.push_back({std::move(mesh),pass!=0});
    }
    if(decoded.parts.empty()) {error="The movable object model has no mesh to display.";return false;}
    geometry=std::move(decoded);error.clear();return true;
}

bool StorylandArchiveBrowser::nativeWorldUses64BitPointers() const {
    const uint32_t base=nativeWorldMasterOffset();
    return base!=UINT32_MAX&&isLcs64WorldHeader(currentLvzBytes,base);
}

bool StorylandArchiveBrowser::ensureLcsNativeDynamicInstances(const StorylandNativeWorld& world,std::string& error) {
    if(!lcsWorldLayout||world.zones.vcs||world.instances.empty()||nativeDynamicBasePlacementCount!=SIZE_MAX)return true;
    std::vector<StorylandLcsDynamicModel> definitions;
    if(!storylandDecodeLcsDynamicModels(*this,definitions,error))return false;
    std::map<uint32_t,StorylandLcsDynamicModel> byModel;
    for(const auto& definition:definitions)byModel.emplace(definition.model,definition);
    std::set<uint32_t> occupiedSectors;
    for(const auto& placement:worldPlacements)
        if(placement.passIndex>=3)occupiedSectors.insert(placement.sectorIndex);
    std::vector<StorylandWorldPlacement> additions;
    std::vector<StorylandWorldMesh> meshes;
    std::map<uint32_t,StorylandWorldMesh> decoded;
    std::set<uint64_t> linked;
    for(size_t nativeIndex=0;nativeIndex<world.instances.size();++nativeIndex) {
        const auto& instance=world.instances[nativeIndex];
        const auto definition=byModel.find(instance.modelId);if(definition==byModel.end())continue;
        // A native prop is instantiated only by the loaded area containing it.
        const StorylandWorldSector* sector=nullptr;float nearest=75.0f;
        for(const auto& candidate:worldSectors) {
            if(candidate.conditional||!occupiedSectors.count(candidate.sectorIndex))continue;
            const float distance=std::hypot(instance.matrix[12]-candidate.originX,instance.matrix[13]-candidate.originY);
            if(distance<nearest){nearest=distance;sector=&candidate;}
        }
        if(!sector)continue;
        const auto transform=storylandLcsNormalizedPlacement(instance.matrix,definition->second.scale,definition->second.offset);
        for(unsigned pass=0;pass<2;++pass) {
            const int32_t resource=pass?definition->second.transparentResource:definition->second.resource;
            if(resource<=0)continue;
            auto geometry=decoded.find(uint32_t(resource));
            if(geometry==decoded.end()) {
                StorylandMasterResourceTableInfo master;size_t row=0;uint32_t pointer=0;
                StorylandWorldMesh mesh;
                if(!masterResourceRow(currentLvzBytes,uint32_t(resource),master,row,pointer)||pointer<0x40||pointer>=master.dataEnd||
                    (master.stride==24u&&readU32(currentLvzBytes,row+16u)!=0u)) {
                    error="LCS movable object model "+std::to_string(instance.modelId)+" has no mesh in the main resource list.";return false;
                }
                const size_t end=masterResourcePayloadEnd(currentLvzBytes,master,pointer);size_t descriptor=pointer;
                if(!parseWorldOverlayMeshNear(currentLvzBytes,pointer,end,sector->sectorIndex,uint32_t(resource),mesh,descriptor,22,nativeWorldUses64BitPointers(),lcsPspWorldLayout)||
                    (!mesh.emptyGeometry&&(mesh.vertices.empty()||mesh.triangles.empty()))) {
                    error="LCS movable object model "+std::to_string(instance.modelId)+" has mesh data Storyland could not read.";return false;
                }
                mesh.rawOffset=descriptor;mesh.textureScopeOffset=0;mesh.textureScopeInImg=false;
                mesh.nativeModelInfoId=int32_t(instance.modelId);
                geometry=decoded.emplace(uint32_t(resource),std::move(mesh)).first;
            }
            const auto& mesh=geometry->second;
            const uint64_t meshKey=(uint64_t(sector->sectorIndex)<<32)|uint32_t(resource);
            if(linked.insert(meshKey).second) {
                meshes.push_back(mesh);meshes.back().sectorIndex=sector->sectorIndex;
            }
            StorylandWorldPlacement placement;
            placement.resourceIndex=uint32_t(resource);placement.iplId=0x10000u+uint32_t(nativeIndex)*2+pass;
            placement.iplRaw=placement.iplId;placement.imgOffset=UINT64_MAX;
            placement.sectorIndex=sector->sectorIndex;placement.sectorX=sector->sectorX;placement.sectorY=sector->sectorY;
            placement.passIndex=pass?6:3;placement.passName=pass?"TRANSPARENT":"NORMAL";
            std::copy(transform.begin(),transform.end(),placement.matrix);
            placement.x=transform[12];placement.y=transform[13];placement.z=transform[14];
            placement.scaleX=definition->second.scale[0];placement.scaleY=definition->second.scale[1];placement.scaleZ=definition->second.scale[2];
            std::array<float,3> minimum{INFINITY,INFINITY,INFINITY},maximum{-INFINITY,-INFINITY,-INFINITY};
            for(const auto& vertex:mesh.vertices)for(size_t axis=0;axis<3;++axis) {
                const float value=transform[12+axis]+transform[axis]*vertex.x+transform[4+axis]*vertex.y+transform[8+axis]*vertex.z;
                minimum[axis]=std::min(minimum[axis],value);maximum[axis]=std::max(maximum[axis],value);
            }
            if(!mesh.vertices.empty()) {
                placement.boundX=(minimum[0]+maximum[0])*.5f;placement.boundY=(minimum[1]+maximum[1])*.5f;
                placement.boundZ=(minimum[2]+maximum[2])*.5f;
                placement.boundRadius=std::max(.01f,.5f*std::hypot(maximum[0]-minimum[0],maximum[1]-minimum[1],maximum[2]-minimum[2]));
            } else {placement.boundX=placement.x;placement.boundY=placement.y;placement.boundZ=placement.z;placement.boundRadius=.01f;}
            additions.push_back(std::move(placement));
        }
    }
    nativeDynamicBasePlacementCount=worldPlacements.size();nativeDynamicBaseMeshCount=worldMeshCache.size();
    worldPlacements.insert(worldPlacements.end(),additions.begin(),additions.end());
    worldMeshCache.insert(worldMeshCache.end(),meshes.begin(),meshes.end());
    for(const auto& mesh:meshes)decodedWorldMeshKeys.insert((uint64_t(mesh.sectorIndex)<<32)|mesh.resourceIndex);
    return true;
}

bool StorylandArchiveBrowser::setPlacementVisibility(size_t index,bool visible) {
    if(index>=worldPlacements.size())return false;
    if(visible)hiddenScriptPlacements.erase(index);else hiddenScriptPlacements.insert(index);
    return true;
}

bool StorylandArchiveBrowser::setPlacementTransform(size_t index,const std::array<float,16>& matrix) {
    if(index>=worldPlacements.size())return false;
    for(float value:matrix)if(!std::isfinite(value))return false;
    auto& placement=worldPlacements[index];
    originalScriptPlacements.emplace(index,placement);
    const auto& original=originalScriptPlacements.at(index);
    const float* m=original.matrix;
    // Normalize each orthogonal basis independently. Native dynamic geometry
    // can contain a zero-scale axis; its bound has no extent on that axis.
    std::array<float,3> center{};
    const std::array<float,3> relative{original.boundX-m[12],original.boundY-m[13],original.boundZ-m[14]};
    float largestRatio=1;
    for(size_t axis=0;axis<3;++axis) {
        float square=0,dot=0,newSquare=0;
        for(size_t row=0;row<3;++row) {
            square+=m[axis*4+row]*m[axis*4+row];dot+=relative[row]*m[axis*4+row];
            newSquare+=matrix[axis*4+row]*matrix[axis*4+row];
        }
        center[axis]=square>1.0e-12f?dot/square:0;
        if(square>1.0e-12f)largestRatio=std::max(largestRatio,std::sqrt(newSquare/square));
    }
    std::array<float,3> bound{};
    for(size_t row=0;row<3;++row)bound[row]=matrix[12+row]+matrix[row]*center[0]+matrix[4+row]*center[1]+matrix[8+row]*center[2];
    std::copy(matrix.begin(),matrix.end(),placement.matrix);
    placement.x=matrix[12];placement.y=matrix[13];placement.z=matrix[14];
    placement.boundX=bound[0];placement.boundY=bound[1];placement.boundZ=bound[2];
    placement.boundRadius=original.boundRadius*largestRatio;
    placement.scaleX=std::hypot(matrix[0],matrix[1],matrix[2]);
    placement.scaleY=std::hypot(matrix[4],matrix[5],matrix[6]);
    placement.scaleZ=std::hypot(matrix[8],matrix[9],matrix[10]);
    return true;
}

bool StorylandArchiveBrowser::setPlacementModelSwap(size_t placementIndex,size_t meshIndex) {
    if(placementIndex>=worldPlacements.size()||meshIndex>=worldMeshCache.size())return false;
    placementModelSwaps[placementIndex]=meshIndex;
    return true;
}

const StorylandWorldMesh* StorylandArchiveBrowser::placementModelSwap(size_t placementIndex) const {
    const auto found=placementModelSwaps.find(placementIndex);
    return found!=placementModelSwaps.end()&&found->second<worldMeshCache.size()?
        &worldMeshCache[found->second]:nullptr;
}

void StorylandArchiveBrowser::setBuildingSwap(uint32_t hash,uint32_t state) {
    for(const auto& swap:worldBuildingSwaps)
        if(swap.hash==hash&&(state==0||state==swap.state))setBuildingSwapGroup(swap.group,state);
}

void StorylandArchiveBrowser::setBuildingSwapGroup(uint32_t group,uint32_t state) {
    if(group>=worldSwapGroups.size()||state>255||worldSwapGroups[group]==state)return;
    worldSwapGroups[group]=state;
    if(lcsWorldLayout&&!lcsNativeSectorSelection)return;
    activeSwapSector=-1;
    // VCS 0x23D0B8 / LCS 0x1FF620 give the newly selected group priority.
    for(size_t index=0;index<worldSectors.size();++index) {
        const auto& sector=worldSectors[index];
        if(!sector.conditional||worldSwapGroups[sector.swapGroup]!=sector.swapState)continue;
        if(activeSwapSector<0)activeSwapSector=int32_t(index);
        else if(sector.swapGroup==group) {
            worldSwapGroups[worldSectors[size_t(activeSwapSector)].swapGroup]=0;
            activeSwapSector=int32_t(index);
        }
    }
}

std::vector<bool> StorylandArchiveBrowser::visibleSectors(bool scripted) const {
    std::set<std::pair<uint32_t,uint32_t>> replaced;
    std::vector<bool> result(worldSectors.size(),true);
    for(size_t index=0;index<worldSectors.size();++index) {
        const auto& sector=worldSectors[index];
        if(!sector.conditional)continue;
        result[index]=scripted&&(lcsWorldLayout?worldSwapGroups[sector.swapGroup]==sector.swapState:
            int32_t(index)==activeSwapSector);
        if(result[index])replaced.emplace(sector.sectorX,sector.sectorY);
    }
    for(size_t index=0;index<worldSectors.size();++index) {
        const auto& sector=worldSectors[index];
        if(!sector.conditional&&replaced.count({sector.sectorX,sector.sectorY}))result[index]=false;
    }
    return result;
}

uint32_t StorylandArchiveBrowser::authoredSectorLevel() const {
    if(!hasAuthoredSectorLod())return 0;
    const auto name=lowerWide(std::filesystem::path(currentLvzPath).stem().wstring());
    if(lcsNativeSectorSelection) {
        // Native LCS world-loader switch at 0x1FDC20.
        if(name==L"indust")return 1;
        if(name==L"commer")return 2;
        if(name==L"suburb")return 3;
        if(name==L"underg")return 4;
        return 0;
    }
    // Native VCS world-loader switch at 0x23BB3C.
    if(name==L"beach")return 1;
    if(name==L"mainla")return 2;
    if(name==L"mall")return 3;
    return 0;
}

std::vector<bool> StorylandArchiveBrowser::visibleSectorsAt(float x,float y,bool scripted,int radius) const {
    if(!hasAuthoredSectorLod())return visibleSectors(scripted);
    std::vector<bool> result(worldSectors.size(),false);
    if(!std::isfinite(x)||!std::isfinite(y))return result;
    // A WRLD contains the complete NORMAL/LOD/SUPERLOD view for its camera
    // cell, including models beyond that cell. Combining neighbouring WRLDs
    // mixes different authored detail choices for the same buildings.
    (void)radius;
    if(scripted&&activeSwapSector>=0&&size_t(activeSwapSector)<worldSectors.size()) {
        result[size_t(activeSwapSector)]=true;
        return result;
    }
    int32_t column=0,row=0;
    if(lcsNativeSectorSelection&&!lcsPspWorldLayout) {
        const auto cell=storylandLcsCameraSector(x,y);
        if(!cell.valid)return result;
        column=cell.column;row=cell.row;
    } else {
        const auto cell=storylandVcsCameraSector(x,y,lcsPspWorldLayout ? -2000.0f : -2400.0f);
        if(!cell.valid)return result;
        column=cell.column;row=cell.row;
    }
    for(size_t index=0;index<worldSectors.size();++index) {
        const auto& sector=worldSectors[index];
        if(!sector.conditional&&sector.sectorX==uint32_t(column)&&sector.sectorY==uint32_t(row)) {
            result[index]=true;
            break;
        }
    }
    return result;
}

bool StorylandArchiveBrowser::lcsSwapConditionEnabled(const WorldSwapCondition& condition,float hour) const {
    if(lcsNativeSectorSelection) {
        if(!std::isfinite(hour))return false;
        const int32_t current=(int32_t(std::floor(std::fmod(hour,24.0f)))+24)%24;
        return storylandLcsWorldConditionEnabled(condition.selector,condition.state,uint8_t(current),worldSwapGroups);
    }
    if(condition.selector==0xFF)return false;
    if(condition.selector&0x80u) {
        const int32_t on=condition.state,off=condition.selector&0x7F;
        if(!std::isfinite(hour)||on>=24||off>=24)return false;
        const int32_t current=(int32_t(std::floor(std::fmod(hour,24.0f)))+24)%24;
        return on<=off?current>=on&&current<off:current>=on||current<off;
    }
    return worldSwapGroups[condition.selector]==condition.state;
}

bool StorylandArchiveBrowser::placementEnabled(const StorylandWorldPlacement& placement,float hour) const {
    if (!storylandNativeModelTimeVisible(placement.nativeModelTime, hour)) return false;
    if(!hiddenScriptPlacements.empty()) {
        const uintptr_t address=reinterpret_cast<uintptr_t>(&placement);
        const uintptr_t first=reinterpret_cast<uintptr_t>(worldPlacements.data());
        if(address>=first) {
            const size_t index=(address-first)/sizeof(StorylandWorldPlacement);
            if(index<worldPlacements.size()&&&placement==&worldPlacements[index]&&
                hiddenScriptPlacements.count(index))return false;
        }
    }
    const auto condition=lcsPlacementConditions.find(placement.iplId);
    if(condition!=lcsPlacementConditions.end()&&!lcsSwapConditionEnabled(condition->second,hour))return false;
    const auto source=lcsSectorConditions.find(placement.sectorIndex);
    return source==lcsSectorConditions.end()||lcsSwapConditionEnabled(source->second,hour);
}

bool StorylandArchiveBrowser::worldStreamingComplete(float hour) const {
    if(worldPlacements.empty()||worldMeshCache.empty())return false;
    const auto visible=visibleSectors(true);
    for(const auto& placement:worldPlacements) {
        if(!placementVisible(placement,visible,hour)||!placementEnabled(placement,hour))continue;
        if(!decodedWorldMeshKeys.count((uint64_t(placement.sectorIndex)<<32)|placement.resourceIndex))return false;
    }
    return true;
}

bool StorylandArchiveBrowser::placementVisible(const StorylandWorldPlacement& placement,const std::vector<bool>& sectors) {
    if(placement.visibilitySectors.empty())return !placement.compiledSectorVisibility;
    for(uint32_t index:placement.visibilitySectors)if(index<sectors.size()&&sectors[index])return true;
    return false;
}

bool StorylandArchiveBrowser::placementVisible(const StorylandWorldPlacement& placement,
    const std::vector<bool>& sectors,float hour) const {
    if (!storylandNativeModelTimeVisible(placement.nativeModelTime, hour)) return false;
    if(placementVisible(placement,sectors))return true;
    for(const auto& membership:placement.conditionalVisibilitySectors)
        if(membership.sectorIndex<sectors.size()&&sectors[membership.sectorIndex]&&
            lcsSwapConditionEnabled({membership.selector,membership.state},hour))return true;
    return false;
}

bool StorylandArchiveBrowser::placementInSector(const StorylandWorldPlacement& placement,uint32_t sector) {
    return placement.sectorIndex==sector||std::find(placement.visibilitySectors.begin(),
        placement.visibilitySectors.end(),sector)!=placement.visibilitySectors.end()||
        std::any_of(placement.conditionalVisibilitySectors.begin(),placement.conditionalVisibilitySectors.end(),
            [sector](const auto& membership){return membership.sectorIndex==sector;});
}

void StorylandArchiveBrowser::buildWorldMeshes() {
    worldPacketError.clear();
    verifiedWorldResourceNames.clear();
    worldMeshCache.clear();
    pspWorldMeshPreview = false;
    decodedWorldMeshKeys.clear();
    masterMeshResourceIdCache.clear();
    imgResourceRowCache.clear();
    resourceResolutionCache.clear();
    if (currentImgBytes.empty() || currentLvzBytes.empty()) return;

    std::vector<std::pair<uint32_t, uint32_t>> gameRows;
    const bool hasGameRows = readSectorRowsFromLvz(currentLvzBytes, gameRows);
    const uint32_t materialRowLength = hasGameRows && gameRows.size() == 47u ? 22u : 24u;
    const bool wide=nativeWorldUses64BitPointers();
    const bool psp = isPspCompiledWorld(currentLvzBytes, currentImgBytes);
    const auto validatePackets = [&](const std::vector<uint8_t>& bytes, size_t start,
                                     size_t end, uint32_t resource, const char* source) {
        if (psp || wide || !worldPacketError.empty()) return worldPacketError.empty();
        ParsedWorldMaterialList materials;
        if (!parseWorldMaterialList(bytes, start, end, materials, materialRowLength)) return true;
        const std::string label = std::string(source) + " RES " + std::to_string(resource);
        const auto packets = storylandValidatePs2WorldResource(bytes, start, end, materials.rowLength, label, false);
        if (packets.safe()) return true;
        worldPacketError = packets.firstError();
        return false;
    };
    const uint32_t slaveStride = wide?16u:8u; // OverlayResource {id, pointer} in LCS and VCS.

    std::set<uint64_t> neededKeys;
    std::set<std::tuple<int32_t, int32_t, uint32_t>> neededAreaKeys;
    for (const StorylandWorldPlacement& placement : worldPlacements) {
        uint64_t key = (uint64_t(placement.sectorIndex) << 32) | uint64_t(placement.resourceIndex);
        neededKeys.insert(key);
        neededAreaKeys.emplace(int32_t(placement.sectorX / 3u),
            int32_t(placement.sectorY / 3u), placement.resourceIndex);
    }
    std::set<uint32_t> neededResourceIds;
    std::map<uint64_t, uint32_t> placementCounts;
    std::map<uint64_t, const StorylandWorldPlacement*> firstPlacementByKey;
    for (const StorylandWorldPlacement& placement : worldPlacements) {
        neededResourceIds.insert(placement.resourceIndex);
        uint64_t key = (uint64_t(placement.sectorIndex) << 32) | uint64_t(placement.resourceIndex);
        placementCounts[key]++;
        if (firstPlacementByKey.find(key) == firstPlacementByKey.end()) firstPlacementByKey[key] = &placement;
    }
    for (const auto& namedResource : masterResourceNameOverrides) {
        neededResourceIds.insert(namedResource.first);
    }
    if (neededResourceIds.empty()) return;

    struct CandidateMesh {
        StorylandWorldMesh mesh;
        uint64_t payloadOffset = 0;
        std::string source;
        uint64_t textureScopeOffset = uint64_t(-1);
        int32_t scopeCellX = 0;
        int32_t scopeCellY = 0;
        bool hasScopeCell = false;
    };
    // Stable ownership stores each decoded geometry once; lookup tables carry pointers.
    std::deque<CandidateMesh> candidateStorage;
    using GeometryKey = std::tuple<bool, uint64_t, size_t, size_t>;
    using GeometryBuffers = std::pair<StorylandSharedBuffer<StorylandWorldMeshVertex>,
        StorylandSharedBuffer<StorylandWorldMeshTriangle>>;
    std::map<GeometryKey, GeometryBuffers> geometryByPayload;
    const auto shareGeometry = [&](StorylandWorldMesh& mesh, bool inImg) {
        const GeometryKey key{inImg, mesh.rawOffset, mesh.vertices.size(), mesh.triangles.size()};
        const auto existing = geometryByPayload.find(key);
        if (existing == geometryByPayload.end()) {
            geometryByPayload.emplace(key, GeometryBuffers{mesh.vertices, mesh.triangles});
        } else {
            mesh.vertices = existing->second.first;
            mesh.triangles = existing->second.second;
        }
    };
    std::map<uint64_t, std::vector<const CandidateMesh*>> exactMeshes;
    std::map<uint32_t, std::vector<const CandidateMesh*>> meshesByResource;
    std::map<uint64_t, std::vector<const CandidateMesh*>> meshesByRowResource;
    std::map<uint32_t, std::vector<const CandidateMesh*>> officialAreaMeshes;
    std::map<uint32_t, std::vector<const CandidateMesh*>> masterLvzMeshes;
    std::map<uint32_t, std::vector<const CandidateMesh*>> continuationMeshes;
    std::set<std::tuple<uint32_t, uint32_t, uint64_t>> parsedPayloads;

    auto rememberCandidate = [&](uint32_t sectorIndex, uint32_t sectorY, uint32_t resourceId,
                                 uint64_t rawOffset, uint64_t maxEnd, const std::string& source,
                                 bool sameSector, StorylandImgResourceRow* record,
                                 uint64_t textureScopeOffset = uint64_t(-1),
                                 int32_t scopeCellX = 0, int32_t scopeCellY = 0, bool hasScopeCell = false) {
        if (neededResourceIds.find(resourceId) == neededResourceIds.end()) return;
        if (sameSector && !neededKeys.count((uint64_t(sectorIndex) << 32) | resourceId)) return;
        // AREA resource IDs are local to their streaming cell. The resolver
        // rejects other cells later; avoid decoding those unusable candidates.
        if (hasScopeCell && !neededAreaKeys.count({scopeCellX, scopeCellY, resourceId})) return;
        if (rawOffset + 4 > currentImgBytes.size() || maxEnd <= rawOffset + 4) return;
        if (parsedPayloads.find({sectorIndex, resourceId, rawOffset}) != parsedPayloads.end()) return;
        if (!validatePackets(currentImgBytes, size_t(rawOffset), size_t(maxEnd), resourceId, "IMG")) return;
        StorylandWorldMesh mesh;
        size_t descriptorOffset = size_t(rawOffset);
        if (!parseWorldOverlayMeshNear(currentImgBytes, size_t(rawOffset), size_t(maxEnd), sectorIndex, resourceId, mesh, descriptorOffset, materialRowLength,wide,lcsPspWorldLayout) ||
            !mesh.emptyGeometry && (mesh.vertices.empty() || mesh.triangles.empty())) return;
        if (descriptorOffset != rawOffset &&
            !validatePackets(currentImgBytes, descriptorOffset, size_t(maxEnd), resourceId, "IMG")) return;
        parsedPayloads.insert({sectorIndex, resourceId, rawOffset});
        mesh.rawOffset = descriptorOffset;
        mesh.textureScopeOffset = textureScopeOffset;
        mesh.textureScopeInImg = true;
        mesh.textureScopeCellX = scopeCellX;
        mesh.textureScopeCellY = scopeCellY;
        mesh.hasTextureScopeCell = hasScopeCell;
        shareGeometry(mesh, true);
        candidateStorage.push_back({std::move(mesh), uint64_t(descriptorOffset), source,
                                textureScopeOffset, scopeCellX, scopeCellY, hasScopeCell});
        const CandidateMesh* candidate = &candidateStorage.back();
        if (record != nullptr) {
            record->decodedAsMesh = true;
            record->payloadOffset = descriptorOffset;
            if (record->layout == "AERA s16_RES/s16_modelInfo/u32_ptr" &&
                record->secondaryId >= 0) {
                candidateStorage.back().mesh.nativeModelInfoId = record->secondaryId;
            }
        }
        uint64_t key = (uint64_t(sectorIndex) << 32) | uint64_t(resourceId);
        if (sameSector) exactMeshes[key].push_back(candidate);
        uint64_t rowKey = (uint64_t(sectorY) << 32) | uint64_t(resourceId);
        meshesByRowResource[rowKey].push_back(candidate);
        meshesByResource[resourceId].push_back(candidate);
    };

    std::vector<uint64_t> containerStarts;
    for (const auto& sector : worldSectors) containerStarts.push_back(sector.imgOffset);
    std::sort(containerStarts.begin(), containerStarts.end());
    containerStarts.erase(std::unique(containerStarts.begin(), containerStarts.end()), containerStarts.end());

    for (const StorylandWorldSector& sector : worldSectors) {
        uint64_t cont = sector.imgOffset;
        uint64_t declaredEnd = std::min<uint64_t>(currentImgBytes.size(), sector.imgOffset + sector.byteSize);
        // Resource payloads end before the WRLD relocation list. In SUBURB
        // the final resident allocation can be a complete eight-byte mesh.
        const uint32_t dataEnd = readU32(currentLvzBytes, size_t(sector.headerOffset) + 12u);
        if (dataEnd >= 0x20u) declaredEnd = std::min(declaredEnd, cont + dataEnd - 0x20u);
        auto nextContainer = std::upper_bound(containerStarts.begin(), containerStarts.end(), cont);
        uint64_t hardEnd = nextContainer == containerStarts.end() ? currentImgBytes.size() : *nextContainer;
        uint64_t end = std::min<uint64_t>(declaredEnd, hardEnd);
        if (cont + 8 > end) continue;

        uint32_t resourcesPointer = readWorldPointer(currentImgBytes, size_t(cont),wide);
        uint32_t resourceCount = readU16(currentImgBytes, size_t(cont) + (wide?8u:4u));
        if (resourceCount == 0 || resourceCount > 4096) continue;

        uint64_t listStart = cont + uint64_t(resourcesPointer) - 0x20ull;
        if (listStart < cont || listStart + 8ull > end) continue;

        std::vector<uint64_t> resourceStarts{listStart};
        if (listStart + uint64_t(resourceCount) * slaveStride > end) continue;
        for (uint32_t index = 0; index < resourceCount; ++index) {
            const size_t row = size_t(listStart) + size_t(index) * slaveStride;
            const uint32_t pointer = readWorldPointer(currentImgBytes, row + (wide?0u:4u),wide);
            if (pointer < 0x20u) continue;
            const uint64_t offset = cont + uint64_t(pointer) - 0x20u;
            if (offset >= cont && offset < end && (offset & 3u) == 0u) resourceStarts.push_back(offset);
        }
        std::sort(resourceStarts.begin(), resourceStarts.end());
        resourceStarts.erase(std::unique(resourceStarts.begin(), resourceStarts.end()), resourceStarts.end());

        auto processRow = [&](uint32_t rowIndex, uint32_t resourceId, uint32_t rawPointer,
                              uint64_t rowOffset, const char* layout) {
            if (neededResourceIds.find(resourceId) == neededResourceIds.end()) return;
            uint64_t key = (uint64_t(sector.sectorIndex) << 32) | uint64_t(resourceId);
            std::vector<uint64_t> offsets;
            auto pushOffset = [&](int64_t value) {
                if (value < 0 || uint64_t(value) + 4 > currentImgBytes.size()) return;
                uint64_t offset = uint64_t(value);
                if ((offset & 3ull) != 0) return;
                if (std::find(offsets.begin(), offsets.end(), offset) == offsets.end()) offsets.push_back(offset);
            };
            pushOffset(int64_t(cont) + int64_t(rawPointer) - 0x20ll);


            StorylandImgResourceRow record;
            record.sectorIndex = sector.sectorIndex;
            record.sectorX = sector.sectorX;
            record.sectorY = sector.sectorY;
            record.rowIndex = rowIndex;
            record.resourceId = resourceId;
            record.tableOffset = rowOffset;
            record.layout = layout;
            record.usedByPlacement = neededKeys.find(key) != neededKeys.end();
            if (!offsets.empty()) record.payloadOffset = offsets.front();
            record.payloadSize = end > record.payloadOffset ? end - record.payloadOffset : 0;

            for (uint64_t offset : offsets) {
                if (offset < cont || offset >= end) continue;
                const auto nextResource = std::upper_bound(resourceStarts.begin(), resourceStarts.end(), offset);
                const uint64_t parseEnd = nextResource == resourceStarts.end() ? end : *nextResource;
                record.payloadSize = parseEnd - offset;
                size_t before = meshesByResource[resourceId].size();
                rememberCandidate(sector.sectorIndex, sector.sectorY, resourceId, offset, parseEnd,
                                  std::string("sector ") + layout, true, &record, cont);
                if (meshesByResource[resourceId].size() > before) break;
            }
            imgResourceRowCache.push_back(std::move(record));
        };

        // OverlayResource layout in both games: s32 RES, u32 pointer.
        if (listStart + uint64_t(resourceCount) * slaveStride <= end) {
            for (uint32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
                uint64_t row = listStart + uint64_t(rowIndex) * slaveStride;
                int32_t id = readI32(currentImgBytes, size_t(row)+(wide?8u:0u));
                if (id < 0) continue;
                processRow(rowIndex, uint32_t(id), readWorldPointer(currentImgBytes, size_t(row)+(wide?0u:4u),wide), row, wide?"ptr64_id/16":"id_ptr/8");
            }
        }

    }

    // Master WRLD Resource[] contains normal model payloads.  Parse the IDs
    // required by placements plus any resources added during this editing
    // session. LCS uses 8-byte rows and VCS 12-byte rows.
    StorylandMasterResourceTableInfo masterTableInfo;
    if (locateMasterResourceTable(currentLvzBytes, masterTableInfo)) {
        std::vector<uint32_t> starts;
        starts.reserve(masterTableInfo.count);
        for (uint32_t i = 0; i < masterTableInfo.count; ++i) {
            const size_t row = size_t(masterTableInfo.tableOffset) + size_t(i) * masterTableInfo.stride;
            const uint32_t pointer = readWorldPointer(currentLvzBytes, row,masterTableInfo.stride==24u);
            if (pointer >= 0x40u && pointer < masterTableInfo.dataEnd) starts.push_back(pointer);
        }
        std::sort(starts.begin(), starts.end());
        starts.erase(std::unique(starts.begin(), starts.end()), starts.end());

        // Discover master model resources independently of world placement.  A
        // Resource[] model can legitimately exist without any sGeomInstance yet
        // (for example, a newly-added mod resource).  This lightweight probe
        // validates one material list and one Leeds VIF strip instead of fully
        // decoding every unplaced resource.
        for (uint32_t i = 0; i < masterTableInfo.count; ++i) {
            const size_t row = size_t(masterTableInfo.tableOffset) + size_t(i) * masterTableInfo.stride;
            const uint32_t pointer = readWorldPointer(currentLvzBytes, row,masterTableInfo.stride==24u);
            if (pointer < 0x40u || pointer >= masterTableInfo.dataEnd) continue;
            if(wide&&readU32(currentLvzBytes,row+16u)!=0u)continue;
            auto next = std::upper_bound(starts.begin(), starts.end(), pointer);
            const size_t payloadEnd = next == starts.end() ? size_t(masterTableInfo.dataEnd) : size_t(*next);
            if (payloadEnd <= pointer + 4u) continue;

            if (psp) {
                PspWorldGeometryLayout layout;
                if (readPspWorldGeometryLayout(currentLvzBytes, pointer, payloadEnd, lcsPspWorldLayout, layout))
                    masterMeshResourceIdCache.push_back(i);
                continue;
            }
            const size_t searchEnd = std::min(payloadEnd, size_t(pointer) + 0x180u);
            bool isMesh = false;
            for (size_t candidate = pointer; candidate + 4u <= searchEnd; candidate += 4u) {
                ParsedWorldMaterialList materialList;
                if (!parseWorldMaterialList(currentLvzBytes, candidate, payloadEnd, materialList, materialRowLength)) continue;
                const size_t unpack = findUnpackNear(currentLvzBytes, materialList.streamStart, payloadEnd, 32u);
                if (unpack == SIZE_MAX) continue;
                ParsedWorldStrip firstStrip;
                if (!parseOneWorldVifStrip(currentLvzBytes, unpack, payloadEnd, firstStrip) || firstStrip.vertices.size() < 3u) continue;
                isMesh = true;
                break;
            }
            if (isMesh) masterMeshResourceIdCache.push_back(i);
        }

        for (uint32_t i : neededResourceIds) {
            if (i >= masterTableInfo.count) continue;
            const size_t row = size_t(masterTableInfo.tableOffset) + size_t(i) * masterTableInfo.stride;
            const uint32_t pointer = readWorldPointer(currentLvzBytes, row,masterTableInfo.stride==24u);
            if (pointer < 0x40u || pointer >= masterTableInfo.dataEnd) continue;
            if(wide&&readU32(currentLvzBytes,row+16u)!=0u)continue;

            auto next = std::upper_bound(starts.begin(), starts.end(), pointer);
            const size_t payloadEnd = next == starts.end() ? size_t(masterTableInfo.dataEnd) : size_t(*next);
            if (payloadEnd <= pointer) continue;

            if (!validatePackets(currentLvzBytes, pointer, payloadEnd, i, "LVZ")) continue;
            StorylandWorldMesh mesh;
            size_t descriptorOffset = pointer;
            if (!parseWorldOverlayMeshNear(currentLvzBytes, pointer, payloadEnd, 0xFFFFFFFFu, i, mesh, descriptorOffset, materialRowLength,wide,lcsPspWorldLayout) ||
                !mesh.emptyGeometry && (mesh.vertices.empty() || mesh.triangles.empty())) continue;

            mesh.rawOffset = descriptorOffset;
            mesh.textureScopeOffset = 0u;
            mesh.textureScopeInImg = false;
            shareGeometry(mesh, false);
            candidateStorage.push_back({std::move(mesh), uint64_t(descriptorOffset), "master LVZ", 0u, 0, 0, false});
            const CandidateMesh* candidate = &candidateStorage.back();
            masterLvzMeshes[i].push_back(candidate);
            meshesByResource[i].push_back(candidate);
        }
    }

    std::set<uint64_t> sectorContainerOffsets;
    for (const auto& sector : worldSectors) sectorContainerOffsets.insert(sector.imgOffset);

    // Authoritative VCS AreaInfo[] -> AERA AreaResource[] path.  These rows are
    // s16 RES, s16 CBaseModelInfo id, u32 chunk-relative pointer and account for
    // many high-number streamed models absent from sector-local tables.
    std::vector<std::tuple<uint32_t, int16_t, int16_t, uint32_t, uint32_t, uint32_t>> bestAreas;
    int bestAreaScore = -1;
    for (size_t pairOffset = 0x150; !wide && masterTableInfo.stride != 8u && pairOffset + 8 <= std::min<size_t>(currentLvzBytes.size(), 0x508); pairOffset += 4) {
        uint32_t count = readU32(currentLvzBytes, pairOffset);
        uint32_t table = readU32(currentLvzBytes, pairOffset + 4);
        if (count == 0 || count > 1024 || table < 0x20 || uint64_t(table) + uint64_t(count) * 16ull > currentLvzBytes.size()) continue;
        std::vector<std::tuple<uint32_t, int16_t, int16_t, uint32_t, uint32_t, uint32_t>> areas;
        for (uint32_t i = 0; i < count; ++i) {
            size_t row = size_t(table) + size_t(i) * 16u;
            int16_t cellX = readI16(currentLvzBytes, row);
            int16_t cellY = readI16(currentLvzBytes, row + 2);
            uint32_t fileOffset = readU32(currentLvzBytes, row + 4);
            uint32_t fileSize = readU32(currentLvzBytes, row + 8);
            uint32_t declaredResources = readU32(currentLvzBytes, row + 12);
            if (fileSize < 0x28 || uint64_t(fileOffset) + fileSize > currentImgBytes.size()) continue;
            if (!isAreaIdent(readU32(currentImgBytes, fileOffset))) continue;
            areas.emplace_back(i, cellX, cellY, fileOffset, fileSize, declaredResources);
        }
        if (areas.size() < std::min<size_t>(count, 3u)) continue;
        int score = int(areas.size() * 1000u) - std::abs(int(count) - int(areas.size()));
        if (pairOffset == 0x2F0) score += 100;
        if (score > bestAreaScore) { bestAreaScore = score; bestAreas = std::move(areas); }
    }

    for (const auto& area : bestAreas) {
        uint32_t areaIndex, base, fileSize, declaredResources;
        int16_t cellX, cellY;
        std::tie(areaIndex, cellX, cellY, base, fileSize, declaredResources) = area;
        int32_t resourceCount = readI32(currentImgBytes, size_t(base) + 0x20);
        uint32_t resourcesPointer = readU32(currentImgBytes, size_t(base) + 0x24);
        if (resourceCount <= 0 || resourceCount > 4096) continue;
        if (declaredResources <= 4096 && declaredResources != uint32_t(resourceCount)) {
            // Mismatch is diagnostic only; the validated AERA header is authoritative.
        }
        uint64_t table = uint64_t(base) + resourcesPointer;
        uint32_t reloc = readU32(currentImgBytes, size_t(base) + 0x10);
        uint64_t dataEnd = uint64_t(base) + ((reloc >= 0x20 && reloc <= fileSize) ? reloc : fileSize);
        dataEnd = std::min<uint64_t>(dataEnd, currentImgBytes.size());
        if (table < uint64_t(base) + 0x20ull || table + uint64_t(resourceCount) * 8ull > uint64_t(base) + fileSize) continue;

        std::vector<uint64_t> allocationStarts;
        for (int32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
            const uint32_t pointer = readU32(currentImgBytes, size_t(table) + size_t(rowIndex) * 8u + 4u);
            const uint64_t offset = uint64_t(base) + pointer;
            if (pointer >= 0x20u && offset < dataEnd) allocationStarts.push_back(offset);
        }
        std::sort(allocationStarts.begin(), allocationStarts.end());
        allocationStarts.erase(std::unique(allocationStarts.begin(), allocationStarts.end()), allocationStarts.end());

        for (int32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
            uint64_t row = table + uint64_t(rowIndex) * 8ull;
            int16_t resourceId = readI16(currentImgBytes, size_t(row));
            int16_t secondaryId = readI16(currentImgBytes, size_t(row) + 2);
            uint32_t pointer = readU32(currentImgBytes, size_t(row) + 4);
            if (resourceId < 0 || neededResourceIds.find(uint32_t(resourceId)) == neededResourceIds.end()) continue;
            uint64_t rawOffset = uint64_t(base) + pointer;
            if (pointer < 0x20 || rawOffset + 8 > dataEnd) continue;

            StorylandImgResourceRow record;
            record.sectorIndex = 0x80000000u + areaIndex;
            record.sectorX = uint32_t(int32_t(cellX));
            record.sectorY = uint32_t(int32_t(cellY));
            record.rowIndex = uint32_t(rowIndex);
            record.resourceId = uint32_t(resourceId);
            record.secondaryId = secondaryId;
            record.tableOffset = row;
            record.payloadOffset = rawOffset;
            const auto nextAllocation = std::upper_bound(allocationStarts.begin(), allocationStarts.end(), rawOffset);
            const uint64_t payloadEnd = nextAllocation == allocationStarts.end() ? dataEnd : *nextAllocation;
            record.payloadSize = payloadEnd - rawOffset;
            record.layout = "AERA s16_RES/s16_modelInfo/u32_ptr";
            record.usedByPlacement = true;

            size_t before = meshesByResource[uint32_t(resourceId)].size();
            rememberCandidate(record.sectorIndex, uint32_t(int32_t(cellY)), uint32_t(resourceId), rawOffset, payloadEnd,
                              "official AERA", false, &record, uint64_t(base), int32_t(cellX), int32_t(cellY), true);
            if (meshesByResource[uint32_t(resourceId)].size() > before) {
                officialAreaMeshes[uint32_t(resourceId)].push_back(meshesByResource[uint32_t(resourceId)].back());
            }
            imgResourceRowCache.push_back(std::move(record));
        }
    }

    // Additional WRLD headers (including interior and linked stream chunks)
    // need the same OverlayResource rules as the sector directory. Never treat
    // the master header as an IMG chunk, and never try absolute pointer forms.
    std::set<uint64_t> linkedContainers = sectorContainerOffsets;
    for (size_t header = 0x20u; header + 0x20u <= currentLvzBytes.size(); header += 4u) {
        if (readU32(currentLvzBytes, header) != WRLD_IDENT) continue;
        const uint32_t size = readU32(currentLvzBytes, header + 8u);
        const uint32_t dataEnd = readU32(currentLvzBytes, header + 12u);
        const uint32_t reloc = readU32(currentLvzBytes, header + 16u);
        const uint32_t relocCount = readU32(currentLvzBytes, header + 20u);
        const uint64_t base = readU32(currentLvzBytes, header + 24u);
        if (size < 0x28u || size > 0x04000000u || dataEnd < 0x20u || dataEnd > size ||
            reloc < dataEnd || uint64_t(reloc) + uint64_t(relocCount) * 4u > size ||
            base + size - 0x20u > currentImgBytes.size()) continue;
        if (!linkedContainers.insert(base).second) continue;
        const uint64_t end = base + dataEnd - 0x20u;
        if (base + 8u > end) continue;
        const uint32_t tablePointer = readWorldPointer(currentImgBytes, size_t(base),wide);
        const uint32_t count = readU16(currentImgBytes, size_t(base) + (wide?8u:4u));
        if (tablePointer < 0x20u || count == 0u || count > 4096u) continue;
        const uint64_t table = base + tablePointer - 0x20u;
        if (table < base || table + uint64_t(count) * slaveStride > end) continue;
        std::vector<std::pair<uint32_t, uint64_t>> rows;
        std::vector<uint64_t> starts{table};
        for (uint32_t index = 0u; index < count; ++index) {
            const uint32_t id = readU32(currentImgBytes, size_t(table) + size_t(index) * slaveStride+(wide?8u:0u));
            const uint32_t pointer = readWorldPointer(currentImgBytes, size_t(table) + size_t(index) * slaveStride+(wide?0u:4u),wide);
            if (pointer < 0x20u) continue;
            const uint64_t offset = base + pointer - 0x20u;
            if (offset < base || offset + 4u > end || (offset & 3u)) continue;
            rows.emplace_back(id, offset); starts.push_back(offset);
        }
        std::sort(starts.begin(), starts.end());
        starts.erase(std::unique(starts.begin(), starts.end()), starts.end());
        for (const auto& row : rows) {
            const auto next = std::upper_bound(starts.begin(), starts.end(), row.second);
            const uint64_t allocationEnd = next == starts.end() ? end : *next;
            rememberCandidate(0xB0000000u + uint32_t(header), 0xFFFFFFFFu, row.first, row.second,
                              allocationEnd, "linked WRLD OverlayResource", false, nullptr, base);
        }
    }
    // Material IDs identify textures, never the containing model. Headerless
    // strips without a Resource[] binding remain unresolved instead of being
    // assigned to RES or RES-1 by resemblance.

    for (const auto& count : placementCounts) {
        uint32_t sectorIndex = uint32_t(count.first >> 32);
        uint32_t resourceId = uint32_t(count.first & 0xFFFFFFFFu);
        StorylandResourceResolution resolution;
        resolution.sectorIndex = sectorIndex;
        resolution.resourceId = resourceId;
        resolution.placementCount = count.second;
        if (sectorIndex < worldSectors.size()) {
            resolution.sectorX = worldSectors[sectorIndex].sectorX;
            resolution.sectorY = worldSectors[sectorIndex].sectorY;
        }

        auto official = officialAreaMeshes.find(resourceId);
        auto master = masterLvzMeshes.find(resourceId);
        auto continuation = continuationMeshes.find(resourceId);
        auto exact = exactMeshes.find(count.first);
        uint64_t rowKey = (uint64_t(resolution.sectorY) << 32) | uint64_t(resourceId);
        auto rowCandidates = meshesByRowResource.find(rowKey);
        auto placementFitScore = [&](const CandidateMesh& candidate, const StorylandWorldPlacement& placement,
                                     double& outRadiusRatio, double& outCenterError) -> double {
            outRadiusRatio = std::numeric_limits<double>::infinity();
            outCenterError = std::numeric_limits<double>::infinity();
            if (candidate.mesh.vertices.empty()) return std::numeric_limits<double>::infinity();

            float minX = candidate.mesh.vertices.front().x;
            float maxX = minX;
            float minY = candidate.mesh.vertices.front().y;
            float maxY = minY;
            float minZ = candidate.mesh.vertices.front().z;
            float maxZ = minZ;
            if (candidate.mesh.bounds.valid) {
                minX = float(candidate.mesh.bounds.minimum[0]);
                minY = float(candidate.mesh.bounds.minimum[1]);
                minZ = float(candidate.mesh.bounds.minimum[2]);
                maxX = float(candidate.mesh.bounds.maximum[0]);
                maxY = float(candidate.mesh.bounds.maximum[1]);
                maxZ = float(candidate.mesh.bounds.maximum[2]);
            } else {
                for (const auto& vertex : candidate.mesh.vertices) {
                    minX = std::min(minX, vertex.x); maxX = std::max(maxX, vertex.x);
                    minY = std::min(minY, vertex.y); maxY = std::max(maxY, vertex.y);
                    minZ = std::min(minZ, vertex.z); maxZ = std::max(maxZ, vertex.z);
                }
            }

            double wx0 = std::numeric_limits<double>::infinity();
            double wy0 = wx0;
            double wz0 = wx0;
            double wx1 = -wx0;
            double wy1 = -wx0;
            double wz1 = -wx0;
            for (float x : {minX, maxX}) {
                for (float y : {minY, maxY}) {
                    for (float z : {minZ, maxZ}) {
                        const double wx = placement.matrix[0] * x + placement.matrix[4] * y + placement.matrix[8] * z + placement.matrix[12];
                        const double wy = placement.matrix[1] * x + placement.matrix[5] * y + placement.matrix[9] * z + placement.matrix[13];
                        const double wz = placement.matrix[2] * x + placement.matrix[6] * y + placement.matrix[10] * z + placement.matrix[14];
                        wx0 = std::min(wx0, wx); wx1 = std::max(wx1, wx);
                        wy0 = std::min(wy0, wy); wy1 = std::max(wy1, wy);
                        wz0 = std::min(wz0, wz); wz1 = std::max(wz1, wz);
                    }
                }
            }

            const double cx = (wx0 + wx1) * 0.5;
            const double cy = (wy0 + wy1) * 0.5;
            const double cz = (wz0 + wz1) * 0.5;
            const double radius = std::sqrt((wx1 - cx) * (wx1 - cx) +
                                            (wy1 - cy) * (wy1 - cy) +
                                            (wz1 - cz) * (wz1 - cz));
            const double targetRadius = std::max(0.0001, double(std::fabs(placement.boundRadius)));
            outCenterError = std::sqrt((cx - placement.boundX) * (cx - placement.boundX) +
                                       (cy - placement.boundY) * (cy - placement.boundY) +
                                       (cz - placement.boundZ) * (cz - placement.boundZ));
            outRadiusRatio = radius / targetRadius;
            if (!std::isfinite(outCenterError) || !std::isfinite(outRadiusRatio) || outRadiusRatio <= 0.0) {
                return std::numeric_limits<double>::infinity();
            }
            return outCenterError / targetRadius + std::fabs(std::log(outRadiusRatio));
        };

        auto candidateFitsPlacement = [&](const CandidateMesh& candidate, const StorylandWorldPlacement& placement,
                                          double* outScore = nullptr) -> bool {
            double radiusRatio = 0.0;
            double centerError = 0.0;
            const double score = placementFitScore(candidate, placement, radiusRatio, centerError);
            if (outScore != nullptr) *outScore = score;
            if (!std::isfinite(score)) return false;

            const double targetRadius = std::max(0.0001, double(std::fabs(placement.boundRadius)));
            const double normalizedCenterError = centerError / targetRadius;

            // Retail WRLD placements carry a world-space bounding sphere.  A
            // decoded payload which becomes only a tiny fraction of that sphere,
            // or explodes far beyond it, is almost certainly a false mesh parse
            // or a RES collision from another container.  This is especially
            // visible on VCS UNDERWATER/seabed resources because their legitimate
            // matrices intentionally use large 256/512 basis scales.
            if (radiusRatio < 0.18 || radiusRatio > 2.75) return false;
            if (normalizedCenterError > 1.75) return false;
            return score <= 2.65;
        };

        auto scopeMatchesPlacement = [&](const CandidateMesh& candidate) {
            if (!candidate.hasScopeCell) return true;
            return candidate.scopeCellX == int32_t(resolution.sectorX / 3u) &&
                   candidate.scopeCellY == int32_t(resolution.sectorY / 3u);
        };

        auto chooseByPlacement = [&](const std::vector<const CandidateMesh*>& candidates) -> const CandidateMesh* {
            if (candidates.empty()) return nullptr;
            auto placementIt = firstPlacementByKey.find(count.first);
            if (placementIt == firstPlacementByKey.end() || placementIt->second == nullptr) return nullptr;
            const StorylandWorldPlacement& placement = *placementIt->second;
            const CandidateMesh* best = nullptr;
            double bestScore = std::numeric_limits<double>::infinity();
            for (const CandidateMesh* candidatePointer : candidates) {
                const CandidateMesh& candidate = *candidatePointer;
                if (!scopeMatchesPlacement(candidate)) continue;
                if (candidate.mesh.emptyGeometry) return &candidate;
                double score = std::numeric_limits<double>::infinity();
                if (!candidateFitsPlacement(candidate, placement, &score)) continue;
                if (score < bestScore) {
                    bestScore = score;
                    best = &candidate;
                }
            }
            return best;
        };

        auto chooseAreaLocalCandidate = [&](const std::vector<const CandidateMesh*>& candidates) -> const CandidateMesh* {
            if (candidates.empty()) return nullptr;
            auto placementIt = firstPlacementByKey.find(count.first);
            if (placementIt == firstPlacementByKey.end() || placementIt->second == nullptr) return nullptr;
            const StorylandWorldPlacement& placement = *placementIt->second;
            const int32_t expectedCellX = int32_t(placement.sectorX / 3u);
            const int32_t expectedCellY = int32_t(placement.sectorY / 3u);

            if (psp) {
                const CandidateMesh* authoritative = nullptr;
                size_t matchingResources = 0;
                for (const CandidateMesh* candidate : candidates) {
                    if (!candidate->hasScopeCell || candidate->scopeCellX != expectedCellX ||
                        candidate->scopeCellY != expectedCellY) continue;
                    authoritative = candidate;
                    ++matchingResources;
                }
                // An exact AERA cell/Resource[] binding is authoritative. Light
                // submeshes legitimately cover only part of the instance sphere.
                if (matchingResources == 1u) return authoritative;
            }
            const CandidateMesh* best = nullptr;
            int bestCellDistance = (std::numeric_limits<int>::max)();
            double bestGeometryScore = std::numeric_limits<double>::infinity();
            for (const CandidateMesh* candidatePointer : candidates) {
                const CandidateMesh& candidate = *candidatePointer;
                if (!scopeMatchesPlacement(candidate)) continue;
                if (!candidate.hasScopeCell) continue;
                const int cellDistance = std::abs(candidate.scopeCellX - expectedCellX) +
                                         std::abs(candidate.scopeCellY - expectedCellY);
                if (cellDistance != 0) continue;
                double geometryScore = std::numeric_limits<double>::infinity();
                // The AREA resource id is only local to its streaming cell.
                // A cell match alone does not prove that a decoded mesh belongs
                // to this placement; refuse geometry with incompatible bounds.
                if (!candidateFitsPlacement(candidate, placement, &geometryScore)) continue;
                if (cellDistance < bestCellDistance ||
                    (cellDistance == bestCellDistance && geometryScore < bestGeometryScore)) {
                    best = &candidate;
                    bestCellDistance = cellDistance;
                    bestGeometryScore = geometryScore;
                }
            }
            return best;
        };

        auto chooseBestExactByPlacement = [&](const std::vector<const CandidateMesh*>& candidates) -> const CandidateMesh* {
            if (candidates.empty()) return nullptr;
            auto placementIt = firstPlacementByKey.find(count.first);
            if (placementIt == firstPlacementByKey.end() || placementIt->second == nullptr) return candidates.front();
            const StorylandWorldPlacement& placement = *placementIt->second;
            const CandidateMesh* best = nullptr;
            double bestScore = std::numeric_limits<double>::infinity();
            for (const CandidateMesh* candidatePointer : candidates) {
                const CandidateMesh& candidate = *candidatePointer;
                if (!scopeMatchesPlacement(candidate)) continue;
                double radiusRatio = 0.0;
                double centerError = 0.0;
                const double score = placementFitScore(candidate, placement, radiusRatio, centerError);
                if (!std::isfinite(score)) continue;
                if (score < bestScore) { bestScore = score; best = &candidate; }
            }
            return best;
        };

        const CandidateMesh* officialChoice = official == officialAreaMeshes.end() ? nullptr : chooseAreaLocalCandidate(official->second);

        if (exact != exactMeshes.end() && !exact->second.empty()) {
            // Several structurally-valid parses can exist for the same exact
            // (sector, RES) pair because retail tables are probed through more
            // than one row layout.  Choose the best geometric fit instead of
            // trusting the first decoded candidate unconditionally.
            resolution.candidateCount = uint32_t(exact->second.size());
            const CandidateMesh* choice = chooseByPlacement(exact->second);
            if (choice == nullptr && exact->second.size() == 1u &&
                scopeMatchesPlacement(*exact->second.front())) {
                choice = exact->second.front();
            }
            if (choice != nullptr) {
                resolution.source = exact->second.size() == 1u ? "same-sector" : "same-sector verified";
                resolution.payloadOffset = choice->payloadOffset;
                StorylandWorldMesh linked = choice->mesh;
                linked.sectorIndex = sectorIndex;
                worldMeshCache.push_back(std::move(linked));
            } else {
                resolution.source = "conflict";
            }
        } else if (officialChoice != nullptr) {
            resolution.source = "official AERA";
            resolution.candidateCount = uint32_t(official->second.size());
            resolution.payloadOffset = officialChoice->payloadOffset;
            StorylandWorldMesh linked = officialChoice->mesh;
            linked.sectorIndex = sectorIndex;
            worldMeshCache.push_back(std::move(linked));
        } else if (rowCandidates != meshesByRowResource.end() && !rowCandidates->second.empty()) {
            resolution.candidateCount = uint32_t(rowCandidates->second.size());
            const CandidateMesh* choice = chooseByPlacement(rowCandidates->second);
            if (choice == nullptr && rowCandidates->second.size() == 1u && scopeMatchesPlacement(*rowCandidates->second.front())) {
                // A single same-row candidate is deterministic.  Do not manufacture
                // a Missing/Conflict state merely because its retail placement sphere
                // is a poor geometric fit for Storyland's decoded bounds.
                choice = rowCandidates->second.front();
            }
            if (choice != nullptr) {
                resolution.source = rowCandidates->second.size() == 1u ? "same-row" : "same-row verified";
                resolution.payloadOffset = choice->payloadOffset;
                StorylandWorldMesh linked = choice->mesh;
                linked.sectorIndex = sectorIndex;
                worldMeshCache.push_back(std::move(linked));
            } else {
                // Same-row resource ids can be reused by different streamed
                // sectors. Do not substitute geometry with an invalid fit.
                resolution.source = "conflict";
            }
        } else if (master != masterLvzMeshes.end() && !master->second.empty()) {
            resolution.candidateCount = uint32_t(master->second.size());
            const CandidateMesh* choice = chooseByPlacement(master->second);
            if (choice == nullptr && master->second.size() == 1u) {
                // Master Resource[] is an authoritative ID->payload table.  If it has
                // exactly one valid decoded model for this ID, use it regardless of
                // placement-bound heuristics.
                choice = master->second.front();
            }
            if (choice != nullptr) {
                resolution.source = "master LVZ";
                resolution.payloadOffset = choice->payloadOffset;
                StorylandWorldMesh linked = choice->mesh;
                linked.sectorIndex = sectorIndex;
                worldMeshCache.push_back(std::move(linked));
            } else {
                // Multiple master candidates without a valid placement match
                // are ambiguous; selecting one at random distorts the world.
                resolution.source = "conflict";
            }
        } else if (continuation != continuationMeshes.end() && !continuation->second.empty()) {
            resolution.candidateCount = uint32_t(continuation->second.size());
            const CandidateMesh* choice = chooseByPlacement(continuation->second);
            if (choice == nullptr && continuation->second.size() == 1u) {
                choice = continuation->second.front();
            }
            if (choice != nullptr) {
                resolution.source = "IMG continuation";
                resolution.payloadOffset = choice->payloadOffset;
                StorylandWorldMesh linked = choice->mesh;
                linked.sectorIndex = sectorIndex;
                worldMeshCache.push_back(std::move(linked));
            } else {
                resolution.source = "conflict";
            }
        } else {
            auto candidates = meshesByResource.find(resourceId);
            resolution.candidateCount = candidates == meshesByResource.end() ? 0u : uint32_t(candidates->second.size());
            if (candidates == meshesByResource.end() || candidates->second.empty()) {
                // A WRLD placement does not imply that its model payload must live
                // in this LVZ/IMG pair. VCS legitimately references models from
                // other streamed archives and the global model pool. Calling those
                // references "missing" made healthy retail data look corrupt.
                bool hasLocalRow = false;
                for (const StorylandImgResourceRow& row : imgResourceRowCache) {
                    if (row.resourceId == resourceId) {
                        hasLocalRow = true;
                        break;
                    }
                }
                resolution.source = hasLocalRow ? "local unsupported" : "external reference";
            } else {
                const CandidateMesh* choice = chooseByPlacement(candidates->second);
                if (choice == nullptr && candidates->second.size() == 1u && scopeMatchesPlacement(*candidates->second.front())) {
                    // One structurally valid payload for a used RES is deterministic.
                    // Keep placement-fit scoring for genuine duplicate-ID cases only.
                    choice = candidates->second.front();
                }
                if (choice != nullptr) {
                    resolution.source = candidates->second.size() == 1u
                        ? "unique linked sector"
                        : "placement-fit exact RES";
                    resolution.payloadOffset = choice->payloadOffset;
                    StorylandWorldMesh linked = choice->mesh;
                    linked.sectorIndex = sectorIndex;
                    worldMeshCache.push_back(std::move(linked));
                } else {
                    std::vector<const CandidateMesh*> structuredCandidates;
                    for (const CandidateMesh* candidatePointer : candidates->second) {
                        const CandidateMesh& candidate = *candidatePointer;
                        if (candidate.source == "IMG continuation") continue;
                        structuredCandidates.push_back(&candidate);
                    }
                    const CandidateMesh* fallback = chooseBestExactByPlacement(structuredCandidates);
                    if (fallback != nullptr) {
                        resolution.source = "exact RES fit fallback";
                        resolution.payloadOffset = fallback->payloadOffset;
                        StorylandWorldMesh linkedMesh = fallback->mesh;
                        linkedMesh.sectorIndex = sectorIndex;
                        worldMeshCache.push_back(std::move(linkedMesh));
                    } else {
                        resolution.source = "conflict";
                    }
                }
            }
        }
        const bool linked=!worldMeshCache.empty()&&worldMeshCache.back().sectorIndex==sectorIndex&&
            worldMeshCache.back().resourceIndex==resourceId;
        if(!linked) {
            const CandidateMesh* recovered=officialChoice;
            if(!recovered&&master!=masterLvzMeshes.end()) {
                recovered=chooseByPlacement(master->second);
                if(!recovered&&master->second.size()==1)recovered=master->second.front();
            }
            if(recovered&&!recovered->mesh.emptyGeometry) {
                resolution.source=officialChoice?"recovered official AERA":"recovered master LVZ";
                resolution.payloadOffset=recovered->payloadOffset;
                StorylandWorldMesh mesh=recovered->mesh;mesh.sectorIndex=sectorIndex;
                worldMeshCache.push_back(std::move(mesh));
            }
        }
        if (!worldMeshCache.empty() && worldMeshCache.back().sectorIndex == sectorIndex &&
            worldMeshCache.back().resourceIndex == resourceId && worldMeshCache.back().emptyGeometry) {
            resolution.source = "empty geometry";
        }
        resourceResolutionCache.push_back(std::move(resolution));
    }

    // Keep newly-added master Resource[] models visible even before they have a
    // world placement.  Retail resource availability and placement are separate
    // concepts; a resource does not need a WRLD instance merely to exist.
    for (const auto& namedResource : masterResourceNameOverrides) {
        const uint32_t resourceId = namedResource.first;
        bool alreadyVisible = false;
        for (const StorylandWorldMesh& mesh : worldMeshCache) {
            if (mesh.resourceIndex == resourceId) { alreadyVisible = true; break; }
        }
        if (alreadyVisible) continue;
        auto master = masterLvzMeshes.find(resourceId);
        if (master == masterLvzMeshes.end() || master->second.empty()) continue;
        StorylandWorldMesh unplaced = master->second.front()->mesh;
        unplaced.sectorIndex = 0xFFFFFFFFu;
        worldMeshCache.push_back(std::move(unplaced));
    }
    for(const auto& mesh:worldMeshCache)
        if(mesh.emptyGeometry||(!mesh.vertices.empty()&&!mesh.triangles.empty()))
            decodedWorldMeshKeys.insert((uint64_t(mesh.sectorIndex)<<32)|mesh.resourceIndex);

    // The compiled VCS Resource[] availability map describes the initially
    // resident streaming allocation, not whether an authored instance exists.
    // Recover only static, non-light instances for which the actual sector/RES
    // geometry was decoded successfully.  Keep the real owner sector as the
    // membership so streaming and conditional building swaps still work.
    // Without this recovery, parts of MAINLA's Fort Baxter ground and several
    // NORMAL/ROADS meshes have no membership and can never be rendered.
    if (compiledSectorLod && !lcsNativeSectorSelection) {
        for (StorylandWorldPlacement& placement : worldPlacements) {
            if (!placement.compiledSectorVisibility ||
                !placement.visibilitySectors.empty() ||
                placement.passName == "LIGHTS" ||
                placement.sectorIndex >= worldSectors.size()) continue;
            const uint64_t key = (uint64_t(placement.sectorIndex) << 32) |
                uint64_t(placement.resourceIndex);
            if (decodedWorldMeshKeys.count(key) != 0)
                placement.visibilitySectors.push_back(placement.sectorIndex);
        }
    }
}

bool StorylandArchiveBrowser::buildEntriesFromMobileLcsImg(std::string& errorMessage) {
    archiveEntries.clear();
    worldPlacements.clear();
    worldSectors.clear();
    compiledSectorLod=false;
    lcsNativeSectorSelection=false;
    worldBuildingSwaps.clear();
    lcsPlacementConditions.clear();lcsSectorConditions.clear();lcsWorldLayout=false;lcsPspWorldLayout=false;
    decodedWorldMeshKeys.clear();
    resetBuildingSwaps();
    worldMeshCache.clear();
    pspWorldMeshPreview = false;
    masterMeshResourceIdCache.clear();
    directTextureCache.clear();
    imgResourceRowCache.clear();
    resourceResolutionCache.clear();

    if (currentImgBytes.size() < 2048u) {
        errorMessage = "IMG is too small to be a Mobile LCS raw gta3.img archive.";
        return false;
    }

    std::map<std::string, uint32_t> duplicateNames;
    uint32_t mdlCount = 0u;
    uint32_t dffCount = 0u;
    uint32_t txdCount = 0u;
    uint32_t textureCount = 0u;

    // May-2005 PSPHR archives contain sector-aligned Leeds MDL payloads and
    // may have no usable companion metadata at all.
    for (size_t mdlSector = 0u; mdlSector * 2048u + 0x20u <= currentImgBytes.size(); ++mdlSector) {
        const size_t offset = mdlSector * 2048u;
        if (readU32(currentImgBytes, offset) != 0x006D646Cu) continue;
        const uint32_t declaredSize = readU32(currentImgBytes, offset + 8u);
        if (declaredSize < 0x20u || declaredSize > 0x08000000u ||
            uint64_t(offset) + uint64_t(declaredSize) > currentImgBytes.size()) continue;

        StorylandArchiveEntry entry;
        entry.index = uint32_t(archiveEntries.size());
        entry.startSector = uint32_t(mdlSector);
        entry.sectorCount = uint32_t((uint64_t(declaredSize) + 2047ull) / 2048ull);
        entry.byteOffset = uint64_t(offset);
        entry.byteSize = declaredSize;
        entry.chunkIdent = MDL_IDENT;
        entry.usesLvzChunkHeader = false;
        char name[96] = {};
        std::snprintf(name, sizeof(name), "beta_psp_mdl_%05u.mdl", entry.startSector);
        entry.name = name;
        archiveEntries.push_back(std::move(entry));
        ++mdlCount;
    }

    size_t sector = 0;
    while (sector * 2048u + 12u <= currentImgBytes.size()) {
        size_t offset = sector * 2048u;
        size_t clumpSize = 0;
        if (!mobileLcsRawClumpAt(currentImgBytes, offset, clumpSize)) {
            ++sector;
            continue;
        }

        StorylandArchiveEntry entry;
        entry.index = uint32_t(archiveEntries.size());
        entry.startSector = uint32_t(sector);
        entry.sectorCount = uint32_t((clumpSize + 2047u) / 2048u);
        entry.byteOffset = uint64_t(offset);
        entry.byteSize = uint64_t(std::min(currentImgBytes.size() - offset,
            std::max<size_t>(2048u, ((clumpSize + 2047u) / 2048u) * 2048u)));
        entry.chunkIdent = 0x10u;
        entry.usesLvzChunkHeader = false;

        std::string stem = mobileLcsFrameNameFromClump(currentImgBytes, offset, clumpSize);
        if (stem.empty()) {
            char fallback[64] = {};
            std::snprintf(fallback, sizeof(fallback), "mobile_lcs_%05u", entry.index);
            stem = fallback;
        }
        std::string key = stem;
        std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        uint32_t duplicate = duplicateNames[key]++;
        if (duplicate != 0u) {
            char suffix[24] = {};
            std::snprintf(suffix, sizeof(suffix), "_%03u", duplicate);
            stem += suffix;
        }
        entry.name = stem + ".dff";
        archiveEntries.push_back(std::move(entry));
        dffCount++;

        sector += std::max<size_t>(1u, (clumpSize + 2047u) / 2048u);
    }

    for (size_t textureSector = 0u; textureSector * 2048u + 12u <= currentImgBytes.size(); ++textureSector) {
        size_t offset = textureSector * 2048u;
        size_t dictionarySize = 0u;
        std::vector<std::string> textureNames;
        if (!mobileLcsRawTextureDictionaryAt(currentImgBytes, offset, dictionarySize, textureNames)) continue;

        StorylandArchiveEntry entry;
        entry.index = uint32_t(archiveEntries.size());
        entry.startSector = uint32_t(textureSector);
        entry.sectorCount = uint32_t(std::max<size_t>(1u, (dictionarySize + 2047u) / 2048u));
        entry.byteOffset = uint64_t(offset);
        entry.byteSize = uint64_t(std::min(currentImgBytes.size() - offset,
            size_t(entry.sectorCount) * 2048u));
        entry.chunkIdent = 0x16u;
        entry.usesLvzChunkHeader = false;
        entry.textureNames = std::move(textureNames);

        std::string firstTexture = entry.textureNames.empty() ? std::string("textures") : entry.textureNames.front();
        firstTexture = mobileLcsSanitizeEntryStem(firstTexture);
        if (firstTexture.empty()) firstTexture = "textures";
        char name[128] = {};
        std::snprintf(name, sizeof(name), "mobile_lcs_txd_%05u_%s.txd", entry.startSector, firstTexture.c_str());
        entry.name = name;

        textureCount += uint32_t(entry.textureNames.size());
        txdCount++;
        archiveEntries.push_back(std::move(entry));

    }

    uint32_t ifpCount = 0u;
    for (size_t offset = 0u; offset + 8u <= currentImgBytes.size(); offset += 2048u) {
        if (readU32(currentImgBytes, offset) != 0x4B504E41u) continue;
        const uint64_t length = uint64_t(readU32(currentImgBytes, offset + 4u)) + 8u;
        if (length > currentImgBytes.size() - offset || length < 20u) continue;
        std::vector<uint8_t> bytes(currentImgBytes.begin() + offset, currentImgBytes.begin() + offset + size_t(length));
        StorylandAnimFile animation;
        std::string error;
        if (!animation.loadFromMemory(bytes, L"embedded.ifp", error)) continue;
        StorylandArchiveEntry entry;
        entry.startSector = uint32_t(offset / 2048u);
        entry.sectorCount = uint32_t((length + 2047u) / 2048u);
        entry.byteOffset = offset;
        entry.byteSize = std::min<uint64_t>(currentImgBytes.size() - offset, uint64_t(entry.sectorCount) * 2048u);
        entry.chunkIdent = 0x4B504E41u;
        entry.usesLvzChunkHeader = false;
        const std::string stem = animation.stringHints().empty() ? "animation" : mobileLcsSanitizeEntryStem(animation.stringHints().front());
        entry.name = stem + "_" + std::to_string(entry.startSector) + ".ifp";
        archiveEntries.push_back(std::move(entry));
        ++ifpCount;
    }

    if (archiveEntries.empty()) {
        errorMessage = "No readable Mobile LCS models or PSP textures were found. Storyland cannot open this gta3.img format.";
        return false;
    }

    std::sort(archiveEntries.begin(), archiveEntries.end(), [](const StorylandArchiveEntry& a, const StorylandArchiveEntry& b) {
        if (a.byteOffset != b.byteOffset) return a.byteOffset < b.byteOffset;
        return a.chunkIdent < b.chunkIdent;
    });
    // Some native model tails extend past the Clump length. Without a DIR,
    // retain bytes up to the next recognized sector start instead of cutting
    // those tails off. Collision files also mark an allocation boundary.
    std::vector<uint64_t> boundaries;
    for (const auto& entry : archiveEntries) boundaries.push_back(entry.byteOffset);
    for (size_t offset = 0u; offset + 32u <= currentImgBytes.size(); offset += 2048u) {
        if (readU32(currentImgBytes, offset) != 0x4C4C4F43u) continue;
        const uint32_t length = readU32(currentImgBytes, offset + 4u);
        if (length >= 24u && uint64_t(length) + 8u <= currentImgBytes.size() - offset)
            boundaries.push_back(offset);
    }
    boundaries.push_back(currentImgBytes.size());
    std::sort(boundaries.begin(), boundaries.end());
    for (size_t index = 0u; index < archiveEntries.size(); ++index) {
        auto& entry = archiveEntries[index];
        entry.index = uint32_t(index);
        const auto next = std::upper_bound(boundaries.begin(), boundaries.end(), entry.byteOffset);
        if (next != boundaries.end() && *next >= entry.byteOffset + entry.byteSize) {
            entry.byteSize = *next - entry.byteOffset;
            entry.sectorCount = uint32_t((entry.byteSize + 2047u) / 2048u);
        }
    }

    currentImgKind = StorylandImgKind::MobileLcsRaw;
    currentLevelSummary = "Mobile LCS IMG scan: " + std::to_string(mdlCount) +
        " MDL models, " + std::to_string(dffCount) +
        " DFF models, " + std::to_string(txdCount) +
        " PSP texture collections, " + std::to_string(textureCount) +
        " named textures, " + std::to_string(ifpCount) + " IFP animation collections. File names come from the matching DIR when available.";
    currentImgSize = currentImgBytes.size();
    errorMessage.clear();
    return true;
}

bool StorylandArchiveBrowser::buildEntriesFromRawStoriesImg(std::string& errorMessage) {
    archiveEntries.clear();
    worldPlacements.clear();
    worldSectors.clear();
    compiledSectorLod=false;
    lcsNativeSectorSelection=false;
    worldBuildingSwaps.clear();
    resetBuildingSwaps();
    worldMeshCache.clear();
    pspWorldMeshPreview = false;
    masterMeshResourceIdCache.clear();
    directTextureCache.clear();
    imgResourceRowCache.clear();
    resourceResolutionCache.clear();

    if (currentImgBytes.size() < 2048u) {
        errorMessage = "IMG is too small to be a Stories streaming archive.";
        return false;
    }

    struct RawStart {
        uint32_t sector = 0;
        uint32_t ident = 0;
        const char* ext = nullptr;
        const char* label = nullptr;
    };
    std::vector<RawStart> starts;
    uint32_t xtxCount = 0, mdlCount = 0, animCount = 0, col2Count = 0;
    uint32_t pspTextureEvidence = 0, ps2TextureEvidence = 0;
    const size_t sectorCount = currentImgBytes.size() / 2048u;
    starts.reserve(sectorCount / 8u);

    for (size_t sector = 0; sector < sectorCount; ++sector) {
        const size_t off = sector * 2048u;
        const uint32_t ident = readU32(currentImgBytes, off);
        RawStart start;
        start.sector = static_cast<uint32_t>(sector);
        start.ident = ident;
        if (ident == 0x00746578u) { // Shared PSP/PS2 XTX/XET signature.
            start.ext = ".xtx"; start.label = "xtx"; ++xtxCount;
            const uint32_t size = readU32(currentImgBytes, off + 8u);
            if (size >= 0x30u && size <= currentImgBytes.size() - off) {
                const uint32_t marker = readU32(currentImgBytes, off + 0x20u);
                const uint32_t link = readU32(currentImgBytes, off + 0x2Cu);
                if (link >= 0x38u && uint64_t(link) + 0x48u <= size) {
                    const uint32_t header = readU32(currentImgBytes, off + link - 8u);
                    if (header >= 0x30u && uint64_t(header) + 16u <= size) {
                        const size_t h = off + header;
                        const uint32_t raster = readU32(currentImgBytes, h + 4u);
                        const uint16_t pitch = uint16_t(currentImgBytes[h+8u]) | uint16_t(currentImgBytes[h+9u]) << 8u;
                        const uint16_t flags = uint16_t(currentImgBytes[h+14u]) | uint16_t(currentImgBytes[h+15u]) << 8u;
                        StorylandPspTextureLayout layout;
                        if ((marker == 0x106u || marker == 0xCC06u) && raster >= 0x30u &&
                            storylandResolvePspNativeTextureLayout(raster, currentImgBytes[h+10u],
                                currentImgBytes[h+11u], currentImgBytes[h+12u], currentImgBytes[h+13u],
                                pitch, flags, size, layout)) ++pspTextureEvidence;
                        else if (marker == 0x8606u || marker == 0xCC06u) ++ps2TextureEvidence;
                    }
                }
            }
        } else if (ident == 0x006d646cu) { // Leeds MDL
            start.ext = ".mdl"; start.label = "mdl"; ++mdlCount;
        } else if (ident == 0x616e696du) { // PS2 Leeds ANIM: bytes "mina"
            start.ext = ".anim"; start.label = "anim"; ++animCount;
        } else if (ident == 0x636f6c32u) { // COL2
            start.ext = ".col2"; start.label = "col2"; ++col2Count;
        } else {
            continue;
        }
        starts.push_back(start);
    }

    // A raw PS2 Stories IMG has many sector-aligned Leeds MDL/XTX resources.
    // Requiring both families prevents isolated bytes inside some other GTA IMG
    // from being mistaken for a VCS/LCS PS2 streaming archive.
    if (xtxCount < 4u || mdlCount < 4u) {
        errorMessage = "Storyland could not recognize this IMG as a Stories model and texture archive.";
        return false;
    }

    const bool psp = pspTextureEvidence >= 4u && pspTextureEvidence > ps2TextureEvidence;
    std::sort(starts.begin(), starts.end(), [](const RawStart& a, const RawStart& b) {
        return a.sector < b.sector;
    });
    for (size_t i = 0; i < starts.size(); ++i) {
        const uint32_t startSector = starts[i].sector;
        const uint32_t nextSector = i + 1u < starts.size()
            ? starts[i + 1u].sector
            : static_cast<uint32_t>(sectorCount);
        if (nextSector <= startSector) continue;

        StorylandArchiveEntry entry;
        entry.index = static_cast<uint32_t>(archiveEntries.size());
        entry.startSector = startSector;
        entry.sectorCount = nextSector - startSector;
        entry.byteOffset = uint64_t(startSector) * 2048ull;
        entry.byteSize = uint64_t(entry.sectorCount) * 2048ull;
        entry.chunkIdent = starts[i].ident;
        entry.usesLvzChunkHeader = false;
        char name[96] = {};
        std::snprintf(name, sizeof(name), "raw_%s_%s_s%05u%s", psp ? "psp" : "ps2", starts[i].label, startSector, starts[i].ext);
        entry.name = name;
        archiveEntries.push_back(std::move(entry));
    }

    currentImgKind = psp ? StorylandImgKind::PspStoriesRaw : StorylandImgKind::Ps2StoriesRaw;
    currentLevelSummary = std::string(psp ? "PSP" : "PS2") + " Stories IMG scan: " + std::to_string(xtxCount) +
        " possible XTX files, " + std::to_string(mdlCount) + " possible MDL files, " + std::to_string(animCount) +
        " possible ANIM files, " + std::to_string(col2Count) +
        " possible COL2 files. Open the matching GAME.DTZ/LVZ for the original file names and stored sizes.";
    currentImgSize = currentImgBytes.size();
    errorMessage.clear();
    return true;
}

bool StorylandArchiveBrowser::buildEntriesFromLvzAndImg(std::string& errorMessage) {
    archiveEntries.clear();

    if (currentLvzBytes.size() < 0x20) {
        errorMessage = "The unpacked LVZ file is too small.";
        return false;
    }

    if (currentImgSize == 0) {
        errorMessage = "Companion IMG is empty or missing.";
        return false;
    }

    uint32_t topIdent = readU32(currentLvzBytes, 0);
    uint32_t topFileSize = readU32(currentLvzBytes, 8);
    uint32_t topDataSize = readU32(currentLvzBytes, 12);
    std::vector<std::pair<uint32_t, uint32_t>> sectorRows;
    StorylandMasterResourceTableInfo resources;
    const bool lcsWorld = readSectorRowsFromLvz(currentLvzBytes, sectorRows) &&
        (sectorRows.size() == 47u || (sectorRows.size() == 37u &&
            locateMasterResourceTable(currentLvzBytes, resources) && resources.stride == 8u));

    uint32_t worldCount = 0;
    uint32_t areaCount = 0;
    uint32_t mdlCount = 0;
    uint32_t texCount = 0;
    uint32_t otherCount = 0;
    uint32_t scannedAreaHeaderCount = 0;
    std::set<std::tuple<uint64_t, uint64_t, uint32_t>> entryRanges;
    std::set<std::pair<uint64_t, uint32_t>> entryLocations;

    for (size_t offset = 0; offset + 0x20 <= currentLvzBytes.size(); offset += 4) {
        if (isAreaIdent(readU32(currentLvzBytes, offset))) scannedAreaHeaderCount++;
        uint32_t ident = readU32(currentLvzBytes, offset + 0);
        if (!knownChunkIdent(ident)) continue;

        uint32_t fileSize = readU32(currentLvzBytes, offset + 8);
        uint32_t globalTab = readU32(currentLvzBytes, offset + 0x18);

        if (fileSize < 0x20 || fileSize > 0x08000000) continue;
        if (globalTab >= currentImgSize) continue;
        if (uint64_t(globalTab) + uint64_t(fileSize - 0x20) > currentImgSize) continue;

        StorylandArchiveEntry entry;
        entry.index = uint32_t(archiveEntries.size());
        entry.startSector = globalTab / 2048u;
        entry.sectorCount = (fileSize + 2047u) / 2048u;
        entry.byteOffset = globalTab;
        entry.byteSize = fileSize - 0x20u;
        entry.lvzHeaderOffset = uint32_t(offset);
        entry.chunkIdent = ident;
        entry.usesLvzChunkHeader = true;

        uint32_t typeIndex = 0;
        if (ident == WRLD_IDENT) typeIndex = worldCount++;
        else if (isAreaIdent(ident)) typeIndex = areaCount++;
        else if (ident == MDL_IDENT) typeIndex = mdlCount++;
        else if (ident == TEX_IDENT) typeIndex = texCount++;
        else typeIndex = otherCount++;

        char name[96] = {};
        if (ident == WRLD_IDENT) std::snprintf(name, sizeof(name), "world%u.wrld", typeIndex);
        else if (isAreaIdent(ident)) std::snprintf(name, sizeof(name), "area%u.area", typeIndex);
        else if (ident == MDL_IDENT) std::snprintf(name, sizeof(name), "model%u.mdl", typeIndex);
        else if (ident == TEX_IDENT) std::snprintf(name, sizeof(name), "texture%u%s", typeIndex, lcsWorld ? ".chk" : ".xtx");
        else std::snprintf(name, sizeof(name), "resource%u%s", typeIndex, extensionForIdent(ident).c_str());
        entry.name = name;

        if (entryRanges.emplace(entry.byteOffset, entry.byteSize, entry.chunkIdent).second) {
            entryLocations.emplace(entry.byteOffset, entry.chunkIdent);
            archiveEntries.push_back(std::move(entry));
        }
    }

    // VCS AREA is not stored as ASCII "AREA" records in the inflated LVZ.
    // The master WRLD has count/table pairs that point to 16-byte descriptors:
    //   u32 area_id, u32 img_offset, u32 file_size, u32 unknown/resource_count
    // The actual chunk in IMG starts with "AERA" and contains models/textures.
    uint32_t areaDescriptorTableCount = 0;
    uint32_t areaDescriptorEntryCount = 0;
    std::set<std::pair<int16_t, int16_t>> namedAreaCoordinates;
    for (size_t meta = 0x20; meta + 8 <= std::min<size_t>(currentLvzBytes.size(), 0x380); meta += 4) {
        uint32_t descriptorCount = readU32(currentLvzBytes, meta + 0);
        uint32_t descriptorTable = readU32(currentLvzBytes, meta + 4);
        if (descriptorCount == 0 || descriptorCount > 4096) continue;
        if (descriptorTable < 0x40 || descriptorTable + uint64_t(descriptorCount) * 16ull > currentLvzBytes.size()) continue;

        uint32_t validRows = 0;
        uint32_t sampleRows = std::min<uint32_t>(descriptorCount, 16u);
        for (uint32_t i = 0; i < sampleRows; ++i) {
            size_t row = size_t(descriptorTable) + size_t(i) * 16u;
            uint32_t imgOffset = readU32(currentLvzBytes, row + 4);
            uint32_t fileSize = readU32(currentLvzBytes, row + 8);
            if (fileSize < 0x20 || fileSize > 0x02000000) continue;
            if (uint64_t(imgOffset) + uint64_t(fileSize) > currentImgBytes.size()) continue;
            if (isAreaIdent(readU32(currentImgBytes, imgOffset))) validRows++;
        }

        if (validRows == 0) continue;
        if (descriptorCount > 3 && validRows < std::min<uint32_t>(sampleRows, 3u)) continue;

        areaDescriptorTableCount++;
        for (uint32_t i = 0; i < descriptorCount; ++i) {
            size_t row = size_t(descriptorTable) + size_t(i) * 16u;
            uint32_t imgOffset = readU32(currentLvzBytes, row + 4);
            uint32_t tableFileSize = readU32(currentLvzBytes, row + 8);
            uint32_t areaIdent = imgOffset + 4 <= currentImgBytes.size() ? readU32(currentImgBytes, imgOffset) : 0;
            if (!isAreaIdent(areaIdent)) continue;

            uint32_t headerFileSize = readU32(currentImgBytes, size_t(imgOffset) + 8);
            uint32_t fileSize = headerFileSize >= 0x20 && headerFileSize <= tableFileSize + 0x1000 ? headerFileSize : tableFileSize;
            if (fileSize < 0x20 || uint64_t(imgOffset) + uint64_t(fileSize) > currentImgBytes.size()) continue;

            if (!entryLocations.emplace(imgOffset, areaIdent).second) continue;

            StorylandArchiveEntry entry;
            entry.index = uint32_t(archiveEntries.size());
            entry.startSector = imgOffset / 2048u;
            entry.sectorCount = (fileSize + 2047u) / 2048u;
            entry.byteOffset = imgOffset;
            entry.byteSize = fileSize;
            entry.lvzHeaderOffset = uint32_t(row);
            entry.chunkIdent = areaIdent;
            entry.usesLvzChunkHeader = false;

            char name[128] = {};
            if (!lcsWorld) {
                // VCS AERA descriptors encode grid coordinates as two signed
                // 16-bit values. These are labels, not stored filenames.
                const int16_t areaX = readI16(currentLvzBytes, row);
                const int16_t areaY = readI16(currentLvzBytes, row + 2u);
                if (namedAreaCoordinates.emplace(areaX, areaY).second)
                    std::snprintf(name, sizeof(name), "area_x%d_y%d.area", int(areaX), int(areaY));
                else
                    std::snprintf(name, sizeof(name), "area_x%d_y%d_offset%08x.area",
                        int(areaX), int(areaY), imgOffset);
            } else {
                std::snprintf(name, sizeof(name), "area%u.area", areaCount);
            }
            ++areaCount;
            entry.name = name;
            archiveEntries.push_back(entry);
            areaDescriptorEntryCount++;
        }
    }

    if (archiveEntries.empty()) {
        errorMessage = "No LVZ/IMG world, AREA, model, or texture entries were found.";
        return false;
    }

    std::sort(archiveEntries.begin(), archiveEntries.end(), [](const StorylandArchiveEntry& a, const StorylandArchiveEntry& b) {
        if (a.byteOffset != b.byteOffset) return a.byteOffset < b.byteOffset;
        return a.lvzHeaderOffset < b.lvzHeaderOffset;
    });

    for (size_t i = 0; i < archiveEntries.size(); ++i) {
        archiveEntries[i].index = uint32_t(i);
        auto overrideIt = archiveNameOverrides.find(archiveEntries[i].byteOffset);
        if (overrideIt != archiveNameOverrides.end()) archiveEntries[i].name = overrideIt->second;
    }

    currentImgKind = StorylandImgKind::LvzPair;
    currentLevelSummary.clear();
    return true;
}


bool StorylandArchiveBrowser::buildEntriesFromClassicDir(
    const std::vector<uint8_t>& dirBytes,
    std::string& errorMessage
) {
    archiveEntries.clear();
    worldPlacements.clear();
    worldSectors.clear();
    compiledSectorLod=false;
    lcsNativeSectorSelection=false;
    worldBuildingSwaps.clear();
    resetBuildingSwaps();
    worldMeshCache.clear();
    pspWorldMeshPreview = false;
    masterMeshResourceIdCache.clear();
    directTextureCache.clear();
    imgResourceRowCache.clear();
    resourceResolutionCache.clear();

    if (dirBytes.empty() || (dirBytes.size() % 32u) != 0u) {
        errorMessage = "Classic GTA DIR size is not a multiple of 32 bytes.";
        return false;
    }
    if (currentImgBytes.empty()) {
        errorMessage = "Companion IMG is empty.";
        return false;
    }

    const size_t rowCount = dirBytes.size() / 32u;
    if (rowCount == 0u || rowCount > 200000u) {
        errorMessage = "Classic GTA DIR entry count is invalid.";
        return false;
    }

    // Native Stories directories can look like classic DIR files even when
    // their sector offsets belong to a different revision of the IMG.  Only
    // apply native validation when several rows independently identify this
    // format, so ordinary classic and mobile IMG archives retain their loader.
    size_t nativeHeaderMatches = 0u;
    size_t nativeHeaderMismatches = 0u;
    for (size_t rowIndex = 0u; rowIndex < rowCount; ++rowIndex) {
        const size_t row = rowIndex * 32u;
        std::string name;
        for (size_t c = 0u; c < 24u && dirBytes[row + 8u + c] != 0u; ++c)
            name.push_back(char(std::tolower(static_cast<unsigned char>(dirBytes[row + 8u + c]))));
        const size_t dot = name.find_last_of('.');
        const std::string extension = dot == std::string::npos ? std::string() : name.substr(dot);
        uint32_t expected = 0u;
        if (extension == ".mdl") expected = 0x006d646cu;
        else if (extension == ".xtx") expected = 0x00746578u;
        else if (extension == ".col2") expected = 0x636f6c32u;
        else if (extension == ".anim") expected = 0x616e696du;
        else continue;

        const uint64_t start = uint64_t(readU32(dirBytes, row)) * 2048ull;
        const uint64_t length = uint64_t(readU32(dirBytes, row + 4u)) * 2048ull;
        if (length < 4u || start > currentImgBytes.size() ||
            length > uint64_t(currentImgBytes.size()) - start ||
            readU32(currentImgBytes, size_t(start)) != expected) {
            ++nativeHeaderMismatches;
        } else {
            ++nativeHeaderMatches;
        }
    }
    if (nativeHeaderMatches >= 8u && nativeHeaderMismatches != 0u) {
        errorMessage = "Native Stories IMG/DIR mismatch: " +
            std::to_string(nativeHeaderMismatches) +
            " directory entries do not match the IMG resource headers or bounds. "
            "Use a matching directory for this IMG.";
        return false;
    }

    archiveEntries.reserve(rowCount);
    size_t validRows = 0u;
    size_t mdlRows = 0u;
    size_t rwRows = 0u;
    bool mobileLayout = false;

    for (size_t rowIndex = 0u; rowIndex < rowCount; ++rowIndex) {
        const size_t row = rowIndex * 32u;
        const uint32_t startSector = readU32(dirBytes, row + 0u);
        const uint32_t sectorCount = readU32(dirBytes, row + 4u);
        if (sectorCount == 0u) continue;

        const uint64_t byteOffset = uint64_t(startSector) * 2048ull;
        const uint64_t sectorBytes = uint64_t(sectorCount) * 2048ull;
        if (byteOffset > currentImgBytes.size() ||
            sectorBytes > uint64_t(currentImgBytes.size()) - byteOffset) {
            continue;
        }

        std::string name;
        for (size_t c = 0u; c < 24u; ++c) {
            const unsigned char ch = dirBytes[row + 8u + c];
            if (ch == 0u) break;
            if (ch < 32u || ch >= 127u) { name.clear(); break; }
            name.push_back(char(ch));
        }
        if (name.empty()) name = "entry_" + std::to_string(rowIndex) + ".bin";

        StorylandArchiveEntry entry;
        entry.index = uint32_t(archiveEntries.size());
        entry.startSector = startSector;
        entry.sectorCount = sectorCount;
        entry.byteOffset = byteOffset;
        entry.byteSize = sectorBytes;
        entry.usesLvzChunkHeader = false;
        entry.name = name;

        const size_t off = size_t(byteOffset);
        if (sectorBytes >= 12u) {
            const uint32_t magic = readU32(currentImgBytes, off + 0u);
            const uint32_t declared = readU32(currentImgBytes, off + 4u);
            const uint32_t version = readU32(currentImgBytes, off + 8u);

            if (magic == 0x4B504E41u && uint64_t(declared) + 8ull <= sectorBytes) {
                entry.chunkIdent = magic;
            } else if (magic == 0x006D646Cu) { // "mdl\0"
                const uint32_t mdlSize = declared;
                if (mdlSize >= 0x20u && mdlSize <= sectorBytes) {
                    entry.byteSize = mdlSize;
                }
                const size_t dot = entry.name.find_last_of('.');
                if (dot != std::string::npos) entry.name.resize(dot);
                entry.name += ".mdl";
                entry.chunkIdent = MDL_IDENT;
                ++mdlRows;
            } else if ((magic == 0x10u || magic == 0x16u) &&
                       (version == 0x00000310u || version == 0x1003FFFFu) &&
                       uint64_t(declared) + 12ull <= sectorBytes) {
                const bool mobileTexture = magic == 0x16u && sectorBytes >= 60u &&
                    readU32(currentImgBytes, off + 28u) == 0x15u &&
                    (readU32(currentImgBytes, off + 52u) == 0x00505350u || readU32(currentImgBytes, off + 52u) == 0x00325350u);
                bool mobileGeometry = false;
                if (magic == 0x10u && version == 0x310u) {
                    const size_t limit = off + size_t(sectorBytes);
                    for (size_t at = off + 28u; at + 12u <= limit; ++at) {
                        if (readU32(currentImgBytes, at) == 0x0Fu && readU32(currentImgBytes, at + 8u) == 0xF00Du) {
                            mobileGeometry = true; break;
                        }
                    }
                }
                mobileLayout = mobileLayout || mobileTexture || mobileGeometry;
                entry.byteSize = (mobileTexture || mobileGeometry) ? sectorBytes : uint64_t(declared) + 12ull;
                entry.chunkIdent = magic;
                ++rwRows;
            }
        }

        archiveEntries.push_back(std::move(entry));
        ++validRows;
    }

    if (archiveEntries.empty()) {
        errorMessage = "The matching DIR file has no valid entries for this IMG.";
        return false;
    }

    if (mobileLayout) {
        for (auto& entry : archiveEntries) entry.byteSize = uint64_t(entry.sectorCount) * 2048ull;
    }
    currentImgKind = mobileLayout ? StorylandImgKind::MobileLcsDir : StorylandImgKind::ClassicDir;
    currentLevelSummary =
        (mobileLayout ? std::string("LCS Mobile IMG + DIR: ") : std::string("Classic GTA IMG + DIR: ")) + std::to_string(validRows) +
        " files, " + std::to_string(mdlRows) +
        " MDL models, " + std::to_string(rwRows) +
        " RenderWare models or texture collections. File locations in the DIR use blocks of 2048 bytes.";
    currentImgSize = currentImgBytes.size();
    errorMessage.clear();
    return true;
}

bool StorylandArchiveBrowser::loadDirWithCompanionImg(
    const std::wstring& dirPath,
    std::string& errorMessage
) {
    clear();

    std::vector<uint8_t> dirBytes;
    if (!readWholeFile(dirPath, dirBytes, errorMessage)) return false;

    std::filesystem::path dir(dirPath);
    std::filesystem::path folder = dir.parent_path();
    const std::wstring stem = dir.stem().wstring();
    std::vector<std::filesystem::path> candidates = {
        folder / (stem + L".img"),
        folder / (stem + L".IMG"),
        folder / L"GTA3.IMG",
        folder / L"gta3.img",
        folder / L"GTA3PSPHR.IMG",
        folder / L"gta3psphr.img"
    };

    std::error_code ec;
    std::filesystem::path chosen;
    for (const auto& candidate : candidates) {
        if (std::filesystem::exists(candidate, ec) && std::filesystem::is_regular_file(candidate, ec)) {
            chosen = candidate;
            break;
        }
        ec.clear();
    }
    if (chosen.empty()) {
        errorMessage = "Could not find a companion IMG for this beta/classic DIR.";
        return false;
    }

    currentImgPath = chosen.wstring();
    if (!readWholeFile(currentImgPath, currentImgBytes, errorMessage)) {
        clear();
        return false;
    }
    currentImgSize = currentImgBytes.size();

    if (!buildEntriesFromClassicDir(dirBytes, errorMessage)) {
        clear();
        return false;
    }
    return true;
}

bool StorylandArchiveBrowser::loadZmgFromFile(
    const std::wstring& zmgPath,
    std::string& errorMessage
) {
    clear();

    std::vector<uint8_t> packed;
    if (!readWholeFile(zmgPath, packed, errorMessage)) return false;

    std::vector<uint8_t> unpacked;
    if (!inflateLvzBytes(packed, unpacked, errorMessage)) {
        errorMessage = "Storyland could not unpack the ZMG file: " + errorMessage;
        return false;
    }

    currentImgPath = zmgPath;
    currentImgBytes = std::move(unpacked);
    currentImgSize = currentImgBytes.size();

    StorylandArchiveEntry entry;
    entry.index = 0u;
    entry.startSector = 0u;
    entry.sectorCount = uint32_t((currentImgBytes.size() + 2047u) / 2048u);
    entry.byteOffset = 0u;
    entry.byteSize = currentImgBytes.size();
    entry.usesLvzChunkHeader = false;

    std::string stem = narrowForMessage(std::filesystem::path(zmgPath).stem().wstring());
    if (stem.empty()) stem = "zmg";

    if (currentImgBytes.size() >= 12u &&
        readU32(currentImgBytes, 0u) == 0x006D646Cu) {
        entry.name = stem + ".mdl";
        entry.chunkIdent = MDL_IDENT;
    } else if (currentImgBytes.size() >= 12u &&
               readU32(currentImgBytes, 0u) == 0x10u &&
               (readU32(currentImgBytes, 8u) == 0x00000310u ||
                readU32(currentImgBytes, 8u) == 0x1003FFFFu)) {
        entry.name = stem + ".dff";
        entry.chunkIdent = 0x10u;
    } else if (currentImgBytes.size() >= 12u &&
               readU32(currentImgBytes, 0u) == 0x16u &&
               (readU32(currentImgBytes, 8u) == 0x00000310u ||
                readU32(currentImgBytes, 8u) == 0x1003FFFFu)) {
        entry.name = stem + ".txd";
        entry.chunkIdent = 0x16u;
    } else {
        entry.name = stem + "_inflated.bin";
        entry.chunkIdent = 0u;
    }

    archiveEntries.push_back(std::move(entry));
    currentLevelSummary =
        "LCS beta ZMG: unpacked " + std::to_string(packed.size()) +
        " bytes into " + std::to_string(currentImgBytes.size()) +
        " bytes. Select the unpacked file to view or export it.";
    errorMessage.clear();
    return true;
}

std::filesystem::path StorylandArchiveBrowser::resolveLvzCompanionImg(const std::filesystem::path& lvzPath,
    const StorylandVcsModloader* mods,std::filesystem::path* effectiveLvz) {
    std::filesystem::path originalLvz(lvzPath);
    if (mods) {
        for (const auto& file : mods->files()) {
            if (file.second.lexically_normal() != originalLvz.lexically_normal() ||
                lowerWide(std::filesystem::path(file.first).extension().wstring()) != L".lvz") continue;
            originalLvz = mods->gameRoot() / std::filesystem::path(file.first);
            break;
        }
    }
    if(effectiveLvz)*effectiveLvz=mods?mods->resolveRetailPath(originalLvz):originalLvz;
    std::wstring imgPath;
    autoFindCompanionImgForLvz(originalLvz.wstring(), imgPath);
    if (mods) {
        std::filesystem::path expectedImage = originalLvz.filename();
        expectedImage.replace_extension(".img");
        const auto effectiveImg = imgPath.empty() ? mods->resolveGameFile(expectedImage.string()) :
            mods->resolveRetailPath(std::filesystem::path(imgPath));
        imgPath = effectiveImg.wstring();
    }
    return imgPath;
}

bool StorylandArchiveBrowser::loadLvzWithCompanionImg(const std::wstring& lvzPath, std::string& errorMessage,
    const StorylandVcsModloader* mods) {
    clear();
    std::vector<uint8_t> packedLvz;
    std::filesystem::path effectiveLvz;
    const auto imgPath=resolveLvzCompanionImg(lvzPath,mods,&effectiveLvz).wstring();
    if (imgPath.empty()) {
        errorMessage = "IMG not found for " + std::filesystem::path(lvzPath).string() +
            ". Supply its matching retail or Modloader IMG file.";
        return false;
    }
    if (!readWholeFile(effectiveLvz.wstring(), packedLvz, errorMessage)) return false;
    if (!inflateLvzBytes(packedLvz, currentLvzBytes, errorMessage)) return false;
    compressedLvzInput = packedLvz != currentLvzBytes;
    std::vector<uint8_t>().swap(packedLvz);

    std::error_code ec;
    currentImgSize = std::filesystem::file_size(std::filesystem::path(imgPath), ec);
    currentImgPath = imgPath;
    currentLvzPath = effectiveLvz.wstring();
    if (!readWholeFile(imgPath, currentImgBytes, errorMessage)) return false;
    currentImgSize = currentImgBytes.size();

    if (!buildEntriesFromLvzAndImg(errorMessage)) return false;
    buildWorldSectorsAndPlacements();
    buildWorldMeshes();
    if (!worldPacketError.empty()) { errorMessage = worldPacketError; return false; }
    buildDirectTexturesFromLvz();
    return true;
}

bool StorylandArchiveBrowser::loadImgFromFile(const std::wstring& imgPath, std::string& errorMessage) {
    // Classic/beta IMG+DIR pairing must be explicit.  A generic GTA3.DIR in the
    // same folder must never hijack gta3PS2.img/gta3PSP.img and misclassify a
    // retail Stories streaming archive as LCS beta/classic.
    {
        std::filesystem::path img(imgPath);
        std::filesystem::path folder = img.parent_path();
        const std::wstring stemLower = lowerWide(img.stem().wstring());
        std::vector<std::filesystem::path> dirCandidates = {
            folder / (img.stem().wstring() + L".dir"),
            folder / (img.stem().wstring() + L".DIR")
        };
        if (stemLower == L"gta3" || stemLower == L"gta3psphr") {
            dirCandidates.push_back(folder / L"GTA3.DIR");
            dirCandidates.push_back(folder / L"gta3.dir");
        }

        std::error_code ec;
        for (const auto& candidate : dirCandidates) {
            if (!std::filesystem::exists(candidate, ec) || !std::filesystem::is_regular_file(candidate, ec)) {
                ec.clear();
                continue;
            }

            std::vector<uint8_t> dirBytes;
            std::vector<uint8_t> imgBytes;
            std::string probeError;
            if (!readWholeFile(candidate.wstring(), dirBytes, probeError) ||
                !readWholeFile(imgPath, imgBytes, probeError) ||
                dirBytes.empty() || (dirBytes.size() % 32u) != 0u) {
                continue;
            }

            size_t checked = 0u;
            size_t fitting = 0u;
            const size_t rows = std::min<size_t>(dirBytes.size() / 32u, 128u);
            for (size_t i = 0u; i < rows; ++i) {
                const uint32_t startSector = readU32(dirBytes, i * 32u + 0u);
                const uint32_t count = readU32(dirBytes, i * 32u + 4u);
                if (count == 0u) continue;
                ++checked;
                const uint64_t begin = uint64_t(startSector) * 2048ull;
                const uint64_t bytes = uint64_t(count) * 2048ull;
                if (begin <= imgBytes.size() && bytes <= uint64_t(imgBytes.size()) - begin) ++fitting;
            }
            if (checked >= 8u && fitting * 100u >= checked * 95u) {
                clear();
                currentImgPath = imgPath;
                currentImgBytes = std::move(imgBytes);
                currentImgSize = currentImgBytes.size();
                if (buildEntriesFromClassicDir(dirBytes, errorMessage)) return true;
                const bool nativeMismatch = errorMessage.rfind("Native Stories IMG/DIR mismatch:", 0u) == 0u;
                clear();
                if (nativeMismatch) return false;
            }
        }
    }

    std::wstring lvzPath;
    if (autoFindCompanionLvzForImg(imgPath, lvzPath)) {
        if (!loadLvzWithCompanionImg(lvzPath, errorMessage)) return false;
        std::filesystem::path requested(imgPath);
        std::filesystem::path loaded(currentImgPath);
        if (lowerWide(requested.wstring()) != lowerWide(loaded.wstring())) currentImgPath = imgPath;
        return true;
    }

    clear();
    currentImgPath = imgPath;
    if (!readWholeFile(imgPath, currentImgBytes, errorMessage)) {
        clear();
        return false;
    }
    currentImgSize = currentImgBytes.size();

    // Retail VCS/LCS PS2 streaming IMGs are dominated by sector-aligned Leeds
    // XTX and MDL starts.  Test that before the permissive RenderWare scan so
    // a handful of embedded/chance RW chunk headers cannot label the whole IMG
    // as Mobile LCS.
    std::string ps2Error;
    if (buildEntriesFromRawStoriesImg(ps2Error)) return true;

    // Only after PS2 Stories has been ruled out do we attempt the Mobile LCS
    // RenderWare 3.1 raw-IMG format.
    if (buildEntriesFromMobileLcsImg(errorMessage)) return true;

    const std::string mobileError = errorMessage;
    clear();
    errorMessage = "Storyland could not recognize the IMG format. PS2 Stories check: " + ps2Error +
        " Mobile LCS probe: " + mobileError;
    return false;
}

const std::vector<StorylandArchiveEntry>& StorylandArchiveBrowser::entries() const { return archiveEntries; }
const std::vector<StorylandWorldPlacement>& StorylandArchiveBrowser::placements() const { return worldPlacements; }
const std::vector<StorylandWorldSector>& StorylandArchiveBrowser::sectors() const { return worldSectors; }
const std::vector<StorylandWorldMesh>& StorylandArchiveBrowser::worldMeshes() const { return worldMeshCache; }
const std::vector<uint32_t>& StorylandArchiveBrowser::masterMeshResourceIds() const { return masterMeshResourceIdCache; }
const std::vector<StorylandDirectTextureResource>& StorylandArchiveBrowser::directTextures() const { return directTextureCache; }
const std::vector<StorylandImgResourceRow>& StorylandArchiveBrowser::imgResourceRows() const { return imgResourceRowCache; }
const std::vector<StorylandResourceResolution>& StorylandArchiveBrowser::resourceResolutions() const { return resourceResolutionCache; }
const std::wstring& StorylandArchiveBrowser::imgPath() const { return currentImgPath; }
const std::wstring& StorylandArchiveBrowser::lvzPath() const { return currentLvzPath; }
bool StorylandArchiveBrowser::hasLvzContext() const { return !currentLvzPath.empty(); }
bool StorylandArchiveBrowser::hasImgContext() const { return !currentImgPath.empty(); }
uint64_t StorylandArchiveBrowser::imgFileSize() const { return currentImgSize; }
std::string StorylandArchiveBrowser::levelSummary() const { return currentLevelSummary; }
StorylandImgKind StorylandArchiveBrowser::imgKind() const { return currentImgKind; }
bool StorylandArchiveBrowser::isPs2StoriesRawImg() const { return currentImgKind == StorylandImgKind::Ps2StoriesRaw; }
bool StorylandArchiveBrowser::isPspStoriesRawImg() const { return currentImgKind == StorylandImgKind::PspStoriesRaw; }
bool StorylandArchiveBrowser::isMobileLcsRawImg() const { return currentImgKind == StorylandImgKind::MobileLcsRaw || currentImgKind == StorylandImgKind::MobileLcsDir; }
bool StorylandArchiveBrowser::hasClassicDirContext() const { return currentImgKind == StorylandImgKind::ClassicDir || currentImgKind == StorylandImgKind::MobileLcsDir; }

std::string StorylandArchiveBrowser::resourceDisplayName(uint32_t resourceId) const {
    auto found = masterResourceNameOverrides.find(resourceId);
    if (found != masterResourceNameOverrides.end() && !found->second.empty()) return found->second;
    const auto verified = verifiedWorldResourceNames.find(resourceId);
    if (verified != verifiedWorldResourceNames.end()) return verified->second;
    return "model" + std::to_string(resourceId) + ".mdl";
}

bool StorylandArchiveBrowser::extractEntryBytes(size_t index, std::vector<uint8_t>& outBytes, std::string& errorMessage) const {
    if (index >= archiveEntries.size()) {
        errorMessage = "The selected archive entry does not exist.";
        return false;
    }

    const StorylandArchiveEntry& entry = archiveEntries[index];
    if (entry.byteOffset > currentImgBytes.size() ||
        entry.byteSize > uint64_t(currentImgBytes.size()) - entry.byteOffset) {
        errorMessage = "The selected archive entry points outside the IMG or ZMG file.";
        return false;
    }

    const size_t begin = size_t(entry.byteOffset);
    const size_t size = size_t(entry.byteSize);
    std::vector<uint8_t> payload(
        currentImgBytes.begin() + begin,
        currentImgBytes.begin() + begin + size);

    if (entry.usesLvzChunkHeader) {
        if (entry.lvzHeaderOffset > currentLvzBytes.size() ||
            currentLvzBytes.size() - entry.lvzHeaderOffset < 0x20u) {
            errorMessage = "LVZ chunk header offset is invalid.";
            return false;
        }
        outBytes.resize(0x20u + payload.size());
        std::copy(
            currentLvzBytes.begin() + entry.lvzHeaderOffset,
            currentLvzBytes.begin() + entry.lvzHeaderOffset + 0x20u,
            outBytes.begin());
        if (!payload.empty()) {
            std::copy(payload.begin(), payload.end(), outBytes.begin() + 0x20u);
        }
        writeU32(outBytes, 8u, uint32_t(outBytes.size()));
        return true;
    }

    outBytes = std::move(payload);
    return true;
}

bool StorylandArchiveBrowser::rebuildParsedCaches(std::string& errorMessage) {
    if (currentLvzBytes.empty()) return buildEntriesFromMobileLcsImg(errorMessage);
    if (!buildEntriesFromLvzAndImg(errorMessage)) return false;
    buildWorldSectorsAndPlacements();
    buildDirectTexturesFromLvz();
    buildWorldMeshes();
    if (!worldPacketError.empty()) { errorMessage = worldPacketError; return false; }
    currentImgSize = currentImgBytes.size();
    return true;
}

bool StorylandArchiveBrowser::replaceEntryBytes(size_t index, const std::vector<uint8_t>& replacementBytes, std::string& report, std::string& errorMessage) {
    report.clear();
    if(nativeWorldUses64BitPointers()) {
        errorMessage="You can open and view 64-bit LCS world archives. Editing them is not supported yet.";return false;
    }

    if (index >= archiveEntries.size()) {
        errorMessage = "The selected archive entry does not exist.";
        return false;
    }
    if (replacementBytes.empty()) {
        errorMessage = "Replacement file is empty.";
        return false;
    }
    if (currentImgBytes.empty() || currentLvzBytes.empty()) {
        errorMessage = "Open matching original LVZ and IMG files before replacing an item inside them.";
        return false;
    }

    const StorylandArchiveEntry target = archiveEntries[index];
    if (target.byteOffset > currentImgBytes.size() ||
        target.byteSize > uint64_t(currentImgBytes.size()) - target.byteOffset) {
        errorMessage = "Target IMG byte range is invalid.";
        return false;
    }

    const bool replacementHasChunkHeader = replacementBytes.size() >= 0x20u;
    const uint32_t replacementIdent = replacementHasChunkHeader ? readU32(replacementBytes, 0x00u) : 0u;
    const bool replacementIdentMatches =
        replacementIdent == target.chunkIdent ||
        (isAreaIdent(replacementIdent) && isAreaIdent(target.chunkIdent));

    std::vector<uint8_t> newImgBytes;
    std::vector<uint8_t> newLvzHeader;

    if (target.usesLvzChunkHeader) {
        if (replacementHasChunkHeader && replacementIdentMatches) {
            newLvzHeader.assign(replacementBytes.begin(), replacementBytes.begin() + 0x20u);
            newImgBytes.assign(replacementBytes.begin() + 0x20u, replacementBytes.end());
        } else {
            if (target.lvzHeaderOffset + 0x20u > currentLvzBytes.size()) {
                errorMessage = "Target LVZ chunk header offset is invalid.";
                return false;
            }
            newLvzHeader.assign(
                currentLvzBytes.begin() + target.lvzHeaderOffset,
                currentLvzBytes.begin() + target.lvzHeaderOffset + 0x20u);
            newImgBytes = replacementBytes;
        }

        if (newLvzHeader.size() != 0x20u) {
            errorMessage = "Could not build replacement LVZ chunk header.";
            return false;
        }

        writeU32(newLvzHeader, 0x00u, target.chunkIdent);
        writeU32(newLvzHeader, 0x08u, uint32_t(newImgBytes.size() + 0x20u));
        writeU32(newLvzHeader, 0x18u, uint32_t(target.byteOffset));
    } else {
        newImgBytes = replacementBytes;
        if (isAreaIdent(target.chunkIdent) && newImgBytes.size() >= 0x20u) {
            writeU32(newImgBytes, 0x00u, target.chunkIdent);
            writeU32(newImgBytes, 0x08u, uint32_t(newImgBytes.size()));
        }
    }

    if (newImgBytes.empty()) {
        errorMessage = "The replacement contains no IMG data.";
        return false;
    }
    if (newImgBytes.size() > 0x08000000u) {
        errorMessage = "Replacement resource is too large.";
        return false;
    }

    const uint64_t oldStart = target.byteOffset;
    const uint64_t oldSize = target.byteSize;
    const uint64_t oldEnd = oldStart + oldSize;

    // Retail LVZ/IMG contains pointer-backed structures that are not all represented
    // by Storyland's reconstructed entry list. Shifting following IMG data therefore
    // cannot be made safe merely by updating the visible sChunkHeader rows. Keep every
    // existing IMG offset stable and replace only inside the target's proven allocation.
    uint64_t allocationEnd = oldEnd;
    uint64_t nextKnownOffset = uint64_t(currentImgBytes.size());
    for (const StorylandArchiveEntry& entry : archiveEntries) {
        if (entry.byteOffset > oldStart) nextKnownOffset = std::min<uint64_t>(nextKnownOffset, entry.byteOffset);
    }

    // Permit growth only into verified zero padding before the next known resource.
    // This handles sector padding without moving any subsequent data or pointer.
    if (nextKnownOffset > oldEnd) {
        uint64_t zeroPaddingEnd = oldEnd;
        while (zeroPaddingEnd < nextKnownOffset && zeroPaddingEnd < currentImgBytes.size() &&
               currentImgBytes[size_t(zeroPaddingEnd)] == 0u) {
            ++zeroPaddingEnd;
        }
        allocationEnd = zeroPaddingEnd;
    }

    const uint64_t capacity = allocationEnd - oldStart;
    if (newImgBytes.size() > capacity) {
        std::ostringstream message;
        message << "Replacement is larger than the target's proven in-place IMG allocation.\r\n"
                << "Target: " << target.name << "\r\n"
                << "Old payload: " << oldSize << " bytes\r\n"
                << "Verified in-place capacity: " << capacity << " bytes\r\n"
                << "Replacement payload: " << newImgBytes.size() << " bytes\r\n\r\n"
                << "Storyland refused to shift later IMG resources. Retail LVZ/IMG can contain pointer-backed references "
                   "outside the reconstructed entry list, so moving later resources is not considered runtime-safe.";
        errorMessage = message.str();
        return false;
    }

    if (target.usesLvzChunkHeader && target.lvzHeaderOffset + 0x20u > currentLvzBytes.size()) {
        errorMessage = "Target LVZ header is outside the editable LVZ buffer.";
        return false;
    }
    if (!target.usesLvzChunkHeader && target.lvzHeaderOffset + 12u > currentLvzBytes.size()) {
        errorMessage = "Target AREA descriptor is outside the editable LVZ buffer.";
        return false;
    }

    const std::vector<uint8_t> originalLvzBytes = currentLvzBytes;
    const std::vector<uint8_t> originalImgBytes = currentImgBytes;
    auto rollbackReplacement = [&]() {
        currentLvzBytes = originalLvzBytes;
        currentImgBytes = originalImgBytes;
        std::string ignored;
        rebuildParsedCaches(ignored);
    };

    std::copy(newImgBytes.begin(), newImgBytes.end(), currentImgBytes.begin() + size_t(oldStart));
    std::fill(
        currentImgBytes.begin() + size_t(oldStart + newImgBytes.size()),
        currentImgBytes.begin() + size_t(allocationEnd),
        0u);

    if (target.usesLvzChunkHeader) {
        std::copy(newLvzHeader.begin(), newLvzHeader.end(), currentLvzBytes.begin() + target.lvzHeaderOffset);
        writeU32(currentLvzBytes, target.lvzHeaderOffset + 0x08u, uint32_t(newImgBytes.size() + 0x20u));
        writeU32(currentLvzBytes, target.lvzHeaderOffset + 0x18u, uint32_t(oldStart));
    } else {
        // AREA descriptor layout: id, IMG offset, file size, unknown/resource count.
        // Preserve id/unknown and the original IMG offset; only the size changes.
        writeU32(currentLvzBytes, target.lvzHeaderOffset + 0x04u, uint32_t(oldStart));
        writeU32(currentLvzBytes, target.lvzHeaderOffset + 0x08u, uint32_t(newImgBytes.size()));
    }

    std::string rebuildError;
    if (!rebuildParsedCaches(rebuildError)) {
        rollbackReplacement();
        errorMessage = "Replacement was rejected and rolled back because the LVZ/IMG index could not be rebuilt: " + rebuildError;
        return false;
    }

    // Verify that the edited record is still present at exactly the same IMG offset,
    // that its size is the requested size, and that no bytes outside the target's
    // proven allocation changed.
    const StorylandArchiveEntry* rebuiltTarget = nullptr;
    for (const StorylandArchiveEntry& entry : archiveEntries) {
        if (entry.byteOffset != oldStart) continue;
        if (entry.chunkIdent != target.chunkIdent && !(isAreaIdent(entry.chunkIdent) && isAreaIdent(target.chunkIdent))) continue;
        rebuiltTarget = &entry;
        break;
    }
    if (!rebuiltTarget || rebuiltTarget->byteSize != newImgBytes.size()) {
        rollbackReplacement();
        errorMessage = "Replacement verification failed: the rebuilt LVZ/IMG index did not preserve the target offset and replacement size.";
        return false;
    }

    if (!std::equal(newImgBytes.begin(), newImgBytes.end(), currentImgBytes.begin() + size_t(oldStart))) {
        rollbackReplacement();
        errorMessage = "The replacement check failed: the IMG data does not match the replacement file.";
        return false;
    }

    for (size_t i = 0; i < originalImgBytes.size(); ++i) {
        if (i >= size_t(oldStart) && i < size_t(allocationEnd)) continue;
        if (currentImgBytes[i] != originalImgBytes[i]) {
            rollbackReplacement();
            errorMessage = "Replacement verification failed: bytes outside the target IMG allocation changed.";
            return false;
        }
    }

    report =
        "Runtime-safe in-place LVZ+IMG replacement\r\n"
        "Resource: " + target.name + "\r\n"
        "IMG offset preserved: " + std::to_string(oldStart) + "\r\n"
        "Old payload bytes: " + std::to_string(oldSize) + "\r\n"
        "New payload bytes: " + std::to_string(newImgBytes.size()) + "\r\n"
        "Verified in-place capacity: " + std::to_string(capacity) + "\r\n"
        "Later IMG offsets shifted: no\r\n"
        "IMG file size changed: no\r\n"
        "Bytes outside target allocation changed: no\r\n"
        "Reparse verification: PASS\r\n"
        "Right-click the archive tree to rebuild or overwrite the LVZ + IMG pair.";

    return true;
}

struct StorylandSectorResourceSpan {
    uint32_t sectorIndex = 0;
    uint32_t resourceId = 0;
    uint64_t sectorImgOffset = 0;
    uint64_t sectorByteSize = 0;
    uint32_t sectorHeaderOffset = 0;
    uint64_t resourceRowOffset = 0;
    uint64_t rawOffset = 0;
    uint64_t rawEnd = 0;
};

static std::vector<uint8_t> normalizeWorldMeshReplacementPayload(const std::vector<uint8_t>& replacementBytes) {
    if (replacementBytes.size() >= 0x20) {
        uint32_t ident = readU32(replacementBytes, 0x00);
        uint32_t fileSize = readU32(replacementBytes, 0x08);

        bool looksLikeLeedsChunk =
            knownChunkIdent(ident) ||
            isAreaIdent(ident) ||
            ident == 0x00746578u ||
            ident == 0x006D646Cu ||
            ident == 0x57524C44u;

        if (looksLikeLeedsChunk && fileSize >= 0x20 && fileSize <= replacementBytes.size()) {
            return std::vector<uint8_t>(replacementBytes.begin() + 0x20, replacementBytes.begin() + fileSize);
        }
    }

    return replacementBytes;
}

bool StorylandArchiveBrowser::extractWorldMeshResourceBytes(uint32_t resourceId, std::vector<uint8_t>& outBytes, std::string& errorMessage) const {
    outBytes.clear();

    if (currentImgBytes.empty() || worldSectors.empty()) {
        errorMessage = "Open matching original LVZ and IMG files before extracting a mesh.";
        return false;
    }

    for (const StorylandWorldSector& sector : worldSectors) {
        uint64_t cont = sector.imgOffset;
        uint64_t sectorEnd = std::min<uint64_t>(currentImgBytes.size(), sector.imgOffset + sector.byteSize);
        if (cont + 8 > sectorEnd) continue;

        uint32_t resourcesPointer = readU32(currentImgBytes, size_t(cont) + 0x00);
        uint32_t resourceCount = readU16(currentImgBytes, size_t(cont) + 0x04);
        if (resourceCount == 0 || resourceCount > 4096) continue;

        uint64_t listStart = cont + uint64_t(resourcesPointer) - 0x20ull;
        if (listStart < cont || listStart + uint64_t(resourceCount) * 8ull > sectorEnd) continue;

        struct ResourceRow {
            uint32_t id = 0;
            uint64_t rawOffset = 0;
        };

        std::vector<ResourceRow> rows;
        rows.reserve(resourceCount);

        for (uint32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
            uint64_t rowOffset64 = listStart + uint64_t(rowIndex) * 8ull;
            if (rowOffset64 + 8 > currentImgBytes.size()) continue;

            int32_t signedId = readI32(currentImgBytes, size_t(rowOffset64) + 0x00);
            if (signedId < 0) continue;

            uint32_t rawPointer = readU32(currentImgBytes, size_t(rowOffset64) + 0x04);
            uint64_t rawOffset = cont + uint64_t(rawPointer) - 0x20ull;
            if (rawOffset < cont || rawOffset >= sectorEnd) continue;

            rows.push_back({uint32_t(signedId), rawOffset});
        }

        if (rows.empty()) continue;

        std::sort(rows.begin(), rows.end(), [](const ResourceRow& lhs, const ResourceRow& rhs) {
            if (lhs.rawOffset != rhs.rawOffset) return lhs.rawOffset < rhs.rawOffset;
            return lhs.id < rhs.id;
        });

        for (size_t rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
            if (rows[rowIndex].id != resourceId) continue;

            uint64_t rawEnd = sectorEnd;
            for (size_t nextIndex = rowIndex + 1; nextIndex < rows.size(); ++nextIndex) {
                if (rows[nextIndex].rawOffset > rows[rowIndex].rawOffset) {
                    rawEnd = rows[nextIndex].rawOffset;
                    break;
                }
            }

            if (rawEnd <= rows[rowIndex].rawOffset || rawEnd > currentImgBytes.size()) {
                errorMessage = "The mesh points to an invalid part of the file.";
                return false;
            }

            outBytes.assign(currentImgBytes.begin() + size_t(rows[rowIndex].rawOffset), currentImgBytes.begin() + size_t(rawEnd));
            return !outBytes.empty();
        }
    }

    errorMessage = "No mesh with that resource ID was found in the world area lists.";
    return false;
}

static bool candidateParsesAsSectorMeshPayload(
    const std::vector<uint8_t>& bytes,
    size_t candidateOffset,
    size_t maxEnd,
    uint32_t resourceId
) {
    StorylandWorldMesh mesh;
    return parseWorldOverlayMesh(bytes, candidateOffset, maxEnd, 0, resourceId, mesh) &&
           !mesh.vertices.empty() &&
           !mesh.triangles.empty();
}

static bool findRuntimeSafeSectorPayloadOffset(
    const std::vector<uint8_t>& bytes,
    uint64_t sectorImgOffset,
    uint64_t rawOffset,
    uint64_t rawEnd,
    uint32_t resourceId,
    size_t& outPayloadOffset
) {
    outPayloadOffset = size_t(rawOffset);
    if (rawOffset >= rawEnd || rawEnd > bytes.size()) return false;

    std::vector<size_t> candidates;

    // Prefer pointer/wrapper targets first.  The TLB address 0x78A7034C came
    // from the first material-row dword being read as a pointer, so replacing
    // from rawOffset is unsafe when the old resource starts with a pointer
    // wrapper.  Use the old wrapper's own local pointers to find the real
    // material/VIF payload that should be overwritten.
    for (size_t field = 0; field + 4 <= 0x80 && rawOffset + field + 4 <= rawEnd; field += 4) {
        uint32_t value = readU32(bytes, size_t(rawOffset + field));
        if (value < 4 || value == 0xAAAAAAAAu || value == 0xCCCCCCCCu || value == 0xFFFFFFFFu) continue;

        uint64_t asSectorLocal = sectorImgOffset + uint64_t(value) - 0x20ull;
        uint64_t asRawRelative = rawOffset + uint64_t(value);
        uint64_t asRawRelativeMinus20 = rawOffset + uint64_t(value) - 0x20ull;

        if (asSectorLocal >= rawOffset && asSectorLocal < rawEnd) candidates.push_back(size_t(asSectorLocal));
        if (asRawRelative >= rawOffset && asRawRelative < rawEnd) candidates.push_back(size_t(asRawRelative));
        if (asRawRelativeMinus20 >= rawOffset && asRawRelativeMinus20 < rawEnd) candidates.push_back(size_t(asRawRelativeMinus20));
    }

    // Then scan the old resource body.  This catches resources where the wrapper
    // pointer field is not one of the early dwords we know about.
    for (uint64_t cursor = rawOffset; cursor + 4 <= rawEnd && cursor < rawOffset + 0x2000ull; cursor += 4) {
        candidates.push_back(size_t(cursor));
    }

    std::sort(candidates.begin(), candidates.end());
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());

    for (size_t candidate : candidates) {
        if (candidate < rawOffset || candidate >= rawEnd) continue;
        if (candidateParsesAsSectorMeshPayload(bytes, candidate, size_t(rawEnd), resourceId)) {
            outPayloadOffset = candidate;
            return true;
        }
    }

    return false;
}

bool StorylandArchiveBrowser::canEditWorldRecords(std::string& error) const {
    if (lcsPspWorldLayout) {
        error = "LCS PSP uses 68-byte GE placements and native compact mesh/material records. "
            "The editor can export this archive, but has no writer for these records.";
        return false;
    }
    if (nativeWorldUses64BitPointers()) {
        error = "You can open and view 64-bit LCS world archives. Editing them is not supported yet.";
        return false;
    }
    return true;
}

bool StorylandArchiveBrowser::canReplaceWorldMeshResource(std::string& errorMessage) const {
    if (!canEditWorldRecords(errorMessage)) return false;
    if (currentImgBytes.empty() || currentLvzBytes.empty() || worldSectors.empty()) {
        errorMessage = "Open matching original LVZ and IMG files before replacing a mesh.";
        return false;
    }
    errorMessage.clear();
    return true;
}

bool StorylandArchiveBrowser::isPspCompiledWorldArchive() const {
    return isPspCompiledWorld(currentLvzBytes, currentImgBytes);
}

bool StorylandArchiveBrowser::previewPspWorldMeshResource(uint32_t resourceId,
    const StorylandModelFile& model, std::string& errorMessage) {
    errorMessage.clear();
    if (!isPspCompiledWorld(currentLvzBytes, currentImgBytes)) {
        errorMessage = "This preview is available for PSP world meshes only.";
        return false;
    }
    const auto& points = model.previewPoints();
    const auto& triangles = model.previewTriangles();
    const auto& texcoords = model.previewTexcoords();
    const auto& prelights = model.previewPrelights();
    if (points.empty() || triangles.empty()) {
        errorMessage = "The replacement model has no readable geometry.";
        return false;
    }
    const auto sourceBounds = storylandMeshBounds(points);
    if (!sourceBounds.valid) {
        errorMessage = "The replacement has invalid vertex positions.";
        return false;
    }
    for (const auto& triangle : triangles) {
        if (triangle.a >= points.size() || triangle.b >= points.size() || triangle.c >= points.size()) {
            errorMessage = "The replacement has an invalid triangle index.";
            return false;
        }
    }
    for (const auto& uv : texcoords) {
        if (!std::isfinite(uv.u) || !std::isfinite(uv.v)) {
            errorMessage = "The replacement has invalid texture coordinates.";
            return false;
        }
    }
    for (const auto& point : points) {
        if (point.hasNormal && (!std::isfinite(point.nx) || !std::isfinite(point.ny) || !std::isfinite(point.nz))) {
            errorMessage = "The replacement has invalid vertex normals.";
            return false;
        }
    }

    std::vector<std::pair<size_t, StorylandWorldMesh>> replacements;
    for (size_t index = 0; index < worldMeshCache.size(); ++index) {
        const auto& original = worldMeshCache[index];
        if (original.resourceIndex != resourceId || original.emptyGeometry || !original.bounds.valid) continue;
        std::vector<uint32_t> originalTextures;
        for (const auto& triangle : original.triangles) {
            if (std::find(originalTextures.begin(), originalTextures.end(), triangle.textureId) == originalTextures.end())
                originalTextures.push_back(triangle.textureId);
        }
        StorylandWorldMesh replacement = original;
        replacement.vertices.clear();
        replacement.triangles.clear();
        replacement.pspStrips.clear();
        replacement.nativeHasNormals = false;
        replacement.vertices.reserve(points.size());
        replacement.triangles.reserve(triangles.size());
        for (size_t pointIndex = 0; pointIndex < points.size(); ++pointIndex) {
            const auto& point = points[pointIndex];
            StorylandWorldMeshVertex vertex;
            vertex.x = point.x; vertex.y = point.y; vertex.z = point.z;
            if (pointIndex < texcoords.size()) {
                vertex.u = texcoords[pointIndex].u;
                vertex.v = texcoords[pointIndex].v;
            }
            if (pointIndex < prelights.size() && prelights[pointIndex].valid) {
                const auto& color = prelights[pointIndex];
                vertex.red = color.red; vertex.green = color.green;
                vertex.blue = color.blue; vertex.alpha = color.alpha;
                vertex.hasPrelight = true;
            }
            if (point.hasNormal) {
                vertex.nx = point.nx; vertex.ny = point.ny; vertex.nz = point.nz;
                replacement.nativeHasNormals = true;
            }
            replacement.vertices.push_back(vertex);
        }
        for (const auto& source : triangles) {
            StorylandWorldMeshTriangle triangle;
            triangle.a = source.a; triangle.b = source.b; triangle.c = source.c;
            if (!originalTextures.empty()) {
                const size_t material = source.materialIndex < originalTextures.size() ? source.materialIndex : 0u;
                triangle.textureId = originalTextures[material];
            }
            replacement.triangles.push_back(triangle);
        }
        replacement.materialCount = uint32_t(originalTextures.size());
        replacement.bounds = storylandMeshBounds(replacement.vertices);
        if (!replacement.bounds.valid) {
            errorMessage = "The replacement produced invalid preview geometry.";
            return false;
        }
        replacements.emplace_back(index, std::move(replacement));
    }
    if (replacements.empty()) {
        errorMessage = "No readable PSP world mesh was found for the selected resource.";
        return false;
    }
    for (auto& replacement : replacements)
        worldMeshCache[replacement.first] = std::move(replacement.second);
    pspWorldMeshPreview = true;
    return true;
}

bool StorylandArchiveBrowser::replaceWorldMeshResourceBytes(uint32_t resourceId, const std::vector<uint8_t>& replacementBytes, std::string& report, std::string& errorMessage) {
    report.clear();
    if (!canEditWorldRecords(errorMessage)) return false;

    if (isPspCompiledWorld(currentLvzBytes, currentImgBytes)) {
        errorMessage = "Saving replacement geometry into a PSP world archive is not available. "
            "The PS2 VIF writer cannot produce PSP geometry.";
        return false;
    }

    if (replacementBytes.empty()) {
        errorMessage = "Replacement file is empty.";
        return false;
    }
    if (currentImgBytes.empty() || currentLvzBytes.empty() || worldSectors.empty()) {
        errorMessage = "Open matching original LVZ and IMG files before replacing a mesh.";
        return false;
    }

    StorylandMasterResourceTableInfo targetMasterTable;
    const uint16_t targetMaterialRowBytes = locateMasterResourceTable(currentLvzBytes, targetMasterTable) && targetMasterTable.stride == 8u ? 22u : 24u;
    bool replacementWasConvertedFromMdl = false;
    std::vector<uint8_t> replacementPayload = normalizeWorldMeshReplacementPayload(replacementBytes);
    if (replacementPayload.empty()) {
        errorMessage = "The replacement contains no data.";
        return false;
    }
    if (replacementPayload.size() > 0x08000000u) {
        errorMessage = "Replacement mesh resource is too large.";
        return false;
    }

    StorylandWorldMesh validationMesh;
    if (!parseWorldOverlayMesh(replacementPayload, 0, replacementPayload.size(), 0, resourceId, validationMesh) ||
        validationMesh.vertices.empty() ||
        validationMesh.triangles.empty()) {
        if (sourceLooksLikeLeedsChunk(replacementBytes) && sourceChunkIdentOrMdl(replacementBytes) == MDL_IDENT) {
            StorylandModelFile replacementModel;
            std::string modelError;
            if (!replacementModel.loadFromMemory(replacementBytes, L"replacement.mdl", modelError)) {
                errorMessage = "Storyland could not read the replacement MDL as a Leeds model: " + modelError;
                return false;
            }
            if (replacementModel.modelKind() != StorylandModelKind::SimpleModel) {
                errorMessage =
                    "LVZ/IMG WRLD resource replacement accepts SimpleModel MDLs only. "
                    "Detected model kind: " + replacementModel.modelKindName() + ". "
                    "Ped, cutscene, and vehicle MDLs carry runtime structures that cannot be converted into an sBuildingGeometry WRLD resource safely.";
                return false;
            }
            if (replacementModel.previewTriangles().empty() || replacementModel.previewPoints().empty()) {
                errorMessage = "The replacement simple model has no readable mesh.";
                return false;
            }
        }
        uint32_t fallbackTextureId = 0;
        for (const StorylandWorldMesh& mesh : worldMeshCache) {
            if (mesh.resourceIndex != resourceId) continue;
            for (const StorylandWorldMeshTriangle& triangle : mesh.triangles) {
                if (triangle.textureId != 0xFFFFFFFFu) {
                    fallbackTextureId = triangle.textureId;
                    break;
                }
            }
            break;
        }

        std::vector<uint8_t> convertedPayload;
        if (!buildWorldSectorMeshPayloadFromLeedsChunk(replacementBytes, fallbackTextureId, convertedPayload, targetMaterialRowBytes)) {
            errorMessage =
                "Storyland could not convert the selected file into a WRLD sector mesh resource payload. "
                "The file must contain parseable Leeds/MDL strip geometry or already be a raw WRLD sector mesh resource payload.";
            return false;
        }

        replacementPayload = std::move(convertedPayload);
        replacementWasConvertedFromMdl = true;

        StorylandWorldMesh convertedValidationMesh;
        if (!parseWorldOverlayMesh(replacementPayload, 0, replacementPayload.size(), 0, resourceId, convertedValidationMesh) ||
            convertedValidationMesh.vertices.empty() ||
            convertedValidationMesh.triangles.empty()) {
            errorMessage =
                "Storyland generated a WRLD sector mesh payload from the selected file, but the generated payload failed validation. "
                "Replacement was not applied.";
            return false;
        }
    }

    const StorylandDmaTlbReport dmaPreflight = validateWorldPacketPayload(
        replacementPayload, 0u, replacementPayload.size(),
        "replacement mesh resource " + std::to_string(resourceId)
    );
    if (!dmaPreflight.safe() || dmaPreflight.vifStreams == 0u || dmaPreflight.vifUnpacks == 0u) {
        errorMessage =
            "Replacement failed the PS2 DMA/VIF/GIF/VU-consumption structural preflight and was not applied.\r\n\r\n" +
            dmaPreflight.text() +
            "\r\nWRLD SimpleModel conversion additionally requires at least one bounded VIF stream and one VIF UNPACK so the sector payload has proven vertex data for VU consumption.";
        return false;
    }

    std::vector<StorylandSectorResourceSpan> spans;

    for (const StorylandWorldSector& sector : worldSectors) {
        uint64_t cont = sector.imgOffset;
        uint64_t sectorEnd = std::min<uint64_t>(currentImgBytes.size(), sector.imgOffset + sector.byteSize);
        if (cont + 8 > sectorEnd) continue;

        uint32_t resourcesPointer = readU32(currentImgBytes, size_t(cont) + 0x00);
        uint32_t resourceCount = readU16(currentImgBytes, size_t(cont) + 0x04);
        if (resourceCount == 0 || resourceCount > 4096) continue;

        uint64_t listStart = cont + uint64_t(resourcesPointer) - 0x20ull;
        if (listStart < cont || listStart + uint64_t(resourceCount) * 8ull > sectorEnd) continue;

        struct ResourceRow {
            uint32_t id = 0;
            uint64_t rowOffset = 0;
            uint64_t rawOffset = 0;
        };

        std::vector<ResourceRow> rows;
        rows.reserve(resourceCount);

        for (uint32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
            uint64_t rowOffset64 = listStart + uint64_t(rowIndex) * 8ull;
            if (rowOffset64 + 8 > currentImgBytes.size()) continue;

            int32_t signedId = readI32(currentImgBytes, size_t(rowOffset64) + 0x00);
            if (signedId < 0) continue;

            uint32_t rawPointer = readU32(currentImgBytes, size_t(rowOffset64) + 0x04);
            uint64_t rawOffset = cont + uint64_t(rawPointer) - 0x20ull;
            if (rawOffset < cont || rawOffset >= sectorEnd) continue;

            rows.push_back({uint32_t(signedId), rowOffset64, rawOffset});
        }

        if (rows.empty()) continue;

        std::sort(rows.begin(), rows.end(), [](const ResourceRow& lhs, const ResourceRow& rhs) {
            if (lhs.rawOffset != rhs.rawOffset) return lhs.rawOffset < rhs.rawOffset;
            return lhs.id < rhs.id;
        });

        for (size_t rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
            if (rows[rowIndex].id != resourceId) continue;

            uint64_t rawEnd = sectorEnd;
            for (size_t nextIndex = rowIndex + 1; nextIndex < rows.size(); ++nextIndex) {
                if (rows[nextIndex].rawOffset > rows[rowIndex].rawOffset) {
                    rawEnd = rows[nextIndex].rawOffset;
                    break;
                }
            }

            if (rawEnd <= rows[rowIndex].rawOffset) continue;

            StorylandSectorResourceSpan span;
            span.sectorIndex = sector.sectorIndex;
            span.resourceId = resourceId;
            span.sectorImgOffset = sector.imgOffset;
            span.sectorByteSize = sector.byteSize;
            span.sectorHeaderOffset = sector.headerOffset;
            span.resourceRowOffset = rows[rowIndex].rowOffset;
            span.rawOffset = rows[rowIndex].rawOffset;
            span.rawEnd = rawEnd;
            spans.push_back(span);
            break;
        }
    }

    if (spans.empty()) {
        // Some retail placements resolve through the master WRLD Resource[]
        // table rather than a sector-local Resource[] row.  A standalone MDL
        // replacement must therefore be converted to the same WRLD geometry
        // payload and the master row redirected, not copied as an ldm\0 file.
        StorylandMasterResourceTableInfo masterInfo;
        size_t masterRowOffset = 0u;
        uint32_t masterPointer = 0u;
        bool masterIsMesh = false;
        if (masterResourceRow(currentLvzBytes, resourceId, masterInfo, masterRowOffset, masterPointer) &&
            masterPointer >= 0x40u && masterPointer < masterInfo.dataEnd) {
            const size_t masterEnd = masterResourcePayloadEnd(currentLvzBytes, masterInfo, masterPointer);
            StorylandWorldMesh existingMasterMesh;
            size_t existingDescriptor = masterPointer;
            masterIsMesh = parseWorldOverlayMeshNear(
                currentLvzBytes, masterPointer, masterEnd, 0xFFFFFFFFu, resourceId,
                existingMasterMesh, existingDescriptor) &&
                !existingMasterMesh.vertices.empty() && !existingMasterMesh.triangles.empty();
        }

        if (!masterIsMesh) {
            errorMessage = "No mesh with that resource ID was found in the world area lists or main world model list.";
            return false;
        }

        const std::vector<uint8_t> originalLvzBytes = currentLvzBytes;
        const auto originalMasterNames = masterResourceNameOverrides;
        auto rollbackMasterReplacement = [&]() {
            currentLvzBytes = originalLvzBytes;
            masterResourceNameOverrides = originalMasterNames;
            std::string ignored;
            rebuildParsedCaches(ignored);
        };

        uint32_t newPayloadOffset = 0u;
        if (!appendPayloadToMasterResourceSlot(currentLvzBytes, resourceId, replacementPayload,
                                               newPayloadOffset, errorMessage)) {
            rollbackMasterReplacement();
            return false;
        }
        if (masterResourceNameOverrides.find(resourceId) == masterResourceNameOverrides.end()) {
            masterResourceNameOverrides[resourceId] = "resource" + std::to_string(resourceId) + ".mdl";
        }

        std::string rebuildError;
        if (!rebuildParsedCaches(rebuildError)) {
            rollbackMasterReplacement();
            errorMessage = "Master WRLD resource replacement was rolled back because the archive could not be rebuilt: " + rebuildError;
            return false;
        }

        StorylandMasterResourceTableInfo verifyInfo;
        size_t verifyRow = 0u;
        uint32_t verifyPointer = 0u;
        if (!masterResourceRow(currentLvzBytes, resourceId, verifyInfo, verifyRow, verifyPointer) ||
            verifyPointer != newPayloadOffset) {
            rollbackMasterReplacement();
            errorMessage = "Master WRLD resource replacement verification failed: Resource[] did not point at the converted payload.";
            return false;
        }

        const size_t verifyEnd = masterResourcePayloadEnd(currentLvzBytes, verifyInfo, verifyPointer);
        StorylandWorldMesh verifyMesh;
        size_t verifyDescriptor = verifyPointer;
        if (!parseWorldOverlayMeshNear(currentLvzBytes, verifyPointer, verifyEnd, 0xFFFFFFFFu,
                                       resourceId, verifyMesh, verifyDescriptor) ||
            verifyMesh.vertices.empty() || verifyMesh.triangles.empty()) {
            rollbackMasterReplacement();
            errorMessage = "Master WRLD resource replacement verification failed: the redirected payload is not valid geometry.";
            return false;
        }

        std::string pairReport;
        std::string pairError;
        if (!validateLvzImgPair(pairReport, pairError)) {
            rollbackMasterReplacement();
            errorMessage = "Master WRLD resource replacement failed Test LVZ/IMG Pair and was rolled back.\r\n\r\n" + pairError;
            return false;
        }

        report =
            "Converted master WRLD model resource replacement\r\n"
            "Resource id preserved: " + std::to_string(resourceId) + "\r\n"
            "Input converted from standalone MDL: " + std::string(replacementWasConvertedFromMdl ? "yes" : "no; source already matched WRLD mesh payload") + "\r\n"
            "New LVZ payload offset: " + std::to_string(newPayloadOffset) + "\r\n"
            "Converted payload bytes: " + std::to_string(replacementPayload.size()) + "\r\n"
            "Vertices after replacement: " + std::to_string(verifyMesh.vertices.size()) + "\r\n"
            "Triangles after replacement: " + std::to_string(verifyMesh.triangles.size()) + "\r\n"
            "Standalone MDL header/relocations/padding copied: no\r\n"
            "Master Resource[] pointer redirected: yes\r\n"
            "IMG bytes changed: no\r\n"
            "Test LVZ/IMG Pair: PASS";
        return true;
    }

    uint64_t totalCapacity = 0;
    uint64_t totalWritten = 0;
    uint32_t replacedCount = 0;
    uint32_t wrapperOffsetsPreserved = 0;
    const std::vector<uint8_t> originalImgBytes = currentImgBytes;
    auto rollbackMeshReplacement = [&]() {
        currentImgBytes = originalImgBytes;
        std::string ignored;
        rebuildParsedCaches(ignored);
    };

    for (const StorylandSectorResourceSpan& span : spans) {
        if (span.sectorImgOffset > currentImgBytes.size() ||
            span.sectorImgOffset + span.sectorByteSize > currentImgBytes.size() ||
            span.rawOffset > currentImgBytes.size() ||
            span.rawEnd > currentImgBytes.size() ||
            span.rawEnd <= span.rawOffset) {
            errorMessage = "A target mesh resource span is invalid.";
            rollbackMeshReplacement();
            return false;
        }

        size_t payloadOffset = 0;
        if (!findRuntimeSafeSectorPayloadOffset(currentImgBytes, span.sectorImgOffset, span.rawOffset, span.rawEnd, resourceId, payloadOffset)) {
            errorMessage =
                "Could not locate the existing runtime-safe sector mesh payload inside the selected resource. "
                "Replacement was not applied because redirecting Resource[] directly to new bytes can cause the game to read material rows as pointers and TLB-miss.";
            rollbackMeshReplacement();
            return false;
        }

        size_t capacity = size_t(span.rawEnd) - payloadOffset;
        if (replacementPayload.size() > capacity) {
            errorMessage =
                "Converted replacement is larger than the existing runtime-safe payload budget.\r\n"
                "Selected resource id: " + std::to_string(resourceId) + "\r\n"
                "Payload capacity: " + std::to_string(capacity) + " bytes\r\n"
                "Replacement payload: " + std::to_string(replacementPayload.size()) + " bytes\r\n\r\n"
                "Storyland refused to grow/redirect this pointer-backed sector resource because that is what caused the 0x78A7034C-style TLB misses.";
            rollbackMeshReplacement();
            return false;
        }

        std::copy(replacementPayload.begin(), replacementPayload.end(), currentImgBytes.begin() + payloadOffset);

        // Clear the remaining old bytes so stale VIF/material data cannot be
        // walked after the new stream ends.  Do not change Resource[] pointers,
        // WRLD sizes, or later IMG offsets.
        std::fill(
            currentImgBytes.begin() + payloadOffset + replacementPayload.size(),
            currentImgBytes.begin() + size_t(span.rawEnd),
            0
        );

        if (payloadOffset != size_t(span.rawOffset)) wrapperOffsetsPreserved++;
        totalCapacity += capacity;
        totalWritten += replacementPayload.size();
        replacedCount++;
    }

    std::string rebuildError;
    if (!rebuildParsedCaches(rebuildError)) {
        rollbackMeshReplacement();
        errorMessage = "Mesh resource replacement was rejected and rolled back because the LVZ/IMG index could not be rebuilt: " + rebuildError;
        return false;
    }

    uint32_t parsedAfter = 0;
    uint32_t trianglesAfter = 0;
    for (const StorylandWorldMesh& mesh : worldMeshCache) {
        if (mesh.resourceIndex != resourceId) continue;
        parsedAfter++;
        trianglesAfter += uint32_t(mesh.triangles.size());
    }
    if (parsedAfter == 0u || trianglesAfter == 0u) {
        rollbackMeshReplacement();
        errorMessage = "The replacement contained no visible world mesh. The LVZ and IMG changes were undone.";
        return false;
    }

    std::string pairReport;
    std::string pairError;
    if (!validateLvzImgPair(pairReport, pairError)) {
        rollbackMeshReplacement();
        errorMessage =
            "Replacement failed the full Test LVZ/IMG Pair verification and was rolled back.\r\n\r\n" + pairError;
        return false;
    }

    report =
        "Runtime-safe real sector mesh replacement\r\n"
        "Resource id preserved: " + std::to_string(resourceId) + "\r\n"
        "Input file converted to sector-resource payload: " + std::string(replacementWasConvertedFromMdl ? "yes; SimpleModel verified; exact MDL VIF packets copied when possible; 24-byte sector material rows" : "no; already sector payload") + "\r\n"
        "Sector Resource[] rows redirected: 0; existing Resource[] pointer was preserved\r\n"
        "Wrapper/pointer starts preserved: " + std::to_string(wrapperOffsetsPreserved) + "\r\n"
        "Occurrences replaced in-place: " + std::to_string(replacedCount) + "\r\n"
        "Total runtime-safe payload capacity: " + std::to_string(totalCapacity) + " bytes\r\n"
        "Total replacement payload bytes written: " + std::to_string(totalWritten) + " bytes\r\n"
        "IMG growth: 0 bytes\r\n"
        "Later LVZ IMG offsets shifted: no\r\n"
        "WRLD sector chunk sizes changed: no\r\n"
        "Parsed replacement mesh variants after rebuild: " + std::to_string(parsedAfter) + "\r\n"
        "Parsed replacement triangles after rebuild: " + std::to_string(trianglesAfter) + "\r\n"
        "DMA/VIF/GIF/VU-consumption structural preflight: PASS; tags=" + std::to_string(dmaPreflight.dmaTags) +
        " VIF_streams=" + std::to_string(dmaPreflight.vifStreams) +
        " VIF_UNPACK=" + std::to_string(dmaPreflight.vifUnpacks) +
        " GIF_tags=" + std::to_string(dmaPreflight.gifTags) +
        " warnings=" + std::to_string(dmaPreflight.warnings) + "\r\n"
        "This path avoids the TLB bug where the game read the first material row dword as a pointer.\r\n"
        "Full Test LVZ/IMG Pair after replacement: PASS\r\n"
        "Right-click the archive tree to rebuild or overwrite the LVZ + IMG pair.";

    return true;
}




bool StorylandArchiveBrowser::exportDirectTextureAsXtx(
    size_t textureIndex,
    std::vector<uint8_t>& outBytes,
    std::string& errorMessage
) const {
    outBytes.clear();
    if (textureIndex >= directTextureCache.size()) {
        errorMessage = "Texture index is out of range.";
        return false;
    }

    const StorylandDirectTextureResource& texture = directTextureCache[textureIndex];
    if (texture.width <= 0 || texture.height <= 0 || texture.rgba.empty()) {
        errorMessage = "Storyland could not read any pixels from the selected LVZ/IMG texture.";
        return false;
    }

    const uint8_t outputBpp = texture.pspRaster ? uint8_t(texture.bpp) : texture.bpp <= 4 ? 4u : 8u;
    RgbaImage image;
    image.width = texture.width;
    image.height = texture.height;
    image.rgba = texture.rgba;
    image.ps2Alpha = texture.ps2Alpha;
    image.ps2FiveBitColor = texture.ps2FiveBitColor;
    image.mipLevels = texture.mipLevels;
    image.pspRaster = texture.pspRaster;
    image.pspClampU = texture.pspClampU;
    image.pspClampV = texture.pspClampV;

    LeedsTextureArchive archive;
    std::wstring virtualPath = L"storyland_lvz_texture.xtx";
    if (texture.name.size() >= 4u) {
        std::string lowerName = texture.name;
        std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (lowerName.size() >= 4u && lowerName.substr(lowerName.size() - 4u) == ".chk") virtualPath = L"storyland_lvz_texture.chk";
    }
    if (texture.pspRaster) {
        if (!archive.createEmptyPsp(virtualPath, errorMessage)) return false;
    } else if (!archive.createEmptyPs2(virtualPath, errorMessage)) return false;

    std::string materialName = texture.materialId >= 0
        ? "texture" + std::to_string(texture.materialId)
        : "texture" + std::to_string(texture.index);
    if (!archive.addTexture(materialName, image, outputBpp, errorMessage)) return false;

    std::string validationReport;
    if (!archive.validateStructure(validationReport, errorMessage)) return false;
    outBytes = archive.rawBytes();
    if (outBytes.empty()) {
        errorMessage = "Standalone XTX writer produced an empty file.";
        return false;
    }
    errorMessage.clear();
    return true;
}

bool StorylandArchiveBrowser::replaceDirectTextureFromArchive(
    size_t textureIndex,
    const std::vector<uint8_t>& replacementBytes,
    std::string& report,
    std::string& errorMessage
) {
    report.clear();
    if(nativeWorldUses64BitPointers()) {
        errorMessage="You can open and view 64-bit LCS world archives. Editing them is not supported yet.";return false;
    }
    if (textureIndex >= directTextureCache.size()) {
        errorMessage = "Texture index is out of range.";
        return false;
    }
    if (replacementBytes.empty()) {
        errorMessage = "Replacement texture archive is empty.";
        return false;
    }

    const StorylandDirectTextureResource target = directTextureCache[textureIndex];
    if (target.pspRaster) {
        errorMessage = "You can view and export this PSP texture. Replacing it is not supported yet.";
        return false;
    }
    if (target.bpp != 4 && target.bpp != 8) {
        errorMessage = "Only PS2 textures with 16 or 256 palette colors can be replaced inside an LVZ/IMG archive.";
        return false;
    }
    if (target.storageBytes == 0u) {
        errorMessage = "Storyland could not determine the selected texture's runtime raster allocation.";
        return false;
    }

    std::vector<uint8_t>& destination = target.storedInImg ? currentImgBytes : currentLvzBytes;
    if (uint64_t(target.dataOffset) + uint64_t(target.storageBytes) > destination.size()) {
        errorMessage = "The selected texture raster allocation is outside the loaded LVZ/IMG buffer.";
        return false;
    }
    if (!target.legacyRaw4bpp && ((target.rasterFlags >> 20u) & 0xFu) > 1u) {
        errorMessage = "This texture has multiple mip levels. In-place replacement needs an encoder that preserves every mip level and its palette.";
        return false;
    }
    const bool directRuntimeTexture =
        uint64_t(target.headerOffset) + 16ull <= destination.size() &&
        (readU32(destination, target.headerOffset) == 0xCCCCCCCCu ||
         (uint64_t(target.headerOffset) + 8u <= destination.size() &&
          readU32(destination, target.headerOffset + 4u) == target.rasterFlags));
    if (!directRuntimeTexture && !target.legacyRaw4bpp) {
        errorMessage = "Storyland can preview this texture, but its writable raster layout is not proven yet.";
        return false;
    }

    LeedsTextureArchive sourceArchive;
    if (!sourceArchive.loadFromMemory(replacementBytes, LeedsPlatform::Auto, errorMessage, L"replacement.xtx")) {
        errorMessage = "Replacement CHK/XTX/TEX could not be parsed: " + errorMessage;
        return false;
    }
    if (sourceArchive.textures().empty()) {
        errorMessage = "Replacement texture archive contains no textures.";
        return false;
    }

    RgbaImage image;
    if (!sourceArchive.decodeTexture(0u, image, errorMessage)) {
        errorMessage = "Could not decode the first replacement texture: " + errorMessage;
        return false;
    }
    if (image.width != target.width || image.height != target.height) {
        std::ostringstream message;
        message << "LVZ/IMG texture replacement is in-place and must preserve the retail raster allocation.\r\n"
                << "Target: " << target.width << "x" << target.height << " " << target.bpp << "bpp\r\n"
                << "Replacement: " << image.width << "x" << image.height << "\r\n\r\n"
                << "Resize the replacement to the target dimensions first. Storyland will preserve the target's "
                   "4bpp/8bpp format and runtime pointer layout.";
        errorMessage = message.str();
        return false;
    }

    const bool swizzled = target.legacyRaw4bpp ? true : (((target.rasterFlags >> 24u) & 0xFFu) != 0u);
    std::vector<uint8_t> raster;
    std::vector<uint8_t> palette;
    if (!leedsEncodeCanonicalPs2TextureBlock(image, uint8_t(target.bpp), swizzled, raster, palette, errorMessage)) {
        return false;
    }
    if (raster.size() + palette.size() != target.storageBytes) {
        std::ostringstream message;
        message << "Replacement encoder produced " << (raster.size() + palette.size())
                << " bytes, but the runtime texture allocation is " << target.storageBytes << " bytes.";
        errorMessage = message.str();
        return false;
    }

    const std::vector<uint8_t> originalLvzBytes = currentLvzBytes;
    const std::vector<uint8_t> originalImgBytes = currentImgBytes;
    auto rollback = [&]() {
        currentLvzBytes = originalLvzBytes;
        currentImgBytes = originalImgBytes;
        std::string ignored;
        rebuildParsedCaches(ignored);
    };

    auto writeAt = destination.begin() + target.dataOffset;
    std::copy(raster.begin(), raster.end(), writeAt);
    std::copy(palette.begin(), palette.end(), writeAt + raster.size());

    std::string rebuildError;
    if (!rebuildParsedCaches(rebuildError)) {
        rollback();
        errorMessage = "Texture replacement was rolled back because the LVZ/IMG caches could not be rebuilt: " + rebuildError;
        return false;
    }

    const StorylandDirectTextureResource* verified = nullptr;
    for (const StorylandDirectTextureResource& texture : directTextureCache) {
        if (texture.storedInImg != target.storedInImg) continue;
        if (texture.headerOffset != target.headerOffset) continue;
        if (texture.legacyRaw4bpp != target.legacyRaw4bpp) continue;
        verified = &texture;
        break;
    }
    if (verified == nullptr || verified->width != target.width || verified->height != target.height || verified->bpp != target.bpp) {
        rollback();
        errorMessage = "Texture replacement was rolled back because the runtime texture could not be rediscovered after writing it.";
        return false;
    }

    std::string pairReport;
    std::string pairError;
    if (!validateLvzImgPair(pairReport, pairError)) {
        rollback();
        errorMessage = "Texture replacement failed Test LVZ/IMG Pair and was rolled back.\r\n\r\n" + pairError;
        return false;
    }

    std::ostringstream message;
    message << "Replaced LVZ/IMG texture\r\n"
            << "Texture: " << target.name << "\r\n"
            << "Size: " << target.width << "x" << target.height << "\r\n"
            << "BPP preserved: " << target.bpp << "\r\n"
            << (target.legacyRaw4bpp ? "Raster offset: 0x" : "Runtime header offset: 0x")
            << std::hex << std::uppercase << target.headerOffset << std::dec << "\r\n"
            << "Raster allocation preserved: " << target.storageBytes << " bytes\r\n"
            << "Stored in: " << (target.storedInImg ? "IMG" : "LVZ") << "\r\n"
            << "Pointers shifted: no\r\n"
            << "Test LVZ/IMG Pair: PASS";
    report = message.str();
    errorMessage.clear();
    return true;
}

bool StorylandArchiveBrowser::addWorldPlacement(
    uint32_t resourceId,
    float x,
    float y,
    float z,
    std::string& report,
    std::string& errorMessage
) {
    report.clear();
    if (!canEditWorldRecords(errorMessage)) return false;
    if (currentLvzBytes.empty() || currentImgBytes.empty() || worldSectors.empty()) {
        errorMessage = "Open a retail LVZ + IMG pair before placing a model resource.";
        return false;
    }
    if (!finiteReasonable(x, 1000000.0f) || !finiteReasonable(y, 1000000.0f) || !finiteReasonable(z, 1000000.0f)) {
        errorMessage = "Placement coordinates are outside the supported world range.";
        return false;
    }
    if (resourceId > 0xFFFEu) {
        errorMessage = "This placement format stores the resource id in 16 bits.";
        return false;
    }

    StorylandWorldMesh resourceMesh;
    bool haveMesh = false;
    for (const StorylandWorldMesh& mesh : worldMeshCache) {
        if (mesh.resourceIndex != resourceId || mesh.vertices.empty() || mesh.triangles.empty()) continue;
        resourceMesh = mesh;
        haveMesh = true;
        break;
    }
    if (!haveMesh) {
        StorylandMasterResourceTableInfo masterInfo;
        size_t masterRowOffset = 0u;
        uint32_t masterPointer = 0u;
        if (masterResourceRow(currentLvzBytes, resourceId, masterInfo, masterRowOffset, masterPointer) &&
            masterPointer >= 0x40u && masterPointer < masterInfo.dataEnd) {
            const size_t payloadEnd = masterResourcePayloadEnd(currentLvzBytes, masterInfo, masterPointer);
            size_t descriptorOffset = masterPointer;
            if (parseWorldOverlayMeshNear(currentLvzBytes, masterPointer, payloadEnd, 0xFFFFFFFFu,
                                          resourceId, resourceMesh, descriptorOffset) &&
                !resourceMesh.vertices.empty() && !resourceMesh.triangles.empty()) {
                haveMesh = true;
            }
        }
    }
    if (!haveMesh) {
        errorMessage = "The selected resource does not decode as a WRLD model resource, so Storyland cannot create an sGeomInstance placement for it.";
        return false;
    }

    float minX = resourceMesh.vertices.front().x, maxX = minX;
    float minY = resourceMesh.vertices.front().y, maxY = minY;
    float minZ = resourceMesh.vertices.front().z, maxZ = minZ;
    for (const StorylandWorldMeshVertex& vertex : resourceMesh.vertices) {
        minX = std::min(minX, vertex.x); maxX = std::max(maxX, vertex.x);
        minY = std::min(minY, vertex.y); maxY = std::max(maxY, vertex.y);
        minZ = std::min(minZ, vertex.z); maxZ = std::max(maxZ, vertex.z);
    }
    const float localCenterX = (minX + maxX) * 0.5f;
    const float localCenterY = (minY + maxY) * 0.5f;
    const float localCenterZ = (minZ + maxZ) * 0.5f;
    float localRadius = 0.5f;
    for (const StorylandWorldMeshVertex& vertex : resourceMesh.vertices) {
        const float dx = vertex.x - localCenterX;
        const float dy = vertex.y - localCenterY;
        const float dz = vertex.z - localCenterZ;
        localRadius = std::max(localRadius, std::sqrt(dx * dx + dy * dy + dz * dz));
    }

    const StorylandWorldSector* selectedSector = nullptr;
    double bestDistance = std::numeric_limits<double>::max();
    for (const StorylandWorldSector& sector : worldSectors) {
        const double dx = double(x) - double(sector.originX);
        const double dy = double(y) - double(sector.originY);
        const double distance = dx * dx + dy * dy;
        if (distance < bestDistance) {
            bestDistance = distance;
            selectedSector = &sector;
        }
    }
    if (selectedSector == nullptr) {
        errorMessage = "Storyland could not choose a WRLD sector for this placement.";
        return false;
    }

    std::vector<std::pair<uint32_t, uint32_t>> sectorRows;
    if (!readSectorRowsFromLvz(currentLvzBytes, sectorRows)) {
        errorMessage = "The WRLD sector row table could not be read.";
        return false;
    }
    const int rowCount = detectWorldGameRowCount(sectorRows.size());
    const int passCount = rowCount == 47 ? 8 : 9;
    int normalPass = -1;
    for (int passIndex = 0; passIndex + 1 < passCount; ++passIndex) {
        if (std::strcmp(passNameForIndex(rowCount, size_t(passIndex)), "NORMAL") == 0) {
            normalPass = passIndex;
            break;
        }
    }
    if (normalPass < 0) {
        errorMessage = "Storyland could not locate the NORMAL placement pass for this WRLD layout.";
        return false;
    }

    const uint64_t sectorStart = selectedSector->imgOffset;
    const uint64_t sectorEnd = selectedSector->imgOffset + selectedSector->byteSize;
    if (sectorStart + 0x08u + uint64_t(passCount) * 4ull > currentImgBytes.size()) {
        errorMessage = "The selected WRLD sector has a truncated pass table.";
        return false;
    }

    std::vector<uint32_t> passPointers(static_cast<size_t>(passCount), 0u);
    for (int passIndex = 0; passIndex < passCount; ++passIndex) {
        passPointers[size_t(passIndex)] = readU32(currentImgBytes, size_t(sectorStart) + 0x08u + size_t(passIndex) * 4u);
    }
    const uint32_t startPointer = passPointers[size_t(normalPass)];
    const uint32_t stopPointer = passPointers[size_t(normalPass + 1)];
    if (startPointer < 0x20u || stopPointer < startPointer) {
        errorMessage = "The NORMAL pass bounds are invalid.";
        return false;
    }
    const uint64_t normalStart64 = sectorStart + uint64_t(startPointer) - 0x20ull;
    const uint64_t normalStop64 = sectorStart + uint64_t(stopPointer) - 0x20ull;
    if (normalStart64 < sectorStart || normalStop64 < normalStart64 || normalStop64 > sectorEnd || normalStop64 > currentImgBytes.size()) {
        errorMessage = "The NORMAL pass range is outside the selected WRLD sector.";
        return false;
    }

    // Placement rows are parsed on a fixed 0x50-byte lattice.  Expanding the
    // pass by one 2048-byte IMG sector is useful for capacity, but 0x800 is not
    // divisible by 0x50.  Appending another placement at the next sector
    // boundary therefore moves it off the parser's row lattice.  Reuse a clean
    // 0x50 slot in the existing NORMAL span first; the first expansion creates
    // many such slots for subsequent instances of the same or other models.
    size_t placementWriteOffset = SIZE_MAX;
    size_t lastRecognizedRow = SIZE_MAX;
    for (uint64_t row = normalStart64; row + 0x50ull <= normalStop64; row += 0x50ull) {
        if (looksLikeImgInstanceRow(currentImgBytes, size_t(row), 0xFFFFu)) lastRecognizedRow = size_t(row);
    }
    size_t candidate = lastRecognizedRow == SIZE_MAX ? size_t(normalStart64) : lastRecognizedRow + 0x50u;
    if (candidate + 0x50u <= size_t(normalStop64)) {
        bool allZero = true;
        for (size_t byteIndex = candidate; byteIndex < candidate + 0x50u; ++byteIndex) {
            if (currentImgBytes[byteIndex] != 0u) { allZero = false; break; }
        }
        if (allZero) placementWriteOffset = candidate;
    }

    constexpr size_t insertionBytes = 2048u;
    const bool growNormalPass = placementWriteOffset == SIZE_MAX;
    const uint64_t insertionOffset64 = normalStop64;
    const size_t insertionOffset = size_t(insertionOffset64);
    if (growNormalPass) placementWriteOffset = insertionOffset;

    std::vector<uint8_t> insertedRow(0x50u, 0u);
    for (const StorylandWorldPlacement& placement : worldPlacements) {
        if (placement.sectorIndex != selectedSector->sectorIndex || int(placement.passIndex) != normalPass) continue;
        if (placement.imgOffset + 0x50ull > currentImgBytes.size()) continue;
        std::copy(currentImgBytes.begin() + size_t(placement.imgOffset),
                  currentImgBytes.begin() + size_t(placement.imgOffset) + 0x50u,
                  insertedRow.begin());
        break;
    }

    std::set<uint32_t> usedIplIds;
    auto collectAllIplIds = [&](const StorylandArchiveBrowser& browser, std::set<uint32_t>& ids) {
        std::vector<std::pair<uint32_t, uint32_t>> rows;
        if (!readSectorRowsFromLvz(browser.currentLvzBytes, rows)) {
            for (const StorylandWorldPlacement& placement : browser.worldPlacements) {
                ids.insert(placement.iplId & 0x7FFFu);
            }
            return;
        }
        const int scanRowCount = detectWorldGameRowCount(rows.size());
        const int scanPassCount = scanRowCount == 47 ? 8 : 9;
        for (const StorylandWorldSector& sector : browser.worldSectors) {
            const uint64_t sectorStartScan = sector.imgOffset;
            const uint64_t sectorEndScan = std::min<uint64_t>(browser.currentImgBytes.size(), sector.imgOffset + sector.byteSize);
            if (sectorStartScan + 0x08ull + uint64_t(scanPassCount) * 4ull > sectorEndScan) continue;
            std::vector<uint32_t> pointers(size_t(scanPassCount), 0u);
            bool valid = true;
            for (int passIndex = 0; passIndex < scanPassCount; ++passIndex) {
                pointers[size_t(passIndex)] = readU32(browser.currentImgBytes, size_t(sectorStartScan) + 0x08u + size_t(passIndex) * 4u);
                if (pointers[size_t(passIndex)] < 0x20u) valid = false;
                if (passIndex > 0 && pointers[size_t(passIndex)] < pointers[size_t(passIndex - 1)]) valid = false;
            }
            if (!valid) continue;
            for (int passIndex = 0; passIndex + 1 < scanPassCount; ++passIndex) {
                const uint64_t spanStart = sectorStartScan + uint64_t(pointers[size_t(passIndex)]) - 0x20ull;
                const uint64_t spanStop = std::min<uint64_t>(sectorEndScan,
                    sectorStartScan + uint64_t(pointers[size_t(passIndex + 1)]) - 0x20ull);
                if (spanStop <= spanStart) continue;
                for (uint64_t row = spanStart; row + 0x50ull <= spanStop; row += 0x50ull) {
                    if (!looksLikeImgInstanceRow(browser.currentImgBytes, size_t(row), 0xFFFFu)) continue;
                    ids.insert(uint32_t(readU16(browser.currentImgBytes, size_t(row))) & 0x7FFFu);
                }
            }
        }
    };

    // IPL instance ids are treated as a shared namespace across the area files
    // beside the source LVZ.  Check every sibling LVZ that has a matching IMG,
    // but deliberately do not recurse outside that folder.
    collectAllIplIds(*this, usedIplIds);
    std::error_code siblingError;
    const std::filesystem::path currentPath(currentLvzPath);
    const std::filesystem::path siblingFolder = currentPath.parent_path();
    if (!siblingFolder.empty() && std::filesystem::exists(siblingFolder, siblingError)) {
        for (const auto& item : std::filesystem::directory_iterator(siblingFolder, siblingError)) {
            if (siblingError) break;
            if (!item.is_regular_file(siblingError)) continue;
            std::wstring extension = item.path().extension().wstring();
            std::transform(extension.begin(), extension.end(), extension.begin(), [](wchar_t ch) { return wchar_t(std::towlower(ch)); });
            if (extension != L".lvz") continue;
            if (lowerWide(item.path().wstring()) == lowerWide(currentLvzPath)) continue;

            StorylandArchiveBrowser sibling;
            std::wstring siblingImgPath;
            if (!sibling.autoFindCompanionImgForLvz(item.path().wstring(), siblingImgPath)) continue;

            std::vector<uint8_t> packedSiblingLvz;
            std::string siblingLoadError;
            if (!sibling.readWholeFile(item.path().wstring(), packedSiblingLvz, siblingLoadError)) continue;
            if (!sibling.inflateLvzBytes(packedSiblingLvz, sibling.currentLvzBytes, siblingLoadError)) continue;
            if (!sibling.readWholeFile(siblingImgPath, sibling.currentImgBytes, siblingLoadError)) continue;
            sibling.currentLvzPath = item.path().wstring();
            sibling.currentImgPath = siblingImgPath;
            sibling.buildWorldSectorsAndPlacements();
            collectAllIplIds(sibling, usedIplIds);
        }
    }

    uint32_t newIplId = 1u;
    while (newIplId < 0x7FFFu && usedIplIds.find(newIplId) != usedIplIds.end()) ++newIplId;
    if (newIplId >= 0x7FFFu) {
        errorMessage = "No free 15-bit IPL instance id is available.";
        return false;
    }

    writeU16(insertedRow, 0x00u, uint16_t(newIplId));
    writeU16(insertedRow, 0x02u, uint16_t(resourceId));
    writeU16(insertedRow, 0x04u, storylandArchiveFloatToHalf(x + localCenterX));
    writeU16(insertedRow, 0x06u, storylandArchiveFloatToHalf(y + localCenterY));
    writeU16(insertedRow, 0x08u, storylandArchiveFloatToHalf(z + localCenterZ));
    writeU16(insertedRow, 0x0Au, storylandArchiveFloatToHalf(localRadius));
    writeU32(insertedRow, 0x0Cu, 0u);

    for (int matrixIndex = 0; matrixIndex < 16; ++matrixIndex) writeF32(insertedRow, 0x10u + size_t(matrixIndex) * 4u, 0.0f);
    writeF32(insertedRow, 0x10u + 0u * 4u, 1.0f);
    writeF32(insertedRow, 0x10u + 5u * 4u, 1.0f);
    writeF32(insertedRow, 0x10u + 10u * 4u, 1.0f);
    writeF32(insertedRow, 0x10u + 12u * 4u, x - selectedSector->originX);
    writeF32(insertedRow, 0x10u + 13u * 4u, y - selectedSector->originY);
    writeF32(insertedRow, 0x10u + 14u * 4u, z - selectedSector->originZ);
    writeF32(insertedRow, 0x10u + 15u * 4u, 1.0f);

    const std::vector<uint8_t> originalLvzBytes = currentLvzBytes;
    const std::vector<uint8_t> originalImgBytes = currentImgBytes;
    auto rollback = [&]() {
        currentLvzBytes = originalLvzBytes;
        currentImgBytes = originalImgBytes;
        std::string ignored;
        rebuildParsedCaches(ignored);
    };

    if (growNormalPass) {
        currentImgBytes.insert(currentImgBytes.begin() + insertionOffset, insertionBytes, uint8_t(0));

        // The first new row occupies the old NORMAL end.  All later passes in
        // this sector move by one 2048-byte IMG sector, preserving their sector
        // alignment.  Additional rows are written into the zero capacity this
        // expansion created instead of inserting another misaligned sector.
        for (int passIndex = normalPass + 1; passIndex < passCount; ++passIndex) {
            const size_t field = size_t(sectorStart) + 0x08u + size_t(passIndex) * 4u;
            writeU32(currentImgBytes, field, passPointers[size_t(passIndex)] + uint32_t(insertionBytes));
        }

        if (uint64_t(selectedSector->headerOffset) + 0x20ull > currentLvzBytes.size()) {
            rollback();
            errorMessage = "The selected sector's LVZ header is outside the editable LVZ buffer.";
            return false;
        }
        const uint32_t oldSectorFileSize = readU32(currentLvzBytes, selectedSector->headerOffset + 0x08u);
        if (oldSectorFileSize > uint32_t(-1) - uint32_t(insertionBytes)) {
            rollback();
            errorMessage = "The selected sector size would overflow the Leeds 32-bit field.";
            return false;
        }
        writeU32(currentLvzBytes, selectedSector->headerOffset + 0x08u, oldSectorFileSize + uint32_t(insertionBytes));

        std::set<size_t> patchedImgOffsetFields;
        patchedImgOffsetFields.insert(size_t(selectedSector->headerOffset) + 0x18u);

        for (const StorylandWorldSector& sector : worldSectors) {
            if (sector.sectorIndex == selectedSector->sectorIndex) continue;
            if (sector.imgOffset < insertionOffset64) continue;
            const size_t field = size_t(sector.headerOffset) + 0x18u;
            if (field + 4u > currentLvzBytes.size() || !patchedImgOffsetFields.insert(field).second) continue;
            writeU32(currentLvzBytes, field, readU32(currentLvzBytes, field) + uint32_t(insertionBytes));
        }

        for (const StorylandArchiveEntry& entry : archiveEntries) {
            if (entry.byteOffset < insertionOffset64) continue;
            size_t field = SIZE_MAX;
            if (entry.usesLvzChunkHeader) field = size_t(entry.lvzHeaderOffset) + 0x18u;
            else if (isAreaIdent(entry.chunkIdent)) field = size_t(entry.lvzHeaderOffset) + 0x04u;
            if (field == SIZE_MAX || field + 4u > currentLvzBytes.size() || !patchedImgOffsetFields.insert(field).second) continue;
            writeU32(currentLvzBytes, field, readU32(currentLvzBytes, field) + uint32_t(insertionBytes));
        }
    }

    // Write the actual 0x50-byte instance row after any vector insertion so the
    // destination iterator cannot be invalidated by std::vector::insert.
    if (placementWriteOffset + 0x50u > currentImgBytes.size()) {
        rollback();
        errorMessage = "The placement write slot is outside the rebuilt IMG buffer.";
        return false;
    }
    std::copy(insertedRow.begin(), insertedRow.end(), currentImgBytes.begin() + placementWriteOffset);

    std::string rebuildError;
    if (!rebuildParsedCaches(rebuildError)) {
        rollback();
        errorMessage = "Placement insertion was rolled back because the LVZ/IMG index could not be rebuilt: " + rebuildError;
        return false;
    }

    const StorylandWorldPlacement* verified = nullptr;
    for (const StorylandWorldPlacement& placement : worldPlacements) {
        if (placement.resourceIndex != resourceId || placement.iplId != newIplId) continue;
        if (std::fabs(placement.x - x) > 0.25f || std::fabs(placement.y - y) > 0.25f || std::fabs(placement.z - z) > 0.25f) continue;
        verified = &placement;
        break;
    }
    if (verified == nullptr) {
        rollback();
        errorMessage = "The new placement could not be rediscovered after rebuilding the WRLD placement lists, so the edit was rolled back.";
        return false;
    }

    std::string pairReport;
    std::string pairError;
    if (!validateLvzImgPair(pairReport, pairError)) {
        rollback();
        errorMessage = "The new placement failed Test LVZ/IMG Pair and was rolled back.\r\n\r\n" + pairError;
        return false;
    }

    std::ostringstream message;
    message << "Placement created\r\n\r\n"
            << "Model: " << resourceDisplayName(resourceId) << "\r\n"
            << "Resource ID: " << resourceId << "\r\n"
            << "IPL ID: " << newIplId << "\r\n"
            << "Position: " << x << ", " << y << ", " << z << "\r\n"
            << "Sector: " << verified->sectorIndex << " [" << verified->sectorX << "," << verified->sectorY << "]\r\n"
            << "Archive check: Passed\r\n\r\n"
            << "Drag the X, Y or Z gizmo in the viewport to move it.";
    report = message.str();
    errorMessage.clear();
    return true;
}

bool StorylandArchiveBrowser::duplicateWorldPlacement(
    size_t placementIndex, float x, float y, float z,
    std::string& report, std::string& errorMessage
) {
    report.clear();
    errorMessage.clear();
    if (!canEditWorldRecords(errorMessage)) return false;
    if (placementIndex >= worldPlacements.size()) {
        errorMessage = "Placement index is out of range.";
        return false;
    }
    const StorylandWorldPlacement source = worldPlacements[placementIndex];
    if (source.imgOffset + 0x50ull > currentImgBytes.size()) {
        errorMessage = "The source instance row is outside the IMG buffer.";
        return false;
    }
    const std::vector<uint8_t> originalLvz = currentLvzBytes;
    const std::vector<uint8_t> originalImg = currentImgBytes;
    const auto originalNames = masterResourceNameOverrides;
    std::vector<uint8_t> copiedRow(originalImg.begin() + size_t(source.imgOffset),
                                   originalImg.begin() + size_t(source.imgOffset) + 0x50u);
    auto rollback = [&]() {
        currentLvzBytes = originalLvz;
        currentImgBytes = originalImg;
        masterResourceNameOverrides = originalNames;
        std::string ignored;
        rebuildParsedCaches(ignored);
    };

    std::string placementReport;
    if (!addWorldPlacement(source.resourceIndex, x, y, z, placementReport, errorMessage)) return false;

    const StorylandWorldPlacement* duplicate = nullptr;
    for (const auto& placement : worldPlacements) {
        if (placement.resourceIndex != source.resourceIndex || placement.iplId == source.iplId) continue;
        if (std::fabs(placement.x - x) > 0.35f || std::fabs(placement.y - y) > 0.35f ||
            std::fabs(placement.z - z) > 0.35f) continue;
        duplicate = &placement;
        break;
    }
    if (duplicate == nullptr || duplicate->imgOffset + 0x50ull > currentImgBytes.size()) {
        rollback();
        errorMessage = "The duplicate could not be located after allocation; the edit was rolled back.";
        return false;
    }

    const uint16_t newIplId = uint16_t(duplicate->iplId);
    const uint32_t destinationSectorIndex = duplicate->sectorIndex;
    const size_t destinationRow = size_t(duplicate->imgOffset);
    const StorylandWorldSector* destinationSector = nullptr;
    for (const auto& sector : worldSectors) {
        if (sector.sectorIndex == destinationSectorIndex) {
            destinationSector = &sector;
            break;
        }
    }
    if (destinationSector == nullptr) {
        rollback();
        errorMessage = "The duplicate's destination sector could not be located.";
        return false;
    }
    const float originX = destinationSector->originX;
    const float originY = destinationSector->originY;
    const float originZ = destinationSector->originZ;
    writeU16(copiedRow, 0x00u, newIplId);
    writeU16(copiedRow, 0x04u, storylandArchiveFloatToHalf(x + source.boundX - source.x));
    writeU16(copiedRow, 0x06u, storylandArchiveFloatToHalf(y + source.boundY - source.y));
    writeU16(copiedRow, 0x08u, storylandArchiveFloatToHalf(z + source.boundZ - source.z));
    writeF32(copiedRow, 0x10u + 12u * 4u, x - originX);
    writeF32(copiedRow, 0x10u + 13u * 4u, y - originY);
    writeF32(copiedRow, 0x10u + 14u * 4u, z - originZ);
    std::copy(copiedRow.begin(), copiedRow.end(), currentImgBytes.begin() + destinationRow);

    std::string rebuildError;
    if (!rebuildParsedCaches(rebuildError)) {
        rollback();
        errorMessage = "Duplicate placement rebuild failed: " + rebuildError;
        return false;
    }
    bool found = false;
    for (const auto& placement : worldPlacements) {
        if (placement.sectorIndex != destinationSectorIndex || placement.iplId != newIplId ||
            placement.resourceIndex != source.resourceIndex) continue;
        if (std::fabs(placement.x - x) <= 0.35f && std::fabs(placement.y - y) <= 0.35f &&
            std::fabs(placement.z - z) <= 0.35f) {
            found = true;
            break;
        }
    }
    std::string checkReport, checkError;
    if (!found || !validateLvzImgPair(checkReport, checkError)) {
        rollback();
        errorMessage = "The duplicated placement did not pass verification; the edit was rolled back. " + checkError;
        return false;
    }
    report = placementReport + "\r\nSource transform, scale, and flags preserved.";
    return true;
}

bool StorylandArchiveBrowser::moveWorldPlacement(
    size_t placementIndex,
    float x,
    float y,
    float z,
    std::string& report,
    std::string& errorMessage
) {
    report.clear();
    errorMessage.clear();
    if (!canEditWorldRecords(errorMessage)) return false;
    if (placementIndex >= worldPlacements.size()) {
        errorMessage = "Placement index is out of range.";
        return false;
    }
    if (!finiteReasonable(x, 1000000.0f) || !finiteReasonable(y, 1000000.0f) || !finiteReasonable(z, 1000000.0f)) {
        errorMessage = "Placement coordinates are outside the supported world range.";
        return false;
    }

    const StorylandWorldPlacement source = worldPlacements[placementIndex];
    const std::vector<uint8_t> originalLvzBytes = currentLvzBytes;
    const std::vector<uint8_t> originalImgBytes = currentImgBytes;
    const auto originalNameOverrides = masterResourceNameOverrides;
    auto rollback = [&]() {
        currentLvzBytes = originalLvzBytes;
        currentImgBytes = originalImgBytes;
        masterResourceNameOverrides = originalNameOverrides;
        std::string ignored;
        rebuildParsedCaches(ignored);
    };

    const StorylandWorldSector* targetSector = nullptr;
    double bestDistance = std::numeric_limits<double>::max();
    for (const StorylandWorldSector& sector : worldSectors) {
        const double dx = double(x) - double(sector.originX);
        const double dy = double(y) - double(sector.originY);
        const double distance = dx * dx + dy * dy;
        if (distance < bestDistance) {
            bestDistance = distance;
            targetSector = &sector;
        }
    }
    if (targetSector == nullptr) {
        errorMessage = "Storyland could not choose a WRLD sector for the moved placement.";
        return false;
    }
    // Rebuilding the archive invalidates pointers into worldSectors.
    const uint32_t destinationSectorIndex = targetSector->sectorIndex;
    const float destinationOriginX = targetSector->originX;
    const float destinationOriginY = targetSector->originY;
    const float destinationOriginZ = targetSector->originZ;

    if (destinationSectorIndex == source.sectorIndex) {
        if (source.imgOffset + 0x50ull > currentImgBytes.size()) {
            errorMessage = "The selected placement row lies outside the IMG buffer.";
            return false;
        }

        const float centerOffsetX = source.boundX - source.x;
        const float centerOffsetY = source.boundY - source.y;
        const float centerOffsetZ = source.boundZ - source.z;
        const size_t row = size_t(source.imgOffset);
        writeU16(currentImgBytes, row + 0x04u, storylandArchiveFloatToHalf(x + centerOffsetX));
        writeU16(currentImgBytes, row + 0x06u, storylandArchiveFloatToHalf(y + centerOffsetY));
        writeU16(currentImgBytes, row + 0x08u, storylandArchiveFloatToHalf(z + centerOffsetZ));
        writeF32(currentImgBytes, row + 0x10u + 12u * 4u, x - destinationOriginX);
        writeF32(currentImgBytes, row + 0x10u + 13u * 4u, y - destinationOriginY);
        writeF32(currentImgBytes, row + 0x10u + 14u * 4u, z - destinationOriginZ);

        std::string rebuildError;
        if (!rebuildParsedCaches(rebuildError)) {
            rollback();
            errorMessage = "Placement move was rolled back because the WRLD lists could not be rebuilt: " + rebuildError;
            return false;
        }

        bool rediscovered = false;
        for (const StorylandWorldPlacement& placement : worldPlacements) {
            if (placement.resourceIndex != source.resourceIndex || placement.iplId != source.iplId) continue;
            if (std::fabs(placement.x - x) > 0.35f || std::fabs(placement.y - y) > 0.35f || std::fabs(placement.z - z) > 0.35f) continue;
            rediscovered = true;
            break;
        }
        if (!rediscovered) {
            rollback();
            errorMessage = "Placement move was rolled back because the edited sGeomInstance could not be rediscovered.";
            return false;
        }
    } else {
        if (source.imgOffset + 0x50ull > originalImgBytes.size()) {
            errorMessage = "The source instance row is outside the IMG buffer.";
            return false;
        }
        // Preserve the complete instance transform and its runtime identity.
        // addWorldPlacement allocates a valid destination slot and adjusts sector
        // pointers, but its default identity transform is not suitable for a
        // rotated/scaled object being dragged across a streaming boundary.
        std::vector<uint8_t> sourceRow(
            originalImgBytes.begin() + size_t(source.imgOffset),
            originalImgBytes.begin() + size_t(source.imgOffset) + 0x50u);
        // Crossing a sector boundary must migrate the instance to the target
        // sector instead of leaving it in a stream cell that will not be loaded
        // when the object is visible.  Add the target instance first, then find
        // and clear the old row after the rebuild (its byte offset may have
        // shifted if the target sector needed more NORMAL-pass capacity).
        std::string addReport;
        std::string addError;
        if (!addWorldPlacement(source.resourceIndex, x, y, z, addReport, addError)) {
            rollback();
            errorMessage = "Could not migrate the placement to its new WRLD sector: " + addError;
            return false;
        }

        const StorylandWorldPlacement* newPlacement = nullptr;
        for (const StorylandWorldPlacement& placement : worldPlacements) {
            if (placement.sectorIndex != destinationSectorIndex ||
                placement.resourceIndex != source.resourceIndex ||
                placement.iplId == source.iplId) continue;
            if (std::fabs(placement.x - x) > 0.35f ||
                std::fabs(placement.y - y) > 0.35f ||
                std::fabs(placement.z - z) > 0.35f) continue;
            newPlacement = &placement;
            break;
        }
        if (newPlacement == nullptr || newPlacement->imgOffset + 0x50ull > currentImgBytes.size()) {
            rollback();
            errorMessage = "The destination instance row could not be found; the move was rolled back.";
            return false;
        }
        const size_t destinationOffset = size_t(newPlacement->imgOffset);

        const StorylandWorldPlacement* oldPlacement = nullptr;
        for (const StorylandWorldPlacement& placement : worldPlacements) {
            if (placement.resourceIndex != source.resourceIndex || placement.iplId != source.iplId) continue;
            if (std::fabs(placement.x - source.x) > 0.35f || std::fabs(placement.y - source.y) > 0.35f || std::fabs(placement.z - source.z) > 0.35f) continue;
            oldPlacement = &placement;
            break;
        }
        if (oldPlacement == nullptr || oldPlacement->imgOffset + 0x50ull > currentImgBytes.size()) {
            rollback();
            errorMessage = "The old placement row could not be found after sector migration; the move was rolled back.";
            return false;
        }
        const size_t oldOffset = size_t(oldPlacement->imgOffset);
        if (destinationOffset == oldOffset) {
            rollback();
            errorMessage = "The destination overlaps the source instance row; the move was rolled back.";
            return false;
        }
        const float centerOffsetX = source.boundX - source.x;
        const float centerOffsetY = source.boundY - source.y;
        const float centerOffsetZ = source.boundZ - source.z;
        writeU16(sourceRow, 0x04u, storylandArchiveFloatToHalf(x + centerOffsetX));
        writeU16(sourceRow, 0x06u, storylandArchiveFloatToHalf(y + centerOffsetY));
        writeU16(sourceRow, 0x08u, storylandArchiveFloatToHalf(z + centerOffsetZ));
        writeF32(sourceRow, 0x10u + 12u * 4u, x - destinationOriginX);
        writeF32(sourceRow, 0x10u + 13u * 4u, y - destinationOriginY);
        writeF32(sourceRow, 0x10u + 14u * 4u, z - destinationOriginZ);
        std::copy(sourceRow.begin(), sourceRow.end(), currentImgBytes.begin() + destinationOffset);
        std::fill(currentImgBytes.begin() + oldOffset,
                  currentImgBytes.begin() + oldOffset + 0x50u,
                  uint8_t(0));

        std::string rebuildError;
        if (!rebuildParsedCaches(rebuildError)) {
            rollback();
            errorMessage = "Sector migration was rolled back because the WRLD lists could not be rebuilt: " + rebuildError;
            return false;
        }
        bool migrated = false;
        for (const StorylandWorldPlacement& placement : worldPlacements) {
            if (placement.sectorIndex != destinationSectorIndex ||
                placement.resourceIndex != source.resourceIndex ||
                placement.iplId != source.iplId) continue;
            if (std::fabs(placement.x - x) <= 0.35f &&
                std::fabs(placement.y - y) <= 0.35f &&
                std::fabs(placement.z - z) <= 0.35f) {
                migrated = true;
                break;
            }
        }
        if (!migrated) {
            rollback();
            errorMessage = "The moved instance was not rediscovered with its original IPL ID; the move was rolled back.";
            return false;
        }
    }

    std::string validationReport;
    std::string validationError;
    if (!validateLvzImgPair(validationReport, validationError)) {
        rollback();
        errorMessage = "The moved placement failed the LVZ/IMG check and was rolled back.\r\n\r\n" + validationError;
        return false;
    }

    std::ostringstream message;
    message << "Placement moved\r\n\r\n"
            << "Model: " << resourceDisplayName(source.resourceIndex) << "\r\n"
            << "Position: " << x << ", " << y << ", " << z << "\r\n"
            << "Sector: " << destinationSectorIndex << "\r\n"
            << "Archive check: Passed";
    report = message.str();
    return true;
}

bool StorylandArchiveBrowser::bindWorldMeshTextureResource(
    uint32_t modelResourceId,
    uint32_t textureResourceId,
    std::string& report,
    std::string& errorMessage
) {
    report.clear();
    errorMessage.clear();
    if (!canEditWorldRecords(errorMessage)) return false;
    if (textureResourceId > 0xFFFFu) {
        errorMessage = "WRLD material texture ids are 16-bit values.";
        return false;
    }

    bool textureExists = false;
    for (const StorylandDirectTextureResource& texture : directTextureCache) {
        if (texture.materialId == int32_t(textureResourceId)) {
            textureExists = true;
            break;
        }
    }
    if (!textureExists) {
        errorMessage = "The requested texture resource id does not resolve to a runtime WRLD texture.";
        return false;
    }

    StorylandMasterResourceTableInfo tableInfo;
    size_t rowOffset = 0u;
    uint32_t pointer = 0u;
    if (!masterResourceRow(currentLvzBytes, modelResourceId, tableInfo, rowOffset, pointer) ||
        pointer < 0x40u || pointer >= tableInfo.dataEnd) {
        errorMessage = "The selected model does not have a master WRLD Resource[] payload.";
        return false;
    }
    const size_t payloadEnd = masterResourcePayloadEnd(currentLvzBytes, tableInfo, pointer);

    ParsedWorldMaterialList materialList;
    size_t materialBase = SIZE_MAX;
    const size_t searchEnd = std::min(payloadEnd, size_t(pointer) + 0x100u);
    for (size_t candidate = pointer; candidate + 4u <= searchEnd; candidate += 4u) {
        if (parseWorldMaterialList(currentLvzBytes, candidate, payloadEnd, materialList)) {
            materialBase = candidate;
            break;
        }
    }
    if (materialBase == SIZE_MAX || materialList.materials.empty()) {
        errorMessage = "Storyland could not locate the model's WRLD material table.";
        return false;
    }

    const std::vector<uint8_t> originalLvzBytes = currentLvzBytes;
    auto rollback = [&]() {
        currentLvzBytes = originalLvzBytes;
        std::string ignored;
        rebuildParsedCaches(ignored);
    };

    const size_t rowsBase = materialBase + 4u;
    for (size_t materialIndex = 0; materialIndex < materialList.materials.size(); ++materialIndex) {
        const size_t row = rowsBase + materialIndex * size_t(materialList.rowLength);
        const size_t textureField = materialList.rowLength == 24u ? row + 4u : row;
        if (textureField + 2u > currentLvzBytes.size()) {
            rollback();
            errorMessage = "The model material table is truncated.";
            return false;
        }
        writeU16(currentLvzBytes, textureField, uint16_t(textureResourceId));
    }

    std::string rebuildError;
    if (!rebuildParsedCaches(rebuildError)) {
        rollback();
        errorMessage = "Texture binding was rolled back because the archive caches could not be rebuilt: " + rebuildError;
        return false;
    }

    StorylandMasterResourceTableInfo verifyInfo;
    size_t verifyRow = 0u;
    uint32_t verifyPointer = 0u;
    if (!masterResourceRow(currentLvzBytes, modelResourceId, verifyInfo, verifyRow, verifyPointer)) {
        rollback();
        errorMessage = "Texture binding was rolled back because the model Resource[] row disappeared.";
        return false;
    }
    StorylandWorldMesh verifyMesh;
    size_t descriptorOffset = verifyPointer;
    const size_t verifyEnd = masterResourcePayloadEnd(currentLvzBytes, verifyInfo, verifyPointer);
    if (!parseWorldOverlayMeshNear(currentLvzBytes, verifyPointer, verifyEnd, 0xFFFFFFFFu,
                                   modelResourceId, verifyMesh, descriptorOffset) || verifyMesh.triangles.empty()) {
        rollback();
        errorMessage = "Texture binding was rolled back because the model no longer parsed as WRLD geometry.";
        return false;
    }
    for (const StorylandWorldMeshTriangle& triangle : verifyMesh.triangles) {
        if (triangle.textureId != textureResourceId) {
            rollback();
            errorMessage = "Texture binding was rolled back because not every generated material resolved to the new texture resource id.";
            return false;
        }
    }

    std::string validationReport;
    std::string validationError;
    if (!validateLvzImgPair(validationReport, validationError)) {
        rollback();
        errorMessage = "Texture binding failed the LVZ/IMG check and was rolled back.\r\n\r\n" + validationError;
        return false;
    }

    std::ostringstream message;
    message << "Texture linked to model\r\n\r\n"
            << "Model: " << resourceDisplayName(modelResourceId) << "\r\n"
            << "Texture: texture" << textureResourceId << "\r\n"
            << "Materials updated: " << materialList.materials.size() << "\r\n"
            << "Archive check: Passed";
    report = message.str();
    return true;
}

bool StorylandArchiveBrowser::validateLvzImgPair(std::string& report, std::string& errorMessage) const {
    report.clear();
    errorMessage.clear();
    if(nativeWorldUses64BitPointers()) {
        errorMessage="Serialization validation for 64-bit LCS world archives is unavailable; this layout supports loading and rendering.";return false;
    }
    if (currentLvzBytes.empty() || currentImgBytes.empty() || currentLvzPath.empty() || currentImgPath.empty()) {
        errorMessage = "Open a retail LVZ+IMG pair before running Test LVZ/IMG Pair.";
        return false;
    }

    StorylandArchiveBrowser reparsed = *this;
    std::string reparseError;
    if (!reparsed.rebuildParsedCaches(reparseError)) {
        errorMessage = "LVZ/IMG reparse failed: " + reparseError;
        return false;
    }

    uint32_t fatal = 0;
    uint32_t warnings = 0;
    uint32_t checkedEntries = 0;
    uint32_t checkedSectors = 0;
    uint32_t checkedRows = 0;
    uint32_t checkedMeshes = 0;
    uint32_t dmaSafeMeshes = 0;
    uint32_t vifBackedMeshes = 0;
    uint32_t placementLinks = 0;
    uint32_t externalPlacementLinks = 0;
    uint32_t localUnsupportedPlacementLinks = 0;
    uint32_t masterRowsChecked = 0;
    uint32_t masterActiveRows = 0;
    uint32_t masterModelRows = uint32_t(reparsed.masterMeshResourceIdCache.size());
    std::ostringstream details;

    StorylandMasterResourceTableInfo masterInfo;
    if (locateMasterResourceTable(reparsed.currentLvzBytes, masterInfo)) {
        std::set<uint32_t> relocationFields;
        const uint32_t relocationOffset = readU32(reparsed.currentLvzBytes, 0x0Cu);
        const uint32_t relocationCount = readU32(reparsed.currentLvzBytes, 0x14u);
        if (relocationOffset <= reparsed.currentLvzBytes.size() &&
            uint64_t(relocationOffset) + uint64_t(relocationCount) * 4ull <= reparsed.currentLvzBytes.size()) {
            for (uint32_t i = 0; i < relocationCount; ++i) {
                relocationFields.insert(readU32(reparsed.currentLvzBytes, size_t(relocationOffset) + size_t(i) * 4u));
            }
        }

        for (uint32_t i = 0; i < masterInfo.count; ++i) {
            ++masterRowsChecked;
            const size_t row = size_t(masterInfo.tableOffset) + size_t(i) * masterInfo.stride;
            const uint32_t pointer = readU32(reparsed.currentLvzBytes, row + 0u);
            const uint32_t unknown = readU32(reparsed.currentLvzBytes, row + 4u);
            const uint32_t resourceId = masterInfo.stride == 8u ? i : readU32(reparsed.currentLvzBytes, row + 8u);
            if ((pointer == 0u || pointer == 0xFFFFFFFFu) && (masterInfo.stride == 8u || resourceId == 0xFFFFFFFFu)) continue;
            ++masterActiveRows;
            if (resourceId != i) {
                ++fatal;
                details << "FATAL master Resource[] id mismatch: row=" << i << " id=" << resourceId << "\r\n";
            }
            if (pointer < 0x40u || pointer >= masterInfo.dataEnd || (pointer & 3u) != 0u) {
                ++fatal;
                details << "FATAL master Resource[] pointer outside LVZ data: row=" << i << " ptr=" << pointer << "\r\n";
            }
            if (unknown != 0u) {
                ++warnings;
                details << "WARN master Resource[] unknown/flags is nonzero: row=" << i << " value=" << unknown << "\r\n";
            }
            if (relocationFields.find(uint32_t(row)) == relocationFields.end()) {
                ++fatal;
                details << "FATAL master Resource[] pointer field missing from relocation table: row=" << i << " field=" << row << "\r\n";
            }
        }
    } else {
        ++warnings;
        details << "WARN master WRLD Resource[] table was not identified.\r\n";
    }

    uint64_t previousEntryEnd = 0;
    const StorylandArchiveEntry* previousEntry = nullptr;
    std::vector<const StorylandArchiveEntry*> sortedEntries;
    for (const auto& entry : reparsed.archiveEntries) sortedEntries.push_back(&entry);
    std::sort(sortedEntries.begin(), sortedEntries.end(), [](const auto* a, const auto* b) {
        if (a->byteOffset != b->byteOffset) return a->byteOffset < b->byteOffset;
        return a->index < b->index;
    });
    for (const auto* entry : sortedEntries) {
        ++checkedEntries;
        if (entry->byteOffset > reparsed.currentImgBytes.size() ||
            entry->byteSize > reparsed.currentImgBytes.size() - entry->byteOffset) {
            ++fatal;
            details << "FATAL archive entry outside IMG: " << entry->name << " offset=" << entry->byteOffset << " size=" << entry->byteSize << "\r\n";
        }
        if (entry->byteOffset < previousEntryEnd) {
            const bool entryIsWorldContainer = entry->chunkIdent == WRLD_IDENT || isAreaIdent(entry->chunkIdent);
            const bool previousIsWorldContainer = previousEntry != nullptr &&
                (previousEntry->chunkIdent == WRLD_IDENT || isAreaIdent(previousEntry->chunkIdent));
            // Retail LVZ metadata contains nested WRLD/AERA headers whose IMG
            // spans deliberately overlap their parent world allocation. This is
            // containment metadata, not two files colliding on disk.
            if (!(entryIsWorldContainer && previousIsWorldContainer)) {
                ++warnings;
                details << "WARN overlapping/reused archive allocation: " << entry->name << " starts=" << entry->byteOffset << " previous_end=" << previousEntryEnd << "\r\n";
            }
        }
        if (entry->byteOffset + entry->byteSize >= previousEntryEnd) {
            previousEntryEnd = entry->byteOffset + entry->byteSize;
            previousEntry = entry;
        }
    }

    std::set<uint32_t> resourceIds;
    std::set<uint64_t> resolvedPlacementMeshKeys;
    for (const StorylandWorldMesh& mesh : reparsed.worldMeshCache) {
        if (mesh.sectorIndex == 0xFFFFFFFFu) continue;
        resolvedPlacementMeshKeys.insert((uint64_t(mesh.sectorIndex) << 32) | uint64_t(mesh.resourceIndex));
    }
    // A placement may legally resolve through a sector row, master resource,
    // AERA resource, linked/nested container, or another exact structured RES
    // candidate.  Validation should test the final exact placement->mesh key,
    // not only whether the first-pass row scanner happened to decode that row.
    for (uint32_t resourceId : reparsed.masterMeshResourceIdCache) resourceIds.insert(resourceId);
    for (const auto& sector : reparsed.worldSectors) {
        ++checkedSectors;
        if (sector.imgOffset > reparsed.currentImgBytes.size() ||
            sector.byteSize > reparsed.currentImgBytes.size() - sector.imgOffset || sector.byteSize < 8u) {
            ++fatal;
            details << "FATAL WRLD sector outside IMG: sector=" << sector.sectorIndex << " offset=" << sector.imgOffset << " size=" << sector.byteSize << "\r\n";
        }
    }
    for (const auto& row : reparsed.imgResourceRowCache) {
        ++checkedRows;
        resourceIds.insert(row.resourceId);
        if (row.payloadOffset >= reparsed.currentImgBytes.size() ||
            row.payloadSize > reparsed.currentImgBytes.size() - row.payloadOffset) {
            ++fatal;
            details << "FATAL Resource[] payload outside IMG: RES=" << row.resourceId << " sector=" << row.sectorIndex << "\r\n";
        }
    }

    for (const auto& placement : reparsed.worldPlacements) {
        bool finite = std::isfinite(placement.boundX) && std::isfinite(placement.boundY) &&
                      std::isfinite(placement.boundZ) && std::isfinite(placement.boundRadius);
        for (float value : placement.matrix) finite = finite && std::isfinite(value);
        if (!finite || placement.boundRadius < 0.0f) {
            ++fatal;
            details << "FATAL non-finite WRLD placement: RES=" << placement.resourceIndex << " sector=" << placement.sectorIndex << "\r\n";
            continue;
        }
        const uint64_t placementMeshKey = (uint64_t(placement.sectorIndex) << 32) | uint64_t(placement.resourceIndex);
        if (resolvedPlacementMeshKeys.count(placementMeshKey) != 0u || resourceIds.count(placement.resourceIndex)) {
            ++placementLinks;
        } else {
            const StorylandResourceResolution* resolution = nullptr;
            for (const auto& candidate : reparsed.resourceResolutionCache) {
                if (candidate.sectorIndex == placement.sectorIndex && candidate.resourceId == placement.resourceIndex) {
                    resolution = &candidate;
                    break;
                }
            }
            if (resolution != nullptr && resolution->source == "external reference") {
                // Retail VCS WRLD sectors are allowed to reference models owned by
                // another streamed archive/global pool. Absence from this pair is
                // therefore not a broken LVZ->IMG link.
                ++externalPlacementLinks;
            } else {
                ++localUnsupportedPlacementLinks;
                ++warnings;
                details << "WARN local placement resource is present but not decoded as a mesh: RES="
                        << placement.resourceIndex << " sector=" << placement.sectorIndex << "\r\n";
            }
        }
    }

    std::set<std::pair<uint32_t, uint64_t>> seenMeshes;
    for (const auto& mesh : reparsed.worldMeshCache) {
        if (!seenMeshes.insert({mesh.resourceIndex, mesh.rawOffset}).second) continue;
        ++checkedMeshes;
        // The decoder recognizes retail's explicit 16-byte empty-geometry
        // sentinel. It is a valid empty resource, not a failed mesh decode.
        if (mesh.emptyGeometry && mesh.vertices.empty() && mesh.triangles.empty()) continue;
        if (mesh.vertices.empty() || mesh.triangles.empty()) {
            ++fatal;
            details << "FATAL empty parsed WRLD mesh: RES=" << mesh.resourceIndex << "\r\n";
            continue;
        }
        bool indicesOk = true;
        for (const auto& tri : mesh.triangles) {
            if (tri.a >= mesh.vertices.size() || tri.b >= mesh.vertices.size() || tri.c >= mesh.vertices.size()) {
                indicesOk = false;
                break;
            }
        }
        if (!indicesOk) {
            ++fatal;
            details << "FATAL triangle index outside vertex buffer: RES=" << mesh.resourceIndex << "\r\n";
        }

        std::vector<uint8_t> resourceBytes;
        std::string extractError;
        if (reparsed.extractWorldMeshResourceBytes(mesh.resourceIndex, resourceBytes, extractError) && !resourceBytes.empty()) {
            const StorylandDmaTlbReport dma = validateWorldPacketPayload(resourceBytes, 0u, resourceBytes.size(), "LVZ/IMG RES " + std::to_string(mesh.resourceIndex));
            if (dma.safe()) ++dmaSafeMeshes;
            else {
                ++fatal;
                details << "FATAL DMA/VIF/GIF range failure for RES=" << mesh.resourceIndex << "\r\n";
            }
            if (dma.vifStreams > 0u && dma.vifUnpacks > 0u) ++vifBackedMeshes;
        }
    }

    report =
        "Test LVZ/IMG Pair\r\n"
        "=================\r\n"
        "LVZ: " + std::filesystem::path(reparsed.currentLvzPath).u8string() + "\r\n"
        "IMG: " + std::filesystem::path(reparsed.currentImgPath).u8string() + "\r\n"
        "LVZ bytes (inflated): " + std::to_string(reparsed.currentLvzBytes.size()) + "\r\n"
        "IMG bytes: " + std::to_string(reparsed.currentImgBytes.size()) + "\r\n"
        "Archive entries checked: " + std::to_string(checkedEntries) + "\r\n"
        "WRLD sectors checked: " + std::to_string(checkedSectors) + "\r\n"
        "Resource[] rows checked: " + std::to_string(checkedRows) + "\r\n"
        "Master Resource[] rows checked: " + std::to_string(masterRowsChecked) + "\r\n"
        "Master Resource[] active rows: " + std::to_string(masterActiveRows) + "\r\n"
        "Master model resources detected: " + std::to_string(masterModelRows) + "\r\n"
        "Parsed mesh variants checked: " + std::to_string(checkedMeshes) + "\r\n"
        "Packet resources without decoded execution faults: " + std::to_string(dmaSafeMeshes) + "\r\n"
        "Resources with executed VIF UNPACK writes: " + std::to_string(vifBackedMeshes) + "\r\n"
        "Placement->local Resource links: " + std::to_string(placementLinks) + "\r\n"
        "External streamed placement refs: " + std::to_string(externalPlacementLinks) + "\r\n"
        "Local non-mesh/unsupported refs: " + std::to_string(localUnsupportedPlacementLinks) + "\r\n"
        "Warnings: " + std::to_string(warnings) + "\r\n"
        "Fatals: " + std::to_string(fatal) + "\r\n\r\n" + details.str();

    if (fatal != 0u) {
        errorMessage = report + "\r\nRESULT: FAIL - the pair is not safe for replacement testing.";
        return false;
    }
    report += "\r\nRESULT: PASS - structural ranges, WRLD links, geometry and declared packet streams have no decoded execution faults. Resident VU1 microcode, runtime inputs and unsupported VU instructions remain unverified; this result is not a complete PS2 hardware pass.";
    return true;
}



bool StorylandArchiveBrowser::changeWorldMeshResourceId(uint32_t oldResourceId, uint32_t newResourceId, std::string& report, std::string& errorMessage) {
    report.clear();
    if (!canEditWorldRecords(errorMessage)) return false;

    if (oldResourceId == newResourceId) {
        errorMessage = "Old and new resource ids are the same.";
        return false;
    }
    if (newResourceId > 0xFFFFu) {
        errorMessage = "New resource id must fit the 16-bit sGeomInstance resource id field.";
        return false;
    }
    if (currentImgBytes.empty() || currentLvzBytes.empty() || worldSectors.empty()) {
        errorMessage = "Open a retail LVZ+IMG pair before changing a mesh resource id.";
        return false;
    }
    for (const StorylandWorldMesh& mesh : worldMeshCache) {
        if (mesh.resourceIndex == newResourceId) {
            errorMessage = "The new resource id is already used by another parsed mesh. Choose an unused id to avoid merging unrelated Resource[] rows and placements.";
            return false;
        }
    }

    const std::vector<uint8_t> originalImgBytes = currentImgBytes;
    auto rollbackResourceId = [&]() {
        currentImgBytes = originalImgBytes;
        std::string ignored;
        rebuildParsedCaches(ignored);
    };

    uint32_t tableRowsChanged = 0;
    uint32_t placementRowsChanged = 0;

    for (const StorylandWorldSector& sector : worldSectors) {
        uint64_t cont = sector.imgOffset;
        uint64_t sectorEnd = std::min<uint64_t>(currentImgBytes.size(), sector.imgOffset + sector.byteSize);
        if (cont + 8 > sectorEnd) continue;

        uint32_t resourcesPointer = readU32(currentImgBytes, size_t(cont) + 0x00);
        uint32_t resourceCount = readU16(currentImgBytes, size_t(cont) + 0x04);
        if (resourceCount == 0 || resourceCount > 4096) continue;

        uint64_t listStart = cont + uint64_t(resourcesPointer) - 0x20ull;
        if (listStart < cont || listStart + uint64_t(resourceCount) * 8ull > sectorEnd) continue;

        for (uint32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
            uint64_t rowOffset64 = listStart + uint64_t(rowIndex) * 8ull;
            if (rowOffset64 + 8 > currentImgBytes.size()) continue;

            int32_t signedId = readI32(currentImgBytes, size_t(rowOffset64) + 0x00);
            if (signedId < 0) continue;
            if (uint32_t(signedId) != oldResourceId) continue;

            writeU32(currentImgBytes, size_t(rowOffset64) + 0x00, newResourceId);
            tableRowsChanged++;
        }
    }

    for (const StorylandWorldPlacement& placement : worldPlacements) {
        if (placement.resourceIndex != oldResourceId) continue;
        if (placement.imgOffset + 0x04 > currentImgBytes.size()) continue;

        writeU16(currentImgBytes, size_t(placement.imgOffset) + 0x02, uint16_t(newResourceId));
        placementRowsChanged++;
    }

    if (tableRowsChanged == 0 && placementRowsChanged == 0) {
        rollbackResourceId();
        errorMessage = "No sector Resource[] rows or placement rows used the selected resource id.";
        return false;
    }

    std::string rebuildError;
    if (!rebuildParsedCaches(rebuildError)) {
        rollbackResourceId();
        errorMessage = "Resource-id change was rejected and rolled back because the LVZ/IMG index could not be rebuilt: " + rebuildError;
        return false;
    }

    report =
        "Changed real sector mesh resource id\r\n"
        "Old id: " + std::to_string(oldResourceId) + "\r\n"
        "New id: " + std::to_string(newResourceId) + "\r\n"
        "Resource[] table rows changed: " + std::to_string(tableRowsChanged) + "\r\n"
        "sGeomInstance placement rows changed: " + std::to_string(placementRowsChanged) + "\r\n"
        "Right-click the archive tree to rebuild or overwrite the LVZ + IMG pair.";

    return true;
}






bool StorylandArchiveBrowser::addResourceBytes(
    const std::string& resourceName,
    const std::vector<uint8_t>& resourceBytes,
    std::string& report,
    std::string& errorMessage,
    uint32_t* addedResourceId,
    const std::string& preferredTextureName
) {
    report.clear();
    errorMessage.clear();
    if (addedResourceId != nullptr) *addedResourceId = 0xFFFFFFFFu;
    if (!canEditWorldRecords(errorMessage)) return false;

    if (currentImgKind != StorylandImgKind::LvzPair || currentLvzBytes.empty() || currentImgBytes.empty()) {
        errorMessage = "Add Resource is available for a loaded retail LVZ+IMG pair.";
        return false;
    }
    if (resourceBytes.size() < 0x20u) {
        errorMessage = "The selected file is too small to contain a Leeds resource.";
        return false;
    }
    if (resourceBytes.size() > 0x08000000u) {
        errorMessage = "The selected resource is too large.";
        return false;
    }

    const uint32_t ident = sourceChunkIdentOrMdl(resourceBytes);
    if (!knownChunkIdent(ident) || ident == WRLD_IDENT || isAreaIdent(ident) || ident == GTAG_IDENT) {
        errorMessage =
            "This file is not a supported loose LVZ/IMG resource.\r\n\r\n"
            "Add Resource accepts standalone Leeds MDL and XTX/CHK/TEX files and converts them into the runtime representation used by the loaded archive.";
        return false;
    }

    std::string cleanName = resourceName;
    if (cleanName.empty()) cleanName = std::string(labelForIdent(ident)) + extensionForIdent(ident);
    for (char& ch : cleanName) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (c < 0x20u || c >= 0x7fu || ch == '/' || ch == '\\' || ch == ':') ch = '_';
    }
    if (cleanName.size() > 95u) cleanName.resize(95u);

    // Loose CHK/XTX/TEX files must become master Resource[] texture objects.
    // Mainland LVZs normally do not contain standalone tex\0 chunk headers, so
    // cloning a chunk header is the wrong insertion model and is why Add Resource
    // used to fail with "no retail runtime texture chunk header".
    if (ident == TEX_IDENT) {
        LeedsTextureArchive sourceTextureArchive;
        std::string textureError;
        if (!sourceTextureArchive.loadFromMemory(resourceBytes, LeedsPlatform::Auto, textureError, L"added_texture.xtx")) {
            errorMessage = "The selected CHK/XTX/TEX could not be parsed: " + textureError;
            return false;
        }
        if (sourceTextureArchive.textures().empty()) {
            errorMessage = "The selected texture archive contains no textures.";
            return false;
        }

        auto normalizeTextureName = [](std::string value) {
            std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
                return char(std::tolower(ch));
            });
            const size_t slash = value.find_last_of("/\\");
            if (slash != std::string::npos) value.erase(0, slash + 1u);
            const size_t dot = value.find_last_of('.');
            if (dot != std::string::npos) value.resize(dot);
            std::string compact;
            compact.reserve(value.size());
            for (unsigned char ch : value) {
                if (std::isalnum(ch)) compact.push_back(char(ch));
            }
            return compact;
        };

        const std::string preferredKey = normalizeTextureName(preferredTextureName);
        size_t chosenTextureIndex = SIZE_MAX;
        long long chosenScore = (std::numeric_limits<long long>::min)();
        RgbaImage image;

        for (size_t textureIndex = 0; textureIndex < sourceTextureArchive.textures().size(); ++textureIndex) {
            RgbaImage candidateImage;
            std::string candidateError;
            if (!sourceTextureArchive.decodeTexture(textureIndex, candidateImage, candidateError)) continue;
            if (candidateImage.width <= 0 || candidateImage.height <= 0 ||
                candidateImage.rgba.size() != size_t(candidateImage.width) * size_t(candidateImage.height) * 4u) continue;

            const LeedsTextureEntry& candidateEntry = sourceTextureArchive.textures()[textureIndex];
            const std::string candidateKey = normalizeTextureName(candidateEntry.name);
            std::string candidateNameLower = candidateEntry.name;
            std::transform(candidateNameLower.begin(), candidateNameLower.end(), candidateNameLower.begin(), [](unsigned char ch) {
                return char(std::tolower(ch));
            });

            long long score = 0;
            if (!preferredKey.empty()) {
                if (candidateKey == preferredKey) score += 1000000000000LL;
                else if (!candidateKey.empty() &&
                         (candidateKey.find(preferredKey) != std::string::npos || preferredKey.find(candidateKey) != std::string::npos)) {
                    score += 500000000000LL;
                }
            }
            if (candidateNameLower.find("basecolor") != std::string::npos ||
                candidateNameLower.find("base_color") != std::string::npos ||
                candidateNameLower.find("diffuse") != std::string::npos ||
                candidateNameLower.find("albedo") != std::string::npos) {
                score += 1000000000LL;
            }
            if (candidateNameLower.find("emissive") != std::string::npos ||
                candidateNameLower.find("normal") != std::string::npos ||
                candidateNameLower.find("rough") != std::string::npos ||
                candidateNameLower.find("metal") != std::string::npos ||
                candidateNameLower.find("specular") != std::string::npos ||
                candidateNameLower.find("mask") != std::string::npos) {
                score -= 100000000LL;
            }

            const size_t pixelCount = candidateImage.rgba.size() / 4u;
            const size_t sampleStep = std::max<size_t>(1u, pixelCount / 4096u);
            uint8_t firstR = candidateImage.rgba[0];
            uint8_t firstG = candidateImage.rgba[1];
            uint8_t firstB = candidateImage.rgba[2];
            uint8_t firstA = candidateImage.rgba[3];
            size_t variedPixels = 0u;
            size_t visiblePixels = 0u;
            for (size_t pixel = 0; pixel < pixelCount; pixel += sampleStep) {
                const size_t base = pixel * 4u;
                const uint8_t r = candidateImage.rgba[base + 0u];
                const uint8_t g = candidateImage.rgba[base + 1u];
                const uint8_t b = candidateImage.rgba[base + 2u];
                const uint8_t a = candidateImage.rgba[base + 3u];
                if (r != firstR || g != firstG || b != firstB || a != firstA) ++variedPixels;
                if (a > 8u) ++visiblePixels;
            }
            score += static_cast<long long>(variedPixels) * 1000LL + static_cast<long long>(visiblePixels);
            score += static_cast<long long>(candidateImage.width) * static_cast<long long>(candidateImage.height) / 1024LL;

            if (chosenTextureIndex == SIZE_MAX || score > chosenScore) {
                chosenTextureIndex = textureIndex;
                chosenScore = score;
                image = std::move(candidateImage);
            }
        }

        if (chosenTextureIndex == SIZE_MAX) {
            errorMessage = "None of the textures in the selected archive could be decoded.";
            return false;
        }
        const LeedsTextureEntry& sourceEntry = sourceTextureArchive.textures()[chosenTextureIndex];

        auto isPowerOfTwo = [](int value) {
            return value > 0 && (value & (value - 1)) == 0;
        };
        auto integerLog2 = [](int value) {
            uint32_t power = 0u;
            while ((1u << power) < uint32_t(value) && power < 31u) ++power;
            return power;
        };
        if (!isPowerOfTwo(image.width) || !isPowerOfTwo(image.height) || image.width > 2048 || image.height > 2048) {
            errorMessage = "Runtime WRLD textures must use power-of-two dimensions up to 2048x2048.";
            return false;
        }

        const uint8_t targetBpp = sourceEntry.bpp == 4u ? 4u : 8u;
        std::vector<uint8_t> raster;
        std::vector<uint8_t> palette;
        if (!leedsEncodeCanonicalPs2TextureBlock(image, targetBpp, false, raster, palette, textureError)) {
            errorMessage = "The texture could not be encoded for the PS2 WRLD runtime: " + textureError;
            return false;
        }

        StorylandMasterResourceTableInfo masterInfo;
        if (!locateMasterResourceTable(currentLvzBytes, masterInfo)) {
            errorMessage = "Storyland could not locate the master WRLD Resource[] table for the texture resource.";
            return false;
        }

        std::set<uint32_t> globallyUsedResourceIds;
        for (const StorylandWorldPlacement& placement : worldPlacements) globallyUsedResourceIds.insert(placement.resourceIndex);
        for (const StorylandImgResourceRow& row : imgResourceRowCache) globallyUsedResourceIds.insert(row.resourceId);
        for (const StorylandWorldMesh& mesh : worldMeshCache) globallyUsedResourceIds.insert(mesh.resourceIndex);
        for (const StorylandDirectTextureResource& texture : directTextureCache) {
            if (texture.materialId >= 0) globallyUsedResourceIds.insert(uint32_t(texture.materialId));
        }
        for (const StorylandWorldSector& sector : worldSectors) {
            const uint64_t cont = sector.imgOffset;
            const uint64_t sectorEnd = std::min<uint64_t>(currentImgBytes.size(), sector.imgOffset + sector.byteSize);
            if (cont + 8ull > sectorEnd) continue;
            const uint32_t resourcesPointer = readU32(currentImgBytes, size_t(cont) + 0u);
            const uint32_t resourceCount = readU16(currentImgBytes, size_t(cont) + 4u);
            if (resourceCount == 0u || resourceCount > 4096u) continue;
            const uint64_t listStart = cont + uint64_t(resourcesPointer) - 0x20ull;
            if (listStart < cont || listStart >= sectorEnd) continue;
            if (listStart + uint64_t(resourceCount) * 8ull <= sectorEnd) {
                for (uint32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
                    const int32_t id = readI32(currentImgBytes, size_t(listStart + uint64_t(rowIndex) * 8ull));
                    if (id >= 0 && uint32_t(id) < masterInfo.count) globallyUsedResourceIds.insert(uint32_t(id));
                }
            }
            if (listStart + uint64_t(resourceCount) * 12ull <= sectorEnd) {
                for (uint32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
                    const size_t row = size_t(listStart + uint64_t(rowIndex) * 12ull);
                    for (size_t field : {size_t(0), size_t(4), size_t(8)}) {
                        const uint32_t id = readU32(currentImgBytes, row + field);
                        if (id < masterInfo.count) globallyUsedResourceIds.insert(id);
                    }
                }
            }
        }

        uint32_t resourceId = 0xFFFFFFFFu;
        for (uint32_t i = masterInfo.count; i > 0u; --i) {
            const uint32_t candidate = i - 1u;
            if (candidate <= 1u || globallyUsedResourceIds.find(candidate) != globallyUsedResourceIds.end()) continue;
            const size_t row = size_t(masterInfo.tableOffset) + size_t(candidate) * masterInfo.stride;
            const uint32_t pointer = readWorldPointer(currentLvzBytes, row,masterInfo.stride==24u);
            const uint32_t id = masterInfo.stride == 8u ? 0xFFFFFFFFu : readU32(currentLvzBytes, row + 8u);
            if (pointer == 0u && id == 0xFFFFFFFFu) {
                resourceId = candidate;
                break;
            }
        }
        if (resourceId == 0xFFFFFFFFu) {
            errorMessage = "The master WRLD Resource[] table has no unused slot for another texture resource.";
            return false;
        }

        const bool lcsRuntime = masterInfo.stride == 8u;
        const uint32_t rasterPointerField = lcsRuntime ? 0u : 8u;
        std::vector<uint8_t> runtimePayload(lcsRuntime ? 8u : 16u, 0u);
        if (!lcsRuntime) writeU32(runtimePayload, 0x00u, 0xCCCCCCCCu);
        const uint16_t runtimeWidth = uint16_t(targetBpp == 4u ? std::max(1, image.width / 2) : image.width);
        if (!lcsRuntime) writeU16(runtimePayload, 0x04u, runtimeWidth);
        if (!lcsRuntime) writeU16(runtimePayload, 0x06u, targetBpp == 4u ? uint16_t(0xC045u) : uint16_t(0xC025u));
        // Payload-local pointer; appendPayloadToMasterResourceSlot converts this
        // to the absolute decompressed-LVZ address and adds the relocation.
        writeU32(runtimePayload, rasterPointerField, uint32_t(runtimePayload.size()));
        const uint32_t runtimeFlags =
            (integerLog2(image.width) & 0x3Fu) |
            ((integerLog2(image.height) & 0x3Fu) << 6u) |
            ((uint32_t(targetBpp) & 0x3Fu) << 12u) |
            (1u << 20u);
        writeU32(runtimePayload, lcsRuntime ? 4u : 12u, runtimeFlags);
        runtimePayload.insert(runtimePayload.end(), raster.begin(), raster.end());
        runtimePayload.insert(runtimePayload.end(), palette.begin(), palette.end());
        while ((runtimePayload.size() & 0x0Fu) != 0u) runtimePayload.push_back(0u);

        const std::vector<uint8_t> originalLvzBytes = currentLvzBytes;
        const auto originalMasterNames = masterResourceNameOverrides;
        auto rollback = [&]() {
            currentLvzBytes = originalLvzBytes;
            masterResourceNameOverrides = originalMasterNames;
            std::string ignored;
            rebuildParsedCaches(ignored);
        };

        uint32_t payloadOffset = 0u;
        if (!appendPayloadToMasterResourceSlot(currentLvzBytes, resourceId, runtimePayload, payloadOffset, errorMessage, {rasterPointerField})) {
            rollback();
            return false;
        }

        std::vector<std::pair<uint32_t, uint32_t>> sectorRows;
        const bool haveRows = readSectorRowsFromLvz(currentLvzBytes, sectorRows);
        const int gameRows = haveRows ? detectWorldGameRowCount(sectorRows.size()) : 37;
        const std::string canonicalName = "texture" + std::to_string(resourceId) + (gameRows == 47 ? ".chk" : ".xtx");
        masterResourceNameOverrides[resourceId] = canonicalName;

        std::string rebuildError;
        if (!rebuildParsedCaches(rebuildError)) {
            rollback();
            errorMessage = "The new texture was rolled back because the LVZ/IMG caches could not be rebuilt: " + rebuildError;
            return false;
        }

        const StorylandDirectTextureResource* verified = nullptr;
        for (const StorylandDirectTextureResource& texture : directTextureCache) {
            if (texture.materialId == int32_t(resourceId)) {
                verified = &texture;
                break;
            }
        }
        if (verified == nullptr || verified->width != image.width || verified->height != image.height || verified->bpp != int(targetBpp)) {
            rollback();
            errorMessage = "The new texture Resource[] payload could not be rediscovered with the same dimensions and BPP, so the edit was rolled back.";
            return false;
        }

        std::string validationReport;
        std::string validationError;
        if (!validateLvzImgPair(validationReport, validationError)) {
            rollback();
            errorMessage = "The new texture failed the LVZ/IMG check and was rolled back.\r\n\r\n" + validationError;
            return false;
        }

        if (addedResourceId != nullptr) *addedResourceId = resourceId;
        std::ostringstream message;
        message << "Texture added\r\n\r\n"
                << "Name: " << canonicalName << "\r\n"
                << "Resource ID: " << resourceId << "\r\n"
                << "Source texture: " << sourceEntry.name << "\r\n"
                << "Size: " << image.width << " x " << image.height << "\r\n"
                << "Format: " << int(targetBpp) << "bpp\r\n"
                << "Archive check: Passed";
        report = message.str();
        return true;
    }

    // SimpleModel MDLs are not stored as standalone ldm\0 files inside a WRLD
    // Resource[] table.  Retail LVZ files store an sBuildingGeometry-style
    // material/VIF payload and Resource[] points directly at that payload.  The
    // standalone 0x20-byte MDL header, relocation table and sector padding must
    // therefore be discarded and the model geometry converted first.
    if (ident == MDL_IDENT) {
        StorylandModelFile sourceModel;
        std::string modelError;
        if (!sourceModel.loadFromMemory(resourceBytes, L"added_resource.mdl", modelError)) {
            errorMessage = "The selected MDL could not be parsed as a Leeds model: " + modelError;
            return false;
        }
        if (sourceModel.modelKind() != StorylandModelKind::SimpleModel) {
            errorMessage =
                "Add Resource converts world SimpleModel MDLs into WRLD Resource[] geometry.\r\n"
                "Detected model kind: " + sourceModel.modelKindName() + ".\r\n"
                "PED, cutscene and vehicle MDLs are not world sBuildingGeometry resources.";
            return false;
        }
        if (sourceModel.previewTriangles().empty() || sourceModel.previewPoints().empty()) {
            errorMessage = "The selected SimpleModel has no parseable render geometry.";
            return false;
        }

        StorylandMasterResourceTableInfo masterInfo;
        if (!locateMasterResourceTable(currentLvzBytes, masterInfo)) {
            errorMessage =
                "Storyland could not locate the retail master WRLD Resource[] table. "
                "The model was not inserted because inventing a standalone MDL chunk here is not runtime-correct.";
            return false;
        }

        std::set<uint32_t> globallyUsedResourceIds;
        for (const StorylandWorldPlacement& placement : worldPlacements) globallyUsedResourceIds.insert(placement.resourceIndex);
        for (const StorylandImgResourceRow& row : imgResourceRowCache) globallyUsedResourceIds.insert(row.resourceId);
        for (const StorylandWorldMesh& mesh : worldMeshCache) globallyUsedResourceIds.insert(mesh.resourceIndex);
        for (const StorylandDirectTextureResource& texture : directTextureCache) {
            if (texture.materialId >= 0) globallyUsedResourceIds.insert(uint32_t(texture.materialId));
        }

        // Reserve every resource id that appears in a sector Resource[] table,
        // not only ids currently referenced by a placement.  Unplaced sector
        // resources still occupy the global RES namespace and reusing one would
        // make the new master resource collide with retail data.
        for (const StorylandWorldSector& sector : worldSectors) {
            const uint64_t cont = sector.imgOffset;
            const uint64_t sectorEnd = std::min<uint64_t>(currentImgBytes.size(), sector.imgOffset + sector.byteSize);
            if (cont + 8ull > sectorEnd) continue;
            const uint32_t resourcesPointer = readU32(currentImgBytes, size_t(cont) + 0u);
            const uint32_t resourceCount = readU16(currentImgBytes, size_t(cont) + 4u);
            if (resourceCount == 0u || resourceCount > 4096u) continue;
            const uint64_t listStart = cont + uint64_t(resourcesPointer) - 0x20ull;
            if (listStart < cont || listStart >= sectorEnd) continue;

            if (listStart + uint64_t(resourceCount) * 8ull <= sectorEnd) {
                for (uint32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
                    const uint64_t row = listStart + uint64_t(rowIndex) * 8ull;
                    const int32_t id = readI32(currentImgBytes, size_t(row));
                    if (id >= 0 && uint32_t(id) < masterInfo.count) globallyUsedResourceIds.insert(uint32_t(id));
                }
            }
            if (listStart + uint64_t(resourceCount) * 12ull <= sectorEnd) {
                for (uint32_t rowIndex = 0; rowIndex < resourceCount; ++rowIndex) {
                    const uint64_t row = listStart + uint64_t(rowIndex) * 12ull;
                    const uint32_t a = readU32(currentImgBytes, size_t(row) + 0u);
                    const uint32_t b = readU32(currentImgBytes, size_t(row) + 4u);
                    const uint32_t c = readU32(currentImgBytes, size_t(row) + 8u);
                    if (a < masterInfo.count) globallyUsedResourceIds.insert(a);
                    if (b < masterInfo.count) globallyUsedResourceIds.insert(b);
                    if (c < masterInfo.count) globallyUsedResourceIds.insert(c);
                }
            }
        }

        uint32_t resourceId = 0xFFFFFFFFu;
        for (uint32_t i = masterInfo.count; i > 0u; --i) {
            const uint32_t candidate = i - 1u;
            if (candidate <= 1u) continue; // retail keeps the first ids special/empty in several archives
            if (globallyUsedResourceIds.find(candidate) != globallyUsedResourceIds.end()) continue;
            const size_t row = size_t(masterInfo.tableOffset) + size_t(candidate) * masterInfo.stride;
            const uint32_t pointer = readWorldPointer(currentLvzBytes, row,masterInfo.stride==24u);
            const uint32_t id = masterInfo.stride == 8u ? 0xFFFFFFFFu : readU32(currentLvzBytes, row + 8u);
            if (pointer == 0u && id == 0xFFFFFFFFu) {
                resourceId = candidate;
                break;
            }
        }
        if (resourceId == 0xFFFFFFFFu) {
            errorMessage =
                "The master WRLD Resource[] table has no unused retail slot. "
                "Storyland will not enlarge/relocate the table until that layout is proven for this archive.";
            return false;
        }

        // A loose MDL carries texture names rather than WRLD Resource[] texture
        // ids.  Keep the geometry valid and use texture id 0 until a texture
        // resource/binding is explicitly supplied; do not copy file-local MDL
        // material pointers into the WRLD payload.
        std::vector<uint8_t> convertedPayload;
        if (!buildWorldSectorMeshPayloadFromLeedsChunk(resourceBytes, 0u, convertedPayload, masterInfo.stride == 8u ? 22u : 24u)) {
            errorMessage =
                "Storyland parsed the SimpleModel but could not convert its Leeds strip data into the retail WRLD Resource[] mesh payload.";
            return false;
        }

        StorylandWorldMesh convertedMesh;
        if (!parseWorldOverlayMesh(convertedPayload, 0u, convertedPayload.size(), 0xFFFFFFFFu, resourceId, convertedMesh) ||
            convertedMesh.vertices.empty() || convertedMesh.triangles.empty()) {
            errorMessage = "The generated WRLD model resource failed its geometry round-trip check.";
            return false;
        }

        const StorylandDmaTlbReport dmaPreflight = validateWorldPacketPayload(
            convertedPayload, 0u, convertedPayload.size(),
            "added master WRLD resource " + std::to_string(resourceId)
        );
        if (!dmaPreflight.safe() || dmaPreflight.vifStreams == 0u || dmaPreflight.vifUnpacks == 0u) {
            errorMessage =
                "The converted model failed the PS2 DMA/VIF structural preflight and was not inserted.\r\n\r\n" +
                dmaPreflight.text();
            return false;
        }

        const std::vector<uint8_t> originalLvzBytes = currentLvzBytes;
        const auto originalMasterNames = masterResourceNameOverrides;
        auto rollback = [&]() {
            currentLvzBytes = originalLvzBytes;
            masterResourceNameOverrides = originalMasterNames;
            std::string ignored;
            rebuildParsedCaches(ignored);
        };

        uint32_t payloadOffset = 0u;
        if (!appendPayloadToMasterResourceSlot(currentLvzBytes, resourceId, convertedPayload, payloadOffset, errorMessage)) {
            rollback();
            return false;
        }
        masterResourceNameOverrides[resourceId] = "model" + std::to_string(resourceId) + ".mdl";

        std::string rebuildError;
        if (!rebuildParsedCaches(rebuildError)) {
            rollback();
            errorMessage = "The converted model was rolled back because the edited LVZ could not be rebuilt: " + rebuildError;
            return false;
        }

        StorylandMasterResourceTableInfo rebuiltInfo;
        size_t rebuiltRow = 0u;
        uint32_t rebuiltPointer = 0u;
        if (!masterResourceRow(currentLvzBytes, resourceId, rebuiltInfo, rebuiltRow, rebuiltPointer) ||
            rebuiltPointer != payloadOffset) {
            rollback();
            errorMessage = "The converted model was rolled back because its Resource[] pointer did not survive the rebuild.";
            return false;
        }
        const size_t payloadEnd = masterResourcePayloadEnd(currentLvzBytes, rebuiltInfo, rebuiltPointer);
        StorylandWorldMesh verificationMesh;
        size_t descriptorOffset = rebuiltPointer;
        if (!parseWorldOverlayMeshNear(currentLvzBytes, rebuiltPointer, payloadEnd, 0xFFFFFFFFu,
                                       resourceId, verificationMesh, descriptorOffset) ||
            verificationMesh.vertices.empty() || verificationMesh.triangles.empty()) {
            rollback();
            errorMessage = "The converted model was rolled back because the new master Resource[] payload no longer parsed as geometry.";
            return false;
        }

        std::string validationReport;
        std::string validationError;
        if (!validateLvzImgPair(validationReport, validationError)) {
            rollback();
            errorMessage = "The converted model failed Test LVZ/IMG Pair and was rolled back.\r\n\r\n" + validationError;
            return false;
        }

        if (addedResourceId != nullptr) *addedResourceId = resourceId;
        std::ostringstream message;
        message << "Model added\r\n\r\n"
                << "Name: model" << resourceId << ".mdl\r\n"
                << "Resource ID: " << resourceId << "\r\n"
                << "Vertices: " << verificationMesh.vertices.size() << "\r\n"
                << "Triangles: " << verificationMesh.triangles.size() << "\r\n"
                << "Texture: not assigned yet\r\n"
                << "Placement: not placed yet\r\n"
                << "Archive check: Passed\r\n\r\n"
                << "Use Place Resource to put the model in the world.";
        report = message.str();
        return true;
    }

    // Texture archives still use their LVZ/IMG chunk representation here.  The
    // model path above deliberately does not pass through this code because a
    // SimpleModel Resource[] object is not an ldm\0 chunk at runtime.
    std::string cleanLower = cleanName;
    std::transform(cleanLower.begin(), cleanLower.end(), cleanLower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    for (const StorylandArchiveEntry& entry : archiveEntries) {
        std::string existing = entry.name;
        std::transform(existing.begin(), existing.end(), existing.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (existing == cleanLower) {
            errorMessage = "An archive resource with this name already exists: " + cleanName;
            return false;
        }
    }

    std::vector<uint8_t> newHeader;
    for (const StorylandArchiveEntry& entry : archiveEntries) {
        if (!entry.usesLvzChunkHeader || entry.chunkIdent != ident) continue;
        if (entry.lvzHeaderOffset + 0x20u > currentLvzBytes.size()) continue;
        newHeader.assign(
            currentLvzBytes.begin() + entry.lvzHeaderOffset,
            currentLvzBytes.begin() + entry.lvzHeaderOffset + 0x20u);
        break;
    }
    if (newHeader.empty()) {
        errorMessage =
            std::string("This LVZ does not contain a retail runtime ") + labelForIdent(ident) +
            " chunk header that Storyland can use as a safe template.";
        return false;
    }

    std::vector<uint8_t> newPayload = sourceChunkPayloadForLvzStyle(resourceBytes);
    if (newPayload.empty()) {
        errorMessage = "The selected resource resolves to an empty IMG payload.";
        return false;
    }

    const size_t imgAlignment = 2048u;
    const size_t oldImgSize = currentImgBytes.size();
    const size_t payloadOffset = (oldImgSize + imgAlignment - 1u) & ~(imgAlignment - 1u);
    if (payloadOffset > uint32_t(-1) || newPayload.size() > uint32_t(-1) - payloadOffset) {
        errorMessage = "The resulting IMG offset would exceed the 32-bit Leeds resource address space.";
        return false;
    }

    const size_t oldLvzSize = currentLvzBytes.size();
    const size_t headerOffset = (oldLvzSize + 3u) & ~size_t(3u);

    const std::vector<uint8_t> originalLvzBytes = currentLvzBytes;
    const std::vector<uint8_t> originalImgBytes = currentImgBytes;
    const auto originalNameOverrides = archiveNameOverrides;
    archiveNameOverrides[uint64_t(payloadOffset)] = cleanName;
    auto rollback = [&]() {
        currentLvzBytes = originalLvzBytes;
        currentImgBytes = originalImgBytes;
        archiveNameOverrides = originalNameOverrides;
        std::string ignored;
        rebuildParsedCaches(ignored);
    };

    currentImgBytes.resize(payloadOffset, 0u);
    currentImgBytes.insert(currentImgBytes.end(), newPayload.begin(), newPayload.end());
    const size_t paddedImgEnd = (currentImgBytes.size() + imgAlignment - 1u) & ~(imgAlignment - 1u);
    currentImgBytes.resize(paddedImgEnd, 0u);

    currentLvzBytes.resize(headerOffset, 0u);
    writeU32(newHeader, 0x00u, ident);
    writeU32(newHeader, 0x08u, uint32_t(newPayload.size() + 0x20u));
    writeU32(newHeader, 0x18u, uint32_t(payloadOffset));
    currentLvzBytes.insert(currentLvzBytes.end(), newHeader.begin(), newHeader.end());

    if (currentLvzBytes.size() >= 0x10u) {
        const uint32_t logicalLvzSize = uint32_t(std::min<size_t>(currentLvzBytes.size(), uint32_t(-1)));
        const uint32_t oldTopFileSize = readU32(currentLvzBytes, 0x08u);
        const uint32_t oldTopDataSize = readU32(currentLvzBytes, 0x0Cu);
        if (oldTopFileSize >= 0x20u && oldTopFileSize <= oldLvzSize + 0x1000u)
            writeU32(currentLvzBytes, 0x08u, logicalLvzSize);
        if (oldTopDataSize >= 0x20u && oldTopDataSize <= oldLvzSize + 0x1000u)
            writeU32(currentLvzBytes, 0x0Cu, logicalLvzSize);
    }

    std::string rebuildError;
    if (!rebuildParsedCaches(rebuildError)) {
        rollback();
        errorMessage = "The resource was not added because the rebuilt LVZ/IMG index failed validation: " + rebuildError;
        return false;
    }

    const StorylandArchiveEntry* added = nullptr;
    for (const StorylandArchiveEntry& entry : archiveEntries) {
        if (entry.byteOffset == payloadOffset && entry.chunkIdent == ident) {
            added = &entry;
            break;
        }
    }
    if (!added || added->byteSize != newPayload.size()) {
        rollback();
        errorMessage = "The resource was not added because Storyland could not recover the new LVZ chunk after rebuilding the archive index.";
        return false;
    }

    std::string validationReport;
    std::string validationError;
    if (!validateLvzImgPair(validationReport, validationError)) {
        rollback();
        errorMessage = "The new resource failed LVZ/IMG validation and was rolled back: " + validationError;
        return false;
    }

    std::ostringstream message;
    message << "Added resource: " << cleanName << "\r\n"
            << "Type: " << labelForIdent(ident) << "\r\n"
            << "LVZ header offset: 0x" << std::hex << std::uppercase << headerOffset << std::dec << "\r\n"
            << "IMG offset: " << payloadOffset << "\r\n"
            << "Payload: " << newPayload.size() << " bytes\r\n"
            << "IMG sector: " << (payloadOffset / 2048u) << "\r\n\r\n"
            << "The archive pair is modified in memory. Use Overwrite Current LVZ + IMG or Rebuild LVZ + IMG As to write it.";
    report = message.str();
    currentImgSize = currentImgBytes.size();
    return true;
}

bool StorylandArchiveBrowser::saveLvzImgPair(const std::wstring& lvzPath, const std::wstring& imgPath, bool compressLvz, std::string& errorMessage) const {
    if (pspWorldMeshPreview) {
        errorMessage = "The PSP world replacement is a live preview and cannot be saved. "
            "Reload the archive to discard the preview before rebuilding.";
        return false;
    }
    if (currentLvzBytes.empty() || currentImgBytes.empty()) {
        errorMessage = "No LVZ+IMG pair is loaded.";
        return false;
    }

    std::vector<uint8_t> lvzOut;
    if (compressLvz) {
        if (!deflateLvzBytes(currentLvzBytes, lvzOut, errorMessage)) return false;
        std::vector<uint8_t> roundTrip;
        if (!inflateLvzBytes(lvzOut, roundTrip, errorMessage)) {
            errorMessage = "Compressed LVZ round-trip check failed.\r\n" + errorMessage;
            return false;
        }
        if (roundTrip != currentLvzBytes) {
            errorMessage = "Compressed LVZ round-trip check failed: inflated bytes differ from the edited LVZ.";
            return false;
        }
    } else {
        lvzOut = currentLvzBytes;
    }

    if (!storylandWriteFilesTransaction({
            {std::filesystem::path(lvzPath), &lvzOut},
            {std::filesystem::path(imgPath), &currentImgBytes}
        }, errorMessage)) {
        errorMessage = "LVZ+IMG transaction failed; existing pair was restored.\r\n" + errorMessage;
        return false;
    }
    return true;
}

bool StorylandArchiveBrowser::overwriteCurrentLvzImgPair(bool compressLvz, std::string& errorMessage) const {
    if (currentLvzPath.empty() || currentImgPath.empty()) {
        errorMessage = "No current LVZ+IMG paths are loaded.";
        return false;
    }
    return saveLvzImgPair(currentLvzPath, currentImgPath, compressLvz, errorMessage);
}


bool StorylandArchiveBrowser::findEntryByStemAndExtension(const std::wstring& stem, const std::initializer_list<std::wstring>& extensions, size_t& outIndex) const {
    std::wstring stemLower = lowerWide(stem);

    for (size_t i = 0; i < archiveEntries.size(); ++i) {
        std::wstring wideName(archiveEntries[i].name.begin(), archiveEntries[i].name.end());
        std::wstring nameStem = lowerWide(getFileStemPart(wideName));
        if (nameStem != stemLower) continue;

        std::wstring ext = getExtensionLower(wideName);
        for (const auto& wanted : extensions) {
            if (ext == lowerWide(wanted)) {
                outIndex = i;
                return true;
            }
        }
    }

    return false;
}

bool StorylandArchiveBrowser::findMobileLcsTextureDictionaryForEntry(size_t modelEntryIndex, size_t& outTextureEntryIndex) const {
    if (modelEntryIndex >= archiveEntries.size()) return false;
    const StorylandArchiveEntry& modelEntry = archiveEntries[modelEntryIndex];
    if (modelEntry.chunkIdent != 0x10u || modelEntry.byteOffset >= currentImgBytes.size()) return false;

    size_t available = currentImgBytes.size() - size_t(modelEntry.byteOffset);
    size_t modelSize = size_t(std::min<uint64_t>(modelEntry.byteSize, uint64_t(available)));
    size_t clumpSize = 0u;
    if (mobileLcsRawClumpAt(currentImgBytes, size_t(modelEntry.byteOffset), clumpSize)) {
        modelSize = std::min(modelSize, clumpSize);
    }

    std::vector<std::string> hints = mobileLcsTextureNameHintsFromClump(
        currentImgBytes,
        size_t(modelEntry.byteOffset),
        modelSize
    );

    std::string modelStem = modelEntry.name;
    size_t dot = modelStem.find_last_of('.');
    if (dot != std::string::npos) modelStem.resize(dot);
    modelStem = mobileLcsTextureMatchKey(std::move(modelStem));

    if(hasClassicDirContext()&&!modelStem.empty()) {
        for(size_t index=0;index<archiveEntries.size();++index) {
            const auto& candidate=archiveEntries[index];
            if(candidate.chunkIdent!=0x16u)continue;
            std::string stem=candidate.name;
            const auto extension=stem.find_last_of('.');
            if(extension!=std::string::npos)stem.resize(extension);
            if(mobileLcsTextureMatchKey(std::move(stem))==modelStem) {
                outTextureEntryIndex=index;return true;
            }
        }
    }
    if(hints.empty())return false;

    int bestScore = 0;
    size_t bestIndex = 0u;
    for (size_t entryIndex = 0u; entryIndex < archiveEntries.size(); ++entryIndex) {
        const StorylandArchiveEntry& candidate = archiveEntries[entryIndex];
        if (candidate.chunkIdent != 0x16u || candidate.textureNames.empty()) continue;

        int score = 0;
        for (const std::string& rawTextureName : candidate.textureNames) {
            std::string textureName = mobileLcsTextureMatchKey(rawTextureName);
            std::string textureLoose = mobileLcsTextureLooseKey(rawTextureName);

            if (!modelStem.empty()) {
                if (textureName == modelStem) score += 50000;
                else if (textureName.find(modelStem) != std::string::npos) score += 12000;
            }

            for (const std::string& rawHint : hints) {
                std::string hint = mobileLcsTextureMatchKey(rawHint);
                std::string hintLoose = mobileLcsTextureLooseKey(rawHint);
                if (hint.empty()) continue;

                if (textureName == hint) score += 100000;
                else if (!hintLoose.empty() && textureLoose == hintLoose) score += 60000;
                else if (hint.size() >= 5u && textureName.find(hint) != std::string::npos) score += 12000;
                else if (textureName.size() >= 5u && hint.find(textureName) != std::string::npos) score += 8000;
            }
        }

        if (score > bestScore) {
            bestScore = score;
            bestIndex = entryIndex;
        }
    }

    if (bestScore <= 0) return false;
    outTextureEntryIndex = bestIndex;
    return true;
}

const std::vector<uint8_t>& StorylandArchiveBrowser::lvzBytes() const { return currentLvzBytes; }
const std::vector<uint8_t>& StorylandArchiveBrowser::imgBytes() const { return currentImgBytes; }
