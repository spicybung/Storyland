#pragma once

#include "src/leeds/leeds_archive.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <vector>

// This is a CPU-side render-triangle acceleration structure. It does not by
// itself enable AO: texture alpha, dynamic scene updates and shading still need
// to be connected to a renderer before it can be used for production lighting.
struct StorylandRenderRay {
    std::array<float, 3> origin{};
    std::array<float, 3> direction{};
    float minimum = 0.001f;
    float maximum = 100.0f;
};

struct StorylandRenderHit {
    float distance = std::numeric_limits<float>::infinity();
    uint32_t instance = UINT32_MAX;
    uint32_t triangle = UINT32_MAX;
    float barycentricU = 0.0f;
    float barycentricV = 0.0f;
};

namespace storyland_render_bvh {
using Point = std::array<float, 3>;

inline bool finite(const Point& point) {
    return std::isfinite(point[0]) && std::isfinite(point[1]) && std::isfinite(point[2]);
}
inline Point add(const Point& first, const Point& second) {
    return {first[0] + second[0], first[1] + second[1], first[2] + second[2]};
}
inline Point subtract(const Point& first, const Point& second) {
    return {first[0] - second[0], first[1] - second[1], first[2] - second[2]};
}
inline Point cross(const Point& first, const Point& second) {
    return {first[1] * second[2] - first[2] * second[1],
        first[2] * second[0] - first[0] * second[2],
        first[0] * second[1] - first[1] * second[0]};
}
inline float dot(const Point& first, const Point& second) {
    return first[0] * second[0] + first[1] * second[1] + first[2] * second[2];
}
struct Bounds {
    Point minimum{INFINITY, INFINITY, INFINITY};
    Point maximum{-INFINITY, -INFINITY, -INFINITY};
    void include(const Point& point) {
        for (unsigned axis = 0; axis < 3; ++axis) {
            minimum[axis] = std::min(minimum[axis], point[axis]);
            maximum[axis] = std::max(maximum[axis], point[axis]);
        }
    }
    void include(const Bounds& bounds) {
        include(bounds.minimum);
        include(bounds.maximum);
    }
    Point center() const {
        return {(minimum[0] + maximum[0]) * .5f, (minimum[1] + maximum[1]) * .5f,
            (minimum[2] + maximum[2]) * .5f};
    }
    bool intersects(const StorylandRenderRay& ray, float limit) const {
        float nearDistance = ray.minimum;
        float farDistance = std::min(ray.maximum, limit);
        for (unsigned axis = 0; axis < 3; ++axis) {
            if (std::abs(ray.direction[axis]) < 1.e-12f) {
                if (ray.origin[axis] < minimum[axis] || ray.origin[axis] > maximum[axis]) return false;
                continue;
            }
            const float inverse = 1.0f / ray.direction[axis];
            float first = (minimum[axis] - ray.origin[axis]) * inverse;
            float second = (maximum[axis] - ray.origin[axis]) * inverse;
            if (first > second) std::swap(first, second);
            nearDistance = std::max(nearDistance, first);
            farDistance = std::min(farDistance, second);
            if (nearDistance > farDistance) return false;
        }
        return true;
    }
};
struct Node {
    Bounds bounds{};
    uint32_t left = UINT32_MAX;
    uint32_t right = UINT32_MAX;
    uint32_t begin = 0;
    uint32_t count = 0;
};
inline Point transform(const std::array<float, 16>& matrix, const Point& point, float w) {
    return {matrix[0] * point[0] + matrix[4] * point[1] + matrix[8] * point[2] + matrix[12] * w,
        matrix[1] * point[0] + matrix[5] * point[1] + matrix[9] * point[2] + matrix[13] * w,
        matrix[2] * point[0] + matrix[6] * point[1] + matrix[10] * point[2] + matrix[14] * w};
}
inline bool inverseAffine(const std::array<float, 16>& matrix, std::array<float, 16>& inverse) {
    for (float value : matrix) if (!std::isfinite(value)) return false;
    if (std::abs(matrix[3]) > 1.e-6f || std::abs(matrix[7]) > 1.e-6f ||
        std::abs(matrix[11]) > 1.e-6f || std::abs(matrix[15] - 1.0f) > 1.e-6f) return false;
    const double a=matrix[0], b=matrix[4], c=matrix[8];
    const double d=matrix[1], e=matrix[5], f=matrix[9];
    const double g=matrix[2], h=matrix[6], i=matrix[10];
    const double determinant=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
    if (!std::isfinite(determinant) || std::abs(determinant) < 1.e-12) return false;
    const double scale=1.0/determinant;
    inverse={float((e*i-f*h)*scale),float((f*g-d*i)*scale),float((d*h-e*g)*scale),0,
        float((c*h-b*i)*scale),float((a*i-c*g)*scale),float((b*g-a*h)*scale),0,
        float((b*f-c*e)*scale),float((c*d-a*f)*scale),float((a*e-b*d)*scale),0,
        0,0,0,1};
    const Point translation{matrix[12], matrix[13], matrix[14]};
    const auto offset=transform(inverse, translation, 0);
    inverse[12]=-offset[0];inverse[13]=-offset[1];inverse[14]=-offset[2];
    for (float value : inverse) if (!std::isfinite(value)) return false;
    return true;
}
inline Bounds transformedBounds(const Bounds& bounds, const std::array<float, 16>& matrix) {
    Bounds result;
    for (unsigned corner=0;corner<8;++corner) {
        Point point{};
        for (unsigned axis=0;axis<3;++axis)
            point[axis]=(corner & (1u<<axis))?bounds.maximum[axis]:bounds.minimum[axis];
        result.include(transform(matrix,point,1));
    }
    return result;
}
inline bool validRay(const StorylandRenderRay& ray) {
    const float directionSquared=dot(ray.direction,ray.direction);
    return finite(ray.origin) && finite(ray.direction) && std::isfinite(ray.minimum) &&
        std::isfinite(ray.maximum) && ray.minimum >= 0 && ray.maximum >= ray.minimum &&
        std::isfinite(directionSquared) && directionSquared > 1.e-20f;
}
}

class StorylandRenderMeshBvh {
public:
    struct Triangle {
        storyland_render_bvh::Point a{}, b{}, c{};
        uint32_t source = UINT32_MAX;
    };

    bool build(const StorylandWorldMesh& mesh) {
        triangles.clear(); indices.clear(); nodes.clear();
        triangles.reserve(mesh.triangles.size());
        for (size_t index=0;index<mesh.triangles.size();++index) {
            const auto& face=mesh.triangles[index];
            if (face.a>=mesh.vertices.size() || face.b>=mesh.vertices.size() || face.c>=mesh.vertices.size()) continue;
            const auto point=[&](uint32_t vertex) {
                const auto& value=mesh.vertices[vertex];
                return storyland_render_bvh::Point{value.x,value.y,value.z};
            };
            const auto a=point(face.a), b=point(face.b), c=point(face.c);
            if (!storyland_render_bvh::finite(a) || !storyland_render_bvh::finite(b) ||
                !storyland_render_bvh::finite(c)) continue;
            const auto normal=storyland_render_bvh::cross(storyland_render_bvh::subtract(b,a),
                storyland_render_bvh::subtract(c,a));
            const float areaSquared=storyland_render_bvh::dot(normal,normal);
            if (!storyland_render_bvh::finite(normal) || !std::isfinite(areaSquared) ||
                areaSquared<1.e-20f || index>UINT32_MAX) continue;
            triangles.push_back({a,b,c,uint32_t(index)});
        }
        if (triangles.empty() || triangles.size()>UINT32_MAX) return false;
        indices.resize(triangles.size());
        std::iota(indices.begin(),indices.end(),0u);
        nodes.reserve(triangles.size()/2+1);
        buildNode(0,uint32_t(indices.size()));
        return true;
    }
    bool empty() const { return nodes.empty(); }
    size_t triangleCount() const { return triangles.size(); }
    size_t nodeCount() const { return nodes.size(); }
    size_t memoryBytes() const {
        return triangles.capacity()*sizeof(Triangle)+indices.capacity()*sizeof(uint32_t)+
            nodes.capacity()*sizeof(storyland_render_bvh::Node);
    }
    const storyland_render_bvh::Bounds& bounds() const { return nodes.front().bounds; }
    bool trace(const StorylandRenderRay& ray, StorylandRenderHit& hit) const {
        return traceFiltered(ray,hit,[](uint32_t,float,float){return true;});
    }
    template<class Accept>
    bool traceFiltered(const StorylandRenderRay& ray, StorylandRenderHit& hit,Accept accept) const {
        if (empty() || !storyland_render_bvh::validRay(ray)) return false;
        bool found=false;
        std::array<uint32_t,64> stack{};size_t stackSize=1;
        while (stackSize) {
            const uint32_t index=stack[--stackSize];
            const auto& node=nodes[index];
            if (!node.bounds.intersects(ray,hit.distance)) continue;
            if (!node.count) {stack[stackSize++]=node.left;stack[stackSize++]=node.right;continue;}
            for (uint32_t entry=node.begin;entry<node.begin+node.count;++entry) {
                const auto& triangle=triangles[indices[entry]];
                const auto edge1=storyland_render_bvh::subtract(triangle.b,triangle.a);
                const auto edge2=storyland_render_bvh::subtract(triangle.c,triangle.a);
                const auto p=storyland_render_bvh::cross(ray.direction,edge2);
                const float determinant=storyland_render_bvh::dot(edge1,p);
                if (!std::isfinite(determinant) || std::abs(determinant)<1.e-9f) continue;
                const float inverse=1.0f/determinant;
                const auto offset=storyland_render_bvh::subtract(ray.origin,triangle.a);
                const float u=storyland_render_bvh::dot(offset,p)*inverse;
                if (!std::isfinite(u) || u<0 || u>1) continue;
                const auto q=storyland_render_bvh::cross(offset,edge1);
                const float v=storyland_render_bvh::dot(ray.direction,q)*inverse;
                if (!std::isfinite(v) || v<0 || u+v>1) continue;
                const float distance=storyland_render_bvh::dot(edge2,q)*inverse;
                if (!std::isfinite(distance) || distance<ray.minimum || distance>ray.maximum || distance>=hit.distance) continue;
                if (!accept(triangle.source,u,v)) continue;
                hit.distance=distance;hit.triangle=triangle.source;
                hit.barycentricU=u;hit.barycentricV=v;found=true;
            }
        }
        return found;
    }
private:
    uint32_t buildNode(uint32_t begin,uint32_t end) {
        using namespace storyland_render_bvh;
        const uint32_t result=uint32_t(nodes.size());nodes.emplace_back();
        Bounds bounds,centers;
        for (uint32_t entry=begin;entry<end;++entry) {
            const auto& triangle=triangles[indices[entry]];
            Bounds face;face.include(triangle.a);face.include(triangle.b);face.include(triangle.c);
            bounds.include(face);centers.include(face.center());
        }
        nodes[result].bounds=bounds;
        if (end-begin<=8) {nodes[result].begin=begin;nodes[result].count=end-begin;return result;}
        unsigned axis=0;
        for (unsigned candidate=1;candidate<3;++candidate)
            if (centers.maximum[candidate]-centers.minimum[candidate]>
                centers.maximum[axis]-centers.minimum[axis]) axis=candidate;
        const uint32_t middle=begin+(end-begin)/2;
        const auto center=[&](uint32_t triangle) {
            const auto& face=triangles[triangle];
            return (face.a[axis]+face.b[axis]+face.c[axis])/3.0f;
        };
        std::nth_element(indices.begin()+begin,indices.begin()+middle,indices.begin()+end,
            [&](uint32_t first,uint32_t second){return center(first)<center(second);});
        const uint32_t left=buildNode(begin,middle),right=buildNode(middle,end);
        nodes[result].left=left;nodes[result].right=right;
        return result;
    }
    std::vector<Triangle> triangles;
    std::vector<uint32_t> indices;
    std::vector<storyland_render_bvh::Node> nodes;
};

class StorylandRenderSceneBvh {
public:
    struct Input {
        std::shared_ptr<const StorylandRenderMeshBvh> mesh;
        std::array<float,16> transform{};
        uint32_t id=UINT32_MAX;
    };
    void build(const std::vector<Input>& inputs) {
        instances.clear();nodes.clear();indices.clear();
        for (const auto& input:inputs) {
            if (!input.mesh || input.mesh->empty()) continue;
            Instance instance;instance.mesh=input.mesh;instance.id=input.id;
            if (!storyland_render_bvh::inverseAffine(input.transform,instance.inverse)) continue;
            instance.bounds=storyland_render_bvh::transformedBounds(input.mesh->bounds(),input.transform);
            if (!storyland_render_bvh::finite(instance.bounds.minimum) ||
                !storyland_render_bvh::finite(instance.bounds.maximum)) continue;
            instances.push_back(std::move(instance));
        }
        if (instances.empty() || instances.size()>UINT32_MAX) return;
        indices.resize(instances.size());std::iota(indices.begin(),indices.end(),0u);
        nodes.reserve(instances.size()*2);buildNode(0,uint32_t(indices.size()));
    }
    size_t instanceCount() const { return instances.size(); }
    size_t nodeCount() const { return nodes.size(); }
    size_t memoryBytes() const {
        return instances.capacity()*sizeof(Instance)+indices.capacity()*sizeof(uint32_t)+
            nodes.capacity()*sizeof(storyland_render_bvh::Node);
    }
    bool trace(const StorylandRenderRay& ray, StorylandRenderHit& hit) const {
        return traceFiltered(ray,hit,[](uint32_t,uint32_t,float,float){return true;});
    }
    template<class Accept>
    bool traceFiltered(const StorylandRenderRay& ray, StorylandRenderHit& hit,Accept accept) const {
        if (nodes.empty() || !storyland_render_bvh::validRay(ray)) return false;
        bool found=false;std::array<uint32_t,64> stack{};size_t stackSize=1;
        while (stackSize) {
            const auto index=stack[--stackSize];
            const auto& node=nodes[index];
            if (!node.bounds.intersects(ray,hit.distance)) continue;
            if (!node.count) {stack[stackSize++]=node.left;stack[stackSize++]=node.right;continue;}
            for (uint32_t entry=node.begin;entry<node.begin+node.count;++entry) {
                const auto& instance=instances[indices[entry]];
                if (!instance.bounds.intersects(ray,hit.distance)) continue;
                StorylandRenderRay local=ray;
                local.origin=storyland_render_bvh::transform(instance.inverse,ray.origin,1);
                local.direction=storyland_render_bvh::transform(instance.inverse,ray.direction,0);
                StorylandRenderHit candidate=hit;
                if (instance.mesh->traceFiltered(local,candidate,[&](uint32_t triangle,float u,float v) {
                    return accept(instance.id,triangle,u,v);
                })) {
                    candidate.instance=instance.id;hit=candidate;found=true;
                }
            }
        }
        return found;
    }
private:
    struct Instance {
        std::shared_ptr<const StorylandRenderMeshBvh> mesh;
        std::array<float,16> inverse{};
        storyland_render_bvh::Bounds bounds{};
        uint32_t id=UINT32_MAX;
    };
    uint32_t buildNode(uint32_t begin,uint32_t end) {
        using namespace storyland_render_bvh;
        const uint32_t result=uint32_t(nodes.size());nodes.emplace_back();
        Bounds bounds,centers;
        for (uint32_t entry=begin;entry<end;++entry) {
            const auto& instance=instances[indices[entry]];
            bounds.include(instance.bounds);centers.include(instance.bounds.center());
        }
        nodes[result].bounds=bounds;
        if (end-begin<=4) {nodes[result].begin=begin;nodes[result].count=end-begin;return result;}
        unsigned axis=0;
        for (unsigned candidate=1;candidate<3;++candidate)
            if (centers.maximum[candidate]-centers.minimum[candidate]>
                centers.maximum[axis]-centers.minimum[axis]) axis=candidate;
        const uint32_t middle=begin+(end-begin)/2;
        std::nth_element(indices.begin()+begin,indices.begin()+middle,indices.begin()+end,
            [&](uint32_t first,uint32_t second){
                return instances[first].bounds.center()[axis]<instances[second].bounds.center()[axis];
            });
        const uint32_t left=buildNode(begin,middle),right=buildNode(middle,end);
        nodes[result].left=left;nodes[result].right=right;return result;
    }
    std::vector<Instance> instances;
    std::vector<uint32_t> indices;
    std::vector<storyland_render_bvh::Node> nodes;
};
