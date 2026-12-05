#include "src/platform/linux/storyland_linux_audio.h"
#include "src/platform/linux/storyland_linux_session.h"

#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

#ifndef STORIES_GAME_VCS
#error Select the game for this executable.
#endif

int main(int argc, char** argv) {
    if (argc < 2 || argc > 4 || std::string(argv[1]) == "--help") {
        std::cout << "Usage: " << argv[0] << " GAME_PATH [--test] [FRAMES]\n"
                  << "Run the game simulation without the editor or a display.\n"
                  << "FRAMES defaults to 300 at 30 frames per second.\n";
        return argc > 1 && std::string(argv[1]) == "--help" ? 0 : 2;
    }
    bool test = false;
    uint64_t frames = 300;
    bool framesSet = false;
    try {
        for (int index = 2; index < argc; ++index) {
            const std::string argument(argv[index]);
            if (argument == "--test" && !test) {
                test = true;
            } else if (!framesSet && !argument.empty() && argument.find_first_not_of("0123456789") == std::string::npos) {
                frames = std::stoull(argument);
                framesSet = true;
            } else {
                std::cerr << "Invalid argument: " << argument << '\n';
                return 2;
            }
        }
        auto session = std::make_unique<StorylandLinuxSession>();
        StorylandLinuxAudio audio;
        audio.setEnabled(false);
        std::string error;
        if (!session->loadGame(std::filesystem::u8path(argv[1]), error)) {
            std::cerr << "Could not load game: " << error << '\n';
            return 1;
        }
        if (session->vcs() != bool(STORIES_GAME_VCS)) {
            std::cerr << "The selected files belong to a different game.\n";
            return 1;
        }
        session->cutsceneElapsedMilliseconds = [&](uint32_t elapsed) {
            audio.synchronize(*session);
            return audio.advance(elapsed, session->paused || session->runtime.paused || session->runtime.pauseMenu);
        };
        session->currentRadioChannel = [&]() { return audio.currentRadioChannel(session->vcs()); };
        session->musicStreamPlaying = [&](int32_t stream) { return audio.musicStreamIsPlaying(stream); };
        session->musicStreamPositionMilliseconds = [&]() { return audio.scriptMusicPositionMilliseconds(); };
        session->playMissionTune = [&](int32_t stream, bool looping, std::string& reason) {
            return audio.playMissionTune(*session, stream, looping, reason);
        };
        session->stopMissionTune = [&]() { audio.stopMissionTune(); };
        if (!(test ? session->startTest(error) : session->startGame(error))) {
            std::cerr << "Could not start game: " << error << '\n';
            return 1;
        }
        for (uint64_t frame = 0; frame < frames; ++frame) {
            audio.synchronize(*session);
            audio.advanceSilently(1.0f / 30.0f);
            session->tick(1.0f / 30.0f);
            if (!session->active()) {
                std::cerr << "Game stopped on frame " << frame << ": " << session->status() << '\n';
                return 1;
            }
            if (!test && !session->program.active()) {
                std::cerr << "Mission script stopped on frame " << frame
                          << ": " << session->program.status() << '\n';
                return 1;
            }
            if (!test && !session->program.threadErrors().empty()) {
                for (const auto& message : session->program.threadErrors()) std::cerr << message << '\n';
                return 1;
            }
        }
        std::cout << (STORIES_GAME_VCS ? "Vice City Stories" : "Liberty City Stories")
                  << " ran for " << frames << " frames.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
