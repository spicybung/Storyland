#pragma once

#include "imgui.h"
#include "src/storyland/storyland_editor_history.h"
#include "src/storyland/storyland_editor_transform.h"
#include "src/storyland/storyland_test_object_editor.h"
#include <functional>

struct StorylandTestObjectEditorUi {
    int32_t selected=-1,model=0;
    std::array<float,3> position{},rotation{};
    std::string status;
    StorylandTestObjectHistory history;
    StorylandEditorTransformFrame localFrame;
    bool localSpace=false,gridSnap=false,surfaceSnap=false;
    float gridSize=1.0f;
    const StorylandNativeWorld* lastWorld=nullptr;
    uint32_t lastClock=0;
    int32_t lastNextHandle=0;
    ImGuiID activeEdit=0;

    void select(const StorylandMissionEnvironment::Object& object) {
        selected=object.handle;model=object.model;
        position={object.x,object.y,object.z};
        rotation={object.rotationX,object.rotationY,object.heading};
        localFrame.origin=position;localFrame.rotation=rotation;
    }

    void refreshSelected(const StorylandMissionEnvironment& world) {
        const auto found=std::find_if(world.objects.begin(),world.objects.end(),
            [&](const auto& object){return object.handle==selected;});
        if(found!=world.objects.end())select(*found);
        else selected=-1;
    }

    void draw(StorylandMissionEnvironment& world,const StorylandNativePoint& player,
        const std::function<bool(int32_t,std::string&)>& prepareModel) {
        if(lastWorld!=world.objectWorld||world.gameMilliseconds<lastClock||world.nextObjectHandle<lastNextHandle) {
            history.clear();selected=-1;
        }
        lastWorld=world.objectWorld;lastClock=world.gameMilliseconds;lastNextHandle=world.nextObjectHandle;
        ImGui::TextWrapped("Changes last until you stop testing. Your files are not changed.");
        if(ImGui::BeginChild("##TestObjectList",ImVec2(0,140),true)) {
            for(const auto& object:world.objects) {
                const std::string label="Object "+std::to_string(object.handle)+" / model "+std::to_string(object.model);
                ImGui::PushID(object.handle);
                if(ImGui::Selectable(label.c_str(),selected==object.handle)) {
                    select(object);
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        bool edited=false,mergeEdit=false;
        const auto recordEdit=[&](bool changed) {
            const ImGuiID id=ImGui::GetItemID();
            if(ImGui::IsItemActivated())activeEdit=0;
            if(changed) {
                edited=true;mergeEdit=ImGui::IsItemActive()&&activeEdit==id;
                activeEdit=ImGui::IsItemActive()?id:0;
            }
        };
        if(ImGui::Button("Use player location")) {position={player.x,player.y,player.z};edited=true;}
        recordEdit(ImGui::InputInt("Model ID",&model));
        const char* spaces[]={"Map","Object"};
        int space=localSpace?1:0;
        if(ImGui::Combo("Move relative to",&space,spaces,2)) {
            localSpace=space==1;
            if(localSpace) {localFrame.origin=position;localFrame.rotation=rotation;}
        }
        if(localSpace) {
            auto local=storylandEditorWorldToLocal(localFrame,position);
            const bool changed=ImGui::DragFloat3("Move along object axes",local.data(),.1f);
            if(changed)position=storylandEditorLocalToWorld(localFrame,local);
            recordEdit(changed);
            ImGui::TextDisabled("The object directions come from when you selected it.");
        } else recordEdit(ImGui::DragFloat3("Map position",position.data(),.1f));
        recordEdit(ImGui::DragFloat3("Map rotation",rotation.data(),1.0f));
        ImGui::Checkbox("Snap to grid",&gridSnap);
        ImGui::SameLine();ImGui::SetNextItemWidth(90);
        ImGui::DragFloat("Grid spacing",&gridSize,.05f,.01f,1000.0f,"%.2f");
        ImGui::Checkbox("Place on ground when applied",&surfaceSnap);
        if(ImGui::Button("Place on ground now")&&storylandEditorSnapSurface(world,model,rotation,position,status))
            edited=true;
        const auto preparePosition=[&]() {
            if(gridSnap) {
                auto coordinates=localSpace?storylandEditorWorldToLocal(localFrame,position):position;
                if(!storylandEditorSnapGrid(coordinates,gridSize)) {status="Enter a valid grid spacing greater than zero.";return false;}
                position=localSpace?storylandEditorLocalToWorld(localFrame,coordinates):coordinates;
            }
            return !surfaceSnap||storylandEditorSnapSurface(world,model,rotation,position,status);
        };
        const auto ready=[&]() {
            if(!storylandTestObjectModelAvailable(world,model)) {
                status="This model has no loaded collision shape.";return false;
            }
            return prepareModel&&prepareModel(model,status);
        };
        if(edited&&selected>=0&&ready()&&preparePosition()&&
            history.apply(world,selected,model,position,rotation,status,mergeEdit))
            status="Object updated live.";
        if(ImGui::Button("Place object")) {
            int32_t handle=-1;
            if(ready()&&preparePosition()&&history.place(world,model,position,handle,status)) {
                selected=handle;
                history.apply(world,handle,model,position,rotation,status);
                status="Object placed for this Test session.";
            }
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(selected<0);
        if(ImGui::Button("Apply to selected")&&ready()&&preparePosition()&&
            history.apply(world,selected,model,position,rotation,status))
            status="Object updated for this Test session.";
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!history.canUndo());
        const bool undoButton=ImGui::Button("Undo object edit");
        ImGui::EndDisabled();ImGui::SameLine();
        ImGui::BeginDisabled(!history.canRedo());
        const bool redoButton=ImGui::Button("Redo object edit");
        ImGui::EndDisabled();
        const bool keyboard=ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)&&!ImGui::GetIO().WantTextInput;
        if((undoButton||(keyboard&&history.canUndo()&&ImGui::IsKeyChordPressed(ImGuiMod_Ctrl|ImGuiKey_Z)))&&
            history.undo(world,status)) {refreshSelected(world);status="Object edit undone.";}
        if((redoButton||(keyboard&&history.canRedo()&&ImGui::IsKeyChordPressed(ImGuiMod_Ctrl|ImGuiKey_Y)))&&
            history.redo(world,status)) {refreshSelected(world);status="Object edit restored.";}
        ImGui::TextDisabled("A newly placed object can only be undone before the next game update.");
        if(!status.empty())ImGui::TextWrapped("%s",status.c_str());
    }
};
