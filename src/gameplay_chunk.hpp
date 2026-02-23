#pragma once

#include "gameplay_api.hpp"

struct Recipe {
    std::string name;
    std::vector<std::pair<std::string, int>> ingredients;
    Loot result;
    CraftedModule requiredModule = CraftedModule::None;
    int requiredModuleLevel = 0;
    CraftedModule grantsModule = CraftedModule::None;
    int grantsModuleLevel = 0;
};

enum class SurfaceRenderMode {
    Ascii = 0,
    ProceduralGraphics = 1
};

enum class SurfaceTerrainPassMode {
    LightmapOnly = 0,
    BiomeOnly = 1,
    FullBlend = 2
};

enum class SurfaceWorldEventType {
    None = 0,
    DustSquall = 1,
    GeomagneticPulse = 2,
    AuroraGlow = 3
};

struct SurfaceRenderProfile {
    double frameTimeMs = 0.0;
    double proceduralPassMs = 0.0;
    double vertexBuildMs = 0.0;
    double asciiPassMs = 0.0;
    double tileBatchPassMs = 0.0;
    double overlayPassMs = 0.0;
    int tileRenderCount = 0;
};

struct SurfaceWeatherState {
    int turn = 0;
    double timeOfDay = 0.2;
    bool stormActive = false;
    int stormTurnsRemaining = 0;
    int stormCooldown = 0;
    double stormIntensity = 0.0;
    SurfaceWorldEventType activeEvent = SurfaceWorldEventType::None;
    int eventTurnsRemaining = 0;
    int eventCooldown = 0;
    double eventIntensity = 0.0;
    double visibility = 1.0;
    double lightMultiplier = 1.0;
    double creatureActivity = 1.0;
    double movementMultiplier = 1.0;
    double radiation = 0.0;
};

SurfaceWeatherState makeDefaultSurfaceWeatherState();
void advanceSurfaceWeather(SurfaceWeatherState& weather, u64 planetSeed, int worldX, int worldY);
bool shouldCreatureEngage(const SurfaceWeatherState& weather,
                         const Planet& planet,
                         const Player& player,
                         u64 seed,
                         int creatureAggressionMemory = 0);

void visitStation(const SpaceStation& station, Inventory& inv, Player& player, std::vector<Mission>& activeMissions, int systemX, int systemY);
void printGalaxyView(int shipX, int shipY, const Player& player, const StarSystem& current, const std::vector<StarSystem>& nearby);
void printPlanetList(const StarSystem& sys);
void printSurfaceMinimap(const Planet& planet, const Player& player, int radius = 10);
void renderSurface(const Planet& planet,
                  const Player& player,
                  SurfaceRenderMode mode,
                  SurfaceTerrainPassMode terrainPassMode = SurfaceTerrainPassMode::FullBlend,
                  SurfaceRenderProfile* profiling = nullptr,
                  const SurfaceWeatherState* weather = nullptr);
std::vector<Loot> creatureLoot(const Creature& c, u64 seed);
std::vector<Recipe> makeRecipes(u64 seed, const Player& player, int systemX, int systemY);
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
              const Planet* currentPlanet = nullptr);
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
              std::optional<Planet>& currentPlanet);
void showRecipes(const std::vector<Recipe>& recipes, const Inventory& inv, const Player& player);
bool canCraft(const Inventory& inv, const Recipe& recipe, const Player& player);
bool craft(const std::vector<Recipe>& recipes, Inventory& inv, int selection, Player& player);
bool useConsumable(Inventory& inv, Player& player);
void applyStepCosts(Player& player, const Tile& tile, const SurfaceWeatherState* weather = nullptr);
void randomSurfaceEvent(Player& player, Inventory& inventory, u64 seed, const SurfaceWeatherState* weather = nullptr);
void updateSurfaceCreatures(Planet& planet, const Player& player, const SurfaceWeatherState* weather);
void addLoot(Inventory& inv, const std::vector<Loot>& loot);
bool runCombat(Player& player, Inventory& inv, const CreatureInstance& enemy, u64 seed);
void updateQuest(Planet& planet, Inventory& inv, Player& player, int systemX, int systemY);
