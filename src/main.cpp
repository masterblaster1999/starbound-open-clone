#include "gameplay_api.hpp"
#include "gameplay_chunk.hpp"
#include "command_layer.hpp"

const char* terrainPassModeName(const SurfaceTerrainPassMode terrainPassMode) {
    switch (terrainPassMode) {
        case SurfaceTerrainPassMode::LightmapOnly:
            return "lightmap-only";
        case SurfaceTerrainPassMode::BiomeOnly:
            return "biome-only";
        case SurfaceTerrainPassMode::FullBlend:
            return "full-blend";
    }
    return "full-blend";
}

SurfaceTerrainPassMode parseTerrainPassMode(const std::string& arg) {
    if (arg == "lightmap" || arg == "lightmap-only") {
        return SurfaceTerrainPassMode::LightmapOnly;
    }
    if (arg == "biome" || arg == "biome-only") {
        return SurfaceTerrainPassMode::BiomeOnly;
    }
    if (arg == "full" || arg == "full-blend") {
        return SurfaceTerrainPassMode::FullBlend;
    }
    return SurfaceTerrainPassMode::FullBlend;
}

void printSurfaceRenderDiagnostics(const SurfaceRenderProfile& profile) {
    const std::streamsize previousPrecision = std::cout.precision();
    const auto previousFlags = std::cout.flags();
    std::cout << std::fixed << std::setprecision(2)
              << "[surface-render-debug] "
              << "frame_time_ms=" << profile.frameTimeMs
              << " tile_render_count=" << profile.tileRenderCount
              << " procedural_pass_ms=" << profile.proceduralPassMs
              << " vertex_build_ms=" << profile.vertexBuildMs
              << " ascii_pass_ms=" << profile.asciiPassMs
              << " tile_batch_ms=" << profile.tileBatchPassMs
              << " overlay_pass_ms=" << profile.overlayPassMs
              << "\n";
    std::cout.flags(previousFlags);
    std::cout << std::setprecision(previousPrecision);
}

const char* surfaceWorldEventName(SurfaceWorldEventType eventType) {
    switch (eventType) {
        case SurfaceWorldEventType::DustSquall:
            return "Dust Squall";
        case SurfaceWorldEventType::GeomagneticPulse:
            return "Geomagnetic Pulse";
        case SurfaceWorldEventType::AuroraGlow:
            return "Aurora Glow";
        default:
            return "None";
    }
}

void printSurfaceWeatherStatus(const SurfaceWeatherState& weather) {
    const std::streamsize oldPrecision = std::cout.precision();
    const auto oldFlags = std::cout.flags();
    const std::string weatherPhase = weather.stormActive ? "STORM" : "CLEAR";
    const int dayMinute = static_cast<int>(std::round(weather.timeOfDay * 24.0 * 60.0)) % (24 * 60);
    const int hour = dayMinute / 60;
    const int minute = dayMinute % 60;
    std::cout << "Weather: "
              << weatherPhase
              << " | Time " << std::setw(2) << std::setfill('0') << hour << ":" << std::setw(2) << minute << std::setfill(' ')
              << " | Light " << std::fixed << std::setprecision(2) << weather.lightMultiplier
              << " | Visibility " << weather.visibility
              << " | Movement x" << weather.movementMultiplier
              << " | Radiation " << weather.radiation
              << " | Creature " << weather.creatureActivity << "\n";
    if (weather.stormActive) {
        std::cout << "Storm: duration " << weather.stormTurnsRemaining << ", intensity " << weather.stormIntensity << "\n";
    }
    if (weather.activeEvent != SurfaceWorldEventType::None) {
        std::cout << "World Event: "
                  << surfaceWorldEventName(weather.activeEvent)
                  << " (" << weather.eventTurnsRemaining << " turns), intensity " << weather.eventIntensity << "\n";
    } else if (weather.eventCooldown > 0) {
        std::cout << "Next world event cooldown: " << weather.eventCooldown << " turns\n";
    }
    std::cout.flags(oldFlags);
    std::cout << std::setprecision(oldPrecision);
}

void runSurfaceLoop(Planet& surfacePlanet,
                    u64 seed,
                    int& shipX,
                    int& shipY,
                    int& surfaceSystemX,
                    int& surfaceSystemY,
                    int& surfacePlanetIndex,
                    Player& player,
                    Inventory& inventory,
                        std::vector<Mission>& activeMissions,
                        bool& inSurface,
                        bool& gameRunning,
                    std::optional<Planet>& currentPlanet,
                    SurfaceRenderMode& renderMode,
                    SurfaceTerrainPassMode& terrainPassMode,
                    bool& surfaceRenderDebug) {
    const auto refreshRecipes = [&]() {
        return makeRecipes(surfacePlanet.blueprint().seed, player, surfaceSystemX, surfaceSystemY);
    };
    auto recipes = refreshRecipes();
    surfaceSystemX = shipX;
    surfaceSystemY = shipY;
    SurfaceWeatherState weather = makeDefaultSurfaceWeatherState();
    auto printProgression = [&]() {
        const int stationStanding = stationStandingForPlayer(player, surfaceSystemX, surfaceSystemY);
        std::cout << "Modules -> Tool Lv" << effectiveToolRigLevel(player)
                  << " | Oxygen Lv" << effectiveOxygenRigLevel(player)
                  << " | Scanner Lv" << effectiveScannerRigLevel(player) << "\n";
        std::cout << "Station standing: " << stationStanding << " ("
                  << stationFactionTierName(stationFactionTierFromReputation(stationStanding)) << ")\n";
        std::cout << "Surface reputation: " << player.surfaceReputation
                  << " | Planet alert: " << surfacePlanet.surfaceThreatLevel() << "\n";
    };
    const auto applySurfaceReputationRecovery = [&](bool hadCombat) {
        if (hadCombat) {
            if (player.surfaceReputation < 0) {
                player.surfaceReputation = std::min(0, player.surfaceReputation + 1);
            } else if (player.surfaceReputation > 0) {
                player.surfaceReputation = std::max(0, player.surfaceReputation - 1);
            }
            return;
        }
        if (player.surfaceReputation < 0) {
            player.surfaceReputation = std::min(0, player.surfaceReputation + 1);
        } else if (player.surfaceReputation < 25) {
            player.surfaceReputation = std::min(25, player.surfaceReputation + 1);
        }
    };
    const auto applyCombatConsequences = [&](const CreatureInstance& enemy) {
        const int threatGain = 10 + std::clamp(enemy.aggression / 4, 0, 16)
                                  + std::clamp(enemy.creature.attack / 2, 0, 8);
        surfacePlanet.addSurfaceThreat(threatGain);
        const int reputationPenalty = 4 + std::clamp((enemy.aggression + enemy.creature.attack) / 4, 0, 14);
        player.surfaceReputation = std::clamp(player.surfaceReputation - reputationPenalty, -100, 100);
        return threatGain;
    };
    const auto applyCombatMemoryPulse = [&](int threatGain, int enemyAggression) {
        const int pulseRadius = std::clamp(2 + threatGain / 12, 2, 5);
        const int pulseAggro = std::clamp((threatGain / 2) + std::clamp(enemyAggression, 0, 60), 8, 45);
        const int pulseBehavior = std::clamp(2 + threatGain / 8, 4, 14);
        for (int dy = -pulseRadius; dy <= pulseRadius; ++dy) {
            for (int dx = -pulseRadius; dx <= pulseRadius; ++dx) {
                const int wx = player.x + dx;
                const int wy = player.y + dy;
                if (dx == 0 && dy == 0) {
                    continue;
                }
                if (!surfacePlanet.hasCreatureAt(wx, wy)) {
                    continue;
                }
                CreatureInstance witness;
                if (!surfacePlanet.popCreatureAt(wx, wy, witness)) {
                    continue;
                }
                const int distance = std::abs(wx - player.x) + std::abs(wy - player.y);
                witness.aggression = std::min(100, witness.aggression + pulseAggro);
                if (distance <= 2) {
                    witness.behaviorState = CreatureBehaviorState::Aggressive;
                } else if (witness.behaviorState == CreatureBehaviorState::Patrol) {
                    witness.behaviorState = CreatureBehaviorState::Reactive;
                }
                witness.behaviorTimer = std::max(witness.behaviorTimer, pulseBehavior);
                surfacePlanet.addCreatureAt(wx, wy, witness);
            }
        }
    };

    const auto resolveSurfaceCreatureContact = [&](bool& hadCombat) -> bool {
        if (!surfacePlanet.hasCreatureAt(player.x, player.y)) {
            return true;
        }
        CreatureInstance enemy;
        if (!surfacePlanet.popCreatureAt(player.x, player.y, enemy)) {
            return true;
        }
        const u64 encounterSeed = splitmix64(seed ^ static_cast<u64>(player.x) * 0x9E3779B97F4A7C15ULL + static_cast<u64>(player.y));
        const bool forceEncounter = enemy.behaviorState == CreatureBehaviorState::Aggressive
                                 || enemy.aggression > 45;
        if (!forceEncounter && !shouldCreatureEngage(weather, surfacePlanet, player, encounterSeed, enemy.aggression)) {
            std::cout << "You sense movement nearby, but the encounter does not start.\n";
            surfacePlanet.addCreatureAt(player.x, player.y, enemy);
            return true;
        }
        hadCombat = true;
        const bool survived = runCombat(player, inventory, enemy, encounterSeed);
        const int threatGain = applyCombatConsequences(enemy);
        applyCombatMemoryPulse(threatGain, enemy.aggression);
        if (!survived) {
            player.hp = player.maxHp / 2;
            inSurface = false;
            return false;
        }
        const bool wasComplete = surfacePlanet.quest().complete;
        updateQuest(surfacePlanet, inventory, player, surfaceSystemX, surfaceSystemY);
        if (!wasComplete && surfacePlanet.quest().complete) {
            recipes = refreshRecipes();
        }
        return true;
    };

    while (inSurface && gameRunning) {
        bool hadCombat = false;
        advanceSurfaceWeather(weather, surfacePlanet.blueprint().seed, player.x, player.y);
        surfacePlanet.decaySurfaceThreatTick();
        const int discoverRadius = discoverRadiusForRig(player);
        surfacePlanet.discoverAround(player.x, player.y, discoverRadius);
        updateSurfaceCreatures(surfacePlanet, player, &weather);
        if (!resolveSurfaceCreatureContact(hadCombat)) {
            applySurfaceReputationRecovery(hadCombat);
            if (!inSurface) {
                break;
            }
            continue;
        }
        applySurfaceReputationRecovery(hadCombat);
        SurfaceRenderProfile profile;
        SurfaceRenderProfile* profilePtr = surfaceRenderDebug ? &profile : nullptr;
        renderSurface(surfacePlanet, player, renderMode, terrainPassMode, profilePtr, &weather);
        if (surfaceRenderDebug) {
            printSurfaceRenderDiagnostics(*profilePtr);
        }
        printSurfaceWeatherStatus(weather);
        const bool wasComplete = surfacePlanet.quest().complete;
        updateQuest(surfacePlanet, inventory, player, surfaceSystemX, surfaceSystemY);
        if (!wasComplete && surfacePlanet.quest().complete) {
            recipes = refreshRecipes();
        }
        const Quest& q = surfacePlanet.quest();
        std::cout << "Active Quest: " << q.description << "\n";
        std::cout << "Need: " << inventory.countContains(q.targetItem) << "/" << q.targetCount << " " << q.targetItem << "\n";
        if (q.complete) {
            std::cout << "Quest status: complete\n";
        } else {
            std::cout << "Quest status: active\n";
        }
        std::cout << "Mission Board (active):\n";
        printActiveMissions(activeMissions, inventory);
        std::cout << "Inventory credits: " << inventory.credits() << "\n";
        printProgression();
        std::cout << "You stand on: " << tileName(surfacePlanet.tileAt(player.x, player.y).type) << "\n";
        printSurfaceMinimap(surfacePlanet, player, minimapRadiusForRig(player));
        std::cout << "> ";
        std::string scmd;
        std::getline(std::cin, scmd);
        if (scmd.empty()) {
            continue;
        }
        const command_layer::ParsedCommand command = command_layer::parseCommand(command_layer::Context::Surface, scmd);
        if (command.action == command_layer::Action::Unknown) {
            std::cout << "Unknown command.\n";
            continue;
        }
        int nx = player.x;
        int ny = player.y;
        switch (command.action) {
        case command_layer::Action::Quit:
            gameRunning = false;
            continue;
        case command_layer::Action::LeaveSurface:
            inSurface = false;
            continue;
        case command_layer::Action::Save:
            saveGame(
                SAVE_SLOT,
                seed,
                shipX,
                shipY,
                player,
                true,
                surfaceSystemX,
                surfaceSystemY,
                surfacePlanetIndex,
                inventory,
                surfacePlanet.quest().complete,
                activeMissions,
                &surfacePlanet);
            continue;
        case command_layer::Action::Load:
            if (loadGame(
                SAVE_SLOT,
                seed,
                shipX,
                shipY,
                player,
                inSurface,
                surfaceSystemX,
                surfaceSystemY,
                surfacePlanetIndex,
                surfacePlanet.quest().complete,
                inventory,
                activeMissions,
                currentPlanet)) {
                recipes = refreshRecipes();
            }
            continue;
        case command_layer::Action::ToggleRenderMode:
            renderMode = (renderMode == SurfaceRenderMode::Ascii)
                             ? SurfaceRenderMode::ProceduralGraphics
                             : SurfaceRenderMode::Ascii;
            std::cout << "Surface render mode: " << (renderMode == SurfaceRenderMode::ProceduralGraphics ? "Graphics" : "Ascii") << "\n";
            continue;
        case command_layer::Action::ToggleTerrainPass:
            if (terrainPassMode == SurfaceTerrainPassMode::LightmapOnly) {
                terrainPassMode = SurfaceTerrainPassMode::BiomeOnly;
            } else if (terrainPassMode == SurfaceTerrainPassMode::BiomeOnly) {
                terrainPassMode = SurfaceTerrainPassMode::FullBlend;
            } else {
                terrainPassMode = SurfaceTerrainPassMode::LightmapOnly;
            }
            std::cout << "Terrain pass mode: " << terrainPassModeName(terrainPassMode) << "\n";
            continue;
        case command_layer::Action::ToggleRenderDebug:
            surfaceRenderDebug = !surfaceRenderDebug;
            std::cout << "Surface render diagnostics: " << (surfaceRenderDebug ? "enabled" : "disabled") << "\n";
            continue;
        case command_layer::Action::Inventory:
            std::cout << "=== INVENTORY ===\n";
            inventory.print();
            continue;
        case command_layer::Action::Missions:
            std::cout << "--- ACTIVE MISSIONS ---\n";
            printActiveMissions(activeMissions, inventory);
            continue;
        case command_layer::Action::Craft:
            if (craft(recipes, inventory, command.value, player)) {
                recipes = refreshRecipes();
            }
            continue;
        case command_layer::Action::OpenCache: {
            std::vector<Loot> cacheLoot;
                if (surfacePlanet.popFeatureAt(player.x, player.y, cacheLoot)) {
                    addLoot(inventory, cacheLoot);
                    std::cout << "You open a surface cache.\n";
                    const bool wasCacheQuestComplete = surfacePlanet.quest().complete;
                    updateQuest(surfacePlanet, inventory, player, surfaceSystemX, surfaceSystemY);
                    if (!wasCacheQuestComplete && surfacePlanet.quest().complete) {
                        recipes = refreshRecipes();
                    }
                } else {
                    std::cout << "No cache at this tile.\n";
                }
            continue;
        }
        case command_layer::Action::UseConsumable:
            if (useConsumable(inventory, player)) {
                // no reward changes for missions, but oxygen/hp usage can help.
            }
            continue;
        case command_layer::Action::MineTile: {
            const Tile& t = surfacePlanet.tileAt(player.x, player.y);
            if (!t.mineable || t.richness <= 0) {
                std::cout << "Nothing useful here.\n";
            } else {
                const Loot l = surfacePlanet.mineAt(player.x, player.y, effectiveToolRigLevel(player));
                if (l.qty > 0) {
                    inventory.add(l);
                    std::cout << "Mined " << l.qty << "x " << l.name << ".\n";
                    const bool wasMineQuestComplete = surfacePlanet.quest().complete;
                    updateQuest(surfacePlanet, inventory, player, surfaceSystemX, surfaceSystemY);
                    if (!wasMineQuestComplete && surfacePlanet.quest().complete) {
                        recipes = refreshRecipes();
                    }
                } else {
                    std::cout << "Nothing worth harvesting.\n";
                }
            }
            continue;
        }
        case command_layer::Action::Help:
            std::cout << "Controls: " << command_layer::shortHelp(command_layer::Context::Surface) << "\n";
            std::cout << "Terrain pass mode: lightmap-only / biome-only / full-blend\n";
            showRecipes(recipes, inventory, player);
            continue;
        case command_layer::Action::MoveUp:
            ny += 1;
            break;
        case command_layer::Action::MoveDown:
            ny -= 1;
            break;
        case command_layer::Action::MoveLeft:
            nx -= 1;
            break;
        case command_layer::Action::MoveRight:
            nx += 1;
            break;
        default:
            continue;
        }

        const Tile& dest = surfacePlanet.tileAt(nx, ny);
        if (!dest.walkable) {
            std::cout << "That terrain is not passable.\n";
            continue;
        }
        player.x = nx;
        player.y = ny;
        applyStepCosts(player, dest, &weather);
        if (player.hp <= 0) {
            std::cout << "Suit failure while moving. Returning to orbit.\n";
            player.hp = player.maxHp / 2;
            inSurface = false;
            continue;
        }
        const u64 surfaceEventSeed = splitmix64(seed ^ static_cast<u64>(player.x) * 0x9E3779B97F4A7C15ULL);
        randomSurfaceEvent(player, inventory, surfaceEventSeed, &weather);
        if (player.hp <= 0) {
            std::cout << "Environmental effects overwhelmed your suit.\n";
            player.hp = player.maxHp / 2;
            inSurface = false;
            continue;
        }
        updateSurfaceCreatures(surfacePlanet, player, &weather);
        hadCombat = false;
        if (!resolveSurfaceCreatureContact(hadCombat)) {
            if (!inSurface) {
                break;
            }
            applySurfaceReputationRecovery(hadCombat);
            continue;
        }
        applySurfaceReputationRecovery(hadCombat);

        const double danger = fbmNoise(static_cast<double>(player.x) * 0.09,
                                      static_cast<double>(player.y) * 0.09,
                                      seed ^ surfacePlanet.blueprint().seed,
                                      3,
                                      0.62);
        if (danger > 0.9) {
            std::cout << "A dust storm rolls in from the horizon. You brace.\n";
        }
    }
    if (!inSurface) {
        currentPlanet.reset();
    }
}

int main(int argc, char* argv[]) {
    std::cout << "STARBOUND-STYLE PROCEDURAL CLONE\n";
    std::cout << "Seed controls everything: worlds, systems, planets, loot, creatures, quests.\n";
    SurfaceRenderMode renderMode = SurfaceRenderMode::ProceduralGraphics;
    SurfaceTerrainPassMode terrainPassMode = SurfaceTerrainPassMode::FullBlend;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = std::string(argv[i]);
        if (arg == "--ascii") {
            renderMode = SurfaceRenderMode::Ascii;
            std::cout << "Using ASCII renderer.\n";
        } else if (arg == "--graphics") {
            renderMode = SurfaceRenderMode::ProceduralGraphics;
            std::cout << "Using Procedural Graphics renderer.\n";
        } else if (arg.rfind("--terrain-pass=", 0) == 0) {
            terrainPassMode = parseTerrainPassMode(arg.substr(15));
            std::cout << "Terrain pass mode: " << terrainPassModeName(terrainPassMode) << "\n";
        } else if (arg == "--terrain-pass" && i + 1 < argc) {
            terrainPassMode = parseTerrainPassMode(std::string(argv[i + 1]));
            std::cout << "Terrain pass mode: " << terrainPassModeName(terrainPassMode) << "\n";
            ++i;
        }
    }
    std::cout << "Default surface mode: "
              << (renderMode == SurfaceRenderMode::ProceduralGraphics ? "Procedural Graphics" : "ASCII")
              << "\n";
    std::cout << "Default terrain pass: " << terrainPassModeName(terrainPassMode) << "\n";

    u64 seed = static_cast<u64>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    std::string seedInput;
    std::cout << "Enter seed, blank for random, or 'load' to restore: ";
    std::getline(std::cin, seedInput);
    if (!seedInput.empty() && seedInput != "load") {
        try {
            seed = static_cast<u64>(std::stoull(seedInput));
        } catch (...) {
            std::hash<std::string> h;
            seed = splitmix64(static_cast<u64>(h(seedInput)));
        }
    }

    Inventory inventory(80);
    Player player;
    bool gameRunning = true;
    int shipX = 0;
    int shipY = 0;
    bool inSurface = false;
    int surfaceSystemX = 0;
    int surfaceSystemY = 0;
    int surfacePlanetIndex = -1;
    std::optional<Planet> currentPlanet;
    std::vector<Mission> activeMissions;
    bool surfaceQuestComplete = false;
    bool surfaceRenderDebug = false;

    if (seedInput == "load") {
        if (!loadGame(
                SAVE_SLOT,
                seed,
                shipX,
                shipY,
                player,
                inSurface,
                surfaceSystemX,
                surfaceSystemY,
                surfacePlanetIndex,
                surfaceQuestComplete,
                inventory,
                activeMissions,
                currentPlanet)) {
            std::cout << "No save to load. Starting a new game.\n";
            seed = static_cast<u64>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
        }
    }

    while (gameRunning) {
        if (inSurface && currentPlanet) {
            runSurfaceLoop(
                *currentPlanet,
                seed,
                shipX,
                shipY,
                surfaceSystemX,
                surfaceSystemY,
                surfacePlanetIndex,
                player,
                inventory,
                activeMissions,
                inSurface,
                gameRunning,
                currentPlanet,
                renderMode,
                terrainPassMode,
                surfaceRenderDebug);
            if (!inSurface) {
                currentPlanet.reset();
            }
            continue;
        }

        if (!inSurface) {
            StarSystem current = makeSystem(shipX, shipY, seed);
            std::vector<StarSystem> nearby;
            nearby.reserve(9);
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    nearby.push_back(makeSystem(shipX + dx, shipY + dy, seed));
                }
            }

            printGalaxyView(shipX, shipY, player, current, nearby);
            std::cout << "> ";
            std::string cmd;
            std::getline(std::cin, cmd);
            if (cmd.empty()) {
                continue;
            }
            const command_layer::ParsedCommand command = command_layer::parseCommand(command_layer::Context::Galaxy, cmd);
            if (command.action == command_layer::Action::Unknown) {
                std::cout << "Unknown command.\n";
                continue;
            }
            switch (command.action) {
            case command_layer::Action::Quit:
                gameRunning = false;
                break;
            case command_layer::Action::Help:
                std::cout << "Input tips (" << command_layer::shortHelp(command_layer::Context::Galaxy) << ")\n";
                break;
            case command_layer::Action::Refuel:
                buyFuel(inventory, player);
                break;
            case command_layer::Action::Save:
                saveGame(
                    SAVE_SLOT,
                    seed,
                    shipX,
                    shipY,
                    player,
                    false,
                    surfaceSystemX,
                    surfaceSystemY,
                    surfacePlanetIndex,
                    inventory,
                    false,
                    activeMissions);
                break;
            case command_layer::Action::Load:
                loadGame(
                    SAVE_SLOT,
                    seed,
                    shipX,
                    shipY,
                    player,
                    inSurface,
                    surfaceSystemX,
                    surfaceSystemY,
                    surfacePlanetIndex,
                    surfaceQuestComplete,
                    inventory,
                    activeMissions,
                    currentPlanet);
                break;
            case command_layer::Action::Redraw:
                break;
            case command_layer::Action::EnterPlanet: {
                const int idx = command.value - 1;
                if (idx >= 0 && idx < static_cast<int>(nearby.size())) {
                    const int fuelCost = jumpCost(shipX, shipY, nearby[idx].sx, nearby[idx].sy);
                    if (player.fuel < fuelCost) {
                        std::cout << "Not enough fuel. Need " << fuelCost << ".\n";
                        break;
                    }
                    player.fuel -= fuelCost;
                    shipX = nearby[idx].sx;
                    shipY = nearby[idx].sy;
                    auto landedSystem = makeSystem(shipX, shipY, seed);

                    bool leavingSystem = false;
                    while (!leavingSystem && gameRunning) {
                        printPlanetList(landedSystem);
                        std::cout << "> ";
                        std::string pcmd;
                        std::getline(std::cin, pcmd);
                        if (pcmd.empty()) {
                            continue;
                        }
                        const command_layer::ParsedCommand planetCommand = command_layer::parseCommand(command_layer::Context::PlanetMenu, pcmd);
                        if (planetCommand.action == command_layer::Action::Unknown) {
                            std::cout << "Unknown system command.\n";
                            continue;
                        }
                        switch (planetCommand.action) {
                        case command_layer::Action::Help:
                            std::cout << "System commands: " << command_layer::shortHelp(command_layer::Context::PlanetMenu) << "\n";
                            break;
                        case command_layer::Action::OpenStation:
                            visitStation(landedSystem.station, inventory, player, activeMissions, landedSystem.sx, landedSystem.sy);
                            break;
                        case command_layer::Action::Save:
                            saveGame(
                                SAVE_SLOT,
                                seed,
                                shipX,
                                shipY,
                                player,
                                false,
                                surfaceSystemX,
                                surfaceSystemY,
                                surfacePlanetIndex,
                                inventory,
                                false,
                                activeMissions);
                            break;
                        case command_layer::Action::Load:
                            if (loadGame(
                                    SAVE_SLOT,
                                    seed,
                                    shipX,
                                    shipY,
                                    player,
                                    inSurface,
                                    surfaceSystemX,
                                    surfaceSystemY,
                                    surfacePlanetIndex,
                                    surfaceQuestComplete,
                                    inventory,
                                    activeMissions,
                                    currentPlanet)) {
                                leavingSystem = true;
                            }
                            break;
                        case command_layer::Action::ReturnToGalaxy:
                            leavingSystem = true;
                            break;
                        case command_layer::Action::Quit:
                            gameRunning = false;
                            break;
                        case command_layer::Action::EnterPlanet: {
                            const int pidx = planetCommand.value - 1;
                            if (pidx >= 0 && pidx < static_cast<int>(landedSystem.planets.size())) {
                                surfacePlanetIndex = pidx;
                                currentPlanet.emplace(landedSystem.planets[pidx], seed);
                                player.hp = player.maxHp;
                                player.oxygen = player.maxOxygen;
                                const u64 startSeed = seed ^ landedSystem.planets[pidx].seed;
                                Dice startRng(splitmix64(startSeed));
                                player.x = startRng.nextInt(-40, 40);
                                player.y = startRng.nextInt(-40, 40);
                                while (!isWalkable(currentPlanet->tileAt(player.x, player.y).type)) {
                                    player.x = startRng.nextInt(-40, 40);
                                    player.y = startRng.nextInt(-40, 40);
                                }

                                inSurface = true;
                                runSurfaceLoop(
                                    *currentPlanet,
                                    seed,
                                    shipX,
                                    shipY,
                                    surfaceSystemX,
                                    surfaceSystemY,
                                    surfacePlanetIndex,
                                    player,
                                    inventory,
                                    activeMissions,
                                    inSurface,
                                    gameRunning,
                                    currentPlanet,
                                    renderMode,
                                    terrainPassMode,
                                    surfaceRenderDebug);
                                leavingSystem = true;
                            } else {
                                std::cout << "No planet at that index.\n";
                            }
                            break;
                        }
                        default:
                            std::cout << "Unknown system command.\n";
                            break;
                        }
                    }
                }
                break;
            }
            default:
                std::cout << "Unknown command.\n";
                break;
            }
            continue;
        }
    }

    std::cout << "\nSession ended. Final credits: " << inventory.credits() << "\n";
    return 0;
}
