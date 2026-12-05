#pragma once

#include "src/leeds/leeds_vcs_psp_save.h"
#include "src/storyland/storyland_weapon_types.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace storyland_vcs_psp_save {

struct RestoredWeapons {
    std::vector<StorylandWeaponInventory> inventory;
    std::vector<int32_t> weaponIds;
    size_t equipped = 0;
};

// Stage every weapon before publishing any part of the restored inventory.
// A caller must independently establish the matching executable and SCM.
inline bool prepareWeapons(const WeaponSnapshot& saved,
    const std::vector<StorylandWeaponDefinition>& definitions,
    RestoredWeapons& output, std::string& error) {
    if (!saved.available || definitions.empty()) {
        error = "The PSP save does not contain a verified weapon snapshot.";
        return false;
    }
    RestoredWeapons staged;
    staged.inventory.resize(definitions.size());
    staged.weaponIds.reserve(definitions.size());
    std::set<int32_t> identifiers;
    size_t fists = definitions.size();
    for (size_t index = 0; index < definitions.size(); ++index) {
        const auto& definition = definitions[index];
        if (definition.nativeId < 0 || !identifiers.insert(definition.nativeId).second ||
            definition.clipSize < 0 || definition.clipSize > 500) {
            error = "The loaded weapon definitions cannot represent a PSP save safely.";
            return false;
        }
        if (definition.nativeId == 0) fists = index;
        staged.weaponIds.push_back(definition.nativeId);
    }
    if (fists == definitions.size()) {
        error = "The loaded weapon definitions do not contain the unarmed weapon.";
        return false;
    }
    staged.inventory[fists].owned = true;
    staged.equipped = fists;
    for (size_t slot = 0; slot < saved.slots.size(); ++slot) {
        const auto& item = saved.slots[slot];
        if (item.weapon == 0) {
            if (item.ammunition != 0 || (item.model != -1 && item.model != 0)) {
                error = "An empty PSP weapon slot contains unsupported data.";
                return false;
            }
            continue;
        }
        if (item.weapon < 0 || item.ammunition < 0 || item.ammunition > 9999) {
            error = "A PSP weapon slot contains an invalid weapon or ammunition count.";
            return false;
        }
        const auto found = std::find_if(definitions.begin(), definitions.end(),
            [&](const auto& definition) { return definition.nativeId == item.weapon; });
        // The PSP SCM queries the physical CPed entry at slot + 1. Its saved
        // array index matches the slot value in the native weapon definition.
        if (found == definitions.end() || found->slot != int(slot) ||
            found->modelId != item.model) {
            error = "A PSP weapon slot does not match the loaded weapon definitions.";
            return false;
        }
        const size_t index = size_t(found - definitions.begin());
        auto& inventory = staged.inventory[index];
        if (inventory.owned) {
            error = "The PSP save repeats an owned weapon.";
            return false;
        }
        inventory.owned = true;
        inventory.ammunition = item.ammunition;
        inventory.magazine = std::min(found->clipSize, item.ammunition);
    }
    if (saved.equipped != 0) {
        const auto found = std::find_if(definitions.begin(), definitions.end(),
            [&](const auto& definition) { return definition.nativeId == saved.equipped; });
        if (found == definitions.end() || !staged.inventory[size_t(found - definitions.begin())].owned) {
            error = "The PSP save selects a weapon that is not owned.";
            return false;
        }
        staged.equipped = size_t(found - definitions.begin());
    }
    output = std::move(staged);
    error.clear();
    return true;
}

}
