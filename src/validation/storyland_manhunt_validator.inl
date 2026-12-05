// Manhunt 2 uses PMLC relocation records, not the Stories MDL container.
// Offsets in this file refer to the decompressed resource.
class StorylandManhuntSourceCheck {
public:
    StorylandManhuntSourceCheck(StorylandModelIntegrityReport& output,
                              const std::vector<uint8_t>& input)
        : report(output), bytes(input) {}

    void run() {
        report.manhuntChecked = true;
        report.manhuntProfile = "Manhunt 2 (unrecognized layout)";
        report.vertices = report.triangles = report.bones = 0;
        if (!header()) return;
        if (std::memcmp(bytes.data(), "DLRW", 4) == 0) {
            limited(0, "Manhunt 2 BSP: relocation records checked; world sector geometry is not fully checked.");
            return;
        }
        if (!fits(0x20, 8)) { fail(0x20, "Missing PMLC clump list."); return; }
        const auto first = pointer(0x20, 16, "First clump", true);
        const auto last = pointer(0x24, 16, "Last clump", true);
        if (!first || !last) return;
        size_t entry = first, previous = 0x20;
        std::set<size_t> entries;
        while (entry) {
            if (entry < 0x30 || !fits(entry, 16) || !entries.insert(entry).second) {
                fail(entry, "Invalid or cyclic PMLC clump list."); break;
            }
            if (u32(entry + 4) != previous) fail(entry + 4, "Clump previous link does not match list order.");
            pointer(entry + 4, 4, "Clump previous link", true);
            const auto body = pointer(entry + 8, 28, "Clump body", true);
            if (u32(entry + 12)) stringPointer(entry + 12, "Clump name", false);
            if (body) clump(body);
            ++report.manhuntClumps;
            const auto next = pointer(entry, 4, "Clump next link", true);
            if (entry == last) {
                if (next != 0x20) fail(entry, "Last clump does not return to the list sentinel.");
                break;
            }
            previous = entry;
            entry = next;
        }
        if (!entries.count(last)) fail(0x24, "Clump list ended before its declared last entry.");
        if (!report.manhuntObjects) fail(0x20, "No PMLC mesh objects were found.");
        if (!report.vertices) limited(0, "No supported vertex buffer was fully checked.");
        if (platforms.size() > 1) fail(0, "PMLC contains conflicting geometry platforms.");
        if (platforms.size() == 1) report.manhuntProfile = *platforms.begin();

        if (platforms.count("Manhunt 2 PS2"))
            limited(0, "PS2 DMA and VIF packet storage checked; external VU1 execution is not checked.");
    }

private:
    StorylandModelIntegrityReport& report;
    const std::vector<uint8_t>& bytes;
    size_t end = 0;
    std::set<size_t> relocations;
    std::set<std::string> platforms;
    uint32_t u32(size_t at) const { return readU32(bytes, at); }
    uint16_t u16(size_t at) const { return uint16_t(bytes[at]) | uint16_t(bytes[at + 1]) << 8; }
    float f32(size_t at) const { uint32_t raw = u32(at); float value; std::memcpy(&value, &raw, 4); return value; }
    bool fits(uint64_t at, uint64_t size) const { return at <= end && size <= end - at; }
    void fail(size_t at, const std::string& message) {
        if (report.issues.size() >= 256) { ++report.omittedIssues; ++report.fatals; }
        else addIssue(report, StorylandModelIssueSeverity::Fatal, at, message);
    }
    void limited(size_t at, const std::string& message) {
        report.limitedPreview = true;
        if (report.issues.size() >= 256) { ++report.omittedIssues; ++report.warnings; }
        else addIssue(report, StorylandModelIssueSeverity::Warning, at, message);
    }
    bool header() {
        if (bytes.size() < 0x30) { fail(0, "Manhunt resource header is truncated."); return false; }
        const uint64_t declared = u32(8), table = u32(0x10), count = u32(0x14);
        if (table < 0x30 || (table & 3u) || declared != bytes.size() || table + count * 4 != declared) {
            fail(8, "Manhunt resource size or relocation table length is invalid."); return false;
        }
        end = size_t(table);
        report.declaredRelocationFields = report.declaredRelocationTableDwords = size_t(count);
        for (size_t i = 0; i < count; ++i) {
            const size_t row = end + i * 4;
            const size_t field = u32(row);
            if (field < 0x20 || (field & 3) || !fits(field, 4) || !relocations.insert(field).second) {
                fail(row, "Invalid or duplicate Manhunt relocation field."); continue;
            }
            const size_t address = u32(field);
            if (address && (address < 0x20 || !fits(address, 1))) {
                fail(field, "Manhunt relocation target is outside the payload."); ++report.suspiciousPointers;
            } else if (address) ++report.fileLocalPointers;
        }
        report.relocationFields = relocations.size();
        return true;
    }
    size_t pointer(size_t field, size_t minimum, const char* name, bool required = false, bool relocated = true) {
        if (!fits(field, 4)) { fail(field, std::string(name) + " field is truncated."); return 0; }
        const size_t address = u32(field);
        if (!address) {
            if (required) fail(field, std::string(name) + " is null.");
            return 0;
        }
        if (address < 0x20 || !fits(address, minimum)) {
            fail(field, std::string(name) + " points outside the payload."); return 0;
        }
        if (relocated && !relocations.count(field)) {
            ++report.missingRequiredRelocations;
            fail(field, std::string(name) + " is missing its relocation entry.");
        }
        return address;
    }
    void stringPointer(size_t field, const char* name, bool relocated = true) {
        const auto address = pointer(field, 1, name, false, relocated);
        if (address && !std::memchr(bytes.data() + address, 0, std::min<size_t>(128, end - address)))
            fail(field, std::string(name) + " has no terminating zero.");
    }
    void finite(size_t address, size_t count, const char* name) {
        if (!fits(address, uint64_t(count) * 4)) { fail(address, std::string(name) + " is truncated."); return; }
        for (size_t i = 0; i < count; ++i) if (!std::isfinite(f32(address + i * 4))) {
            fail(address + i * 4, std::string(name) + " contains a non-finite value."); break;
        }
    }
    void clump(size_t body) {
        const auto root = pointer(body, 192, "Root frame");
        std::set<size_t> frames;
        std::vector<size_t> pending;
        if (root) pending.push_back(root);
        uint32_t paletteCount = 0;
        std::vector<size_t> bindings;
        while (!pending.empty()) {
            const auto frame = pending.back(); pending.pop_back();
            if (!frames.insert(frame).second) { fail(frame, "Frame child/sibling graph contains a cycle or shared node."); continue; }
            if (!fits(frame, 192)) { fail(frame, "Manhunt frame is truncated."); continue; }
            for (auto slot : {4u, 16u}) {
                const auto child = pointer(frame + slot, 192, "Frame link");
                if (child) pending.push_back(child);
            }
            pointer(frame + 8, 192, "Frame parent");
            pointer(frame + 12, 192, "Frame root");
            const auto binding = pointer(frame + 20, 24, "HAnim binding");
            if (binding) bindings.push_back(binding);
            finite(frame + 64, 16, "Local frame matrix");
            finite(frame + 128, 16, "World frame matrix");
        }
        report.bones += frames.size();
        std::set<size_t> checkedParents;
        for (const auto frame : frames) {
            const auto parent = u32(frame + 8);
            if (!parent) ++report.rootBones;
            else if (!frames.count(parent)) fail(frame + 8, "Frame parent is outside its clump.");
            std::set<size_t> parents;
            for (auto current = frame; current && frames.count(current) && !checkedParents.count(current); current = u32(current + 8))
                if (!parents.insert(current).second) { fail(frame + 8, "Frame parent links contain a cycle."); break; }
            checkedParents.insert(parents.begin(), parents.end());
        }
        for (auto binding : bindings) {
            const auto count = u32(binding);
            const auto anchor = pointer(binding + 8, 192, "HAnim root", true);
            const auto table = pointer(binding + 12, 8, "HAnim table", true);
            if (!count || count > 4096 || !anchor || !frames.count(anchor) || !table || !fits(table, uint64_t(count) * 8)) {
                fail(binding, "Invalid Manhunt HAnim table or root frame."); continue;
            }
            paletteCount = std::max(paletteCount, count);
            for (size_t i = 0; i < count; ++i) {
                const size_t row = table + i * 8;
                const auto frame = pointer(row + 4, 192, "HAnim frame pointer");
                if (frame && !frames.count(frame)) fail(row + 4, "HAnim frame is outside its clump.");
            }
        }
        if (bindings.size() > 1) limited(body, "Multiple HAnim bindings: local palette selection is not fully checked.");
        const auto sentinel = body + 20;
        auto object = pointer(sentinel, 4, "First mesh object");
        const auto last = pointer(body + 24, 4, "Last mesh object");
        size_t previous = sentinel;
        std::set<size_t> objects;
        while (object && object != sentinel) {
            if (!fits(object, 28) || !objects.insert(object).second) { fail(object, "Invalid or cyclic mesh object list."); break; }
            ++report.manhuntObjects;
            if (u32(object + 4) != previous) fail(object + 4, "Mesh previous link does not match list order.");
            pointer(object + 4, 4, "Mesh previous link", true);
            const auto frame = pointer(object + 8, 192, "Mesh parent frame");
            if (frame && !frames.count(frame)) fail(object + 8, "Mesh parent frame is outside its clump.");
            const auto mesh = pointer(object + 12, 96, "Mesh data", true);
            const auto owner = pointer(object + 16, 28, "Mesh owning clump");
            if (owner && owner != body) fail(object + 16, "Mesh owner is not its clump.");
            if (mesh) geometry(mesh, paletteCount);
            auto next = pointer(object, 4, "Next mesh object", true);
            if (object == last) {
                if (next != sentinel) fail(object, "Last mesh does not return to the list sentinel.");
                break;
            }
            previous = object;
            object = next;
        }
        if (last && last != sentinel && !objects.count(last)) fail(body + 24, "Mesh list ended before its declared last object.");
    }
    void geometry(size_t mesh, uint32_t paletteCount) {
        const uint32_t materials = u32(mesh + 4);
        const auto table = pointer(mesh, materials ? 12 : 0, "Material table", materials != 0);
        if (materials > 65536 || (materials && (!table || !fits(table, uint64_t(materials) * 12)))) {
            fail(mesh, "Manhunt material table is truncated."); return;
        }
        for (size_t i = 0; i < materials; ++i) stringPointer(table + i * 12, "Material texture name");
        if (u32(mesh + 80) == 0x50533244u) { platforms.insert("Manhunt 2 PS2"); ps2(mesh + 16, materials, paletteCount); return; }
        const uint32_t pcType = fits(mesh, 180) ? u32(mesh + 144) : 0;
        uint32_t stride = 0;
        switch (pcType) { case 0x52: stride = 24; break; case 0x152: stride = 32; break; case 0x252: stride = 40; break;
            case 0x115E: stride = 52; break; case 0x125E: stride = 60; break; default: break; }
        if (stride && u32(mesh + 96) == stride) { platforms.insert("Manhunt 2 PC"); pc(mesh, materials, paletteCount, pcType, stride); return; }
        const auto flags = u32(mesh + 20);
        const auto strips = u32(mesh + 24);
        if (strips && strips <= 4096 && ((flags >> 7) & 3) && (flags & 0x1800u) == 0 && u32(mesh + 16) >= 80) {
            platforms.insert("Manhunt 2 PSP"); psp(mesh + 16, materials, paletteCount); return;
        }
        if (stride) fail(mesh + 96, "PC vertex stride does not match its stored vertex type.");
        else limited(mesh, "Unrecognized Manhunt geometry layout (including possible prototype variants). No geometry pass granted.");
    }
    void checkWeight(size_t address, float weight, uint32_t token, uint32_t paletteCount) {
        if (!std::isfinite(weight) || weight < 0.f) fail(address, "Invalid stored skin weight.");
        else if (weight > 0.f) {
            ++report.skinInfluences;
            if (token >= paletteCount) fail(address, "Positive skin weight refers outside the HAnim palette.");
        }
    }
    void pc(size_t mesh, uint32_t materials, uint32_t palette, uint32_t type, size_t stride) {
        const uint32_t ranges = u32(mesh + 44), indices = u32(mesh + 48), vertices = u32(mesh + 80);
        const uint64_t face = uint64_t(mesh) + 180 + uint64_t(ranges) * 44, vertex = face + uint64_t(indices) * 2;
        if (indices % 3 || !fits(face, uint64_t(indices) * 2) || !fits(vertex, uint64_t(vertices) * stride)) {
            fail(mesh + 44, "PC material ranges, face or vertex buffer is truncated or invalid."); return;
        }
        uint64_t covered = 0;
        for (size_t i = 0; i < ranges; ++i) {
            const size_t row = mesh + 180 + i * 44;
            const uint32_t packed = u32(row + 24), count = packed & 65535;
            if (count % 3 || (packed >> 16) >= materials || covered + count > indices) fail(row + 24, "PC material range references missing faces or material.");
            covered += count;
        }
        if (covered != indices) fail(mesh + 44, "PC material ranges do not cover the face buffer.");
        for (size_t i = 0; i < indices; ++i) if (u16(size_t(face) + i * 2) >= vertices) {
            fail(size_t(face) + i * 2, "PC face index exceeds the vertex buffer."); break;
        }
        const bool skin = type == 0x115E || type == 0x125E;
        for (size_t i = 0; i < vertices; ++i) {
            const size_t row = size_t(vertex) + i * stride;
            finite(row, 3, "PC vertex position");
            const size_t uv = skin ? 44 : 24;
            if (stride > uv) finite(row + uv, (stride - uv) / 4, "PC texture coordinates");
            if (!skin) continue;
            float sum = 0;
            for (size_t j = 0; j < 4; ++j) {
                const float value = f32(row + 12 + j * 4);
                checkWeight(row + 12 + j * 4, value, bytes[row + 28 + j], palette);
                sum += value;
            }
            if (sum > 0 && std::isfinite(sum)) ++report.weightedVertices;
        }
        report.vertices += vertices; report.triangles += indices / 3;
        if (skin) report.manhuntPcSkin = true;
    }
    void psp(size_t geometry, uint32_t materials, uint32_t palette) {
        const uint32_t size = u32(geometry), flags = u32(geometry + 4), strips = u32(geometry + 8);
        const uint32_t vertices = u32(geometry + 44), buffer = u32(geometry + 64);
        const unsigned weightType = (flags >> 9) & 3, weights = ((flags >> 14) & 7) + 1;
        const unsigned positionType = (flags >> 7) & 3, uvType = flags & 3, colorType = (flags >> 2) & 7, normalType = (flags >> 5) & 3;
        if (!positionType || (colorType && colorType < 4) || (flags & 0x1C1800u)) {
            limited(geometry + 4, "Unsupported PSP indexed or morph vertex format."); return;
        }
        const size_t widths[] = {0, 1, 2, 4};
        size_t stride = 0, alignment = 1;
        const auto field = [&](size_t width, unsigned components) {
            if (!width) return SIZE_MAX;
            alignment = std::max(alignment, width); stride = (stride + width - 1) & ~(width - 1);
            const size_t start = stride; stride += width * components; return start;
        };
        const size_t weightOffset = field(widths[weightType], weights);
        const size_t uvOffset = field(widths[uvType], 2);
        field(colorType ? colorType == 7 ? 4 : 2 : 0, 1);
        const size_t normalOffset = field(widths[normalType], 3);
        const size_t positionOffset = field(widths[positionType], 3);
        stride = (stride + alignment - 1) & ~(alignment - 1);
        if (!strips || strips > 4096 || buffer < 80 + uint64_t(strips) * 32 || buffer + uint64_t(vertices) * stride > size || !fits(geometry, size)) {
            fail(geometry, "PSP strip descriptors or vertex buffer exceed the stored geometry size."); return;
        }
        finite(geometry + 32, 3, "PSP position scale"); finite(geometry + 48, 3, "PSP position translation");
        size_t total = 0;
        for (size_t i = 0; i < strips; ++i) {
            const size_t row = geometry + 80 + i * 32;
            const uint32_t count = u16(row + 16), material = u16(row + 18);
            if (!count || total + count > vertices || material >= materials) { fail(row + 16, "PSP strip has an invalid vertex count or material index."); return; }
            finite(row + 20, 1, "PSP UV scale");
            for (size_t j = 0; j < count; ++j) {
                const size_t v = geometry + buffer + (total + j) * stride;
                if (positionType == 3) finite(v + positionOffset, 3, "PSP position");
                if (uvType == 3) finite(v + uvOffset, 2, "PSP UV");
                if (normalType == 3) finite(v + normalOffset, 3, "PSP normal");
                if (weightOffset == SIZE_MAX) continue;
                float sum = 0;
                for (unsigned k = 0; k < weights; ++k) {
                    const size_t address = v + weightOffset + k * widths[weightType];
                    const float value = weightType == 1 ? float(bytes[address]) / 128.f : weightType == 2 ? float(u16(address)) / 32768.f : f32(address);
                    checkWeight(address, value, bytes[row + 24 + k], palette);
                    sum += value;
                }
                if (std::isfinite(sum) && sum > 0) ++report.weightedVertices;
            }
            total += count; report.triangles += count >= 3 ? count - 2 : 0;
        }
        if (total != vertices) fail(geometry + 44, "PSP strip counts do not match the stored vertex count.");
        report.vertices += vertices;
    }
    void ps2(size_t geometry, uint32_t materials, uint32_t palette) {
        const uint32_t packed = u32(geometry + 16), size = packed & 0xFFFFF, count = packed >> 20;
        const uint32_t first = u16(geometry + 26);
        if (!count || count > 4096 || first < 80 + uint64_t(count) * 48 || first >= size || !fits(geometry, size)) {
            fail(geometry + 16, "PS2 geometry size, part count or first DMA offset is invalid."); return;
        }
        finite(geometry + 40, 6, "PS2 position transform");
        const size_t limit = geometry + size;
        size_t previousEnd = geometry + first;
        for (size_t i = 0; i < count; ++i) {
            const size_t descriptor = geometry + 80 + i * 48;
            finite(descriptor + 16, 2, "PS2 texture scale");
            if (u16(descriptor + 34) >= materials) fail(descriptor + 34, "PS2 part refers to a missing material.");
            const uint64_t start = uint64_t(geometry) + first + u32(descriptor + 28);
            if (start < previousEnd || start + 16 > limit) { fail(descriptor + 28, "PS2 DMA part overlaps another part or exceeds geometry bounds."); continue; }
            const uint32_t tag = u32(size_t(start));
            const uint64_t finish = start + (uint64_t(tag & 65535) + 1) * 16;
            if (((tag >> 28) & 7) != 6 || finish > limit) { fail(size_t(start), "Invalid PS2 DMA RET tag or QWC."); continue; }
            previousEnd = size_t(finish);
            ++report.manhuntPackets;
            size_t cursor = size_t(start) + 16;
            while (cursor + 4 <= finish) {
                const size_t commandAt = cursor;
                const uint32_t word = u32(cursor); cursor += 4;
                const uint32_t command = (word >> 24) & 127;
                size_t payload = 0;
                if (command == 0x20) payload = 4;
                else if (command == 0x30 || command == 0x31) payload = 16;
                else if (command >= 0x60) {
                    const uint32_t n = ((word >> 16) & 255) ? ((word >> 16) & 255) : 256;
                    const uint32_t format = command & 15, bits = format & 3;
                    const size_t element = bits == 3 ? 2 : (((format >> 2) & 3) + 1) * (bits == 0 ? 4 : bits == 1 ? 2 : 1);
                    payload = (size_t(n) * element + 3) & ~size_t(3);
                    if (payload > finish - cursor) { fail(commandAt, "PS2 VIF UNPACK payload exceeds its DMA packet."); break; }
                    if (command == 0x79) { report.vertices += n; report.triangles += n > 2 ? n - 2 : 0; }
                    if (command == 0x6C && n > 1) {
                        for (size_t vertex = 0; vertex < n; ++vertex) {
                            float sum = 0;
                            for (size_t j = 0; j < 4; ++j) {
                                const size_t address = cursor + vertex * 16 + j * 4;
                                const uint32_t raw = u32(address), wordWeight = raw & 0xFFFFFF00u;
                                float weight; std::memcpy(&weight, &wordWeight, 4);
                                if (weight > 0 && (raw & 3)) fail(address, "PS2 skin matrix token is not a multiple of four.");
                                checkWeight(address, weight, (raw & 255) / 4, palette); sum += weight;
                            }
                            if (std::isfinite(sum) && sum > 0) ++report.weightedVertices;
                        }
                    }
                } else if (command != 0 && command != 1 && command != 5 && command != 0x14 && command != 0x15 && command != 0x17) {
                    limited(commandAt, "Unsupported PS2 VIF command; remaining packet not checked."); break;
                }
                if (payload > finish - cursor) { fail(commandAt, "PS2 VIF payload exceeds the DMA packet."); break; }
                cursor += payload;
            }
        }
    }
};
