// =============================================================================
//  game.cpp  -  TIDELINE: Autonomous Harbor Rescue
//
//  Window, input and the main loop. The loop:
//    1. reads input (keys and clicks never steer a boat - the boats are autonomous)
//    2. advances the Simulation in fixed 1/60 s steps (1x, 2x or 4x = 1, 2 or 4
//       steps of real time per frame; the steps themselves are identical)
//    3. hands simulation events to the visual effects and sounds
//    4. draws the harbor, then the interface
//
//  Command line (no window):
//    tideline --benchmark [seeds] [file.csv]   run the benchmark and write a CSV
//    tideline --selftest                        check determinism and the rules
// =============================================================================
#include "raylib.h"
#include "Config.h"
#include "Simulation.h"
#include "Benchmark.h"
#include "Season.h"
#include "Render.h"
#include "Screens.h"
#include "Sfx.h"
#include "Ui.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

// -----------------------------------------------------------------------------
// Find the resources folder no matter where the program was launched from:
// look next to the executable, next to the working directory, and in their
// parent folders (Visual Studio puts the .exe several folders deep).
// -----------------------------------------------------------------------------
static std::string FindResourceFolder() {
    const char* starts[2] = { GetApplicationDirectory(), GetWorkingDirectory() };
    for (int s = 0; s < 2; s++) {
        std::string dir = starts[s];
        for (int up = 0; up < 8; up++) {
            std::string a = dir + "/resources";
            std::string b = dir + "/raylib_game/resources";
            if (FileExists((a + "/anonymous_pro_bold.ttf").c_str())) return a;
            if (FileExists((b + "/anonymous_pro_bold.ttf").c_str())) return b;
            std::string parent = GetPrevDirectoryPath(dir.c_str());
            if (parent == dir || parent.empty()) break;
            dir = parent;
        }
    }
    return "";
}

static void PrintSummary(const BenchmarkRunner& bench) {
    printf("\n%-16s %-10s | %-26s | %-22s\n", "", "", "ISOLATED (mean per run)", "HEAD-TO-HEAD");
    printf("%-16s %-10s | %5s %5s %6s %8s | %8s %6s %6s\n", "scenario", "controller", "deliv", "coll", "score", "cycle", "wins", "draws", "score");
    for (int p = 0; p < PRESET_COUNT; p++) {
        for (int k = 0; k < 2; k++) {
            ControllerType t = k == 0 ? CONTROLLER_STRIKER : CONTROLLER_NAVIGATOR;
            ControllerSummary iso = bench.summary((Preset)p, "isolated", t);
            ControllerSummary h2h = bench.summary((Preset)p, "head_to_head", t);
            char cycle[16];
            if (iso.cycleRuns > 0) snprintf(cycle, sizeof(cycle), "%.1fs", iso.cycleTotal / iso.cycleRuns);
            else snprintf(cycle, sizeof(cycle), "N/A");
            printf("%-16s %-10s | %5.2f %5.2f %6.0f %8s | %3d/%-4d %6d %6.0f\n", k == 0 ? PresetName((Preset)p) : "",
                   ControllerName(t), iso.deliveries / iso.runs, iso.collisions / iso.runs, iso.score / iso.runs, cycle,
                   h2h.wins, h2h.runs, h2h.draws, h2h.score / h2h.runs);
        }
    }
}

static int RunBenchmarkCommand(int seeds, const char* csvPath) {
    SetTraceLogLevel(LOG_WARNING);
    BenchmarkRunner bench;
    bench.start(seeds, 1);
    while (bench.runNextJob()) {}
    PrintSummary(bench);
    if (bench.writeCsv(csvPath)) printf("\nWrote %d rows to %s\n", (int)bench.rows.size(), csvPath);
    else { printf("\nCould not write %s\n", csvPath); return 1; }
    return 0;
}

// -----------------------------------------------------------------------------
// Self-test: checks the rules on real runs and prints PASS / FAIL.
// -----------------------------------------------------------------------------
static bool Check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    return ok;
}

static int RunSelfTest() {
    SetTraceLogLevel(LOG_WARNING);
    bool all = true;
    printf("TIDELINE self-test\n");

    // 1. Same seed -> identical round, step for step
    Simulation a, b;
    SetupTrial(a, PRESET_ISLAND_CHANNELS, 42, false);
    SetupTrial(b, PRESET_ISLAND_CHANNELS, 42, false);
    RunToEnd(a);
    // b is advanced in uneven chunks, the way 1x / 2x / 4x and pausing would
    int chunk = 0;
    while (!b.isFinished()) { int n = 1 + (chunk++ % 4); for (int i = 0; i < n && !b.isFinished(); i++) b.step(); b.events.clear(); }
    bool same = a.stepCount == b.stepCount;
    for (size_t i = 0; i < a.boats.size(); i++) {
        same = same && a.boats[i]->position.x == b.boats[i]->position.x && a.boats[i]->position.y == b.boats[i]->position.y &&
               a.boats[i]->metrics.score() == b.boats[i]->metrics.score() && a.boats[i]->metrics.distance == b.boats[i]->metrics.distance;
    }
    all &= Check(same, "same seed replays identically, even when stepped in uneven chunks (speed / pause)");

    // 2. Rules hold on every preset and many seeds
    int roundsChecked = 0, deliveriesSeen = 0, outside = 0, badNumbers = 0, doubleAwards = 0, scoreMismatch = 0, eventMismatch = 0;
    int thinRounds = 0;                                   // rounds with fewer than 4 deliveries in total
    int perController[PRESET_COUNT][2] = { { 0 } }, perControllerRuns[PRESET_COUNT][2] = { { 0 } };
    for (int p = 0; p < PRESET_COUNT; p++) {
        for (uint32_t seed = 1; seed <= 12; seed++) {
            Simulation sim;
            SetupTrial(sim, (Preset)p, seed, seed % 2 == 0);
            int pickupEvents = 0, deliveryEvents = 0, collisionEvents = 0;
            while (!sim.isFinished()) {
                sim.step();
                for (size_t e = 0; e < sim.events.size(); e++) {
                    if (sim.events[e].type == EVENT_PICKUP) pickupEvents++;
                    if (sim.events[e].type == EVENT_DELIVERY) deliveryEvents++;
                    if (sim.events[e].type == EVENT_COLLISION) collisionEvents++;
                }
                sim.events.clear();
                for (size_t i = 0; i < sim.boats.size(); i++) {
                    Vector2 q = sim.boats[i]->position;
                    if (!std::isfinite(q.x) || !std::isfinite(q.y)) badNumbers++;
                    if (q.x < 0 || q.y < 0 || q.x > WORLD_W || q.y > WORLD_H) outside++;
                }
            }
            int delivered = 0, carried = 0, totalDeliveries = 0, totalPickups = 0, totalCollisions = 0;
            for (size_t c = 0; c < sim.capsules.size(); c++) {
                if (sim.capsules[c].state == CAPSULE_DELIVERED) delivered++;
                if (sim.capsules[c].state == CAPSULE_CARRIED) carried++;
            }
            for (size_t i = 0; i < sim.boats.size(); i++) {
                const BoatMetrics& m = sim.boats[i]->metrics;
                totalDeliveries += m.deliveries;
                totalPickups += m.pickups;
                totalCollisions += m.collisions;
                if (m.score() != m.deliveries * POINTS_PER_DELIVERY - m.collisions * COLLISION_PENALTY) scoreMismatch++;
                int k = sim.boats[i]->type == CONTROLLER_STRIKER ? 0 : 1;
                perController[p][k] += m.deliveries;
                perControllerRuns[p][k]++;
                if (m.deliveries < 2)
                    printf("      info: %s delivered %d in %s seed %u\n", sim.boats[i]->name.c_str(), m.deliveries, PresetName((Preset)p), seed);
            }
            if (totalDeliveries != delivered || totalPickups != delivered + carried) doubleAwards++;
            if (totalDeliveries < 4) thinRounds++;
            if (pickupEvents != totalPickups || deliveryEvents != totalDeliveries || collisionEvents != totalCollisions) eventMismatch++;
            deliveriesSeen += totalDeliveries;
            roundsChecked++;
        }
    }
    all &= Check(doubleAwards == 0, TextFormat("no capsule awarded twice (%d rounds, %d deliveries)", roundsChecked, deliveriesSeen));
    all &= Check(scoreMismatch == 0, "score always equals 100 x deliveries - 20 x collisions");
    all &= Check(eventMismatch == 0, "pickups, deliveries and collisions match their events exactly");
    all &= Check(outside == 0 && badNumbers == 0, "boats never leave the world and never produce NaN");
    all &= Check(thinRounds == 0, "every round produces multiple rescue cycles (4+ deliveries between the two boats)");
    bool averagesOk = true;
    for (int p = 0; p < PRESET_COUNT; p++) {
        for (int k = 0; k < 2; k++) {
            float average = (float)perController[p][k] / perControllerRuns[p][k];
            printf("      %-15s %-9s %.2f deliveries per round\n", PresetName((Preset)p), k == 0 ? "STRIKER" : "NAVIGATOR", average);
            if (average < 2.0f) averagesOk = false;
        }
    }
    all &= Check(averagesOk, "both controllers average 2+ deliveries per round in every scenario");

    // 3. Isolated runs face the identical capsule schedule
    Simulation s1, s2;
    SetupIsolated(s1, PRESET_CROSSCURRENT, 7, CONTROLLER_STRIKER);
    SetupIsolated(s2, PRESET_CROSSCURRENT, 7, CONTROLLER_NAVIGATOR);
    bool sameSchedule = s1.capsules.size() == s2.capsules.size();
    for (size_t c = 0; c < s1.capsules.size() && sameSchedule; c++) {
        sameSchedule = s1.capsules[c].position.x == s2.capsules[c].position.x && s1.capsules[c].position.y == s2.capsules[c].position.y &&
                       s1.capsules[c].spawnTime == s2.capsules[c].spawnTime;
    }
    all &= Check(sameSchedule, "isolated runs of both controllers get the same capsule schedule");

    // 4. The benchmark reproduces exactly
    BenchmarkRunner b1, b2;
    b1.start(2, 5);
    b2.start(2, 5);
    while (b1.runNextJob()) {}
    while (b2.runNextJob()) {}
    bool reproducible = b1.rows.size() == b2.rows.size();
    for (size_t i = 0; i < b1.rows.size() && reproducible; i++) {
        reproducible = b1.rows[i].metrics.score() == b2.rows[i].metrics.score() && b1.rows[i].metrics.distance == b2.rows[i].metrics.distance;
    }
    all &= Check(reproducible, "benchmark results reproduce under the same seeds");

    // 5. Season rules run without breaking the fleet
    Simulation seasonSim;
    Season season;
    season.begin(seasonSim, PRESET_OPEN_WATER, 3);
    bool fleetOk = true;
    for (int g = 0; g < 8; g++) {
        RunToEnd(seasonSim);
        season.concludeRound(seasonSim);
        int strikers = 0, navs = 0;
        for (size_t i = 0; i < season.fleet.size(); i++) {
            if (season.fleet[i].type == CONTROLLER_STRIKER) strikers++;
            if (season.fleet[i].type == CONTROLLER_NAVIGATOR) navs++;
            for (size_t k = 0; k < season.fleet[i].genes.size(); k++) {
                const Gene& gene = season.fleet[i].genes[k];
                if (gene.value < fminf(gene.start, gene.limit) - 1e-3f || gene.value > fmaxf(gene.start, gene.limit) + 1e-3f) fleetOk = false;
            }
        }
        if (strikers < 1 || navs < 1 || (int)season.fleet.size() < SEASON_MIN_FLEET || (int)season.fleet.size() > SEASON_MAX_FLEET) fleetOk = false;
        season.advanceReport(seasonSim, SEASON_REPORT_SECONDS + 1.0f);
    }
    all &= Check(fleetOk, "8 season generations: genes stay within limits, both types survive, fleet size 5-8");

    printf("%s\n", all ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED");
    return all ? 0 : 1;
}

// -----------------------------------------------------------------------------
// The interactive application
// -----------------------------------------------------------------------------
struct App {
    Simulation sim;
    Season season;
    BenchmarkRunner bench;
    Visuals fx;
    HudState hud;
    WorldView view;
    Rng seedSource;
    uint32_t seed;
    float accumulator;
    float animTime;
    bool resultsSounded;
    std::string baseFolder;
};

static void Toast(App& app, const std::string& message) {
    app.hud.toast = message;
    app.hud.toastTime = 2.6f;
}

static void StartAttract(App& app) {
    app.hud.screen = SCREEN_TITLE;
    SetupTrial(app.sim, app.hud.preset, 7, false);
    app.fx.reset();
    app.hud.paused = false;
    app.hud.editMode = false;
    app.hud.selectedBoat = -1;
}

static void StartTrial(App& app) {
    app.hud.screen = SCREEN_TRIAL;
    SetupTrial(app.sim, app.hud.preset, app.seed, false);
    app.fx.reset();
    app.hud.countdown = COUNTDOWN_SECONDS;
    app.hud.paused = false;
    app.hud.editMode = false;
    app.accumulator = 0.0f;
    app.resultsSounded = false;
    if (app.hud.selectedBoat >= (int)app.sim.boats.size()) app.hud.selectedBoat = -1;
}

static void StartSeason(App& app) {
    app.hud.screen = SCREEN_SEASON;
    app.season.begin(app.sim, app.hud.preset, app.seed);
    app.fx.reset();
    app.hud.countdown = COUNTDOWN_SECONDS;
    app.hud.paused = false;
    app.hud.editMode = false;
    app.hud.selectedBoat = -1;
    app.accumulator = 0.0f;
}

static void StartBenchmark(App& app) {
    app.hud.screen = SCREEN_BENCHMARK;
    app.hud.csvPath.clear();
    app.bench.start(10, 1);
    SetupTrial(app.sim, app.hud.preset, 7, false);   // keeps a harbor behind the panel
}

static void HandleAction(App& app, UiAction action) {
    switch (action) {
        case ACTION_START_TRIAL: Sfx::play(SFX_CLICK); StartTrial(app); break;
        case ACTION_START_SEASON: Sfx::play(SFX_CLICK); StartSeason(app); break;
        case ACTION_START_BENCHMARK: Sfx::play(SFX_CLICK); StartBenchmark(app); break;
        case ACTION_REPLAY: StartTrial(app); break;
        case ACTION_NEW_SEED: app.seed = 1000 + (uint32_t)app.seedSource.below(9000); StartTrial(app); break;
        case ACTION_TITLE: StartAttract(app); break;
        case ACTION_PRESET_0: case ACTION_PRESET_1: case ACTION_PRESET_2:
            app.hud.preset = (Preset)(action - ACTION_PRESET_0);
            StartAttract(app);
            break;
        default: break;
    }
}

static void HandleKeys(App& app) {
    HudState& hud = app.hud;
    if (IsKeyPressed(KEY_H)) hud.help = !hud.help;
    if (IsKeyPressed(KEY_M)) { Sfx::setMuted(!Sfx::isMuted()); Toast(app, Sfx::isMuted() ? "Sound off" : (hud.audioAvailable ? "Sound on" : "No audio device - running silently")); }

    if (hud.screen == SCREEN_TITLE) {
        if (IsKeyPressed(KEY_ENTER)) HandleAction(app, ACTION_START_TRIAL);
        if (IsKeyPressed(KEY_S)) HandleAction(app, ACTION_START_SEASON);
        if (IsKeyPressed(KEY_B)) HandleAction(app, ACTION_START_BENCHMARK);
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_TAB)) HandleAction(app, (UiAction)(ACTION_PRESET_0 + (hud.preset + 1) % PRESET_COUNT));
        if (IsKeyPressed(KEY_LEFT)) HandleAction(app, (UiAction)(ACTION_PRESET_0 + (hud.preset + PRESET_COUNT - 1) % PRESET_COUNT));
        if (IsKeyPressed(KEY_ESCAPE)) hud.help = false;
        return;
    }
    if (hud.screen == SCREEN_BENCHMARK) {
        if (IsKeyPressed(KEY_ESCAPE)) HandleAction(app, ACTION_TITLE);
        if (IsKeyPressed(KEY_ENTER) && app.bench.finished()) HandleAction(app, ACTION_START_BENCHMARK);
        return;
    }

    // Trial and Season
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (hud.help) hud.help = false;
        else if (hud.editMode) hud.editMode = false;
        else { HandleAction(app, ACTION_TITLE); return; }
    }
    if (IsKeyPressed(KEY_SPACE)) {
        if (hud.countdown > 0.0f) hud.countdown = 0.0f;     // skip the countdown
        else { hud.paused = !hud.paused; if (!hud.paused) hud.editMode = false; }
    }
    if (IsKeyPressed(KEY_ONE)) hud.speed = 1;
    if (IsKeyPressed(KEY_TWO)) hud.speed = 2;
    if (IsKeyPressed(KEY_THREE)) hud.speed = 4;
    if (IsKeyPressed(KEY_D)) hud.debug = !hud.debug;
    if (IsKeyPressed(KEY_I)) hud.inspectorOpen = !hud.inspectorOpen;
    if (IsKeyPressed(KEY_R)) { if (hud.screen == SCREEN_TRIAL) StartTrial(app); else StartSeason(app); Toast(app, TextFormat("Restarted seed %u", app.seed)); }
    if (IsKeyPressed(KEY_N)) {
        app.seed = 1000 + (uint32_t)app.seedSource.below(9000);
        if (hud.screen == SCREEN_TRIAL) StartTrial(app); else StartSeason(app);
        Toast(app, TextFormat("New seed %u", app.seed));
    }
    if (IsKeyPressed(KEY_TAB)) {
        hud.preset = (Preset)((hud.preset + 1) % PRESET_COUNT);
        if (hud.screen == SCREEN_TRIAL) StartTrial(app); else StartSeason(app);
        Toast(app, TextFormat("Scenario: %s", PresetName(hud.preset)));
    }
    if (IsKeyPressed(KEY_E)) {
        if (hud.screen != SCREEN_TRIAL) Toast(app, "Edit mode is for Trials (Season rounds stay unedited)");
        else if (!hud.paused || app.sim.isFinished()) Toast(app, "Pause first (SPACE) to edit capsules");
        else hud.editMode = !hud.editMode;
    }
}

static void HandleWorldClicks(App& app, const UiInput& input, Vector2 mouseWorld) {
    bool inWorld = mouseWorld.x >= 0 && mouseWorld.y >= 0 && mouseWorld.x <= WORLD_W && mouseWorld.y <= WORLD_H;
    app.view.ghostVisible = false;
    if (!inWorld || app.hud.help || app.sim.isFinished()) return;

    if (app.hud.editMode) {
        const char* reason = 0;
        app.view.ghost = mouseWorld;
        app.view.ghostValid = app.sim.canPlaceCapsule(mouseWorld, &reason);
        app.view.ghostReason = reason;
        app.view.ghostVisible = true;
        if (input.clicked) {
            if (app.sim.placeCapsule(mouseWorld)) Toast(app, "Capsule added - this round is now CUSTOM");
            else Toast(app, TextFormat("Can't place here: %s", reason ? reason : "invalid spot"));
        }
        if (input.rightClicked) {
            if (app.sim.removeCapsuleNear(mouseWorld)) Toast(app, "Capsule removed - this round is now CUSTOM");
            else Toast(app, "No floating capsule there to remove");
        }
        return;
    }
    if (input.clicked) {
        int best = -1;
        float bestDistance = 34.0f;
        for (size_t i = 0; i < app.sim.boats.size(); i++) {
            float d = Vector2Distance(mouseWorld, app.sim.boats[i]->position);
            if (d < bestDistance) { bestDistance = d; best = app.sim.boats[i]->id; }
        }
        app.hud.selectedBoat = best;
        if (best >= 0) app.hud.inspectorOpen = true;
    }
}

static void ConsumeEvents(App& app, bool sounds) {
    for (size_t i = 0; i < app.sim.events.size(); i++) {
        const SimEvent& e = app.sim.events[i];
        app.fx.onEvent(app.sim, e);
        if (!sounds) continue;
        if (e.type == EVENT_PICKUP) Sfx::play(SFX_PICKUP);
        if (e.type == EVENT_DELIVERY) Sfx::play(SFX_DELIVERY);
        if (e.type == EVENT_COLLISION) Sfx::play(SFX_COLLISION);
        if (e.type == EVENT_ROUND_OVER) Sfx::play(SFX_FINISH);
        if (e.type == EVENT_MISSILE_FIRED) Sfx::play(SFX_MISSILE);
        if (e.type == EVENT_DETONATION) Sfx::play(SFX_EXPLOSION);
        if (e.type == EVENT_STUN) Sfx::play(SFX_STUN);
    }
    app.sim.events.clear();
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--benchmark") == 0) {
            int seeds = (i + 1 < argc) ? atoi(argv[i + 1]) : 10;
            const char* path = (i + 2 < argc) ? argv[i + 2] : "benchmark_results.csv";
            return RunBenchmarkCommand(seeds > 0 ? seeds : 10, path);
        }
        if (strcmp(argv[i], "--selftest") == 0) return RunSelfTest();
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1440, 810, "TIDELINE - Autonomous Harbor Rescue");
    SetWindowMinSize(960, 540);
    int monitor = GetCurrentMonitor();
    int mw = GetMonitorWidth(monitor), mh = GetMonitorHeight(monitor);
    if (mw >= CANVAS_W + 80 && mh >= CANVAS_H + 120) { SetWindowSize(CANVAS_W, CANVAS_H); SetWindowPosition((mw - CANVAS_W) / 2, (mh - CANVAS_H) / 2); }
    else if (mw > 0 && mh > 0) {
        float fit = fminf((mw - 60) / (float)CANVAS_W, (mh - 110) / (float)CANVAS_H);
        SetWindowSize((int)(CANVAS_W * fit), (int)(CANVAS_H * fit));
        SetWindowPosition((mw - (int)(CANVAS_W * fit)) / 2, (mh - (int)(CANVAS_H * fit)) / 2);
    }
    SetExitKey(KEY_NULL);           // ESC goes back to the title instead of quitting
    SetTargetFPS(60);
    InitAudioDevice();
    Sfx::init();

    App app;
    app.seedSource.reseed((uint64_t)time(0));
    app.seed = 1000 + (uint32_t)app.seedSource.below(9000);
    app.accumulator = 0.0f;
    app.animTime = 0.0f;
    app.resultsSounded = false;
    app.hud.audioAvailable = IsAudioDeviceReady();

    std::string resources = FindResourceFolder();
    if (resources.empty() || !ui::loadFont((resources + "/anonymous_pro_bold.ttf").c_str()))
        TraceLog(LOG_WARNING, "TIDELINE: resources/anonymous_pro_bold.ttf not found - using the default font");
    Texture2D xwing = { 0 };
    if (!resources.empty() && FileExists((resources + "/xwing.png").c_str())) {
        xwing = LoadTexture((resources + "/xwing.png").c_str());
        GenTextureMipmaps(&xwing);
        SetTextureFilter(xwing, TEXTURE_FILTER_TRILINEAR);
        SetStrikerTexture(xwing);
    } else {
        TraceLog(LOG_WARNING, "TIDELINE: resources/xwing.png not found - drawing a simple X-wing instead");
    }
    app.baseFolder = resources.empty() ? std::string(GetWorkingDirectory()) : std::string(GetPrevDirectoryPath(resources.c_str()));
    StartAttract(app);

    while (!WindowShouldClose()) {
        float frame = fminf(GetFrameTime(), 0.1f);
        app.animTime += frame;
        if (app.hud.toastTime > 0.0f) app.hud.toastTime -= frame;

        // Fit the 1600x900 canvas into the window (letterboxed), then map the mouse back
        float scale = fminf(GetScreenWidth() / (float)CANVAS_W, GetScreenHeight() / (float)CANVAS_H);
        Camera2D canvas;
        canvas.offset = { (GetScreenWidth() - CANVAS_W * scale) / 2.0f, (GetScreenHeight() - CANVAS_H * scale) / 2.0f };
        canvas.target = { 0, 0 };
        canvas.rotation = 0.0f;
        canvas.zoom = scale;
        Camera2D worldCam = canvas;
        worldCam.offset = { canvas.offset.x + VIEW_X * scale, canvas.offset.y + VIEW_Y * scale };

        UiInput input;
        input.mouse = GetScreenToWorld2D(GetMousePosition(), canvas);
        input.clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        input.rightClicked = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
        Vector2 mouseWorld = GetScreenToWorld2D(GetMousePosition(), worldCam);

        HandleKeys(app);
        bool playing = app.hud.screen == SCREEN_TRIAL || app.hud.screen == SCREEN_SEASON;
        if (playing) HandleWorldClicks(app, input, mouseWorld);

        // ---- Advance the simulation in fixed steps ----
        int steps = 0;
        if (app.hud.countdown > 0.0f) {
            app.hud.countdown -= frame;
            if (app.hud.countdown <= 0.0f) { app.hud.countdown = 0.0f; Sfx::play(SFX_START); }
        } else if (app.hud.screen == SCREEN_TITLE || (playing && !app.hud.paused)) {
            int speed = app.hud.screen == SCREEN_TITLE ? 1 : app.hud.speed;
            app.accumulator += frame * speed;
            while (app.accumulator >= SIM_DT && steps < 6 * speed && !app.sim.isFinished()) {
                app.sim.step();
                app.accumulator -= SIM_DT;
                steps++;
            }
            if (steps >= 6 * speed || app.sim.isFinished()) app.accumulator = 0.0f;
        }
        ConsumeEvents(app, playing);
        app.fx.update(app.sim, steps * SIM_DT);

        if (app.hud.screen == SCREEN_TITLE && app.sim.isFinished()) StartAttract(app);
        if (app.hud.screen == SCREEN_TRIAL && app.sim.isFinished() && !app.resultsSounded) { app.resultsSounded = true; app.hud.editMode = false; }
        if (app.hud.screen == SCREEN_SEASON) {
            if (app.sim.isFinished() && !app.season.inReport) { app.season.concludeRound(app.sim); Sfx::play(SFX_EVOLVE); }
            if (app.season.inReport && !app.hud.paused && app.season.advanceReport(app.sim, frame * app.hud.speed)) {
                app.fx.reset();
                app.hud.countdown = COUNTDOWN_SECONDS;
                app.hud.selectedBoat = -1;
            }
        }
        if (app.hud.screen == SCREEN_BENCHMARK && !app.bench.finished()) {
            double start = GetTime();
            while (GetTime() - start < 0.012 && app.bench.runNextJob()) {}
            if (app.bench.finished()) {
                std::string path = app.baseFolder + "/benchmark_results.csv";
                app.hud.csvPath = app.bench.writeCsv(path) ? path : std::string("(could not write ") + path + ")";
            }
        }

        // ---- Draw ----
        app.view.debug = app.hud.debug && playing;
        app.view.selectedBoat = app.hud.selectedBoat;
        app.view.editMode = app.hud.editMode;
        app.view.attract = app.hud.screen == SCREEN_TITLE || app.hud.screen == SCREEN_BENCHMARK;

        BeginDrawing();
        ClearBackground(COL_BACKDROP);
        BeginMode2D(canvas);
        DrawRectangle(0, 0, CANVAS_W, CANVAS_H, COL_BACKDROP);
        EndMode2D();

        BeginScissorMode((int)worldCam.offset.x, (int)worldCam.offset.y, (int)(WORLD_W * scale), (int)(WORLD_H * scale));
        BeginMode2D(worldCam);
        DrawWorld(app.sim, app.fx, app.view, app.animTime);
        EndMode2D();
        EndScissorMode();

        BeginMode2D(canvas);
        DrawRectangleLinesEx({ VIEW_X - 1, VIEW_Y - 1, WORLD_W + 2, WORLD_H + 2 }, 1.0f, COL_PANEL_EDGE);
        DrawHeader(app.sim, app.hud, app.hud.screen == SCREEN_SEASON ? &app.season : 0);
        UiAction action = ACTION_NONE;
        if (app.hud.screen == SCREEN_TITLE) {
            if (!app.hud.help) action = DrawTitle(app.hud, input);
            else DrawTitle(app.hud, UiInput());
        } else if (app.hud.screen == SCREEN_TRIAL) {
            DrawTrialSidebar(app.sim, app.hud, input);
            if (app.hud.editMode) DrawEditBanner();
            DrawCountdown(app.sim, app.hud, false, 0);
            if (app.sim.isFinished() && !app.hud.help) action = DrawResults(app.sim, input);
        } else if (app.hud.screen == SCREEN_SEASON) {
            DrawSeasonSidebar(app.sim, app.season, app.hud, input);
            DrawCountdown(app.sim, app.hud, true, app.season.generation);
            DrawSeasonReport(app.season, app.sim, app.animTime);
        } else {
            action = DrawBenchmark(app.bench, app.hud, input);
        }
        DrawToast(app.hud);
        if (app.hud.help) DrawHelp();
        EndMode2D();
        EndDrawing();

        if (app.hud.screen == SCREEN_TRIAL && app.sim.isFinished()) {
            if (IsKeyPressed(KEY_ENTER)) action = ACTION_REPLAY;
            if (IsKeyPressed(KEY_S)) action = ACTION_START_SEASON;
        }
        HandleAction(app, action);
    }

    if (xwing.id > 0) UnloadTexture(xwing);
    ui::unloadFont();
    Sfx::shutdown();
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
