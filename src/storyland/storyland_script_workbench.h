#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

enum class StorylandScriptLanguage { Automatic, Commands, Python, Cpp };
enum class StorylandScriptRunStatus { Ready, Running, Succeeded, Failed, Stopped, TimedOut };

inline const char* storylandScriptLanguageName(StorylandScriptLanguage language) {
    switch (language) {
    case StorylandScriptLanguage::Automatic: return "Automatic";
    case StorylandScriptLanguage::Commands: return "Storyland commands";
    case StorylandScriptLanguage::Python: return "Python";
    case StorylandScriptLanguage::Cpp: return "C / C++";
    }
    return "Automatic";
}

inline const char* storylandScriptRunStatusName(StorylandScriptRunStatus status) {
    switch (status) {
    case StorylandScriptRunStatus::Ready: return "Ready";
    case StorylandScriptRunStatus::Running: return "Running";
    case StorylandScriptRunStatus::Succeeded: return "Completed";
    case StorylandScriptRunStatus::Failed: return "Failed";
    case StorylandScriptRunStatus::Stopped: return "Stopped";
    case StorylandScriptRunStatus::TimedOut: return "Time limit reached";
    }
    return "Ready";
}

inline std::string storylandTrimScriptText(std::string_view text) {
    const size_t begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string_view::npos) return {};
    return std::string(text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1));
}

inline bool storylandScriptComment(std::string_view text) {
    const auto line = storylandTrimScriptText(text);
    return line.empty() || line.front() == '#' || line.rfind("//", 0) == 0;
}

inline StorylandScriptLanguage storylandDetectScriptLanguage(std::string_view source,
    StorylandScriptLanguage requested) {
    if (requested != StorylandScriptLanguage::Automatic) return requested;
    bool commands = true, any = false;
    for (size_t start = 0; start < source.size();) {
        const size_t end = source.find('\n', start);
        const auto line = storylandTrimScriptText(source.substr(start,
            end == std::string_view::npos ? source.size() - start : end - start));
        if (line.rfind("#include", 0) == 0 || line.rfind("int main(", 0) == 0 ||
            line.rfind("int main (", 0) == 0) return StorylandScriptLanguage::Cpp;
        if (!storylandScriptComment(line)) {
            any = true;
            commands = commands && line.rfind("storyland.", 0) == 0;
        }
        if (end == std::string_view::npos) break;
        start = end + 1;
    }
    return any && commands ? StorylandScriptLanguage::Commands : StorylandScriptLanguage::Python;
}

struct StorylandScriptCommandInfo {
    const char* name;
    const char* signature;
    const char* example;
    const char* description;
    unsigned arguments;
    bool requiresLiveTest;
};

inline const std::vector<StorylandScriptCommandInfo>& storylandScriptCommands() {
    static const std::vector<StorylandScriptCommandInfo> commands{
        {"storyland.help", "storyland.help()", "storyland.help()", "List available Storyland commands.", 0, false},
        {"storyland.context", "storyland.context()", "storyland.context()", "Inspect the current viewer or Live Test and player state.", 0, false},
        {"storyland.play", "storyland.play()", "storyland.play()", "Start Live Test using the loaded game data.", 0, false},
        {"storyland.stop", "storyland.stop()", "storyland.stop()", "Stop Live Test and return to the viewer.", 0, false},
        {"storyland.reset", "storyland.reset()", "storyland.reset()", "Reset the viewer camera.", 0, false},
        {"storyland.zoom", "storyland.zoom(scale)", "storyland.zoom(1.25)", "Zoom the viewer using a positive scale.", 1, false},
        {"storyland.pan", "storyland.pan(x, y)", "storyland.pan(0.5, 0)", "Move the viewer camera horizontally and vertically.", 2, false},
        {"storyland.rotate", "storyland.rotate(degrees, x, y, z)", "storyland.rotate(15, 0, 0, 1)", "Rotate the viewer around an axis.", 4, false},
        {"storyland.grid", "storyland.grid(enabled)", "storyland.grid(True)", "Show or hide the viewer grid.", 1, false},
        {"storyland.open", "storyland.open(\"path\")", "storyland.open(\"model.mdl\")", "Open a resource; relative paths use the script's folder.", 1, false},
        {"storyland.player.health", "storyland.player.health(value)", "storyland.player.health(100)", "Set player health from 0 to 100.", 1, true},
        {"storyland.player.armour", "storyland.player.armour(value)", "storyland.player.armour(50)", "Set player armour from 0 to 100.", 1, true},
        {"storyland.player.damage", "storyland.player.damage(value)", "storyland.player.damage(10)", "Apply damage through the runtime damage path.", 1, true},
        {"storyland.player.money", "storyland.player.money(value)", "storyland.player.money(500)", "Set player money to an integer value.", 1, true},
        {"storyland.player.wanted", "storyland.player.wanted(stars)", "storyland.player.wanted(0)", "Set wanted level from 0 to 6.", 1, true},
        {"storyland.player.position", "storyland.player.position(x, y, z)", "storyland.player.position(0, 0, 10)", "Move the player to world coordinates.", 3, true},
        {"storyland.player.teleport", "storyland.player.teleport(x, y, z)", "storyland.player.teleport(0, 0, 10)", "Alias for player.position.", 3, true},
        {"storyland.player.heading", "storyland.player.heading(degrees)", "storyland.player.heading(90)", "Set player heading in degrees.", 1, true},
        {"storyland.time", "storyland.time(hour)", "storyland.time(18.5)", "Set the game clock, from 0 up to 24 hours.", 1, true},
        {"storyland.time_scale", "storyland.time_scale(minutesPerSecond)", "storyland.time_scale(1)", "Set game-clock speed from 0 to 1440 minutes per second.", 1, true},
        {"storyland.weather", "storyland.weather(index)", "storyland.weather(0)", "Select native weather index 0 to 7.", 1, true},
        {"storyland.pause", "storyland.pause(enabled)", "storyland.pause(True)", "Pause or resume the Live Test simulation.", 1, true},
        {"storyland.hud", "storyland.hud(enabled)", "storyland.hud(True)", "Show or hide the Live Test HUD.", 1, true},
        {"storyland.sounds", "storyland.sounds(enabled)", "storyland.sounds(True)", "Enable or disable Live Test sounds.", 1, true},
        {"storyland.ped.health", "storyland.ped.health(index, value)", "storyland.ped.health(0, 100)", "Set an existing ambient pedestrian slot's health, from 0 to 100.", 2, true},
        {"storyland.vehicle.health", "storyland.vehicle.health(index, value)", "storyland.vehicle.health(0, 1000)", "Set an existing vehicle slot's health, from 0 to 1000.", 2, true},
        {"storyland.camera.refocus", "storyland.camera.refocus()", "storyland.camera.refocus()", "Refocus the game camera behind the player.", 0, true}
    };
    return commands;
}

struct StorylandScriptDiagnostic {
    size_t line = 1;
    std::string message;
};

struct StorylandScriptInvocation {
    const StorylandScriptCommandInfo* command = nullptr;
    std::vector<std::string> arguments;
};

inline bool storylandParseScriptCommand(std::string_view source, StorylandScriptInvocation& invocation,
    std::string& error) {
    invocation = {};
    std::string line = storylandTrimScriptText(source);
    if (!line.empty() && line.back() == ';') line = storylandTrimScriptText(std::string_view(line).substr(0, line.size() - 1));
    const size_t opening = line.find('(');
    if (opening == std::string::npos || line.empty() || line.back() != ')') {
        error = "Expected one complete storyland.command(...) call per line.";
        return false;
    }
    const auto name = storylandTrimScriptText(std::string_view(line).substr(0, opening));
    for (const auto& command : storylandScriptCommands())
        if (name == command.name) { invocation.command = &command; break; }
    if (!invocation.command) { error = "Unknown command: " + name; return false; }
    const std::string_view text(line.data() + opening + 1, line.size() - opening - 2);
    char quote = 0;
    bool escaped = false;
    size_t start = 0;
    for (size_t index = 0; index < text.size(); ++index) {
        const char character = text[index];
        if (escaped) { escaped = false; continue; }
        if (quote) {
            if (character == '\\') escaped = true;
            else if (character == quote) quote = 0;
        } else if (character == '\'' || character == '"') quote = character;
        else if (character == '(' || character == ')' || character == ';') {
            error = "Nested expressions and multiple calls on one line are not supported.";
            return false;
        } else if (character == ',') {
            invocation.arguments.push_back(storylandTrimScriptText(text.substr(start, index - start)));
            start = index + 1;
        }
    }
    if (quote) { error = "Unclosed quoted argument."; return false; }
    if (!storylandTrimScriptText(text).empty() || start)
        invocation.arguments.push_back(storylandTrimScriptText(text.substr(start)));
    if (invocation.arguments.size() != invocation.command->arguments) {
        error = "Expected " + std::string(invocation.command->signature) + ".";
        return false;
    }
    for (const auto& argument : invocation.arguments) {
        if (name == "storyland.open") {
            if (argument.size() < 3 || (argument.front() != '\'' && argument.front() != '"') ||
                argument.back() != argument.front()) {
                error = "open() requires a nonempty quoted path.";
                return false;
            }
        } else if (argument != "True" && argument != "False" && argument != "true" && argument != "false") {
            char* end = nullptr;
            const double value = std::strtod(argument.c_str(), &end);
            if (end == argument.c_str() || *end || !std::isfinite(value)) {
                error = "Expected finite numeric or boolean arguments.";
                return false;
            }
        }
    }
    error.clear();
    return true;
}

inline std::vector<StorylandScriptDiagnostic> storylandCheckScriptCommands(std::string_view source,
    bool liveTest, size_t firstLine = 1) {
    std::vector<StorylandScriptDiagnostic> diagnostics;
    size_t lineNumber = firstLine;
    for (size_t start = 0; start < source.size(); ++lineNumber) {
        const size_t end = source.find('\n', start);
        const auto line = source.substr(start, end == std::string_view::npos ? source.size() - start : end - start);
        if (!storylandScriptComment(line)) {
            StorylandScriptInvocation invocation;
            std::string error;
            if (!storylandParseScriptCommand(line, invocation, error)) diagnostics.push_back({lineNumber, error});
            else {
                if (invocation.command->requiresLiveTest && !liveTest)
                    diagnostics.push_back({lineNumber, "Start Live Test first, or place storyland.play() before this command."});
                const std::string_view name = invocation.command->name;
                if (name == "storyland.play") liveTest = true;
                if (name == "storyland.stop" || name == "storyland.open") liveTest = false;
            }
        }
        if (end == std::string_view::npos) break;
        start = end + 1;
        if (diagnostics.size() >= 64) {
            diagnostics.push_back({lineNumber, "Further errors omitted. Correct these errors and check again."});
            break;
        }
    }
    return diagnostics;
}

struct StorylandScriptLineResult {
    bool succeeded = true;
    std::string output;
};

struct StorylandScriptCommandBatch {
    struct Line { size_t number; std::string source; };
    std::vector<Line> lines;
    size_t cursor = 0, executed = 0, errors = 0;
    bool active = false, stopOnError = true;
    StorylandScriptRunStatus status = StorylandScriptRunStatus::Ready;
    std::string output;

    bool begin(std::string_view source, size_t firstLine, bool stopOnFirstError) {
        *this = {};
        stopOnError = stopOnFirstError;
        size_t lineNumber = firstLine;
        for (size_t start = 0; start < source.size(); ++lineNumber) {
            const size_t end = source.find('\n', start);
            auto line = storylandTrimScriptText(source.substr(start,
                end == std::string_view::npos ? source.size() - start : end - start));
            if (!storylandScriptComment(line)) {
                if (lines.size() == 4096) {
                    status = StorylandScriptRunStatus::Failed;
                    output = "A single run supports at most 4096 Storyland commands. Run a smaller selection.\n";
                    return false;
                }
                lines.push_back({lineNumber, std::move(line)});
            }
            if (end == std::string_view::npos) break;
            start = end + 1;
        }
        active = true;
        status = StorylandScriptRunStatus::Running;
        return true;
    }

    template<class Execute>
    bool advance(Execute execute, bool cancelled, size_t budget = 8) {
        if (!active) return true;
        if (cancelled) {
            status = StorylandScriptRunStatus::Stopped;
            output += "Stopped before the next command. Completed commands remain applied.\n";
            active = false;
            return true;
        }
        for (size_t count = 0; cursor < lines.size() && count < budget; ++count) {
            const auto& line = lines[cursor++];
            const auto result = execute(line.source, line.number);
            if (result.succeeded) ++executed; else ++errors;
            if (output.size() < 4 * 1024 * 1024) {
                const std::string entry = "Line " + std::to_string(line.number) + ": " + result.output + "\n";
                output.append(entry, 0, std::min(entry.size(), size_t(4 * 1024 * 1024) - output.size()));
            }
            if (!result.succeeded && stopOnError) {
                status = StorylandScriptRunStatus::Failed;
                active = false;
                break;
            }
        }
        if (cursor == lines.size()) {
            status = errors ? StorylandScriptRunStatus::Failed : StorylandScriptRunStatus::Succeeded;
            active = false;
        }
        if (!active) output += "\nCompleted " + std::to_string(executed) + " command(s), " +
            std::to_string(errors) + " error(s).\n";
        return !active;
    }
};

struct StorylandScriptRunRecord {
    uint64_t id = 0;
    StorylandScriptLanguage language = StorylandScriptLanguage::Commands;
    StorylandScriptRunStatus status = StorylandScriptRunStatus::Ready;
    std::string source, document, output;
    size_t firstLine = 1;
    double started = 0, elapsed = 0;
    int64_t exitCode = -1;
};

struct StorylandScriptDraft {
    uint64_t id = 0;
    std::string source, savedSource, path;
    StorylandScriptLanguage language = StorylandScriptLanguage::Commands;
};

struct StorylandScriptWorkbench {
    static constexpr size_t MaximumSourceBytes = 1024 * 1024 - 1;
    static constexpr size_t MaximumHistoryBytes = 8 * 1024 * 1024;
    static constexpr size_t MaximumRunOutputBytes = 128 * 1024;
    std::string source, savedSource, path, notice;
    StorylandScriptLanguage language = StorylandScriptLanguage::Commands;
    StorylandScriptRunStatus status = StorylandScriptRunStatus::Ready;
    std::vector<StorylandScriptRunRecord> runs;
    std::vector<StorylandScriptDraft> drafts;
    std::vector<StorylandScriptDiagnostic> diagnostics;
    uint64_t nextIdentity = 1, activeRun = 0;
    size_t selectionStart = 0, selectionEnd = 0, cursor = 0, requestedLine = 0;
    bool followOutput = true, stopOnError = true;

    bool dirty() const { return source != savedSource; }
    bool running() const { return status == StorylandScriptRunStatus::Running; }

    void trimRuns() {
        size_t bytes = 0;
        for (const auto& run : runs) bytes += run.source.size() + run.output.size();
        while (runs.size() > 1 && (runs.size() > 24 || bytes > MaximumHistoryBytes)) {
            bytes -= runs.front().source.size() + runs.front().output.size();
            runs.erase(runs.begin());
        }
    }

    bool setSource(std::string text) {
        if (text.size() > MaximumSourceBytes || text.find('\0') != std::string::npos) return false;
        source = std::move(text);
        selectionStart = std::min(selectionStart, source.size());
        selectionEnd = std::min(selectionEnd, source.size());
        cursor = std::min(cursor, source.size());
        return true;
    }

    void retainDraft() {
        if (!dirty()) return;
        if (!drafts.empty() && drafts.back().source == source && drafts.back().path == path) return;
        drafts.push_back({nextIdentity++, source, savedSource, path, language});
        size_t bytes = 0;
        for (const auto& draft : drafts) bytes += draft.source.size() + draft.savedSource.size();
        while (drafts.size() > 1 && (drafts.size() > 12 || bytes > MaximumHistoryBytes)) {
            bytes -= drafts.front().source.size() + drafts.front().savedSource.size();
            drafts.erase(drafts.begin());
        }
    }

    bool openDocument(std::string text, std::string filename, StorylandScriptLanguage mode, bool saved) {
        if (text.size() > MaximumSourceBytes || text.find('\0') != std::string::npos) return false;
        retainDraft();
        source = std::move(text);
        path = std::move(filename);
        savedSource = saved ? source : std::string{};
        language = mode;
        selectionStart = selectionEnd = cursor = 0;
        requestedLine = 1;
        notice.clear();
        diagnostics.clear();
        return true;
    }

    void markSaved(std::string filename) { path = std::move(filename); savedSource = source; }

    bool restoreDraft(uint64_t id) {
        const auto found = std::find_if(drafts.begin(), drafts.end(), [id](const auto& draft) { return draft.id == id; });
        if (found == drafts.end()) return false;
        const auto restored = *found;
        drafts.erase(found);
        if (!openDocument(restored.source, restored.path, restored.language, false)) return false;
        savedSource = restored.savedSource;
        return true;
    }

    bool restoreRun(uint64_t id) {
        const auto found = std::find_if(runs.begin(), runs.end(), [id](const auto& run) { return run.id == id; });
        return found != runs.end() && openDocument(found->source, {}, found->language, false);
    }

    std::string selectedSource(size_t& firstLine) const {
        const size_t start = std::min(std::min(selectionStart, selectionEnd), source.size());
        const size_t end = std::min(std::max(selectionStart, selectionEnd), source.size());
        firstLine = 1 + size_t(std::count(source.begin(), source.begin() + start, '\n'));
        return source.substr(start, end - start);
    }

    uint64_t beginRun(const std::string& text, size_t firstLine, double now) {
        if (running() || storylandTrimScriptText(text).empty() || text.size() > MaximumSourceBytes ||
            text.find('\0') != std::string::npos || !std::isfinite(now)) return 0;
        StorylandScriptRunRecord record;
        record.id = nextIdentity++;
        record.language = storylandDetectScriptLanguage(text, language);
        record.status = StorylandScriptRunStatus::Running;
        record.source = text;
        record.document = path;
        record.firstLine = firstLine;
        record.started = now;
        activeRun = record.id;
        runs.push_back(std::move(record));
        status = StorylandScriptRunStatus::Running;
        diagnostics.clear();
        trimRuns();
        return activeRun;
    }

    bool finishRun(uint64_t id, StorylandScriptRunStatus result, int64_t exitCode,
        std::string_view output, double now) {
        if (id != activeRun || !running() || result == StorylandScriptRunStatus::Running ||
            result == StorylandScriptRunStatus::Ready || !std::isfinite(now)) return false;
        const auto found = std::find_if(runs.begin(), runs.end(), [id](const auto& run) { return run.id == id; });
        if (found == runs.end()) return false;
        found->status = status = result;
        found->exitCode = exitCode;
        found->elapsed = std::max(0.0, now - found->started);
        found->output.assign(output.substr(0, MaximumRunOutputBytes));
        if (output.size() > MaximumRunOutputBytes) found->output += "\n[History preview truncated; the current Output pane retains the full captured output.]";
        activeRun = 0;
        trimRuns();
        return true;
    }
};
