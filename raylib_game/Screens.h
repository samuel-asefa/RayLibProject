#pragma once
// =============================================================================
//  Screens.h  -  the interface around the harbor: header, agent cards,
//  inspector, title screen, results, help, season report and benchmark view.
//  These only READ the simulation; they report button clicks as UiActions.
// =============================================================================
#include "Simulation.h"
#include "Season.h"
#include "Benchmark.h"
#include "Ui.h"
#include <string>

enum AppScreen { SCREEN_TITLE, SCREEN_TRIAL, SCREEN_SEASON, SCREEN_BENCHMARK };

enum UiAction {
    ACTION_NONE = 0,
    ACTION_START_TRIAL,
    ACTION_START_SEASON,
    ACTION_START_BENCHMARK,
    ACTION_REPLAY,
    ACTION_NEW_SEED,
    ACTION_TITLE,
    ACTION_PRESET_0,
    ACTION_PRESET_1,
    ACTION_PRESET_2,
    ACTION_SELECT_BOAT
};

struct HudState {
    AppScreen screen = SCREEN_TITLE;
    bool paused = false;
    int speed = 1;
    bool debug = false;
    bool help = false;
    bool editMode = false;
    bool inspectorOpen = true;
    int selectedBoat = -1;
    float countdown = 0.0f;
    Preset preset = PRESET_ISLAND_CHANNELS;
    std::string csvPath;
    std::string toast;
    float toastTime = 0.0f;
    bool audioAvailable = false;
};

void DrawHeader(const Simulation& sim, const HudState& hud, const Season* season);
UiAction DrawTrialSidebar(const Simulation& sim, HudState& hud, const UiInput& input);
UiAction DrawSeasonSidebar(const Simulation& sim, const Season& season, HudState& hud, const UiInput& input);
void DrawInspector(const Simulation& sim, HudState& hud, const UiInput& input, float top, bool showGenes);
void DrawControlsHint(const HudState& hud);
UiAction DrawResults(const Simulation& sim, const UiInput& input);
void DrawCountdown(const Simulation& sim, const HudState& hud, bool season, int generation);
void DrawHelp();
void DrawEditBanner();
void DrawToast(const HudState& hud);
UiAction DrawTitle(const HudState& hud, const UiInput& input);
void DrawSeasonReport(const Season& season, const Simulation& sim, float animTime);
UiAction DrawBenchmark(const BenchmarkRunner& bench, const HudState& hud, const UiInput& input);
