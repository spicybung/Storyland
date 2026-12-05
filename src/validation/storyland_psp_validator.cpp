#include "src/validation/storyland_psp_validator.h"
#include "src/leeds/leeds_model.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <utility>

namespace {

std::string pspHexValue(uint64_t value) {
    std::ostringstream out;
    out << "0x" << std::uppercase << std::hex << std::setw(8) << std::setfill('0') << value;
    return out.str();
}

struct PspSourceBytes {
    const std::vector<uint8_t>& bytes;
    uint64_t limit;

    bool range(uint64_t offset, uint64_t count, uint64_t stride = 1u) const {
        return stride != 0u && offset <= limit && count <= (limit - offset) / stride;
    }
    bool local(uint64_t offset, uint64_t count, uint64_t stride = 1u) const {
        return offset >= 0x20u && range(offset, count, stride);
    }
    uint32_t word(uint64_t offset) const {
        if (!range(offset, 4u)) return 0u;
        const size_t p = size_t(offset);
        return uint32_t(bytes[p]) | (uint32_t(bytes[p + 1u]) << 8u) |
            (uint32_t(bytes[p + 2u]) << 16u) | (uint32_t(bytes[p + 3u]) << 24u);
    }
    uint16_t half(uint64_t offset) const {
        if (!range(offset, 2u)) return 0u;
        return uint16_t(bytes[size_t(offset)]) | (uint16_t(bytes[size_t(offset) + 1u]) << 8u);
    }
    float real(uint64_t offset) const {
        const uint32_t bits = word(offset);
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
};

bool pspAtomicTag(uint32_t tag) {
    return (tag & 0xFFFF00FFu) == 0x00040001u ||
        (tag & 0xFFFF00FFu) == 0x00000001u ||
        tag == 0x01050001u || tag == 0x01000001u;
}
bool pspClumpTag(uint32_t tag) {
    return (tag & 0xFFFF00FFu) == 0x00000002u;
}
bool pspFrameTag(uint32_t tag) {
    return (tag & 0xFFu) == 0u || tag == 0x0003AA80u || tag == 0x0380AA80u;
}

enum class PspObjectKind { Clump, Frame, Atomic, Hierarchy };
struct PspRootObjects {
    std::vector<std::pair<PspObjectKind, uint32_t>> objects;
    std::vector<uint32_t> pointerFields;
    bool vehicle = false;
    const char* family = "Unknown";
};

PspRootObjects pspRootObjects(const PspSourceBytes& source) {
    PspRootObjects result;
    if (!source.range(0x20u, 4u)) return result;
    if (pspClumpTag(source.word(0x20u))) {
        result.family = "ClumpModel (CUT)";
        result.objects.emplace_back(PspObjectKind::Clump, 0x20u);
        return result;
    }
    for (uint32_t field : {0x20u, 0x24u}) {
        if (!source.range(field, 4u)) continue;
        const uint32_t target = source.word(field);
        if (source.local(target, 0x10u) && pspClumpTag(source.word(target))) {
            result.objects.emplace_back(PspObjectKind::Clump, target);
            result.pointerFields.push_back(field);
            result.vehicle = field == 0x20u;
            result.family = result.vehicle ? "VehicleModel" : "ClumpModel (PED)";
            if (field == 0x24u) result.pointerFields.push_back(0x20u);
            return result;
        }
    }
    // SimpleModel's count is external. Read its leading Atomic pointer array.
    for (uint64_t field = 0x20u; source.range(field, 4u); field += 4u) {
        const uint32_t target = source.word(field);
        if (!source.local(target, 0x34u) || !pspAtomicTag(source.word(target))) break;
        result.family = "SimpleModel";
        result.objects.emplace_back(PspObjectKind::Atomic, target);
        result.pointerFields.push_back(uint32_t(field));
    }
    return result;
}

bool pspGeometryEvidence(const PspSourceBytes& source, uint32_t geometry) {
    if (!source.local(geometry, 0x68u)) return false;
    const uint64_t header = uint64_t(geometry) + 0x20u;
    const uint32_t size = source.word(header);
    const uint32_t flags = source.word(header + 4u);
    const uint32_t strips = source.word(header + 8u);
    const uint32_t vertexBase = source.word(header + 0x40u);
    const uint32_t color = (flags >> 2u) & 7u;
    const bool vertexType = flags != 0u && (flags & 0xFF600000u) == 0u &&
        ((flags >> 7u) & 3u) != 0u && !(color >= 1u && color <= 3u);
    const bool blockSize = size >= 0x48u && source.range(header, size);
    const bool descriptors = strips != 0u && vertexBase >= 0x48u &&
        uint64_t(strips) <= (uint64_t(vertexBase) - 0x48u) / 0x30u &&
        source.range(header + 0x48u, strips, 0x30u);
    const bool nativeOffsets = uint64_t(vertexBase) == 0x48ull + uint64_t(strips) * 0x30ull;
    // Independent relationships retain identification when size, count, or VTYPE is damaged.
    return (vertexType && descriptors) || (blockSize && descriptors && nativeOffsets) ||
        (vertexType && blockSize && source.word(header + 0x0Cu) == 0u &&
         source.word(header + 0x3Cu) == 0u && vertexBase >= 0x48u && vertexBase < size);
}

// Native LCS uses the original 0x0105xxxx Atomic header; VCS uses
// the 0x0004xxxx family. The first reachable Atomic is enough to select
// the standalone profile; the caller can additionally supply the game.
StorylandNativeModelTarget inferTarget(const PspSourceBytes& source, bool psp) {
    const auto roots = pspRootObjects(source);
    for (const auto& root : roots.objects) {
        uint32_t atomic = root.second;
        if (root.first == PspObjectKind::Clump) {
            const uint32_t link = source.word(uint64_t(atomic) + 8u);
            if (link < 0x1Cu || link == atomic + 8u) continue;
            atomic = link - 0x1Cu;
        }
        const uint32_t tag = source.word(atomic);
        if (tag == 0x01050001u || tag == 0x01000001u)
            return psp ? StorylandNativeModelTarget::LcsPsp : StorylandNativeModelTarget::LcsPs2;
        if ((tag & 0xFFFF00FFu) == 0x00040001u)
            return psp ? StorylandNativeModelTarget::VcsPsp : StorylandNativeModelTarget::VcsPs2;
    }
    return psp ? StorylandNativeModelTarget::Psp : StorylandNativeModelTarget::Ps2;
}

struct PspVertexLayout {
    uint32_t stride = 0u;
    uint32_t alignment = 1u;
    uint32_t weights = 0u;
    uint32_t uvOffset = 0u;
    uint32_t positionOffset = 0u;
    uint32_t uvFormat = 0u;
    uint32_t positionFormat = 0u;
};

bool pspVertexLayout(uint32_t flags, PspVertexLayout& layout) {
    const uint32_t uv = flags & 3u;
    const uint32_t color = (flags >> 2u) & 7u;
    const uint32_t normal = (flags >> 5u) & 3u;
    const uint32_t position = (flags >> 7u) & 3u;
    const uint32_t weights = (flags >> 9u) & 3u;
    const uint32_t indices = (flags >> 11u) & 3u;
    if ((flags & ~0x0001DFFFu) != 0u || (uv != 0u && uv != 1u && uv != 3u) ||
        (color != 0u && color != 5u && color != 7u) || normal > 1u ||
        (position != 1u && position != 2u) || weights > 1u || indices != 0u) return false;
    uint32_t cursor = 0u;
    const auto align = [](uint32_t value, uint32_t alignment) {
        return (value + alignment - 1u) & ~(alignment - 1u);
    };
    if (weights != 0u) {
        layout.weights = ((flags >> 14u) & 7u) + 1u;
        cursor += layout.weights;
    }
    layout.uvFormat = uv;
    if (uv != 0u) {
        cursor = align(cursor, uv == 3u ? 4u : 1u);
        layout.uvOffset = cursor;
        cursor += uv == 3u ? 8u : 2u;
    }
    if (color != 0u) {
        cursor = align(cursor, color == 7u ? 4u : 2u);
        cursor += color == 7u ? 4u : 2u;
    }
    if (normal != 0u) cursor += 3u;
    const uint32_t positionAlignment = position == 1u ? 1u : 2u;
    cursor = align(cursor, positionAlignment);
    layout.positionOffset = cursor;
    layout.positionFormat = position;
    cursor += position == 1u ? 3u : 6u;
    const uint32_t colorAlignment = color == 7u ? 4u : color == 5u ? 2u : 1u;
    layout.alignment = std::max({positionAlignment, colorAlignment, uv == 3u ? 4u : 1u});
    layout.stride = align(cursor, layout.alignment);
    return true;
}

class PspModelValidator {
public:
    PspModelValidator(const std::vector<uint8_t>& bytes, StorylandPspDmaReport& output,
                      StorylandNativeModelTarget target, bool ps2 = false)
        : source{bytes, bytes.size()}, report(output), requestedTarget(target), ps2Source(ps2) {}

    void run() {
        report.vertexArrays.examined = report.hierarchy.examined = report.pointers.examined = true;
        if (!source.range(0u, 0x20u)) {
            fatal(report.pointers, 0u, "PSP MDL header is truncated; at least 32 bytes are required.");
            unsupported(report.vertexArrays, 0u, "A truncated header prevents checking the PSP vertex arrays.");
            unsupported(report.hierarchy, 0u, "A truncated header prevents checking PSP frames and bones.");
            return;
        }
        if (source.word(0u) != 0x006D646Cu) {
            unsupported(report.vertexArrays, 0u, "Raw PSP MDL vertex checks do not cover this container.");
            unsupported(report.hierarchy, 0u, "Raw PSP MDL frame/bone checks do not cover this container.");
            unsupported(report.pointers, 0u, "Raw PSP MDL relocation checks do not cover this container.");
            return;
        }
        report.recognized = true;
        const uint32_t declaredSize = source.word(8u);
        if (declaredSize < 0x20u || declaredSize > source.bytes.size())
            fatal(report.pointers, 8u, "Declared MDL size is outside the available source bytes.");
        else source.limit = declaredSize;
        const auto inferred = inferTarget(source, !ps2Source);
        report.target = requestedTarget;
        if (requestedTarget == StorylandNativeModelTarget::Auto || requestedTarget == StorylandNativeModelTarget::Psp ||
            requestedTarget == StorylandNativeModelTarget::Ps2) report.target = inferred;
        lcsLayout = report.target == StorylandNativeModelTarget::LcsPsp || report.target == StorylandNativeModelTarget::LcsPs2;
        if ((inferred == StorylandNativeModelTarget::LcsPsp && report.target == StorylandNativeModelTarget::VcsPsp) ||
            (inferred == StorylandNativeModelTarget::VcsPsp && report.target == StorylandNativeModelTarget::LcsPsp))
            fatal(report.hierarchy, 0x20u, "Native Atomic layout belongs to the other Stories game.");
        relocations();
        const PspRootObjects roots = pspRootObjects(source);
        report.modelFamily = roots.family;
        vehicleModel = roots.vehicle;
        for (uint32_t field : roots.pointerFields) pointer(field, 4u, 4u, false, "Model header pointer");
        for (const auto& object : roots.objects) enqueue(object.first, object.second);
        if (roots.vehicle) vehicleExtras();
        // PedModel uses a collision pointer at 0x20 followed by a clump pointer
        // at 0x24. CUT and vehicle clumps have different native extensions.
        if (!roots.vehicle && roots.objects.size() == 1u &&
            roots.objects.front().first == PspObjectKind::Clump &&
            roots.objects.front().second == source.word(0x24u) &&
            source.word(0x20u) >= 0x20u)
            pedestrianClump = roots.objects.front().second;
        if (roots.objects.empty()) {
            unsupported(report.hierarchy, 0x20u, "The model header does not lead to a supported PSP Clump or Atomic layout.");
            unsupported(report.vertexArrays, 0x20u, "No PSP geometry can be reached from the model header.");
        }
        while (!pending.empty()) {
            const auto object = pending.front();
            pending.pop_front();
            switch (object.first) {
            case PspObjectKind::Clump: clump(object.second); break;
            case PspObjectKind::Frame: frame(object.second); break;
            case PspObjectKind::Atomic: atomic(object.second); break;
            case PspObjectKind::Hierarchy: hierarchy(object.second); break;
            }
        }
        frameRelationships();
        hierarchyRelationships();
        resolveCutHierarchyBindings();
        for (const auto& item : geometryOwners) {
            if (ps2Source) ps2Geometry(item.first, item.second);
            else geometry(item.first, item.second);
        }
        if (pedestrianClump != 0u && report.hierarchies == 0u)
            fatal(report.hierarchy, pedestrianClump, "Pedestrian Clump has no reachable bone hierarchy.");
        if (report.geometryBlocks == 0u && !roots.objects.empty())
            unsupported(report.vertexArrays, 0x20u, "No complete PSP geometry header was reached; vertex arrays were not fully checked.");
        requiredRelocations();
    }

private:
    struct Frame {
        uint32_t parent = 0u, child = 0u, next = 0u, root = 0u, hierarchy = 0u;
    };
    struct Hierarchy {
        uint32_t count = 0u, anchor = 0u;
        bool valid = false;
    };
    PspSourceBytes source;
    StorylandPspDmaReport& report;
    StorylandNativeModelTarget requestedTarget;
    bool ps2Source = false;
    bool lcsLayout = false;
    bool vehicleModel = false;
    std::set<uint32_t> relocated, required, checkedPointers;
    std::set<std::pair<PspObjectKind, uint32_t>> queued;
    std::deque<std::pair<PspObjectKind, uint32_t>> pending;
    std::map<uint32_t, Frame> frames;
    std::map<uint32_t, Hierarchy> hierarchies;
    std::map<uint32_t, std::set<uint32_t>> geometryOwners;
    std::map<uint32_t, std::vector<std::pair<uint32_t, uint32_t>>> geometryBindings;
    std::set<uint32_t> pedestrianGeometries;
    uint32_t pedestrianClump = 0u;
    bool pedestrianCollisionChecked = false;
    std::map<uint32_t, uint32_t> clumpRoots;
    uint64_t tableBegin = 0u, tableEnd = 0u;
    bool relocationTableValid = false;

    void issue(StorylandPspCheckCategory& category, StorylandDmaIssueSeverity severity,
               uint64_t offset, const std::string& message) {
        if (severity == StorylandDmaIssueSeverity::Fatal) { ++category.fatals; ++report.fatals; }
        else if (severity == StorylandDmaIssueSeverity::Warning) { ++category.warnings; ++report.warnings; }
        if (report.issues.size() < 512u) report.issues.push_back({severity, size_t(offset), 0u, message, {}});
        else ++report.omittedIssues;
    }
    void fatal(StorylandPspCheckCategory& category, uint64_t offset, const std::string& message) {
        issue(category, StorylandDmaIssueSeverity::Fatal, offset, message);
    }
    void warning(StorylandPspCheckCategory& category, uint64_t offset, const std::string& message) {
        issue(category, StorylandDmaIssueSeverity::Warning, offset, message);
    }
    void unsupported(StorylandPspCheckCategory& category, uint64_t offset, const std::string& message) {
        ++category.unsupported;
        warning(category, offset, message);
    }
    bool objectRange(uint64_t offset, uint64_t size, StorylandPspCheckCategory& category, const char* name) {
        if ((offset & 3u) == 0u && source.local(offset, size) &&
            !(offset < tableEnd && offset + size > tableBegin && tableEnd > tableBegin)) return true;
        fatal(category, offset, std::string(name) + " is unaligned, truncated, or overlaps the relocation table.");
        return false;
    }
    uint32_t pointer(uint64_t field, uint64_t size, uint32_t alignment, bool optional, const char* name) {
        if (!source.range(field, 4u)) {
            fatal(report.pointers, field, std::string(name) + " field is outside the MDL.");
            return 0u;
        }
        const uint32_t value = source.word(field);
        if (checkedPointers.insert(uint32_t(field)).second) ++report.pointers.checked;
        if (value == 0u) {
            if (!optional) fatal(report.pointers, field, std::string(name) + " is null.");
            return 0u;
        }
        if ((value % alignment) != 0u || !source.local(value, size) ||
            (tableEnd > tableBegin && value < tableEnd && uint64_t(value) + std::max<uint64_t>(size, 1u) > tableBegin)) {
            fatal(report.pointers, field, std::string(name) + " target " + pspHexValue(value) +
                " is unaligned or outside the declared MDL bytes.");
            return 0u;
        }
        required.insert(uint32_t(field));
        return value;
    }
    void enqueue(PspObjectKind kind, uint32_t offset) {
        if (offset == 0u) return;
        const auto object = std::make_pair(kind, offset);
        if (queued.insert(object).second) pending.push_back(object);
    }
    void relocations() {
        const uint32_t table = source.word(0x10u);
        const uint32_t count = source.word(0x14u);
        if ((table & 3u) != 0u || !source.local(table, count, 4u) || count == 0u) {
            fatal(report.pointers, 0x10u, "PSP relocation table/count is empty, unaligned, or outside the declared MDL.");
            return;
        }
        uint64_t entries = table;
        uint32_t rows = count;
        const uint32_t localTable = source.word(0x0Cu);
        const uint32_t methodTable = source.word(0x18u);
        const uint32_t methodCount = uint32_t(source.half(0x1Cu)) + source.half(0x1Eu);
        // Retail vehicles place method pointers immediately before their
        // relocation rows. Row zero can relocate the first method pointer.
        const bool precedingMethods = methodCount != 0u && localTable == methodTable &&
            uint64_t(methodTable) + uint64_t(methodCount) * 4u == table;
        const bool terminalRowPrefix = source.word(table) == methodTable &&
            uint64_t(table) + uint64_t(count) * 4u == methodTable;
        if (terminalRowPrefix) entries += 4u;
        else if (!precedingMethods && localTable != table && source.word(table) == localTable) {
            entries += 4u;
            --rows;
        }
        if (!source.local(entries, rows, 4u)) {
            fatal(report.pointers, 0x14u, "PSP relocation entries extend outside the declared MDL.");
            return;
        }
        tableBegin = table;
        tableEnd = entries + uint64_t(rows) * 4u;
        report.relocationFields = rows;
        relocationTableValid = true;
        for (uint32_t index = 0u; index < rows; ++index) {
            const uint64_t row = entries + uint64_t(index) * 4u;
            const uint32_t field = source.word(row);
            ++report.pointers.checked;
            if ((field & 3u) != 0u || !source.local(field, 4u) || (field >= tableBegin && field < tableEnd)) {
                fatal(report.pointers, row, "Relocation row refers to an invalid pointer field " + pspHexValue(field) + ".");
                continue;
            }
            if (!relocated.insert(field).second) {
                fatal(report.pointers, row, "Duplicate relocation would adjust pointer field " + pspHexValue(field) + " twice.");
                continue;
            }
            const uint32_t target = source.word(field);
            if (target == 0u) { ++report.nullPointers; continue; }
            if (!source.local(target, 1u))
                fatal(report.pointers, field, "Relocated pointer target " + pspHexValue(target) + " is outside this standalone PSP MDL.");
            else ++report.localPointers;
        }
        // In the terminal-row-prefix form +0x18 points at the final
        // relocation row, not at a separate method pointer array.
        if (methodCount != 0u && !terminalRowPrefix) {
            if ((methodTable & 3u) != 0u || !source.local(methodTable, methodCount, 4u))
                fatal(report.pointers, 0x18u, "Method-field table/count is outside the declared MDL.");
            else for (uint32_t index = 0u; index < methodCount; ++index)
                pointer(uint64_t(methodTable) + uint64_t(index) * 4u, 4u, 4u, false, "Method-field pointer");
        }
    }
    void requiredRelocations() {
        report.requiredPointers = uint32_t(required.size());
        if (!relocationTableValid) return;
        for (uint32_t field : required) {
            if (relocated.count(field) != 0u) continue;
            ++report.missingRelocations;
            fatal(report.pointers, field, "Required PSP pointer field is missing from the relocation table.");
        }
    }
    uint32_t frameSize() const { return ps2Source ? 0xA8u : 0xB0u; }
    void vehicleExtras() {
        if (!source.range(0x24u, 8u)) return;
        const uint32_t count = source.word(0x24u);
        report.extraAtomics = count;
        if (count > 8u) {
            fatal(report.hierarchy, 0x24u, "Vehicle extra-Atomic count exceeds the eight native slots.");
            return;
        }
        const uint32_t table = pointer(0x28u, 0u, 4u, count == 0u, "Vehicle extra-Atomic array");
        if (count == 0u || table == 0u) return;
        if (!source.local(table, count, 4u)) {
            fatal(report.pointers, 0x24u, "Vehicle extra-Atomic count exceeds its pointer array.");
            return;
        }
        std::set<uint32_t> extras;
        for (uint32_t index = 0u; index < count; ++index) {
            const uint64_t field = uint64_t(table) + uint64_t(index) * 4u;
            const uint32_t extra = pointer(field, 0x34u, 4u, false, "Vehicle extra-Atomic pointer");
            if (extra && !extras.insert(extra).second)
                fatal(report.hierarchy, field, "Duplicate vehicle extra-Atomic pointer.");
            enqueue(PspObjectKind::Atomic, extra);
        }
    }
    void atomicList(uint32_t owner, bool frameList) {
        const uint64_t head = uint64_t(owner) + 8u;
        const uint32_t embedded = frameList ? 8u : 0x1Cu;
        uint32_t link = pointer(head, 8u, 4u, false, "Atomic-list first link");
        const uint32_t tail = pointer(head + 4u, 8u, 4u, false, "Atomic-list last link");
        uint32_t previous = uint32_t(head);
        std::set<uint32_t> visited;
        while (link != 0u && link != head) {
            if (!visited.insert(link).second) {
                fatal(report.hierarchy, link, "Atomic list cycles without returning to its owning list head.");
                return;
            }
            if (link < embedded || !objectRange(uint64_t(link) - embedded, 0x34u, report.hierarchy, "Atomic list entry")) return;
            const uint32_t object = link - embedded;
            if (!pspAtomicTag(source.word(object))) {
                fatal(report.hierarchy, link, "Atomic list points at a record with a different object type.");
                return;
            }
            // LCS stores the Clump backlink as a runtime-only word, unlike
            // its forward link and the frame's doubly linked Atomic list.
            const uint32_t backlink = link + 4u;
            const bool runtimeBacklink = lcsLayout && !frameList && !relocated.count(backlink);
            if (runtimeBacklink) ++report.runtimeBacklinks;
            else if (source.word(backlink) != previous)
                fatal(report.hierarchy, backlink, "Atomic-list previous link does not match the preceding entry.");
            const uint64_t ownerField = uint64_t(object) + (frameList ? 4u : 0x18u);
            if (source.word(ownerField) != owner)
                fatal(report.hierarchy, ownerField, "Atomic's owner pointer does not match the list containing it.");
            enqueue(PspObjectKind::Atomic, object);
            previous = link;
            link = pointer(link, 8u, 4u, false, "Atomic-list next link");
        }
        if (link == head && tail != previous)
            fatal(report.hierarchy, head + 4u, "Atomic-list last link does not match its final entry.");
    }
    void clump(uint32_t offset) {
        if (!objectRange(offset, 0x10u, report.hierarchy, "Clump")) return;
        if (!pspClumpTag(source.word(offset))) {
            fatal(report.hierarchy, offset, "Clump pointer refers to a different object type.");
            return;
        }
        const uint32_t root = pointer(uint64_t(offset) + 4u, frameSize(), 4u, false, "Clump root-frame pointer");
        clumpRoots[offset] = root;
        enqueue(PspObjectKind::Frame, root);
        atomicList(offset, false);
    }
    void frame(uint32_t offset) {
        if (!objectRange(offset, frameSize(), report.hierarchy, "Native frame")) return;
        if (!pspFrameTag(source.word(offset))) {
            fatal(report.hierarchy, offset, "Frame pointer refers to a record with a different object type.");
            return;
        }
        ++report.frames;
        ++report.hierarchy.checked;
        Frame item;
        item.parent = pointer(uint64_t(offset) + 4u, frameSize(), 4u, true, "Parent-frame pointer");
        item.child = pointer(uint64_t(offset) + 0x90u, frameSize(), 4u, true, "First-child frame pointer");
        item.next = pointer(uint64_t(offset) + 0x94u, frameSize(), 4u, true, "Next-sibling frame pointer");
        item.root = pointer(uint64_t(offset) + 0x98u, frameSize(), 4u, false, "Root-frame pointer");
        item.hierarchy = pointer(uint64_t(offset) + (ps2Source ? 0xA0u : 0xA4u),
            0x38u, 4u, true, "Frame hierarchy pointer");
        frames.emplace(offset, item);
        for (uint32_t target : {item.parent, item.child, item.next, item.root}) enqueue(PspObjectKind::Frame, target);
        for (uint32_t base : {0x10u, 0x50u})
            for (uint32_t row = 0u; row < 4u; ++row)
                for (uint32_t component = 0u; component < 3u; ++component) {
                    const uint64_t field = uint64_t(offset) + base + row * 16u + component * 4u;
                    if (!std::isfinite(source.real(field)))
                        fatal(report.hierarchy, field, "Frame transform contains a non-finite component.");
                }
        // The fourth DWORD of each matrix row is flags/padding, not a float.
        enqueue(PspObjectKind::Hierarchy, item.hierarchy);
        stringPointer(uint64_t(offset) + (ps2Source ? 0xA4u : 0xA8u), "Frame name");
        atomicList(offset, true);
    }
    void atomic(uint32_t offset) {
        if (!objectRange(offset, 0x34u, report.hierarchy, "Atomic")) return;
        if (!pspAtomicTag(source.word(offset))) {
            fatal(report.hierarchy, offset, "Atomic pointer refers to a different object type.");
            return;
        }
        ++report.atomics;
        const uint32_t ownerFrame = pointer(uint64_t(offset) + 4u, frameSize(), 4u, false, "Atomic frame pointer");
        const uint32_t ownerClump = pointer(uint64_t(offset) + 0x18u, 0x10u, 4u, true, "Atomic Clump pointer");
        const uint32_t boneHierarchy = pointer(uint64_t(offset) + 0x2Cu, 0x38u, 4u, true, "Atomic hierarchy pointer");
        enqueue(PspObjectKind::Frame, ownerFrame);
        enqueue(PspObjectKind::Clump, ownerClump);
        enqueue(PspObjectKind::Hierarchy, boneHierarchy);
        for (uint32_t field : {8u, 0x0Cu})
            pointer(uint64_t(offset) + field, 8u, 4u, false, "Atomic frame-list link");
        if (ownerClump != 0u) {
            pointer(uint64_t(offset) + 0x1Cu, 8u, 4u, false, "Atomic Clump-list next link");
            if (!lcsLayout || relocated.count(offset + 0x20u))
                pointer(uint64_t(offset) + 0x20u, 8u, 4u, false, "Atomic Clump-list previous link");
        }
        const uint32_t target = pointer(uint64_t(offset) + 0x14u, 0x68u, 4u, false, "Atomic geometry pointer");
        if (target != 0u) {
            geometryOwners[target].insert(boneHierarchy);
            geometryBindings[target].emplace_back(ownerFrame, boneHierarchy);
            if (!lcsLayout && !ps2Source && pedestrianClump != 0u && ownerClump == pedestrianClump && boneHierarchy != 0u &&
                source.word(uint64_t(boneHierarchy) + 4u) == 25u) {
                pedestrianGeometries.insert(target);
                checkVcsPedestrianAtomic(offset, target, boneHierarchy);
            }
        }
    }
    void checkVcsPedestrianAtomic(uint32_t atomic, uint32_t geometry, uint32_t hierarchy) {
        // VCS retail 25-bone PedModel profile. A minority of retail assets
        // store a separate skin record, so do not reject that alone.
        if (source.word(uint64_t(atomic) + 0x24u) != 0x12u)
            fatal(report.hierarchy, uint64_t(atomic) + 0x24u, "Skinned PSP pedestrian is missing its native draw callback (0x12).");
        if (!objectRange(pedestrianClump, 0x1Cu, report.hierarchy, "Pedestrian clump extension") ||
            source.word(uint64_t(pedestrianClump) + 0x14u) != 0xFFu)
            fatal(report.hierarchy, uint64_t(pedestrianClump) + 0x14u, "Invalid PSP pedestrian clump extension (+0x14 must be 0xFF for the retail 25-bone profile).");
        const uint32_t skin = source.word(uint64_t(geometry) + 0x18u);
        if (skin && skin != uint64_t(atomic) + 0x34u) {
            warning(report.hierarchy, uint64_t(geometry) + 0x18u,
                "Pedestrian skin is stored outside its Atomic; most retail VCS PSP pedestrians embed it at Atomic +0x34. Verify the layout before using this export.");
        }
        if (pedestrianCollisionChecked) return;
        pedestrianCollisionChecked = true;
        const uint32_t collision = pointer(0x20u, 0x50u, 4u, false, "Pedestrian collision header");
        if (!collision) return;
        const uint32_t count = source.word(uint64_t(collision) + 0x34u);
        if (count != 10u) {
            fatal(report.hierarchy, uint64_t(collision) + 0x34u,
                "VCS PSP 25-bone pedestrian collision must contain ten hit spheres; found " + std::to_string(count) + ".");
            return;
        }
        const uint32_t spheres = pointer(uint64_t(collision) + 0x38u, uint64_t(count) * 0x20u,
            4u, false, "Pedestrian hit-sphere array");
        if (!spheres || !objectRange(spheres, uint64_t(count) * 0x20u, report.hierarchy, "Pedestrian hit spheres")) return;
        for (uint32_t index = 0; index < count; ++index) {
            const uint64_t sphere = uint64_t(spheres) + uint64_t(index) * 0x20u;
            for (uint32_t component = 0; component < 4; ++component)
                if (!std::isfinite(source.real(sphere + component * 4u)))
                    fatal(report.hierarchy, sphere, "Pedestrian hit sphere contains non-finite coordinates.");
            if (source.real(sphere + 12u) <= 0.0f)
                fatal(report.hierarchy, sphere + 12u, "Pedestrian hit sphere has a non-positive radius.");
        }
    }
    void hierarchy(uint32_t offset) {
        if (!objectRange(offset, 0x38u, report.hierarchy, "Bone hierarchy")) return;
        ++report.hierarchies;
        ++report.hierarchy.checked;
        Hierarchy item;
        item.count = source.word(uint64_t(offset) + 4u);
        item.anchor = pointer(uint64_t(offset) + 0x34u, frameSize(), 4u, false, "Hierarchy anchor-frame pointer");
        enqueue(PspObjectKind::Frame, item.anchor);
        const uint32_t table = pointer(uint64_t(offset) + 0x30u, 0u, 4u, false, "Hierarchy bone-table pointer");
        const uint32_t flags = source.word(offset);
        // Retail CUTs can attach a local two-node hierarchy to a movable part.
        const bool localCutHierarchy = report.modelFamily == "ClumpModel (CUT)" && flags == 0u && item.count == 2u;
        if (flags != 0x3000u && !localCutHierarchy)
            unsupported(report.hierarchy, offset, "Bone hierarchy header uses an unsupported layout.");
        else if (item.count == 0u || item.count > 256u)
            fatal(report.hierarchy, uint64_t(offset) + 4u, "Bone count cannot be represented by the hierarchy's 8-bit node indices.");
        else if (table == 0u || !source.local(table, item.count, 8u))
            fatal(report.hierarchy, uint64_t(offset) + 0x30u, "Bone-table count/range extends outside the MDL.");
        else {
            item.valid = true;
            report.boneEntries += item.count;
            std::set<uint32_t> nodes;
            for (uint32_t index = 0u; index < item.count; ++index) {
                const uint64_t row = uint64_t(table) + uint64_t(index) * 8u;
                const uint32_t packed = source.word(row);
                const uint32_t node = (packed >> 8u) & 0xFFu;
                const uint32_t flags = (packed >> 16u) & 0xFFu;
                if (node >= item.count || !nodes.insert(node).second) {
                    fatal(report.hierarchy, row, "Bone-table node index is out of range or duplicated.");
                    item.valid = false;
                }
                if ((flags & ~3u) != 0u)
                    unsupported(report.hierarchy, row + 2u, "Bone hierarchy uses unsupported traversal flags.");
                if (source.word(row + 4u) != 0u)
                    warning(report.hierarchy, row + 4u, "Bone-table reserved value is nonzero; it was retained unchanged.");
                ++report.hierarchy.checked;
            }
        }
        // Workspace addresses are not part of the relocated hierarchy graph.
        if (!lcsLayout && (relocated.count(offset + 0x28u) || relocated.count(offset + 0x2Cu)))
            fatal(report.pointers, uint64_t(offset) + 0x28u, "Animation workspace address must not be relocated from the file.");
        hierarchies.emplace(offset, item);
    }
    void frameRelationships() {
        std::map<uint32_t, uint32_t> childOwners;
        for (const auto& entry : frames) {
            const uint32_t offset = entry.first;
            const Frame& item = entry.second;
            if (item.parent == 0u) ++report.rootFrames;
            std::set<uint32_t> siblings;
            uint32_t child = item.child;
            while (child != 0u) {
                const auto found = frames.find(child);
                if (found == frames.end()) break;
                if (!siblings.insert(child).second) {
                    fatal(report.hierarchy, uint64_t(child) + 0x94u, "Sibling links contain a cycle.");
                    break;
                }
                if (found->second.parent != offset)
                    fatal(report.hierarchy, uint64_t(child) + 4u, "Child's parent pointer disagrees with the frame's child list.");
                if (!childOwners.emplace(child, offset).second)
                    fatal(report.hierarchy, uint64_t(offset) + 0x90u, "A frame appears in more than one child list.");
                child = found->second.next;
            }
        }
        std::map<uint32_t, uint32_t> resolvedRoots;
        std::set<uint32_t> cycleReported;
        for (const auto& entry : frames) {
            const Frame& item = entry.second;
            if (item.parent != 0u && childOwners.count(entry.first) == 0u)
                fatal(report.hierarchy, uint64_t(entry.first) + 4u, "Frame has a parent but is absent from that parent's child list.");
            std::vector<uint32_t> path;
            std::set<uint32_t> visited;
            uint32_t cursor = entry.first;
            uint32_t root = 0u;
            while (cursor != 0u) {
                const auto resolved = resolvedRoots.find(cursor);
                if (resolved != resolvedRoots.end()) { root = resolved->second; break; }
                if (!visited.insert(cursor).second) {
                    if (cycleReported.insert(cursor).second)
                        fatal(report.hierarchy, uint64_t(cursor) + 4u, "Frame parent links contain a cycle.");
                    break;
                }
                const auto frame = frames.find(cursor);
                if (frame == frames.end()) break;
                path.push_back(cursor);
                if (frame->second.parent == 0u) { root = cursor; break; }
                cursor = frame->second.parent;
            }
            for (uint32_t member : path) resolvedRoots[member] = root;
            if (root != 0u && item.root != root)
                fatal(report.hierarchy, uint64_t(entry.first) + 0x98u, "Frame root pointer disagrees with its parent chain.");
        }
        for (const auto& entry : clumpRoots) {
            const auto frame = frames.find(entry.second);
            if (frame != frames.end() && frame->second.parent != 0u)
                fatal(report.hierarchy, uint64_t(entry.first) + 4u, "Clump root frame has a parent.");
        }
    }
    void hierarchyRelationships() {
        for (auto& entry : hierarchies) {
            Hierarchy& item = entry.second;
            if (!item.valid || frames.count(item.anchor) == 0u) continue;
            std::vector<uint32_t> remaining{item.anchor};
            std::set<uint32_t> descendants;
            while (!remaining.empty()) {
                const uint32_t current = remaining.back();
                remaining.pop_back();
                if (!descendants.insert(current).second) continue;
                const auto found = frames.find(current);
                if (found == frames.end()) continue;
                std::set<uint32_t> siblings;
                uint32_t child = found->second.child;
                while (child != 0u && siblings.insert(child).second) {
                    const auto sibling = frames.find(child);
                    if (sibling == frames.end()) break;
                    remaining.push_back(child);
                    child = sibling->second.next;
                }
            }
            if (descendants.size() != item.count) {
                fatal(report.hierarchy, uint64_t(entry.first) + 4u,
                    "Hierarchy declares " + std::to_string(item.count) + " bones, but its anchor reaches " +
                    std::to_string(descendants.size()) + " frames.");
                item.valid = false;
            }
        }
    }
    void resolveCutHierarchyBindings() {
        if (report.modelFamily != "ClumpModel (CUT)") return;
        for (const auto& geometry : geometryBindings) {
            const uint32_t skin = source.word(uint64_t(geometry.first) + 0x18u);
            if (!skin || !source.local(skin, 0x34u)) continue;
            const uint32_t boneCount = source.word(skin);
            if (!boneCount || boneCount > 256u) continue;
            auto& owners = geometryOwners[geometry.first];
            owners.clear();
            for (const auto& binding : geometry.second) {
                const auto matches = [&](uint32_t hierarchy) {
                    const auto found = hierarchies.find(hierarchy);
                    return found != hierarchies.end() && found->second.valid && found->second.count == boneCount;
                };
                if (matches(binding.second)) {
                    owners.insert(binding.second);
                    continue;
                }
                uint32_t selected = 0u;
                uint32_t frame = binding.first;
                std::set<uint32_t> visited;
                while (frame && visited.insert(frame).second) {
                    const auto found = frames.find(frame);
                    if (found == frames.end()) break;
                    if (matches(found->second.hierarchy)) {
                        selected = found->second.hierarchy;
                        break;
                    }
                    frame = found->second.parent;
                }
                if (selected) {
                    owners.insert(selected);
                    unsupported(report.hierarchy, geometry.first,
                        "CUT skin matches a frame-ancestor hierarchy; retail runtime hierarchy selection has not been verified.");
                } else owners.insert(binding.second);
            }
        }
    }
    void stringPointer(uint64_t field, const char* name) {
        const uint32_t target = pointer(field, 1u, 1u, true, name);
        if (target == 0u) return;
        const auto first = source.bytes.begin() + target;
        const uint64_t available = source.limit - target;
        const auto last = first + size_t(std::min<uint64_t>(available, 4096u));
        if (std::find(first, last, uint8_t(0u)) == last) {
            if (available <= 4096u)
                fatal(report.pointers, field, std::string(name) + " has no terminating zero within the declared MDL.");
            else unsupported(report.pointers, field, std::string(name) + " exceeds the 4096-byte name inspection limit.");
        }
    }
    uint32_t materials(uint32_t geometry) {
        const uint32_t count = source.word(uint64_t(geometry) + 0x10u);
        const uint32_t table = pointer(uint64_t(geometry) + 0x0Cu, 0u, 4u, count == 0u, "Material pointer array");
        if (count == 0u || table == 0u || !source.local(table, count, 4u)) {
            fatal(report.vertexArrays, uint64_t(geometry) + 0x10u, "Geometry material count/array is empty or outside the MDL.");
            return 0u;
        }
        const uint32_t capacity = source.word(uint64_t(geometry) + 0x14u);
        if (capacity < count)
            fatal(report.vertexArrays, uint64_t(geometry) + 0x14u, "Geometry material capacity is smaller than its material count.");
        else if (lcsLayout && capacity != count)
            warning(report.vertexArrays, uint64_t(geometry) + 0x14u, "Material capacity differs from the observed LCS native layout (capacity equals count).");
        else if (!ps2Source && report.target == StorylandNativeModelTarget::VcsPsp &&
                 capacity != ((uint64_t(count) + 15u) / 16u) * 16u)
            warning(report.vertexArrays, uint64_t(geometry) + 0x14u, "Material capacity differs from the observed VCS native layout (16-slot allocation groups).");
        for (uint32_t index = 0u; index < count; ++index) {
            const uint32_t material = pointer(uint64_t(table) + uint64_t(index) * 4u,
                0x10u, 4u, false, "Material pointer");
            if (material == 0u) continue;
            if (!objectRange(material, 0x10u, report.pointers, "Material record")) continue;
            stringPointer(material, "Material texture-name pointer");
            pointer(uint64_t(material) + 0x0Cu, 4u, 4u, true, "Material effect pointer");
            const uint32_t refCount = source.word(uint64_t(material) + 8u);
            if (refCount == 0u || refCount > 0xFFFFu)
                fatal(report.vertexArrays, uint64_t(material) + 8u, "Material reference count is zero or outside the native count range.");
            else if (lcsLayout && refCount != 1u)
                warning(report.vertexArrays, uint64_t(material) + 8u, "Material reference count differs from the observed LCS native value of 1.");
            else if (!ps2Source && report.target == StorylandNativeModelTarget::VcsPsp && refCount != 2u)
                warning(report.vertexArrays, uint64_t(material) + 8u, "Material reference count differs from the observed VCS PSP value of 2.");
        }
        return count;
    }
    void skinMatrices(uint32_t geometry, const std::set<uint32_t>& owners, bool requiredSkin) {
        const uint32_t skin = pointer(uint64_t(geometry) + 0x18u, 0x34u, 4u,
            !requiredSkin, "Geometry skin-data pointer");
        if (skin == 0u || !objectRange(skin, 0x34u, report.hierarchy, "PSP skin record")) return;
        const uint32_t count = source.word(skin);
        const uint32_t usedCount = source.word(uint64_t(skin) + 4u);
        // Retail PSP Ped and CUT records can leave this field zero. The draw
        // routine uses numBones and the eight strip matrix indices instead.
        if (usedCount != 0u && usedCount != count)
            fatal(report.hierarchy, uint64_t(skin) + 4u,
                "The stored skin bone count is inconsistent: " +
                std::to_string(usedCount) + " of " + std::to_string(count) + ".");
        const uint32_t matrices = pointer(uint64_t(skin) + 0x0Cu, 0u, 16u, false, "Inverse-bind matrix array");
        if (count == 0u || count > 256u || matrices == 0u || !source.local(matrices, count, 64u)) {
            fatal(report.hierarchy, skin, "Skin bone count/inverse-bind matrix array is invalid or truncated.");
            return;
        }
        if (uint64_t(matrices) < tableEnd && uint64_t(matrices) + uint64_t(count) * 64u > tableBegin) {
            fatal(report.hierarchy, uint64_t(skin) + 0x0Cu, "Inverse-bind matrices overlap relocation storage.");
            return;
        }
        for (uint32_t owner : owners) {
            const auto found = hierarchies.find(owner);
            if (found != hierarchies.end() && found->second.valid && found->second.count != count)
                fatal(report.hierarchy, skin, "Skin bone count does not match its Atomic's bone hierarchy.");
        }
        report.inverseBindMatrices += count;
        for (uint32_t index = 0u; index < count; ++index) {
            ++report.hierarchy.checked;
            // RslMatrix has four XYZ rows, each with an integer flags/pad word.
            // LCS retail files contain arbitrary bit patterns in those words.
            for (uint32_t row = 0u; row < 4u; ++row) {
                for (uint32_t component = 0u; component < 3u; ++component) {
                    const uint64_t field = uint64_t(matrices) + uint64_t(index) * 64u + row * 16u + component * 4u;
                    if (!std::isfinite(source.real(field)))
                        fatal(report.hierarchy, field, "Inverse-bind matrix contains a non-finite coordinate.");
                }
            }
        }
    }
    void ps2Geometry(uint32_t offset, const std::set<uint32_t>& owners) {
        if (!objectRange(offset, 0x60u, report.vertexArrays, "PS2 geometry header")) return;
        if ((source.word(offset) & 0xFFu) != 8u) {
            fatal(report.vertexArrays, offset, "Geometry pointer refers to a different object type.");
            return;
        }
        ++report.geometryBlocks;
        const uint32_t materialCount = materials(offset);
        const uint64_t header = uint64_t(offset) + 0x20u;
        const uint32_t packed = source.word(header + 0x10u);
        const uint32_t size = packed & 0xFFFFFu;
        const uint32_t parts = packed >> 20u;
        const uint32_t first = source.word(header + 0x18u) >> 16u;
        if (!parts || first < 0x40ull + uint64_t(parts) * 0x30ull || first >= size ||
            (first & 15u) || !source.range(header, size) ||
            (header < tableEnd && header + size > tableBegin)) {
            fatal(report.vertexArrays, header + 0x10u, "PS2 geometry part table or DMA block range is invalid.");
            return;
        }
        for (uint32_t index = 0; index < parts; ++index) {
            const uint64_t row = header + 0x40u + uint64_t(index) * 0x30u;
            const uint32_t relative = source.word(row + 0x1Cu);
            const uint32_t material = source.word(row + 0x20u) >> 16u;
            ++report.meshStreams;
            ++report.vertexArrays.checked;
            if (relative >= size - first || (relative & 15u) || material >= materialCount ||
                uint64_t(relative) + 16u > size - first)
                fatal(report.vertexArrays, row + 0x1Cu, "PS2 geometry part points outside its DMA block or material table.");
            else report.ps2DmaRegions.push_back({size_t(header + first + relative), size_t(header + size), false});
        }
        const bool weighted = source.word(uint64_t(offset) + 0x18u) != 0u;
        if (pedestrianClump && !weighted)
            fatal(report.hierarchy, uint64_t(offset) + 0x18u, "PS2 PedModel geometry is missing skin data.");
        if (weighted) skinMatrices(offset, owners, true);
    }
    void geometry(uint32_t offset, const std::set<uint32_t>& owners) {
        if (!objectRange(offset, 0x68u, report.vertexArrays, "PSP geometry header")) return;
        if ((source.word(offset) & 0xFFu) != 8u) {
            fatal(report.vertexArrays, offset, "Geometry pointer refers to a record with a different object type.");
            return;
        }
        ++report.geometryBlocks;
        const uint32_t materialCount = materials(offset);
        const bool retailPedestrian = pedestrianGeometries.count(offset) != 0u;
        if (retailPedestrian && (source.word(uint64_t(offset) + 0x14u) != 16u || materialCount > 16u))
            fatal(report.vertexArrays, uint64_t(offset) + 0x14u,
                "VCS PSP 25-bone pedestrian material list must have capacity 16.");
        const uint64_t header = uint64_t(offset) + 0x20u;
        const uint32_t size = source.word(header);
        const uint32_t flags = source.word(header + 4u);
        const uint32_t stripCount = source.word(header + 8u);
        const uint32_t declaredVertices = source.word(header + 0x2Cu);
        const uint32_t vertexBase = source.word(header + 0x40u);
        if (retailPedestrian) {
            if (flags != 0x1C321u)
                fatal(report.vertexArrays, header + 4u, "VCS PSP 25-bone pedestrian must use native VTYPE 0x1C321 (20-byte quantized vertices and eight 8-bit weight slots), not " + pspHexValue(flags) + ".");
            if (declaredVertices > 2682u)
                warning(report.vertexArrays, header + 0x2Cu, "Pedestrian exceeds 2,682 serialized vertices, the maximum observed in the examined VCS PSP retail pedestrian sample. Retail streaming/draw capacity is not proven.");
            if ((source.word(8u) + 2047ull) / 2048ull > 31u)
                warning(report.vertexArrays, 8u, "Pedestrian exceeds the observed retail MDL allocation of 31 sectors. This is a compatibility warning, not a proven engine limit.");
        }
        StorylandPspGeometryCheck detail;
        detail.offset = uint32_t(header);
        detail.vertexType = flags;
        detail.strips = stripCount;
        report.geometries.push_back(detail);
        StorylandPspGeometryCheck& result = report.geometries.back();
        if (size < 0x48u || !source.range(header, size) ||
            (header < tableEnd && header + size > tableBegin && tableEnd > tableBegin)) {
            fatal(report.vertexArrays, header, "PSP geometry size extends outside its data block or into relocation storage.");
            return;
        }
        const uint64_t end = header + size;
        if (stripCount == 0u || uint64_t(stripCount) > (uint64_t(size) - 0x48u) / 0x30u) {
            fatal(report.vertexArrays, header + 8u, "PSP strip count does not fit its descriptor array.");
            return;
        }
        const uint64_t descriptorsEnd = header + 0x48u + uint64_t(stripCount) * 0x30u;
        if (vertexBase < descriptorsEnd - header || uint64_t(vertexBase) >= size) {
            fatal(report.vertexArrays, header + 0x40u, "Vertex array overlaps the strip descriptors or begins outside the geometry block.");
            return;
        }
        const uint64_t buffer = header + vertexBase;
        ++report.vertexStreams;
        for (uint32_t field : {0x10u, 0x14u, 0x18u, 0x1Cu, 0x20u, 0x24u, 0x28u, 0x30u, 0x34u, 0x38u})
            if (!std::isfinite(source.real(header + field)))
                fatal(report.vertexArrays, header + field, "PSP geometry bound/scale/translation contains a non-finite value.");
        if (std::isfinite(source.real(header + 0x1Cu)) && source.real(header + 0x1Cu) < 0.0f)
            fatal(report.vertexArrays, header + 0x1Cu, "PSP bounding-sphere radius is negative.");
        PspVertexLayout layout;
        const bool layoutKnown = pspVertexLayout(flags, layout);
        if (!layoutKnown) {
            const uint32_t color = (flags >> 2u) & 7u;
            if (((flags >> 7u) & 3u) == 0u || (color >= 1u && color <= 3u) || ((flags >> 11u) & 3u) == 3u)
                fatal(report.vertexArrays, header + 4u, "PSP VTYPE has a missing position field or a reserved color/index format.");
            unsupported(report.vertexArrays, header + 4u,
                "PSP vertex format " + pspHexValue(flags) +
                " is not fully supported by the source-byte validator; its stride, indices, and attribute arrays cannot be certified.");
        } else result.stride = layout.stride;
        uint64_t descriptorVertices = 0u;
        for (uint32_t strip = 0u; strip < stripCount; ++strip)
            descriptorVertices += uint64_t(source.half(header + 0x48u + uint64_t(strip) * 0x30u + 4u)) + 2u;
        const bool countsAgree = descriptorVertices == declaredVertices;
        if (!countsAgree)
            fatal(report.vertexArrays, header + 0x2Cu, "Geometry declares " + std::to_string(declaredVertices) +
                " vertices, but its strip descriptors declare " + std::to_string(descriptorVertices) + ".");
        constexpr uint64_t maxCheckedVertices = 8000000u;
        const bool workFits = descriptorVertices <= maxCheckedVertices -
            std::min(report.vertexArrays.checked, maxCheckedVertices);
        if (layoutKnown && countsAgree && !workFits)
            unsupported(report.vertexArrays, header + 0x2Cu,
                "Source vertex inspection exceeds the 8,000,000-record limit for one model; ranges were checked, but attributes were not fully checked.");
        uint32_t boneCount = 0u;
        bool validHierarchy = true;
        if (layoutKnown && layout.weights != 0u) {
            for (uint32_t owner : owners) {
                const auto found = hierarchies.find(owner);
                if (owner == 0u || found == hierarchies.end() || !found->second.valid) validHierarchy = false;
                else if (boneCount == 0u) boneCount = found->second.count;
                else boneCount = std::min(boneCount, found->second.count);
            }
            if (!validHierarchy || boneCount == 0u)
                fatal(report.hierarchy, header + 4u, "Weighted PSP geometry has no valid bone hierarchy for every Atomic using it.");
        }
        if (layoutKnown && pedestrianClump && layout.weights == 0u)
            fatal(report.vertexArrays, header + 4u, "Pedestrian geometry has no stored skin weights.");
        if (layoutKnown && layout.weights != 0u && (report.modelFamily == "SimpleModel" || vehicleModel))
            warning(report.vertexArrays, header + 4u, "Weighted geometry is outside the examined native SimpleModel/VehicleModel profiles.");
        if (layoutKnown && layout.weights == 0u && source.word(uint64_t(offset) + 0x18u) != 0u)
            warning(report.hierarchy, uint64_t(offset) + 0x18u, "Unweighted geometry retains a skin pointer; verify its native draw layout.");
        skinMatrices(offset, owners, layoutKnown && layout.weights != 0u);
        std::vector<std::pair<uint64_t, uint64_t>> streams;
        for (uint32_t strip = 0u; strip < stripCount; ++strip) {
            const uint64_t descriptor = header + 0x48u + uint64_t(strip) * 0x30u;
            const uint32_t triangles = source.half(descriptor + 4u);
            const uint32_t vertices = triangles + 2u;
            const uint32_t material = source.half(descriptor + 6u);
            ++report.meshStreams;
            result.vertices += vertices;
            report.sourceVertices += vertices;
            report.sourceTriangles += triangles;
            if (triangles == 0u)
                fatal(report.vertexArrays, descriptor + 4u, "PSP triangle strip has fewer than three vertices.");
            if (vertices > 65535u)
                fatal(report.vertexArrays, descriptor + 4u, "PSP triangle strip exceeds the 65,535-vertex draw limit.");
            if (material >= materialCount)
                fatal(report.vertexArrays, descriptor + 6u, "PSP strip material index is outside the material array.");
            for (uint32_t field : {8u, 0x0Cu, 0x10u})
                if (!std::isfinite(source.real(descriptor + field)))
                    fatal(report.vertexArrays, descriptor + field, "PSP strip texture LOD/UV scale is not finite.");
            if (retailPedestrian) {
                if (source.real(descriptor + 8u) <= 0.0f || source.real(descriptor + 0x0Cu) <= 0.0f || source.real(descriptor + 0x10u) <= 0.0f)
                    warning(report.vertexArrays, descriptor + 8u, "Pedestrian strip has zero or negative texture density/UV scale. Verify its retail texture LOD values.");
                if (vertices > 904u)
                    warning(report.vertexArrays, descriptor + 4u, "Pedestrian strip exceeds the observed retail sample size of 904 vertices.");
            }
            const uint64_t start = buffer + source.word(descriptor);
            if (start >= end || (layoutKnown && uint64_t(vertices) > (end - start) / layout.stride)) {
                fatal(report.vertexArrays, descriptor, "PSP vertex count/stride extends beyond this geometry's vertex array.");
                continue;
            }
            if (!layoutKnown) continue;
            if ((start % layout.alignment) != 0u)
                fatal(report.vertexArrays, descriptor, "PSP vertex array is not aligned for its declared attribute format.");
            const uint64_t bytes = uint64_t(vertices) * layout.stride;
            streams.emplace_back(start, start + bytes);
            result.bytes += bytes;
            report.vertexBytes += bytes;
            if (layout.weights != 0u && validHierarchy && boneCount != 0u) {
                for (uint32_t slot=0;slot<8u;++slot) {
                    if (source.bytes[size_t(descriptor+0x28u+slot)] >= boneCount)
                        fatal(report.vertexArrays, descriptor+0x28u+slot,
                            "PSP hardware bone palette slot is out of range (including zero-weight slots).");
                }
            }
            if (!countsAgree || !workFits) continue;
            uint32_t invalidPositions = 0u, invalidUvs = 0u, invalidWeights = 0u;
            uint32_t badWeightSums = 0u, invalidPalette = 0u, excessiveWeights = 0u;
            for (uint32_t vertex = 0u; vertex < vertices; ++vertex) {
                const uint64_t record = start + uint64_t(vertex) * layout.stride;
                ++report.vertexArrays.checked;
                bool positionValid = true;
                for (uint32_t axis = 0u; axis < 3u; ++axis) {
                    const uint64_t position = record + layout.positionOffset + axis * (layout.positionFormat == 1u ? 1u : 2u);
                    const float coordinate = layout.positionFormat == 1u
                        ? float(int8_t(source.bytes[size_t(position)])) / 128.0f
                        : float(int16_t(source.half(position))) / 32768.0f;
                    const float decoded = coordinate * source.real(header + 0x20u + axis * 4u) +
                        source.real(header + 0x30u + axis * 4u);
                    positionValid = positionValid && std::isfinite(decoded);
                }
                if (!positionValid) ++invalidPositions;
                if (layout.uvFormat != 0u) {
                    bool uvValid = true;
                    for (uint32_t axis = 0u; axis < 2u; ++axis) {
                        const uint64_t uv = record + layout.uvOffset + axis * (layout.uvFormat == 3u ? 4u : 1u);
                        const float value = layout.uvFormat == 3u ? source.real(uv) : float(source.bytes[size_t(uv)]) / 128.0f;
                        uvValid = uvValid && std::isfinite(value * source.real(descriptor + 0x0Cu + axis * 4u));
                    }
                    if (!uvValid) ++invalidUvs;
                }
                if (layout.weights != 0u) {
                    uint32_t sum = 0u;
                    bool paletteValid = true;
                    for (uint32_t slot = 0u; slot < layout.weights; ++slot) {
                        const uint32_t weight = source.bytes[size_t(record + slot)];
                        sum += weight;
                        if (weight == 0u) continue;
                        if (weight > 128u) ++excessiveWeights;
                        ++report.skinInfluences;
                        const uint32_t bone = source.bytes[size_t(descriptor + 0x28u + slot)];
                        if (bone >= boneCount) paletteValid = false;
                    }
                    if (sum == 0u) ++invalidWeights;
                    else { ++report.weightedVertices; if (sum != 128u) ++badWeightSums; }
                    if (validHierarchy && !paletteValid) ++invalidPalette;
                }
            }
            if (invalidPositions != 0u)
                fatal(report.vertexArrays, start, std::to_string(invalidPositions) + " source vertices produce non-finite positions.");
            if (invalidUvs != 0u)
                fatal(report.vertexArrays, start, std::to_string(invalidUvs) + " source vertices contain non-finite UVs or UV products.");
            if (invalidWeights != 0u)
                fatal(report.vertexArrays, start, std::to_string(invalidWeights) + " source vertices have no positive skin weight.");
            if (excessiveWeights != 0u)
                fatal(report.vertexArrays, start, std::to_string(excessiveWeights) + " raw skin weights exceed 128 (1.0 in PSP weight format).");
            if (invalidPalette != 0u)
                fatal(report.vertexArrays, descriptor + 0x28u, std::to_string(invalidPalette) +
                    " source vertices use strip-palette indices outside their bone hierarchy.");
            if (badWeightSums != 0u)
                warning(report.vertexArrays, start, std::to_string(badWeightSums) +
                    " source vertices have raw skin weights that do not sum to 128; preview normalization does not repair the stored weights.");
        }
        std::sort(streams.begin(), streams.end());
        for (size_t index = 1u; index < streams.size(); ++index)
            if (streams[index].first < streams[index - 1u].second)
                warning(report.vertexArrays, streams[index].first, "PSP strips share or overlap source vertex records; ranges were checked independently.");
    }
};

} // namespace

bool storylandModelUsesPspMdl(const std::vector<uint8_t>& bytes) {
    PspSourceBytes source{bytes, bytes.size()};
    if (!source.range(0u, 0x20u) || source.word(0u) != 0x006D646Cu) return false;
    const uint32_t declared = source.word(8u);
    if (declared >= 0x20u && declared <= bytes.size()) source.limit = declared;
    const PspRootObjects roots = pspRootObjects(source);
    std::deque<std::pair<PspObjectKind, uint32_t>> pending(roots.objects.begin(), roots.objects.end());
    std::set<std::pair<PspObjectKind, uint32_t>> visited;
    bool nativePspAtomic = false;
    while (!pending.empty()) {
        const auto object = pending.front();
        pending.pop_front();
        if (!visited.insert(object).second) continue;
        const uint32_t offset = object.second;
        if (object.first == PspObjectKind::Atomic) {
            if (!source.local(offset, 0x34u) || !pspAtomicTag(source.word(offset))) continue;
            if (pspGeometryEvidence(source, source.word(uint64_t(offset) + 0x14u))) return true;
            const uint32_t tag = source.word(offset);
            nativePspAtomic = nativePspAtomic ||
                ((tag & 0xFFFF00FFu) == 0x00040001u && (tag & 0xFF00u) != 0xAA00u);
            pending.emplace_back(PspObjectKind::Frame, source.word(uint64_t(offset) + 4u));
            continue;
        }
        const bool frame = object.first == PspObjectKind::Frame;
        if (!source.local(offset, frame ? 0xB0u : 0x10u) ||
            !(frame ? pspFrameTag(source.word(offset)) : pspClumpTag(source.word(offset)))) continue;
        if (frame) {
            for (uint32_t field : {0x90u, 0x94u}) {
                const uint32_t target = source.word(uint64_t(offset) + field);
                if (target != 0u) pending.emplace_back(PspObjectKind::Frame, target);
            }
        } else pending.emplace_back(PspObjectKind::Frame, source.word(uint64_t(offset) + 4u));
        const uint64_t head = uint64_t(offset) + 8u;
        uint32_t link = source.word(head);
        std::set<uint32_t> links;
        const uint32_t embedded = frame ? 8u : 0x1Cu;
        while (link != head && link >= embedded && source.local(link, 8u) && links.insert(link).second) {
            pending.emplace_back(PspObjectKind::Atomic, link - embedded);
            link = source.word(link);
        }
    }
    const uint32_t table = source.word(0x10u);
    const uint32_t count = source.word(0x14u);
    const bool directRelocations = source.word(0x0Cu) == table && count != 0u &&
        source.local(table, count, 4u) && source.word(table) >= 0x20u && source.word(table) < table;
    return nativePspAtomic && directRelocations;
}

StorylandNativeModelTarget storylandDetectNativeModelTarget(const std::vector<uint8_t>& bytes) {
    PspSourceBytes source{bytes, bytes.size()};
    if (!source.range(0u, 0x20u) || source.word(0u) != 0x006D646Cu)
        return StorylandNativeModelTarget::Auto;
    const uint32_t size = source.word(8u);
    if (size >= 0x20u && size <= bytes.size()) source.limit = size;
    if (storylandModelUsesPspMdl(bytes)) return inferTarget(source, true);
    return inferTarget(source, false);
}
const char* storylandNativeModelTargetName(StorylandNativeModelTarget target) {
    switch (target) {
    case StorylandNativeModelTarget::LcsPsp: return "LCS PSP";
    case StorylandNativeModelTarget::VcsPsp: return "VCS PSP";
    case StorylandNativeModelTarget::LcsPs2: return "LCS PS2";
    case StorylandNativeModelTarget::VcsPs2: return "VCS PS2";
    case StorylandNativeModelTarget::Psp: return "PSP (game undetermined)";
    case StorylandNativeModelTarget::Ps2: return "PS2 (game undetermined)";
    default: return "Unknown / automatic";
    }
}
bool storylandNativeModelTargetIsPsp(StorylandNativeModelTarget target) {
    return target == StorylandNativeModelTarget::Psp || target == StorylandNativeModelTarget::LcsPsp || target == StorylandNativeModelTarget::VcsPsp;
}
bool storylandNativeModelTargetIsPs2(StorylandNativeModelTarget target) {
    return target == StorylandNativeModelTarget::Ps2 || target == StorylandNativeModelTarget::LcsPs2 || target == StorylandNativeModelTarget::VcsPs2;
}

const char* StorylandPspCheckCategory::status() const {
    if (fatals != 0u) return "FAIL";
    if (!complete()) return "LIMITED";
    return warnings != 0u ? "PASS WITH WARNINGS" : "PASS";
}

std::string StorylandPspDmaReport::text(bool includeIssues) const {
    std::ostringstream out;
    out << (storylandNativeModelTargetIsPs2(target) ? "PS2 NATIVE MODEL STRUCTURE\r\n" : "PSP MODEL CHECKS\r\n")
        << "Target             : " << storylandNativeModelTargetName(target) << "\r\n"
        << "Model family       : " << modelFamily << "\r\n"
        << "Extra vehicle parts: " << extraAtomics << "\r\n"
        << "Runtime backlinks  : " << runtimeBacklinks << "\r\n"
        << "Vertex arrays / parts: " << vertexArrays.status() << "\r\n"
        << "  Geometry blocks  : " << geometryBlocks << " (all reachable parts, including hidden parts)\r\n"
        << "  Strips / buffers : " << meshStreams << " / " << vertexStreams << "\r\n"
        << "  Declared vertices: " << sourceVertices << "\r\n"
        << "  Checked vertices : " << vertexArrays.checked << "\r\n"
        << "  Vertex bytes     : " << vertexBytes << "\r\n"
        << "  Weighted vertices: " << weightedVertices << "\r\n"
        << "  Skin influences  : " << skinInfluences << " (all stored slots, up to 8 per vertex)\r\n"
        << "Frames / bones     : " << hierarchy.status() << "\r\n"
        << "  Frames / roots   : " << frames << " / " << rootFrames << "\r\n"
        << "  Bone hierarchies : " << hierarchies << "\r\n"
        << "  Bone-table rows  : " << boneEntries << "\r\n"
        << "  Inverse matrices : " << inverseBindMatrices << "\r\n"
        << "Pointers           : " << pointers.status() << "\r\n"
        << "  Relocation fields: " << relocationFields << "\r\n"
        << "  Required fields  : " << requiredPointers << "\r\n"
        << "  Missing fields   : " << missingRelocations << "\r\n"
        << "  Local / null     : " << localPointers << " / " << nullPointers << "\r\n"
        << "Checks use the stored MDL bytes, before preview filtering or skin-weight normalization.\r\n";
    if (storylandNativeModelTargetIsPs2(target))
        out << "PS2 part ranges and material references are checked here; DMA/VIF/VU commands require the separate graphics check.\r\n";
    else out << "Known PSP MDL strips use consecutive vertices; indexed/morph layouts are reported as LIMITED.\r\n";
    if (modelFamily == "SimpleModel")
        out << "SimpleModel: reachable Atomic/LOD records checked; the external model-info LOD count is not established by a standalone MDL.\r\n";
    out << "This validates model data, not original console execution.\r\n";
    if (!geometries.empty()) {
        out << "\r\nGeometry layouts (file offset, VTYPE, stride, strips, vertices, checked bytes)\r\n";
        for (const auto& geometry : geometries)
            out << pspHexValue(geometry.offset) << "  " << pspHexValue(geometry.vertexType) << "  "
                << geometry.stride << "  " << geometry.strips << "  " << geometry.vertices << "  " << geometry.bytes << "\r\n";
    }
    out << "\r\nNative structure result: " << (fatals != 0u ? "FAIL" : !complete() ? "LIMITED" : warnings != 0u ? "PASS WITH WARNINGS" : "PASS")
        << " | " << fatals << " errors, " << warnings << " warnings\r\n";
    if (includeIssues)
        for (const auto& issue : issues)
            out << (issue.severity == StorylandDmaIssueSeverity::Fatal ? "ERROR" : "WARNING")
                << " @ " << pspHexValue(issue.offset) << " | " << issue.message << "\r\n";
    if (omittedIssues != 0u) out << omittedIssues << " further issue messages omitted; totals include them.\r\n";
    return out.str();
}

StorylandPspDmaReport storylandValidatePspDmaGe(
    const StorylandModelFile& model, const std::vector<uint8_t>& bytes, const std::string& label,
    StorylandNativeModelTarget target) {
    (void)model;
    StorylandPspDmaReport report;
    report.label = label;
    report.byteSize = bytes.size();
    PspModelValidator(bytes, report, target).run();
    return report;
}

StorylandPspDmaReport storylandValidateLcsPs2Source(
    const StorylandModelFile& model, const std::vector<uint8_t>& bytes, const std::string& label) {
    (void)model;
    StorylandPspDmaReport report;
    report.label = label;
    report.byteSize = bytes.size();
    PspModelValidator(bytes, report, StorylandNativeModelTarget::LcsPs2, true).run();
    return report;
}
