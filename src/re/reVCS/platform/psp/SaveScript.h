#pragma once

#include "src/leeds/leeds_vcs_psp_save_import.h"
#include "src/storyland/storyland_save.h"
#include "src/storyland/storyland_scm.h"

#include <exception>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace storyland_vcs_psp_save {

// The retail PSP load path creates a fresh MAIN thread after restoring only
// the globals named in MAIN.SCM's persistent-variable table.
inline bool prepareNativeScript(const AuthenticatedProgress& saved,
    const StorylandScmFile& script, storyland_save::State& state,
    std::string& error) {
    try {
        if (!script.header().valid || script.header().dialect != StorylandScmDialect::Vcs ||
            script.missions().empty()) {
            error = "A valid VCS PSP MAIN.SCM is required.";
            return false;
        }
        const auto checked = readScriptProgress(saved.payload, script.rawBytes());
        if (checked.variableBytes != saved.script.variableBytes ||
            checked.mainSize != saved.script.mainSize ||
            checked.largestMissionSize != saved.script.largestMissionSize ||
            checked.persistentGlobals != saved.script.persistentGlobals) {
            error = "The staged PSP script progress does not match the saved data.";
            return false;
        }
        std::vector<uint32_t> offsets;
        offsets.reserve(script.missions().size());
        for (const auto& mission : script.missions()) offsets.push_back(mission.binaryOffset);
        auto environment = std::make_unique<StorylandMissionEnvironment>(state.environment);
        auto program = std::make_unique<StorylandMissionProgram>();
        auto mission = std::make_unique<StorylandMissionVm>();
        if (!program->start(script.rawBytes(), script.header().mainScriptOffset, offsets,
            *mission, *environment, true, StorylandVcsOpcodePlatform::Psp)) {
            error = program->status();
            return false;
        }
        if (!program->seedPersistentGlobals(checked.persistentGlobals, *mission)) {
            error = "The PSP persistent globals do not fit the native script state.";
            return false;
        }
        if (!program->restoreBindings(*mission, state.environment)) {
            error = "The PSP script state could not be bound to the native environment.";
            return false;
        }
        mission->environment = &state.environment;
        state.environment.scriptTerminationRequests.clear();
        state.program = std::move(*program);
        state.mission = std::move(*mission);
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

}
