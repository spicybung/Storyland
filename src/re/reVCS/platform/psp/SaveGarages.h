#pragma once

#include "src/leeds/leeds_vcs_psp_save.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace storyland_vcs_psp_save {

struct SavedGarageGeometry {
    uint32_t index = 0;
    uint8_t type = 0;
    uint8_t state = 0;
    uint8_t maximumCars = 0;
    bool swingDoor = false;
    bool cameraFollowsPlayer = false;
    bool locked = false;
    float doorPosition = 0;
    float doorTravel = 0;
    std::array<float, 8> bounds{};
};

struct SavedGarageCar {
    uint32_t index = 0;
    int32_t model = 0;
    std::array<float, 3> position{};
    std::array<float, 3> forward{};
    float scale = 0;
    uint32_t flags = 0;
    std::array<uint8_t, 8> colours{};
    uint8_t radioSelection = 0;
    int8_t componentOne = 0;
    int8_t componentTwo = 0;
};

struct GarageSnapshot {
    uint32_t reportedCount = 0;
    std::vector<SavedGarageGeometry> garages;
    std::vector<SavedGarageCar> cars;
};

struct GarageCarBinding {
    uint32_t garageIndex = 0;
    SavedGarageCar car;
};

struct SavedGarageVehicleProofs {
    uint8_t damageProofs = 0;
    bool canBurstTyres = true;
    bool strong = false;
    bool heavy = false;
};

inline bool readSavedGarageVehicleProofs(const SavedGarageCar& car,
    SavedGarageVehicleProofs& output, std::string& error) {
    // PSP save flags 0..4 follow SET_CAR_PROOFS argument order; flag 5 is
    // puncture-proof, and flags 6 and 7 are strong and heavy respectively.
    if (car.flags & ~uint32_t(0xff)) {
        error = "The PSP stored vehicle has unsupported proof flags.";
        return false;
    }
    SavedGarageVehicleProofs staged;
    staged.damageProofs = uint8_t(car.flags & 0x1f);
    staged.canBurstTyres = (car.flags & 0x20) == 0;
    staged.strong = (car.flags & 0x40) != 0;
    staged.heavy = (car.flags & 0x80) != 0;
    output = staged;
    error.clear();
    return true;
}

inline int32_t savedGarageStorageIndex(uint8_t type) {
    // PSP switch 0x16a7a4 maps the safehouse garage types onto twelve
    // stored-car groups. Other garage types do not own a car-storage group.
    if (type >= 14 && type <= 16) return int32_t(type) - 14;
    if (type >= 22 && type <= 30) return int32_t(type) - 19;
    return -1;
}

inline bool bindSavedGarageCars(const GarageSnapshot& snapshot,
    std::vector<GarageCarBinding>& output, std::string& error) {
    std::array<int32_t, 12> garages;
    garages.fill(-1);
    std::array<bool, 32> indices{};
    for (const auto& garage : snapshot.garages) {
        if (garage.index >= indices.size() || indices[garage.index]) {
            error = "The PSP save has duplicate or invalid garage records.";
            return false;
        }
        indices[garage.index] = true;
        const int32_t group = savedGarageStorageIndex(garage.type);
        if (group < 0) continue;
        if (garages[size_t(group)] >= 0) {
            error = "The PSP save has ambiguous safehouse garage records.";
            return false;
        }
        garages[size_t(group)] = int32_t(garage.index);
    }
    std::vector<GarageCarBinding> staged;
    staged.reserve(snapshot.cars.size());
    std::array<bool, 48> occupied{};
    for (const auto& car : snapshot.cars) {
        if (car.index >= occupied.size() || occupied[car.index] || car.model <= 0 ||
            garages[car.index % 12] < 0) {
            error = "A PSP stored vehicle has no unique matching safehouse garage.";
            return false;
        }
        occupied[car.index] = true;
        staged.push_back({uint32_t(garages[car.index % 12]), car});
    }
    output = std::move(staged);
    error.clear();
    return true;
}

inline float readGarageFloat(const std::vector<uint8_t>& bytes, size_t offset) {
    const uint32_t bits = readWord(bytes, offset);
    float result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    if (!std::isfinite(result)) throw std::runtime_error("Non-finite PSP garage coordinate.");
    return result;
}

inline GarageSnapshot readGarageSnapshot(const Payload& payload) {
    const Payload checked = decodePayload(payload.bytes);
    const auto& block = checked.blocks[2];
    const auto& bytes = checked.bytes;
    constexpr size_t carTable = 44;
    constexpr size_t carSize = 48;
    constexpr size_t carCount = 48;
    constexpr size_t garageTable = carTable + carCount * carSize;
    constexpr size_t garageSize = 176;
    constexpr size_t garageCount = 32;
    if (garageTable + garageSize * garageCount > block.size)
        throw std::runtime_error("Truncated PSP garage records.");
    const uint32_t active = readWord(bytes, block.offset);
    if (active > garageCount) throw std::runtime_error("Invalid PSP garage count.");
    GarageSnapshot result;
    result.reportedCount = active;
    for (size_t index = 0; index < carCount; ++index) {
        const size_t offset = block.offset + carTable + index * carSize;
        const uint32_t modelBits = readWord(bytes, offset);
        if (!modelBits) continue;
        SavedGarageCar car;
        car.index = uint32_t(index);
        std::memcpy(&car.model, &modelBits, sizeof(car.model));
        if (car.model < 0) throw std::runtime_error("Invalid PSP stored-vehicle model.");
        for (size_t axis = 0; axis < 3; ++axis) {
            car.position[axis] = readGarageFloat(bytes, offset + 4 + axis * 4);
            car.forward[axis] = readGarageFloat(bytes, offset + 16 + axis * 4);
        }
        car.scale = readGarageFloat(bytes, offset + 28);
        car.flags = readWord(bytes, offset + 32);
        for (size_t colour = 0; colour < car.colours.size(); ++colour)
            car.colours[colour] = bytes[offset + 36 + colour];
        car.radioSelection = bytes[offset + 44];
        std::memcpy(&car.componentOne, &bytes[offset + 45], 1);
        std::memcpy(&car.componentTwo, &bytes[offset + 46], 1);
        result.cars.push_back(car);
    }
    for (size_t index = 0; index < garageCount; ++index) {
        const size_t offset = block.offset + garageTable + index * garageSize;
        const uint8_t type = bytes[offset + 61];
        if (!type) continue;
        const double x = readGarageFloat(bytes, offset + 48);
        const double y = readGarageFloat(bytes, offset + 52);
        const double lowZ = readGarageFloat(bytes, offset + 56);
        const double highZ = readGarageFloat(bytes, offset + 96);
        const double ax = readGarageFloat(bytes, offset + 80);
        const double ay = readGarageFloat(bytes, offset + 84);
        const double bx = readGarageFloat(bytes, offset + 88);
        const double by = readGarageFloat(bytes, offset + 92);
        const double aLimit = readGarageFloat(bytes, offset + 128);
        const double bLimit = readGarageFloat(bytes, offset + 132);
        const double determinant = ax * by - ay * bx;
        if (std::abs(determinant) < 1e-8 || aLimit <= 0 || bLimit <= 0 || highZ < lowZ)
            throw std::runtime_error("Invalid PSP garage bounds.");
        // Retail 0x331604 tests dot(point-origin, axis) against each limit.
        // Inverting those two tests yields the three corners used by Storyland.
        const std::array<double, 8> corners{{x, y, lowZ,
            x + aLimit * by / determinant, y - aLimit * bx / determinant,
            x - bLimit * ay / determinant, y + bLimit * ax / determinant, highZ}};
        SavedGarageGeometry garage;
        garage.index = uint32_t(index);
        garage.type = type;
        garage.state = bytes[offset + 62];
        garage.maximumCars = bytes[offset + 60];
        garage.swingDoor = bytes[offset + 77] != 0;
        garage.cameraFollowsPlayer = bytes[offset + 78] != 0;
        garage.locked = bytes[offset + 170] != 0;
        garage.doorPosition = readGarageFloat(bytes, offset + 140);
        garage.doorTravel = readGarageFloat(bytes, offset + 144);
        for (size_t component = 0; component < corners.size(); ++component) {
            garage.bounds[component] = float(corners[component]);
            if (!std::isfinite(garage.bounds[component]))
                throw std::runtime_error("PSP garage bounds exceed the supported range.");
        }
        result.garages.push_back(garage);
    }
    return result;
}

}
