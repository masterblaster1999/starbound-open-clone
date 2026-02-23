#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <sstream>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

using u64 = std::uint64_t;

constexpr int CHUNK_SIZE = 16;
constexpr int VIEW_RADIUS = 6;
constexpr int START_FUEL = 10;
constexpr int START_OXYGEN = 100;
constexpr int OXYGEN_PER_STEP = 1;
constexpr int BASE_DISCOVER_RADIUS = VIEW_RADIUS;
constexpr int BASE_MINIMAP_RADIUS = 10;
constexpr int MAX_TOOL_RIG_LEVEL = 3;
constexpr int MAX_OXYGEN_RIG_LEVEL = 3;
constexpr int MAX_SCANNER_RIG_LEVEL = 3;
constexpr const char* SAVE_SLOT = "starbound_save.txt";
constexpr int OXYGEN_RIG_OXYGEN_BONUS = 20;
constexpr int SCANNER_DISCOVER_BONUS_PER_LEVEL = 1;
constexpr int SCANNER_MINIMAP_BONUS_PER_LEVEL = 2;
constexpr int MIN_STATION_REPUTATION = -100;
constexpr int MAX_STATION_REPUTATION = 100;
constexpr int MAX_STATION_STANDING_ENTRIES = 64;
inline u64 splitmix64(u64 x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

struct Dice {
    explicit Dice(u64 seed) : engine(seed) {}

    int nextInt(int lo, int hi) {
        std::uniform_int_distribution<int> dist(lo, hi);
        return dist(engine);
    }

    double nextDouble(double lo = 0.0, double hi = 1.0) {
        std::uniform_real_distribution<double> dist(lo, hi);
        return dist(engine);
    }

    std::mt19937_64 engine;
};

inline double hashTo01(int x, int y, u64 seed) {
    auto ux = static_cast<u64>(static_cast<std::uint32_t>(x));
    auto uy = static_cast<u64>(static_cast<std::uint32_t>(y));
    const u64 hashSeed = seed ^ (ux * 0x9E3779B97F4A7C15ULL) ^ (uy * 0xBF58476D1CE4E5B9ULL);
    u64 h = splitmix64(hashSeed);
    return static_cast<double>(h) / static_cast<double>(std::numeric_limits<u64>::max());
}

inline double fade(double t) {
    return t * t * (3.0 - 2.0 * t);
}

inline double lerp(double a, double b, double t) {
    return a + (b - a) * t;
}

inline double valueNoise(double x, double y, u64 seed) {
    const int x0 = static_cast<int>(std::floor(x));
    const int y0 = static_cast<int>(std::floor(y));
    const int x1 = x0 + 1;
    const int y1 = y0 + 1;

    const double sx = fade(x - x0);
    const double sy = fade(y - y0);

    const double n00 = hashTo01(x0, y0, seed);
    const double n10 = hashTo01(x1, y0, seed);
    const double n01 = hashTo01(x0, y1, seed);
    const double n11 = hashTo01(x1, y1, seed);

    const double ix0 = lerp(n00, n10, sx);
    const double ix1 = lerp(n01, n11, sx);
    return lerp(ix0, ix1, sy);
}

inline double fbmNoise(double x, double y, u64 seed, int octaves = 5, double persistence = 0.5) {
    double total = 0.0;
    double amp = 1.0;
    double freq = 1.0;
    double norm = 0.0;

    for (int i = 0; i < octaves; ++i) {
        const u64 octaveSeed = seed + static_cast<u64>(i * 0x9E3779B97F4A7C15ULL);
        const u64 octaveHash = splitmix64(octaveSeed);
        const double octaveValue = valueNoise(x * freq, y * freq, octaveHash);
        total += amp * octaveValue;
        norm += amp;
        amp *= persistence;
        freq *= 2.0;
    }
    return total / norm;
}

inline int chunkCoord(int v) {
    if (v >= 0) {
        return v / CHUNK_SIZE;
    }
    return -(((-v) + CHUNK_SIZE - 1) / CHUNK_SIZE);
}

inline int localCoord(int v) {
    int r = v % CHUNK_SIZE;
    if (r < 0) {
        r += CHUNK_SIZE;
    }
    return r;
}

inline std::string chooseWord(const std::vector<std::string>& words, u64 seed) {
    return words[seed % words.size()];
}

inline std::string proceduralName(u64 seed, const std::vector<std::string>& syllables, const std::vector<std::string>& endings) {
    u64 h = splitmix64(seed);
    const std::string a = chooseWord(syllables, h);
    const std::string b = chooseWord(syllables, h ^ 0x9e3779b97f4a7c15ULL);
    const std::string c = chooseWord(endings, h ^ 0xBF58476D1CE4E5B9ULL);
    return a + b + c;
}

enum class TileType {
    Water,
    Lava,
    Sand,
    Dirt,
    Stone,
    Ice,
    Crystal,
    Metal,
    Forest
};

struct Tile {
    TileType type = TileType::Dirt;
    int richness = 0;
    int elevation = 0;
    bool walkable = true;
    bool mineable = false;
};

inline char tileGlyph(TileType type) {
    switch (type) {
        case TileType::Water:
            return '~';
        case TileType::Lava:
            return '^';
        case TileType::Sand:
            return '.';
        case TileType::Dirt:
            return ',';
        case TileType::Stone:
            return '#';
        case TileType::Ice:
            return '*';
        case TileType::Crystal:
            return '+';
        case TileType::Metal:
            return '%';
        case TileType::Forest:
            return 'T';
        default:
            return '?';
    }
}

inline std::string tileName(TileType type) {
    switch (type) {
        case TileType::Water:
            return "Water";
        case TileType::Lava:
            return "Lava";
        case TileType::Sand:
            return "Sand";
        case TileType::Dirt:
            return "Dirt";
        case TileType::Stone:
            return "Stone";
        case TileType::Ice:
            return "Ice";
        case TileType::Crystal:
            return "Crystal";
        case TileType::Metal:
            return "Metal";
        case TileType::Forest:
            return "Forest";
        default:
            return "Unknown";
    }
}

inline bool isWalkable(TileType type) {
    return type != TileType::Water && type != TileType::Lava;
}

struct Loot {
    std::string name;
    int qty;
    int atk;
    int def;
    int value;
    int heal = 0;
    int oxygen = 0;
};

enum class CraftedModule {
    None = 0,
    ToolRig = 1,
    OxygenRig = 2,
    ScannerRig = 3
};

struct TradeOffer {
    std::string item;
    int buyPrice = 0;
    int sellPrice = 0;
};

struct Mission {
    int id = 0;
    std::string title;
    std::string targetItem;
    int targetCount = 0;
    int rewardCredits = 0;
    int rewardFuel = 0;
    bool complete = false;
};

struct StationStandingRecord {
    int systemX = 0;
    int systemY = 0;
    int standing = 0;
};

enum class StationFactionTier : std::uint8_t {
    Hostile = 0,
    Neutral = 1,
    Friendly = 2,
    Favored = 3,
    Trusted = 4
};

inline int clampStationReputation(int value) {
    return std::clamp(value, MIN_STATION_REPUTATION, MAX_STATION_REPUTATION);
}

inline StationFactionTier stationFactionTierFromReputation(int standing) {
    if (standing >= 75) {
        return StationFactionTier::Trusted;
    }
    if (standing >= 45) {
        return StationFactionTier::Favored;
    }
    if (standing >= 20) {
        return StationFactionTier::Friendly;
    }
    if (standing >= -30) {
        return StationFactionTier::Neutral;
    }
    return StationFactionTier::Hostile;
}

inline const char* stationFactionTierName(StationFactionTier tier) {
    switch (tier) {
        case StationFactionTier::Hostile:
            return "Hostile";
        case StationFactionTier::Neutral:
            return "Neutral";
        case StationFactionTier::Friendly:
            return "Friendly";
        case StationFactionTier::Favored:
            return "Favored";
        case StationFactionTier::Trusted:
            return "Trusted";
        default:
            return "Neutral";
    }
}

inline int stationFactionPriceBuyMultiplierPct(int standing) {
    const StationFactionTier tier = stationFactionTierFromReputation(standing);
    switch (tier) {
        case StationFactionTier::Trusted:
            return 65;
        case StationFactionTier::Favored:
            return 82;
        case StationFactionTier::Friendly:
            return 92;
        case StationFactionTier::Neutral:
            return 100;
        case StationFactionTier::Hostile:
        default:
            return 140;
    }
}

inline int stationFactionPriceSellMultiplierPct(int standing) {
    const StationFactionTier tier = stationFactionTierFromReputation(standing);
    switch (tier) {
        case StationFactionTier::Trusted:
            return 155;
        case StationFactionTier::Favored:
            return 135;
        case StationFactionTier::Friendly:
            return 120;
        case StationFactionTier::Neutral:
            return 100;
        case StationFactionTier::Hostile:
        default:
            return 70;
    }
}

inline int stationFactionBuyPrice(int basePrice, int standing) {
    const double multiplier = static_cast<double>(stationFactionPriceBuyMultiplierPct(standing)) / 100.0;
    return static_cast<int>(std::round(std::max(1, basePrice) * multiplier));
}

inline int stationFactionSellPrice(int basePrice, int standing) {
    const double multiplier = static_cast<double>(stationFactionPriceSellMultiplierPct(standing)) / 100.0;
    return static_cast<int>(std::round(std::max(1, basePrice) * multiplier));
}

inline int stationStandingForSystem(const std::vector<StationStandingRecord>& standings, int systemX, int systemY) {
    for (const auto& entry : standings) {
        if (entry.systemX == systemX && entry.systemY == systemY) {
            return clampStationReputation(entry.standing);
        }
    }
    return 0;
}

inline void addStationStanding(std::vector<StationStandingRecord>& standings,
                              int systemX,
                              int systemY,
                              int delta) {
    for (auto& entry : standings) {
        if (entry.systemX == systemX && entry.systemY == systemY) {
            entry.standing = clampStationReputation(entry.standing + delta);
            return;
        }
    }
    StationStandingRecord next;
    next.systemX = systemX;
    next.systemY = systemY;
    next.standing = clampStationReputation(delta);
    standings.push_back(next);
}

inline int stationRewardForDeliveringMission(const Mission& mission) {
    const int base = mission.rewardCredits / 4;
    const int scaled = std::clamp(base / 5 + mission.targetCount, 6, 28);
    return std::max(4, std::min(28, scaled + std::max(0, mission.rewardFuel)));
}

struct Quest;

inline int stationRewardForSurfaceQuestCompletion(const Quest& quest);

struct PlanetBlueprint;
struct StarSystem;

struct SpaceStation {
    std::string name;
    std::vector<TradeOffer> buyOffers;
    std::vector<Mission> missionOffers;
};

class Inventory {
public:
    explicit Inventory(int startingCredits = 0) : credits_(startingCredits) {}

    void add(const Loot& loot) {
        for (auto& stack : items_) {
            if (stack.name == loot.name && stack.atk == loot.atk && stack.def == loot.def &&
                stack.heal == loot.heal && stack.oxygen == loot.oxygen) {
                stack.qty += loot.qty;
                return;
            }
        }
        items_.push_back(loot);
    }

    int count(const std::string& name) const {
        int total = 0;
        for (auto& it : items_) {
            if (it.name == name) {
                total += it.qty;
            }
        }
        return total;
    }

    int bestWeaponAttack() const {
        int best = 0;
        for (auto& it : items_) {
            if (it.atk > best) {
                best = it.atk;
            }
        }
        return best;
    }

    int bestArmorDefense() const {
        int best = 0;
        for (auto& it : items_) {
            if (it.def > best) {
                best = it.def;
            }
        }
        return best;
    }

    int countContains(const std::string& needle) const {
        int total = 0;
        for (const auto& it : items_) {
            if (it.name.find(needle) != std::string::npos) {
                total += it.qty;
            }
        }
        return total;
    }

    bool consumeContains(const std::string& needle, int quantity) {
        if (quantity <= 0) {
            return true;
        }
        for (auto it = items_.begin(); it != items_.end() && quantity > 0;) {
            if (it->name.find(needle) != std::string::npos) {
                int taken = std::min(quantity, it->qty);
                it->qty -= taken;
                quantity -= taken;
                if (it->qty <= 0) {
                    it = items_.erase(it);
                } else {
                    ++it;
                }
            } else {
                ++it;
            }
        }
        return quantity == 0;
    }

    bool consumeExact(const std::string& name, int quantity) {
        if (quantity <= 0) {
            return true;
        }
        for (auto it = items_.begin(); it != items_.end() && quantity > 0;) {
            if (it->name == name) {
                int taken = std::min(quantity, it->qty);
                it->qty -= taken;
                quantity -= taken;
                if (it->qty <= 0) {
                    it = items_.erase(it);
                } else {
                    ++it;
                }
            } else {
                ++it;
            }
        }
        return quantity == 0;
    }

    void print() const {
        if (items_.empty()) {
            std::cout << "  Inventory is empty.\n";
            return;
        }
        for (const auto& it : items_) {
            std::cout << "  " << it.name << " x" << it.qty;
            if (it.atk > 0) {
                std::cout << " (atk+" << it.atk << ")";
            }
            if (it.def > 0) {
                std::cout << " (def+" << it.def << ")";
            }
            if (it.heal > 0) {
                std::cout << " (heal+" << it.heal << ")";
            }
            if (it.oxygen > 0) {
                std::cout << " (oxygen+" << it.oxygen << ")";
            }
            std::cout << "\n";
        }
    }

    void printCredits() const {
        std::cout << "  Credits: " << credits_ << "\n";
    }

    void addCredits(int v) { credits_ += v; }
    int credits() const { return credits_; }
    const std::vector<Loot>& items() const { return items_; }
    void clear() { items_.clear(); }

private:
    std::vector<Loot> items_;
    int credits_ = 0;
};

struct Creature {
    std::string name;
    int hp;
    int attack;
    int defense;
    int rewardCredits;
};

enum class CreatureBehaviorState : std::uint8_t {
    Patrol = 0,
    Aggressive = 1,
    Reactive = 2,
    Retreat = 3
};

struct CreatureInstance {
    int x = 0;
    int y = 0;
    Creature creature;
    CreatureBehaviorState behaviorState = CreatureBehaviorState::Patrol;
    int behaviorTimer = 0;
    int aggression = 0;
    std::uint32_t movementDir = 0;
    std::uint64_t aiSeed = 0;
};

struct PlanetBlueprint {
    std::string name;
    u64 seed;
    std::string biome;
    int radius = 120;
};

struct StarSystem {
    int sx = 0;
    int sy = 0;
    u64 seed = 0;
    std::string name;
    std::string starClass;
    std::vector<PlanetBlueprint> planets;
    SpaceStation station;
};

struct Quest {
    std::string description;
    std::string targetItem;
    int targetCount = 0;
    int rewardCredits = 0;
    bool complete = false;
};

inline int stationRewardForSurfaceQuestCompletion(const Quest& quest) {
    if (quest.targetCount <= 0) {
        return 6;
    }
    return std::max(5, std::min(18, quest.rewardCredits / 12 + quest.targetCount / 2));
}

struct Player {
    int x = 0;
    int y = 0;
    int hp = 100;
    int maxHp = 100;
    int oxygen = START_OXYGEN;
    int maxOxygen = START_OXYGEN;
    int fuel = START_FUEL;
    int maxFuel = START_FUEL;
    int toolRigLevel = 0;
    int oxygenRigLevel = 0;
    int scannerRigLevel = 0;
    int surfaceReputation = 0;
    std::vector<StationStandingRecord> stationStandings;
};

inline int stationStandingForPlayer(const Player& player, int systemX, int systemY) {
    return stationStandingForSystem(player.stationStandings, systemX, systemY);
}

inline int clampModuleLevel(int level, int maxLevel) {
    return std::clamp(level, 0, maxLevel);
}

inline int effectiveToolRigLevel(const Player& player) {
    return clampModuleLevel(player.toolRigLevel, MAX_TOOL_RIG_LEVEL);
}

inline int effectiveOxygenRigLevel(const Player& player) {
    return clampModuleLevel(player.oxygenRigLevel, MAX_OXYGEN_RIG_LEVEL);
}

inline int effectiveScannerRigLevel(const Player& player) {
    return clampModuleLevel(player.scannerRigLevel, MAX_SCANNER_RIG_LEVEL);
}

inline int maxOxygenForRig(const Player& player) {
    return START_OXYGEN + OXYGEN_RIG_OXYGEN_BONUS * effectiveOxygenRigLevel(player);
}

inline int discoverRadiusForRig(const Player& player) {
    return BASE_DISCOVER_RADIUS + SCANNER_DISCOVER_BONUS_PER_LEVEL * effectiveScannerRigLevel(player);
}

inline int minimapRadiusForRig(const Player& player) {
    return BASE_MINIMAP_RADIUS + SCANNER_MINIMAP_BONUS_PER_LEVEL * effectiveScannerRigLevel(player);
}

inline double movementOxygenMultiplierForRig(const Player& player) {
    const int level = effectiveOxygenRigLevel(player);
    return std::max(0.75, 1.0 - 0.08 * static_cast<double>(level));
}

inline Loot makeLootForTile(TileType type, u64 seed) {
    const std::vector<std::string> prefixes = {
        "Raw ", "Dense ", "Crude ", "Refined ", "Elder ", "Void-", "Star"
    };

    const std::vector<std::string> suffixes = {
        "Shard", "Ore", "Crystal", "Clump", "Filament", "Dust", "Core", "Fiber"
    };

    Dice dice(seed);
    if (type == TileType::Water) {
        const std::vector<std::string> options = {"Algae", "Salt Crystal", "Biolight Bud"};
        const u64 waterLootSeed = splitmix64(seed);
        const std::string name = chooseWord(options, waterLootSeed);
        return Loot{name, dice.nextInt(1, 3), 0, 0, dice.nextInt(1, 3)};
    }

                if (type == TileType::Lava) {
        return Loot{"Sulfuric Cluster", dice.nextInt(1, 2), 0, 0, dice.nextInt(2, 5)};
    }

    const std::string base = (type == TileType::Crystal)
        ? "Xenocrystal"
        : (type == TileType::Forest)
            ? "Biogenic Sludge"
            : (type == TileType::Metal)
                ? "Ancient Alloy"
                : (type == TileType::Stone ? "Metallic Ore" : "Stone Core");

    const std::string lootPrefix = chooseWord(prefixes, splitmix64(seed + 1));
    const std::string lootSuffix = chooseWord(suffixes, splitmix64(seed + 2));
    const std::string name = lootPrefix + base + " " + lootSuffix;
    int atk = 0;
    int def = 0;
    int value = dice.nextInt(3, 8);
    if (type == TileType::Metal || type == TileType::Crystal) {
        def = dice.nextInt(0, 2);
        value += 4;
    }
    if (type == TileType::Forest) {
        atk = 1;
        value += 2;
    }
    return Loot{name, dice.nextInt(1, 2), atk, def, value};
}

inline Creature makeCreature(TileType hostTile, int x, int y, u64 seed) {
    const std::vector<std::string> names = {
        "Shellcrawler", "Fangmoss", "Void Beetle", "Sky Serf", "Crystal Wight", "Tide Gnat", "Ridgeback", "Dust Skitter"
    };
    const u64 creatureSeed = splitmix64(seed + static_cast<u64>(x * 31u) + static_cast<u64>(y * 17u));
    Dice dice(creatureSeed);
    Creature c;
    const u64 creatureNameSeed = splitmix64(seed + 42);
    c.name = chooseWord(names, creatureNameSeed);
    c.hp = dice.nextInt(14, 28);
    c.attack = dice.nextInt(3, 8);
    c.defense = dice.nextInt(1, 4);
    c.rewardCredits = dice.nextInt(8, 22);
    if (hostTile == TileType::Lava) {
        c.attack += 2;
        c.defense += 2;
    }
    if (hostTile == TileType::Crystal) {
        c.hp += 6;
    }
    return c;
}

inline bool parseCommandIndex(const std::string& cmd, const std::string& prefix, int& out) {
    if (cmd.rfind(prefix, 0) != 0) {
        return false;
    }
    if (cmd.size() <= prefix.size()) {
        return false;
    }

    std::string arg = cmd.substr(prefix.size());
    std::size_t start = arg.find_first_not_of(' ');
    if (start == std::string::npos) {
        return false;
    }
    arg = arg.substr(start);
    int value = 0;
    for (char c : arg) {
        if (c < '0' || c > '9') {
            return false;
        }
        value = value * 10 + (c - '0');
    }
    if (value <= 0) {
        return false;
    }
    out = value;
    return true;
}

inline bool hasMissionId(const std::vector<Mission>& missions, int id) {
    for (const auto& m : missions) {
        if (m.id == id) {
            return true;
        }
    }
    return false;
}

inline Loot stationTradeGood(const std::string& name, u64 seed) {
    if (name == "O2 Cell") {
        return Loot{name, 1, 0, 0, 0, 0, 45};
    }
    if (name == "Medkit") {
        return Loot{name, 1, 0, 0, 0, 35, 0};
    }
    if (name == "Repair Nanites") {
        return Loot{name, 1, 0, 1, 12, 0, 0};
    }
    if (name == "Engine Coil") {
        return Loot{name, 1, 0, 2, 20, 0, 0};
    }
    if (name == "Food Ration") {
        return Loot{name, 1, 0, 0, 0, 15, 0};
    }
    if (name == "Fuel Canister") {
        return Loot{name, 1, 0, 0, 0, 0, 0};
    }
    if (name == "Spare Filter") {
        return Loot{name, 1, 0, 0, 3, 0, 0};
    }
    return Loot{name, 1, 0, 0, static_cast<int>(seed % 15) + 1, 0, 0};
}

inline SpaceStation makeStation(const StarSystem& sys) {
    const std::vector<std::string> stationNames = {"Aster", "Nova", "Drift", "Helios", "Void", "Solar", "Iris", "Rime", "Sable", "Crux", "Helion", "Pillar"};
    const std::vector<std::string> stationSuffix = {"Outpost", "Depot", "Refinery", "Exchange", "Relay", "Dock", "Spoke", "Harbor", "Nexus", "Arc"};

    const std::vector<std::string> tradePool = {
        "O2 Cell", "Medkit", "Repair Nanites", "Engine Coil", "Food Ration",
        "Fuel Canister", "Spare Filter", "Raw Stone Core", "Ancient Alloy", "Dense Shard",
        "Refined Ore Clump", "Xenocrystal Dust", "Biogenic Sludge", "Crystal Filament"
    };

    const std::vector<std::string> missionTargets = {
        "Xenocrystal Dust", "Refined Ore Clump", "Dense Shard", "Raw Stone Core",
        "Ancient Alloy", "Biogenic Sludge", "Algae", "Biolight Bud", "Xenocrystal Clump"
    };

    const u64 stationSeed = splitmix64(sys.seed ^ 0x4F15C0DEULL);
    Dice rng(stationSeed);
    SpaceStation station;
    const u64 stationNameSeed = sys.seed;
    const std::string stationPrefix = chooseWord(stationNames, splitmix64(stationNameSeed));
    const std::string stationPostfix = chooseWord(stationSuffix, splitmix64(stationNameSeed + 1));
    station.name = stationPrefix + " " + stationPostfix;

    const int offerCount = rng.nextInt(3, 5);
    for (int i = 0; i < offerCount; ++i) {
        TradeOffer offer;
        const u64 offerSeed = splitmix64(sys.seed + static_cast<u64>(i * 31ULL) + 0xBEEF0001ULL);
        offer.item = chooseWord(tradePool, offerSeed);
        offer.buyPrice = rng.nextInt(8, 68);
        const int spread = rng.nextInt(1, std::max(1, offer.buyPrice / 3));
        offer.sellPrice = std::max(2, offer.buyPrice - spread);
        station.buyOffers.push_back(offer);
    }

    const int missionCount = rng.nextInt(1, 3);
    for (int i = 0; i < missionCount; ++i) {
        Mission mission;
        const u64 missionSeed = sys.seed + static_cast<u64>(i * 17ULL) + 0xFEEDC0DEULL;
        const u64 missionIdSeed = splitmix64(missionSeed);
        mission.id = static_cast<int>(missionIdSeed & 0x7fffffff);
        const u64 missionTargetSeed = splitmix64(sys.seed + static_cast<u64>(i * 29ULL) + 0x12345678ULL);
        mission.targetItem = chooseWord(missionTargets, missionTargetSeed);
        mission.targetCount = rng.nextInt(2, 7);
        mission.rewardCredits = rng.nextInt(20, 110);
        mission.rewardFuel = rng.nextInt(0, 5);
        mission.title = "Deliver " + std::to_string(mission.targetCount) + "x " + mission.targetItem
            + " for the " + station.name + " logistics desk";
        station.missionOffers.push_back(mission);
    }
    return station;
}

struct SurfaceFeature {
    int x = 0;
    int y = 0;
    std::string name;
    bool discovered = false;
    std::vector<Loot> contents;
};

struct Chunk {
    int cx = 0;
    int cy = 0;
    bool generated = false;
    std::array<Tile, CHUNK_SIZE * CHUNK_SIZE> tiles;
    std::vector<CreatureInstance> creatures;
    std::vector<SurfaceFeature> features;
    std::array<std::uint8_t, CHUNK_SIZE * CHUNK_SIZE> discovered{};
};

class Planet {
public:
    explicit Planet(const PlanetBlueprint& blueprint, u64 galaxySeed)
        : bp_(blueprint), seed_(splitmix64(blueprint.seed ^ galaxySeed)), quest_(makeQuest()) {}

    const PlanetBlueprint& blueprint() const { return bp_; }
    const Quest& quest() const { return quest_; }
    Quest& quest() { return quest_; }

    int surfaceThreatLevel() const {
        return surfaceThreatLevel_;
    }

    int surfaceThreatDecay() const {
        return surfaceThreatDecayTurns_;
    }

    void addSurfaceThreat(int amount, int holdTurns = 3) {
        if (amount <= 0) {
            return;
        }
        constexpr int kMaxSurfaceThreatLevel = 140;
        constexpr int kMinThreatHoldTurns = 2;
        surfaceThreatLevel_ = std::clamp(surfaceThreatLevel_ + amount, 0, kMaxSurfaceThreatLevel);
        surfaceThreatDecayTurns_ = std::max(surfaceThreatDecayTurns_, std::max(holdTurns, kMinThreatHoldTurns));
    }

    void decaySurfaceThreatTick() {
        if (surfaceThreatLevel_ <= 0) {
            surfaceThreatDecayTurns_ = 0;
            return;
        }
        if (surfaceThreatDecayTurns_ > 0) {
            --surfaceThreatDecayTurns_;
            return;
        }
        constexpr int kThreatDecayPerTick = 2;
        surfaceThreatLevel_ = std::max(0, surfaceThreatLevel_ - kThreatDecayPerTick);
        surfaceThreatDecayTurns_ = 1;
    }

    void setSurfaceThreatState(int level, int decayTurns) {
        constexpr int kMaxSurfaceThreatLevel = 140;
        constexpr int kMaxThreatDecayTurns = 32;
        surfaceThreatLevel_ = std::clamp(level, 0, kMaxSurfaceThreatLevel);
        surfaceThreatDecayTurns_ = std::clamp(decayTurns, 0, kMaxThreatDecayTurns);
    }

    Tile& tileAt(int wx, int wy) {
        const int cx = chunkCoord(wx);
        const int cy = chunkCoord(wy);
        const int lx = localCoord(wx);
        const int ly = localCoord(wy);
        Chunk& chunk = ensureChunk(cx, cy);
        return chunk.tiles[ly * CHUNK_SIZE + lx];
    }

    const Tile& tileAt(int wx, int wy) const {
        const int cx = chunkCoord(wx);
        const int cy = chunkCoord(wy);
        const int lx = localCoord(wx);
        const int ly = localCoord(wy);
        const Chunk& chunk = ensureChunk(cx, cy);
        return chunk.tiles[ly * CHUNK_SIZE + lx];
    }

    bool popCreatureAt(int wx, int wy, CreatureInstance& out) {
        const int cx = chunkCoord(wx);
        const int cy = chunkCoord(wy);
        Chunk& chunk = ensureChunk(cx, cy);
        for (auto it = chunk.creatures.begin(); it != chunk.creatures.end(); ++it) {
            if (it->x == wx && it->y == wy) {
                out = *it;
                chunk.creatures.erase(it);
                return true;
            }
        }
        return false;
    }

    bool addCreatureAt(int wx, int wy, const CreatureInstance& creature) {
        const Tile& tile = tileAt(wx, wy);
        if (!tile.walkable || hasCreatureAt(wx, wy)) {
            return false;
        }
        const int cx = chunkCoord(wx);
        const int cy = chunkCoord(wy);
        Chunk& chunk = ensureChunk(cx, cy);
        CreatureInstance next = creature;
        next.x = wx;
        next.y = wy;
        chunk.creatures.push_back(next);
        return true;
    }

    bool hasCreatureAt(int wx, int wy) const {
        const int cx = chunkCoord(wx);
        const int cy = chunkCoord(wy);
        auto it = chunks_.find({cx, cy});
        if (it == chunks_.end()) {
            return false;
        }
        const Chunk& chunk = it->second;
        for (const auto& c : chunk.creatures) {
            if (c.x == wx && c.y == wy) {
                return true;
            }
        }
        return false;
    }

    bool hasFeatureAt(int wx, int wy) const {
        const int cx = chunkCoord(wx);
        const int cy = chunkCoord(wy);
        auto it = chunks_.find({cx, cy});
        if (it == chunks_.end()) {
            return false;
        }
        const Chunk& chunk = it->second;
        for (const auto& f : chunk.features) {
            if (f.x == wx && f.y == wy && !f.discovered) {
                return true;
            }
        }
        return false;
    }

    bool popFeatureAt(int wx, int wy, std::vector<Loot>& out) {
        const int cx = chunkCoord(wx);
        const int cy = chunkCoord(wy);
        Chunk& chunk = ensureChunk(cx, cy);
        for (auto it = chunk.features.begin(); it != chunk.features.end(); ++it) {
            if (it->x == wx && it->y == wy && !it->discovered) {
                it->discovered = true;
                out = it->contents;
                chunk.features.erase(it);
                return true;
            }
        }
        return false;
    }

    bool isDiscovered(int wx, int wy) const {
        const int cx = chunkCoord(wx);
        const int cy = chunkCoord(wy);
        const int lx = localCoord(wx);
        const int ly = localCoord(wy);
        auto it = chunks_.find({cx, cy});
        if (it == chunks_.end()) {
            return false;
        }
        const Chunk& chunk = it->second;
        return chunk.discovered[ly * CHUNK_SIZE + lx] != 0;
    }

    void discoverTile(int wx, int wy) {
        const int cx = chunkCoord(wx);
        const int cy = chunkCoord(wy);
        const int lx = localCoord(wx);
        const int ly = localCoord(wy);
        Chunk& chunk = ensureChunk(cx, cy);
        chunk.discovered[ly * CHUNK_SIZE + lx] = 1;
    }

    void discoverAround(int wx, int wy, int radius) {
        if (radius < 0) {
            return;
        }
        for (int y = -radius; y <= radius; ++y) {
            for (int x = -radius; x <= radius; ++x) {
                discoverTile(wx + x, wy + y);
            }
        }
    }

    std::vector<std::pair<int, int>> discoveredTiles() const {
        std::vector<std::pair<int, int>> discovered;
        for (const auto& chunkEntry : chunks_) {
            const Chunk& chunk = chunkEntry.second;
            const int baseX = chunk.cx * CHUNK_SIZE;
            const int baseY = chunk.cy * CHUNK_SIZE;
            for (int ly = 0; ly < CHUNK_SIZE; ++ly) {
                for (int lx = 0; lx < CHUNK_SIZE; ++lx) {
                    if (chunk.discovered[ly * CHUNK_SIZE + lx]) {
                        discovered.push_back({baseX + lx, baseY + ly});
                    }
                }
            }
        }
        return discovered;
    }

    void restoreDiscovered(const std::vector<std::pair<int, int>>& discoveredPoints) {
        for (const auto& point : discoveredPoints) {
            discoverTile(point.first, point.second);
        }
    }

    Loot mineAt(int wx, int wy, int toolRigLevel = 0) {
        const int cx = chunkCoord(wx);
        const int cy = chunkCoord(wy);
        Chunk& chunk = ensureChunk(cx, cy);
        Tile& tile = chunk.tiles[localCoord(wy) * CHUNK_SIZE + localCoord(wx)];
        if (!tile.mineable || tile.richness <= 0) {
            return Loot{"Nothing", 0, 0, 0, 0};
        }
        const int extraction = std::max(1, std::min(tile.richness, 1 + std::clamp(toolRigLevel, 0, MAX_TOOL_RIG_LEVEL)));
        tile.richness -= extraction;
        if (tile.richness <= 0) {
            tile.mineable = false;
        }
        const u64 mineSeed = splitmix64(seed_ + static_cast<u64>(wx) * 0x9E3779B97F4A7C15ULL + static_cast<u64>(wy));
        Loot loot = makeLootForTile(tile.type, mineSeed);
        loot.qty = extraction;
        return loot;
    }

private:
    PlanetBlueprint bp_;
    u64 seed_;
    Quest quest_;
    int surfaceThreatLevel_ = 0;
    int surfaceThreatDecayTurns_ = 0;
    mutable std::map<std::pair<int, int>, Chunk> chunks_;

    void generateChunk(Chunk& chunk) const {
        const u64 chunkSeed = splitmix64(seed_ + static_cast<u64>(chunk.cx * 131071ULL) + static_cast<u64>(chunk.cy));
        Dice dice(chunkSeed);
        for (int ly = 0; ly < CHUNK_SIZE; ++ly) {
            for (int lx = 0; lx < CHUNK_SIZE; ++lx) {
                const int wx = chunk.cx * CHUNK_SIZE + lx;
                const int wy = chunk.cy * CHUNK_SIZE + ly;

                const double e = fbmNoise(wx * 0.025, wy * 0.025, seed_, 4, 0.57);
                const double heat = fbmNoise(wx * 0.013 + 100.0, wy * 0.013 + 100.0, seed_ ^ 0xA5A5A5A5A5A5A5ULL, 4, 0.45);
                const double hum = fbmNoise(wx * 0.018 + 250.0, wy * 0.018 + 250.0, seed_ ^ 0x5A5A5A5A5A5A5ULL, 4, 0.5);
                const double cave = fbmNoise(wx * 0.09 + 40.0, wy * 0.09 + 40.0, seed_ ^ 0x1111111111111111ULL, 3, 0.62);
                const int elevation = static_cast<int>(std::round(e * 100.0));

                Tile tile;
                tile.elevation = elevation;
                if (e < 0.19) {
                    tile.type = heat > 0.55 ? TileType::Ice : TileType::Water;
                    tile.walkable = isWalkable(tile.type);
                    tile.mineable = false;
                    tile.richness = 0;
                } else if (e > 0.84) {
                    tile.type = cave > 0.55 ? TileType::Crystal : TileType::Stone;
                    tile.walkable = true;
                    tile.mineable = true;
                    tile.richness = dice.nextInt(2, 7);
                } else if (heat > 0.82 && hum < 0.35) {
                    tile.type = TileType::Lava;
                    tile.walkable = false;
                    tile.mineable = true;
                    tile.richness = dice.nextInt(1, 5);
                } else if (hum > 0.62 && e >= 0.35 && e <= 0.75) {
                    tile.type = TileType::Forest;
                    tile.walkable = true;
                    tile.mineable = true;
                    tile.richness = dice.nextInt(1, 4);
                } else if (hum < 0.25 && e < 0.45) {
                    tile.type = TileType::Sand;
                    tile.walkable = true;
                    tile.mineable = true;
                    tile.richness = dice.nextInt(1, 4);
                } else if (e > 0.63) {
                    tile.type = TileType::Stone;
                    tile.walkable = true;
                    tile.mineable = true;
                    tile.richness = dice.nextInt(1, 6);
                } else if ((wx * wx + wy * wy) % 37 == 0 && e > 0.4) {
                    tile.type = TileType::Metal;
                    tile.walkable = true;
                    tile.mineable = true;
                    tile.richness = dice.nextInt(2, 5);
                } else {
                    tile.type = TileType::Dirt;
                    tile.walkable = true;
                    tile.mineable = true;
                    tile.richness = dice.nextInt(1, 3);
                }

                chunk.tiles[ly * CHUNK_SIZE + lx] = tile;

                const double spawn = fbmNoise(wx * 0.11 + 777.0, wy * 0.11 + 777.0, seed_ ^ 0xABCD0000ULL, 2, 0.55);
                if (tile.walkable && spawn > 0.82 && (wx * wx + wy * wy) % 5 != 0) {
                    CreatureInstance ci;
                    ci.x = wx;
                    ci.y = wy;
                    const u64 creatureSeed = splitmix64(seed_ + static_cast<u64>(wx * wy));
                    ci.creature = makeCreature(tile.type, wx, wy, creatureSeed);
                    ci.aiSeed = splitmix64(creatureSeed ^ 0xAABBCCDD00112233ULL ^ seed_);
                    ci.behaviorTimer = static_cast<int>((ci.aiSeed % 3ULL) + 1);
                    ci.aggression = static_cast<int>(hashTo01(wx + 17, wy + 31, ci.aiSeed) * 80.0);
                    ci.movementDir = static_cast<std::uint32_t>(((wx * 31) ^ (wy * 17) ^ (seed_ & 0xFFFFFFFFu)) & 3u);
                    chunk.creatures.push_back(ci);
                }

                const double featureNoise = fbmNoise(wx * 0.07 + 19.0, wy * 0.07 + 19.0, seed_ ^ 0xCAFEF00DULL, 2, 0.6);
                if (tile.walkable && featureNoise > 0.93) {
                    SurfaceFeature feature;
                    feature.x = wx;
                    feature.y = wy;
                    feature.name = (tile.type == TileType::Crystal || tile.type == TileType::Metal)
                        ? "Derelict Relay"
                        : (tile.type == TileType::Forest ? "Seed Vault" : "Data Cache");
                    const int itemCount = dice.nextInt(1, 3);
                    for (int i = 0; i < itemCount; ++i) {
                        const u64 featureSeed = splitmix64(seed_ + static_cast<u64>(wx * 31ULL) + static_cast<u64>(wy * 17ULL) + static_cast<u64>(i * 100));
                        feature.contents.push_back(makeLootForTile(tile.type, featureSeed));
                    }
                    chunk.features.push_back(feature);
                }
            }
        }
        chunk.generated = true;
    }

    Chunk& ensureChunk(int cx, int cy) const {
        auto key = std::make_pair(cx, cy);
        auto it = chunks_.find(key);
        if (it == chunks_.end()) {
            Chunk chunk;
            chunk.cx = cx;
            chunk.cy = cy;
            auto inserted = chunks_.emplace(key, chunk);
            it = inserted.first;
        }
        if (!it->second.generated) {
            generateChunk(it->second);
        }
        return it->second;
    }

    Quest makeQuest() {
        const std::vector<std::string> questItems = {
            "Algae", "Biolight Bud", "Salt Crystal", "Sulfuric Cluster",
            "Metallic Ore", "Ancient Alloy", "Biogenic Sludge", "Refined Ore", "Xenocrystal"
        };
        const u64 qdSeed = splitmix64(seed_ + 0xCAFEBABEULL);
        Dice qd(qdSeed);
        Quest q;
        const u64 qTargetSeed = splitmix64(seed_ + 0x1234ULL);
        q.targetItem = chooseWord(questItems, qTargetSeed);
        q.targetCount = qd.nextInt(3, 8);
        q.rewardCredits = qd.nextInt(40, 120);
        q.description = "Collect " + std::to_string(q.targetCount) + " x " + q.targetItem + " from the local terrain.";
        return q;
    }
};

inline StarSystem makeSystem(int gx, int gy, u64 galaxySeed) {
    const std::vector<std::string> prefix = {"Ari", "Vex", "Or", "Syr", "Vel", "Nex", "Tol", "Zhe", "Pra", "Lyo"};
    const std::vector<std::string> middle = {"os", "ar", "in", "ex", "um", "ion", "ar", "th", "el", "ux"};
    const std::vector<std::string> suffix = {" I", " Prime", " Veil", " Reach", " Prime", " Core", " Belt", " Gate", " Delta", " Delta"};

    const std::vector<std::string> stars = {"Yellow Dwarf", "Red Giant", "Blue Dwarf", "Neutron", "White Dwarf", "Binary Pair"};
    const std::vector<std::string> biomes = {"Arid", "Icy", "Tropical", "Volcanic", "Crystal", "Mangrove", "Ashsteppe", "Tidefall"};

    const u64 gxSeed = static_cast<u64>(static_cast<std::uint32_t>(gx));
    const u64 gySeed = static_cast<u64>(static_cast<std::uint32_t>(gy));
    const u64 systemSeedInput = gxSeed * 0x9E3779B97F4A7C15ULL + gySeed;
    const u64 s = splitmix64(galaxySeed ^ systemSeedInput);
    Dice rng(s);

    StarSystem sys;
    sys.sx = gx;
    sys.sy = gy;
    const u64 systemNameSeed = splitmix64(s);
    sys.seed = splitmix64(s ^ 0xDEADBEEFULL);
    sys.name = proceduralName(systemNameSeed, prefix, suffix);
    const u64 starClassSeed = splitmix64(s + 1);
    sys.starClass = chooseWord(stars, starClassSeed);

    const int planetCount = rng.nextInt(3, 6);
    for (int i = 0; i < planetCount; ++i) {
        PlanetBlueprint p;
        const u64 planetSeedInput = sys.seed + static_cast<u64>(i) * 0x9E3779B97F4A7C15ULL;
        p.seed = splitmix64(planetSeedInput);
        const u64 planetBiomeSeed = splitmix64(p.seed + 0xBADC0DULL);
        p.biome = chooseWord(biomes, planetBiomeSeed);
        p.radius = rng.nextInt(60, 140);
        p.name = proceduralName(p.seed, middle, suffix) + " " + std::to_string(i + 1);
        sys.planets.push_back(p);
    }
    sys.station = makeStation(sys);
    return sys;
}

inline int jumpCost(int fromX, int fromY, int toX, int toY) {
    const int distance = std::abs(fromX - toX) + std::abs(fromY - toY);
    return 1 + distance;
}

inline bool buyFuel(Inventory& inv, Player& player) {
    if (player.fuel >= player.maxFuel) {
        std::cout << "Fuel tank already full.\n";
        return false;
    }
    const int missing = player.maxFuel - player.fuel;
    const int cost = missing * 4;
    if (inv.credits() < cost) {
        std::cout << "Not enough credits. Cost to top off is " << cost << ".\n";
        return false;
    }
    inv.addCredits(-cost);
    player.fuel = player.maxFuel;
    std::cout << "Refueled to " << player.maxFuel << ". Spent " << cost << " credits.\n";
    return true;
}

inline void printActiveMissions(const std::vector<Mission>& missions, const Inventory& inv) {
    if (missions.empty()) {
        std::cout << "  No active missions.\n";
        return;
    }
    for (const auto& m : missions) {
        std::cout << "  - " << m.title << " : " << inv.countContains(m.targetItem) << "/" << m.targetCount
                  << " " << m.targetItem
                  << " | reward " << m.rewardCredits << " credits, " << m.rewardFuel << " fuel\n";
    }
}

inline bool completeMissionAtStation(std::vector<Mission>& activeMissions,
                                    Inventory& inv,
                                    Player& player,
                                    int missionIndex,
                                    int systemX,
                                    int systemY) {
    if (missionIndex < 0 || missionIndex >= static_cast<int>(activeMissions.size())) {
        std::cout << "Invalid active mission index.\n";
        return false;
    }

    const auto it = activeMissions.begin() + missionIndex;
    if (inv.countContains(it->targetItem) < it->targetCount) {
        std::cout << "Mission not ready yet: " << it->title
                  << " (" << inv.countContains(it->targetItem) << "/" << it->targetCount << ")\n";
        return false;
    }

    inv.consumeContains(it->targetItem, it->targetCount);
    const int standingReward = stationRewardForDeliveringMission(*it);
    inv.addCredits(it->rewardCredits);
    player.fuel = std::min(player.maxFuel, player.fuel + it->rewardFuel);
    addStationStanding(player.stationStandings, systemX, systemY, standingReward);
    const int standing = stationStandingForPlayer(player, systemX, systemY);
    std::cout << "Mission completed at station: " << it->title << "\n";
    std::cout << "Reward: " << it->rewardCredits << " credits, " << it->rewardFuel << " fuel\n";
    std::cout << "Station standing +" << standingReward << " in this system (now " << standing << ").\n";
    activeMissions.erase(it);
    return true;
}

inline void printStationMenu(const SpaceStation& station,
                            const std::vector<Mission>& activeMissions,
                            const Inventory& inv,
                            int systemStanding) {
    std::cout << "\n=== STATION " << station.name << " ===\n";
    std::cout << "Standing: " << systemStanding << " (" << stationFactionTierName(stationFactionTierFromReputation(systemStanding)) << ")\n";
    std::cout << "=== TRADE OFFERS ===\n";
    for (std::size_t i = 0; i < station.buyOffers.size(); ++i) {
        const auto& offer = station.buyOffers[i];
        const int buyPrice = stationFactionBuyPrice(offer.buyPrice, systemStanding);
        const int sellPrice = stationFactionSellPrice(offer.sellPrice, systemStanding);
        std::cout << "  b" << (i + 1) << ") buy " << offer.item << " for " << buyPrice << " credits\n"
                  << "  s" << (i + 1) << ") sell " << offer.item << " for " << sellPrice << " credits\n";
    }
    if (station.buyOffers.empty()) {
        std::cout << "  No trade offers available.\n";
    }

    std::cout << "=== MISSION BOARD ===\n";
    if (station.missionOffers.empty()) {
        std::cout << "  No missions available.\n";
    } else {
        for (std::size_t i = 0; i < station.missionOffers.size(); ++i) {
            const auto& m = station.missionOffers[i];
            const bool alreadyTaken = hasMissionId(activeMissions, m.id);
            std::cout << "  a" << (i + 1) << ") " << m.title
                      << " | reward " << m.rewardCredits << " credits, " << m.rewardFuel << " fuel"
                      << " | " << (alreadyTaken ? "already active" : "available")
                      << "\n";
        }
    }
    std::cout << "--- ACTIVE MISSIONS (turn in with c#) ---\n";
    for (std::size_t i = 0; i < activeMissions.size(); ++i) {
        const auto& m = activeMissions[i];
        std::cout << "  c" << (i + 1) << ") " << m.title << " (" << inv.countContains(m.targetItem) << "/"
                  << m.targetCount << " " << m.targetItem << ")\n";
    }
    if (activeMissions.empty()) {
        std::cout << "  No active missions.\n";
    }
    std::cout << "--- AVAILABLE MISSIONS ---\n";
    bool hasAvailableMissions = false;
    for (std::size_t i = 0; i < station.missionOffers.size(); ++i) {
        const auto& m = station.missionOffers[i];
        const bool alreadyTaken = hasMissionId(activeMissions, m.id);
        if (!alreadyTaken) {
            hasAvailableMissions = true;
            std::cout << "  a" << (i + 1) << ") " << m.title << "\n";
        }
    }
    if (!hasAvailableMissions) {
        std::cout << "  No additional missions available.\n";
    }
    std::cout << "Commands: b# buy, s# sell, a# accept mission, c# turn in mission, i inventory, r return\n";
}

