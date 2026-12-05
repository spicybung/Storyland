#pragma once

#include "imgui.h"
#include "src/storyland/storyland_ui_utf8.h"
#include "src/storyland/storyland_play_test_runtime.h"

inline void storylandDrawVehicleOptions(StorylandPlayTestRuntime& runtime,bool menuItems) {
    const auto toggle=[&](const char* label,bool& value) {
        const auto translated=storylandUiUtf8Id(label);
        if(menuItems)ImGui::MenuItem(translated.c_str(),nullptr,&value);
        else ImGui::Checkbox(translated.c_str(),&value);
    };
    toggle("Invisible Traffic",runtime.cheats.invisibleTraffic);
    ImGui::Separator();
    for(const auto paint:StorylandTrafficPaintModes) {
        const bool selected=runtime.cheats.trafficPaint==paint;
        const auto label=storylandUiUtf8Id(storylandTrafficPaintName(paint));
        const bool changed=menuItems?ImGui::MenuItem(label.c_str(),nullptr,selected):
            ImGui::RadioButton(label.c_str(),selected);
        if(changed)runtime.cheats.trafficPaint=paint==runtime.cheats.trafficPaint?
            StorylandTrafficPaint::Original:paint;
    }
    ImGui::Separator();
    toggle("Drag Racing",runtime.cheats.dragRacing);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",storylandUiUtf8("Faster acceleration and top speed, stronger brakes and road grip for the vehicle you drive.").c_str());
    toggle("IV Handling",runtime.cheats.ivHandling);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",storylandUiUtf8("Adapt GTA IV handling to road vehicles and motorcycles, using class profiles when a model has no IV match. The Stories physics engine remains active.").c_str());
    toggle("Mafia 2 Vehicle Collision",runtime.collisionOccupantDamage);
}

inline void storylandDrawCheatOptions(StorylandPlayTestRuntime& runtime,bool activeVcs,bool menuItems) {
    const auto toggle=[&](const char* label,bool& value) {
        const auto translated=storylandUiUtf8Id(label);
        if(menuItems)ImGui::MenuItem(translated.c_str(),nullptr,&value);
        else ImGui::Checkbox(translated.c_str(),&value);
    };
    toggle("Unlimited Health",runtime.cheats.unlimitedHealth);
    toggle("Unlimited Stamina",runtime.cheats.unlimitedSprint);
    toggle("Unlimited Ammo",runtime.cheats.unlimitedAmmo);
    toggle("Never Wanted",runtime.cheats.neverWanted);
    toggle("Invisible Peds",runtime.cheats.invisiblePeds);
    const bool hadBobblehead=runtime.cheats.bobblehead;
    toggle("Bobblehead",runtime.cheats.bobblehead);
    if(!hadBobblehead&&runtime.cheats.bobblehead)runtime.cheats.tinyHeads=false;
    const bool hadTinyHeads=runtime.cheats.tinyHeads;
    toggle("Tiny Heads",runtime.cheats.tinyHeads);
    if(!hadTinyHeads&&runtime.cheats.tinyHeads)runtime.cheats.bobblehead=false;
    toggle("Halloween",runtime.cheats.halloween);
    toggle("Xmas",runtime.cheats.christmas);
    ImGui::Separator();
    ImGui::BeginDisabled(!activeVcs);
    const auto action=[&](const char* label,StorylandCheatAction value) {
        ImGui::BeginDisabled(!storylandCheatAvailable(runtime,value));
        const auto translated=storylandUiUtf8Id(label);
        const bool selected=menuItems?ImGui::MenuItem(translated.c_str()):ImGui::Button(translated.c_str());
        if(selected)storylandApplyCheat(runtime,value);
        ImGui::EndDisabled();
    };
    action("Restore Health",StorylandCheatAction::RestoreHealth);
    action("Restore Armour",StorylandCheatAction::RestoreArmour);
    action("Add Money",StorylandCheatAction::AddMoney);
    action("Raise Wanted Level",StorylandCheatAction::RaiseWanted);
    action("Clear Wanted Level",StorylandCheatAction::ClearWanted);
    action("Weapon Set 1",StorylandCheatAction::WeaponSet1);
    action("Weapon Set 2",StorylandCheatAction::WeaponSet2);
    action("Weapon Set 3",StorylandCheatAction::WeaponSet3);
    action("Sunny Weather",StorylandCheatAction::WeatherSunny);
    action("Clear Weather",StorylandCheatAction::WeatherClear);
    action("Overcast Weather",StorylandCheatAction::WeatherOvercast);
    action("Rainy Weather",StorylandCheatAction::WeatherRainy);
    action("Foggy Weather",StorylandCheatAction::WeatherFoggy);
    ImGui::EndDisabled();
}
