#pragma once

#include "src/graphics/storyland_render_geometry_bvh.h"

#include <atomic>
#include <condition_variable>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// Callers snapshot the selected render meshes and placement transforms on the
// owning thread. Mesh buffers are shared copy-on-write; the worker never reads
// the mutable archive, streaming state, renderer or OpenGL context.
struct StorylandRenderGeometrySnapshot {
    struct Material {
        uint32_t id=UINT32_MAX;
        bool known=true;
        bool textured=false;
        bool opaque=false;
        uint8_t minimumAlpha=0;
        int width=0;
        int height=0;
        StorylandSharedBuffer<uint8_t> rgba;
    };
    struct Placement {
        uint32_t meshIndex=UINT32_MAX;
        std::array<float,16> transform{};
        uint32_t id=UINT32_MAX;
        bool requireOpaqueMaterials=false;
        bool vertexAlpha=false;
        bool alphaTest=true;
        bool alphaTestTexturedOnly=false;
        std::vector<Material> materials;
    };
    uint64_t generation=0;
    std::vector<StorylandWorldMesh> meshes;
    std::vector<Placement> placements;
};

// Add the exact selected render meshes and their current transforms while on
// the owning thread. A generation must change when streaming, placement,
// visibility or model swaps change; stale generations must not be used.
class StorylandRenderGeometrySnapshotBuilder {
public:
    explicit StorylandRenderGeometrySnapshotBuilder(uint64_t generation) {
        snapshot.generation=generation;
    }
    void add(const StorylandWorldMesh& mesh,const float* transform,uint32_t id,
        std::vector<StorylandRenderGeometrySnapshot::Material> materials={},
        bool requireOpaqueMaterials=false,bool vertexAlpha=false,bool alphaTest=true,
        bool alphaTestTexturedOnly=false) {
        if (!transform || mesh.vertices.empty() || mesh.triangles.empty()) return;
        auto found=meshIndices.find(&mesh);
        if (found==meshIndices.end()) {
            if (snapshot.meshes.size()>=UINT32_MAX) return;
            const auto index=uint32_t(snapshot.meshes.size());
            snapshot.meshes.push_back(mesh);
            found=meshIndices.emplace(&mesh,index).first;
        }
        StorylandRenderGeometrySnapshot::Placement placement;
        placement.meshIndex=found->second;placement.id=id;
        placement.materials=std::move(materials);
        placement.requireOpaqueMaterials=requireOpaqueMaterials;
        placement.vertexAlpha=vertexAlpha;
        placement.alphaTest=alphaTest;
        placement.alphaTestTexturedOnly=alphaTestTexturedOnly;
        std::copy_n(transform,16,placement.transform.begin());
        snapshot.placements.push_back(placement);
    }
    StorylandRenderGeometrySnapshot finish() {
        meshIndices.clear();
        return std::move(snapshot);
    }
private:
    StorylandRenderGeometrySnapshot snapshot;
    std::unordered_map<const StorylandWorldMesh*,uint32_t> meshIndices;
};

class StorylandRenderGeometryWorker {
public:
    struct Result {
        uint64_t generation=0;
        StorylandRenderSceneBvh scene;
        size_t meshCount=0;
        size_t triangleCount=0;
        size_t memoryBytes=0;
        std::vector<uint32_t> includedPlacements;
        std::vector<StorylandWorldMesh> sourceMeshes;
        std::unordered_map<uint32_t,StorylandRenderGeometrySnapshot::Placement> sourcePlacements;
        bool materialFiltering=false;

        bool accepts(uint32_t instance,uint32_t triangle,float u,float v) const {
            if(!materialFiltering)return true;
            const auto found=sourcePlacements.find(instance);
            if(found==sourcePlacements.end()||found->second.meshIndex>=sourceMeshes.size())return false;
            const auto& placement=found->second;
            if(!placement.alphaTest)return true;
            const auto& mesh=sourceMeshes[placement.meshIndex];
            if(triangle>=mesh.triangles.size())return false;
            const auto& face=mesh.triangles[triangle];
            if(face.a>=mesh.vertices.size()||face.b>=mesh.vertices.size()||face.c>=mesh.vertices.size())return false;
            const auto& a=mesh.vertices[face.a];const auto& b=mesh.vertices[face.b];const auto& c=mesh.vertices[face.c];
            const float w=1.0f-u-v;
            float alpha=1.0f;
            if(placement.vertexAlpha) {
                const auto value=[](const StorylandWorldMeshVertex& vertex){return vertex.hasPrelight?float(vertex.alpha)/255.0f:1.0f;};
                alpha=w*value(a)+u*value(b)+v*value(c);
            }
            if(!placement.requireOpaqueMaterials)return alpha>.08f;
            const auto material=std::find_if(placement.materials.begin(),placement.materials.end(),
                [&](const auto& item){return item.id==face.textureId;});
            if(material==placement.materials.end()||!material->known)return false;
            if(placement.alphaTestTexturedOnly&&!material->textured)return true;
            if(material->textured&&!material->opaque&&
                alpha*float(material->minimumAlpha)/255.0f<=.08f) {
                if(material->width<=0||material->height<=0 ||
                    material->rgba.size()!=size_t(material->width)*size_t(material->height)*4u)return false;
                const float texU=w*a.u+u*b.u+v*c.u,texV=w*a.v+u*b.v+v*c.v;
                if(!std::isfinite(texU)||!std::isfinite(texV))return false;
                const float x=(texU-std::floor(texU))*float(material->width)-.5f;
                const float y=(texV-std::floor(texV))*float(material->height)-.5f;
                const int x0=int(std::floor(x)),y0=int(std::floor(y));
                const float fx=x-float(x0),fy=y-float(y0);
                const auto wrap=[](int value,int size){int wrapped=value%size;return wrapped<0?wrapped+size:wrapped;};
                const auto sample=[&](int px,int py){
                    const size_t index=(size_t(wrap(py,material->height))*size_t(material->width)+
                        size_t(wrap(px,material->width)))*4u+3u;
                    return float(material->rgba[index])/255.0f;
                };
                const float top=sample(x0,y0)*(1-fx)+sample(x0+1,y0)*fx;
                const float bottom=sample(x0,y0+1)*(1-fx)+sample(x0+1,y0+1)*fx;
                alpha*=top*(1-fy)+bottom*fy;
            }
            return std::isfinite(alpha)&&alpha>.08f;
        }
    };
    StorylandRenderGeometryWorker():worker([this]{run();}) {}
    StorylandRenderGeometryWorker(const StorylandRenderGeometryWorker&)=delete;
    StorylandRenderGeometryWorker& operator=(const StorylandRenderGeometryWorker&)=delete;
    ~StorylandRenderGeometryWorker() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping=true;
            ++sequence;
            pending.reset();
        }
        wake.notify_one();
        worker.join();
    }
    void setPaused(bool value) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            paused=value;
        }
        wake.notify_one();
    }
    void submit(StorylandRenderGeometrySnapshot snapshot) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            ++sequence;
            completed.reset();
            pending=std::move(snapshot);
        }
        wake.notify_one();
    }
    void cancel() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            ++sequence;
            pending.reset();
            completed.reset();
        }
        wake.notify_one();
    }
    std::shared_ptr<const Result> result(uint64_t generation) const {
        std::lock_guard<std::mutex> lock(mutex);
        if (!completed || completed->generation!=generation) return {};
        return completed;
    }
private:
    void run() {
        for (;;) {
            StorylandRenderGeometrySnapshot snapshot;
            uint64_t job=0;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait(lock,[&]{return stopping||(!paused&&pending.has_value());});
                if (stopping) return;
                snapshot=std::move(*pending);pending.reset();job=sequence.load();
            }
            auto result=std::make_shared<Result>();
            result->generation=snapshot.generation;
            std::vector<std::shared_ptr<const StorylandRenderMeshBvh>> meshes(snapshot.meshes.size());
            auto slice=std::chrono::steady_clock::now();
            for (size_t index=0;index<snapshot.meshes.size() && sequence.load()==job;++index) {
                auto mesh=std::make_shared<StorylandRenderMeshBvh>();
                if (!mesh->build(snapshot.meshes[index]))continue;
                result->triangleCount+=mesh->triangleCount();result->memoryBytes+=mesh->memoryBytes();++result->meshCount;
                meshes[index]=std::move(mesh);
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    wake.wait(lock,[&]{return stopping||sequence.load()!=job||!paused;});
                    if(stopping||sequence.load()!=job)break;
                }
                const auto now=std::chrono::steady_clock::now();
                if (now-slice>=std::chrono::milliseconds(2)) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    slice=std::chrono::steady_clock::now();
                }
            }
            if (sequence.load()!=job)continue;
            std::vector<StorylandRenderSceneBvh::Input> inputs;
            inputs.reserve(snapshot.placements.size());
            std::unordered_map<const uint8_t*,uint8_t> minimumTextureAlpha;
            for (auto& placement:snapshot.placements) {
                if (sequence.load()!=job)break;
                if (placement.meshIndex>=meshes.size()||!meshes[placement.meshIndex])continue;
                for(auto& material:placement.materials) {
                    if(!material.known||!material.textured)continue;
                    if(material.width<=0||material.height<=0||
                        material.rgba.size()!=size_t(material.width)*size_t(material.height)*4u) {
                        material.known=false;continue;
                    }
                    const auto* pixels=material.rgba.data();
                    auto found=minimumTextureAlpha.find(pixels);
                    if(found==minimumTextureAlpha.end()) {
                        uint8_t minimum=255;
                        for(size_t alpha=3;alpha<material.rgba.size();alpha+=4)
                            minimum=std::min(minimum,pixels[alpha]);
                        found=minimumTextureAlpha.emplace(pixels,minimum).first;
                    }
                    material.minimumAlpha=found->second;
                    material.opaque=material.minimumAlpha==255;
                }
                result->materialFiltering|=placement.requireOpaqueMaterials||placement.vertexAlpha;
                inputs.push_back({meshes[placement.meshIndex],placement.transform,placement.id});
                result->includedPlacements.push_back(placement.id);
                result->sourcePlacements.emplace(placement.id,std::move(placement));
            }
            if (sequence.load()!=job)continue;
            result->scene.build(inputs);
            result->sourceMeshes=std::move(snapshot.meshes);
            result->memoryBytes+=result->scene.memoryBytes();
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (!stopping && sequence.load()==job) completed=std::move(result);
            }
        }
    }
    mutable std::mutex mutex;
    std::condition_variable wake;
    std::optional<StorylandRenderGeometrySnapshot> pending;
    std::shared_ptr<const Result> completed;
    std::atomic<uint64_t> sequence{0};
    bool stopping=false;
    bool paused=false;
    std::thread worker;
};
