#include "src/storyland/storyland_psychic_powers.h"
#include "src/storyland/storyland_psychic_actor_collision.h"
#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_play_test_weapons.h"
#include "src/storyland/storyland_play_test_camera.h"
#include "src/storyland/storyland_character_audio.h"
#include "src/storyland/storyland_mission_vm.h"
#include "src/storyland/storyland_script_object.h"
#include "src/storyland/storyland_vehicle_occupants.h"
#include "src/re/shared/peds/RagdollSolver.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace {

using Point = StorylandNativePoint;
using Target = StorylandPsychicTarget;
using Kind = StorylandPsychicTargetKind;
constexpr float radians = .01745329251994329577f;
constexpr float maximumRange = 45.0f;
constexpr float maximumTargetSpeed = 28.0f;
constexpr size_t maximumOrdinaryRagdolls = 24;

bool finite(const Point& point) {
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

Point add(const Point& first, const Point& second) {
    return {first.x + second.x, first.y + second.y, first.z + second.z};
}

Point subtract(const Point& first, const Point& second) {
    return {first.x - second.x, first.y - second.y, first.z - second.z};
}

Point multiply(const Point& point, float scale) {
    return {point.x * scale, point.y * scale, point.z * scale};
}

float dot(const Point& first, const Point& second) {
    return first.x * second.x + first.y * second.y + first.z * second.z;
}

float length(const Point& point) { return std::sqrt(dot(point, point)); }

Point limit(const Point& value, float maximum) {
    const float magnitude = length(value);
    if (!std::isfinite(magnitude)) return {};
    return magnitude > maximum && magnitude > 0 ? multiply(value, maximum / magnitude) : value;
}

bool sameTarget(const Target& first, const Target& second) {
    return first.valid() && second.valid() && first.kind == second.kind &&
        first.identity == second.identity && first.model == second.model;
}

uint64_t newIdentity(StorylandPlayTestRuntime& runtime) {
    const uint64_t value = runtime.nextPsychicIdentity++;
    if (!runtime.nextPsychicIdentity) ++runtime.nextPsychicIdentity;
    return value ? value : runtime.nextPsychicIdentity++;
}

Point ragdollAnchor(const StorylandRagdoll::State& state, const Point& fallback) {
    if (!state.active || state.nodes.empty()) return fallback;
    for (const auto& node : state.nodes)
        if (node.enabled && node.tag == 3 && finite(node.position)) return node.position;
    if (state.pelvisNode < state.nodes.size() && finite(state.nodes[state.pelvisNode].position))
        return state.nodes[state.pelvisNode].position;
    return fallback;
}

bool ambientEligible(const StorylandRuntimePed& ped) {
    return ped.scriptHandle < 0 && ped.renderAlpha > 0 && !ped.populationFadeOut &&
        !ped.serviceVehicleIdentity && !ped.bloodBurst && ped.stats.modelId >= 0;
}

bool missionEligible(const StorylandPlayTestRuntime& runtime, int32_t handle,
    const StorylandMissionEnvironment::Character& character) {
    if (!runtime.missionEnvironment || handle <= 0 || character.model < 0 ||
        !character.visible || character.renderAlpha == 0 || character.removeFromWorld ||
        character.networkControlled || character.vehicle >= 0 || character.attached ||
        character.positionFrozen || !character.collisionEnabled || !character.loadCollision ||
        character.neverTargeted) return false;
    const auto& environment = *runtime.missionEnvironment;
    const auto task = environment.characterVehicleTasks.find(handle);
    if (task != environment.characterVehicleTasks.end() && task->second.animating) return false;
    if (environment.scriptedCharacterAnimations.count(handle)) return false;
    const auto combat = runtime.missionCombat.find(handle);
    return combat == runtime.missionCombat.end() || !combat->second.bloodBurst;
}

bool vehicleEligible(const StorylandPlayTestRuntime& runtime, size_t slot) {
    if (slot >= runtime.vehicles.size() || int32_t(slot) == runtime.occupiedVehicle ||
        int32_t(slot) == runtime.transitionVehicle || int32_t(slot) == runtime.coopRemoteVehicle) return false;
    const auto& vehicle = runtime.vehicles[slot];
    if (!vehicle.visible || !vehicle.clumpVisible || !vehicle.renderAlpha ||
        !vehicle.collisionEnabled || !vehicle.loadCollision || vehicle.positionFrozen ||
        vehicle.coopControlled || vehicle.coopSeatReserved || vehicle.craneCarried ||
        !vehicle.nativeDefinition.collision || vehicle.nativeDefinition.collision->spheres.empty() ||
        vehicle.nativeDefinition.domain == StorylandVehicleDomain::Air)
        return false;
    if (runtime.missionEnvironment && vehicle.scriptHandle >= 0) {
        const auto& environment = *runtime.missionEnvironment;
        if (environment.remoteVehicle == vehicle.scriptHandle) return false;
        const auto script = environment.missionVehicles.find(vehicle.scriptHandle);
        if (script != environment.missionVehicles.end() &&
            (script->second.deleted || script->second.positionFrozen || script->second.movedByScript)) return false;
        for (const auto& crane : environment.lcsCranes.cranes)
            if (crane.vehicle == vehicle.scriptHandle) return false;
    }
    return true;
}

bool objectEligible(const StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world, const StorylandMissionEnvironment::Object& object) {
    if (object.model < 0 || !object.damage.visible || !object.collisionEnabled || object.positionFrozen ||
        object.damage.disableMoveForce || object.attachedCharacter >= 0 || object.attachedVehicle >= 0 ||
        object.area != runtime.visibleArea) return false;
    const auto shape = world.collisionModels.find(uint32_t(object.model));
    if (shape == world.collisionModels.end() || !world.collisionModelEnabled(shape->second)) return false;
    const auto span = subtract(shape->second.maximum, shape->second.minimum);
    return finite(span) && std::max({span.x, span.y, span.z}) <= 8 &&
        !shape->second.spheres.empty();
}

std::array<float,16> vehicleFrame(const StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor) {
    const auto& definition = vehicle.nativeDefinition;
    return storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
        {actor.position.x, actor.position.y, actor.position.z}, actor.yaw,
        definition.previewMinimumZ, vehicle.suspension,
        vehicle.bodyRoll - vehicle.roadRoll, vehicle.bodyPitch + vehicle.roadPitch,
        definition.domain == StorylandVehicleDomain::Water), definition.previewRoot);
}

Point transform(const std::array<float,16>& frame, const Point& point) {
    return {frame[0] * point.x + frame[4] * point.y + frame[8] * point.z + frame[12],
        frame[1] * point.x + frame[5] * point.y + frame[9] * point.z + frame[13],
        frame[2] * point.x + frame[6] * point.y + frame[10] * point.z + frame[14]};
}

bool resolveTarget(StorylandPlayTestRuntime& runtime, const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,
    const std::vector<StorylandNativeTrafficActor>& vehicles, Target& target) {
    if (!target.valid() || !target.identity) return false;
    if (target.kind == Kind::AmbientPed) {
        for (size_t index = 0; index < runtime.pedestrians.size() && index < pedestrians.size(); ++index) {
            const auto& ped = runtime.pedestrians[index];
            if (ped.speechIdentity != target.identity || int32_t(ped.stats.modelId) != target.model) continue;
            if (!ambientEligible(ped)) return false;
            target.handle = int32_t(index);
            target.point = ragdollAnchor(ped.ragdoll, add(pedestrians[index].position, {0,0,1.05f}));
            return finite(target.point);
        }
    } else if (target.kind == Kind::MissionPed && runtime.missionEnvironment) {
        const auto found = runtime.missionEnvironment->missionCharacters.find(target.handle);
        if (found == runtime.missionEnvironment->missionCharacters.end()) return false;
        const auto& character = found->second;
        if (character.speechIdentity != target.identity || character.model != target.model ||
            !missionEligible(runtime, target.handle, character)) return false;
        target.point = ragdollAnchor(runtime.missionCombat[target.handle].ragdoll,
            {character.x, character.y, character.z + 1.05f});
        return finite(target.point);
    } else if (target.kind == Kind::Vehicle) {
        for (size_t index = 0; index < runtime.vehicles.size() && index < vehicles.size(); ++index) {
            const auto& vehicle = runtime.vehicles[index];
            if (vehicle.psychicIdentity != target.identity || int32_t(vehicle.nativeDefinition.modelId) != target.model)
                continue;
            if (!vehicleEligible(runtime, index)) return false;
            target.handle = int32_t(index);
            const auto& shape = *vehicle.nativeDefinition.collision;
            target.point = transform(vehicleFrame(vehicle, vehicles[index]),
                multiply(add(shape.minimum, shape.maximum), .5f));
            return finite(target.point);
        }
    } else if (target.kind == Kind::Object && runtime.missionEnvironment) {
        for (const auto& object : runtime.missionEnvironment->objects) {
            if (object.handle != target.handle || object.psychicIdentity != target.identity ||
                object.model != target.model) continue;
            if (!objectEligible(runtime, world, object)) return false;
            const auto& shape = world.collisionModels.at(uint32_t(object.model));
            target.point = transform(storylandScriptObjectMatrix(object.x, object.y, object.z,
                object.rotationX, object.rotationY, object.heading), multiply(add(shape.minimum, shape.maximum), .5f));
            return finite(target.point);
        }
    }
    return false;
}

float raySphere(const Point& origin, const Point& direction, const Point& center, float radius) {
    const auto relative = subtract(origin, center);
    const float projection = dot(relative, direction);
    const float discriminant = projection * projection - dot(relative, relative) + radius * radius;
    if (!std::isfinite(discriminant) || discriminant < 0) return maximumRange + 1;
    const float near = -projection - std::sqrt(discriminant);
    const float far = -projection + std::sqrt(discriminant);
    return near >= 0 ? near : far >= 0 ? 0 : maximumRange + 1;
}

bool dynamicSphereClear(const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& vehicles, const Point& position,
    float radius, int32_t ignoredVehicle, StorylandNativeContact* contact) {
    for (size_t index = 0; index < vehicles.size() && index < runtime.vehicles.size(); ++index) {
        const auto& vehicle = runtime.vehicles[index];
        if (int32_t(index) == ignoredVehicle || !vehicle.collisionEnabled || !vehicle.loadCollision ||
            !vehicle.visible || !vehicle.nativeDefinition.collision) continue;
        const float reach = vehicle.halfLength + vehicle.halfWidth + vehicle.bodyHeight + radius + 3;
        if (length(subtract(position, vehicles[index].position)) > reach) continue;
        bool hit = false;
        if (!storylandNativeSphereModelContact(position, radius, *vehicle.nativeDefinition.collision,
                vehicleFrame(vehicle, vehicles[index]), hit, contact) || hit) return false;
    }
    return true;
}

StorylandNativeMoveResult sweepVehicles(const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& vehicles,
    const Point& from, const Point& to, float radius, int32_t ignoredVehicle = -1) {
    StorylandNativeMoveResult result;
    result.position = from;
    if (!finite(from) || !finite(to) || !std::isfinite(radius) || radius <= 0) return result;
    const auto delta = subtract(to, from);
    const float distance = length(delta);
    if (!std::isfinite(distance) || distance > 64) return result;
    if (!dynamicSphereClear(runtime, vehicles, from, radius, ignoredVehicle, &result.contact)) {
        result.blocked = true;
        return result;
    }
    const unsigned steps = std::clamp(unsigned(std::ceil(distance / std::max(.025f, radius * .45f))), 1u, 2560u);
    float accepted = 0;
    for (unsigned step = 1; step <= steps; ++step) {
        const float fraction = float(step) / float(steps);
        const auto position = add(from, multiply(delta, fraction));
        if (dynamicSphereClear(runtime, vehicles, position, radius, ignoredVehicle, &result.contact)) {
            accepted = fraction;
            result.position = position;
            continue;
        }
        float low = accepted, high = fraction;
        const auto contact = result.contact;
        for (unsigned attempt = 0; attempt < 10; ++attempt) {
            const float middle = (low + high) * .5f;
            if (dynamicSphereClear(runtime, vehicles, add(from, multiply(delta, middle)),
                radius, ignoredVehicle, nullptr)) low = middle;
            else high = middle;
        }
        result.position = add(from, multiply(delta, low));
        result.contact = contact;
        result.blocked = true;
        return result;
    }
    result.clear = true;
    return result;
}

StorylandNativeMoveResult sweepDynamicBodies(const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,
    const std::vector<StorylandNativeTrafficActor>& vehicles,
    const Point& from, const Point& to, float radius,
    const Target& ignored = {}, bool ignorePlayer = false) {
    const int32_t ignoredVehicle = ignored.kind == Kind::Vehicle ? ignored.handle : -1;
    auto result = sweepVehicles(runtime, vehicles, from, to, radius, ignoredVehicle);
    const auto actor = storylandSweepPsychicActors(runtime, pedestrians, from,
        result.position, radius, ignored, ignorePlayer);
    if (!actor.clear || actor.blocked || actor.recovered) {
        result.position = actor.position;
        result.blocked = result.blocked || actor.blocked || !actor.clear;
        result.clear = result.clear && actor.clear;
        result.recovered = result.recovered || actor.recovered;
        if (actor.contact.valid) result.contact = actor.contact;
    }
    return result;
}

bool visibleThroughVehicles(const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& vehicles,
    const Point& from,const Point& to,int32_t ignoredVehicle,bool psp) {
    for(size_t index=0;index<vehicles.size()&&index<runtime.vehicles.size();++index) {
        const auto& vehicle=runtime.vehicles[index];
        if(int32_t(index)==ignoredVehicle||!vehicle.visible||!vehicle.collisionEnabled||
            !vehicle.loadCollision||!vehicle.nativeDefinition.collision)continue;
        if(storylandTraceNativeModelSegment(*vehicle.nativeDefinition.collision,
            vehicleFrame(vehicle,vehicles[index]),from,to,psp)<.999f)return false;
    }
    return true;
}

Target pickTarget(StorylandPlayTestRuntime& runtime, const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,
    const std::vector<StorylandNativeTrafficActor>& vehicles, const Point& origin, const Point& direction) {
    Target selected;
    float nearest = maximumRange;
    const bool peopleOnly = runtime.psychicMode == StorylandPsychicMode::Akira;
    const bool allowObjects = runtime.psychicMode == StorylandPsychicMode::Telekinesis;
    const auto consider = [&](Target candidate) {
        float distance = raySphere(origin, direction, candidate.point, candidate.radius);
        if (distance >= nearest || !std::isfinite(distance)) return;
        const auto rayEnd=add(origin,multiply(direction,maximumRange));
        if(candidate.kind==Kind::Vehicle) {
            const auto& vehicle=runtime.vehicles[size_t(candidate.handle)];
            distance=maximumRange*storylandTraceNativeModelSegment(*vehicle.nativeDefinition.collision,
                vehicleFrame(vehicle,vehicles[size_t(candidate.handle)]),origin,rayEnd,world.nativePsp);
        } else if(candidate.kind==Kind::Object&&runtime.missionEnvironment) {
            const auto found=std::find_if(runtime.missionEnvironment->objects.begin(),runtime.missionEnvironment->objects.end(),
                [&](const auto& object){return object.handle==candidate.handle;});
            if(found==runtime.missionEnvironment->objects.end())return;
            distance=maximumRange*storylandTraceNativeModelSegment(world.collisionModels.at(uint32_t(candidate.model)),
                storylandScriptObjectMatrix(found->x,found->y,found->z,found->rotationX,found->rotationY,found->heading),
                origin,rayEnd,world.nativePsp);
        }
        if(distance>=nearest)return;
        const auto surface = candidate.kind==Kind::AmbientPed||candidate.kind==Kind::MissionPed?
            candidate.point:add(origin, multiply(direction, std::max(0.0f, distance - .06f)));
        if (storylandTraceNativeSegment(world, origin, surface) < .999f) return;
        if(!visibleThroughVehicles(runtime,vehicles,origin,surface,
            candidate.kind==Kind::Vehicle?candidate.handle:-1,world.nativePsp))return;
        nearest = distance;
        selected = candidate;
    };
    for (size_t index = 0; index < pedestrians.size() && index < runtime.pedestrians.size(); ++index) {
        auto& ped = runtime.pedestrians[index];
        if (!ambientEligible(ped)) continue;
        if (!ped.speechIdentity) ped.speechIdentity = storylandNewCharacterSpeechIdentity();
        Target target{Kind::AmbientPed, int32_t(index), int32_t(ped.stats.modelId), ped.speechIdentity,
            ragdollAnchor(ped.ragdoll, add(pedestrians[index].position, {0,0,1.05f})), .6f};
        consider(target);
    }
    if (runtime.missionEnvironment) {
        for (auto& entry : runtime.missionEnvironment->missionCharacters) {
            auto& character = entry.second;
            if (!missionEligible(runtime, entry.first, character)) continue;
            if (!character.speechIdentity) character.speechIdentity = storylandNewCharacterSpeechIdentity();
            Target target{Kind::MissionPed, entry.first, character.model, character.speechIdentity,
                ragdollAnchor(runtime.missionCombat[entry.first].ragdoll,
                    {character.x,character.y,character.z + 1.05f}), .6f};
            consider(target);
        }
    }
    if (!peopleOnly) for (size_t index = 0; index < vehicles.size() && index < runtime.vehicles.size(); ++index) {
        auto& vehicle = runtime.vehicles[index];
        if (!vehicleEligible(runtime, index)) continue;
        if (!vehicle.psychicIdentity) vehicle.psychicIdentity = newIdentity(runtime);
        const auto& shape = *vehicle.nativeDefinition.collision;
        const float radius = std::clamp(length(subtract(shape.maximum,shape.minimum)) * .5f, .5f, 4.0f);
        Target target{Kind::Vehicle, int32_t(index), int32_t(vehicle.nativeDefinition.modelId), vehicle.psychicIdentity,
            transform(vehicleFrame(vehicle, vehicles[index]), multiply(add(shape.minimum,shape.maximum), .5f)), radius};
        consider(target);
    }
    if (allowObjects && runtime.missionEnvironment) for (auto& object : runtime.missionEnvironment->objects) {
        if (!objectEligible(runtime, world, object)) continue;
        if (!object.psychicIdentity) object.psychicIdentity = newIdentity(runtime);
        const auto& shape = world.collisionModels.at(uint32_t(object.model));
        Target target{Kind::Object, object.handle, object.model, object.psychicIdentity,
            transform(storylandScriptObjectMatrix(object.x,object.y,object.z,
                object.rotationX,object.rotationY,object.heading), multiply(add(shape.minimum,shape.maximum), .5f)),
            std::clamp(length(subtract(shape.maximum,shape.minimum)) * .5f, .15f, 4.0f)};
        consider(target);
    }
    return selected;
}

void requestRagdoll(StorylandRagdoll::State& state, int32_t model, int32_t area,
    bool fatal, const Point& velocity, uint8_t removed) {
    if (!state.active && !state.requested) {
        state = {};
        state.requested = true;
        state.modelId = model;
        state.area = uint32_t(area);
        state.initialVelocity = limit(velocity, 24);
    }
    state.fatal = fatal;
    if (state.active) StorylandRagdoll::removeParts(state,removed);
    else state.removedMask = removed;
}

bool captureTarget(StorylandPlayTestRuntime& runtime, const Target& target, const Point& origin) {
    auto& state = runtime.psychicState;
    state.held = target;
    state.holding = true;
    state.distance = std::clamp(length(subtract(target.point, origin)), 2.5f, maximumRange);
    state.desired = state.previousDesired = target.point;
    state.releaseVelocity = {};
    state.initializationWait = state.strainClock = state.motionSpeed = 0;
    if (target.kind == Kind::AmbientPed) {
        auto& ped = runtime.pedestrians[size_t(target.handle)];
        ped.psychicControlled = true;
        ped.bulletReaction = {};
        requestRagdoll(ped.ragdoll, target.model, runtime.visibleArea, ped.health <= 0, {}, ped.dismemberment.removedMask);
    } else if (target.kind == Kind::MissionPed && runtime.missionEnvironment) {
        auto& character = runtime.missionEnvironment->missionCharacters.at(target.handle);
        auto& combat = runtime.missionCombat[target.handle];
        character.psychicControlled = combat.psychicControlled = true;
        character.movementSpeed = 0;
        combat.bulletReaction = {};
        runtime.missionEnvironment->vcsPedFalls.erase(target.handle);
        requestRagdoll(combat.ragdoll, target.model, runtime.visibleArea,
            !character.alive || character.health <= 0, {}, combat.dismemberment.removedMask);
    } else if (target.kind == Kind::Vehicle) {
        auto& vehicle = runtime.vehicles[size_t(target.handle)];
        vehicle.psychicControlled = true;
        vehicle.speed = vehicle.lateralSpeed = vehicle.verticalSpeed = 0;
        vehicle.vcsTrafficRail.active = false;
        vehicle.nativeRest = {};
    } else if (target.kind == Kind::Object && runtime.missionEnvironment) {
        for (auto& object : runtime.missionEnvironment->objects) if (object.handle == target.handle) {
            object.psychicControlled = true;
            state.objectGravity = object.gravity;
            object.velocity = object.rotationVelocity = {};
            break;
        }
    } else {
        state.holding = false;
        state.held = {};
        return false;
    }
    return true;
}

bool moveRigidTarget(StorylandPlayTestRuntime& runtime, const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,
    std::vector<StorylandNativeTrafficActor>& vehicles, float seconds) {
    auto& state = runtime.psychicState;
    auto& target = state.held;
    StorylandNativeBody body;
    Point origin{};
    StorylandMissionEnvironment::Object* object = nullptr;
    StorylandRuntimeVehicle* vehicle = nullptr;
    std::array<float,16> frame{};
    if (target.kind == Kind::Vehicle && size_t(target.handle) < vehicles.size()) {
        vehicle = &runtime.vehicles[size_t(target.handle)];
        origin = vehicles[size_t(target.handle)].position;
        frame = vehicleFrame(*vehicle, vehicles[size_t(target.handle)]);
        body.collision = vehicle->nativeDefinition.collision.get();
    } else if (target.kind == Kind::Object && runtime.missionEnvironment) {
        for (auto& candidate : runtime.missionEnvironment->objects)
            if (candidate.handle == target.handle && candidate.psychicIdentity == target.identity) object = &candidate;
        if (!object) return false;
        origin = {object->x,object->y,object->z};
        frame = storylandScriptObjectMatrix(object->x,object->y,object->z,
            object->rotationX,object->rotationY,object->heading);
        body.collision = &world.collisionModels.at(uint32_t(object->model));
        body.ignoredScriptObject = object->handle;
    } else return false;
    body.collisionTransform = frame;
    body.collisionTransform[12] -= origin.x;
    body.collisionTransform[13] -= origin.y;
    body.collisionTransform[14] -= origin.z;
    body.halfLength = body.halfWidth = std::max(.15f,target.radius);
    body.height = target.radius;
    body.lower = -target.radius;
    body.vcsCollision = world.zones.vcs;
    body.pspCollision = world.nativePsp;
    const auto desired = add(origin, subtract(state.desired, target.point));
    auto movement = storylandMoveNativeBody(world, origin, desired, body);
    if (!finite(movement.position)) return false;
    const auto offset = subtract(target.point, origin);
    const auto extra = sweepDynamicBodies(runtime, pedestrians, vehicles,
        target.point, add(movement.position, offset), std::max(.15f, target.radius), target);
    if (!extra.clear || extra.blocked || extra.recovered) {
        const auto checked = StorylandRagdoll::sweepBodySegment(world, origin,
            subtract(extra.position, offset), body);
        movement.position = checked.position;
        movement.blocked = movement.blocked || checked.blocked || !checked.clear || extra.blocked;
    }
    state.desired=add(movement.position,offset);
    state.releaseVelocity = limit(multiply(subtract(movement.position,origin),1.0f/seconds),18);
    if (vehicle) {
        auto& actor = vehicles[size_t(target.handle)];
        actor.position = movement.position;
        vehicle->grounded = false;
        vehicle->suspensionAnchorValid = false;
        vehicle->speed = vehicle->lateralSpeed = vehicle->verticalSpeed = 0;
        if (size_t(target.handle) < runtime.vehiclePositions.size())
            runtime.vehiclePositions[size_t(target.handle)] = actor.position;
        if (runtime.missionEnvironment && vehicle->scriptHandle >= 0) {
            const auto script = runtime.missionEnvironment->missionVehicles.find(vehicle->scriptHandle);
            if (script != runtime.missionEnvironment->missionVehicles.end()) {
                script->second.x = actor.position.x;
                script->second.y = actor.position.y;
                script->second.z = actor.position.z;
            }
        }
    } else {
        object->x = movement.position.x;
        object->y = movement.position.y;
        object->z = movement.position.z;
        object->velocity = {};
    }
    state.status = movement.blocked || !extra.clear ? "Blocked by collision" : "Holding target";
    return true;
}

void advanceRagdolls(StorylandPlayTestRuntime& runtime, const StorylandNativeWorld& world,
    std::vector<StorylandNativeTrafficActor>& pedestrians,
    const std::vector<StorylandNativeTrafficActor>& vehicles, float seconds) {
    auto& power = runtime.psychicState;
    size_t active = size_t(runtime.playerRagdoll.active) + size_t(runtime.remoteRagdoll.active);
    for (const auto& ped : runtime.pedestrians) active += size_t(ped.ragdoll.active || ped.ragdoll.requested);
    for (const auto& entry : runtime.missionCombat) active += size_t(entry.second.ragdoll.active || entry.second.ragdoll.requested);
    const auto step = [&](StorylandRagdoll::State& state, const Target& target, bool alive,
        bool eligible, uint8_t removed, Point& position, bool& controlled) {
        const bool held = power.holding && sameTarget(target,power.held);
        if(state.active&&length(subtract(position,state.entityPosition))>5.0f) {
            if(held)storylandReleasePsychicTarget(runtime);
            state={};controlled=false;
            return;
        }
        if (!eligible || state.area != uint32_t(runtime.visibleArea) ||
            (state.modelId>=0 && state.modelId!=target.model) || (alive && state.fatal)) {
            state = {};
            controlled = false;
            return;
        }
        if (!alive && runtime.ragdollEnabled && !state.active && !state.requested && !state.failed &&
            active < maximumOrdinaryRagdolls && length(subtract(position,runtime.playerPosition)) < 85) {
            requestRagdoll(state,target.model,runtime.visibleArea,true,{},removed);
            ++active;
        }
        if (!state.requested && !state.active) { controlled = false; return; }
        state.fatal = !alive;
        StorylandRagdoll::removeParts(state,removed);
        StorylandRagdoll::Control control;
        control.held = held;
        control.akira = held && runtime.psychicMode == StorylandPsychicMode::Akira;
        control.target = power.desired;
        control.motionSpeed = power.motionSpeed;
        const auto extra = [&](const Point& from, const Point& to, float radius) {
            return sweepDynamicBodies(runtime, pedestrians, vehicles, from, to, radius, target);
        };
        const auto result = StorylandRagdoll::advance(state,&world,seconds,control,extra);
        controlled = state.active || (state.requested && !state.failed);
        if (state.active && finite(result.entityPosition)) position = result.entityPosition;
        if (result.recoveryReady && alive && !held && !state.recovering &&
            storylandNativeBodyClear(world,result.recoveryPosition,storylandNativeCharacterBody()) &&
            extra(add(result.recoveryPosition, {0,0,.9f}),
                add(result.recoveryPosition, {0,0,.9f}), .4f).clear) {
            position=state.entityPosition=result.recoveryPosition;
            StorylandRagdoll::startRecovery(state,.65f);
        }
        if (state.recovered) {
            position = state.recoveryPosition;
            state = {};
            controlled = false;
        }
        if (result.failed || state.failed) {
            controlled = false;
            if (held) {
                storylandReleasePsychicTarget(runtime);
                power.status = "This character cannot be lifted";
            }
            return;
        }
        if (!held) return;
        if (!state.active) {
            power.initializationWait += seconds;
            if (power.initializationWait > 1.0f) {
                storylandReleasePsychicTarget(runtime);
                state = {};
                controlled = false;
                power.status = "Target is still loading";
            }
            return;
        }
        power.initializationWait = 0;
        power.strainClock += seconds;
        if (alive && power.strainClock >= .1f) {
            const float exposure = std::min(power.strainClock,.2f);
            power.strainClock = 0;
            const float damage = control.akira ? std::max(0.0f,result.strain - .22f) * exposure * 90.0f : 0;
            if (damage > 0) storylandDamagePowerPed(runtime,target.kind == Kind::MissionPed,
                target.handle,std::min(damage,35.0f),position,runtime.playerPosition);
        }
        power.status = control.akira && result.strain > .22f ? "Stretching target" : "Holding target";
    };
    for (size_t index=0; index<runtime.pedestrians.size() && index<pedestrians.size(); ++index) {
        auto& ped = runtime.pedestrians[index];
        if(ped.health>0&&ped.bloodBurst)ped.bloodBurst=false;
        if (!ped.speechIdentity) ped.speechIdentity=storylandNewCharacterSpeechIdentity();
        const Target target{Kind::AmbientPed,int32_t(index),int32_t(ped.stats.modelId),ped.speechIdentity};
        const bool eligible = ambientEligible(ped) && !runtime.coopGuest;
        if (!ped.ragdoll.active && !ped.ragdoll.requested) ped.ragdoll.area=uint32_t(runtime.visibleArea);
        step(ped.ragdoll,target,ped.health>0,eligible,ped.dismemberment.removedMask,
            pedestrians[index].position,ped.psychicControlled);
        if (ped.psychicControlled) ped.combatSpeed=0;
        if (index<runtime.movementPedestrians.size()) runtime.movementPedestrians[index]=pedestrians[index].position;
    }
    if (runtime.missionEnvironment) for (auto& entry : runtime.missionEnvironment->missionCharacters) {
        auto& character=entry.second;
        auto& combat=runtime.missionCombat[entry.first];
        if(character.alive&&character.health>0&&combat.bloodBurst)combat.bloodBurst=false;
        if(!character.psychicControlled&&combat.psychicControlled) {
            combat.ragdoll={};combat.psychicControlled=false;
        }
        if (!character.speechIdentity) character.speechIdentity=storylandNewCharacterSpeechIdentity();
        const Target target{Kind::MissionPed,entry.first,character.model,character.speechIdentity};
        Point position{character.x,character.y,character.z};
        if (!combat.ragdoll.active && !combat.ragdoll.requested) combat.ragdoll.area=uint32_t(runtime.visibleArea);
        step(combat.ragdoll,target,character.alive&&character.health>0,
            missionEligible(runtime,entry.first,character)&&!runtime.coopGuest,
            combat.dismemberment.removedMask,position,combat.psychicControlled);
        character.psychicControlled=combat.psychicControlled;
        if (combat.psychicControlled) {
            character.x=position.x;character.y=position.y;character.z=position.z;
            character.movementSpeed=0;
            combat.gravityPosition=position;
            combat.gravityPositionValid=true;
            combat.grounded=combat.ragdoll.grounded;
        }
    }
    auto& player=runtime.playerRagdoll;
    if (runtime.health>0 || runtime.occupiedVehicle>=0 ||
        (runtime.missionEnvironment&&runtime.missionEnvironment->cutscene.playing)) player={};
    else if ((runtime.ragdollEnabled||player.active||player.requested) && !player.failed) {
        if (!player.requested && !player.active)
            requestRagdoll(player,-1,runtime.visibleArea,true,{0,0,runtime.verticalSpeed},runtime.playerDismemberment.removedMask);
        const auto playerSweep = [&](const Point& from, const Point& to, float radius) {
            return sweepDynamicBodies(runtime, pedestrians, vehicles, from, to, radius, {}, true);
        };
        const auto result=StorylandRagdoll::advance(player,&world,seconds,{},playerSweep);
        if (player.active && finite(result.entityPosition)) {
            runtime.playerPosition=result.entityPosition;
            runtime.verticalSpeed=0;
            if (runtime.missionEnvironment) {
                runtime.missionEnvironment->x=result.entityPosition.x;
                runtime.missionEnvironment->y=result.entityPosition.y;
                runtime.missionEnvironment->z=result.entityPosition.z;
            }
        }
    } else player={};
    auto& remote=runtime.remoteRagdoll;
    if (!runtime.coopConnected || runtime.coopRemoteAlive || runtime.coopRemoteVehicle>=0 ||
        (!runtime.ragdollEnabled&&!remote.active&&!remote.requested))
        remote={};
    else if (!remote.failed) {
        if (!remote.active&&!remote.requested)
            requestRagdoll(remote,-1,runtime.visibleArea,true,{},runtime.remoteDismemberment.removedMask);
        const auto remoteSweep = [&](const Point& from, const Point& to, float radius) {
            return sweepDynamicBodies(runtime, pedestrians, vehicles, from, to, radius);
        };
        StorylandRagdoll::advance(remote,&world,seconds,{},remoteSweep);
    }
}

}

bool storylandPsychicInputConsumesCombat(const StorylandPlayTestRuntime& runtime) {
    return runtime.psychicMode != StorylandPsychicMode::None && runtime.psychicInput.aim;
}

void storylandReleasePsychicTarget(StorylandPlayTestRuntime& runtime) {
    auto& state=runtime.psychicState;
    const auto target=state.held;
    if (target.kind==Kind::AmbientPed) for (auto& ped:runtime.pedestrians) {
        if (ped.speechIdentity!=target.identity || int32_t(ped.stats.modelId)!=target.model) continue;
        ped.ragdoll.held=false;
        ped.psychicControlled=ped.ragdoll.active;
        if (!ped.ragdoll.active) ped.ragdoll.requested=false;
        break;
    }
    if (target.kind==Kind::MissionPed && runtime.missionEnvironment) {
        const auto found=runtime.missionEnvironment->missionCharacters.find(target.handle);
        if (found!=runtime.missionEnvironment->missionCharacters.end() &&
            found->second.speechIdentity==target.identity && found->second.model==target.model) {
            auto& combat=runtime.missionCombat[target.handle];
            combat.ragdoll.held=false;
            combat.psychicControlled=combat.ragdoll.active;
            found->second.psychicControlled=combat.psychicControlled;
            if (!combat.ragdoll.active) combat.ragdoll.requested=false;
        }
    }
    if (target.kind==Kind::Vehicle) for (auto& vehicle:runtime.vehicles) {
        if (vehicle.psychicIdentity!=target.identity || int32_t(vehicle.nativeDefinition.modelId)!=target.model) continue;
        vehicle.psychicControlled=false;
        vehicle.verticalSpeed=std::clamp(state.releaseVelocity.z,-18.0f,18.0f);
        vehicle.speed=vehicle.lateralSpeed=0;
        vehicle.parked=false;
        vehicle.suspensionAnchorValid=false;
        break;
    }
    if (target.kind==Kind::Object && runtime.missionEnvironment) for (auto& object:runtime.missionEnvironment->objects) {
        if (object.handle!=target.handle || object.psychicIdentity!=target.identity || object.model!=target.model) continue;
        object.psychicControlled=false;
        object.dynamic=true;
        object.gravity=state.objectGravity;
        object.velocity={state.releaseVelocity.x,state.releaseVelocity.y,state.releaseVelocity.z};
        break;
    }
    state.holding=false;
    state.held={};
    state.initializationWait=state.strainClock=state.motionSpeed=0;
    state.releaseVelocity={};
}

void storylandAdvancePsychicPowers(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world, std::vector<StorylandNativeTrafficActor>& pedestrians,
    std::vector<StorylandNativeTrafficActor>& vehicles, const StorylandPsychicInput& input, float seconds) {
    auto& state=runtime.psychicState;
    runtime.psychicInput=input;
    const float dt=std::isfinite(seconds)?std::clamp(seconds,0.0f,.1f):0;
    const bool cinematic=runtime.missionEnvironment&&
        (runtime.missionEnvironment->cutscene.playing||runtime.missionEnvironment->camera.active);
    const bool validPlayer=runtime.health>0 && runtime.playerControl && !runtime.paused &&
        !runtime.pauseMenu && !cinematic && runtime.occupiedVehicle<0 &&
        runtime.vehicleAction==StorylandVehicleAction::None;
    const bool changed=state.observed && (state.area!=runtime.visibleArea || state.life!=runtime.coopLife ||
        state.previousMode!=runtime.psychicMode ||
        length(subtract(runtime.playerPosition,state.previousPlayerPosition))>12);
    if (changed || !validPlayer || !input.aim || runtime.psychicMode==StorylandPsychicMode::None || dt<=0)
        storylandReleasePsychicTarget(runtime);
    state.area=runtime.visibleArea;
    state.life=runtime.coopLife;
    state.previousMode=runtime.psychicMode;
    state.previousPlayerPosition=runtime.playerPosition;
    state.observed=true;
    state.focused={};
    state.actionCooldown=std::max(0.0f,state.actionCooldown-dt);
    if (dt<=0 || runtime.paused || runtime.pauseMenu) return;
    if (cinematic) return;
    const Point origin{input.rayOrigin[0],input.rayOrigin[1],input.rayOrigin[2]};
    Point direction{input.rayDirection[0],input.rayDirection[1],input.rayDirection[2]};
    const float magnitude=length(direction);
    const bool rayValid=finite(origin)&&finite(direction)&&std::isfinite(magnitude)&&magnitude>.01f&&
        length(subtract(origin,runtime.playerPosition))<12;
    if (rayValid) direction=multiply(direction,1.0f/magnitude);
    const bool powers=validPlayer&&input.aim&&rayValid&&runtime.psychicMode!=StorylandPsychicMode::None&&!runtime.coopGuest;
    if (!powers) {
        storylandReleasePsychicTarget(runtime);
        state.status=runtime.coopGuest&&input.aim?"Only the host can use powers in co-op":"";
    } else {
        if (runtime.psychicMode==StorylandPsychicMode::Akira && input.actionCycle) {
            const int action=(int(runtime.psychicAction)+(input.actionCycle%3)+3)%3;
            runtime.psychicAction=StorylandPsychicAction(action);
        }
        if (state.holding && !resolveTarget(runtime,world,pedestrians,vehicles,state.held)) {
            storylandReleasePsychicTarget(runtime);
            state.status="Target unavailable";
        }
        state.focused=state.holding?state.held:pickTarget(runtime,world,pedestrians,vehicles,origin,direction);
        if (input.activate && state.actionCooldown<=0) {
            const auto target=state.focused;
            const auto action=runtime.psychicMode==StorylandPsychicMode::Pyrokinesis?StorylandPsychicAction::Ignite:
                runtime.psychicMode==StorylandPsychicMode::Telekinesis?StorylandPsychicAction::Lift:runtime.psychicAction;
            if (state.holding && action==StorylandPsychicAction::Lift) {
                storylandReleasePsychicTarget(runtime);
                state.status="Released target";
            } else if (target.valid()) {
                bool accepted=false;
                Point entityPosition=target.point;
                if(target.kind==Kind::AmbientPed&&size_t(target.handle)<pedestrians.size())
                    entityPosition=pedestrians[size_t(target.handle)].position;
                else if(target.kind==Kind::MissionPed&&runtime.missionEnvironment) {
                    const auto& character=runtime.missionEnvironment->missionCharacters.at(target.handle);
                    entityPosition={character.x,character.y,character.z};
                }
                if (action==StorylandPsychicAction::Lift) accepted=captureTarget(runtime,target,origin);
                else if (action==StorylandPsychicAction::Ignite) {
                    if (target.kind==Kind::Vehicle) accepted=storylandIgnitePowerVehicle(runtime,size_t(target.handle));
                    else if (target.kind==Kind::AmbientPed||target.kind==Kind::MissionPed)
                        accepted=storylandIgnitePowerPed(runtime,target.kind==Kind::MissionPed,target.handle,entityPosition);
                } else if (target.kind==Kind::AmbientPed||target.kind==Kind::MissionPed) {
                    accepted=storylandBurstPowerPed(runtime,target.kind==Kind::MissionPed,target.handle,entityPosition,runtime.playerPosition);
                    if (accepted) storylandReleasePsychicTarget(runtime);
                }
                state.status=accepted?(action==StorylandPsychicAction::Ignite?"Target ignited":
                    action==StorylandPsychicAction::BloodBurst?"Blood explosion":"Holding target"):
                    "Target resisted the effect";
            } else state.status="Aim at a visible target";
            state.actionCooldown=.22f;
        }
        if (state.holding) {
            const float depth=std::isfinite(input.depthDelta)?std::clamp(input.depthDelta,-8.0f,8.0f):0;
            state.distance=std::clamp(state.distance+depth,2.5f,maximumRange);
            const auto requested=add(origin,multiply(direction,state.distance));
            const auto previous=state.desired;
            const auto candidate=add(previous,limit(subtract(requested,previous),maximumTargetSpeed*dt));
            if (state.held.kind==Kind::AmbientPed||state.held.kind==Kind::MissionPed) {
                const auto extra=[&](const Point& from,const Point& to,float radius) {
                    return sweepDynamicBodies(runtime, pedestrians, vehicles, from, to, radius, state.held);
                };
                const auto movement=StorylandRagdoll::sweepSphere(&world,previous,candidate,.18f,extra);
                state.desired=movement.position;
                if (movement.blocked) state.status="Blocked by collision";
            } else state.desired=candidate;
            state.previousDesired=previous;
            const float angular=std::hypot(std::isfinite(input.yawDelta)?input.yawDelta:0,
                std::isfinite(input.pitchDelta)?input.pitchDelta:0)*radians*state.distance/dt;
            const float motion=length(subtract(state.desired,previous))/dt;
            state.motionSpeed=std::clamp(std::max(angular,motion),0.0f,40.0f);
            if (state.held.kind==Kind::Vehicle||state.held.kind==Kind::Object)
                if (!moveRigidTarget(runtime,world,pedestrians,vehicles,dt)) storylandReleasePsychicTarget(runtime);
        }
    }
    advanceRagdolls(runtime,world,pedestrians,vehicles,dt);
}
