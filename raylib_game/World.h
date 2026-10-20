#pragma once
// =============================================================================
//  World.h  (GROUP FILE)
//  The shared testing world. It owns the agents and the food and runs the
//  generation loop:
//
//    FORAGING (25 s)  agents compete for food that spawns on a time-based counter
//         |
//    REPORT   (10 s)  1. Hybridization check (pairs near each other when time is up)
//         |           2. Ranking by food eaten
//         |           3. Natural selection: one or two agents are removed
//         |           4. Evolution: the top 3 upgrade their weakest gene, and
//         |              the best survivors reproduce if the population is low
//         v
//    RESET            food respawns, agents warp to new spots, next generation
// =============================================================================
#include <vector>
#include <string>
#include "Config.h"
#include "Food.h"
#include "Player.h"
#include "Effects.h"
#include "Hud.h"

enum Phase { PHASE_FORAGING, PHASE_REPORT };

struct LogEntry {
    std::string text;
    Color color;
    float age;
};

struct HybridAttempt {
    Player* wanderer;
    Player* sensor;
    float roll;          // random number 0..1; success if roll < HYBRID_CHANCE
    bool success;
    Player* child;       // the hybrid that was born (after REPORT_T_BIRTH)
};

struct EvolutionResult {
    Player* agent;
    int rank;            // 0 = gold, 1 = silver, 2 = bronze
    int geneIndex;
    float oldValue;
    float newValue;
};

struct RoundReport {
    std::vector<Player*> ranking;            // best to worst when time ran out
    std::vector<HybridAttempt> hybrids;
    std::vector<Player*> eliminated;
    std::vector<std::string> eliminationReasons;
    std::vector<EvolutionResult> evolutions;
    std::vector<Player*> offspring;
    float avgFood[SPECIES_COUNT];            // food per agent for each species
    int population[SPECIES_COUNT];
    int winner;                              // species with the best food per agent (-1 = none)
};

struct GenerationStats {
    float avgFood[SPECIES_COUNT];
    int population[SPECIES_COUNT];
    int winner;
};

class World {
public:
    World();
    ~World();

    void init(Texture2D wandererTexture, Texture2D sensorTexture, Texture2D hybridTexture);
    void restart();
    void step();                  // advance the simulation by one fixed step (SIM_DT)
    void endRoundNow();           // N key: jump to the end of the round (for demos)
    void draw(const ViewSettings& view) const;

    // Events reported by the agents. All the visual and sound feedback for
    // these events is created here so it looks the same for every agent.
    void onFoodEaten(Player& eater, const Food& food);
    void onFoodStolen(Player& thief, int victimId, Vector2 where);
    void onBeamFired(const Player& agent);
    void onTargetLocked(const Player& agent);
    void log(const std::string& text, Color color);

    // Queries
    Player* findAgent(int id) const;
    Player* agentAt(Vector2 point, bool rotateSprites) const;
    int countAlive(Species s) const;
    int countAlive() const;
    int activeFoodCount() const;
    int foodThisRound(Species s) const;
    const char* reportStepTitle() const;
    const char* reportStepRule() const;

    // Shared state (read by the agents and the HUD)
    std::vector<Player*> agents;
    std::vector<Food> foods;
    Effects fx;
    Texture2D textures[SPECIES_COUNT];
    std::vector<LogEntry> events;
    std::vector<GenerationStats> history;
    RoundReport report;
    Phase phase;
    int generation;
    float roundTime;              // seconds into the current round
    float reportTime;             // seconds into the end-of-round report
    float time;                   // total simulated seconds
    int speciesWins[SPECIES_COUNT];
    int steals[SPECIES_COUNT];    // total food stolen by each species

private:
    Player* createAgent(Species species, Vector2 position);
    Vector2 randomOpenSpot(float margin) const;
    void spawnFood();
    void startRound();
    void stepForaging();
    void beginReport();
    void stepReport();
    void planHybrids();
    void birthHybrids();
    void planEliminations();
    void applyEliminations();
    void applyEvolution();
    void spawnOffspring(Player* parent, const char* why);
    void deleteEliminated();

    void drawArena() const;
    void drawFood() const;
    void drawReportOverlays(bool rotateSprites) const;

    float foodTimer;
    Vector2 patches[FOOD_PATCHES];
    int nextId;
    int serial[SPECIES_COUNT];
    float lockSoundTimer;
};
