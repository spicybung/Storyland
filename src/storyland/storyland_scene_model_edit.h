#pragma once

#include "src/leeds/leeds_dtz.h"
#include "src/leeds/leeds_model.h"
#include "src/leeds/leeds_model_native_export.h"
#include "src/validation/storyland_model_validator.h"
#include <algorithm>
#include <filesystem>
#include <utility>

namespace StorylandSceneModelEdit {

inline uint32_t word(const std::vector<uint8_t>& bytes, size_t offset) {
    if (offset > bytes.size() || bytes.size() - offset < 4) return 0;
    return uint32_t(bytes[offset]) | (uint32_t(bytes[offset + 1]) << 8) |
        (uint32_t(bytes[offset + 2]) << 16) | (uint32_t(bytes[offset + 3]) << 24);
}

inline void writeWord(std::vector<uint8_t>& bytes, size_t offset, uint32_t value) {
    for (size_t index = 0; index < 4; ++index) bytes[offset + index] = uint8_t(value >> (index * 8));
}

struct SimpleIdentity {
    uint32_t atomic = 0, linkA = 0, linkB = 0, modelVisibility = 0;
};

inline bool readSimpleIdentity(const std::vector<uint8_t>& bytes, SimpleIdentity& identity) {
    identity = {};
    const uint32_t length = word(bytes, 8), atomic = word(bytes, 0x20);
    if (word(bytes, 0) != 0x006D646Cu || length < 0x24 || length > bytes.size() ||
        !atomic || uint64_t(atomic) + 0x34 > length || word(bytes, atomic) != 0x0004AA01u ||
        word(bytes, size_t(atomic) + 0x18) || word(bytes, size_t(atomic) + 0x2C)) return false;
    const auto geometry = word(bytes, size_t(atomic) + 0x14);
    if (!geometry || uint64_t(geometry) + 0x20 > length) return false;
    identity = {atomic, word(bytes, size_t(atomic) + 0x1C), word(bytes, size_t(atomic) + 0x20),
        word(bytes, size_t(atomic) + 0x28)};
    return true;
}

inline bool retargetSimpleIdentity(const std::vector<uint8_t>& original,
    std::vector<uint8_t>& replacement, uint32_t model, std::string& error) {
    SimpleIdentity source, candidate;
    if (model > 65535 || !readSimpleIdentity(original, source) || !readSimpleIdentity(replacement, candidate)) {
        error = "The replacement must retain the selected PS2 SimpleModel atomic layout.";
        return false;
    }
    writeWord(replacement, size_t(candidate.atomic) + 0x1C, source.linkA);
    writeWord(replacement, size_t(candidate.atomic) + 0x20, source.linkB);
    const auto visibility = (source.modelVisibility & 65535) == model ?
        source.modelVisibility & 0xFFFF0000u : candidate.modelVisibility & 0xFFFF0000u;
    writeWord(replacement, size_t(candidate.atomic) + 0x28, visibility | model);
    return true;
}

inline bool matchingSkeleton(const StorylandModelFile& original, const StorylandModelFile& replacement) {
    const auto& before = original.armatureBones();
    const auto& after = replacement.armatureBones();
    return before.size() == after.size() && std::equal(before.begin(), before.end(), after.begin(),
        [](const auto& left, const auto& right) {
            return left.boneId == right.boneId && left.nodeId == right.nodeId &&
                left.parentIndex == right.parentIndex && left.retailHierarchyId == right.retailHierarchyId &&
                left.retailHierarchyOrdinal == right.retailHierarchyOrdinal;
        });
}

inline StorylandNativeModelTarget nativeTarget(const StorylandDtzArchive& archive) {
    if (archive.gameVariant() == StorylandDtzGameVariant::Vcs)
        return archive.isPsp() ? StorylandNativeModelTarget::VcsPsp : StorylandNativeModelTarget::VcsPs2;
    if (archive.gameVariant() == StorylandDtzGameVariant::Lcs)
        return archive.isPsp() ? StorylandNativeModelTarget::LcsPsp : StorylandNativeModelTarget::LcsPs2;
    return StorylandNativeModelTarget::Auto;
}

inline bool conversionTarget(StorylandNativeModelTarget native, StorylandModelConversion::Target& target) {
    switch (native) {
    case StorylandNativeModelTarget::LcsPsp: target = StorylandModelConversion::Target::LcsPspMdl; return true;
    case StorylandNativeModelTarget::LcsPs2: target = StorylandModelConversion::Target::LcsPs2Mdl; return true;
    case StorylandNativeModelTarget::VcsPsp: target = StorylandModelConversion::Target::VcsPspMdl; return true;
    case StorylandNativeModelTarget::VcsPs2: target = StorylandModelConversion::Target::VcsPs2Mdl; return true;
    default: return false;
    }
}

}

inline bool storylandValidateNativeSceneModelReplacement(const StorylandModelFile& original,
    const std::vector<uint8_t>& bytes, const std::wstring& path, StorylandNativeModelTarget target,
    StorylandModelFile& decoded, std::string& error) {
    error.clear();
    if (StorylandSceneModelEdit::word(bytes, 0) != 0x006D646Cu || target == StorylandNativeModelTarget::Auto) {
        error = "Choose a native MDL for the loaded LCS or VCS platform.";
        return false;
    }
    StorylandModelFile candidate;
    const bool loaded = original.modelKind() == StorylandModelKind::VehicleModel ?
        candidate.loadNativeVehicleFromMemory(bytes, path, error) : candidate.loadFromMemory(bytes, path, error);
    if (!loaded) return false;
    if (candidate.modelKind() != original.modelKind() || candidate.previewTriangles().empty()) {
        error = "The replacement must contain geometry of the same native model type.";
        return false;
    }
    if (!StorylandSceneModelEdit::matchingSkeleton(original, candidate)) {
        error = "The replacement's bone identities, animation order and parents must match the running skeleton.";
        return false;
    }
    const auto integrity = storylandValidateModelIntegrity(candidate, bytes,
        std::filesystem::path(path).u8string(), target);
    if (!integrity.safe()) { error = integrity.text(); return false; }
    if (!integrity.pspChecked) {
        const auto graphics = storylandValidateModelPs2Graphics(integrity, bytes, "scene replacement");
        if (!graphics.safe() || !graphics.declaredDmaRoots || !graphics.vifStreams) {
            error = graphics.text();
            return false;
        }
    }
    decoded = std::move(candidate);
    return true;
}

inline bool storylandReplaceNativeSceneModel(StorylandDtzArchive& archive, uint32_t model,
    const std::vector<uint8_t>& source, const std::wstring& path, const StorylandModelFile* liveModel,
    StorylandModelFile& decoded, std::string& report, std::string& error, bool* convertedResult = nullptr) {
    report.clear();
    error.clear();
    if (convertedResult) *convertedResult = false;
    const auto& native = archive.unpackedBytes();
    const auto table = StorylandSceneModelEdit::word(native, 0x3C);
    if (model > 65535 || model >= StorylandSceneModelEdit::word(native, 0x38) || !table ||
        uint64_t(table) + uint64_t(model) * 4 + 4 > native.size()) {
        error = "The selected model is unavailable in the loaded game.";
        return false;
    }
    const auto info = StorylandSceneModelEdit::word(native, size_t(table) + size_t(model) * 4);
    if (info < 32 || uint64_t(info) + 0x24 > native.size()) {
        error = "The selected model has no readable native model information.";
        return false;
    }
    size_t entry = 0;
    std::string name;
    std::vector<uint8_t> originalBytes;
    if (!archive.findModelDirEntryByModelId(model, entry, name) ||
        !archive.extractDirEntryBytes(entry, originalBytes, error)) {
        if (error.empty()) error = "This model has no verified GAME.DTZ model entry.";
        return false;
    }
    StorylandModelFile original;
    const auto originalPath = std::filesystem::u8path(name).wstring();
    const bool vehicle = native[size_t(info) + 0x10] == 6;
    if (!(vehicle ? original.loadNativeVehicleFromMemory(originalBytes, originalPath, error) :
        original.loadFromMemory(originalBytes, originalPath, error))) return false;
    if (liveModel && (liveModel->modelKind() != original.modelKind() ||
        !StorylandSceneModelEdit::matchingSkeleton(*liveModel, original))) {
        error = "The live model no longer matches this archive resource. Reload the model before replacing it.";
        return false;
    }
    std::vector<uint8_t> bytes = source;
    const auto target = StorylandSceneModelEdit::nativeTarget(archive);
    const bool nativeSource = StorylandSceneModelEdit::word(bytes, 0) == 0x006D646Cu;
    const auto detected = nativeSource ? storylandDetectNativeModelTarget(source) : StorylandNativeModelTarget::Auto;
    const bool otherPlatform = nativeSource && detected != StorylandNativeModelTarget::Auto &&
        storylandNativeModelTargetIsPsp(detected) != storylandNativeModelTargetIsPsp(target);
    const bool otherGame = nativeSource &&
        ((detected == StorylandNativeModelTarget::LcsPsp && target == StorylandNativeModelTarget::VcsPsp) ||
         (detected == StorylandNativeModelTarget::VcsPsp && target == StorylandNativeModelTarget::LcsPsp) ||
         (detected == StorylandNativeModelTarget::LcsPs2 && target == StorylandNativeModelTarget::VcsPs2) ||
         (detected == StorylandNativeModelTarget::VcsPs2 && target == StorylandNativeModelTarget::LcsPs2));
    bool converted = false;
    if (!nativeSource || otherPlatform || otherGame) {
        if (original.modelKind() != StorylandModelKind::SimpleModel) {
            error = "This model has linked parts or animation data that cannot be preserved by the available conversion. Choose a compatible native MDL.";
            return false;
        }
        StorylandModelFile donor;
        StorylandModelConversion::Target conversion;
        if (!StorylandSceneModelEdit::conversionTarget(target, conversion)) {
            error = "The loaded game and platform could not be identified for model conversion.";
            return false;
        }
        if (!donor.loadFromMemory(source, path, error)) return false;
        if (!donor.preview2dfxLights().empty()) {
            error = "The source model has 2D effects that cannot yet be included in a converted native model.";
            return false;
        }
        for (const auto& uv : donor.previewTexcoords()) {
            if (uv.hasSecondary) {
                error = "The source model uses a second UV set which this native model conversion cannot preserve.";
                return false;
            }
        }
        const auto& donorPoints = donor.previewPoints();
        const bool someNormals = std::any_of(donorPoints.begin(), donorPoints.end(),
            [](const auto& point) { return point.hasNormal; });
        const bool allNormals = std::all_of(donorPoints.begin(), donorPoints.end(),
            [](const auto& point) { return point.hasNormal; });
        if (someNormals && (!allNormals || !StorylandModelConversion::isPsp(conversion))) {
            error = "This conversion cannot preserve the source model's normals for the selected platform.";
            return false;
        }
        if (nativeSource) {
            const auto sourceIntegrity = storylandValidateModelIntegrity(donor, source,
                std::filesystem::path(path).u8string(), detected);
            if (!sourceIntegrity.safe()) { error = sourceIntegrity.text(); return false; }
        }
        if (!StorylandModelConversion::convert(donor, conversion, bytes, error)) return false;
        converted = true;
    }
    StorylandSceneModelEdit::SimpleIdentity identity;
    if (!archive.isPsp() && original.modelKind() == StorylandModelKind::SimpleModel &&
        StorylandSceneModelEdit::readSimpleIdentity(originalBytes, identity) &&
        !StorylandSceneModelEdit::retargetSimpleIdentity(originalBytes, bytes, model, error)) return false;
    StorylandModelFile candidate;
    if (!storylandValidateNativeSceneModelReplacement(original, bytes, path,
        target, candidate, error)) return false;
    if (!archive.replaceModelDirEntryBytes(entry, bytes, report, error)) return false;
    if (converted) report += "\nThe replacement was converted to the loaded game's native SimpleModel format.";
    if (convertedResult) *convertedResult = converted;
    decoded = std::move(candidate);
    return true;
}
