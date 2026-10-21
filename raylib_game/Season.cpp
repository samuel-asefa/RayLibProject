#include "Season.h"
#include "Benchmark.h"
#include <algorithm>
#include <cstdio>

static const char LETTER[CONTROLLER_COUNT] = { 'S', 'N', 'H' };

FleetMember Season::makeMember(ControllerType type, const std::string& origin) {
    FleetMember m;
    m.type = type;
    serial[type]++;
    char name[16];
    snprintf(name, sizeof(name), "%c%d", LETTER[type], serial[type]);
    m.name = name;
    m.genes = RescueBoat::StockGenes(type);
    m.wins = 0;
    m.bornGeneration = generation;
    m.origin = origin;
    return m;
}

int Season::countType(ControllerType type) const {
    int n = 0;
    for (size_t i = 0; i < fleet.size(); i++) if (fleet[i].type == type) n++;
    return n;
}

void Season::begin(Simulation& sim, Preset p, uint32_t s) {
    preset = p;
    seed = s;
    generation = 1;
    inReport = false;
    reportTime = 0.0f;
    rng.reseed((uint64_t)s * 977u + 31u);
    for (int i = 0; i < CONTROLLER_COUNT; i++) serial[i] = 0;
    fleet.clear();
    history.clear();
    report = SeasonReport();
    for (int i = 0; i < SEASON_STRIKERS; i++) fleet.push_back(makeMember(CONTROLLER_STRIKER, "founder"));
    for (int i = 0; i < SEASON_NAVIGATORS; i++) fleet.push_back(makeMember(CONTROLLER_NAVIGATOR, "founder"));
    startRound(sim);
}

// THE WORLD RESET: a fresh harbor with a new capsule schedule, every boat back
// at its berth with its (possibly evolved) genes.
void Season::startRound(Simulation& sim) {
    sim.setup(preset, seed + (uint32_t)generation * 7919u, SEASON_SECONDS,
              SEASON_CAPSULES_AT_START, SEASON_SPAWN_INTERVAL, SEASON_SCHEDULE_SIZE);
    for (size_t i = 0; i < fleet.size() && (int)i < BERTH_COUNT; i++) {
        RescueBoat* boat = sim.addBoat(fleet[i].type, (int)i, fleet[i].name);
        boat->genes = fleet[i].genes;
    }
    inReport = false;
    reportTime = 0.0f;
}

void Season::addOffspring(const FleetMember& parent, const char* why) {
    FleetMember child = makeMember(parent.type, std::string("child of ") + parent.name + " (" + why + ")");
    for (size_t g = 0; g < child.genes.size() && g < parent.genes.size(); g++) {
        Gene& gene = child.genes[g];
        gene.value = parent.genes[g].value * rng.range(1.0f - OFFSPRING_MUTATION, 1.0f + OFFSPRING_MUTATION);
        gene.value = Clamp(gene.value, fminf(gene.start, gene.limit), fmaxf(gene.start, gene.limit));
        gene.level = parent.genes[g].level;
    }
    fleet.push_back(child);
    report.born.push_back(child.name + " (" + child.origin + ")");
}

void Season::concludeRound(Simulation& sim) {
    report = SeasonReport();
    inReport = true;
    reportTime = 0.0f;
    int n = (int)sim.boats.size();

    // 1) Ranking (fleet[i] sailed boats[i])
    std::vector<int> order;
    for (int i = 0; i < n; i++) order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&sim](int a, int b) { return CompareBoats(*sim.boats[a], *sim.boats[b]) > 0; });
    for (size_t r = 0; r < order.size(); r++) {
        const RescueBoat* b = sim.boats[order[r]];
        int levels = 0;
        for (size_t g = 0; g < b->genes.size(); g++) levels += b->genes[g].level;
        SeasonResult res = { b->name, b->type, b->metrics, levels };
        report.ranking.push_back(res);
    }
    SeasonHistory h;
    for (int t = 0; t < CONTROLLER_COUNT; t++) { h.averageScore[t] = 0.0f; h.count[t] = 0; }
    for (int i = 0; i < n; i++) { h.averageScore[sim.boats[i]->type] += sim.boats[i]->metrics.score(); h.count[sim.boats[i]->type]++; }
    for (int t = 0; t < CONTROLLER_COUNT; t++) if (h.count[t] > 0) h.averageScore[t] /= h.count[t];
    history.push_back(h);
    if (!order.empty()) fleet[order[0]].wins++;

    // 2) Hybridization: closest Striker + Navigator pairs at the horn roll once
    struct Pair { int striker; int navigator; float distance; };
    std::vector<Pair> pairs;
    for (int i = 0; i < n; i++) {
        if (sim.boats[i]->type != CONTROLLER_STRIKER) continue;
        for (int j = 0; j < n; j++) {
            if (sim.boats[j]->type != CONTROLLER_NAVIGATOR) continue;
            float d = Vector2Distance(sim.boats[i]->position, sim.boats[j]->position);
            if (d <= HYBRID_RANGE) { Pair p = { i, j, d }; pairs.push_back(p); }
        }
    }
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.distance < b.distance; });
    std::vector<int> used;
    std::vector<FleetMember> newHybrids;
    for (size_t k = 0; k < pairs.size() && report.hybrids.size() < 2; k++) {
        if (std::find(used.begin(), used.end(), pairs[k].striker) != used.end()) continue;
        if (std::find(used.begin(), used.end(), pairs[k].navigator) != used.end()) continue;
        used.push_back(pairs[k].striker);
        used.push_back(pairs[k].navigator);
        const FleetMember& s = fleet[pairs[k].striker];
        const FleetMember& v = fleet[pairs[k].navigator];
        HybridRoll roll;
        roll.striker = s.name;
        roll.navigator = v.name;
        roll.roll = rng.uniform();
        bool room = countType(CONTROLLER_HYBRID) + (int)newHybrids.size() < SEASON_MAX_HYBRIDS;
        roll.success = room && roll.roll < HYBRID_CHANCE;
        if (roll.success) {
            // Crossover: sonar genes are the parents' average, feeler reach comes from the Striker
            FleetMember child = makeMember(CONTROLLER_HYBRID, s.name + " x " + v.name);
            // Crossover: sight = average of the X-wing's detect range and the boat's sonar range;
            // the missile genes come from the X-wing (reload 20% slower, blast 80% as big)
            Gene& sight = child.genes[GENE_SONAR_RANGE];
            Gene& reload = child.genes[GENE_PING_INTERVAL];
            Gene& blast = child.genes[GENE_SPECIAL];
            sight.value = Clamp((s.genes[GENE_SONAR_RANGE].value + v.genes[GENE_SONAR_RANGE].value) * 0.5f, sight.start, sight.limit);
            reload.value = Clamp(s.genes[GENE_PING_INTERVAL].value * 1.2f, reload.limit, reload.start);
            blast.value = Clamp(s.genes[GENE_SPECIAL].value * 0.8f, blast.start, blast.limit);
            roll.child = child.name;
            newHybrids.push_back(child);
        }
        report.hybrids.push_back(roll);
    }

    // 3) Retirement (worst first). The last Striker or Navigator is protected.
    std::vector<int> retired;
    for (int r = (int)order.size() - 1; r >= 0 && (int)retired.size() < 2; r--) {
        int i = order[r];
        ControllerType type = fleet[i].type;
        int sameType = countType(type);
        for (size_t k = 0; k < retired.size(); k++) if (fleet[retired[k]].type == type) sameType--;
        if (type != CONTROLLER_HYBRID && sameType <= 1) continue;
        const BoatMetrics& m = sim.boats[i]->metrics;
        if (retired.empty()) {
            retired.push_back(i);
            report.retired.push_back(fleet[i].name);
            report.retiredReasons.push_back(TextFormat("last place, %d pts", m.score()));
        } else if (m.deliveries == 0) {
            retired.push_back(i);
            report.retired.push_back(fleet[i].name);
            report.retiredReasons.push_back("no deliveries");
        } else {
            break;
        }
    }

    // 4) Evolution: the top 3 boats that delivered something
    const float fractions[3] = { EVOLVE_GOLD, EVOLVE_SILVER, EVOLVE_BRONZE };
    int rank = 0;
    for (size_t r = 0; r < order.size() && rank < 3; r++) {
        int i = order[r];
        RescueBoat* boat = sim.boats[i];
        if (boat->metrics.deliveries == 0) continue;
        if (std::find(retired.begin(), retired.end(), i) != retired.end()) continue;
        int g = boat->chooseGeneToEvolve();
        if (g >= 0) {
            EvolutionNote note;
            note.name = fleet[i].name;
            note.type = fleet[i].type;
            note.before = fleet[i].genes[g];
            Gene& gene = fleet[i].genes[g];
            gene.value += (gene.limit - gene.value) * fractions[rank];
            gene.level++;
            note.after = gene;
            note.rank = rank;
            report.evolved.push_back(note);
        }
        rank++;
    }

    // Apply the changes to the fleet (keep the ranking order: best boats get the first berths)
    std::vector<FleetMember> next;
    for (size_t r = 0; r < order.size(); r++) {
        int i = order[r];
        if (std::find(retired.begin(), retired.end(), i) == retired.end()) next.push_back(fleet[i]);
    }
    fleet = next;
    for (size_t k = 0; k < newHybrids.size() && (int)fleet.size() < SEASON_MAX_FLEET; k++) {
        fleet.push_back(newHybrids[k]);
        report.born.push_back(newHybrids[k].name + " (hybrid of " + newHybrids[k].origin + ")");
    }

    // 5) Reproduction: endangered types first, then the best survivors
    const ControllerType pure[2] = { CONTROLLER_STRIKER, CONTROLLER_NAVIGATOR };
    for (int t = 0; t < 2; t++) {
        if (countType(pure[t]) >= 2 || (int)fleet.size() >= SEASON_MAX_FLEET) continue;
        for (size_t i = 0; i < fleet.size(); i++) {
            if (fleet[i].type == pure[t]) { FleetMember parent = fleet[i]; addOffspring(parent, "endangered"); break; }
        }
    }
    size_t parent = 0;
    while ((int)fleet.size() < SEASON_MIN_FLEET && parent < fleet.size()) {
        FleetMember p = fleet[parent++];
        addOffspring(p, "top survivor");
    }
}

bool Season::advanceReport(Simulation& sim, float seconds) {
    if (!inReport) return false;
    reportTime += seconds;
    if (reportTime < SEASON_REPORT_SECONDS) return false;
    generation++;
    startRound(sim);
    return true;
}
