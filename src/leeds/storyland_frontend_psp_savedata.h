#pragma once

#include "src/leeds/leeds_frontend.h"

struct StorylandPspSavedataState {
    int selectedSlot = 0;
    bool scriptedSave = false;
};

inline std::string storylandPspConfirmationCaption(const std::string& page,
        const StorylandFrontendElement& element, const StorylandPspSavedataState& state,
        const std::string& caption) {
    if (element.name == "ErrorMsg" && state.selectedSlot > 0 &&
        (page == "PSP_DELETE_CONFIRM" || page == "PSP_OVERWRITE_CONFIRM"))
        return caption + " (" + std::to_string(state.selectedSlot) + ")?";
    return caption;
}

inline void storylandPspSelectPage(StorylandFrontend& frontend, const std::string& name) {
    const auto page = frontend.pages.find(name);
    if (page == frontend.pages.end()) return;
    frontend.activePage = name;
    frontend.highlighted = page->second.initial;
    frontend.masterFocus = false;
    frontend.error.clear();
}

inline bool storylandPreparePspSavedataPages(StorylandFrontend& frontend, bool inGame = false) {
    const auto confirm = frontend.pages.find("CONFIRM_PAGE");
    const auto game = frontend.pages.find("GAME_PAGE");
    if (confirm == frontend.pages.end() || game == frontend.pages.end()) return false;
    const auto findElement = [](const StorylandFrontendPage& page, const char* name) {
        return std::find_if(page.elements.begin(), page.elements.end(),
            [&](const auto& element) { return element.name == name; });
    };
    const auto row = findElement(game->second, "LoadGame_MI");
    const auto heading = findElement(game->second, "GameTitle");
    if (row == game->second.elements.end() || heading == game->second.elements.end() ||
        findElement(confirm->second, "BTN_SPECIAL_CONFIRM") == confirm->second.elements.end()) return false;

    // The PSP instantiates the same CONFIRM_PAGE and binds its Yes action at runtime.
    struct Confirmation { const char* name; const char* message; const char* action; const char* back; };
    const Confirmation confirmations[] = {
        {"CONFIRM_NEW_PAGE", "NEWCHK1", "ACTION_NEW_GAME", "GAME_PAGE"},
        {"CONFIRM_LOAD_PAGE", inGame ? "LDCHK1" : "LDCHK2", "ACTION_PSP_LOAD_DIALOG", "GAME_PAGE"},
        {"CONFIRM_RESET_PAGE", "RESCHK1", "ACTION_PSP_RESTORE_DEFAULTS", "GAME_PAGE"},
        {"PSP_DELETE_CONFIRM", "FES_DGA", "ACTION_PSP_SLOT_DELETE", "PSP_DELETE_SLOTS"},
        {"PSP_OVERWRITE_CONFIRM", "SVGAME", "ACTION_PSP_SLOT_SAVE", "PSP_SAVE_SLOTS"}
    };
    for (const auto& binding : confirmations) {
        auto page = confirm->second;
        page.name = binding.name;
        for (auto& element : page.elements) {
            if (element.name == "ErrorMsg") element.states = {binding.message};
            if (element.name == "BTN_SPECIAL_CONFIRM")
                element.triggers["TRIGGER_OK_PRESSED"] = {{binding.action, {}}};
            if (element.name == "BTN_SPECIAL_CANCEL")
                element.triggers["TRIGGER_OK_PRESSED"] = {{"ACTION_SET_ACTIVE_PAGE", binding.back}};
            if (element.name == "BTN_SPECIAL_CANCEL" || element.name == "BTN_SPECIAL_CONFIRM")
                element.triggers["TRIGGER_CANCEL_PRESSED"] = {{"ACTION_SET_ACTIVE_PAGE", binding.back}};
        }
        frontend.pages.insert_or_assign(page.name, page);
    }

    // Retail delegates slot selection to PSP savedata. Use Storyland's eight host slots.
    for (const auto& dialog : {std::make_pair("PSP_LOAD_SLOTS", "FES_LOA"),
                               std::make_pair("PSP_SAVE_SLOTS", "SVGAME"),
                               std::make_pair("PSP_DELETE_SLOTS", "FES_DGA")}) {
        StorylandFrontendPage page;
        page.name = dialog.first;
        page.initial = "Slot1";
        auto title = *heading;
        title.states = {dialog.second};
        page.elements.push_back(std::move(title));
        for (int slot = 1; slot <= 8; ++slot) {
            auto item = *row;
            item.name = "Slot" + std::to_string(slot);
            item.y = 46.0f + (slot - 1) * 21.0f;
            item.height = 21;
            item.states.clear();
            item.custom = "CUSTOM_ITEM_SAVESLOT" + std::to_string(slot);
            item.triggers = {
                {"TRIGGER_UP_PRESSED", {{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME", "Slot" + std::to_string(slot == 1 ? 8 : slot - 1)}}},
                {"TRIGGER_DOWN_PRESSED", {{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME", "Slot" + std::to_string(slot % 8 + 1)}}},
                {"TRIGGER_OK_PRESSED", {{"ACTION_PSP_SLOT_CHOSEN", std::to_string(slot)}}},
                {"TRIGGER_CANCEL_PRESSED", {{"ACTION_PSP_SLOT_BACK", {}}}}
            };
            page.elements.push_back(std::move(item));
        }
        frontend.pages.insert_or_assign(page.name, page);
    }
    return true;
}

inline void storylandOpenPspSaveDialog(StorylandFrontend& frontend,
        StorylandPspSavedataState& state, bool fromScript) {
    state = {0, fromScript};
    storylandPspSelectPage(frontend, "PSP_SAVE_SLOTS");
}

template<class Translate>
std::string storylandPspSlotCaption(const std::string& number, bool exists, const std::string& description,
        bool saving, Translate translate) {
    const std::string label = exists ? description : (saving ? translate("SAV_SLT") : std::string("—"));
    return label.empty() ? number : number + "  " + label;
}

template<class Services, class Translate>
std::string storylandPspSavedataSlotCaption(const StorylandFrontendElement& item,
        const Services& services, Translate translate, bool saving = true) {
    const auto selection = item.triggers.find("TRIGGER_OK_PRESSED");
    if (selection == item.triggers.end() || selection->second.empty()) return {};
    const auto& action = selection->second.front();
    if (action.name != "ACTION_PSP_SLOT_CHOSEN" || action.parameter.size() != 1 ||
        action.parameter[0] < '1' || action.parameter[0] > '8') return {};
    const int slot = action.parameter[0] - '0';
    const bool exists = services.slotExists && services.slotExists(slot);
    return storylandPspSlotCaption(action.parameter, exists,
        exists && services.slotLabel ? services.slotLabel(slot) : std::string{}, saving, translate);
}

template<class Services>
bool storylandHandlePspSavedataAction(StorylandFrontend& frontend, const StorylandFrontendAction& action,
        StorylandPspSavedataState& state, const Services& services) {
    const auto& name = action.name;
    if (name == "ACTION_PSP_LOAD_DIALOG" || name == "ACTION_DELETE_GAME") {
        state = {};
        storylandPspSelectPage(frontend, name == "ACTION_DELETE_GAME" ? "PSP_DELETE_SLOTS" : "PSP_LOAD_SLOTS");
        return true;
    }
    if (name == "ACTION_SAVE_GAME") {
        storylandOpenPspSaveDialog(frontend, state, state.scriptedSave);
        return true;
    }
    const auto finish = [&]() {
        const bool script = state.scriptedSave;
        state = {};
        storylandPspSelectPage(frontend, "GAME_PAGE");
        if (script) {
            if (services.finishSaveMenu) services.finishSaveMenu();
            if (services.resume) services.resume();
        }
    };
    if (name == "ACTION_PSP_SLOT_BACK") { finish(); return true; }
    const bool load = frontend.activePage == "PSP_LOAD_SLOTS";
    const bool save = frontend.activePage == "PSP_SAVE_SLOTS";
    const bool remove = frontend.activePage == "PSP_DELETE_SLOTS";
    if (name == "ACTION_PSP_SLOT_CHOSEN") {
        if ((!load && !save && !remove) || action.parameter.size() != 1 ||
            action.parameter[0] < '1' || action.parameter[0] > '8') return true;
        state.selectedSlot = action.parameter[0] - '0';
        const bool exists = services.slotExists && services.slotExists(state.selectedSlot);
        if (save && !services.canSave) { frontend.error = services.saveRestriction; return true; }
        if (!exists && !save) return true;
        if (remove || (save && exists)) {
            storylandPspSelectPage(frontend, remove ? "PSP_DELETE_CONFIRM" : "PSP_OVERWRITE_CONFIRM");
            return true;
        }
    } else if (name != "ACTION_PSP_SLOT_SAVE" && name != "ACTION_PSP_SLOT_DELETE") return false;
    if (state.selectedSlot < 1 || state.selectedSlot > 8) return true;
    if (name == "ACTION_PSP_SLOT_DELETE" && frontend.activePage != "PSP_DELETE_CONFIRM") return true;
    if (name == "ACTION_PSP_SLOT_SAVE" && frontend.activePage != "PSP_OVERWRITE_CONFIRM") return true;
    if ((save || name == "ACTION_PSP_SLOT_SAVE") && !services.canSave) {
        frontend.error = services.saveRestriction;
        return true;
    }
    const auto& operation = load ? services.loadGame :
        name == "ACTION_PSP_SLOT_DELETE" ? services.deleteGame : services.saveGame;
    std::string error;
    if (operation && operation(state.selectedSlot, error)) {
        if (name == "ACTION_PSP_SLOT_DELETE") {
            storylandPspSelectPage(frontend, "PSP_DELETE_SLOTS");
            frontend.highlighted = "Slot" + std::to_string(state.selectedSlot);
            state.selectedSlot = 0;
        } else {
            finish();
            if (load && services.active && services.resume) services.resume();
        }
    } else frontend.error = error.empty() ? "Saved game operation failed." : error;
    return true;
}
