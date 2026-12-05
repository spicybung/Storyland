#pragma once
#include "src/storyland/storyland_time.h"
#include "src/storyland/storyland_blood_effects.h"
#include "src/storyland/storyland_coop_sync.h"
#include "src/storyland/storyland_coop_mission_identity.h"
#include "src/storyland/storyland_coop_empire.h"
#include "src/storyland/storyland_mission_program.h"
#include "src/storyland/storyland_multiplayer.h"
#include "src/storyland/storyland_coop_vehicles.h"
#include "src/storyland/storyland_vehicle_systems.h"
#include "src/storyland/storyland_vehicle_entry.h"
#include "src/storyland/storyland_script_object.h"
#include "src/storyland/storyland_ped_damage.h"
#include "src/storyland/storyland_character_sound_events.h"
#include <set>

class StorylandCoopGame {
public:
    StorylandCoopGame(StorylandPlayTestRuntime& playRuntime, StorylandMissionVm& missionVm,
        StorylandMissionProgram& missionProgram, StorylandMultiplayer& connection)
        : runtime(playRuntime), vm(missionVm), program(missionProgram), network(connection), environment(*playRuntime.missionEnvironment), sync(playRuntime, connection.isHost()) {
        runtime.coopConnected = true;
        runtime.coopPlayerIndex = network.isHost() ? 0 : 1;
        runtime.coopFriendlyFire = network.friendlyFire();
        sync.modelToWire=[this](int32_t model,int32_t& wire,uint32_t& type) {
            if(network.encodeModel(model,wire,type))return true;
            incompatibleModel=true;return false;
        };
        sync.modelFromWire=[this](int32_t wire,uint32_t type,int32_t& model) {
            if(network.decodeModel(wire,type,model))return true;
            incompatibleModel=true;return false;
        };
        sync.animationToWire=[this](int32_t group,int32_t animation,int32_t& wireGroup,int32_t& wireAnimation) {
            if(network.encodeAnimation(group,animation,wireGroup,wireAnimation))return true;
            incompatibleAnimation=true;return false;
        };
        sync.animationFromWire=[this](int32_t group,int32_t animation,int32_t& localGroup,int32_t& localAnimation) {
            if(network.decodeAnimation(group,animation,localGroup,localAnimation))return true;
            incompatibleAnimation=true;return false;
        };
        wasDead = runtime.health <= 0 || runtime.busted;
        runtime.coopHitPlayer = [this](const StorylandCoopPlayerHit& hit) {
            if (!network.friendlyFire()) return;
            if(!sync.hitPlayer(hit))status="Player hit could not be sent: the connection is not ready.";
        };
        sync.onPlayerHit = [this](const StorylandCoopPlayerHit& hit) {
            if (!network.friendlyFire()) return true;
            if (hit.kind == 4) return receiveExplosion(hit);
            if(!collisionWorld || hit.targetLife!=runtime.coopLife || runtime.health<=0 || runtime.busted ||
                !runtime.coopRemoteAlive || (lastPlayerShot && int32_t(hit.shot-lastPlayerShot)<=0))return false;
            const auto weapon=std::find_if(runtime.weapons.begin(),runtime.weapons.end(),
                [&](const auto& w){return w.nativeId==hit.weapon;});
            if(weapon==runtime.weapons.end() || !std::isfinite(weapon->damage) || weapon->damage<=0 ||
                (hit.kind==1 && weapon->fireType!=1) || (hit.kind==16 && weapon->fireType!=0))return false;
            const auto distance=[](const StorylandNativePoint& a,const StorylandNativePoint& b) {
                return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
            };
            const auto attacker=playerTorso(network.remote);
            const auto target=playerTorso(localPlayer);
            // Allow movement during one snapshot interval, but never accept distant
            // hit origins or a claimed ray through static geometry.
            if(distance(hit.origin,attacker)>3 || distance(hit.impact,target)>2 ||
                distance(hit.origin,hit.impact)>weapon->range+1 ||
                storylandTraceNativeSegment(*collisionWorld,hit.origin,hit.impact)<.995f ||
                (lastPlayerAttack>=0 && hit.attackTime-lastPlayerAttack<std::max(.01f,weapon->interval)*.8f))return false;
            lastPlayerShot=hit.shot; lastPlayerAttack=hit.attackTime;
            storylandRequestWeaponHitSpeech(runtime,-1,runtime.playerPosition,hit.weapon);
            if (runtime.inflictDamage(weapon->damage, uint8_t(hit.kind), hit.weapon, true,
                hit.hitPiece, hit.hitDirection, true, &hit.origin)) {
                world().playerLastWeaponDamage=hit.weapon;
                world().playerDamageSource={StorylandMissionEnvironment::DamageSourceKind::Character,-2};
            }
            return true;
        };
        sync.onParticles = [this](float sampledAt,const std::vector<StorylandRuntimeParticle>& particles) {
            if (!storylandCoopPlayerInArea(network.connected(),network.remote.area,world().area)) return;
            const float age=std::max(0.0f,network.remote.elapsed+float(std::clamp(clock-remoteSampleTime,0.0,1.0))-sampledAt);
            for(auto p:particles) {
                if(runtime.particles.size()>=2048)break;
                if(p.remaining<=age)continue;
                p.remaining-=age;
                storylandAdvanceNativeParticlePresentation(p,age);
                storylandAdvanceParticleTexture(p,age);
                storylandUpdateBloodPool(p,age);
                if(p.remaining<=0)continue;
                p.position.x+=p.velocity.x*age; p.position.y+=p.velocity.y*age; p.position.z+=p.velocity.z*age;
                runtime.particles.push_back(p);
            }
        };
        sync.onVehicleEvent = [this](const auto& event) { return receiveVehicleEvent(event); };
        runtime.coopVehicleEntryAllowed = [this](int32_t slot, int32_t seat, const StorylandNativePoint& position) {
            return permitVehicleEntry(slot, seat, position);
        };
        runtime.coopPreferredVehicleSeat = [this](int32_t slot, const StorylandNativePoint& position) {
            if (!vehicleActors || slot < 0 || size_t(slot) >= vehicleActors->size() ||
                size_t(slot) >= runtime.vehicles.size() || !runtime.vehicles[size_t(slot)].coopControlled) return -1;
            return storylandCoopAtDriverDoor(position, (*vehicleActors)[size_t(slot)], runtime.vehicles[size_t(slot)]) ? -1 : 0;
        };
        runtime.coopDisplaceDriver = [this](uint32_t identity, const StorylandNativePoint& position) {
            if (!identity || identity != approvedJack || pendingJackLife != runtime.coopLife) return false;
            StorylandCoopSync::VehicleEvent event;
            event.action = StorylandCoopSync::VehicleEvent::Action::Take;
            event.identity = identity; event.life = runtime.coopLife; event.model = pendingJackModel; event.position = position;
            if (!sync.vehicleEvent(event)) return false;
            takingVehicle = identity;
            approvedJack = pendingJack = 0; pendingJackSlot = -1;
            return true;
        };
        lastResult = world().missionResult.sequence;
        runtime.coopGuest = world().coopGuest = !network.isHost();
        sync.mapMissionIdentity=[this](int32_t& index,const std::string& identity,uint64_t fingerprint) {
            if(index<0)return true;
            if(!missionScript) {incompatibleMission=true;return false;}
            // A matching mission name does not prove that the two scripts use
            // equivalent instructions, handles or global variables.  Free roam
            // can use translated model identities; mission execution requires
            // matching script bytes and native command behavior.
            if(!storylandCoopMissionExecutionCompatible(missionFingerprint,fingerprint)) {
                incompatibleMission=true;return false;
            }
            const int32_t mapped=storylandCoopMapMission(*missionScript,missionFingerprint,index,identity,fingerprint);
            if(mapped<0) {incompatibleMission=true;return false;}
            index=mapped;return true;
        };
        sync.onMissionBegin = [this](int32_t index, bool restarted) {
            resetActorBindings(); requestedCutsceneSkip.clear();
            appliedResultEpoch = reportedResultEpoch = 0; stoppedByResult = false;
            if (restarted) {
                if (!restartMission || !restartMission(index))
                    status = "The host restarted the mission, but your game could not restart it.";
            } else if (index >= 0 && index < 0x40000000 && !program.startCoopMission(index, vm))
                status = "Your game could not start the host's mission. Check that both players have the same mission files.";
            lastResult = world().missionResult.sequence;
        };
        sync.onMissionResult = [this](uint64_t epoch, int32_t, StorylandCoopSync::Phase phase,
            const std::string& key, StorylandMissionFailure failure) {
            if (appliedResultEpoch == epoch) return;
            appliedResultEpoch = epoch;
            const auto outcome = phase == StorylandCoopSync::Phase::Passed ?
                StorylandMissionOutcome::Passed : StorylandMissionOutcome::Failed;
            const bool localResult = (world().missionResult.sequence != lastResult || reportedResultEpoch == epoch) &&
                world().missionResult.outcome == outcome && world().missionResult.key == key;
            if (!localResult) {
                program.applyCoopOutcome(vm, outcome, failure, key);
                stoppedByResult = true;
            }
            lastResult = world().missionResult.sequence;
            runtime.statistics = world().statistics;
        };
        runtime.routeMissionCharacterDamage = [this](const StorylandMissionCharacterDamage& request) {
            if (!runtime.coopGuest) return false;
            auto timed = request;
            timed.attackTime = runtime.elapsed;
            if (timed.playerAttack && !sync.requestHit(timed.handle, timed))
                status = "Could not send this hit to the other player yet.";
            return true;
        };
        if (network.isHost()) {
            world().coopTargetPosition = [this](int32_t handle, std::array<float,3>& point) {
                const auto found = world().missionCharacters.find(handle);
                if (found == world().missionCharacters.end()) return -1;
                const auto& character = found->second;
                const bool explicitAttack = character.objective == 0xE4 || character.objective == 0xE5;
                const bool police = (character.type == 6 || character.pedStats.name == "STAT_COP") &&
                    !explicitAttack && !character.provokedByPlayer;
                const int player = sync.npcTarget({character.x, character.y, character.z}, police);
                point = player == 1 ? std::array<float,3>{network.remote.x,network.remote.y,network.remote.z} :
                    std::array<float,3>{world().x,world().y,world().z};
                return player;
            };
            runtime.coopChooseTarget = [this](const StorylandNativePoint& position, bool police) {
                return sync.npcTarget(position, police);
            };
            runtime.coopDamageRemote = [this](float amount, int32_t weapon, uint8_t kind, int32_t attacker, uint8_t piece) {
                if (!sync.damageRemotePlayer(amount, weapon, kind, attacker, piece)) status = "Could not send this damage to the other player yet.";
            };
        }
    }
    ~StorylandCoopGame() {
        empireReinforcements.clear(world(),[this](int32_t handle){if(actorRemoved)actorRemoved(handle);});
        runtime.coopHitPlayer = {}; runtime.coopRemoteLife = 0;
        runtime.coopConnected = false; runtime.coopRemoteVehicle = -1; runtime.coopPlayerIndex = 0;
        runtime.coopVehicleEntryAllowed = {}; runtime.coopPreferredVehicleSeat = {}; runtime.coopDisplaceDriver = {};
        for (auto& vehicle : runtime.vehicles) { vehicle.coopControlled = false; vehicle.coopSeatReserved = false; vehicle.coopIdentity = 0; }
        runtime.routeMissionCharacterDamage = {};
        runtime.coopChooseTarget = {}; runtime.coopDamageRemote = {};
        world().coopTargetPosition = {};
        runtime.coopGuest = world().coopGuest = runtime.coopRemoteAlive = false;
        for (auto& entry : world().missionCharacters) entry.second.networkControlled = false;
    }
    StorylandCoopGame(const StorylandCoopGame&) = delete;
    StorylandCoopGame& operator=(const StorylandCoopGame&) = delete;
    std::string status;
    void setMissionScript(const StorylandScmFile& script) {
        missionScript=&script;
        missionFingerprint=storylandCoopMissionExecutionFingerprint(script,vm.vcs,vm.vcsOpcodePlatform);
    }
    std::function<void(int32_t)> actorRemoved;
    std::function<void(int32_t, float, float)> actorMovement;
    StorylandCoopSync::Validator validateHit;
    const StorylandNativeWorld* collisionWorld = nullptr;
    std::vector<StorylandNativeTrafficActor>* vehicleActors = nullptr;
    std::function<bool(int32_t)> ensureVehicleModel;
    std::function<bool()> skipCutscene;
    // Queue a platform restart; do not destroy this connection inside its receive callback.
    std::function<bool(int32_t)> restartMission;

    void restartWorld() {
        empireReinforcements.clear(world(),[this](int32_t handle){if(actorRemoved)actorRemoved(handle);});
        restartRequested = network.isHost(); cursor = 0; nextPublish = 0;
        requestedCutsceneSkip.clear(); lastPlayerAttack = -1; lastPlayerShot = 0;
        lastExplosionShot = 0;
        pendingJack = approvedJack = grantedJack = takingVehicle = 0;
        pendingJackSlot = -1; sentGarages.clear();
        for (auto& vehicle : runtime.vehicles) vehicle.coopSeatReserved = false;
        appliedResultEpoch = reportedResultEpoch = 0; stoppedByResult = false;
        lastResult = world().missionResult.sequence;
        if (++runtime.coopLife == 0) ++runtime.coopLife;
        wasDead = runtime.health <= 0 || runtime.busted;
    }
    bool requestCutsceneSkip() {
        if (!network.connected() || !world().cutscene.playing || world().cutscene.name.empty()) return false;
        requestedCutsceneSkip = world().cutscene.name;
        return true;
    }
    bool applyingCutsceneSkip() const { return applyingSkip; }

    void beforeSimulation(const StorylandNetworkPlayer& local, double now) {
        clock = now; localPlayer=local;
        runtime.coopFriendlyFire = network.friendlyFire();
        world().coopFriendlyFire = runtime.coopFriendlyFire;
        if (network.isHost()) {
            world().coopGuestStage = storylandCoopGuestStage(vm.vcs, world().passedMissions,
                world().missionText, world().coopGuestStage);
            network.setGuestStage(world().coopGuestStage);
        } else {
            world().coopGuestStage = network.guestStage();
            storylandSetPlayTestClock(runtime,network.remote.gameHour);
            world().hour=runtime.clockHour;
            world().clockResetRequested=false;
            if (world().forcedWeather != network.remote.weather) {
                world().forcedWeather = network.remote.weather; world().weatherChanged = true;
            }
        }
        prepareVehicles();
        const bool dead=runtime.health<=0 || runtime.busted;
        if(wasDead && !dead) { if(++runtime.coopLife==0)++runtime.coopLife; }
        wasDead=dead;
        const bool observedRemoteLife = remoteLife != 0;
        if(remoteLife!=network.remote.life) {
            remoteLife=network.remote.life;lastPlayerAttack=-1;lastPlayerShot=lastExplosionShot=0;
            remoteSeveranceObserved=false;
        }
        if(lastRemoteSequence!=network.remoteSequence()) {
            remoteSampleTime=now;lastRemoteSequence=network.remoteSequence();
            if(remoteShotKnown && network.remote.shotSerial!=remoteShot && network.remote.health>0) {
                const auto weapon=std::find_if(runtime.weapons.begin(),runtime.weapons.end(),
                    [&](const auto& w){return w.nativeId==network.remote.weapon;});
                if(weapon!=runtime.weapons.end() && runtime.soundEvents.size()<256) {
                    StorylandPlayTestSoundEvent event(weapon->fireType==0?StorylandPlayTestSound::MeleeSwing:StorylandPlayTestSound::WeaponShot);
                    event.position={network.remote.x,network.remote.y,network.remote.z+1};event.positioned=true;
                    event.weapon=int(weapon-runtime.weapons.begin());event.speaker=-2;runtime.soundEvents.push_back(event);
                }
            }
            remoteShot=network.remote.shotSerial;remoteShotKnown=true;
        }
        if (runtime.coopRemoteLife != network.remote.life) runtime.remoteDismemberment = {};
        if (network.remote.health > 0 && runtime.remoteDismemberment.removedMask) runtime.remoteDismemberment = {};
        else if (runtime.remoteDismemberment.removedMask != network.remote.dismemberedParts) {
            const uint8_t added = uint8_t(network.remote.dismemberedParts & ~runtime.remoteDismemberment.removedMask);
            StorylandDismemberment::record(runtime.remoteDismemberment, added, runtime.elapsed,
                {network.remote.x, network.remote.y, network.remote.z}, nullptr);
            runtime.remoteDismemberment.removedMask = network.remote.dismemberedParts;
        }
        if (network.remote.health > 0) remoteSeveranceObserved = false;
        else if (network.remote.dismemberedParts && !remoteSeveranceObserved) {
            remoteSeveranceObserved = true;
            if (observedRemoteLife && runtime.extendedAndSaFeatures && network.remote.visible() &&
                storylandCoopPlayerInArea(network.connected(),network.remote.area,world().area))
                storylandQueueDismembermentScream(runtime,-2,
                    {network.remote.x,network.remote.y,network.remote.z},-1,remoteSpeechIdentity);
        }
        runtime.coopRemoteLife=network.remote.life;
        setPlayer(network.isHost() ? 0 : 1, local);
        setPlayer(network.isHost() ? 1 : 0, network.remote);
        runtime.coopRemotePosition = {network.remote.x, network.remote.y, network.remote.z};
        runtime.coopRemoteTorso = playerTorso(network.remote);
        runtime.coopRemoteHeading = network.remote.heading;
        runtime.coopRemoteAlive = storylandCoopPlayerInArea(network.connected(),network.remote.area,world().area) && network.remote.health > 0 &&
            !network.remote.dead() && !network.remote.busted() && network.remote.visible();
        empireReinforcements.update(world(),vm.vcs,network.isHost(),network.connected(),{local.x,local.y,local.z},
            [this](const StorylandNativePoint& position) {
                return collisionWorld&&storylandNativeBodyClear(*collisionWorld,position,storylandNativeCharacterBody());
            },[this](int32_t handle){if(actorRemoved)actorRemoved(handle);});
        if (restartRequested) return;
        if (network.isHost()) sync.observeCutscene(world().cutscene.name, world().cutscene.playing,
            world().cutscene.startRequest);
        const auto result = sync.pump(network, validateHit);
        if(incompatibleMission||incompatibleModel||incompatibleAnimation) {
            network.disconnect();
            status=incompatibleModel?
                "Co-op stopped because a character, vehicle, or object could not be matched between the two games.":
                incompatibleAnimation?"Co-op stopped because a character movement could not be matched between the two games.":
                "Co-op stopped because the game version or mission files do not match.";
            network.status=status;
            return;
        }
        if (result.rejected) status = "A co-op update was skipped because it arrived too late or could not be used.";
        processSupportVehicles();
        if (!requestedCutsceneSkip.empty()) {
            if (!world().cutscene.playing || requestedCutsceneSkip != world().cutscene.name ||
                sync.requestCutsceneSkip(requestedCutsceneSkip)) requestedCutsceneSkip.clear();
        }
        if (skipCutscene && sync.takeCutsceneSkip(world().cutscene.name, world().cutscene.playing)) {
            struct SkipGuard {
                bool& flag;
                explicit SkipGuard(bool& flag) : flag(flag) { flag = true; }
                ~SkipGuard() { flag = false; }
            } guard(applyingSkip);
            if (!skipCutscene()) status = "Your game could not skip the cutscene with the other player.";
        }
        applyActors();
        if (approvedJack && pendingJackSlot >= 0 && vehicleActors && runtime.occupiedVehicle < 0 &&
            runtime.vehicleAction == StorylandVehicleAction::None && pendingJackLife == runtime.coopLife) {
            if (!storylandBeginPlayTestVehicleEntry(runtime, *vehicleActors, runtime.playerPosition, pendingJackSlot, -1)) {
                approvedJack = pendingJack = 0; pendingJackSlot = -1;
            }
        }
    }

    void afterSimulation(int32_t activeMission, double now) {
        prepareVehicles();
        publishGarages();
        const auto result = world().missionResult;
        if (!restartRequested && sync.missionId() && sync.missionPhase() == StorylandCoopSync::Phase::Running &&
            result.sequence != lastResult && result.outcome != StorylandMissionOutcome::None) {
            const auto phase = result.outcome == StorylandMissionOutcome::Passed ?
                StorylandCoopSync::Phase::Passed : StorylandCoopSync::Phase::Failed;
            const std::string key = result.key.substr(0, 64);
            const bool sent = network.isHost() ? sync.setMissionPhase(phase, key, result.failure) :
                sync.requestMissionPhase(phase, key, result.failure);
            if (sent) { lastResult = result.sequence; reportedResultEpoch = sync.missionId(); }
        }
        // A terminal event may finish the active VM in the callback above.
        if (stoppedByResult) activeMission = -1;
        if (network.isHost()) {
            bool epochReady = true;
            if (restartRequested || !sync.missionId() || sync.missionIndex() != activeMission) {
                if (sync.beginMission(activeMission, activeMission < 0 ?
                    StorylandCoopSync::Phase::FreeRoam : StorylandCoopSync::Phase::Running, restartRequested,
                    missionScript?storylandCoopUniqueMissionIdentity(*missionScript,activeMission):std::string{},missionFingerprint)) {
                    cursor = 0; nextPublish = 0; lastResult = world().missionResult.sequence; stoppedByResult = false;
                    restartRequested = false;
                } else epochReady = false;
            }
            if (epochReady) sync.observeCutscene(world().cutscene.name, world().cutscene.playing,
                world().cutscene.startRequest);
            if(epochReady)processSupportVehicles();
            if (epochReady && now >= nextPublish && network.pendingGameMessages() < 16 && sync.pending() < 8) {
                nextPublish = now + 0.1;
                std::vector<int32_t> removed;
                for (const auto& entry : sync.actors())
                    if (!world().missionCharacters.count(entry.first)) removed.push_back(entry.first);
                for (int32_t handle : removed) if (!sync.removeActor(handle)) break;
                unsigned count = 0;
                auto actor = world().missionCharacters.upper_bound(cursor);
                for (; actor != world().missionCharacters.end() && count < 8; ++actor, ++count) {
                    const auto& character = actor->second;
                    const bool police = character.type == 6 || character.pedStats.name == "STAT_COP";
                    const bool enemy = character.provokedByPlayer || (character.fearFlags & 1u) ||
                        ((character.objective == 0xE4 || character.objective == 0xE5) && character.objectiveTarget == 0);
                    if (!sync.publishActor(actor->first, police ? StorylandCoopSync::Kind::Police :
                        enemy ? StorylandCoopSync::Kind::Enemy : StorylandCoopSync::Kind::Civilian)) break;
                    cursor = actor->first;
                }
                if (actor == world().missionCharacters.end() && sync.completeSnapshot()) cursor = 0;
            }
        } else applyActors();
        // Send short-lived presentation once, in bounded batches. Dropping excess
        // smoke under congestion must not delay damage or mission results.
        const auto urgentParticle=[](const StorylandRuntimeParticle& p) {
            return p.kind==StorylandParticleKind::MuzzleFlash||p.kind==StorylandParticleKind::Explosion||
                p.kind==StorylandParticleKind::Flash||p.kind==StorylandParticleKind::Blood;
        };
        const bool urgent=std::any_of(runtime.particles.begin(),runtime.particles.end(),
            [&](const auto& p){return !p.coopSent&&urgentParticle(p);});
        if(now>=nextParticles || urgent) {
            nextParticles=now+.05;
            std::vector<StorylandRuntimeParticle> batch;
            std::vector<size_t> selected;
            size_t selectedThisTick=0;
            bool canSend=network.pendingGameMessages()<8 && sync.pending()<8;
            const auto flushBatch=[&]() {
                if(batch.empty())return;
                if(sync.publishParticles(runtime.elapsed,batch)) {
                    for(size_t index:selected)runtime.particles[index].coopSent=true;
                } else canSend=false;
                batch.clear();selected.clear();
                if(sync.pending()>=8)canSend=false;
            };
            for(bool important:{true,false})for(size_t index=0;index<runtime.particles.size();++index) {
                auto& p=runtime.particles[index];
                if(p.coopSent||urgentParticle(p)!=important)continue;
                // Invalid particles cannot block a whole batch.
                if(!StorylandCoopSync::particleReplicable(p)) {p.coopSent=true;continue;}
                const bool screen=StorylandCoopSync::screenParticle(p);
                if(screen && !StorylandCoopSync::usableViewport(runtime.coopViewportWidth,runtime.coopViewportHeight)) {
                    p.coopSent=true;continue;
                }
                if(p.remaining<=0 || p.lifetime>60 || p.size<=0 ||
                    (!screen && std::hypot(p.position.x-localPlayer.x,p.position.y-localPlayer.y,p.position.z-localPlayer.z)>80)) {
                    p.coopSent=true;continue;
                }
                if(!canSend || selectedThisTick>=8) {
                    if(!important)p.coopSent=true;
                    continue;
                }
                batch.push_back(p);selected.push_back(index);++selectedThisTick;
                if(batch.size()==StorylandCoopSync::MaximumParticlesPerPacket)flushBatch();
            }
            flushBatch();
        }
        if (restartRequested) sync.flush([&](const auto& bytes){return network.sendGameMessage(bytes);});
        else sync.pump(network, validateHit);
    }

    const StorylandCoopSync& state() const { return sync; }
private:
    StorylandCoopEmpireReinforcements empireReinforcements;
    const StorylandScmFile* missionScript=nullptr;
    uint64_t missionFingerprint=0;
    bool incompatibleMission=false;
    bool incompatibleAnimation=false;
    bool incompatibleModel=false;
    bool receiveExplosion(const StorylandCoopPlayerHit& hit) {
        StorylandExplosionProfile profile;
        if (hit.targetLife != runtime.coopLife || runtime.health <= 0 || runtime.busted ||
            network.remote.area != world().area ||
            (lastExplosionShot && int32_t(hit.shot-lastExplosionShot) <= 0) ||
            !storylandExplosionProfile(hit.explosionType, profile)) return false;
        if (!vm.vcs) profile.weapon = storylandNativeExplosionWeapon(false);
        if (hit.weapon != profile.weapon || std::fabs(hit.attackTime-network.remote.elapsed) > 3 ||
            std::hypot(hit.impact.x-world().x,hit.impact.y-world().y,hit.impact.z-world().z) > 3) return false;
        lastExplosionShot = hit.shot;
        const float distance = std::hypot(hit.origin.x-world().x,hit.origin.y-world().y,hit.origin.z-world().z);
        const float factor = distance < profile.radius ? std::min(1.0f, 2.0f*(1-distance/profile.radius)) : 0;
        if (factor <= 0) return true;
        if (runtime.occupiedVehicle >= 0 && runtime.vehicleAction == StorylandVehicleAction::None) {
            if (size_t(runtime.occupiedVehicle) >= runtime.vehicles.size()) return false;
            auto& car = runtime.vehicles[size_t(runtime.occupiedVehicle)];
            if (!car.coopControlled && car.canBeDamaged && !(car.damageProofs & 4u)) {
                car.health = std::max(0.0f, car.health-1100*factor); car.visiblyDamaged = true;
                const auto scripted = world().missionVehicles.find(car.scriptHandle);
                if (scripted != world().missionVehicles.end()) {
                    scripted->second.health = car.health; scripted->second.alive = car.health > 0;
                    scripted->second.lastWeaponDamage = profile.weapon;
                    scripted->second.lastDamageSource = {StorylandMissionEnvironment::DamageSourceKind::Character, -2};
                }
            }
        } else if (runtime.inflictDamage(250*factor, 4, profile.weapon, true, 0, 0, true)) {
            world().playerLastWeaponDamage = profile.weapon;
            world().playerDamageSource = {StorylandMissionEnvironment::DamageSourceKind::Character, -2};
        }
        return true;
    }
    bool permitVehicleEntry(int32_t slot, int32_t seat, const StorylandNativePoint& position) {
        if (!vehicleActors || slot < 0 || size_t(slot) >= vehicleActors->size() || size_t(slot) >= runtime.vehicles.size()) return true;
        const auto& vehicle = runtime.vehicles[size_t(slot)];
        if (seat >= 0 || !vehicle.coopControlled) return true;
        if (!storylandCoopAtDriverDoor(position, (*vehicleActors)[size_t(slot)], vehicle)) return false;
        if (approvedJack == vehicle.coopIdentity && pendingJackLife == runtime.coopLife) return true;
        if (pendingJack == vehicle.coopIdentity && pendingJackLife == runtime.coopLife && clock < jackDeadline) return false;
        StorylandCoopSync::VehicleEvent event;
        event.identity = vehicle.coopIdentity; event.life = runtime.coopLife;
        event.model = int32_t(vehicle.nativeDefinition.modelId); event.position = position;
        if (sync.vehicleEvent(event)) {
            pendingJack = event.identity; pendingJackLife = event.life; pendingJackModel = event.model;
            pendingJackSlot = slot; jackDeadline = clock + 3;
        }
        return false;
    }
    bool receiveVehicleEvent(const StorylandCoopSync::VehicleEvent& event) {
        using Action = StorylandCoopSync::VehicleEvent::Action;
        if (!vehicleActors) return false;
        if(event.action==Action::SpawnSupport) {
            if(network.isHost()||sync.missionPhase()!=StorylandCoopSync::Phase::Running||
                event.life!=network.remote.life||(event.identity&0xc0000000u)!=0xc0000000u)return false;
            if(supportEpoch!=sync.missionId()) {
                supportEpoch=sync.missionId();supportSources.clear();pendingSupport.clear();
            }
            if(supportVehicles.count(event.identity)||pendingSupport.count(event.identity))return true;
            if(pendingSupport.size()>=16)return false;
            pendingSupport.emplace(event.identity,event);
            return true;
        }
        if (event.action == Action::Grant || event.action == Action::Reject) {
            if (event.identity != pendingJack || event.life != pendingJackLife ||
                event.model != pendingJackModel || event.life != runtime.coopLife || clock > jackDeadline) return false;
            if (event.action == Action::Grant) { approvedJack = event.identity; jackDeadline = clock + 10; }
            else { pendingJack = approvedJack = 0; pendingJackSlot = -1; }
            return true;
        }
        if (event.life != network.remote.life) return false;
        int32_t slot = storylandCoopVehicleSlot(runtime, *vehicleActors, event.identity, event.model);
        if (event.action == Action::Garage) {
            if (slot < 0) return false;
            auto& vehicle = runtime.vehicles[size_t(slot)];
            if (vehicle.garageOwner != uint8_t(1-runtime.coopPlayerIndex) || slot == runtime.occupiedVehicle ||
                slot == runtime.transitionVehicle) return false;
            if (event.garage >= 0) {
                const auto garage = std::find_if(world().garages.begin(), world().garages.end(),
                    [&](const auto& value) { return value.handle == event.garage; });
                if (garage == world().garages.end() ||
                    !storylandGarageContainsPoint(*garage, {event.position.x,event.position.y,event.position.z}, 1)) return false;
                vehicle.savedGarage = event.garage; vehicle.visible = false; vehicle.collisionEnabled = false;
                vehicle.positionFrozen = true; vehicle.coopControlled = false;
                (*vehicleActors)[size_t(slot)].position = event.position;
            } else if (vehicle.savedGarage >= 0) {
                vehicle.savedGarage = -1; vehicle.visible = true; vehicle.collisionEnabled = true;
                vehicle.positionFrozen = false; vehicle.parked = true;
            }
            return true;
        }
        if (slot < 0 || slot != runtime.occupiedVehicle || runtime.playerVehicleSeat >= 0 ||
            runtime.health <= 0 || runtime.busted || world().playerStayInCarWhenJacked) return false;
        const auto& actor = (*vehicleActors)[size_t(slot)];
        auto& vehicle = runtime.vehicles[size_t(slot)];
        if (event.action == Action::Request) {
            const bool valid = runtime.vehicleAction == StorylandVehicleAction::None &&
                network.remote.health > 0 && !network.remote.dead() && !network.remote.busted() &&
                network.remote.area == world().area &&
                std::hypot(network.remote.x-event.position.x,network.remote.y-event.position.y,
                    network.remote.z-event.position.z) < 2.5f &&
                storylandCoopAtDriverDoor(event.position, actor, vehicle) && std::fabs(vehicle.speed) < 2.0f &&
                (!collisionWorld || storylandTraceNativeSegment(*collisionWorld,
                    {event.position.x,event.position.y,event.position.z+1},
                    {actor.position.x,actor.position.y,actor.position.z+1}) >= .995f);
            auto response = event; response.action = valid ? Action::Grant : Action::Reject;
            if (!sync.vehicleEvent(response)) return false;
            if (valid) {
                grantedJack = event.identity; grantedJackLife = event.life; grantedDeadline = clock + 10;
                vehicle.coopSeatReserved = true; vehicle.speed = vehicle.lateralSpeed = 0;
            }
            return true;
        }
        if (event.action != Action::Take || grantedJack != event.identity ||
            grantedJackLife != event.life || clock > grantedDeadline ||
            !storylandCoopAtDriverDoor(event.position, actor, vehicle)) return false;
        grantedJack = 0;
        vehicle.coopSeatReserved = false;
        runtime.occupiedVehicle = -1; runtime.playerVehicleSeat = -1;
        runtime.vehicleAction = StorylandVehicleAction::None; runtime.transitionVehicle = -1;
        runtime.vehicleTransitionPrepared = false;
        runtime.playerPosition = event.position;
        runtime.movementSpeed = 0; world().speed = 0;
        world().inVehicle = false; world().occupiedMissionVehicle = -1; world().playerPassengerSeat = -1;
        world().playerVehicleTransition = false; world().playerWarped = true;
        world().x = event.position.x; world().y = event.position.y; world().z = event.position.z;
        vehicle.garageOwner = uint8_t(1-runtime.coopPlayerIndex); vehicle.hasDriver = false;
        return true;
    }
    void prepareVehicles() {
        if (!vehicleActors) return;
        if (grantedJack && (clock > grantedDeadline || grantedJackLife != network.remote.life)) {
            for (auto& vehicle : runtime.vehicles) if (vehicle.coopIdentity == grantedJack) vehicle.coopSeatReserved = false;
            grantedJack = 0;
        }
        const int32_t localSlot = runtime.vehicleAction == StorylandVehicleAction::None ?
            runtime.occupiedVehicle : runtime.transitionVehicle;
        if (localSlot >= 0 && size_t(localSlot) < runtime.vehicles.size() && size_t(localSlot) < vehicleActors->size()) {
            auto& vehicle = runtime.vehicles[size_t(localSlot)];
            if (!vehicle.coopIdentity) {
                if (vehicle.scriptHandle >= 0 && vehicle.scriptHandle < 0x40000000)
                    vehicle.coopIdentity = 0x40000000u | uint32_t(vehicle.scriptHandle + 1);
                else {
                    if (++nextVehicleIdentity >= 0x40000000u) nextVehicleIdentity = 1;
                    vehicle.coopIdentity = nextVehicleIdentity | (runtime.coopPlayerIndex ? 0x80000000u : 0u);
                }
            }
            if (runtime.occupiedVehicle == localSlot && runtime.playerVehicleSeat < 0 && !vehicle.coopControlled)
                vehicle.garageOwner = runtime.coopPlayerIndex;
        }
        const int32_t previous = runtime.coopRemoteVehicle;
        const int32_t current = network.remote.vehicleModel < 0 ? -1 :
            storylandBindCoopVehicle(runtime, *vehicleActors, network.remote, ensureVehicleModel);
        if (previous >= 0 && previous != current && size_t(previous) < runtime.vehicles.size()) {
            auto& vehicle = runtime.vehicles[size_t(previous)];
            vehicle.coopControlled = false; vehicle.hasDriver = false; vehicle.parked = true;
        }
        runtime.coopRemoteVehicle = current;
        if (takingVehicle && (localSlot != current || network.remote.vehicleIdentity != takingVehicle ||
            !network.remote.seated() || network.remote.seat >= 0)) takingVehicle = 0;
        if (current >= 0) {
            auto& vehicle = runtime.vehicles[size_t(current)];
            const bool takingDriverSeat = takingVehicle && vehicle.coopIdentity == takingVehicle &&
                localSlot == current && runtime.playerVehicleSeat < 0;
            if (takingDriverSeat || !network.remote.seated() || network.remote.seat >= 0)
                vehicle.coopControlled = false;
            else storylandApplyCoopVehicle(runtime, *vehicleActors, current, network.remote);
        }
        if (pendingJack && (pendingJackLife != runtime.coopLife || clock > jackDeadline)) {
            pendingJack = approvedJack = 0; pendingJackSlot = -1;
        }
    }

    bool spawnSupportVehicle(const StorylandCoopSync::VehicleEvent& event) {
        if(!vehicleActors||vehicleActors->size()>=runtime.vehicles.size())return false;
        if(storylandCoopVehicleSlot(runtime,*vehicleActors,event.identity,event.model)>=0)return true;
        StorylandNetworkPlayer remote;
        remote.vehicleIdentity=event.identity;remote.vehicleModel=event.model;
        remote.area=world().area;remote.carX=event.position.x;remote.carY=event.position.y;
        remote.carZ=event.position.z;remote.carHeading=event.heading;
        const auto definition=std::find_if(runtime.modelDefinitions.begin(),runtime.modelDefinitions.end(),
            [&](const auto& item){return int32_t(item.modelId)==event.model;});
        if(definition!=runtime.modelDefinitions.end()&&definition->domain==StorylandVehicleDomain::Water)
            remote.carFlags|=1;
        const int32_t slot=storylandBindCoopVehicle(runtime,*vehicleActors,remote,ensureVehicleModel);
        if(slot<0)return false;
        auto& vehicle=runtime.vehicles[size_t(slot)];
        (*vehicleActors)[size_t(slot)].water=vehicle.nativeDefinition.domain==StorylandVehicleDomain::Water;
        vehicle.garageOwner=1;vehicle.coopControlled=false;vehicle.hasDriver=false;
        vehicle.parked=true;vehicle.aiActive=false;vehicle.missionDriver=false;
        supportVehicles[event.identity]=sync.missionId();
        return true;
    }

    void processSupportVehicles() {
        using Action=StorylandCoopSync::VehicleEvent::Action;
        if(!vehicleActors)return;
        const uint64_t epoch=sync.missionId();
        const bool active=epoch&&sync.missionPhase()==StorylandCoopSync::Phase::Running;
        if(supportEpoch!=epoch||!active) {
            supportEpoch=epoch;supportSources.clear();pendingSupport.clear();
        }
        for(auto it=supportVehicles.begin();it!=supportVehicles.end();) {
            if(active&&it->second==epoch){++it;continue;}
            const uint32_t identity=it->first;
            const bool remoteUsing=network.remote.seated()&&network.remote.vehicleIdentity==identity;
            bool inUse=remoteUsing;
            for(size_t slot=0;slot<vehicleActors->size()&&slot<runtime.vehicles.size();++slot) {
                auto& vehicle=runtime.vehicles[slot];
                if(vehicle.coopIdentity!=identity)continue;
                inUse|=int(slot)==runtime.occupiedVehicle||int(slot)==runtime.transitionVehicle;
                if(!inUse) {vehicle.visible=false;vehicle.collisionEnabled=false;vehicle.health=0;vehicle.coopIdentity=0;}
                break;
            }
            if(inUse)++it;else it=supportVehicles.erase(it);
        }
        if(!active)return;
        for(auto it=pendingSupport.begin();it!=pendingSupport.end();) {
            if(spawnSupportVehicle(it->second))it=pendingSupport.erase(it);else ++it;
        }
        if(!network.isHost()||!network.connected()||!runtime.coopRemoteAlive||!collisionWorld)return;
        for(const auto& entry:world().missionVehicles) {
            const int32_t handle=entry.first;const auto& scripted=entry.second;
            const int32_t slot=scripted.spawnedSlot;
            if(handle<0||scripted.deleted||!scripted.alive||slot<0||
                size_t(slot)>=vehicleActors->size()||size_t(slot)>=runtime.vehicles.size())continue;
            const auto& vehicle=runtime.vehicles[size_t(slot)];
            const auto& actor=(*vehicleActors)[size_t(slot)];
            if(vehicle.scriptHandle!=handle||(!vehicle.nativeDefinition.twoWheels()&&
                !vehicle.nativeDefinition.vcsJetSki()))continue;
            auto found=supportSources.find(handle);
            if(found==supportSources.end()) {
                // Capture the authored spawn while the host has not yet taken it.
                if(runtime.occupiedVehicle==slot||runtime.transitionVehicle==slot)continue;
                found=supportSources.emplace(handle,SupportSource{actor.position,actor.yaw,
                    int32_t(vehicle.nativeDefinition.modelId),false}).first;
            }
            auto& source=found->second;
            if(source.sent||source.model!=int32_t(vehicle.nativeDefinition.modelId)||
                runtime.occupiedVehicle!=slot||runtime.playerVehicleSeat>=0)continue;
            const float safeRadius=std::max(4.0f,vehicle.halfLength*2.0f+1.0f);
            if(std::hypot(actor.position.x-source.position.x,actor.position.y-source.position.y,
                actor.position.z-source.position.z)<safeRadius)continue;
            if(std::hypot(network.remote.x-source.position.x,network.remote.y-source.position.y,
                network.remote.z-source.position.z)<std::max(1.0f,vehicle.halfWidth+.5f))continue;
            bool clear=true;
            for(size_t other=0;other<vehicleActors->size()&&other<runtime.vehicles.size();++other) {
                if(int32_t(other)==slot||!runtime.vehicles[other].collisionEnabled||!runtime.vehicles[other].visible)continue;
                const auto& position=(*vehicleActors)[other].position;
                if(std::hypot(position.x-source.position.x,position.y-source.position.y,position.z-source.position.z)<
                    vehicle.halfLength+runtime.vehicles[other].halfLength+1.0f) {clear=false;break;}
            }
            StorylandNativeBody body;
            body.halfLength=std::max(.2f,vehicle.halfLength);body.halfWidth=std::max(.2f,vehicle.halfWidth);
            body.lower=-.1f;body.height=std::max(.5f,vehicle.bodyHeight);body.yaw=source.heading;body.character=true;
            if(!clear||!storylandNativeBodyClear(*collisionWorld,source.position,body))continue;
            if(++nextSupportIdentity>=0x40000000u)nextSupportIdentity=1;
            StorylandCoopSync::VehicleEvent event;
            event.action=Action::SpawnSupport;event.identity=0xc0000000u|nextSupportIdentity;
            event.life=runtime.coopLife;event.model=source.model;event.position=source.position;
            event.heading=source.heading;
            if(!spawnSupportVehicle(event))continue;
            if(!sync.vehicleEvent(event)) {
                const int32_t created=storylandCoopVehicleSlot(runtime,*vehicleActors,event.identity,event.model);
                if(created>=0&&size_t(created)+1==vehicleActors->size()) {
                    vehicleActors->pop_back();runtime.vehicles[size_t(created)]={};
                }
                supportVehicles.erase(event.identity);continue;
            }
            source.sent=true;
        }
    }
    void publishGarages() {
        if (!vehicleActors || !sync.missionId()) return;
        for (size_t slot = 0; slot < runtime.vehicles.size() && slot < vehicleActors->size(); ++slot) {
            auto& vehicle = runtime.vehicles[slot];
            if (!vehicle.coopIdentity || vehicle.garageOwner != runtime.coopPlayerIndex) continue;
            const int32_t garage = vehicle.visible ? -1 : vehicle.savedGarage;
            const auto previous = sentGarages.find(vehicle.coopIdentity);
            if (previous == sentGarages.end() && garage < 0) { sentGarages[vehicle.coopIdentity] = -1; continue; }
            if (previous != sentGarages.end() && previous->second == garage) continue;
            StorylandCoopSync::VehicleEvent event;
            event.action = StorylandCoopSync::VehicleEvent::Action::Garage;
            event.identity = vehicle.coopIdentity; event.life = runtime.coopLife;
            event.model = int32_t(vehicle.nativeDefinition.modelId); event.garage = garage;
            event.position = (*vehicleActors)[slot].position;
            if (sync.vehicleEvent(event)) sentGarages[vehicle.coopIdentity] = garage;
            else break;
        }
    }
    void resetActorBindings() {
        for (const auto& binding : bindings) {
            const auto found = world().missionCharacters.find(binding.first);
            if (found != world().missionCharacters.end() && found->second.networkControlled) {
                storylandDeleteMissionCharacter(world(), binding.first);
                runtime.missionCombat.erase(binding.first);
            }
            if (actorRemoved) actorRemoved(binding.first);
        }
        bindings.clear(); lastAppliedAt = 0;
    }
    static StorylandNativePoint playerTorso(const StorylandNetworkPlayer& player) {
        return (player.actionFlags&32)?StorylandNativePoint{player.torsoX,player.torsoY,player.torsoZ}:
            StorylandNativePoint{player.x,player.y,player.z+1};
    }
    StorylandMissionEnvironment& world() { return environment; }
    void setPlayer(unsigned index, const StorylandNetworkPlayer& source) {
        StorylandCoopAuthority::Player player;
        player.connected = storylandCoopPlayerInArea(network.connected(),source.area,world().area);
        player.alive = source.health > 0 && !source.dead();
        player.arrested = source.busted(); player.policeIgnore = source.policeIgnore(); player.wanted = source.wanted;
        player.position = {source.x, source.y, source.z}; sync.setPlayer(index, player);
    }
    void applyActors() {
        if (network.isHost() || !sync.sceneReady()) return;
        std::vector<int32_t> removed;
        for (const auto& binding : bindings)
            if (!sync.actors().count(binding.first)) removed.push_back(binding.first);
        for (int32_t handle : removed) {
            storylandDeleteMissionCharacter(world(), handle);
            runtime.missionCombat.erase(handle); bindings.erase(handle);
            if (actorRemoved) actorRemoved(handle);
        }
        const float seconds = float(clock - lastAppliedAt);
        const float blend = float(std::clamp((clock - lastAppliedAt) * 14.0, 0.0, 1.0));
        lastAppliedAt = clock;
        for (const auto& entry : sync.actors()) {
            const auto& state = entry.second;
            const auto previous = bindings.find(entry.first);
            if (previous != bindings.end() && previous->second.generation != state.identity.generation) {
                storylandDeleteMissionCharacter(world(), entry.first); runtime.missionCombat.erase(entry.first);
                if (actorRemoved) actorRemoved(entry.first);
            }
            auto& binding = bindings[entry.first];
            const bool newActor = binding.generation != state.identity.generation;
            if (newActor || binding.sampledAt != state.sampledAt) {
                binding.receivedAt = clock; binding.sampledAt = state.sampledAt;
            }
            binding.generation = state.identity.generation;
            const auto local = world().missionCharacters.find(entry.first);
            const bool changedModel = local != world().missionCharacters.end() &&
                local->second.model != state.identity.model;
            if (newActor || changedModel) binding.severanceObserved = false;
            if (changedModel) {
                storylandDeleteMissionCharacter(world(), entry.first); runtime.missionCombat.erase(entry.first);
                if (actorRemoved) actorRemoved(entry.first);
            }
            auto& character = world().missionCharacters[entry.first];
            character.networkControlled = true; character.model = state.identity.model;
            const float previousX = character.x, previousY = character.y;
            const bool snapped = newActor || std::hypot(character.x-state.position.x,
                character.y-state.position.y,character.z-state.position.z)>25;
            const float weight = snapped ? 1.0f : blend;
            character.x += (state.position.x-character.x)*weight;
            character.y += (state.position.y-character.y)*weight;
            character.z += (state.position.z-character.z)*weight;
            character.heading += std::remainder(state.heading-character.heading,360.0f)*weight; character.health = state.health; character.armour = state.armour;
            character.alive = state.alive; character.visible = state.visible;
            character.deathRecorded = state.deathRecorded;
            character.dismemberedParts = state.health <= 0 ? state.dismemberedParts : 0;
            auto& severance = runtime.missionCombat[entry.first].dismemberment;
            if (state.health > 0 && severance.removedMask) severance = {};
            else {
                const uint8_t added = uint8_t(character.dismemberedParts & ~severance.removedMask);
                StorylandDismemberment::record(severance, added, runtime.elapsed,
                    {character.x, character.y, character.z}, nullptr);
                severance.removedMask = character.dismemberedParts;
                severance.modelId = character.model;
            }
            if (state.health > 0) binding.severanceObserved = false;
            else if (character.dismemberedParts && !binding.severanceObserved) {
                binding.severanceObserved = true;
                if (!newActor && !changedModel && runtime.extendedAndSaFeatures &&
                    character.visible && network.remote.area == world().area)
                    storylandQueueDismembermentScream(runtime,int(runtime.pedestrians.size())+entry.first,
                        {character.x,character.y,character.z},state.lastWeaponDamage);
            }
            character.animationGroup = state.animationGroup; character.animationId = state.animation;
            character.animationLoop = state.animationLoop;
            const uint32_t presentationElapsed = uint32_t(std::clamp(clock-binding.receivedAt,0.0,0.15)*1000.0);
            character.animationStartedAt = world().gameMilliseconds - (state.sampledAt - state.animationStartedAt) - presentationElapsed;
            character.deathStartedAt = world().gameMilliseconds - (state.sampledAt - state.deathStartedAt) - presentationElapsed;
            character.currentWeapon = state.weapon; character.objective = state.objective;
            character.objectiveTarget = state.objectiveTarget; character.objectiveCompleted = state.objectiveCompleted;
            character.lastWeaponDamage = state.lastWeaponDamage;
            character.lastDamageSource = {StorylandMissionEnvironment::DamageSourceKind(state.damageSourceKind),state.damageSourceHandle};
            auto& inventory = character.weapons[state.weapon]; inventory.owned = true; inventory.ammunition = state.ammunition;
            character.walkingToTarget = state.walking; character.movementSpeed = state.movementSpeed;
            character.walkedDistance += (state.walkedDistance-character.walkedDistance)*weight; character.walkSpeed = state.walkSpeed;
            character.movementState = uint8_t(state.movementState);
            character.vehicle = state.vehicle; character.passengerSeat = state.passengerSeat;
            if (actorMovement && std::isfinite(seconds) && seconds > 0) {
                float forward = 0, right = 0;
                if (!snapped && !changedModel && character.alive && character.health > 0 &&
                    character.vehicle < 0 && !character.attached && !character.positionFrozen &&
                    !character.stayInSamePlace && character.movementSpeed > 0) {
                    const float velocityX = (character.x - previousX) / seconds;
                    const float velocityY = (character.y - previousY) / seconds;
                    if (std::isfinite(velocityX) && std::isfinite(velocityY)) {
                        const float facing = (character.heading + 90) * .01745329251994329577f;
                        forward = velocityX * std::cos(facing) + velocityY * std::sin(facing);
                        right = velocityX * std::sin(facing) - velocityY * std::cos(facing);
                    }
                }
                actorMovement(entry.first, forward, right);
            }
            auto& combat = runtime.missionCombat[entry.first];
            combat.shotSerial = state.shotSerial; combat.nativeWeapon = state.weapon;
            combat.magazine = state.magazine; combat.reloading = state.reloading;
            bool knownWeapon = false;
            for (size_t weapon = 0; weapon < runtime.weapons.size(); ++weapon)
                if (runtime.weapons[weapon].nativeId == state.weapon) { combat.weapon = weapon; knownWeapon = true; break; }
            if (!newActor && state.shotSerial != binding.shotSerial && knownWeapon) {
                character.hasShot = true; character.shotAt = world().gameMilliseconds;
                const bool firearm = runtime.weapons[combat.weapon].fireType != 0;
                const auto muzzle = combat.muzzleValid ? combat.muzzle :
                    StorylandNativePoint{character.x,character.y,character.z+1.0f};
                if (runtime.soundEvents.size() < 256) {
                    StorylandPlayTestSoundEvent event(firearm ? StorylandPlayTestSound::WeaponShot : StorylandPlayTestSound::MeleeSwing);
                    event.position = muzzle; event.positioned = true; event.weapon = int(combat.weapon);
                    event.speaker = int(runtime.pedestrians.size()) + entry.first;
                    runtime.soundEvents.push_back(event);
                }
                // Native muzzle/impact particles arrive through the effect stream.
            }
            binding.shotSerial = state.shotSerial;

        }
    }
    StorylandNetworkPlayer localPlayer;
    struct SupportSource { StorylandNativePoint position;float heading=0;int32_t model=-1;bool sent=false; };
    std::map<int32_t,SupportSource> supportSources;
    std::map<uint32_t,uint64_t> supportVehicles;
    std::map<uint32_t,StorylandCoopSync::VehicleEvent> pendingSupport;
    uint64_t supportEpoch=0;
    uint32_t nextSupportIdentity=0;
    uint32_t nextVehicleIdentity = 0;
    uint32_t pendingJack = 0, approvedJack = 0, pendingJackLife = 0;
    int32_t pendingJackSlot = -1, pendingJackModel = -1;
    uint32_t grantedJack = 0, grantedJackLife = 0, takingVehicle = 0;
    double jackDeadline = 0, grantedDeadline = 0;
    std::map<uint32_t,int32_t> sentGarages;
    bool wasDead=false,remoteShotKnown=false,remoteSeveranceObserved=false;
    uint64_t remoteSpeechIdentity=storylandNewCharacterSpeechIdentity();
    uint32_t lastPlayerShot=0,lastExplosionShot=0,remoteShot=0,remoteLife=0,lastRemoteSequence=0;
    float lastPlayerAttack=-1;
    double nextParticles=0,remoteSampleTime=0;
    StorylandPlayTestRuntime& runtime;
    StorylandMissionVm& vm;
    StorylandMissionProgram& program;
    StorylandMultiplayer& network;
    StorylandMissionEnvironment& environment;
    StorylandCoopSync sync;
    struct Binding {
        uint64_t generation = 0;
        uint32_t sampledAt = 0, shotSerial = 0;
        double receivedAt = 0;
        bool severanceObserved = false;
    };
    std::map<int32_t, Binding> bindings;
    uint64_t lastResult = 0, appliedResultEpoch = 0, reportedResultEpoch = 0;
    int32_t cursor = 0;
    double nextPublish = 0, clock = 0, lastAppliedAt = 0;
    bool stoppedByResult = false, restartRequested = false, applyingSkip = false;
    std::string requestedCutsceneSkip;
};
