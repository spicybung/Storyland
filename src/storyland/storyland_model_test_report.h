#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <sstream>
#include "storyland_model_test_words.h"
#include <vector>

#include <imgui.h>

enum class StorylandModelTestSeverity {
    Information,
    Warning,
    Error
};

struct StorylandModelTestIssue {
    StorylandModelTestSeverity severity = StorylandModelTestSeverity::Information;
    std::string location;
    std::string message;
};

struct StorylandModelTestReport {
    bool available = false;
    bool showResults = true;
    bool stale = false;
    bool limited = false;
    bool scrollToTop = false;
    uint32_t errors = 0;
    uint32_t warnings = 0;
    uint32_t omittedIssues = 0;
    size_t byteSize = 0;
    std::string source;
    std::string staleReason;
    std::string fullText;
    std::string modelSummary;
    std::vector<StorylandModelTestIssue> issues;

    void clear() {
        *this = StorylandModelTestReport();
    }

    void markChanged(const std::string& reason) {
        if (!available || stale) return;
        stale = true;
        staleReason = reason;
    }

    const char* status() const {
        if (stale) return "OUT OF DATE";
        if (errors != 0u) return "FAIL";
        if (limited) return "NOT FULLY CHECKED";
        if (warnings != 0u) return "PASS WITH WARNINGS";
        return "PASS";
    }

    std::string technicalText() const {
        if (!stale) return fullText;
        return "OUT OF DATE - Run Test Model again.\r\n\r\n" + fullText;
    }

    std::string displayedText() const {
        std::ostringstream out;
        out << "MODEL TEST | " << status() << "\r\n" << source << "\r\n"
            << byteSize << " bytes | " << errors << " errors | " << warnings << " warnings\r\n\r\n";
        if (stale) out << "The model or textures changed. Run Test Model again. These are the previous results.\r\n\r\n";
        if (limited) out << "Some checks could not be completed.\r\n\r\n";
        out << modelSummary << "\r\nErrors and warnings\r\n";
        if (issues.empty()) out << (errors || warnings ? "No individual messages are available." : "No errors or warnings found.") << "\r\n";
        for (const auto& issue : issues) {
            out << (issue.severity == StorylandModelTestSeverity::Error ? "ERROR: " :
                issue.severity == StorylandModelTestSeverity::Warning ? "WARNING: " : "NOTE: ")
                << storylandPlainModelTestIssue(issue.message, issue.location) << "\r\n";
        }
        if (omittedIssues) out << omittedIssues << " more messages were not listed. The totals include them.\r\n";
        out << "\r\nThis test checks model files, not gameplay.\r\n";
        return out.str();
    }
};

inline ImVec4 storylandModelTestIssueColor(StorylandModelTestSeverity severity) {
    if (severity == StorylandModelTestSeverity::Error) return ImVec4(1.0f, 0.42f, 0.40f, 1.0f);
    if (severity == StorylandModelTestSeverity::Warning) return ImVec4(1.0f, 0.78f, 0.32f, 1.0f);
    return ImVec4(0.56f, 0.77f, 1.0f, 1.0f);
}

inline bool storylandDrawModelTestResults(StorylandModelTestReport& report) {
    if (!report.available) return false;
    if (report.scrollToTop) {
        ImGui::SetScrollY(0.0f);
        report.scrollToTop = false;
    }

    const StorylandModelTestSeverity resultSeverity = report.stale
        ? StorylandModelTestSeverity::Warning
        : report.errors != 0u ? StorylandModelTestSeverity::Error
        : report.limited || report.warnings != 0u ? StorylandModelTestSeverity::Warning
        : StorylandModelTestSeverity::Information;
    ImGui::TextColored(storylandModelTestIssueColor(resultSeverity), "MODEL TEST | %s", report.status());
    ImGui::TextWrapped("%s", report.source.c_str());
    ImGui::TextWrapped("%zu bytes | %u errors | %u warnings",
        report.byteSize, report.errors, report.warnings);
    if (report.stale) {
        ImGui::PushStyleColor(ImGuiCol_Text, storylandModelTestIssueColor(StorylandModelTestSeverity::Warning));
        ImGui::TextWrapped("The model or textures changed. Run Test Model again. These are the previous results.");
        ImGui::PopStyleColor();
    } else if (report.limited) {
        ImGui::TextWrapped("Some checks could not be completed.");
    }

    const bool runAgain = ImGui::Button("Run again##modeltest");
    ImGui::SameLine();
    if (ImGui::Button("Copy report##modeltest")) ImGui::SetClipboardText(report.displayedText().c_str());
    ImGui::Separator();
    ImGui::TextUnformatted(report.modelSummary.c_str());
    ImGui::Separator();
    ImGui::TextUnformatted("Errors and warnings");
    if (report.omittedIssues != 0u) {
        ImGui::PushStyleColor(ImGuiCol_Text, storylandModelTestIssueColor(StorylandModelTestSeverity::Warning));
        ImGui::TextWrapped("%u more messages were not listed. The totals include them.",
            report.omittedIssues);
        ImGui::PopStyleColor();
    }
    if (report.issues.empty()) {
        ImGui::TextWrapped(report.errors != 0u || report.warnings != 0u
            ? "No individual messages are available."
            : "No errors or warnings found.");
    }
    for (const StorylandModelTestIssue& issue : report.issues) {
        const char* severity = issue.severity == StorylandModelTestSeverity::Error ? "ERROR" :
            issue.severity == StorylandModelTestSeverity::Warning ? "WARNING" : "NOTE";
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, storylandModelTestIssueColor(issue.severity));
        ImGui::TextUnformatted(severity);
        ImGui::PopStyleColor();
        const auto message = storylandPlainModelTestIssue(issue.message, issue.location);
        ImGui::TextWrapped("%s", message.c_str());
    }
    ImGui::Separator();
    ImGui::TextWrapped("This test checks model files, not gameplay.");
    if (ImGui::CollapsingHeader("Technical report##modeltest")) {
        if (ImGui::Button("Copy technical report##modeltest"))
            ImGui::SetClipboardText(report.technicalText().c_str());
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(report.technicalText().c_str());
        ImGui::PopTextWrapPos();
    }
    return runAgain;
}
