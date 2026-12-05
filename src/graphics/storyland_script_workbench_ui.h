#pragma once

#include "src/storyland/storyland_script_workbench.h"
#include "imgui.h"
#include <functional>
#include <cstring>

struct StorylandScriptWorkbenchActions {
    std::function<void()> create, open, save, saveAs, stop, validate, exportOutput, editorChanged;
    std::function<void(bool)> run;
    std::string context;
};

inline void storylandCopyScriptEditor(const StorylandScriptWorkbench& workbench, std::vector<char>& buffer) {
    if (workbench.source.size() >= buffer.size()) return;
    std::copy(workbench.source.begin(), workbench.source.end(), buffer.begin());
    buffer[workbench.source.size()] = 0;
}

inline int storylandScriptEditorCallback(ImGuiInputTextCallbackData* data) {
    auto& workbench = *static_cast<StorylandScriptWorkbench*>(data->UserData);
    if (workbench.requestedLine) {
        size_t position = 0, line = 1;
        while (position < size_t(data->BufTextLen) && line < workbench.requestedLine)
            if (data->Buf[position++] == '\n') ++line;
        data->CursorPos = int(position);
        data->SelectionStart = data->SelectionEnd = data->CursorPos;
        workbench.requestedLine = 0;
    }
    workbench.cursor = size_t(data->CursorPos);
    workbench.selectionStart = size_t(data->SelectionStart);
    workbench.selectionEnd = size_t(data->SelectionEnd);
    return 0;
}

inline void storylandInsertScriptExample(StorylandScriptWorkbench& workbench,
    std::vector<char>& buffer, const std::string& text, const StorylandScriptWorkbenchActions& actions) {
    const size_t start = std::min(std::min(workbench.selectionStart, workbench.selectionEnd), workbench.source.size());
    const size_t end = std::min(std::max(workbench.selectionStart, workbench.selectionEnd), workbench.source.size());
    const size_t at = start == end ? std::min(workbench.cursor, workbench.source.size()) : start;
    std::string insertion = text;
    if (at && workbench.source[at - 1] != '\n') insertion.insert(insertion.begin(), '\n');
    if (insertion.empty() || insertion.back() != '\n') insertion.push_back('\n');
    const std::string next = workbench.source.substr(0, at) + insertion + workbench.source.substr(end == start ? at : end);
    if (!workbench.setSource(next)) return;
    workbench.cursor = workbench.selectionStart = workbench.selectionEnd = at + insertion.size();
    workbench.requestedLine = 1 + size_t(std::count(workbench.source.begin(), workbench.source.begin() + at, '\n'));
    storylandCopyScriptEditor(workbench, buffer);
    workbench.diagnostics.clear();
    if (actions.editorChanged) actions.editorChanged();
}

inline void storylandDrawScriptWorkbench(StorylandScriptWorkbench& workbench,
    std::vector<char>& buffer, std::string& output, bool running,
    const StorylandScriptWorkbenchActions& actions) {
    if (ImGui::Button("New")) actions.create();
    ImGui::SameLine(); if (ImGui::Button("Open...")) actions.open();
    ImGui::SameLine(); if (ImGui::Button("Save  Ctrl+S")) actions.save();
    ImGui::SameLine(); if (ImGui::Button("Save As...")) actions.saveAs();
    ImGui::SameLine(); ImGui::BeginDisabled(running);
    if (ImGui::Button("Run script")) actions.run(false);
    ImGui::SameLine();
    ImGui::BeginDisabled(workbench.selectionStart == workbench.selectionEnd);
    if (ImGui::Button("Run selection")) actions.run(true);
    ImGui::EndDisabled(); ImGui::EndDisabled();
    ImGui::SameLine(); ImGui::BeginDisabled(!running);
    if (ImGui::Button("Stop")) actions.stop();
    ImGui::EndDisabled();
    const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    if (focused && ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) {
        if (ImGui::GetIO().KeyShift) actions.saveAs(); else actions.save();
    }
    if (focused && ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Enter) && !running)
        actions.run(!ImGui::GetIO().KeyShift && workbench.selectionStart != workbench.selectionEnd);
    if (focused && ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Period) && running) actions.stop();

    ImGui::SetNextItemWidth(180);
    int mode = int(workbench.language);
    ImGui::BeginDisabled(running);
    if (ImGui::Combo("Language", &mode, "Automatic\0Storyland commands\0Python\0C / C++\0"))
        workbench.language = StorylandScriptLanguage(mode);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::Text("%s%s", workbench.path.empty() ? "Untitled" : workbench.path.c_str(), workbench.dirty() ? " *" : "");
    ImGui::TextWrapped("%s", actions.context.c_str());
    if (!workbench.notice.empty()) ImGui::TextWrapped("%s", workbench.notice.c_str());
    const auto language = storylandDetectScriptLanguage(workbench.source, workbench.language);
    ImGui::TextDisabled("%s | Ctrl+Enter: selection or script | Ctrl+Shift+Enter: whole script | Ctrl+.: stop",
        storylandScriptLanguageName(language));
    if (language == StorylandScriptLanguage::Commands)
        ImGui::TextDisabled("Commands affect the current viewer or Live Test. One call per line.");
    else
        ImGui::TextDisabled("Runs as a standalone local program. Relative files use the saved script's folder.");
    ImGui::Separator();

    const float outputHeight = std::clamp(ImGui::GetContentRegionAvail().y * .30f, 125.0f, 280.0f);
    const float diagnosticHeight = workbench.diagnostics.empty() ? 0 : 76.0f;
    const float editorHeight = std::max(160.0f, ImGui::GetContentRegionAvail().y - outputHeight -
        diagnosticHeight - ImGui::GetFrameHeightWithSpacing() * 2 - 12);
    if (ImGui::BeginTable("##script_workbench", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
        ImGui::TableSetupColumn("Reference", ImGuiTableColumnFlags_WidthFixed, 255);
        ImGui::TableSetupColumn("Editor", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextColumn();
        ImGui::BeginChild("##script_reference", ImVec2(0, editorHeight), ImGuiChildFlags_None);
        if (ImGui::BeginTabBar("##script_reference_tabs")) {
            if (ImGui::BeginTabItem("Reference")) {
                if (language == StorylandScriptLanguage::Python) {
                    ImGui::TextWrapped("Python runs the editor text with this document's folder as its working directory.");
                    if (ImGui::Button("Insert Python example"))
                        storylandInsertScriptExample(workbench, buffer,
                            "from pathlib import Path\nprint('Working folder:', Path.cwd())\nprint('Script:', __file__)\n", actions);
                    ImGui::Separator();
                } else if (language == StorylandScriptLanguage::Cpp) {
                    ImGui::TextWrapped("C++ compiles a standalone C++17 program, then runs it in this document's folder.");
                    if (ImGui::Button("Insert C++ example"))
                        storylandInsertScriptExample(workbench, buffer,
                            "#include <filesystem>\n#include <iostream>\n\nint main() {\n"
                            "    std::cout << \"Working folder: \" << std::filesystem::current_path() << '\\n';\n"
                            "    return 0;\n}\n", actions);
                    ImGui::Separator();
                }
                static ImGuiTextFilter filter;
                filter.Draw("Find command", -1);
                for (const auto& command : storylandScriptCommands()) {
                    if (!filter.PassFilter(command.signature) && !filter.PassFilter(command.description)) continue;
                    ImGui::PushID(command.name);
                    if (ImGui::TreeNode(command.signature)) {
                        ImGui::TextWrapped("%s", command.description);
                        ImGui::TextDisabled(command.requiresLiveTest ? "Requires Live Test" : "Viewer / Live Test");
                        ImGui::BeginDisabled(language != StorylandScriptLanguage::Commands);
                        if (ImGui::Button("Insert")) storylandInsertScriptExample(workbench, buffer, command.example, actions);
                        ImGui::EndDisabled();
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Runs")) {
                if (workbench.runs.empty()) ImGui::TextWrapped("Completed and running scripts appear here. Restore a run to edit its exact source.");
                uint64_t restore = 0;
                for (auto run = workbench.runs.rbegin(); run != workbench.runs.rend(); ++run) {
                    ImGui::PushID(int(run->id));
                    const std::string title = "#" + std::to_string(run->id) + " " + storylandScriptRunStatusName(run->status);
                    if (ImGui::TreeNode(title.c_str())) {
                        ImGui::Text("%s | %.2f s", storylandScriptLanguageName(run->language), run->elapsed);
                        ImGui::TextWrapped("%s", run->document.empty() ? "Untitled" : run->document.c_str());
                        if (run->exitCode >= 0) ImGui::Text("Exit code: %lld", static_cast<long long>(run->exitCode));
                        if (ImGui::Button("Restore source")) restore = run->id;
                        ImGui::SameLine(); if (ImGui::Button("Copy output")) ImGui::SetClipboardText(run->output.c_str());
                        ImGui::TextWrapped("%s", run->output.empty() ? "No captured output yet." : run->output.c_str());
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (restore && workbench.restoreRun(restore)) {
                    storylandCopyScriptEditor(workbench, buffer);
                    if (actions.editorChanged) actions.editorChanged();
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Drafts")) {
                ImGui::TextWrapped("New and Open retain unsaved text here for this session.");
                uint64_t restore = 0;
                for (auto draft = workbench.drafts.rbegin(); draft != workbench.drafts.rend(); ++draft) {
                    ImGui::PushID(int(draft->id));
                    ImGui::TextWrapped("%s", draft->path.empty() ? "Untitled draft" : draft->path.c_str());
                    ImGui::TextDisabled("%zu bytes | %s", draft->source.size(), storylandScriptLanguageName(draft->language));
                    if (ImGui::Button("Restore draft")) restore = draft->id;
                    ImGui::Separator();
                    ImGui::PopID();
                }
                if (restore && workbench.restoreDraft(restore)) {
                    storylandCopyScriptEditor(workbench, buffer);
                    if (actions.editorChanged) actions.editorChanged();
                }
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::EndChild();
        ImGui::TableNextColumn();
        ImGui::BeginDisabled(running || language != StorylandScriptLanguage::Commands);
        if (ImGui::Button("Check commands")) actions.validate();
        ImGui::EndDisabled();
        ImGui::SameLine(); ImGui::Checkbox("Stop on first command error", &workbench.stopOnError);
        if (workbench.requestedLine) ImGui::SetKeyboardFocusHere();
        if (ImGui::InputTextMultiline("##script_source", buffer.data(), buffer.size(),
            ImVec2(-1, editorHeight - ImGui::GetFrameHeightWithSpacing() - ImGui::GetTextLineHeightWithSpacing() - 4),
            ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_CallbackAlways,
            storylandScriptEditorCallback, &workbench)) {
            workbench.setSource(buffer.data());
            workbench.diagnostics.clear();
            if (actions.editorChanged) actions.editorChanged();
        }
        const size_t cursor = std::min(workbench.cursor, workbench.source.size());
        const size_t line = 1 + size_t(std::count(workbench.source.begin(), workbench.source.begin() + cursor, '\n'));
        const size_t lineStart = cursor ? workbench.source.rfind('\n', cursor - 1) : std::string::npos;
        ImGui::TextDisabled("Line %zu, column %zu | %zu bytes | Tab indents", line,
            lineStart == std::string::npos ? cursor + 1 : cursor - lineStart, workbench.source.size());
        ImGui::EndTable();
    }

    ImGui::SeparatorText(storylandScriptRunStatusName(workbench.status));
    if (!workbench.diagnostics.empty()) {
        ImGui::BeginChild("##script_diagnostics", ImVec2(0, diagnosticHeight), ImGuiChildFlags_Borders);
        for (const auto& diagnostic : workbench.diagnostics) {
            const std::string text = "Line " + std::to_string(diagnostic.line) + ": " + diagnostic.message;
            ImGui::PushID(int(diagnostic.line));
            if (ImGui::Selectable(text.c_str())) workbench.requestedLine = diagnostic.line;
            ImGui::PopID();
        }
        ImGui::EndChild();
    }
    if (ImGui::SmallButton("Copy output")) ImGui::SetClipboardText(output.c_str());
    ImGui::SameLine(); if (ImGui::SmallButton("Export output...")) actions.exportOutput();
    ImGui::SameLine(); ImGui::BeginDisabled(running);
    if (ImGui::SmallButton("Clear output")) output.clear();
    ImGui::EndDisabled();
    ImGui::SameLine(); ImGui::Checkbox("Follow output", &workbench.followOutput);
    ImGui::BeginChild("##script_output", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    const bool atBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 2;
    ImGui::TextUnformatted(output.c_str());
    if (workbench.followOutput && (atBottom || running)) ImGui::SetScrollHereY(1);
    ImGui::EndChild();
}
