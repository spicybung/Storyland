#pragma once

#include "src/graphics/storyland_render_geometry_ao.h"
#include "src/graphics/storyland_render_geometry_bvh_async.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

// Jobs own a copy-on-write mesh snapshot and immutable scene. Callers must
// advance the generation whenever the rendered scene or placement changes.
// Material-aware scenes test texture and vertex alpha for each ray hit.
// Unresolved or animated texture data must be marked unknown by the caller.
class StorylandGeometryAoWorker {
public:
    struct Job {
        std::shared_ptr<const StorylandRenderGeometryWorker::Result> geometry;
        StorylandWorldMesh mesh;
        std::array<float,16> transform{};
        uint64_t generation=0;
        uint32_t placement=UINT32_MAX;
        float radius=5.0f;
        float bias=.02f;
        unsigned samples=16;
        bool limitReceivers=false;
        std::array<float,3> receiverCenter{};
        float receiverRadius=0.0f;
    };
    struct Result {
        uint64_t generation=0;
        uint32_t placement=UINT32_MAX;
        std::vector<float> visibility;
    };
    struct Limits {
        size_t queuedJobs=8;
        size_t completedJobs=8;
        size_t maxVertices=100000;
        size_t maxTriangles=300000;
        unsigned maxSamples=64;
        size_t verticesPerBurst=16;
        unsigned pauseMilliseconds=3;
    };
    StorylandGeometryAoWorker():StorylandGeometryAoWorker(Limits{}) {}
    explicit StorylandGeometryAoWorker(Limits configured):limits(sanitize(configured)),worker([this]{run();}) {}
    StorylandGeometryAoWorker(const StorylandGeometryAoWorker&)=delete;
    StorylandGeometryAoWorker& operator=(const StorylandGeometryAoWorker&)=delete;
    ~StorylandGeometryAoWorker() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping=true;
            ++sequence;
            jobs.clear();
            completed.clear();
        }
        wake.notify_one();
        worker.join();
    }
    void activate(uint64_t newGeneration) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            generation=newGeneration;
            ++sequence;
            jobs.clear();
            completed.clear();
        }
        wake.notify_one();
    }
    void setPaused(bool value) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            paused=value;
        }
        wake.notify_one();
    }
    bool submit(Job job) {
        std::array<float,16> inverse{};
        if (!job.geometry || job.geometry->generation!=job.generation ||
            job.mesh.vertices.empty() || job.mesh.vertices.size()>limits.maxVertices ||
            job.mesh.triangles.size()>limits.maxTriangles || !job.samples || job.samples>limits.maxSamples || !std::isfinite(job.radius) ||
            !std::isfinite(job.bias) || job.radius<=0 || job.bias<0 || job.bias>=job.radius ||
            !storyland_render_bvh::inverseAffine(job.transform,inverse) ||
            (job.limitReceivers && (!storyland_render_bvh::finite(job.receiverCenter) ||
                !std::isfinite(job.receiverRadius) || job.receiverRadius<=0))) return false;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if(stopping||job.generation!=generation||jobs.size()>=limits.queuedJobs)return false;
            jobs.push_back(std::move(job));
        }
        wake.notify_one();
        return true;
    }
    std::shared_ptr<const Result> take(uint64_t requestedGeneration,uint32_t placement) {
        std::shared_ptr<const Result> result;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if(requestedGeneration!=generation)return {};
            for(auto entry=completed.begin();entry!=completed.end();++entry) {
                if((*entry)->generation!=requestedGeneration||(*entry)->placement!=placement)continue;
                result=*entry;
                completed.erase(entry);
                break;
            }
        }
        if(result)wake.notify_one();
        return result;
    }
private:
    static Limits sanitize(Limits value) {
        value.queuedJobs=std::clamp<size_t>(value.queuedJobs,1,64);
        value.completedJobs=std::clamp<size_t>(value.completedJobs,1,64);
        value.maxVertices=std::clamp<size_t>(value.maxVertices,1,1000000);
        value.maxTriangles=std::clamp<size_t>(value.maxTriangles,1,3000000);
        value.maxSamples=std::clamp(value.maxSamples,1u,256u);
        value.verticesPerBurst=std::clamp<size_t>(value.verticesPerBurst,1,1024);
        value.pauseMilliseconds=std::clamp(value.pauseMilliseconds,1u,1000u);
        return value;
    }
    bool waitAfterBurst(uint64_t jobSequence) {
        std::unique_lock<std::mutex> lock(mutex);
        wake.wait_for(lock,std::chrono::milliseconds(limits.pauseMilliseconds),
            [&]{return stopping||sequence.load()!=jobSequence;});
        wake.wait(lock,[&]{return stopping||sequence.load()!=jobSequence||!paused;});
        return !stopping&&sequence.load()==jobSequence;
    }
    bool fallbackNormals(const StorylandWorldMesh& mesh,uint64_t jobSequence,
                         std::vector<std::array<float,3>>& normals) {
        using namespace storyland_render_bvh;
        normals.assign(mesh.vertices.size(),{});
        size_t count=0;
        for(const auto& triangle:mesh.triangles) {
            if(triangle.a<mesh.vertices.size()&&triangle.b<mesh.vertices.size()&&
               triangle.c<mesh.vertices.size()) {
                const auto point=[&](uint32_t index) {
                    const auto& vertex=mesh.vertices[index];
                    return Point{vertex.x,vertex.y,vertex.z};
                };
                const auto first=point(triangle.a),second=point(triangle.b),third=point(triangle.c);
                if(finite(first)&&finite(second)&&finite(third)) {
                    const auto normal=cross(subtract(second,first),subtract(third,first));
                    if(finite(normal))for(uint32_t index:std::array<uint32_t,3>{triangle.a,triangle.b,triangle.c})
                        normals[index]=add(normals[index],normal);
                }
            }
            if(++count%std::max<size_t>(128,limits.verticesPerBurst)==0 && !waitAfterBurst(jobSequence))return false;
            if(sequence.load()!=jobSequence)return false;
        }
        return true;
    }
    void run() {
        using namespace storyland_render_bvh;
        for(;;) {
            Job job;
            uint64_t jobSequence=0;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait(lock,[&]{return stopping||(!paused&&!jobs.empty()&&completed.size()<limits.completedJobs);});
                if(stopping)return;
                job=std::move(jobs.front());jobs.pop_front();jobSequence=sequence.load();
            }
            std::array<float,16> inverse{};
            if(!inverseAffine(job.transform,inverse))continue;
            auto result=std::make_shared<Result>();
            result->generation=job.generation;result->placement=job.placement;
            result->visibility.assign(job.mesh.vertices.size(),1.0f);
            bool needsFallback=false;
            for(const auto& vertex:static_cast<const StorylandWorldMesh&>(job.mesh).vertices) {
                const Point normal{vertex.nx,vertex.ny,vertex.nz};
                const float lengthSquared=dot(normal,normal);
                if(!finite(normal)||!std::isfinite(lengthSquared)||lengthSquared<1.e-12f) {
                    needsFallback=true;break;
                }
            }
            std::vector<Point> fallback;
            if(needsFallback&&!fallbackNormals(job.mesh,jobSequence,fallback))continue;
            bool cancelled=sequence.load()!=jobSequence;
            for(size_t index=0;index<job.mesh.vertices.size()&&!cancelled;++index) {
                const auto& vertex=static_cast<const StorylandWorldMesh&>(job.mesh).vertices[index];
                const Point local{vertex.x,vertex.y,vertex.z};
                Point normal{vertex.nx,vertex.ny,vertex.nz};
                const float lengthSquared=dot(normal,normal);
                if(!finite(normal)||!std::isfinite(lengthSquared)||lengthSquared<1.e-12f)
                    normal=fallback.empty()?Point{}:fallback[index];
                Point worldNormal{};
                if(finite(local)&&storylandGeometryWorldNormal(inverse,normal,worldNormal)) {
                    const auto position=transform(job.transform,local,1.0f);
                    const auto delta=subtract(position,job.receiverCenter);
                    const bool inRange=!job.limitReceivers ||
                        (finite(delta) && dot(delta,delta)<=job.receiverRadius*job.receiverRadius);
                    if(finite(position)&&inRange)result->visibility[index]=storylandGeometryAmbientVisibilityFiltered(
                        job.geometry->scene,position,worldNormal,job.radius,job.samples,job.bias,
                        uint32_t(index)*2654435761u,[&](uint32_t instance,uint32_t triangle,float u,float v) {
                            return job.geometry->accepts(instance,triangle,u,v);
                        });
                }
                if((index+1)%limits.verticesPerBurst==0)cancelled=!waitAfterBurst(jobSequence);
                else cancelled=sequence.load()!=jobSequence;
            }
            if(cancelled)continue;
            {
                std::lock_guard<std::mutex> lock(mutex);
                if(stopping||sequence.load()!=jobSequence||generation!=job.generation)continue;
                completed.push_back(std::move(result));
            }
        }
    }
    const Limits limits;
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<Job> jobs;
    std::deque<std::shared_ptr<const Result>> completed;
    std::atomic<uint64_t> sequence{0};
    uint64_t generation=0;
    bool stopping=false;
    bool paused=false;
    std::thread worker;
};
