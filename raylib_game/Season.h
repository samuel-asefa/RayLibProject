#pragma once
// =============================================================================
//  Season.h  -  TRAINING SEASON: the evolution rules from the assignment rubric,
//  run on the same Simulation, harbor and scoring as the Trial.
//
//  A fleet of 3 Strikers and 3 Navigators trains together. After every 70 s round:
//   1. Ranking      by score (tie-break: faster average delivery cycle)
//   2. Hybrids      every Striker + Navigator pair within HYBRID_RANGE when the horn
//                   sounds rolls once; below HYBRID_CHANCE a Hybrid joins the fleet
//   3. Retirement   last place retires, plus one more boat if it delivered nothing;
//                   the last Striker or Navigator is never retired
//   4. Evolution    the top 3 evolve the gene that held them back most
//                   (gold 40%, silver 28%, bronze 18% of the gap to its limit)
//   5. Reproduction an endangered type (fewer than 2 boats) gets a child from its
//                   best boat; then the best survivors refill the fleet to 5
//   6. Reset        a fresh harbor round with new capsules; everyone back at berth
// =============================================================================
#include "Simulation.h"
#include <string>
#include <vector>

struct FleetMember {
    ControllerType type;
    std::string name;
    std::vector<Gene> genes;
    int wins;
    int bornGeneration;
    std::string origin;
};

struct SeasonResult { std::string name; ControllerType type; BoatMetrics metrics; int levels; };
struct HybridRoll { std::string striker; std::string navigator; float roll; bool success; std::string child; };
struct EvolutionNote { std::string name; ControllerType type; Gene before; Gene after; int rank; };

struct SeasonReport {
    std::vector<SeasonResult> ranking;
    std::vector<HybridRoll> hybrids;
    std::vector<std::string> retired;
    std::vector<std::string> retiredReasons;
    std::vector<EvolutionNote> evolved;
    std::vector<std::string> born;
};

struct SeasonHistory { float averageScore[CONTROLLER_COUNT]; int count[CONTROLLER_COUNT]; };

class Season {
public:
    void begin(Simulation& sim, Preset preset, uint32_t seed);
    void startRound(Simulation& sim);
    void concludeRound(Simulation& sim);          // call once when the round's horn sounds
    bool advanceReport(Simulation& sim, float seconds);   // true when the next round has started

    Preset preset;
    uint32_t seed;
    int generation;
    bool inReport;
    float reportTime;
    std::vector<FleetMember> fleet;
    SeasonReport report;
    std::vector<SeasonHistory> history;

private:
    FleetMember makeMember(ControllerType type, const std::string& origin);
    void addOffspring(const FleetMember& parent, const char* why);
    int countType(ControllerType type) const;

    Rng rng;
    int serial[CONTROLLER_COUNT];
};
