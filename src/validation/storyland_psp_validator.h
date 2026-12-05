#pragma once

#include "src/validation/storyland_dma_validator.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class StorylandModelFile;

// Archive context takes precedence over a damaged model's own platform clues.
enum class StorylandNativeModelTarget { Auto, Psp, Ps2, LcsPsp, VcsPsp, LcsPs2, VcsPs2 };
StorylandNativeModelTarget storylandDetectNativeModelTarget(const std::vector<uint8_t>& bytes);
const char* storylandNativeModelTargetName(StorylandNativeModelTarget target);
bool storylandNativeModelTargetIsPsp(StorylandNativeModelTarget target);
bool storylandNativeModelTargetIsPs2(StorylandNativeModelTarget target);

struct StorylandPspCheckCategory {
    uint64_t checked = 0;
    uint32_t warnings = 0;
    uint32_t fatals = 0;
    uint32_t unsupported = 0;
    bool examined = false;

    bool complete() const { return examined && unsupported == 0; }
    const char* status() const;
};

struct StorylandPspGeometryCheck {
    uint32_t offset = 0;
    uint32_t vertexType = 0;
    uint32_t stride = 0;
    uint32_t strips = 0;
    uint64_t vertices = 0;
    uint64_t bytes = 0;
};

struct StorylandPspDmaReport {
    std::string label;
    size_t byteSize = 0;
    uint32_t geometryBlocks = 0;
    uint32_t meshStreams = 0;
    uint32_t vertexStreams = 0;
    uint64_t sourceVertices = 0;
    uint64_t sourceTriangles = 0;
    uint64_t vertexBytes = 0;
    uint64_t weightedVertices = 0;
    uint64_t skinInfluences = 0;
    uint32_t atomics = 0;
    uint32_t frames = 0;
    uint32_t rootFrames = 0;
    uint32_t hierarchies = 0;
    uint32_t boneEntries = 0;
    uint32_t inverseBindMatrices = 0;
    uint32_t relocationFields = 0;
    uint32_t requiredPointers = 0;
    uint32_t missingRelocations = 0;
    uint32_t localPointers = 0;
    uint32_t nullPointers = 0;
    uint32_t omittedIssues = 0;
    bool recognized = false;
    StorylandNativeModelTarget target = StorylandNativeModelTarget::Auto;
    std::string modelFamily;
    uint32_t extraAtomics = 0;
    uint32_t runtimeBacklinks = 0;
    StorylandPspCheckCategory vertexArrays;
    StorylandPspCheckCategory hierarchy;
    StorylandPspCheckCategory pointers;
    std::vector<StorylandPspGeometryCheck> geometries;
    std::vector<StorylandPs2DmaRegion> ps2DmaRegions;
    uint32_t warnings = 0;
    uint32_t fatals = 0;
    std::vector<StorylandDmaIssue> issues;

    bool complete() const {
        return recognized && vertexArrays.complete() && hierarchy.complete() && pointers.complete();
    }
    bool safe() const { return fatals == 0 && complete(); }
    std::string text(bool includeIssues = true) const;
};

bool storylandModelUsesPspMdl(const std::vector<uint8_t>& bytes);

StorylandPspDmaReport storylandValidatePspDmaGe(
    const StorylandModelFile& model,
    const std::vector<uint8_t>& bytes,
    const std::string& label,
    StorylandNativeModelTarget target = StorylandNativeModelTarget::Auto
);

StorylandPspDmaReport storylandValidateLcsPs2Source(
    const StorylandModelFile& model, const std::vector<uint8_t>& bytes, const std::string& label
);
