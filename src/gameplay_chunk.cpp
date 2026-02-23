#include "gameplay_chunk.hpp"
#include "gameplay_chunk_rendering.hpp"
#include "command_layer.hpp"

std::vector<Loot> creatureLoot(const Creature& c, u64 seed) {
    (void)c;
    Dice rng(seed);
    std::vector<Loot> loot;
    const int rolls = rng.nextInt(1, 3);
    for (int i = 0; i < rolls; ++i) {
        const u64 lootSeed = splitmix64(seed + static_cast<u64>(i * 17ULL));
        Loot l = makeLootForTile(TileType::Stone, lootSeed);
        l.qty = rng.nextInt(1, 2);
        l.value += rng.nextInt(0, 8);
        loot.push_back(l);
    }
    return loot;
}

namespace {

inline const char* moduleName(CraftedModule module) {
    switch (module) {
        case CraftedModule::ToolRig:
            return "Tool Rig";
        case CraftedModule::OxygenRig:
            return "Oxygen Rig";
        case CraftedModule::ScannerRig:
            return "Scanner Rig";
        default:
            return "None";
    }
}

inline int currentModuleLevel(const Player& player, CraftedModule module) {
    switch (module) {
        case CraftedModule::ToolRig:
            return effectiveToolRigLevel(player);
        case CraftedModule::OxygenRig:
            return effectiveOxygenRigLevel(player);
        case CraftedModule::ScannerRig:
            return effectiveScannerRigLevel(player);
        default:
            return 0;
    }
}

inline bool satisfiesModuleRequirement(const Player& player, const Recipe& recipe) {
    switch (recipe.requiredModule) {
        case CraftedModule::ToolRig:
            return effectiveToolRigLevel(player) >= recipe.requiredModuleLevel;
        case CraftedModule::OxygenRig:
            return effectiveOxygenRigLevel(player) >= recipe.requiredModuleLevel;
        case CraftedModule::ScannerRig:
            return effectiveScannerRigLevel(player) >= recipe.requiredModuleLevel;
        default:
            return true;
    }
}

} // namespace

std::vector<Recipe> makeRecipes(u64 seed, const Player& player, int systemX, int systemY) {
    (void)seed;
    const int standing = stationStandingForPlayer(player, systemX, systemY);
    std::vector<Recipe> recipes = {
        {"O2 Cell", {{"Algae", 2}, {"Biolight Bud", 1}}, Loot{"O2 Cell", 1, 0, 0, 0, 0, 30}, CraftedModule::None, 0, CraftedModule::None, 0},
        {"Medkit", {{"Biogenic Sludge", 1}, {"Raw Stone Core", 1}}, Loot{"Medkit", 1, 0, 0, 0, 30, 0}, CraftedModule::None, 0, CraftedModule::None, 0},
        {"Tooling Drill Mk I", {{"Ancient Alloy", 1}, {"Raw Stone Core", 1}}, Loot{"Tooling Drill Mk I", 1, 0, 0, 0, 0, 0}, CraftedModule::None, 0, CraftedModule::ToolRig, 1},
        {"Tooling Drill Mk II", {{"Tooling Drill Mk I", 1}, {"Ancient Alloy", 2}}, Loot{"Tooling Drill Mk II", 1, 0, 0, 0, 0, 0}, CraftedModule::ToolRig, 1, CraftedModule::ToolRig, 2},
        {"Oxygen Rig Mk I", {{"Biolight Bud", 2}, {"Salt Crystal", 1}}, Loot{"Oxygen Rig Mk I", 1, 0, 0, 0, 0, 0}, CraftedModule::None, 0, CraftedModule::OxygenRig, 1},
        {"Oxygen Rig Mk II", {{"Oxygen Rig Mk I", 1}, {"Biogenic Sludge", 2}, {"Ancient Alloy", 1}}, Loot{"Oxygen Rig Mk II", 1, 0, 0, 0, 0, 0}, CraftedModule::OxygenRig, 1, CraftedModule::OxygenRig, 2},
        {"Scanner Rig Mk I", {{"Algae", 1}, {"Biolight Bud", 1}}, Loot{"Scanner Rig Mk I", 1, 0, 0, 0, 0, 0}, CraftedModule::None, 0, CraftedModule::ScannerRig, 1},
        {"Scanner Rig Mk II", {{"Scanner Rig Mk I", 1}, {"Crystal Filament", 1}}, Loot{"Scanner Rig Mk II", 1, 0, 0, 0, 0, 0}, CraftedModule::ScannerRig, 1, CraftedModule::ScannerRig, 2}
    };

    if (standing >= 20) {
        recipes.push_back({"Void-Forge Schematic",
                           {{"Xenocrystal Dust", 2}, {"Crystal Filament", 1}, {"Ancient Alloy", 1}},
                           Loot{"Void-Forge Blueprint", 1, 0, 0, 0, 0, 0},
                           CraftedModule::None,
                           0,
                           CraftedModule::None,
                           0});
    }
    if (standing >= 45) {
        recipes.push_back({"Tooling Drill Mk III",
                           {{"Tooling Drill Mk II", 1}, {"Xenocrystal Dust", 2}, {"Biogenic Sludge", 2}},
                           Loot{"Tooling Drill Mk III", 1, 0, 0, 0, 0, 0},
                           CraftedModule::ToolRig,
                           2,
                           CraftedModule::ToolRig,
                           3});
        recipes.push_back({"Oxygen Rig Mk III",
                           {{"Oxygen Rig Mk II", 1}, {"Salt Crystal", 2}, {"Xenocrystal Dust", 1}},
                           Loot{"Oxygen Rig Mk III", 1, 0, 0, 0, 0, 0},
                           CraftedModule::OxygenRig,
                           2,
                           CraftedModule::OxygenRig,
                           3});
    }
    if (standing >= 75) {
        recipes.push_back({"Scanner Rig Mk III",
                           {{"Scanner Rig Mk II", 1}, {"Biolight Bud", 3}, {"Crystal Filament", 2}},
                           Loot{"Scanner Rig Mk III", 1, 0, 0, 0, 0, 0},
                           CraftedModule::ScannerRig,
                           2,
                           CraftedModule::ScannerRig,
                           3});
    }
    return recipes;
}

namespace {
constexpr int kDayLengthTurns = 48;
constexpr double kPi = 3.14159265358979323846;
constexpr double kTau = 2.0 * kPi;
constexpr int kStormMinDuration = 8;
constexpr int kStormMaxDuration = 21;
constexpr int kStormMinCooldown = 24;
constexpr int kStormMaxCooldown = 45;
constexpr int kWorldEventMinDuration = 6;
constexpr int kWorldEventMaxDuration = 18;
constexpr int kWorldEventMinCooldown = 22;
constexpr int kWorldEventMaxCooldown = 46;
constexpr double kWorldEventTrigger = 0.88;
constexpr int kWorldEventTypeCount = 3;
constexpr int kCreatureAggroMemoryDecayPerTick = 2;
constexpr int kCreatureAggroMemoryMin = 0;
constexpr int kSurfaceThreatAggroMaxMultiplierPercent = 75;
constexpr int kSurfaceThreatAggroDivisor = 140;
constexpr int kSurfaceReputationMin = -100;
constexpr int kSurfaceReputationMax = 100;

inline int normalizeSurfaceReputation(int value) {
    return std::clamp(value, kSurfaceReputationMin, kSurfaceReputationMax);
}

inline double surfaceThreatAggroFactor(const Planet& planet) {
    const double threatRatio = std::clamp(
        static_cast<double>(planet.surfaceThreatLevel()) / static_cast<double>(kSurfaceThreatAggroDivisor),
        0.0,
        1.0);
    return 1.0 + threatRatio * (static_cast<double>(kSurfaceThreatAggroMaxMultiplierPercent) / 100.0);
}

inline double surfaceReputationAggroFactor(const Player& player) {
    const double reputation = static_cast<double>(normalizeSurfaceReputation(player.surfaceReputation));
    return std::clamp(1.0 - (reputation * 0.003), 0.55, 1.45);
}

inline double creatureAggroMemoryAggroFactor(int aggressionMemory) {
    return 1.0 + std::clamp(static_cast<double>(aggressionMemory) / 180.0, 0.0, 0.55);
}

inline double clampUnitRange(double value, double minValue, double maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

inline SurfaceWorldEventType pickSurfaceWorldEvent(int worldX, int worldY, u64 seed) {
    const int eventBucket = static_cast<int>(hashTo01(worldX + 31, worldY - 19, seed) * static_cast<double>(kWorldEventTypeCount));
    return static_cast<SurfaceWorldEventType>(std::min(2, std::max(0, eventBucket)) + 1);
}

inline const char* surfaceWorldEventName(SurfaceWorldEventType eventType) {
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
} // namespace

SurfaceWeatherState makeDefaultSurfaceWeatherState() {
    SurfaceWeatherState state;
    state.timeOfDay = 0.25;
    state.stormCooldown = kStormMinCooldown / 2;
    return state;
}

void advanceSurfaceWeather(SurfaceWeatherState& weather, u64 planetSeed, int worldX, int worldY) {
    ++weather.turn;
    weather.timeOfDay += 1.0 / static_cast<double>(kDayLengthTurns);
    weather.timeOfDay = std::fmod(weather.timeOfDay, 1.0);

    const double dayPulse = (std::sin((weather.timeOfDay - 0.25) * kTau) + 1.0) * 0.5;
    const double dayLightBase = clampUnitRange(dayPulse, 0.0, 1.0);
    const double diurnalLight = 0.12 + 0.88 * std::pow(dayLightBase, 0.84);

    if (weather.stormActive) {
        --weather.stormTurnsRemaining;
        if (weather.stormTurnsRemaining <= 0) {
            weather.stormActive = false;
            weather.stormTurnsRemaining = 0;
            weather.stormIntensity = 0.0;
            const u64 cooldownSeed = splitmix64(planetSeed ^ static_cast<u64>(worldX * 31337ULL) ^ (static_cast<u64>(worldY) * 271u) ^ static_cast<u64>(weather.turn));
            weather.stormCooldown = kStormMinCooldown + static_cast<int>(std::round(hashTo01(worldX, worldY, cooldownSeed) * (kStormMaxCooldown - kStormMinCooldown)));
        }
    } else if (weather.stormCooldown > 0) {
        --weather.stormCooldown;
    } else {
        const double stormNoise = fbmNoise(static_cast<double>(worldX) * 0.06 + static_cast<double>(weather.turn) * 0.035 + 17.0,
                                          static_cast<double>(worldY) * 0.06 - static_cast<double>(weather.turn) * 0.027 - 17.0,
                                          planetSeed ^ 0xC0FFEEULL,
                                          2,
                                          0.55);
        if (stormNoise > 0.82) {
            weather.stormActive = true;
            const double stormDuration = kStormMinDuration
                                      + (kStormMaxDuration - kStormMinDuration)
                                            * hashTo01(worldX, worldY, planetSeed ^ static_cast<u64>(weather.turn));
            weather.stormTurnsRemaining = std::max(
                kStormMinDuration,
                static_cast<int>(std::round(stormDuration)));
            const u64 stormSeed = splitmix64(planetSeed ^ static_cast<u64>(worldX * 1111ULL) ^ static_cast<u64>(worldY * 2222ULL) ^ (static_cast<u64>(weather.turn) << 1ULL));
            weather.stormIntensity = 0.45 + 0.45 * hashTo01(worldX + 13, worldY + 17, stormSeed);
            weather.stormIntensity = clampUnitRange(weather.stormIntensity, 0.35, 0.95);
            weather.stormCooldown = 0;
        }
    }

    if (weather.activeEvent != SurfaceWorldEventType::None) {
        --weather.eventTurnsRemaining;
        if (weather.eventTurnsRemaining <= 0) {
            weather.activeEvent = SurfaceWorldEventType::None;
            weather.eventTurnsRemaining = 0;
            weather.eventIntensity = 0.0;
            const u64 eventCooldownSeed = splitmix64(
                planetSeed
                ^ (static_cast<u64>(worldX * 27182ULL))
                ^ (static_cast<u64>(worldY * 31415ULL))
                ^ static_cast<u64>(weather.turn));
            weather.eventCooldown = kWorldEventMinCooldown
                                   + static_cast<int>(std::round(hashTo01(worldX + 7, worldY + 13, eventCooldownSeed)
                                                               * (kWorldEventMaxCooldown - kWorldEventMinCooldown)));
        }
    } else if (weather.eventCooldown > 0) {
        --weather.eventCooldown;
    } else {
        const double worldEventNoise = fbmNoise(static_cast<double>(worldX) * 0.09 + static_cast<double>(weather.turn) * 0.038 + 73.0,
                                               static_cast<double>(worldY) * 0.09 - static_cast<double>(weather.turn) * 0.026 - 73.0,
                                               planetSeed ^ 0x0BADC0DEULL,
                                               2,
                                               0.62);
        if (worldEventNoise > kWorldEventTrigger) {
            weather.activeEvent = pickSurfaceWorldEvent(worldX, worldY, splitmix64(planetSeed ^ static_cast<u64>(weather.turn)));
            const double eventDuration = kWorldEventMinDuration
                                        + (kWorldEventMaxDuration - kWorldEventMinDuration)
                                              * hashTo01(worldX + 23, worldY + 17, splitmix64(planetSeed ^ 0x5A17ULL));
            weather.eventTurnsRemaining = std::max(
                kWorldEventMinDuration,
                static_cast<int>(std::round(eventDuration)));
            weather.eventIntensity = clampUnitRange(hashTo01(worldX - 5, worldY - 11, splitmix64(planetSeed + 0xB16B00B5ULL)), 0.2, 1.0);
            weather.eventCooldown = 0;
        }
    }

    const double eventVisibilityPenalty = weather.activeEvent == SurfaceWorldEventType::None ? 0.0
                                  : (weather.activeEvent == SurfaceWorldEventType::DustSquall ? 0.20 + 0.46 * weather.eventIntensity
                                                                                        : weather.activeEvent == SurfaceWorldEventType::GeomagneticPulse
                                                                                              ? 0.12 + weather.eventIntensity * 0.20
                                                                                              : -0.10 * weather.eventIntensity);
    const double eventMovementPenalty = weather.activeEvent == SurfaceWorldEventType::None ? 0.0
                                 : (weather.activeEvent == SurfaceWorldEventType::DustSquall ? 0.32 + 0.40 * weather.eventIntensity
                                                                                          : weather.activeEvent == SurfaceWorldEventType::GeomagneticPulse
                                                                                                ? 0.12 + 0.20 * weather.eventIntensity
                                                                                                : -(0.03 + 0.10 * weather.eventIntensity));
    const double eventCreatureMultiplier = weather.activeEvent == SurfaceWorldEventType::None ? 1.0
                                   : (weather.activeEvent == SurfaceWorldEventType::DustSquall ? 0.8
                                                                                           : (weather.activeEvent == SurfaceWorldEventType::GeomagneticPulse ? 1.16 : 1.08));
    const double eventRadiationModifier = weather.activeEvent == SurfaceWorldEventType::GeomagneticPulse ? 0.10 + 0.36 * weather.eventIntensity : 0.0;
    const double eventLightBoost = weather.activeEvent == SurfaceWorldEventType::AuroraGlow ? (1.04 + 0.18 * weather.eventIntensity) : 1.0;

    const double stormVisibilityPenalty = weather.stormActive ? (0.30 + 0.55 * weather.stormIntensity) : 0.0;
    const double weatherPulse = hashTo01(worldX, worldY, planetSeed ^ 0xA1A1A1A1ULL ^ static_cast<u64>(weather.turn));
    const double radiationBase = (1.0 - dayLightBase) * 0.35 + 0.25 * std::sin(weatherPulse * kTau * 4.0) * 0.1 + 0.05;
    weather.lightMultiplier = clampUnitRange(
        diurnalLight * (1.0 - stormVisibilityPenalty * 0.55) * eventLightBoost * (1.0 - std::max(0.0, eventVisibilityPenalty)),
        0.10,
        1.7);
    weather.visibility = clampUnitRange((0.10 + 0.90 * dayLightBase) * (1.0 - stormVisibilityPenalty) * (1.0 - eventVisibilityPenalty), 0.05, 1.0);
    weather.creatureActivity = clampUnitRange(
        (0.25 + 0.65 * dayLightBase - 0.32 * stormVisibilityPenalty) * eventCreatureMultiplier,
        0.12,
        1.0);
    weather.movementMultiplier = clampUnitRange(
        0.90 + (1.0 - diurnalLight) * 0.42 + (stormVisibilityPenalty * 0.42) + eventMovementPenalty,
        0.55,
        1.65);
    weather.radiation = clampUnitRange(radiationBase + (stormVisibilityPenalty * 0.30) + eventRadiationModifier, 0.0, 0.92);
}

bool shouldCreatureEngage(const SurfaceWeatherState& weather, const Planet& planet, const Player& player, u64 seed, int creatureAggressionMemory) {
    double activity = std::clamp(weather.creatureActivity * weather.lightMultiplier, 0.05, 1.0);
    activity = std::clamp(activity * surfaceThreatAggroFactor(planet)
                             * surfaceReputationAggroFactor(player)
                             * creatureAggroMemoryAggroFactor(creatureAggressionMemory),
                         0.05,
                         1.0);
    if (weather.activeEvent == SurfaceWorldEventType::GeomagneticPulse) {
        activity = std::clamp(activity * (1.0 + 0.24 * weather.eventIntensity), 0.05, 1.0);
    } else if (weather.activeEvent == SurfaceWorldEventType::DustSquall) {
        activity = std::clamp(activity * (1.0 - 0.20 * weather.eventIntensity), 0.05, 1.0);
    } else if (weather.activeEvent == SurfaceWorldEventType::AuroraGlow) {
        activity = std::clamp(activity * (1.0 + 0.06 * weather.eventIntensity), 0.05, 1.0);
    }
    Dice rng(splitmix64(seed ^ static_cast<u64>(weather.turn) ^ 0xBADC0DEULL));
    return rng.nextInt(0, 999) < static_cast<int>(std::round(activity * 1000.0));
}

namespace {

constexpr int kCreatureSenseRadius = 4;
constexpr int kCreatureAggroRadius = 3;
constexpr int kCreatureRetreatRadius = 6;
constexpr int kCreaturePatrolRadius = 2;
constexpr int kCreatureRetreatTimer = 6;
constexpr int kCreatureAggroTimer = 6;
constexpr int kCreatureReactiveTimer = 3;
constexpr int kCreaturePatrolTurn = 2;

inline int manhattanDistance(int x1, int y1, int x2, int y2) {
    return std::abs(x1 - x2) + std::abs(y1 - y2);
}

inline bool creatureCanStand(const Planet& planet, int wx, int wy) {
    const Tile& tile = planet.tileAt(wx, wy);
    return tile.walkable;
}

inline void rotatePatrolDirection(CreatureInstance& creature, int wx, int wy, int px, int py) {
    const u64 seed = splitmix64(creature.aiSeed ^ static_cast<u64>(wx * 31ULL + wy * 17ULL) ^ static_cast<u64>(px * 11ULL + py * 7ULL));
    Dice rng(seed);
    creature.movementDir = static_cast<std::uint32_t>(rng.nextInt(0, 3));
    creature.behaviorTimer = std::max(1, kCreaturePatrolTurn + static_cast<int>(rng.nextInt(0, 2)));
}

inline void cardinalsFromIndex(int direction, int& dx, int& dy) {
    switch (direction & 3) {
        case 0:
            dx = 1;
            dy = 0;
            break;
        case 1:
            dx = -1;
            dy = 0;
            break;
        case 2:
            dx = 0;
            dy = 1;
            break;
        default:
            dx = 0;
            dy = -1;
            break;
    }
}

inline bool shouldRetreat(const CreatureInstance& creature, const Player& player, const SurfaceWeatherState* weather) {
    const int dist = manhattanDistance(creature.x, creature.y, player.x, player.y);
    if (dist >= kCreatureRetreatRadius) {
        return false;
    }
    if (weather == nullptr) {
        return dist > kCreatureSenseRadius;
    }
    if (weather->stormActive && weather->stormIntensity > 0.68 && dist <= kCreatureRetreatRadius) {
        return true;
    }
    if (weather->radiation > 0.72 && dist <= kCreatureAggroRadius + 1) {
        return true;
    }
    return creature.aggression <= 10 && dist > kCreatureAggroRadius;
}

inline bool addCreatureBack(Planet& planet, const CreatureInstance& creature) {
    if (planet.addCreatureAt(creature.x, creature.y, creature)) {
        return true;
    }
    return false;
}

inline bool placeOrKeep(Planet& planet, const CreatureInstance& creature, bool canOccupyPlayer, const Player& player) {
    const int tx = creature.x;
    const int ty = creature.y;
    if (!creatureCanStand(planet, tx, ty)) {
        return false;
    }
    if (!canOccupyPlayer && tx == player.x && ty == player.y) {
        return false;
    }
    if (planet.hasCreatureAt(tx, ty)) {
        return false;
    }
    return planet.addCreatureAt(tx, ty, creature);
}

inline bool moveCreatureTowardPlayer(Planet& planet,
                                    const Player& player,
                                    const CreatureInstance& source,
                                    bool canOccupyPlayer) {
    const int dxSign = (player.x > source.x) ? 1 : (player.x < source.x ? -1 : 0);
    const int dySign = (player.y > source.y) ? 1 : (player.y < source.y ? -1 : 0);
    const int dxA = dxSign;
    const int dyA = dySign;
    CreatureInstance step = source;
    const int tx1 = step.x + dxA;
    const int ty1 = step.y;
    step.x = tx1;
    step.y = ty1;
    if (placeOrKeep(planet, step, canOccupyPlayer, player)) {
        return true;
    }
    step.x = source.x + 0;
    step.y = source.y + dyA;
    if (placeOrKeep(planet, step, canOccupyPlayer, player)) {
        return true;
    }
    step.x = source.x + dxA;
    step.y = source.y + dyA;
    if (placeOrKeep(planet, step, canOccupyPlayer, player)) {
        return true;
    }
    int odx = 0;
    int ody = 0;
    cardinalsFromIndex(static_cast<int>(source.movementDir), odx, ody);
    step.x = source.x + odx;
    step.y = source.y + ody;
    if (placeOrKeep(planet, step, canOccupyPlayer, player)) {
        return true;
    }
    return false;
}

inline bool moveCreatureAwayFromPlayer(Planet& planet, const Player& player, const CreatureInstance& source) {
    const int dxSign = (player.x >= source.x) ? -1 : 1;
    const int dySign = (player.y >= source.y) ? -1 : 1;
    CreatureInstance step = source;
    step.x = source.x + dxSign;
    step.y = source.y;
    if (placeOrKeep(planet, step, false, player)) {
        return true;
    }
    step.x = source.x;
    step.y = source.y + dySign;
    if (placeOrKeep(planet, step, false, player)) {
        return true;
    }
    int odx = 0;
    int ody = 0;
    cardinalsFromIndex(static_cast<int>((source.movementDir + 2) % 4), odx, ody);
    step.x = source.x + odx;
    step.y = source.y + ody;
    if (placeOrKeep(planet, step, false, player)) {
        return true;
    }
    return false;
}

inline bool moveCreaturePatrol(Planet& planet, const Player& player, CreatureInstance& creature) {
    if (creature.behaviorTimer > 0) {
        --creature.behaviorTimer;
        return true;
    }
    rotatePatrolDirection(creature, creature.x, creature.y, player.x, player.y);
    const int patrolDistance = manhattanDistance(creature.x, creature.y, player.x, player.y);
    int odx = 0;
    int ody = 0;
    if (patrolDistance > kCreaturePatrolRadius * 2) {
        creature.behaviorState = CreatureBehaviorState::Reactive;
        return true;
    }
    cardinalsFromIndex(static_cast<int>(creature.movementDir), odx, ody);
    CreatureInstance step = creature;
    step.x = creature.x + odx;
    step.y = creature.y + ody;
    return placeOrKeep(planet, step, false, player);
}

} // namespace

void updateSurfaceCreatures(Planet& planet, const Player& player, const SurfaceWeatherState* weather) {
    std::vector<CreatureInstance> movedCreatures;
    movedCreatures.reserve(32);
    const int px = player.x;
    const int py = player.y;
    for (int y = py - kCreatureSenseRadius; y <= py + kCreatureSenseRadius; ++y) {
        for (int x = px - kCreatureSenseRadius; x <= px + kCreatureSenseRadius; ++x) {
            if (planet.hasCreatureAt(x, y)) {
                CreatureInstance creature;
                if (planet.popCreatureAt(x, y, creature)) {
                    movedCreatures.push_back(creature);
                }
            }
        }
    }

    for (auto& creature : movedCreatures) {
        creature.aggression = std::max(kCreatureAggroMemoryMin, creature.aggression - kCreatureAggroMemoryDecayPerTick);
        const int distance = manhattanDistance(creature.x, creature.y, px, py);
        const int originalDistance = distance;
        const bool playerVisible = weather == nullptr ? distance <= 3 : (distance <= kCreatureAggroRadius && weather->visibility > 0.35);
        if (!creatureCanStand(planet, creature.x, creature.y)) {
            addCreatureBack(planet, creature);
            continue;
        }

        if (shouldRetreat(creature, player, weather)) {
            creature.behaviorState = CreatureBehaviorState::Retreat;
        } else if (playerVisible && weather != nullptr
                       && shouldCreatureEngage(*weather,
                                               planet,
                                               player,
                                               creature.aiSeed ^ static_cast<u64>(px * 17ULL + py + static_cast<u64>(distance * 19ULL)),
                                               creature.aggression)) {
            creature.behaviorState = CreatureBehaviorState::Aggressive;
            creature.behaviorTimer = 8;
            creature.aggression = std::min(100, creature.aggression + 30);
        } else if (playerVisible && creature.behaviorState == CreatureBehaviorState::Patrol) {
            if (distance <= kCreatureAggroRadius) {
                creature.behaviorState = CreatureBehaviorState::Reactive;
                creature.behaviorTimer = 2;
            }
        }

        switch (creature.behaviorState) {
            case CreatureBehaviorState::Retreat: {
                --creature.behaviorTimer;
                const bool moved = moveCreatureAwayFromPlayer(planet, player, creature);
                if (moved) {
                    creature.aggression = std::max(0, creature.aggression - 12);
                } else {
                    addCreatureBack(planet, creature);
                }
                if (originalDistance >= kCreatureRetreatRadius) {
                    creature.behaviorState = CreatureBehaviorState::Patrol;
                    creature.behaviorTimer = kCreaturePatrolTurn;
                } else if (creature.behaviorTimer <= 0) {
                    creature.behaviorState = CreatureBehaviorState::Reactive;
                }
                break;
            }
            case CreatureBehaviorState::Aggressive: {
                const bool moved = moveCreatureTowardPlayer(planet, player, creature, true);
                if (!moved) {
                    addCreatureBack(planet, creature);
                } else {
                    creature.behaviorTimer = std::max(creature.behaviorTimer, kCreatureAggroTimer);
                }
                --creature.behaviorTimer;
                if (creature.behaviorTimer <= 0) {
                    creature.behaviorState = CreatureBehaviorState::Retreat;
                    creature.behaviorTimer = kCreatureRetreatTimer;
                } else if (originalDistance > kCreatureRetreatRadius) {
                    creature.behaviorState = CreatureBehaviorState::Patrol;
                    creature.behaviorTimer = kCreaturePatrolTurn;
                }
                break;
            }
            case CreatureBehaviorState::Reactive: {
                if (distance > kCreatureAggroRadius + 1) {
                    creature.behaviorState = CreatureBehaviorState::Patrol;
                    creature.behaviorTimer = kCreaturePatrolTurn;
                } else if (playerVisible && weather != nullptr
                           && shouldCreatureEngage(*weather,
                                                  planet,
                                                  player,
                                                  creature.aiSeed ^ static_cast<u64>(px + py + 3ULL),
                                                  creature.aggression)) {
                    creature.behaviorState = CreatureBehaviorState::Aggressive;
                    creature.behaviorTimer = kCreatureAggroTimer;
                } else if (creature.behaviorTimer > 0) {
                    --creature.behaviorTimer;
                } else {
                    creature.behaviorState = CreatureBehaviorState::Patrol;
                    creature.behaviorTimer = kCreaturePatrolTurn;
                }
                if (creature.behaviorTimer <= 0) {
                    creature.behaviorTimer = 1;
                }
                addCreatureBack(planet, creature);
                break;
            }
            case CreatureBehaviorState::Patrol:
            default: {
                bool moved = moveCreaturePatrol(planet, player, creature);
                if (!moved) {
                    addCreatureBack(planet, creature);
                }
                if (!playerVisible && distance > kCreaturePatrolRadius * 2) {
                    creature.behaviorState = CreatureBehaviorState::Patrol;
                }
                if (distance <= kCreatureAggroRadius && playerVisible) {
                    creature.behaviorState = CreatureBehaviorState::Reactive;
                    creature.behaviorTimer = kCreatureReactiveTimer;
                }
                break;
            }
        }
    }
}

void visitStation(const SpaceStation& station, Inventory& inv, Player& player, std::vector<Mission>& activeMissions, int systemX, int systemY) {
    int standing = stationStandingForPlayer(player, systemX, systemY);
    std::cout << "\n=== STATION: " << station.name << " ===\n";
    std::cout << "Your credits: " << inv.credits() << "\n";
    std::cout << "Fuel: " << player.fuel << "/" << player.maxFuel << " | HP: " << player.hp << "/" << player.maxHp << "\n";

    while (true) {
        standing = stationStandingForPlayer(player, systemX, systemY);
        printStationMenu(station, activeMissions, inv, standing);
        std::cout << "Station> ";
        std::string cmd;
        std::getline(std::cin, cmd);
        if (cmd.empty()) {
            continue;
        }
        const command_layer::ParsedCommand parsed = command_layer::parseCommand(command_layer::Context::Station, cmd);
        if (parsed.action == command_layer::Action::Unknown) {
            std::cout << "Unknown station command.\n";
            continue;
        }
        switch (parsed.action) {
        case command_layer::Action::ReturnToGalaxy:
            return;
        case command_layer::Action::Quit:
            return;
        case command_layer::Action::Inventory:
            inv.print();
            continue;
        case command_layer::Action::Help:
            std::cout << "Station commands: " << command_layer::shortHelp(command_layer::Context::Station) << "\n";
            continue;
        case command_layer::Action::StationBuy: {
            const int idx = parsed.value;
            const int offerIndex = idx - 1;
            if (offerIndex < 0 || offerIndex >= static_cast<int>(station.buyOffers.size())) {
                std::cout << "Invalid buy offer.\n";
                continue;
            }
            const auto& offer = station.buyOffers[static_cast<std::size_t>(offerIndex)];
            const int cost = stationFactionBuyPrice(offer.buyPrice, standing);
            if (inv.credits() < cost) {
                std::cout << "Not enough credits to buy " << offer.item << ".\n";
                continue;
            }
            inv.addCredits(-cost);
            const u64 buySeed = splitmix64(inv.count(offer.item) + 1ULL + static_cast<u64>(idx));
            inv.add(stationTradeGood(offer.item, buySeed));
            std::cout << "Bought " << offer.item << " for " << cost << " credits.\n";
            continue;
        }
        case command_layer::Action::StationSell: {
            const int idx = parsed.value;
            const int offerIndex = idx - 1;
            if (offerIndex < 0 || offerIndex >= static_cast<int>(station.buyOffers.size())) {
                std::cout << "Invalid sell offer.\n";
                continue;
            }
            const auto& offer = station.buyOffers[static_cast<std::size_t>(offerIndex)];
            if (inv.count(offer.item) <= 0) {
                std::cout << "You do not have " << offer.item << " to sell.\n";
                continue;
            }
            if (!inv.consumeExact(offer.item, 1)) {
                std::cout << "You do not have " << offer.item << " to sell.\n";
                continue;
            }
            const int payout = stationFactionSellPrice(offer.sellPrice, standing);
            inv.addCredits(payout);
            std::cout << "Sold " << offer.item << " for " << payout << " credits.\n";
            continue;
        }
        case command_layer::Action::StationAcceptMission: {
            const int missionIndex = parsed.value - 1;
            if (missionIndex < 0 || missionIndex >= static_cast<int>(station.missionOffers.size())) {
                std::cout << "Invalid mission.\n";
                continue;
            }
            const auto& mission = station.missionOffers[static_cast<std::size_t>(missionIndex)];
            if (hasMissionId(activeMissions, mission.id)) {
                std::cout << "Mission already active.\n";
                continue;
            }
            activeMissions.push_back(mission);
            std::cout << "Accepted mission: " << mission.title << "\n";
            continue;
        }
        case command_layer::Action::StationCompleteMission:
            if (completeMissionAtStation(activeMissions, inv, player, parsed.value - 1, systemX, systemY)) {
                std::cout << "Mission removed from board and rewarded.\n";
            }
            continue;
        default:
            std::cout << "Unknown station command.\n";
            continue;
        }
    }
}

void printGalaxyView(int shipX, int shipY, const Player& player, const StarSystem& current, const std::vector<StarSystem>& nearby) {
    std::cout << "\n=== GALAXY ===\n";
    std::cout << "Ship Position: (" << shipX << ", " << shipY << ")\n";
    std::cout << "Current System: " << current.name << " [" << current.starClass << "] at (" << current.sx << ", " << current.sy << ")\n";
    std::cout << "Fuel: " << player.fuel << "/" << player.maxFuel << "\n";
    std::cout << "Local station: " << current.station.name << "\n";
    std::cout << "Choose a nearby system (1-9) to jump to:\n";
    for (std::size_t i = 0; i < nearby.size(); ++i) {
        const auto& s = nearby[i];
        const int cost = jumpCost(shipX, shipY, s.sx, s.sy);
        std::cout << (i + 1) << ") " << s.name << " at (" << s.sx << ", " << s.sy << ") - "
                  << s.starClass << " / " << s.planets.size() << " planets"
                  << " | fuel " << cost << "\n";
    }
    std::cout << "Commands: [1-9] jump, [f] refuel, [save] save, [load] load, [x] quit, [h] help, [r] redraw\n";
}

void printPlanetList(const StarSystem& sys) {
    std::cout << "\n=== PLANETS IN SYSTEM " << sys.name << " ===\n";
    for (std::size_t i = 0; i < sys.planets.size(); ++i) {
        const auto& p = sys.planets[i];
        std::cout << (i + 1) << ") " << p.name << " | biome: " << p.biome << " | radius: " << p.radius << "\n";
    }
    std::cout << "System station: " << sys.station.name << "\n";
    std::cout << "Type 1-" << sys.planets.size() << " to land, [t] station, [b] return to galaxy, [x] quit.\n";
}

void renderSurface(const Planet& planet,
                  const Player& player,
                  SurfaceRenderMode mode,
                  SurfaceTerrainPassMode terrainPassMode,
                  SurfaceRenderProfile* profiling,
                  const SurfaceWeatherState* weather) {
    if (profiling != nullptr) {
        *profiling = SurfaceRenderProfile{};
    }
    const auto frameStart = std::chrono::high_resolution_clock::now();
    const SurfaceRenderContext context = buildSurfaceRenderContext(planet, player, mode, terrainPassMode, profiling, weather);
    const SurfaceFrame& frame = context.frame;
    if (mode == SurfaceRenderMode::ProceduralGraphics) {
        renderSurfaceGraphics(planet, player, frame, profiling);
    } else {
        renderSurfaceAscii(planet, player, frame, profiling);
    }
    if (profiling != nullptr) {
        profiling->frameTimeMs = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - frameStart).count();
        profiling->tileRenderCount = context.tileCount;
    }
}

std::vector<SurfacePixel> buildSurfaceRenderFrame(const Planet& planet,
                                                 const Player& player,
                                                 SurfaceRenderMode mode,
                                                 SurfaceTerrainPassMode terrainPassMode,
                                                 SurfaceRenderProfile* profiling,
                                                 const SurfaceWeatherState* weather) {
    const SurfaceRenderContext context = buildSurfaceRenderContext(planet, player, mode, terrainPassMode, profiling, weather);
    return context.frame.pixels;
}

namespace {

constexpr int kSaveFormatVersion = 6;
constexpr int kMinSupportedSaveVersion = 1;
constexpr std::size_t kMaxMissionsPerSave = 256;
constexpr std::size_t kMaxItemsPerSave = 512;
constexpr std::size_t kMaxExploredPerSave = 12000;
constexpr std::size_t kMaxStationStandingsPerSave = MAX_STATION_STANDING_ENTRIES;

inline int clampPositiveInt(int value, int fallback, int minValue = 0) {
    if (value < minValue) {
        return fallback;
    }
    return value;
}

inline int parseVersionToken(const std::string& token, bool& parsed) {
    parsed = false;
    if (token.empty()) {
        return -1;
    }
    std::string normalized = token;
    if (!normalized.empty() && (normalized[0] == 'v' || normalized[0] == 'V')) {
        normalized = normalized.substr(1);
    }
    if (normalized.empty()) {
        return -1;
    }
    int value = 0;
    bool hasDigits = false;
    for (char c : normalized) {
        if (c < '0' || c > '9') {
            return -1;
        }
        hasDigits = true;
        value = value * 10 + (c - '0');
    }
    parsed = hasDigits;
    return value;
}

struct SaveHeaderInfo {
    int version = 0;
    bool hasHeader = false;
    std::string firstDataLine;
};

inline bool isLegacySaveLineKey(const std::string& key) {
    return key == "seed"
        || key == "ship"
        || key == "player"
        || key == "state"
        || key == "station_standings"
        || key == "station_standing"
        || key == "surface"
        || key == "threat"
        || key == "explored_count"
        || key == "explored"
        || key == "missions"
        || key == "mission"
        || key == "items"
        || key == "item"
        || key == "credits";
}

inline SaveHeaderInfo parseSaveHeaderOrFirstDataLine(const std::string& firstLine) {
    std::istringstream headerStream(firstLine);
    std::string magic;
    if (!(headerStream >> magic)) {
        return {0, false, {}};
    }
    if (magic == "STARBOUND_SAVE") {
        std::string token;
        if (!(headerStream >> token)) {
            return {kMinSupportedSaveVersion, true, {}};
        }
        bool parsed = false;
        const int version = parseVersionToken(token, parsed);
        if (!parsed || version <= 0) {
            return {0, false, {}};
        }
        return {version, true, {}};
    }
    if (isLegacySaveLineKey(magic)) {
        return {kMinSupportedSaveVersion, false, firstLine};
    }
    return {0, false, firstLine};
}

struct SaveLoadSummary {
    int sourceVersion = kMinSupportedSaveVersion;
    bool migrated = false;
    bool repaired = false;
    bool malformed = false;
    bool unknownFields = false;
    bool sawSeed = false;
    bool sawPlayer = false;
    bool sawSurface = false;
    bool sawExploredCount = false;
    std::vector<int> migrations;
    std::vector<std::string> repairNotes;
};

inline void noteRepair(SaveLoadSummary& summary, const std::string& note) {
    summary.repaired = true;
    summary.repairNotes.push_back(note);
}

inline bool parseBoundedCount(std::istringstream& iss,
                             const char* keyName,
                             std::size_t hardLimit,
                             std::size_t& out,
                             SaveLoadSummary& summary) {
    std::size_t parsed = 0;
    if (!(iss >> parsed)) {
        summary.malformed = true;
        noteRepair(summary, std::string(keyName) + " count was malformed; list will be skipped.");
        return false;
    }
    if (parsed > hardLimit) {
        summary.malformed = true;
        noteRepair(summary, std::string(keyName) + " count " + std::to_string(parsed)
                               + " exceeded limit " + std::to_string(hardLimit)
                               + " and was capped.");
        out = hardLimit;
        return true;
    }
    out = parsed;
    return true;
}

inline void normalizeSaveVersionsAndMigratePlayer(Player& player, SaveLoadSummary& summary) {
    while (summary.sourceVersion < kSaveFormatVersion) {
        if (summary.sourceVersion == 1) {
            // Legacy schema did not persist module progression values.
            player.toolRigLevel = 0;
            player.oxygenRigLevel = 0;
            player.scannerRigLevel = 0;
            summary.migrations.push_back(13);
            noteRepair(summary, "Migrating v1 -> v2: implicit default progression slots.");
            ++summary.sourceVersion;
            continue;
        }
        if (summary.sourceVersion == 2) {
            // Reserved migration point for any early schema shape edits.
            summary.migrations.push_back(24);
            noteRepair(summary, "Migrating v2 -> v3: no-op schema forward-compatibility step.");
            ++summary.sourceVersion;
            continue;
        }
        if (summary.sourceVersion == 3) {
            player.toolRigLevel = clampModuleLevel(player.toolRigLevel, MAX_TOOL_RIG_LEVEL);
            player.oxygenRigLevel = clampModuleLevel(player.oxygenRigLevel, MAX_OXYGEN_RIG_LEVEL);
            player.scannerRigLevel = clampModuleLevel(player.scannerRigLevel, MAX_SCANNER_RIG_LEVEL);
            player.maxOxygen = maxOxygenForRig(player);
            summary.migrations.push_back(34);
            noteRepair(summary, "Migrating v3 -> v4: added module progression state + recomputed oxygen max.");
            ++summary.sourceVersion;
            continue;
        }
        if (summary.sourceVersion == 4) {
            player.surfaceReputation = 0;
            summary.migrations.push_back(45);
            noteRepair(summary, "Migrating v4 -> v5: initialized surface reputation memory.");
            ++summary.sourceVersion;
            continue;
        }
        if (summary.sourceVersion == 5) {
            player.stationStandings.clear();
            summary.migrations.push_back(56);
            noteRepair(summary, "Migrating v5 -> v6: initialized station standing records.");
            ++summary.sourceVersion;
            continue;
        }
        break;
    }
}

inline void printSaveLoadSummary(const SaveLoadSummary& summary, int saveVersion) {
    if (!summary.repaired && summary.migrations.empty()) {
        return;
    }
    std::cout << "[save-load] source v" << saveVersion << " -> v" << kSaveFormatVersion;
    if (summary.migrated || summary.unknownFields || summary.malformed) {
        if (summary.migrated) {
            std::cout << " (upgraded)";
        }
        if (summary.unknownFields) {
            std::cout << " (unknown fields)";
        }
        if (summary.malformed) {
            std::cout << " (repaired)";
        }
    }
    std::cout << "\n";
    for (const auto& note : summary.repairNotes) {
        std::cout << "  - " << note << "\n";
    }
}

inline void sanitizePlayerState(Player& player) {
    const Player defaults;
    player.toolRigLevel = clampModuleLevel(player.toolRigLevel, MAX_TOOL_RIG_LEVEL);
    player.oxygenRigLevel = clampModuleLevel(player.oxygenRigLevel, MAX_OXYGEN_RIG_LEVEL);
    player.scannerRigLevel = clampModuleLevel(player.scannerRigLevel, MAX_SCANNER_RIG_LEVEL);

    player.maxHp = clampPositiveInt(player.maxHp, defaults.maxHp, 1);
    player.maxFuel = clampPositiveInt(player.maxFuel, START_FUEL, 1);
    player.surfaceReputation = normalizeSurfaceReputation(player.surfaceReputation);

    const int oxygenCap = maxOxygenForRig(player);
    player.maxOxygen = oxygenCap;
    if (player.stationStandings.size() > MAX_STATION_STANDING_ENTRIES) {
        player.stationStandings.resize(MAX_STATION_STANDING_ENTRIES);
    }
    for (auto& standing : player.stationStandings) {
        standing.standing = clampStationReputation(standing.standing);
    }

    player.hp = std::clamp(player.hp, 0, player.maxHp);
    player.oxygen = std::clamp(player.oxygen, 0, player.maxOxygen);
    player.fuel = std::clamp(player.fuel, 0, player.maxFuel);
}

inline void sanitizeMission(Mission& mission) {
    mission.id = std::max(0, mission.id);
    mission.rewardCredits = std::max(0, mission.rewardCredits);
    mission.rewardFuel = std::max(0, mission.rewardFuel);
    mission.targetCount = std::max(0, mission.targetCount);
}

inline void sanitizeLoot(Loot& item) {
    item.qty = std::max(0, item.qty);
    item.atk = std::max(0, item.atk);
    item.def = std::max(0, item.def);
    item.value = std::max(0, item.value);
    item.heal = std::max(0, item.heal);
    item.oxygen = std::max(0, item.oxygen);
}

inline void dedupeStationStandings(std::vector<StationStandingRecord>& standings) {
    if (standings.empty()) {
        return;
    }
    std::vector<StationStandingRecord> deduped;
    deduped.reserve(standings.size());
    for (auto& standing : standings) {
        bool merged = false;
        for (auto& existing : deduped) {
            if (existing.systemX == standing.systemX && existing.systemY == standing.systemY) {
                existing.standing = clampStationReputation(standing.standing);
                merged = true;
                break;
            }
        }
        if (merged) {
            continue;
        }
        deduped.push_back(standing);
        if (deduped.size() >= MAX_STATION_STANDING_ENTRIES) {
            break;
        }
    }
    standings.swap(deduped);
}

inline void resetSurfaceDefaults(
    int& loadedSurfaceSystemX,
    int& loadedSurfaceSystemY,
    int& loadedSurfacePlanet,
    int& loadedSurfaceX,
    int& loadedSurfaceY,
    bool& loadedQuestComplete) {
    loadedSurfaceSystemX = 0;
    loadedSurfaceSystemY = 0;
    loadedSurfacePlanet = -1;
    loadedSurfaceX = 0;
    loadedSurfaceY = 0;
    loadedQuestComplete = false;
}

inline void normalizeCredits(long long credits, Inventory& loadedInventory, bool& malformed) {
    if (credits < 0) {
        malformed = true;
        credits = 0;
    }
    if (credits > static_cast<long long>(std::numeric_limits<int>::max())) {
        malformed = true;
        credits = std::numeric_limits<int>::max();
    }
    loadedInventory.addCredits(static_cast<int>(credits));
}

} // namespace

bool saveGame(const std::string& path,
              u64 seed,
              int shipX,
              int shipY,
              const Player& player,
              bool inSurface,
              int surfaceSystemX,
              int surfaceSystemY,
              int surfacePlanetIndex,
              const Inventory& inventory,
              bool surfaceQuestComplete,
              const std::vector<Mission>& activeMissions,
              const Planet* currentPlanet) {
    std::ofstream out(path, std::ios::trunc);
    if (!out) {
        std::cout << "Could not write save file at " << path << "\n";
        return false;
    }
    Player stablePlayer = player;
    sanitizePlayerState(stablePlayer);

    out << "STARBOUND_SAVE " << kSaveFormatVersion << "\n";
    out << "seed " << seed << "\n";
    out << "ship " << shipX << " " << shipY << "\n";
    out << "player " << stablePlayer.x << " " << stablePlayer.y << " "
        << stablePlayer.hp << " " << stablePlayer.maxHp << " "
        << stablePlayer.oxygen << " " << stablePlayer.maxOxygen << " "
        << stablePlayer.fuel << " " << stablePlayer.maxFuel << " "
        << stablePlayer.toolRigLevel << " " << stablePlayer.oxygenRigLevel << " " << stablePlayer.scannerRigLevel << " "
        << stablePlayer.surfaceReputation << "\n";
    out << "state " << (inSurface ? 1 : 0) << "\n";
    out << "surface " << surfaceSystemX << " " << surfaceSystemY << " "
        << surfacePlanetIndex << " " << player.x << " " << player.y << " "
        << (surfaceQuestComplete ? 1 : 0) << "\n";
    if (currentPlanet != nullptr) {
        out << "threat " << currentPlanet->surfaceThreatLevel() << " " << currentPlanet->surfaceThreatDecay() << "\n";
    } else {
        out << "threat 0 0\n";
    }
    out << "credits " << inventory.credits() << "\n";
    out << "station_standings " << stablePlayer.stationStandings.size() << "\n";
    for (const auto& standing : stablePlayer.stationStandings) {
        out << "station_standing "
            << standing.systemX << " "
            << standing.systemY << " "
            << standing.standing << "\n";
    }
    out << "missions " << activeMissions.size() << "\n";
    for (const auto& mission : activeMissions) {
        out << "mission "
            << mission.id << " "
            << mission.rewardCredits << " "
            << mission.rewardFuel << " "
            << mission.targetCount << " "
            << std::quoted(mission.title) << " "
            << std::quoted(mission.targetItem) << "\n";
    }
    out << "items " << inventory.items().size() << "\n";
    for (const auto& item : inventory.items()) {
        out << "item "
            << std::quoted(item.name) << " "
            << item.qty << " " << item.atk << " " << item.def << " "
            << item.value << " " << item.heal << " " << item.oxygen << "\n";
    }
    std::vector<std::pair<int, int>> exploredPoints;
    if (currentPlanet != nullptr) {
        exploredPoints = currentPlanet->discoveredTiles();
    }
    out << "explored_count " << exploredPoints.size() << "\n";
    for (const auto& point : exploredPoints) {
            out << "explored " << point.first << " " << point.second << "\n";
    }
    std::cout << "Game saved to " << path << "\n";
    return true;
}

bool loadGame(const std::string& path,
              u64& seed,
              int& shipX,
              int& shipY,
              Player& player,
              bool& inSurface,
              int& surfaceSystemX,
              int& surfaceSystemY,
              int& surfacePlanetIndex,
              bool& surfaceQuestComplete,
              Inventory& inventory,
              std::vector<Mission>& activeMissions,
              std::optional<Planet>& currentPlanet) {
    std::ifstream in(path);
    if (!in) {
        std::cout << "Save file not found at " << path << "\n";
        return false;
    }

    std::string firstLine;
    if (!std::getline(in, firstLine)) {
        std::cout << "Save file is empty.\n";
        return false;
    }
    const SaveHeaderInfo headerInfo = parseSaveHeaderOrFirstDataLine(firstLine);
    const int saveVersion = headerInfo.version;
    if (saveVersion == 0) {
        std::cout << "Save file is not recognized.\n";
        return false;
    }
    if (saveVersion < kMinSupportedSaveVersion || saveVersion > kSaveFormatVersion) {
        std::cout << "Unsupported save version: " << saveVersion << ".\n";
        return false;
    }
    if (saveVersion < kSaveFormatVersion) {
        std::cout << "Loading legacy save version " << saveVersion << ", applying migration rules.\n";
    }

    u64 loadedSeed = seed;
    int loadedShipX = shipX;
    int loadedShipY = shipY;
    Player loadedPlayer;
    bool loadedInSurface = false;
    int loadedSurfaceSystemX = 0;
    int loadedSurfaceSystemY = 0;
    int loadedSurfacePlanet = -1;
    int loadedSurfaceX = 0;
    int loadedSurfaceY = 0;
    bool loadedQuestComplete = false;
    int loadedSurfaceThreatLevel = 0;
    int loadedSurfaceThreatDecay = 0;
    std::vector<StationStandingRecord> loadedStandings;
    Inventory loadedInventory(0);
    std::vector<Mission> loadedMissions;
    std::vector<std::pair<int, int>> loadedExplored;
    bool sawSeed = false;
    bool sawPlayer = false;
    bool malformed = false;
    bool unknownFields = false;
    SaveLoadSummary summary;
    summary.sourceVersion = saveVersion;
    std::size_t missionBudget = kMaxMissionsPerSave;
    std::size_t itemBudget = kMaxItemsPerSave;
    std::size_t stationStandingBudget = kMaxStationStandingsPerSave;
    std::size_t missionLinesSeen = 0;
    std::size_t stationStandingLinesSeen = 0;
    std::size_t itemLinesSeen = 0;
    std::size_t exploredBudget = 0;
    std::size_t exploredLinesSeen = 0;
    bool sawExploredCount = false;

    const auto parseSaveLine = [&](const std::string& line) {
        if (line.empty()) {
            return;
        }
        std::istringstream iss(line);
        std::string key;
        if (!(iss >> key)) {
            return;
        }
        if (key == "seed") {
            long long parsedSeed = 0;
            if (iss >> parsedSeed) {
                if (parsedSeed < 0) {
                    summary.malformed = true;
                    malformed = true;
                    noteRepair(summary, "Negative seed detected; falling back to current runtime seed.");
                    loadedSeed = seed;
                } else {
                    loadedSeed = static_cast<u64>(parsedSeed);
                    sawSeed = true;
                    summary.sawSeed = true;
                }
            } else {
                summary.malformed = true;
                malformed = true;
                noteRepair(summary, "Malformed seed line; falling back to current runtime seed.");
                loadedSeed = seed;
            }
        } else if (key == "ship") {
            if (!(iss >> loadedShipX >> loadedShipY)) {
                malformed = true;
                summary.malformed = true;
                noteRepair(summary, "Malformed ship coordinates; preserving current location.");
            }
        } else if (key == "player") {
            if (saveVersion >= 5 && (iss >> loadedPlayer.x >> loadedPlayer.y >> loadedPlayer.hp >> loadedPlayer.maxHp
                >> loadedPlayer.oxygen >> loadedPlayer.maxOxygen >> loadedPlayer.fuel >> loadedPlayer.maxFuel
                >> loadedPlayer.toolRigLevel >> loadedPlayer.oxygenRigLevel >> loadedPlayer.scannerRigLevel >> loadedPlayer.surfaceReputation)) {
                sawPlayer = true;
                summary.sawPlayer = true;
                sanitizePlayerState(loadedPlayer);
            } else if (saveVersion < 5 && (iss >> loadedPlayer.x >> loadedPlayer.y >> loadedPlayer.hp >> loadedPlayer.maxHp
                >> loadedPlayer.oxygen >> loadedPlayer.maxOxygen >> loadedPlayer.fuel >> loadedPlayer.maxFuel
                >> loadedPlayer.toolRigLevel >> loadedPlayer.oxygenRigLevel >> loadedPlayer.scannerRigLevel)) {
                loadedPlayer.surfaceReputation = 0;
                sanitizePlayerState(loadedPlayer);
                sawPlayer = true;
                summary.sawPlayer = true;
                noteRepair(summary, "Legacy player schema mapped: surface reputation defaulted to 0.");
            } else if (saveVersion < 4 && (iss >> loadedPlayer.x >> loadedPlayer.y >> loadedPlayer.hp >> loadedPlayer.maxHp
                >> loadedPlayer.oxygen >> loadedPlayer.maxOxygen >> loadedPlayer.fuel >> loadedPlayer.maxFuel)) {
                loadedPlayer.toolRigLevel = 0;
                loadedPlayer.oxygenRigLevel = 0;
                loadedPlayer.scannerRigLevel = 0;
                loadedPlayer.surfaceReputation = 0;
                sanitizePlayerState(loadedPlayer);
                sawPlayer = true;
                summary.sawPlayer = true;
                noteRepair(summary, "Legacy player schema mapped: progression fields defaulted to 0.");
            } else {
                malformed = true;
                summary.malformed = true;
                noteRepair(summary, "Malformed player block; repaired with safe defaults.");
                loadedPlayer = Player();
                sanitizePlayerState(loadedPlayer);
            }
        } else if (key == "state") {
            int flag = 0;
            if (iss >> flag) {
                loadedInSurface = flag != 0;
            } else {
                malformed = true;
                summary.malformed = true;
                noteRepair(summary, "Malformed state flag; surface flag forced false.");
                loadedInSurface = false;
            }
        } else if (key == "station_standings") {
            if (parseBoundedCount(iss, "station_standings", kMaxStationStandingsPerSave, stationStandingBudget, summary)) {
                stationStandingLinesSeen = 0;
                loadedStandings.clear();
                loadedStandings.reserve(stationStandingBudget);
            } else {
                malformed = true;
                summary.malformed = true;
                stationStandingBudget = 0;
            }
        } else if (key == "station_standing") {
            StationStandingRecord record;
            if (iss >> record.systemX >> record.systemY >> record.standing) {
                ++stationStandingLinesSeen;
                if (stationStandingLinesSeen <= stationStandingBudget) {
                    record.standing = clampStationReputation(record.standing);
                    loadedStandings.push_back(record);
                } else {
                    malformed = true;
                    summary.malformed = true;
                    noteRepair(summary, "Station standing count exceeded declared quota; extras dropped.");
                }
            } else {
                malformed = true;
                summary.malformed = true;
                noteRepair(summary, "Malformed station standing record.");
            }
        } else if (key == "surface") {
            summary.sawSurface = true;
            iss >> loadedSurfaceSystemX >> loadedSurfaceSystemY
                >> loadedSurfacePlanet >> loadedSurfaceX >> loadedSurfaceY >> loadedQuestComplete;
            if (!iss) {
                malformed = true;
                summary.malformed = true;
                noteRepair(summary, "Malformed surface block; using defaults.");
                resetSurfaceDefaults(
                    loadedSurfaceSystemX,
                    loadedSurfaceSystemY,
                    loadedSurfacePlanet,
                    loadedSurfaceX,
                    loadedSurfaceY,
                    loadedQuestComplete);
            }
        } else if (key == "threat") {
            if (iss >> loadedSurfaceThreatLevel >> loadedSurfaceThreatDecay) {
                loadedSurfaceThreatLevel = std::clamp(loadedSurfaceThreatLevel, 0, 140);
                loadedSurfaceThreatDecay = std::clamp(loadedSurfaceThreatDecay, 0, 40);
            } else {
                malformed = true;
                summary.malformed = true;
                noteRepair(summary, "Malformed threat block; threat forced to zero.");
                loadedSurfaceThreatLevel = 0;
                loadedSurfaceThreatDecay = 0;
            }
        } else if (key == "missions") {
            if (parseBoundedCount(iss, "missions", kMaxMissionsPerSave, missionBudget, summary)) {
                missionLinesSeen = 0;
                loadedMissions.clear();
                loadedMissions.reserve(missionBudget);
            } else {
                malformed = true;
                summary.malformed = true;
                missionBudget = 0;
            }
        } else if (key == "explored_count") {
            if (parseBoundedCount(iss, "explored", kMaxExploredPerSave, exploredBudget, summary)) {
                exploredLinesSeen = 0;
                loadedExplored.clear();
                loadedExplored.reserve(exploredBudget);
                sawExploredCount = true;
                summary.sawExploredCount = true;
            } else {
                malformed = true;
                summary.malformed = true;
                exploredBudget = 0;
            }
        } else if (key == "explored") {
            int wx = 0;
            int wy = 0;
            if (iss >> wx >> wy) {
                ++exploredLinesSeen;
                if (exploredLinesSeen <= exploredBudget) {
                    loadedExplored.push_back({wx, wy});
                } else {
                    malformed = true;
                    summary.malformed = true;
                    summary.repairNotes.push_back("Explored coordinates exceeded declared count; extras dropped.");
                }
            } else {
                malformed = true;
                summary.malformed = true;
                noteRepair(summary, "Malformed explored coordinate entry.");
            }
        } else if (key == "mission") {
            Mission mission;
            if (iss >> mission.id >> mission.rewardCredits >> mission.rewardFuel >> mission.targetCount
                >> std::quoted(mission.title) >> std::quoted(mission.targetItem)) {
                ++missionLinesSeen;
                if (missionLinesSeen <= missionBudget) {
                    sanitizeMission(mission);
                    loadedMissions.push_back(mission);
                } else {
                    malformed = true;
                    summary.malformed = true;
                    noteRepair(summary, "Mission count exceeded declared quota; extras dropped.");
                }
            } else {
                malformed = true;
                summary.malformed = true;
                noteRepair(summary, "Malformed mission record.");
            }
        } else if (key == "items") {
            if (parseBoundedCount(iss, "items", kMaxItemsPerSave, itemBudget, summary)) {
                itemLinesSeen = 0;
            } else {
                malformed = true;
                summary.malformed = true;
                itemBudget = 0;
            }
        } else if (key == "item") {
            Loot item;
            if (iss >> std::quoted(item.name) >> item.qty >> item.atk >> item.def >> item.value >> item.heal >> item.oxygen) {
                ++itemLinesSeen;
                if (itemLinesSeen <= itemBudget) {
                    sanitizeLoot(item);
                    loadedInventory.add(item);
                } else {
                    malformed = true;
                    summary.malformed = true;
                    noteRepair(summary, "Item count exceeded declared quota; extras dropped.");
                }
            } else {
                malformed = true;
                summary.malformed = true;
                noteRepair(summary, "Malformed inventory item record.");
            }
        } else if (key == "credits") {
            long long credits = 0;
            if (iss >> credits) {
                normalizeCredits(credits, loadedInventory, malformed);
            } else {
                malformed = true;
                summary.malformed = true;
                noteRepair(summary, "Malformed credit entry; reset to a safe value.");
            }
        } else {
            unknownFields = true;
            summary.unknownFields = true;
            noteRepair(summary, "Unknown save field ignored: " + key);
        }
    };

    std::string line;
    if (!headerInfo.hasHeader) {
        parseSaveLine(headerInfo.firstDataLine);
    }
    while (std::getline(in, line)) {
        parseSaveLine(line);
    }
    if (!sawExploredCount && !loadedExplored.empty()) {
        loadedExplored.clear();
        noteRepair(summary, "Explored list appeared before a count declaration; list was ignored.");
        summary.malformed = true;
    }
    if (!loadedStandings.empty()) {
        dedupeStationStandings(loadedStandings);
    }
    loadedPlayer.stationStandings = loadedStandings;

    if (saveVersion == 1 && !sawSeed) {
        loadedSeed = seed;
    }
    if (saveVersion == 1 && !sawPlayer) {
        loadedPlayer = Player();
    }
    if (loadedInSurface && !summary.sawSurface) {
        loadedInSurface = false;
        noteRepair(summary, "Surface state requested but missing surface block; forcing surface=false.");
        summary.malformed = true;
    }

    normalizeSaveVersionsAndMigratePlayer(loadedPlayer, summary);
    sanitizePlayerState(loadedPlayer);
    if (!sawSeed && !sawPlayer) {
        // If both core blocks are missing, the file is likely malformed and should not be trusted.
        std::cout << "Save file is malformed: seed and player data are missing.\n";
        return false;
    }
    summary.migrated = (summary.sourceVersion != saveVersion);

    seed = loadedSeed;
    shipX = loadedShipX;
    shipY = loadedShipY;
    player = loadedPlayer;
    inSurface = loadedInSurface;
    surfaceSystemX = loadedSurfaceSystemX;
    surfaceSystemY = loadedSurfaceSystemY;
    surfacePlanetIndex = loadedSurfacePlanet;
    surfaceQuestComplete = loadedQuestComplete;
    inventory = loadedInventory;
    activeMissions = loadedMissions;

    currentPlanet.reset();
    if (inSurface) {
        StarSystem surfaceSystem = makeSystem(surfaceSystemX, surfaceSystemY, seed);
        if (surfacePlanetIndex >= 0 && surfacePlanetIndex < static_cast<int>(surfaceSystem.planets.size())) {
            currentPlanet.emplace(surfaceSystem.planets[surfacePlanetIndex], seed);
            player.x = loadedSurfaceX;
            player.y = loadedSurfaceY;
            const Tile& spawnTile = currentPlanet->tileAt(player.x, player.y);
            if (!isWalkable(spawnTile.type)) {
                const u64 spawnSeed = seed ^ surfaceSystem.planets[surfacePlanetIndex].seed;
                Dice spawnRng(splitmix64(spawnSeed));
                player.x = spawnRng.nextInt(-40, 40);
                player.y = spawnRng.nextInt(-40, 40);
                while (true) {
                    const Tile& spawnCandidate = currentPlanet->tileAt(player.x, player.y);
                    if (isWalkable(spawnCandidate.type)) {
                        break;
                    }
                    player.x = spawnRng.nextInt(-40, 40);
                    player.y = spawnRng.nextInt(-40, 40);
                }
            }
            if (!loadedExplored.empty()) {
                currentPlanet->restoreDiscovered(loadedExplored);
            }
            currentPlanet->quest().complete = surfaceQuestComplete;
            currentPlanet->setSurfaceThreatState(loadedSurfaceThreatLevel, loadedSurfaceThreatDecay);
        } else {
            noteRepair(summary, "Surface planet index from save was invalid; resetting surface state.");
            summary.malformed = true;
            inSurface = false;
            currentPlanet.reset();
        }
    }

    if (malformed) {
        std::cout << "Save file had malformed fields. Repaired safely and loaded with best-effort recovery.\n";
    }
    if (summary.migrated || summary.repaired || summary.unknownFields || summary.malformed) {
        printSaveLoadSummary(summary, saveVersion);
    }
    if (unknownFields) {
        std::cout << "Save file contained unknown fields; ignored for forward-compatibility.\n";
    }
    std::cout << "Game loaded from " << path << "\n";
    return true;
}

void showRecipes(const std::vector<Recipe>& recipes, const Inventory& inv, const Player& player) {
    std::cout << "=== CRAFTABLES ===\n";
    for (std::size_t i = 0; i < recipes.size(); ++i) {
        const auto& recipe = recipes[i];
        std::cout << "  c" << (i + 1) << ") " << recipe.name << " -> ";
        for (std::size_t j = 0; j < recipe.ingredients.size(); ++j) {
            if (j != 0) {
                std::cout << ", ";
            }
            const auto& ing = recipe.ingredients[j];
            std::cout << ing.second << "x " << ing.first << " [" << inv.countContains(ing.first) << "]";
        }
        if (recipe.requiredModule != CraftedModule::None) {
            std::cout << " | requires " << moduleName(recipe.requiredModule) << " Lv" << recipe.requiredModuleLevel;
        }
        if (recipe.grantsModule != CraftedModule::None) {
            std::cout << " | grants " << moduleName(recipe.grantsModule) << " Lv" << recipe.grantsModuleLevel;
        }
        if (!canCraft(inv, recipe, player)) {
            if (recipe.grantsModule != CraftedModule::None
                && currentModuleLevel(player, recipe.grantsModule) >= recipe.grantsModuleLevel) {
                std::cout << " [UP-TO-DATE]";
            } else if (!satisfiesModuleRequirement(player, recipe)) {
                std::cout << " [LOCKED]";
            } else {
                std::cout << " [MISSING MATERIALS]";
            }
        } else {
            std::cout << " [READY]";
        }
        std::cout << "\n";
    }
    std::cout << "Use one exact craft slot command: c1, c2, etc.\n";
}

bool canCraft(const Inventory& inv, const Recipe& recipe, const Player& player) {
    if (!satisfiesModuleRequirement(player, recipe)) {
        return false;
    }
    if (recipe.grantsModule != CraftedModule::None
        && currentModuleLevel(player, recipe.grantsModule) >= recipe.grantsModuleLevel) {
        return false;
    }
    for (const auto& ing : recipe.ingredients) {
        if (inv.countContains(ing.first) < ing.second) {
            return false;
        }
    }
    return true;
}

bool craft(const std::vector<Recipe>& recipes, Inventory& inv, int selection, Player& player) {
    if (selection < 1 || selection > static_cast<int>(recipes.size())) {
        return false;
    }
    const Recipe& recipe = recipes[selection - 1];
    if (!canCraft(inv, recipe, player)) {
        if (!satisfiesModuleRequirement(player, recipe)) {
            std::cout << "Cannot craft " << recipe.name << " yet. "
                      << moduleName(recipe.requiredModule) << " level "
                      << recipe.requiredModuleLevel << " required.\n";
        } else if (recipe.grantsModule != CraftedModule::None
                   && currentModuleLevel(player, recipe.grantsModule) >= recipe.grantsModuleLevel) {
            std::cout << recipe.result.name << " already installed or up-to-date.\n";
        } else {
            std::cout << "Missing ingredients for " << recipe.name << ".\n";
        }
        return false;
    }
    for (const auto& ing : recipe.ingredients) {
        inv.consumeContains(ing.first, ing.second);
    }
    inv.add(recipe.result);
    std::cout << "Crafted " << recipe.result.name << ".\n";
    if (recipe.grantsModule != CraftedModule::None) {
        if (recipe.grantsModule == CraftedModule::ToolRig) {
            player.toolRigLevel = recipe.grantsModuleLevel;
            std::cout << "Tool Rig upgraded to level " << player.toolRigLevel << ".\n";
        } else if (recipe.grantsModule == CraftedModule::OxygenRig) {
            const int oldMax = player.maxOxygen;
            player.oxygenRigLevel = recipe.grantsModuleLevel;
            player.maxOxygen = maxOxygenForRig(player);
            player.oxygen = std::min(player.maxOxygen, player.oxygen + std::max(0, player.maxOxygen - oldMax));
            std::cout << "Oxygen Rig upgraded to level " << player.oxygenRigLevel
                      << ". Max oxygen is now " << player.maxOxygen << ".\n";
        } else if (recipe.grantsModule == CraftedModule::ScannerRig) {
            player.scannerRigLevel = recipe.grantsModuleLevel;
            std::cout << "Scanner Rig upgraded to level " << player.scannerRigLevel << ".\n";
        }
        return true;
    }
    if (recipe.result.name == "O2 Cell") {
        player.oxygen = std::min(player.maxOxygen, player.oxygen + recipe.result.oxygen);
        inv.consumeExact("O2 Cell", 1);
        std::cout << "It instantly refills oxygen while booting power. O2 is now " << player.oxygen << ".\n";
    }
    return true;
}

bool useConsumable(Inventory& inv, Player& player) {
    if (inv.count("Medkit") > 0) {
        inv.consumeExact("Medkit", 1);
        player.hp = std::min(player.maxHp, player.hp + 30);
        std::cout << "You use a Medkit and recover 30 HP. HP " << player.hp << ".\n";
        return true;
    }
    if (inv.count("O2 Cell") > 0) {
        inv.consumeExact("O2 Cell", 1);
        player.oxygen = std::min(player.maxOxygen, player.oxygen + 30);
        std::cout << "You use an O2 Cell and replenish oxygen. O2 " << player.oxygen << ".\n";
        return true;
    }
    std::cout << "No usable consumables in inventory (Medkit, O2 Cell).\n";
    return false;
}

void applyStepCosts(Player& player, const Tile& tile, const SurfaceWeatherState* weather) {
    const double movementMultiplier = std::clamp(weather ? weather->movementMultiplier : 1.0, 0.5, 1.8);
    const double rigMultiplier = movementOxygenMultiplierForRig(player);
    const double terrainPenalty = (tile.type == TileType::Lava)
                                     ? 2.5
                                     : (tile.type == TileType::Water ? 1.4 : 0.0);
    const int terrainLoss = static_cast<int>(std::round(terrainPenalty * movementMultiplier));
    const int totalLoss = std::max(1,
        static_cast<int>(std::round(static_cast<double>(OXYGEN_PER_STEP) * movementMultiplier * rigMultiplier + terrainLoss)));
    player.oxygen = std::max(0, player.oxygen - totalLoss);
    if (weather != nullptr && weather->radiation > 0.55) {
        const int radiationDamage = static_cast<int>(std::round((weather->radiation - 0.5) * 4.0));
        if (radiationDamage > 0) {
            player.hp = std::max(0, player.hp - radiationDamage);
            std::cout << "Radiation bleeds through your suit. HP -" << radiationDamage << ".\n";
        }
    }
    if (player.oxygen <= 0 && player.hp > 0) {
        player.hp -= 1;
        std::cout << "Warning: oxygen exhausted! Taking 1 damage from vacuum exposure.\n";
    }
}

void randomSurfaceEvent(Player& player, Inventory& inventory, u64 seed, const SurfaceWeatherState* weather) {
    const double hazard = fbmNoise(static_cast<double>(player.x) * 0.2 + 20.0,
                                   static_cast<double>(player.y) * 0.2 + 20.0,
                                   seed ^ 0xBADC0DEULL,
                                   2,
                                   0.7);
    const double weatherRisk = weather
                                  ? (0.15 + (1.0 - weather->visibility) * 0.06
                                     + (weather->stormActive ? weather->stormIntensity * 0.12 : 0.0)
                                     + (weather->activeEvent != SurfaceWorldEventType::None ? 0.08 + weather->eventIntensity * 0.06 : 0.0))
                                  : 0.0;
    if (hazard <= (0.96 - weatherRisk)) {
        return;
    }

    if (weather != nullptr
        && weather->activeEvent != SurfaceWorldEventType::None
        && weather->eventTurnsRemaining > 0) {
        const u64 eventSeed = splitmix64(
            seed + 0xF00D00DULL + static_cast<u64>(static_cast<int>(weather->activeEvent)) * 71ULL
            + static_cast<u64>(weather->eventTurnsRemaining));
        const double eventRoll = hashTo01(player.x + 9, player.y + 13, eventSeed);
        if (eventRoll < 0.22 + weather->eventIntensity * 0.12) {
            if (weather->activeEvent == SurfaceWorldEventType::DustSquall) {
                const int oxygenLoss = static_cast<int>(std::round(2.0 + 8.0 * weather->eventIntensity));
                player.oxygen = std::max(0, player.oxygen - oxygenLoss);
                std::cout << "[Event: " << surfaceWorldEventName(weather->activeEvent) << "]"
                          << " dust loads your intake and visibility drops. Oxygen -" << oxygenLoss << ".\n";
            } else if (weather->activeEvent == SurfaceWorldEventType::GeomagneticPulse) {
                const int hpLoss = std::max(1, static_cast<int>(std::round(2.0 + 6.0 * weather->eventIntensity)));
                player.hp = std::max(0, player.hp - hpLoss);
                std::cout << "[Event: " << surfaceWorldEventName(weather->activeEvent) << "]"
                          << " geomagnetic interference scrapes your systems. HP -" << hpLoss << ".\n";
            } else {
                const u64 bonusSeed = splitmix64(eventSeed ^ 0xA11C0DE5ULL);
                const Loot bonus = makeLootForTile(TileType::Crystal, bonusSeed);
                addLoot(inventory, std::vector<Loot>{bonus});
                std::cout << "[Event: " << surfaceWorldEventName(weather->activeEvent) << "]"
                          << " aurora drift leaves bonus " << bonus.qty << "x " << bonus.name << ".\n";
            }
            return;
        }
    }

    const int penalty = static_cast<int>((seed + static_cast<u64>(player.x * 13) + static_cast<u64>(player.y * 17)) & 3ULL);
    if (penalty == 0) {
        const int oxygenLoss = weather ? static_cast<int>(std::round(4.0 + 6.0 * weather->stormIntensity)) : 5;
        player.oxygen = std::max(0, player.oxygen - oxygenLoss);
        std::cout << "A static storm scrambles your suit systems. Oxygen -" << oxygenLoss << ".\n";
    } else if (penalty == 1) {
        const int hpLoss = std::max(1, static_cast<int>(std::round(4.0 + 6.0 * weather->radiation)));
        player.hp = std::max(0, player.hp - hpLoss);
        std::cout << "You step into a sudden shockwave. HP -" << hpLoss << ".\n";
    } else if (penalty == 2) {
        const u64 eventSeed = splitmix64(seed + static_cast<u64>(player.x * 37ULL) + static_cast<u64>(player.y * 101ULL));
        const Loot extra = makeLootForTile(TileType::Stone, eventSeed);
        if (weather && weather->stormActive && weather->stormIntensity > 0.65) {
            std::cout << "A storm reveals fractured seams in the crust.\n";
        }
        addLoot(inventory, std::vector<Loot>{extra});
        std::cout << "A venting fissure reveals bonus material: " << extra.qty << "x " << extra.name << ".\n";
    } else {
        if (weather && weather->stormActive) {
            const int visibilityLoss = static_cast<int>(std::round(10.0 * weather->stormIntensity));
            std::cout << "Electrical hiss rises with " << visibilityLoss << "% reduced visibility.\n";
        } else {
            std::cout << "The weather shifts. You spot unusual mineral shimmer nearby.\n";
        }
    }
}

void addLoot(Inventory& inv, const std::vector<Loot>& loot) {
    for (const auto& l : loot) {
        if (l.qty > 0) {
            inv.add(l);
            std::cout << "  + " << l.qty << "x " << l.name << "\n";
        }
    }
}

bool runCombat(Player& player, Inventory& inv, const CreatureInstance& enemy, u64 seed) {
    Creature c = enemy.creature;
    Dice rng(seed);
    std::cout << "\n!!! Hostile encounter: " << c.name << " !!!\n";
    const int atk = 8 + inv.bestWeaponAttack();
    const int def = 3 + inv.bestArmorDefense();

    while (player.hp > 0 && c.hp > 0) {
        const int pcDmg = std::max(1, atk - c.defense + rng.nextInt(0, 3));
        c.hp -= pcDmg;
        std::cout << "You hit for " << pcDmg << " | " << c.name << " HP " << std::max(0, c.hp) << "\n";
        if (c.hp <= 0) {
            break;
        }

        const int enemyDmg = std::max(1, c.attack - def + rng.nextInt(0, 3));
        player.hp -= enemyDmg;
        std::cout << c.name << " hits for " << enemyDmg << " | You HP " << std::max(0, player.hp) << "\n";
        if (player.hp <= 0) {
            break;
        }
    }

    if (player.hp <= 0) {
        std::cout << "Your suit integrity failed. Returning to orbit.\n";
        return false;
    }

    std::cout << "Enemy defeated.\n";
    std::cout << "Combat reward: " << c.rewardCredits << " credits\n";
    inv.addCredits(c.rewardCredits);
    const u64 combatLootSeed = splitmix64(c.attack * 131ULL + static_cast<u64>(c.defense * 17ULL));
    addLoot(inv, creatureLoot(c, combatLootSeed));
    return true;
}

void updateQuest(Planet& planet, Inventory& inv, Player& player, int systemX, int systemY) {
    Quest& q = planet.quest();
    if (q.complete) {
        return;
    }
    if (inv.countContains(q.targetItem) >= q.targetCount) {
        q.complete = true;
        inv.addCredits(q.rewardCredits);
        const int standingReward = stationRewardForSurfaceQuestCompletion(q);
        addStationStanding(player.stationStandings, systemX, systemY, standingReward);
        const int standing = stationStandingForPlayer(player, systemX, systemY);
        std::cout << "\nQuest complete: " << q.description << "\n";
        std::cout << "Reward: " << q.rewardCredits << " credits\n";
        std::cout << "Station standing +" << standingReward << " for local station. Current standing: " << standing << "\n";
    }
}
