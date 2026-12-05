#pragma once

#include "src/leeds/leeds_archive.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// Exact equality avoids reusing AO after a selected model or placement changes.
// The owning renderer must also rebuild on texture, material or scene changes.
struct StorylandGeometryAoPlacementKey {
    const void* vertices=nullptr;
    const void* triangles=nullptr;
    size_t vertexCount=0;
    size_t triangleCount=0;
    uint32_t id=UINT32_MAX;
    std::array<float,16> transform{};
    bool operator==(const StorylandGeometryAoPlacementKey& other) const {
        return vertices==other.vertices && triangles==other.triangles &&
            vertexCount==other.vertexCount && triangleCount==other.triangleCount &&
            id==other.id && transform==other.transform;
    }
};

inline StorylandGeometryAoPlacementKey storylandGeometryAoPlacementKey(
    const StorylandWorldMesh& mesh,const float* transform,uint32_t id) {
    StorylandGeometryAoPlacementKey result;
    result.vertices=mesh.vertices.data();result.triangles=mesh.triangles.data();
    result.vertexCount=mesh.vertices.size();result.triangleCount=mesh.triangles.size();result.id=id;
    if(transform)std::copy_n(transform,16,result.transform.begin());
    return result;
}

struct StorylandGeometryAoTextureKey {
    const void* pixels=nullptr;
    size_t count=0;
    int width=0;
    int height=0;
    uint32_t flags=0;
    bool operator==(const StorylandGeometryAoTextureKey& other) const {
        return pixels==other.pixels && count==other.count && width==other.width &&
            height==other.height && flags==other.flags;
    }
};
inline StorylandGeometryAoTextureKey storylandGeometryAoTextureKey(
    const StorylandDirectTextureResource& texture) {
    return {texture.rgba.data(),texture.rgba.size(),texture.width,texture.height,
        (uint32_t(texture.formatFlags)<<16)|texture.rasterFlags};
}
