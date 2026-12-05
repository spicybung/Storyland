#pragma once

#include <cstdint>

inline const char* storylandVcsPspShiftedModelName(uint32_t id, uint32_t hash) {
    struct Entry { uint32_t id; uint32_t hash; const char* name; };
    static constexpr Entry entries[] = {
        {2387u, 0x55681CA9u, "dr_htn_grgdrA"},
        {2404u, 0x5E95FB24u, "Haitin_sh_grg"},
        {2903u, 0x001A2ABFu, "dt_gspot_stairs"},
        {2986u, 0x89E6ECA6u, "me_bombdoor"},
        {3149u, 0xF1738BF8u, "golf_gatesclosed"},
        {3150u, 0xC89F955Eu, "golf_gatesopen"},
        {3556u, 0x1508E755u, "comgate1open"},
        {3558u, 0xAC8C9FB4u, "comgate1closed"},
        {3559u, 0x9D648529u, "comgate2closed"},
        {3611u, 0xAE8E61E6u, "dr_diaz_grg"},
        {5502u, 0xB4A18F9Cu, "pm_fairlights_dum"},
        {5505u, 0x6BB32284u, "pm_gardrsafe4"},
        {5804u, 0x4D1E7914u, "nbecpnsdoor"},
    };
    for (const Entry& entry : entries) {
        if (entry.id == id && entry.hash == hash) return entry.name;
    }
    return nullptr;
}
