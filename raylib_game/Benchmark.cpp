#include "Benchmark.h"
#include <cstdio>
#include <fstream>

// The boats vector order is the tie-break priority: first in the list wins ties.
void SetupTrial(Simulation& sim, Preset preset, uint32_t seed, bool swapped, float seconds) {
    sim.setup(preset, seed, seconds);
    if (!swapped) {
        sim.addBoat(CONTROLLER_STRIKER, TRIAL_BERTH_A, "STRIKER");
        sim.addBoat(CONTROLLER_NAVIGATOR, TRIAL_BERTH_B, "NAVIGATOR");
    } else {
        sim.addBoat(CONTROLLER_NAVIGATOR, TRIAL_BERTH_A, "NAVIGATOR");
        sim.addBoat(CONTROLLER_STRIKER, TRIAL_BERTH_B, "STRIKER");
    }
}

void SetupIsolated(Simulation& sim, Preset preset, uint32_t seed, ControllerType controller) {
    sim.setup(preset, seed, TRIAL_SECONDS);
    sim.addBoat(controller, ISOLATED_BERTH, ControllerName(controller));
}

void RunToEnd(Simulation& sim) {
    while (!sim.isFinished()) {
        sim.step();
        sim.events.clear();
    }
}

int CompareBoats(const RescueBoat& a, const RescueBoat& b) {
    int sa = a.metrics.score(), sb = b.metrics.score();
    if (sa != sb) return sa > sb ? 1 : -1;
    bool ha = a.metrics.hasAverageCycle(), hb = b.metrics.hasAverageCycle();
    if (ha && hb) {
        float ca = a.metrics.averageCycle(), cb = b.metrics.averageCycle();
        if (fabsf(ca - cb) < 0.001f) return 0;
        return ca < cb ? 1 : -1;
    }
    if (ha != hb) return ha ? 1 : -1;
    return 0;
}

void BenchmarkRunner::start(int count, uint32_t first, float roundSeconds) {
    seedCount = count;
    firstSeed = first;
    seconds = roundSeconds;
    rows.clear();
    jobs.clear();
    nextJob = 0;
    for (int p = 0; p < PRESET_COUNT; p++) {
        for (int s = 0; s < count; s++) {
            for (int kind = 0; kind < 4; kind++) {
                Job j = { (Preset)p, first + (uint32_t)s, kind };
                jobs.push_back(j);
            }
        }
    }
}

static BenchmarkRow MakeRow(const Simulation& sim, const RescueBoat& b, const char* mode, const char* run, bool priority) {
    BenchmarkRow r;
    r.seed = sim.seed;
    r.preset = sim.preset;
    r.mode = mode;
    r.run = run;
    r.controller = b.type;
    r.berthNumber = sim.harbor.berths[b.berth].number;
    r.tiePriority = priority;
    r.metrics = b.metrics;
    r.result = "-";
    return r;
}

bool BenchmarkRunner::runNextJob() {
    if (finished()) return false;
    const Job job = jobs[nextJob++];
    if (job.kind < 2) {
        ControllerType controller = job.kind == 0 ? CONTROLLER_STRIKER : CONTROLLER_NAVIGATOR;
        SetupIsolated(sim, job.preset, job.seed, controller);
        RunToEnd(sim);
        rows.push_back(MakeRow(sim, *sim.boats[0], "isolated", "-", true));
    } else {
        bool swapped = job.kind == 3;
        SetupTrial(sim, job.preset, job.seed, swapped);
        RunToEnd(sim);
        int verdict = CompareBoats(*sim.boats[0], *sim.boats[1]);
        for (int i = 0; i < 2; i++) {
            BenchmarkRow r = MakeRow(sim, *sim.boats[i], "head_to_head", swapped ? "B" : "A", i == 0);
            int mine = i == 0 ? verdict : -verdict;
            r.result = mine > 0 ? "win" : (mine < 0 ? "loss" : "draw");
            rows.push_back(r);
        }
    }
    return !finished();
}

bool BenchmarkRunner::writeCsv(const std::string& path) const {
    std::ofstream out(path.c_str());
    if (!out) return false;
    out << "seed,scenario,mode,run,controller,berth,tie_priority,deliveries,collisions,"
           "distance_m,avg_delivery_cycle_s,score,result\n";
    for (size_t i = 0; i < rows.size(); i++) {
        const BenchmarkRow& r = rows[i];
        char cycle[32];
        if (r.metrics.hasAverageCycle()) snprintf(cycle, sizeof(cycle), "%.2f", r.metrics.averageCycle());
        else snprintf(cycle, sizeof(cycle), "NA");
        char line[256];
        snprintf(line, sizeof(line), "%u,%s,%s,%s,%s,%d,%s,%d,%d,%.1f,%s,%d,%s\n",
                 r.seed, PresetName(r.preset), r.mode.c_str(), r.run.c_str(), ControllerName(r.controller),
                 r.berthNumber, r.tiePriority ? "yes" : "no", r.metrics.deliveries, r.metrics.collisions,
                 r.metrics.distanceMeters(), cycle, r.metrics.score(), r.result.c_str());
        out << line;
    }
    return true;
}

ControllerSummary BenchmarkRunner::summary(Preset preset, const char* mode, ControllerType controller) const {
    ControllerSummary s;
    for (size_t i = 0; i < rows.size(); i++) {
        const BenchmarkRow& r = rows[i];
        if (r.preset != preset || r.controller != controller || r.mode != mode) continue;
        s.runs++;
        s.deliveries += r.metrics.deliveries;
        s.collisions += r.metrics.collisions;
        s.score += r.metrics.score();
        s.distance += r.metrics.distanceMeters();
        if (r.metrics.hasAverageCycle()) { s.cycleTotal += r.metrics.averageCycle(); s.cycleRuns++; }
        if (r.result == "win") s.wins++;
        if (r.result == "draw") s.draws++;
    }
    return s;
}
