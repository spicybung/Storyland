#pragma once

#include "src/storyland/storyland_test_object_editor.h"
#include <vector>

struct StorylandTestObjectTransform {
    int32_t model = -1;
    std::array<float,3> position{};
    std::array<float,3> rotation{};
};

inline StorylandTestObjectTransform storylandTestObjectTransform(const StorylandMissionEnvironment::Object& object) {
    return {object.model,{object.x,object.y,object.z},{object.rotationX,object.rotationY,object.heading}};
}

inline bool storylandTestObjectTransformEqual(const StorylandTestObjectTransform& a,
    const StorylandTestObjectTransform& b) {
    return a.model==b.model&&a.position==b.position&&a.rotation==b.rotation;
}

class StorylandTestObjectHistory {
public:
    void clear() { undo_.clear(); redo_.clear(); }
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }

    bool place(StorylandMissionEnvironment& world,int32_t model,
        const std::array<float,3>& position,int32_t& handle,std::string& error) {
        if(!storylandPlaceTestObject(world,model,position,handle,error)) return false;
        Change change;
        change.handle=handle;change.creation=true;
        change.createdAt=world.gameMilliseconds;
        change.created=world.objects.back();
        if(undo_.size()>=128) undo_.erase(undo_.begin());
        undo_.push_back(std::move(change));redo_.clear();
        return true;
    }

    bool apply(StorylandMissionEnvironment& world,int32_t handle,int32_t model,
        const std::array<float,3>& position,const std::array<float,3>& rotation,std::string& error,bool merge=false) {
        const auto found=find(world,handle);
        if(found==world.objects.end()) { error="The selected object no longer exists."; return false; }
        const auto before=storylandTestObjectTransform(*found);
        if(!storylandEditTestObject(world,handle,model,position,rotation,error)) return false;
        const StorylandTestObjectTransform after{model,position,rotation};
        if(!storylandTestObjectTransformEqual(before,after)) {
            if(merge&&!undo_.empty()&&!undo_.back().creation&&undo_.back().handle==handle&&
                storylandTestObjectTransformEqual(undo_.back().after,before)) undo_.back().after=after;
            else {
                if(undo_.size()>=128) undo_.erase(undo_.begin());
                undo_.push_back({handle,before,after});
            }
            redo_.clear();
        }
        return true;
    }

    bool undo(StorylandMissionEnvironment& world,std::string& error) {
        return replay(world,undo_,redo_,true,error);
    }
    bool redo(StorylandMissionEnvironment& world,std::string& error) {
        return replay(world,redo_,undo_,false,error);
    }

private:
    struct Change {
        int32_t handle=0;
        StorylandTestObjectTransform before,after;
        bool creation=false;
        uint32_t createdAt=0;
        StorylandMissionEnvironment::Object created;
    };
    static std::vector<StorylandMissionEnvironment::Object>::iterator find(StorylandMissionEnvironment& world,int32_t handle) {
        return std::find_if(world.objects.begin(),world.objects.end(),
            [handle](const auto& object){ return object.handle==handle; });
    }
    static bool replay(StorylandMissionEnvironment& world,std::vector<Change>& source,
        std::vector<Change>& destination,bool backwards,std::string& error) {
        if(source.empty()) { error="There is no editor action to apply."; return false; }
        const Change change=source.back();
        const auto found=find(world,change.handle);
        if(change.creation) {
            if(world.gameMilliseconds!=change.createdAt) {
                error="Placing an object can only be undone or redone before the next game update.";return false;
            }
            if(backwards) {
                if(found==world.objects.end()||
                   !storylandTestObjectTransformEqual(storylandTestObjectTransform(*found),storylandTestObjectTransform(change.created))||
                   found->attachedVehicle>=0||found->attachedCharacter>=0||found->dynamic||
                   found->velocity!=change.created.velocity||found->rotationVelocity!=change.created.rotationVelocity) {
                    error="The created object changed or is in use; undo was not applied.";return false;
                }
                world.objects.erase(found);
            } else {
                if(found!=world.objects.end()||world.objects.size()>=4096||
                   !storylandTestObjectModelAvailable(world,change.created.model)) {
                    error="The created object cannot be safely restored.";return false;
                }
                world.objects.push_back(change.created);
            }
            destination.push_back(change);source.pop_back();error.clear();return true;
        }
        if(found==world.objects.end()) { error="The edited object no longer exists."; return false; }
        const auto& expected=backwards?change.after:change.before;
        const auto& desired=backwards?change.before:change.after;
        if(!storylandTestObjectTransformEqual(storylandTestObjectTransform(*found),expected)) {
            error="The object changed since the editor action; undo or redo was not applied."; return false;
        }
        const auto velocity=found->velocity;
        const auto rotationVelocity=found->rotationVelocity;
        if(!storylandEditTestObject(world,change.handle,desired.model,desired.position,desired.rotation,error)) return false;
        found->velocity=velocity;
        found->rotationVelocity=rotationVelocity;
        destination.push_back(change);
        source.pop_back();
        return true;
    }
    std::vector<Change> undo_,redo_;
};
