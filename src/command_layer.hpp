#include <cctype>
#include <string>
#include <string_view>

namespace command_layer {

enum class Context {
    Galaxy,
    PlanetMenu,
    Surface,
    Station
};

enum class Action {
    Unknown,
    Quit,
    Help,
    Save,
    Load,
    Refuel,
    Redraw,
    ReturnToGalaxy,
    EnterPlanet,
    OpenStation,
    LeaveSurface,
    ToggleRenderMode,
    ToggleTerrainPass,
    Inventory,
    Missions,
    MineTile,
    OpenCache,
    UseConsumable,
    MoveUp,
    MoveDown,
    MoveLeft,
    MoveRight,
    Craft,
    ToggleRenderDebug,
    StationBuy,
    StationSell,
    StationAcceptMission,
    StationCompleteMission
};

struct ParsedCommand {
    Action action = Action::Unknown;
    int value = -1;
};

inline std::string_view toString(const Action action) {
    switch (action) {
        case Action::Unknown:
            return "Unknown";
        case Action::Quit:
            return "Quit";
        case Action::Help:
            return "Help";
        case Action::Save:
            return "Save";
        case Action::Load:
            return "Load";
        case Action::Refuel:
            return "Refuel";
        case Action::Redraw:
            return "Redraw";
        case Action::ReturnToGalaxy:
            return "ReturnToGalaxy";
        case Action::EnterPlanet:
            return "EnterPlanet";
        case Action::OpenStation:
            return "OpenStation";
        case Action::LeaveSurface:
            return "LeaveSurface";
        case Action::ToggleRenderMode:
            return "ToggleRenderMode";
        case Action::ToggleTerrainPass:
            return "ToggleTerrainPass";
        case Action::Inventory:
            return "Inventory";
        case Action::Missions:
            return "Missions";
        case Action::MineTile:
            return "MineTile";
        case Action::OpenCache:
            return "OpenCache";
        case Action::UseConsumable:
            return "UseConsumable";
        case Action::MoveUp:
            return "MoveUp";
        case Action::MoveDown:
            return "MoveDown";
        case Action::MoveLeft:
            return "MoveLeft";
        case Action::MoveRight:
            return "MoveRight";
        case Action::ToggleRenderDebug:
            return "ToggleRenderDebug";
        case Action::Craft:
            return "Craft";
        case Action::StationBuy:
            return "StationBuy";
        case Action::StationSell:
            return "StationSell";
        case Action::StationAcceptMission:
            return "StationAcceptMission";
        case Action::StationCompleteMission:
            return "StationCompleteMission";
    }
    return "Unknown";
}

inline bool isMovementAction(const Action action) {
    return action == Action::MoveUp
        || action == Action::MoveDown
        || action == Action::MoveLeft
        || action == Action::MoveRight;
}

inline const char* shortHelp(const Context ctx) {
    switch (ctx) {
    case Context::Galaxy:
        return "1-9 jump | f refuel | save | load | x quit | h help | r redraw";
    case Context::PlanetMenu:
        return "1-n land | t station | b return galaxy | x quit | h help | save | load";
    case Context::Surface:
        return "w/a/s/d move | m mine | l cache | c# craft | u use | p missions | i inventory | tp terrain pass | v graphics toggle | dbg stats toggle | g leave | x quit";
    case Context::Station:
        return "b# buy | s# sell | a# accept | c# complete | i inventory | r return | x quit";
    }
    return "";
}

namespace {

inline int positiveIntFromView(std::string_view text) {
    if (text.empty()) {
        return -1;
    }
    int value = 0;
    bool hasDigits = false;
    for (const char c : text) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return -1;
        }
        hasDigits = true;
        value = value * 10 + (c - '0');
    }
    return hasDigits ? value : -1;
}

inline bool parsePrefixedIndex(std::string_view text, char prefix, int& outIndex) {
    if (text.size() < 2 || text[0] != prefix) {
        return false;
    }
    outIndex = positiveIntFromView(text.substr(1));
    return outIndex > 0;
}

inline std::string_view trim(std::string_view text) {
    std::size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    std::size_t end = text.size();
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(start, end - start);
}

} // namespace

inline ParsedCommand parseCommand(const Context ctx, const std::string& rawInput) {
    const std::string_view input = trim(rawInput);
    if (input.empty()) {
        return {Action::Unknown, -1};
    }

    if (input == "x" || input == "quit") {
        return {Action::Quit, -1};
    }
    if (input == "h") {
        return {Action::Help, -1};
    }
    if (input == "save") {
        return {Action::Save, -1};
    }
    if (input == "load") {
        return {Action::Load, -1};
    }
    if (input == "r") {
        return {Action::Redraw, -1};
    }

    if (ctx == Context::Galaxy) {
        if (input == "f") {
            return {Action::Refuel, -1};
        }
        const int idx = positiveIntFromView(input);
        if (idx > 0) {
            return {Action::EnterPlanet, idx};
        }
        return {Action::Unknown, -1};
    }

    if (ctx == Context::PlanetMenu) {
        if (input == "t") {
            return {Action::OpenStation, -1};
        }
        if (input == "b") {
            return {Action::ReturnToGalaxy, -1};
        }
        const int idx = positiveIntFromView(input);
        if (idx > 0) {
            return {Action::EnterPlanet, idx};
        }
        return {Action::Unknown, -1};
    }

    if (ctx == Context::Surface) {
        if (input == "g") {
            return {Action::LeaveSurface, -1};
        }
        if (input == "v") {
            return {Action::ToggleRenderMode, -1};
        }
        if (input == "tp") {
            return {Action::ToggleTerrainPass, -1};
        }
        if (input == "dbg" || input == "perf") {
            return {Action::ToggleRenderDebug, -1};
        }
        if (input == "i") {
            return {Action::Inventory, -1};
        }
        if (input == "p") {
            return {Action::Missions, -1};
        }
        if (input == "l") {
            return {Action::OpenCache, -1};
        }
        if (input == "u") {
            return {Action::UseConsumable, -1};
        }
        if (input == "m") {
            return {Action::MineTile, -1};
        }
        if (input == "w") {
            return {Action::MoveUp, -1};
        }
        if (input == "s") {
            return {Action::MoveDown, -1};
        }
        if (input == "a") {
            return {Action::MoveLeft, -1};
        }
        if (input == "d") {
            return {Action::MoveRight, -1};
        }
        int idx = -1;
        if (parsePrefixedIndex(input, 'c', idx)) {
            return {Action::Craft, idx};
        }
        return {Action::Unknown, -1};
    }

    if (ctx == Context::Station) {
        if (input == "r") {
            return {Action::ReturnToGalaxy, -1};
        }
        if (input == "i") {
            return {Action::Inventory, -1};
        }
        int idx = -1;
        if (parsePrefixedIndex(input, 'b', idx)) {
            return {Action::StationBuy, idx};
        }
        if (parsePrefixedIndex(input, 's', idx)) {
            return {Action::StationSell, idx};
        }
        if (parsePrefixedIndex(input, 'a', idx)) {
            return {Action::StationAcceptMission, idx};
        }
        if (parsePrefixedIndex(input, 'c', idx)) {
            return {Action::StationCompleteMission, idx};
        }
        return {Action::Unknown, -1};
    }

    return {Action::Unknown, -1};
}

} // namespace command_layer
