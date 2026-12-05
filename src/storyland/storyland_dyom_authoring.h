#pragma once

#include "src/storyland/storyland_dyom.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

enum class StorylandDyomEditorPage { Overview, Mission, Player, Entities, Objectives, Voices, Checks };

struct StorylandDyomIssueLocation {
    StorylandDyomEditorPage page = StorylandDyomEditorPage::Mission;
    int index = -1;
};

inline StorylandDyomIssueLocation storylandDyomIssueLocation(const std::string& field) {
    for (const auto& entry : {std::pair<const char*, StorylandDyomEditorPage>{"entities[", StorylandDyomEditorPage::Entities},
        {"objectives[", StorylandDyomEditorPage::Objectives}}) {
        const std::string prefix = entry.first;
        if (field.compare(0, prefix.size(), prefix) != 0) continue;
        const auto close = field.find(']', prefix.size());
        if (close == std::string::npos) return {entry.second, -1};
        unsigned index = 0;
        const auto result = std::from_chars(field.data() + prefix.size(), field.data() + close, index);
        return {entry.second, result.ec == std::errc{} && result.ptr == field.data() + close && index <= INT32_MAX ?
            int(index) : -1};
    }
    if (field == "entities") return {StorylandDyomEditorPage::Entities, -1};
    if (field == "objectives") return {StorylandDyomEditorPage::Objectives, -1};
    if (field.compare(0, 7, "player.") == 0) return {StorylandDyomEditorPage::Player, -1};
    return {};
}

inline std::string storylandDyomNextEntityId(const StorylandDyomProject& project,
    const std::string& prefix = "entity") {
    for (size_t index = 1;; ++index) {
        const auto id = prefix + std::to_string(index);
        if (std::none_of(project.entities.begin(), project.entities.end(),
            [&](const auto& entity) { return entity.id == id; })) return id;
    }
}

inline std::string storylandDyomNextObjectiveId(const StorylandDyomProject& project) {
    for (size_t index = 1;; ++index) {
        const auto id = "objective" + std::to_string(index);
        if (std::none_of(project.objectives.begin(), project.objectives.end(),
            [&](const auto& objective) { return objective.id == id; })) return id;
    }
}

inline bool storylandDyomRenameEntity(StorylandDyomProject& project, size_t index,
    const std::string& id, std::string& error) {
    error.clear();
    if (index >= project.entities.size()) {
        error = "Select a placed item to rename its ID.";
        return false;
    }
    if (id.empty() || id.size() > 48 || !std::all_of(id.begin(), id.end(), [](unsigned char letter) {
        return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
            (letter >= '0' && letter <= '9') || letter == '_' || letter == '-';
    })) {
        error = "Use 1 to 48 characters: A-Z, a-z, 0-9, underscores or hyphens.";
        return false;
    }
    for (size_t other = 0; other < project.entities.size(); ++other) {
        if (other != index && project.entities[other].id == id) {
            error = "Another placed item already uses this ID. Choose a unique ID.";
            return false;
        }
    }
    const auto previous = project.entities[index].id;
    project.entities[index].id = id;
    for (auto& objective : project.objectives)
        if (objective.target == previous) objective.target = id;
    return true;
}

inline bool storylandDyomMoveObjective(StorylandDyomProject& project, size_t from, size_t to) {
    if (from >= project.objectives.size() || to >= project.objectives.size() || from == to) return false;
    auto first = project.objectives.begin();
    if (from < to) std::rotate(first + from, first + from + 1, first + to + 1);
    else std::rotate(first + to, first + from, first + from + 1);
    return true;
}

inline bool storylandDyomAddObjectiveForEntity(StorylandDyomProject& project, size_t entityIndex,
    StorylandDyomObjectiveKind kind, std::string& error) {
    error.clear();
    if (entityIndex >= project.entities.size() || project.objectives.size() >= 256) {
        error = "Select a placed item and leave room for another objective.";
        return false;
    }
    const auto& entity = project.entities[entityIndex];
    const bool point = kind == StorylandDyomObjectiveKind::ReachPoint ||
        kind == StorylandDyomObjectiveKind::ReachPointOnFoot || kind == StorylandDyomObjectiveKind::ReachPointInVehicle;
    const bool actor = kind == StorylandDyomObjectiveKind::DefeatActor && entity.kind == StorylandDyomEntityKind::Actor;
    const bool vehicle = (kind == StorylandDyomObjectiveKind::EnterVehicle ||
        kind == StorylandDyomObjectiveKind::DestroyVehicle) && entity.kind == StorylandDyomEntityKind::Vehicle;
    const bool pickup = kind == StorylandDyomObjectiveKind::CollectPickup && entity.kind == StorylandDyomEntityKind::Pickup;
    if (!point && !actor && !vehicle && !pickup) {
        error = "That objective cannot use this type of item.";
        return false;
    }
    if (entity.mustSurvive && (kind == StorylandDyomObjectiveKind::DefeatActor ||
        kind == StorylandDyomObjectiveKind::DestroyVehicle)) {
        error = "This item must survive. Remove that requirement before creating a destruction objective.";
        return false;
    }
    StorylandDyomObjective objective;
    objective.id = storylandDyomNextObjectiveId(project);
    objective.kind = kind;
    objective.position = entity.position;
    const std::string name = entity.name.empty() ? entity.id : entity.name;
    if (actor) objective.text = "Defeat " + name + ".";
    else if (kind == StorylandDyomObjectiveKind::EnterVehicle) objective.text = "Enter " + name + ".";
    else if (kind == StorylandDyomObjectiveKind::DestroyVehicle) objective.text = "Destroy " + name + ".";
    else if (pickup) objective.text = "Collect " + name + ".";
    else objective.text = "Reach " + name + ".";
    if (!point || (kind == StorylandDyomObjectiveKind::ReachPointInVehicle &&
        entity.kind == StorylandDyomEntityKind::Vehicle)) objective.target = entity.id;
    project.objectives.push_back(std::move(objective));
    return true;
}

inline StorylandDyomProject storylandDyomCheckpointStarter(const StorylandDyomPosition& start) {
    StorylandDyomProject project;
    project.title = "First checkpoint";
    project.description = "Reach the checkpoint to finish this starter mission.";
    project.player.position = start;
    StorylandDyomObjective objective;
    objective.id = "objective1";
    objective.kind = StorylandDyomObjectiveKind::ReachPointOnFoot;
    objective.text = "Reach the checkpoint on foot.";
    objective.position = start;
    const float heading = start.heading * .01745329251994329577f;
    objective.position.x += std::sin(heading) * -12;
    objective.position.y += std::cos(heading) * 12;
    project.objectives.push_back(std::move(objective));
    return project;
}
