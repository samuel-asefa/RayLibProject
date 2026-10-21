#pragma once
// =============================================================================
//  Benchmark.h  -  fair, repeatable comparisons using the real Simulation.
//
//  For every preset and seed it runs:
//   * ISOLATED   Striker alone, then Navigator alone, from the same berth with the
//                same capsule schedule: pure controller performance.
//   * HEAD-TO-HEAD two shared races. Run A: Striker in berth 3, Navigator in
//                berth 6, Striker wins exact ties. Run B: berths swapped and
//                Navigator wins exact ties. This measures competition for the
//                same capsules while cancelling out berth and priority luck.
//  Results go to a CSV file. Nothing is estimated: every number comes from a
//  finished simulation run.
// =============================================================================
#include "Simulation.h"
#include <string>
#include <vector>

const int TRIAL_BERTH_A = 2;      // berth 3 on the quay
const int TRIAL_BERTH_B = 5;      // berth 6
const int ISOLATED_BERTH = 3;     // berth 4

void SetupTrial(Simulation& sim, Preset preset, uint32_t seed, bool swapped, float seconds = TRIAL_SECONDS);
void SetupIsolated(Simulation& sim, Preset preset, uint32_t seed, ControllerType controller);
void RunToEnd(Simulation& sim);
// +1 if a ranks above b, -1 if below, 0 for a draw: score first, then the
// lower average delivery-cycle time (a boat with no delivery has no average).
int CompareBoats(const RescueBoat& a, const RescueBoat& b);

struct BenchmarkRow {
    uint32_t seed;
    Preset preset;
    std::string mode;          // "isolated" or "head_to_head"
    std::string run;           // "-" for isolated, "A"/"B" for head-to-head
    ControllerType controller;
    int berthNumber;
    bool tiePriority;
    BoatMetrics metrics;
    std::string result;        // head-to-head: win / loss / draw
};

struct ControllerSummary {
    int runs = 0;
    float deliveries = 0, collisions = 0, score = 0, distance = 0, cycleTotal = 0;
    int cycleRuns = 0;
    int wins = 0, draws = 0;
};

class BenchmarkRunner {
public:
    void start(int seedCount, uint32_t firstSeed, float seconds = TRIAL_SECONDS);
    bool runNextJob();                  // returns false when everything is done
    bool finished() const { return nextJob >= (int)jobs.size(); }
    float progress() const { return jobs.empty() ? 1.0f : (float)nextJob / jobs.size(); }
    bool writeCsv(const std::string& path) const;
    ControllerSummary summary(Preset preset, const char* mode, ControllerType controller) const;

    std::vector<BenchmarkRow> rows;
    int seedCount;
    uint32_t firstSeed;

private:
    struct Job { Preset preset; uint32_t seed; int kind; };   // kind 0/1 isolated, 2/3 head-to-head A/B
    std::vector<Job> jobs;
    int nextJob;
    float seconds;
    Simulation sim;
};
