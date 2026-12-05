#pragma once

#include "src/leeds/leeds_psp_save.h"
#include "src/leeds/leeds_psp_savedata_crypto.h"
#include "src/leeds/leeds_vcs_psp_save.h"
#include "src/leeds/leeds_vcs_psp_game_identity.h"

#include <array>
#include <cstdint>
#include <exception>
#include <string>
#include <utility>
#include <vector>

namespace storyland_vcs_psp_save {

struct AuthenticatedProgress {
    storyland_psp_save::Metadata metadata;
    Payload payload;
    ScriptProgress script;
    PlayerProgress player;
    MissionStatistics missions;
    WeaponSnapshot weapons;
    int32_t currentRadioChannel = 0;
    SimpleProgress simple;
};

// Decryption does not by itself translate the rest of the game's save state.
// A caller that intends to restore a game must derive gameId from the loaded
// game and separately establish that scm belongs to that same release. Matching
// script sizes are not sufficient evidence that two regional scripts agree.
inline bool readEncryptedProgress(const std::vector<uint8_t>& paramSfo,
    const std::vector<uint8_t>& dataBin, const std::string& gameId,
    const storyland_psp_savedata_crypto::Block* key, const std::vector<uint8_t>& scm,
    AuthenticatedProgress& output, std::string& error) {
    try {
        if (gameId.size() != 9) {
            error = "The loaded game's PSP disc ID is missing or invalid.";
            return false;
        }
        unsigned mode = 0;
        if (!storyland_psp_savedata_crypto::verifyMetadata(paramSfo, mode, error)) return false;
        auto metadata = storyland_psp_save::decode(paramSfo);
        if (metadata.directory.size() < gameId.size() ||
            metadata.directory.compare(0, gameId.size(), gameId) != 0) {
            error = "This PSP save belongs to a different game or region.";
            return false;
        }
        if (!metadata.protectedData || !metadata.dataFileListed) {
            error = "PSP savedata does not contain an authenticated DATA.BIN entry.";
            return false;
        }
        std::vector<uint8_t> plaintext;
        if (!storyland_psp_savedata_crypto::decrypt(mode, key, dataBin,
            metadata.dataFileHash, plaintext, error)) return false;
        auto payload = decodePayload(std::move(plaintext));
        auto script = readScriptProgress(payload, scm);
        auto player = readPlayerProgress(payload);
        auto missions = readMissionStatistics(payload);
        auto weapons = readWeaponSnapshot(script, scm);
        const auto currentRadio = readCurrentRadioChannel(payload);
        auto simple = readSimpleProgress(payload);
        AuthenticatedProgress staged;
        staged.metadata = std::move(metadata);
        staged.payload = std::move(payload);
        staged.script = std::move(script);
        staged.player = player;
        staged.missions = std::move(missions);
        staged.weapons = std::move(weapons);
        staged.currentRadioChannel = currentRadio;
        staged.simple = simple;
        output = std::move(staged);
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

inline bool readVerifiedEncryptedProgress(const std::vector<uint8_t>& paramSfo,
    const std::vector<uint8_t>& dataBin, const std::vector<uint8_t>& eboot,
    const std::vector<uint8_t>& scm, AuthenticatedProgress& output, std::string& error) {
    VerifiedGameIdentity identity;
    if (!readVerifiedGameIdentityFromEboot(eboot, scm, identity, error)) return false;
    return readEncryptedProgress(paramSfo, dataBin, identity.gameId,
        &identity.savedataKey, scm, output, error);
}

}
