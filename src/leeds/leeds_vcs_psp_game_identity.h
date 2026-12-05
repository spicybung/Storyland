#pragma once

#include "src/leeds/leeds_psp_savedata_crypto.h"
#include "src/psp/storyland_psp_prx_decrypt.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#if defined(STORYLAND_SAVEDATA_OPENSSL)
#include <openssl/sha.h>
#endif

namespace storyland_vcs_psp_save {

struct VerifiedGameIdentity {
    std::string gameId;
    storyland_psp_savedata_crypto::Block savedataKey{};
};

inline bool executableDigest(const std::vector<uint8_t>& data,
    std::array<uint8_t, 32>& digest, std::string& error) {
#if defined(STORYLAND_SAVEDATA_OPENSSL)
    if (!SHA256(data.data(), data.size(), digest.data())) {
        error = "Unable to fingerprint the PSP game data.";
        return false;
    }
    return true;
#elif defined(STORYLAND_PSP_AV_FFMPEG)
    std::unique_ptr<AVSHA, decltype(&av_free)> context(av_sha_alloc(), av_free);
    if (!context || av_sha_init(context.get(), 256) != 0) {
        error = "Unable to fingerprint the PSP game data.";
        return false;
    }
    if (!data.empty()) av_sha_update(context.get(), data.data(), data.size());
    av_sha_final(context.get(), digest.data());
    return true;
#else
    (void)data; (void)digest;
    error = "PSP savedata support is unavailable in this build.";
    return false;
#endif
}

// This identity describes one independently verified disc executable and its
// matching MAIN.SCM. It contains no title key: that key is read from the
// caller's decrypted, fingerprinted executable only after both files match.
// The caller must decrypt/authenticate a retail PRX before supplying it here.
inline bool readVerifiedGameIdentity(const std::vector<uint8_t>& executable,
    const std::vector<uint8_t>& scm, VerifiedGameIdentity& output, std::string& error) {
    constexpr std::array<uint8_t, 32> executableHash{{
        0xfe,0xe2,0xe8,0x6c,0x7f,0xe4,0x57,0xab,0x6d,0xa4,0x63,0xd9,0xfd,0xc1,0x6f,0x15,
        0x6a,0x09,0x00,0xad,0xcd,0xaa,0x2f,0xd2,0x60,0x20,0x6c,0x11,0x90,0x7c,0x5d,0x65
    }};
    constexpr std::array<uint8_t, 32> scmHash{{
        0xe4,0xd5,0x0c,0xde,0x95,0x16,0xd1,0x0f,0xc0,0x53,0x42,0x5d,0x33,0x25,0xe0,0x46,
        0x22,0xa8,0xfe,0x59,0x37,0xac,0x03,0x77,0x48,0x15,0x5d,0x85,0xbf,0x8d,0x3e,0x06
    }};
    constexpr size_t keyOffset = 0x3ad528;
    constexpr size_t markerOffset = 0x3ad568;
    constexpr size_t gameIdOffset = 0x3ad5bc;
    constexpr char marker[] = "SIMP\0\0\0\0SRPT\0\0\0\0GRGE";
    constexpr char gameId[] = "ULUS10160";
    if (executable.size() != 4611996 || executable.size() < gameIdOffset + sizeof(gameId) ||
        std::memcmp(executable.data(), "\x7f" "ELF", 4) != 0) {
        error = "The PSP executable is not the verified VCS US release.";
        return false;
    }
    if (scm.size() != 1839093) {
        error = "MAIN.SCM does not match this verified VCS PSP executable.";
        return false;
    }
    std::array<uint8_t, 32> actual{};
    if (!executableDigest(executable, actual, error)) return false;
    if (actual != executableHash) {
        error = "This VCS PSP executable revision is not supported for savedata.";
        return false;
    }
    if (!executableDigest(scm, actual, error)) return false;
    if (actual != scmHash) {
        error = "MAIN.SCM does not match this verified VCS PSP executable.";
        return false;
    }
    if (std::memcmp(executable.data() + markerOffset, marker, sizeof(marker) - 1) != 0 ||
        std::memcmp(executable.data() + gameIdOffset, gameId, sizeof(gameId)) != 0) {
        error = "The verified VCS PSP savedata table is missing.";
        return false;
    }
    VerifiedGameIdentity staged;
    staged.gameId = gameId;
    std::copy_n(executable.begin() + keyOffset, staged.savedataKey.size(), staged.savedataKey.begin());
    if (std::all_of(staged.savedataKey.begin(), staged.savedataKey.end(),
        [](uint8_t value) { return value == 0; })) {
        error = "The PSP executable does not contain its savedata key.";
        return false;
    }
    output = std::move(staged);
    error.clear();
    return true;
}

inline bool readVerifiedGameIdentityFromEboot(const std::vector<uint8_t>& eboot,
    const std::vector<uint8_t>& scm, VerifiedGameIdentity& output, std::string& error) {
    if (eboot.empty() || eboot.size() > 32u * 1024u * 1024u) {
        error = "The PSP executable is empty or too large.";
        return false;
    }
    const bool encrypted = eboot.size() >= 4 && eboot[0] == '~' &&
        ((eboot[1] == 'P' && eboot[2] == 'S' && eboot[3] == 'P') ||
         (eboot[1] == 'S' && eboot[2] == 'C' && eboot[3] == 'E'));
    if (!encrypted) return readVerifiedGameIdentity(eboot, scm, output, error);
    std::vector<uint8_t> executable;
    if (!storylandPspDecryptPrxType1(eboot, executable, error)) return false;
    return readVerifiedGameIdentity(executable, scm, output, error);
}

}
