#include "Screens.h"
#include "Render.h"
#include "NavigatorBoat.h"
#include "StrikerCraft.h"
#include <cstdio>

static const float WORLD_CX = VIEW_X + WORLD_W / 2.0f;
static const float WORLD_CY = VIEW_Y + WORLD_H / 2.0f;

static const char* CycleText(const BoatMetrics& m) {
    if (!m.hasAverageCycle()) return "N/A";
    return TextFormat("%.1f s", m.averageCycle());
}

static const char* DistanceText(const BoatMetrics& m) {
    float meters = m.distanceMeters();
    if (meters >= 1000.0f) return TextFormat("%.2f km", meters / 1000.0f);
    return TextFormat("%.0f m", meters);
}

static const char* StateLine(const Simulation& sim, const RescueBoat& b) {
    if (b.carrying >= 0) return TextFormat("%s - C%d aboard", BoatStateName(b.state), b.carrying);
    if (b.target >= 0) return TextFormat("%s - target C%d", BoatStateName(b.state), b.target);
    return BoatStateName(b.state);
}

static void Label(const char* label, const char* value, float x, float y, Color valueColor) {
    ui::text(label, x, y, 11, COL_MUTED);
    ui::text(value, x, y + 14, 16, valueColor);
}

// =============================================================================
//  Header
// =============================================================================
void DrawHeader(const Simulation& sim, const HudState& hud, const Season* season) {
    DrawRectangle(0, 0, CANVAS_W, 56, Color{ 10, 19, 33, 255 });
    DrawRectangle(0, 56, CANVAS_W, 1, COL_PANEL_EDGE);
    ui::textSpaced("TIDELINE", 18, 9, 28, 5, COL_LABEL);
    ui::textSpaced("AUTONOMOUS HARBOR RESCUE", 19, 39, 10, 1.6f, COL_MUTED);
    DrawRectangle(222, 12, 1, 32, COL_PANEL_EDGE);

    float x = 238;
    const char* mode = "TITLE";
    if (hud.screen == SCREEN_TRIAL) mode = "TRIAL - head-to-head";
    if (hud.screen == SCREEN_SEASON && season) mode = TextFormat("SEASON - gen %d", season->generation);
    if (hud.screen == SCREEN_BENCHMARK) mode = "BENCHMARK";
    Label("MODE", mode, x, 10, COL_LABEL);
    x += ui::measure(mode, 16) + 30;
    Label("SCENARIO", PresetName(sim.preset), x, 10, COL_LABEL);
    x += fmaxf(ui::measure(PresetName(sim.preset), 16), 60) + 30;
    Label("SEED", TextFormat("%u", sim.seed), x, 10, COL_LABEL);
    x += ui::measure(TextFormat("%u", sim.seed), 16) + 22;
    if (sim.custom) ui::chip(x, 24, "CUSTOM", COL_PAINT, false);

    if (hud.screen == SCREEN_TRIAL || hud.screen == SCREEN_SEASON) {
        float left = sim.timeLeft();
        int seconds = (int)ceilf(left);
        float tx = 900;
        ui::text("ROUND", tx, 10, 11, COL_MUTED);
        ui::text(TextFormat("%d:%02d", seconds / 60, seconds % 60), tx, 22, 26, COL_LABEL);
        Rectangle bar = { tx + 92, 32, 230, 6 };
        ui::roundRect(bar, 3, Color{ 30, 44, 66, 255 });
        float fraction = Clamp(sim.time / sim.roundSeconds, 0.0f, 1.0f);
        ui::roundRect({ bar.x, bar.y, bar.width * fraction, bar.height }, 3, left < 10.0f ? COL_PAINT : COL_NAVIGATOR);
        ui::text(TextFormat("%.0f of %.0f s", sim.time, sim.roundSeconds), tx + 92, 12, 12, COL_MUTED);

        const char* stateText;
        Color stateColor;
        if (hud.countdown > 0.0f) { stateText = "STARTING"; stateColor = COL_NAVIGATOR; }
        else if (season && season->inReport) { stateText = "GENERATION REPORT"; stateColor = COL_HYBRID; }
        else if (sim.isFinished()) { stateText = "FINISHED"; stateColor = COL_LABEL; }
        else if (hud.paused) { stateText = hud.editMode ? "PAUSED - EDIT" : "PAUSED"; stateColor = COL_PAINT; }
        else { stateText = TextFormat("RUNNING  %dx", hud.speed); stateColor = COL_GOOD; }
        float w = ui::measure(stateText, 15) + 26;
        Rectangle chip = { SIDEBAR_X, 16, w, 26 };
        ui::roundRect(chip, 5, Fade(stateColor, 0.15f));
        ui::roundRectLines(chip, 5, 1.0f, Fade(stateColor, 0.8f));
        DrawCircleV({ chip.x + 11, chip.y + 13 }, 4, stateColor);
        ui::text(stateText, chip.x + 20, chip.y + 5, 15, stateColor);
    }
    ui::textRight("H  help", CANVAS_W - 14, 21, 13, COL_MUTED);
}

// =============================================================================
//  Agent cards (Trial)
// =============================================================================
static bool DrawAgentCard(const Simulation& sim, const RescueBoat& b, Rectangle r, bool selected, const UiInput& input) {
    Color c = ControllerColor(b.type);
    ui::panel(r);
    if (selected) ui::roundRectLines(r, 8, 2.0f, Fade(c, 0.9f));
    DrawRectangle((int)r.x, (int)r.y + 10, 4, (int)r.height - 20, c);

    DrawBoatShape({ r.x + 30, r.y + 26 }, -0.35f, b.type, 0.9f, 1.0f, b.carrying >= 0);
    ui::text(ControllerName(b.type), r.x + 56, r.y + 12, 20, COL_LABEL);
    ui::text(TextFormat("%s - %s", ControllerStyle(b.type), b.type == CONTROLLER_STRIKER ? PARTNER1_NAME : PARTNER2_NAME),
             r.x + 56, r.y + 34, 11, COL_MUTED);
    ui::textRight(TextFormat("%d", b.metrics.score()), r.x + r.width - 14, r.y + 8, 30, c);
    ui::textRight("score", r.x + r.width - 14, r.y + 38, 11, COL_MUTED);

    float y = r.y + 62;
    float col = (r.width - 28) / 3.0f;
    const char* labels[3] = { "DELIVERIES", "COLLISIONS", "AVG CYCLE" };
    const char* values[3] = { TextFormat("%d", b.metrics.deliveries), TextFormat("%d", b.metrics.collisions), CycleText(b.metrics) };
    for (int i = 0; i < 3; i++) {
        float x = r.x + 14 + i * col;
        Rectangle box = { x, y, col - 6, 42 };
        ui::roundRect(box, 4, Color{ 20, 34, 54, 255 });
        ui::text(labels[i], x + 7, y + 5, 10, COL_MUTED);
        Color vc = i == 1 && b.metrics.collisions > 0 ? COL_BAD : COL_LABEL;
        ui::text(values[i], x + 7, y + 19, 18, vc);
    }
    y += 50;
    ui::text(TextFormat("+%d delivered   -%d collisions", b.metrics.deliveries * POINTS_PER_DELIVERY,
                        b.metrics.collisions * COLLISION_PENALTY), r.x + 14, y, 12, COL_MUTED);
    y += 20;
    DrawCircleV({ r.x + 19, y + 7 }, 4, b.state == STATE_RECOVERING ? COL_BAD : c);
    ui::text(StateLine(sim, b), r.x + 30, y, 14, COL_LABEL);
    return CheckCollisionPointRec(input.mouse, r) && input.clicked;
}

UiAction DrawTrialSidebar(const Simulation& sim, HudState& hud, const UiInput& input) {
    UiAction action = ACTION_NONE;
    float y = VIEW_Y;
    for (size_t i = 0; i < sim.boats.size() && i < 2; i++) {
        // always list Striker first so the cards never swap places when berths are swapped
        const RescueBoat* b = sim.boats[i];
        for (size_t k = 0; k < sim.boats.size(); k++) if (sim.boats[k]->type == (i == 0 ? CONTROLLER_STRIKER : CONTROLLER_NAVIGATOR)) b = sim.boats[k];
        Rectangle r = { SIDEBAR_X, y, SIDEBAR_W, 160 };
        if (DrawAgentCard(sim, *b, r, hud.selectedBoat == b->id, input)) { hud.selectedBoat = b->id; action = ACTION_SELECT_BOAT; }
        y += 170;
    }
    DrawInspector(sim, hud, input, y, false);
    DrawControlsHint(hud);
    return action;
}

// =============================================================================
//  Season sidebar
// =============================================================================
UiAction DrawSeasonSidebar(const Simulation& sim, const Season& season, HudState& hud, const UiInput& input) {
    UiAction action = ACTION_NONE;
    float rowH = 30.0f;
    Rectangle r = { SIDEBAR_X, VIEW_Y, SIDEBAR_W, 92 + rowH * (float)sim.boats.size() };
    ui::panel(r);
    ui::text(TextFormat("TRAINING SEASON - GEN %d", season.generation), r.x + 14, r.y + 12, 15, COL_LABEL);
    ui::text("evolution rules from the assignment rubric", r.x + 14, r.y + 32, 11, COL_MUTED);
    if (!season.history.empty()) {
        const SeasonHistory& h = season.history.back();
        float x = r.x + 14;
        for (int t = 0; t < CONTROLLER_COUNT; t++) {
            if (h.count[t] == 0) continue;
            x += ui::chip(x, r.y + 50, TextFormat("%c avg %.0f", ControllerName((ControllerType)t)[0], h.averageScore[t]),
                          ControllerColor((ControllerType)t), false) + 6;
        }
    } else {
        ui::text("averages appear after round 1", r.x + 14, r.y + 53, 11, COL_MUTED);
    }
    float y = r.y + 80;
    ui::text("BOAT", r.x + 14, y, 10, COL_MUTED);
    ui::text("DEL", r.x + 150, y, 10, COL_MUTED);
    ui::text("COL", r.x + 190, y, 10, COL_MUTED);
    ui::textRight("SCORE", r.x + r.width - 14, y, 10, COL_MUTED);
    y += 14;
    for (size_t i = 0; i < sim.boats.size(); i++) {
        const RescueBoat* b = sim.boats[i];
        Rectangle row = { r.x + 6, y, r.width - 12, rowH - 4 };
        bool hover = CheckCollisionPointRec(input.mouse, row);
        if (b->id == hud.selectedBoat || hover) ui::roundRect(row, 4, Fade(WHITE, b->id == hud.selectedBoat ? 0.09f : 0.05f));
        if (hover && input.clicked) { hud.selectedBoat = b->id; action = ACTION_SELECT_BOAT; }
        Color c = ControllerColor(b->type);
        DrawRectangle((int)r.x + 10, (int)y + 5, 3, (int)rowH - 14, c);
        ui::text(b->name.c_str(), r.x + 20, y + 4, 15, COL_LABEL);
        ui::text(ControllerStyle(b->type), r.x + 54, y + 7, 10, COL_MUTED);
        int level = 0;
        for (size_t g = 0; g < b->genes.size(); g++) level += b->genes[g].level;
        for (int k = 0; k < level && k < 6; k++) DrawPoly({ r.x + 22 + k * 7.0f, y + 22 }, 4, 2.4f, 0, COL_PAINT);
        ui::text(TextFormat("%d", b->metrics.deliveries), r.x + 154, y + 4, 15, COL_LABEL);
        ui::text(TextFormat("%d", b->metrics.collisions), r.x + 194, y + 4, 15, b->metrics.collisions ? COL_BAD : COL_LABEL);
        ui::textRight(TextFormat("%d", b->metrics.score()), r.x + r.width - 14, y + 4, 15, c);
        y += rowH;
    }
    DrawInspector(sim, hud, input, r.y + r.height + 10, true);
    DrawControlsHint(hud);
    return action;
}

// =============================================================================
//  Inspector
// =============================================================================
void DrawInspector(const Simulation& sim, HudState& hud, const UiInput& input, float top, bool showGenes) {
    float bottom = 836.0f;
    const RescueBoat* b = sim.boatById(hud.selectedBoat);
    Rectangle header = { SIDEBAR_X, top, SIDEBAR_W, 32 };
    float height = hud.inspectorOpen ? (b ? bottom - top : 84.0f) : 32.0f;
    if (height < 32.0f) return;
    Rectangle r = { SIDEBAR_X, top, SIDEBAR_W, height };
    ui::panel(r);
    if (CheckCollisionPointRec(input.mouse, header) && input.clicked) hud.inspectorOpen = !hud.inspectorOpen;
    ui::text("INSPECTOR", r.x + 14, r.y + 9, 14, COL_LABEL);
    if (b) ui::text(b->name.c_str(), r.x + 104, r.y + 9, 14, ControllerColor(b->type));
    Vector2 a = { r.x + r.width - 22, r.y + 12 };
    if (hud.inspectorOpen) ui::triangle(a, { a.x + 10, a.y }, { a.x + 5, a.y + 7 }, COL_MUTED);
    else ui::triangle({ a.x + 2, a.y - 2 }, { a.x + 2, a.y + 10 }, { a.x + 9, a.y + 4 }, COL_MUTED);
    ui::textRight("I", r.x + r.width - 30, r.y + 10, 12, COL_MUTED);
    if (!hud.inspectorOpen) return;

    float y = r.y + 40;
    if (!b) {
        ui::wrapText("Click a boat (or its card) to see what it is doing and why.", r.x + 14, y, r.width - 28, 13, 17, COL_MUTED, 3);
        return;
    }
    const Capsule* target = sim.capsule(b->target);
    const char* names[7] = { "Controller", "State", "Target", "Carrying", "Speed", "Sonar", "Knows" };
    char values[7][96];
    snprintf(values[0], 96, "%s (%s)", ControllerName(b->type), ControllerStyle(b->type));
    snprintf(values[1], 96, "%s", BoatStateName(b->state));
    if (target) snprintf(values[2], 96, "C%d - %.0f m away", target->id, Vector2Distance(b->position, target->position) * METERS_PER_UNIT);
    else snprintf(values[2], 96, "none");
    if (b->type == CONTROLLER_STRIKER && b->carrying >= 0) snprintf(values[3], 96, "%d capsule(s) -> helipad", static_cast<const StrikerCraft*>(b)->cargoCount());
    else if (b->carrying >= 0) snprintf(values[3], 96, "C%d -> berth %d", b->carrying, sim.harbor.berths[b->berth].number);
    else snprintf(values[3], 96, "nothing");
    snprintf(values[4], 96, "%.0f kn over ground", b->groundSpeed() * KNOTS_PER_UNIT);
    if (b->type == CONTROLLER_STRIKER)
        snprintf(values[5], 96, "sees %.0f m, missile %s", b->sonarRange() * METERS_PER_UNIT,
                 static_cast<const StrikerCraft*>(b)->reloadFraction() >= 1.0f ? "READY" : "reloading");
    else snprintf(values[5], 96, "%.0f m, ping every %.1f s", b->sonarRange() * METERS_PER_UNIT, b->genes[GENE_PING_INTERVAL].value);
    snprintf(values[6], 96, "%d capsule%s on sonar", (int)b->known.size(), b->known.size() == 1 ? "" : "s");
    for (int i = 0; i < 7; i++) {
        ui::text(names[i], r.x + 14, y, 12, COL_MUTED);
        ui::text(values[i], r.x + 92, y, 12, COL_LABEL);
        y += 18;
    }
    y += 6;
    ui::text("WHY", r.x + 14, y, 11, COL_PAINT);
    y += 16;
    int lines = ui::wrapText(b->reason.c_str(), r.x + 14, y, r.width - 28, 13, 17, COL_LABEL, 5);
    y += lines * 17 + 8;

    if (showGenes && y + 30 < bottom) {
        ui::text("GENES (evolve in the season)", r.x + 14, y, 11, COL_PAINT);
        y += 16;
        for (size_t g = 0; g < b->genes.size() && y + 26 < bottom; g++) {
            const Gene& gene = b->genes[g];
            ui::text(gene.name, r.x + 14, y, 12, COL_MUTED);
            ui::textRight(TextFormat("%.2f %s", gene.value * gene.shownScale, gene.unit), r.x + r.width - 14, y, 12, COL_LABEL);
            Rectangle bar = { r.x + 14, y + 16, r.width - 28, 4 };
            ui::roundRect(bar, 2, Color{ 30, 44, 66, 255 });
            ui::roundRect({ bar.x, bar.y, fmaxf(bar.width * gene.progress(), 4.0f), bar.height }, 2, ControllerColor(b->type));
            y += 26;
        }
    }
}

void DrawControlsHint(const HudState& hud) {
    float y = 846;
    ui::text("SPACE pause   1/2/3 speed   R restart", SIDEBAR_X + 6, y, 12, COL_MUTED);
    ui::text("N new seed   TAB scenario   D debug", SIDEBAR_X + 6, y + 15, 12, COL_MUTED);
    ui::text("E edit   I inspector   M sound   H help", SIDEBAR_X + 6, y + 30, 12, COL_MUTED);
}

// =============================================================================
//  Results
// =============================================================================
UiAction DrawResults(const Simulation& sim, const UiInput& input) {
    UiAction action = ACTION_NONE;
    if (sim.boats.size() < 2) return action;
    const RescueBoat* striker = sim.boats[0]->type == CONTROLLER_STRIKER ? sim.boats[0] : sim.boats[1];
    const RescueBoat* nav = striker == sim.boats[0] ? sim.boats[1] : sim.boats[0];
    int verdict = CompareBoats(*striker, *nav);

    DrawRectangle((int)VIEW_X, (int)VIEW_Y, (int)WORLD_W, (int)WORLD_H, Fade(COL_BACKDROP, 0.55f));
    Rectangle r = { WORLD_CX - 380, WORLD_CY - 270, 760, 540 };
    ui::panel(r);
    ui::text("TRIAL COMPLETE", r.x + 28, r.y + 22, 14, COL_MUTED);
    const char* headline;
    Color headColor = COL_LABEL;
    if (verdict == 0) headline = "DRAW";
    else { headline = verdict > 0 ? "STRIKER WINS" : "NAVIGATOR WINS"; headColor = verdict > 0 ? COL_STRIKER : COL_NAVIGATOR; }
    ui::text(headline, r.x + 28, r.y + 42, 40, headColor);
    const char* why = "higher score";
    if (verdict != 0 && striker->metrics.score() == nav->metrics.score()) why = "equal score - tie broken by the faster average delivery cycle";
    if (verdict == 0) why = "equal score and equal (or no) average delivery cycle";
    ui::text(why, r.x + 30, r.y + 90, 14, COL_MUTED);

    float colA = r.x + 400, colB = r.x + 590, y = r.y + 130;
    DrawBoatShape({ colA + 70, y + 8 }, 0.0f, CONTROLLER_STRIKER, 1.0f, 1.0f, false);
    DrawBoatShape({ colB + 70, y + 8 }, 0.0f, CONTROLLER_NAVIGATOR, 1.0f, 1.0f, false);
    y += 26;
    ui::textCentered("STRIKER", colA + 70, y, 15, COL_STRIKER);
    ui::textCentered("NAVIGATOR", colB + 70, y, 15, COL_NAVIGATOR);
    y += 28;

    const RescueBoat* boats[2] = { striker, nav };
    struct Row { const char* label; bool emphasis; };
    const Row labels[9] = {
        { "Deliveries", false }, { TextFormat("Delivery points (+%d each)", POINTS_PER_DELIVERY), false },
        { "Collisions", false }, { TextFormat("Collision penalty (-%d each)", COLLISION_PENALTY), false },
        { "Score", true }, { "Avg delivery cycle", false }, { "Distance sailed", false },
        { "Target switches", false }, { "Stuck recoveries", false } };
    char labelCopies[9][64];
    for (int i = 0; i < 9; i++) snprintf(labelCopies[i], sizeof(labelCopies[i]), "%s", labels[i].label);
    for (int i = 0; i < 9; i++) {
        if (i == 4) { DrawRectangle((int)r.x + 28, (int)y - 6, (int)r.width - 56, 1, COL_PANEL_EDGE); }
        ui::text(labelCopies[i], r.x + 30, y, labels[i].emphasis ? 18 : 15, labels[i].emphasis ? COL_LABEL : COL_MUTED);
        for (int k = 0; k < 2; k++) {
            const BoatMetrics& m = boats[k]->metrics;
            const char* v = "";
            switch (i) {
                case 0: v = TextFormat("%d", m.deliveries); break;
                case 1: v = TextFormat("+%d", m.deliveries * POINTS_PER_DELIVERY); break;
                case 2: v = TextFormat("%d", m.collisions); break;
                case 3: v = TextFormat("-%d", m.collisions * COLLISION_PENALTY); break;
                case 4: v = TextFormat("%d", m.score()); break;
                case 5: v = CycleText(m); break;
                case 6: v = DistanceText(m); break;
                case 7: v = TextFormat("%d", m.targetSwitches); break;
                default: v = TextFormat("%d", m.stuckEvents); break;
            }
            ui::textCentered(v, (k == 0 ? colA : colB) + 70, y, labels[i].emphasis ? 22 : 16,
                             labels[i].emphasis ? ControllerColor(boats[k]->type) : COL_LABEL);
        }
        y += labels[i].emphasis ? 34 : 26;
        if (i == 4) y += 4;
    }
    ui::text(TextFormat("%s - seed %u - %s - head-to-head on shared capsules%s", PresetName(sim.preset), sim.seed,
                        sim.boats[0]->name.c_str()[0] == 'S' ? "Striker had tie priority" : "Navigator had tie priority",
                        sim.custom ? " - CUSTOM (edited)" : ""),
             r.x + 30, r.y + r.height - 86, 12, COL_MUTED);

    float bx = r.x + 28, by = r.y + r.height - 58;
    if (ui::button({ bx, by, 200, 38 }, "Replay seed  (R)", input, true, COL_NAVIGATOR)) action = ACTION_REPLAY;
    if (ui::button({ bx + 212, by, 190, 38 }, "New seed  (N)", input, false, COL_NAVIGATOR)) action = ACTION_NEW_SEED;
    if (ui::button({ bx + 414, by, 150, 38 }, "Title  (Esc)", input, false, COL_NAVIGATOR)) action = ACTION_TITLE;
    if (ui::button({ bx + 576, by, 128, 38 }, "Evolve (S)", input, false, COL_HYBRID)) action = ACTION_START_SEASON;
    return action;
}

// =============================================================================
//  Start transition, help, edit banner, toast
// =============================================================================
void DrawCountdown(const Simulation& sim, const HudState& hud, bool season, int generation) {
    if (hud.countdown <= 0.0f) return;
    float t = 1.0f - hud.countdown / COUNTDOWN_SECONDS;
    float alpha = hud.countdown < 0.4f ? hud.countdown / 0.4f : 1.0f;
    DrawRectangle((int)VIEW_X, (int)(WORLD_CY - 70), (int)WORLD_W, 140, Fade(COL_BACKDROP, 0.72f * alpha));
    const char* title = season ? TextFormat("TRAINING SEASON - GENERATION %d", generation)
                               : TextFormat("TRIAL - %s - SEED %u", PresetName(sim.preset), sim.seed);
    ui::textCentered(title, WORLD_CX, WORLD_CY - 52, 18, Fade(COL_MUTED, alpha));
    int count = (int)ceilf(hud.countdown / (COUNTDOWN_SECONDS / 3.0f));
    const char* big = count >= 3 ? "3" : (count == 2 ? "2" : "1");
    float pop = EaseOutBack(fmodf(t * 3.0f, 1.0f));
    ui::textCentered(big, WORLD_CX, WORLD_CY - 26, 44 + 16 * pop, Fade(COL_LABEL, alpha));
    ui::textCentered(PresetProblem(sim.preset), WORLD_CX, WORLD_CY + 34, 15, Fade(COL_LABEL, 0.8f * alpha));
}

void DrawHelp() {
    DrawRectangle(0, 0, CANVAS_W, CANVAS_H, Fade(COL_BACKDROP, 0.6f));
    Rectangle r = { WORLD_CX - 430, 100, 860, 700 };
    ui::panel(r);
    ui::text("HOW TIDELINE WORKS", r.x + 28, r.y + 22, 24, COL_LABEL);
    ui::textRight("H or Esc to close", r.x + r.width - 28, r.y + 28, 13, COL_MUTED);
    float y = r.y + 70;
    const char* lines[] = {
        "Two unique agents share one harbor and one scoring rule: an X-wing STRIKER and a NAVIGATOR boat.",
        "STRIKER (X-wing, Partner 1's agent) FLIES over everything. It seeks the nearest capsule it can see and fires",
        "    homing missiles at clusters: a blast collects every capsule inside it, and a hit on a boat STUNS it.",
        "NAVIGATOR (teal, twin stripes) plans on a chart: Dijkstra gives the travel TIME to every cell, counting",
        "    islands and currents. It picks the capsule with the lowest time out + time home, then follows the route.",
        "",
        "Pickup: within 5 m, slower than 13 kn, held 0.6 s. Delivery: same at the berth (boat) or helipad (Striker, holds 2).",
        "A capsule can only be collected once. If another boat takes your target, you choose again immediately.",
        "Score = 100 per delivery - 20 per collision. A collision counts once per contact, not once per frame.",
        "Tie-break: the faster average delivery cycle (round start or last delivery -> next delivery). None = N/A.",
        "",
        "Dashed orange line = Striker's target, red brackets = missile lock. Dotted teal line = Navigator's planned route.",
        "Colored dots above a capsule = which boats' sonar has found it. A ring fills while collecting or delivering.",
        "Faint rings around a boat = sonar pings. Drifting streaks = current, faster streaks = stronger current.",
    };
    for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
        ui::text(lines[i], r.x + 28, y, 14, lines[i][0] == ' ' ? COL_MUTED : COL_LABEL);
        y += 22;
    }
    y += 12;
    ui::text("CONTROLS", r.x + 28, y, 13, COL_PAINT);
    y += 22;
    const char* keys[][2] = {
        { "SPACE", "pause / resume" }, { "1  2  3", "simulation speed 1x / 2x / 4x (same fixed steps)" },
        { "R", "restart the same seed" }, { "N", "new random seed" }, { "TAB", "next scenario" },
        { "D", "debug overlay: routes, whiskers, hull circles, nav grid" }, { "E", "edit capsules (while paused) - marks the round CUSTOM" },
        { "I", "collapse / expand the inspector" }, { "M", "mute" }, { "ESC", "back to the title screen" },
    };
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        float x = r.x + 28 + (i % 2) * 410;
        ui::text(keys[i][0], x, y, 14, COL_NAVIGATOR);
        ui::text(keys[i][1], x + 74, y, 14, COL_LABEL);
        if (i % 2 == 1) y += 22;
    }
}

void DrawEditBanner() {
    Rectangle r = { WORLD_CX - 390, VIEW_Y + 10, 780, 30 };
    ui::roundRect(r, 5, Fade(COL_PAINT, 0.92f));
    ui::textCentered("EDIT MODE  -  left-click water to add a capsule  -  right-click a capsule to remove it  -  E to finish",
                     WORLD_CX, r.y + 8, 14, Color{ 30, 26, 14, 255 });
}

void DrawToast(const HudState& hud) {
    if (hud.toastTime <= 0.0f || hud.toast.empty()) return;
    float alpha = fminf(1.0f, hud.toastTime / 0.4f);
    float w = ui::measure(hud.toast.c_str(), 15) + 30;
    Rectangle r = { WORLD_CX - w / 2, VIEW_Y + WORLD_H - 54, w, 32 };
    ui::roundRect(r, 6, Fade(COL_PANEL, 0.95f * alpha));
    ui::roundRectLines(r, 6, 1.0f, Fade(COL_PANEL_EDGE, alpha));
    ui::textCentered(hud.toast.c_str(), WORLD_CX, r.y + 8, 15, Fade(COL_LABEL, alpha));
}

// =============================================================================
//  Title screen (the harbor keeps running behind it)
// =============================================================================
UiAction DrawTitle(const HudState& hud, const UiInput& input) {
    UiAction action = ACTION_NONE;
    DrawRectangleGradientH((int)VIEW_X, (int)VIEW_Y, 700, (int)WORLD_H, Fade(COL_BACKDROP, 0.88f), Fade(COL_BACKDROP, 0.0f));
    float x = 60, y = 150;
    ui::textSpaced("TIDELINE", x, y, 76, 12, COL_LABEL);
    ui::textSpaced("AUTONOMOUS HARBOR RESCUE", x + 4, y + 86, 18, 4, COL_NAVIGATOR);
    ui::wrapText("An X-wing missile craft and a route-planning rescue boat recover training capsules from one shared harbor. "
                 "One strikes from the air; one plans on a chart. Which brings more home?",
                 x + 4, y + 130, 520, 17, 25, COL_LABEL, 4);

    y += 250;
    ui::text("SCENARIO", x + 4, y, 12, COL_MUTED);
    y += 20;
    for (int p = 0; p < PRESET_COUNT; p++) {
        Rectangle row = { x, y, 540, 46 };
        bool selected = hud.preset == p;
        bool hover = CheckCollisionPointRec(input.mouse, row);
        ui::roundRect(row, 6, selected ? Color{ 24, 48, 70, 240 } : (hover ? Color{ 20, 36, 56, 230 } : Color{ 14, 26, 42, 220 }));
        if (selected) ui::roundRectLines(row, 6, 1.5f, COL_NAVIGATOR);
        ui::text(PresetName((Preset)p), x + 16, y + 6, 16, selected ? COL_LABEL : COL_MUTED);
        ui::text(PresetProblem((Preset)p), x + 16, y + 26, 12, COL_MUTED);
        if (hover && input.clicked) action = (UiAction)(ACTION_PRESET_0 + p);
        y += 52;
    }
    y += 14;
    if (ui::button({ x, y, 260, 52 }, "START TRIAL", input, true, COL_NAVIGATOR)) action = ACTION_START_TRIAL;
    if (ui::button({ x + 274, y, 132, 52 }, "Evolution", input, false, COL_HYBRID)) action = ACTION_START_SEASON;
    if (ui::button({ x + 418, y, 122, 52 }, "Benchmark", input, false, COL_NAVIGATOR)) action = ACTION_START_BENCHMARK;
    y += 70;
    ui::text("ENTER trial    S evolution season (hybrids!)    B benchmark    LEFT/RIGHT scenario", x + 4, y, 12, COL_MUTED);

    // Sidebar: what the two controllers are
    float sy = VIEW_Y;
    for (int k = 0; k < 2; k++) {
        ControllerType t = k == 0 ? CONTROLLER_STRIKER : CONTROLLER_NAVIGATOR;
        Rectangle r = { SIDEBAR_X, sy, SIDEBAR_W, 236 };
        ui::panel(r);
        DrawRectangle((int)r.x, (int)r.y + 10, 4, (int)r.height - 20, ControllerColor(t));
        DrawBoatShape({ r.x + 36, r.y + 30 }, -0.3f, t, 1.3f, 1.0f, false);
        ui::text(ControllerName(t), r.x + 70, r.y + 16, 22, COL_LABEL);
        ui::text(TextFormat("%s - %s", ControllerStyle(t), k == 0 ? PARTNER1_NAME : PARTNER2_NAME), r.x + 70, r.y + 42, 12, COL_MUTED);
        const char* text = k == 0
            ? "An X-wing that flies over islands. Seeks the nearest capsule it can see and fires homing missiles at the biggest cluster: one blast can collect several capsules, and a hit stuns a boat. Holds 2, lands them at the helipad."
            : "Plans on a chart: one Dijkstra run gives the travel time to every cell, islands and currents included. Picks the capsule with the lowest time out + time home and follows the route. Searches the stalest sector.";
        ui::wrapText(text, r.x + 16, r.y + 74, r.width - 32, 13, 18, COL_LABEL, 8);
        sy += 246;
    }
    Rectangle note = { SIDEBAR_X, sy, SIDEBAR_W, 110 };
    ui::panel(note);
    ui::wrapText("Two unique agents, one harbor, the same scoring: 100 per capsule delivered, -20 per collision. The boat must sail around land; the X-wing flies but must find capsules within its sight.",
                 note.x + 16, note.y + 14, note.width - 32, 13, 18, COL_MUTED, 5);
    return action;
}

// =============================================================================
//  Season report (between generations): it plays out ON the harbor
//   0.0 s  medals pop over the top 3        1.5 s  DNA beams fuse hybrids
//   3.2 s  retired agents disintegrate      4.8 s  evolved agents glow green
//   6.6 s  new agents listed, next round starts at 9 s
// =============================================================================
static const RescueBoat* FindByName(const Simulation& sim, const std::string& name) {
    for (size_t i = 0; i < sim.boats.size(); i++) if (sim.boats[i]->name == name) return sim.boats[i];
    return 0;
}

static Vector2 OnCanvas(Vector2 world) { return { world.x + VIEW_X, world.y + VIEW_Y }; }

static void Tag(const char* text, Vector2 at, Color color, float size, float alpha) {
    float w = ui::measure(text, size) + 16;
    ui::roundRect({ at.x - w / 2, at.y, w, size + 8 }, 5, Fade(COL_PANEL, 0.9f * alpha));
    ui::roundRectLines({ at.x - w / 2, at.y, w, size + 8 }, 5, 1.5f, Fade(color, alpha));
    ui::textCentered(text, at.x, at.y + 4, size, Fade(color, alpha));
}

void DrawSeasonReport(const Season& season, const Simulation& sim, float animTime) {
    if (!season.inReport) return;
    const SeasonReport& rep = season.report;
    float t = season.reportTime;
    const float HYBRID_T = 1.5f, RETIRE_T = 3.2f, EVOLVE_T = 4.8f, BORN_T = 6.6f;
    DrawRectangle((int)VIEW_X, (int)VIEW_Y, (int)WORLD_W, (int)WORLD_H, Fade(COL_BACKDROP, 0.25f));

    // Stage banner
    const char* stage = t < HYBRID_T ? "RANKING" : t < RETIRE_T ? "HYBRIDIZATION" : t < EVOLVE_T ? "NATURAL SELECTION" : t < BORN_T ? "EVOLUTION" : "NEW GENERATION";
    Color stageColor = t < HYBRID_T ? COL_PAINT : t < RETIRE_T ? COL_HYBRID : t < EVOLVE_T ? COL_BAD : t < BORN_T ? COL_GOOD : COL_LABEL;
    float stagePop = EaseOutBack(Clamp(fmodf(t < HYBRID_T ? t : t < RETIRE_T ? t - HYBRID_T : t < EVOLVE_T ? t - RETIRE_T : t < BORN_T ? t - EVOLVE_T : t - BORN_T, 10.0f) / 0.4f, 0.0f, 1.0f));
    ui::roundRect({ WORLD_CX - 230, VIEW_Y + 44, 460, 76 }, 8, Fade(COL_PANEL, 0.85f));
    ui::textCentered(TextFormat("GENERATION %d", season.generation), WORLD_CX, VIEW_Y + 52, 14, COL_MUTED);
    ui::textCentered(stage, WORLD_CX + 2, VIEW_Y + 70 + 2, 38 * stagePop, Fade(BLACK, 0.6f));
    ui::textCentered(stage, WORLD_CX, VIEW_Y + 70, 38 * stagePop, stageColor);

    // 1) Medals over the top 3 (crown on the winner)
    const Color medals[3] = { COL_PAINT, Color{ 200, 210, 226, 255 }, Color{ 222, 142, 92, 255 } };
    for (size_t i = 0; i < rep.ranking.size() && i < 3; i++) {
        const RescueBoat* b = FindByName(sim, rep.ranking[i].name);
        if (!b) continue;
        float pop = EaseOutBack(Clamp((t - 0.2f - i * 0.2f) / 0.35f, 0.0f, 1.0f));
        if (pop <= 0.0f) continue;
        Vector2 c = OnCanvas({ b->position.x, b->position.y - 52 });
        DrawCircleV(c, 15 * pop, medals[i]);
        ui::ring(c, 16 * pop, 2.0f, Fade(WHITE, 0.8f));
        ui::textCentered(TextFormat("%d", (int)i + 1), c.x, c.y - 9, 18 * pop, Color{ 30, 24, 10, 255 });
        if (i == 0) for (int k = -1; k <= 1; k++)
            ui::triangle({ c.x + k * 8.0f * pop, c.y - (k == 0 ? 30.0f : 26.0f) * pop }, { c.x + (k * 8.0f - 5) * pop, c.y - 17 * pop },
                         { c.x + (k * 8.0f + 5) * pop, c.y - 17 * pop }, COL_PAINT);
        Tag(TextFormat("%d pts", rep.ranking[i].metrics.score()), { c.x, c.y + 20 }, medals[i], 13, pop);
    }

    // 2) Hybridization: a twisting DNA beam pulls the two parents together
    if (t >= HYBRID_T) {
        for (size_t i = 0; i < rep.hybrids.size(); i++) {
            const HybridRoll& h = rep.hybrids[i];
            const RescueBoat* a = FindByName(sim, h.striker);
            const RescueBoat* b = FindByName(sim, h.navigator);
            if (!a || !b) continue;
            Vector2 pa = OnCanvas(a->position), pb = OnCanvas(b->position);
            float grow = Clamp((t - HYBRID_T) / 0.6f, 0.0f, 1.0f);
            float resolved = Clamp((t - HYBRID_T - 0.8f) / 0.4f, 0.0f, 1.0f);
            float fade = t < RETIRE_T + 0.8f ? 1.0f : Clamp(1.0f - (t - RETIRE_T - 0.8f) / 0.8f, 0.0f, 1.0f);
            if (fade <= 0.0f) continue;
            Color c = (resolved < 1.0f || h.success) ? COL_HYBRID : COL_MUTED;
            Vector2 delta = Vector2Subtract(pb, pa);
            float length = Vector2Length(delta);
            Vector2 n = length > 1 ? Vector2{ -delta.y / length, delta.x / length } : Vector2{ 0, 1 };
            Vector2 p1 = pa, p2 = pa;
            for (int k = 1; k <= 32; k++) {
                float u = k / 32.0f * grow;
                float twist = u * 5.0f * PI + animTime * 6.0f;
                float amp = 10.0f * sinf(u / fmaxf(grow, 0.01f) * PI);
                Vector2 base = Vector2Add(pa, Vector2Scale(delta, u));
                Vector2 q1 = Vector2Add(base, Vector2Scale(n, sinf(twist) * amp));
                Vector2 q2 = Vector2Add(base, Vector2Scale(n, -sinf(twist) * amp));
                DrawLineEx(p1, q1, 3.0f, Fade(c, 0.95f * fade));
                DrawLineEx(p2, q2, 3.0f, Fade(Color{ 120, 200, 255, 255 }, 0.7f * fade));
                if (k % 3 == 0) DrawLineEx(q1, q2, 1.5f, Fade(WHITE, 0.4f * fade));
                p1 = q1; p2 = q2;
            }
            Vector2 mid = Vector2Lerp(pa, pb, 0.5f);
            if (resolved >= 1.0f && h.success) {
                float birth = Clamp((t - HYBRID_T - 1.2f) / 0.5f, 0.0f, 1.0f);
                float glow = 0.6f + 0.4f * sinf(animTime * 10.0f);
                DrawCircleGradient((int)mid.x, (int)mid.y, 70 * birth, Fade(COL_HYBRID, 0.55f * glow * fade), Fade(COL_HYBRID, 0.0f));
                for (int q = 0; q < 3; q++) {
                    float ph = fmodf(animTime * 1.5f + q / 3.0f, 1.0f);
                    ui::ring(mid, 20 + 60 * ph, 2.5f, Fade(COL_HYBRID, (1 - ph) * fade));
                }
                DrawBoatShape(mid, animTime * 0.8f, CONTROLLER_HYBRID, 1.4f * EaseOutBack(birth), fade, false);
                Tag(TextFormat("HYBRID %s BORN   (rolled %.2f < %.2f)", h.child.c_str(), h.roll, HYBRID_CHANCE), { mid.x, mid.y + 40 }, COL_HYBRID, 15, fade * birth);
            } else if (resolved >= 1.0f) {
                Tag(TextFormat("no match (rolled %.2f)", h.roll), { mid.x, mid.y + 16 }, COL_MUTED, 13, fade);
            } else {
                Tag(TextFormat("%d%% CHANCE...", (int)(HYBRID_CHANCE * 100)), { mid.x, mid.y + 16 }, COL_HYBRID, 14, fade);
            }
        }
    }

    // 3) Natural selection: retired agents flash red and break apart
    if (t >= RETIRE_T) {
        for (size_t i = 0; i < rep.retired.size(); i++) {
            const RescueBoat* b = FindByName(sim, rep.retired[i]);
            if (!b) continue;
            Vector2 c = OnCanvas(b->position);
            float k = Clamp((t - RETIRE_T) / 1.2f, 0.0f, 1.0f);
            DrawCircleV(c, 30 * (1 + k), Fade(COL_BAD, 0.25f * (1 - k * 0.5f)));
            for (int q = 0; q < 8; q++) {                      // debris flying outward
                float ang = q * PI / 4 + i;
                Vector2 d = { c.x + cosf(ang) * 50 * k, c.y + sinf(ang) * 50 * k };
                DrawRectanglePro({ d.x, d.y, 6, 3 }, { 3, 1.5f }, ang * RAD2DEG + k * 300, Fade(COL_BAD, 1 - k));
            }
            float s = 16;
            DrawLineEx({ c.x - s, c.y - s }, { c.x + s, c.y + s }, 5, COL_BAD);
            DrawLineEx({ c.x - s, c.y + s }, { c.x + s, c.y - s }, 5, COL_BAD);
            Tag(TextFormat("RETIRED - %s", rep.retiredReasons[i].c_str()), { c.x, c.y + 24 }, COL_BAD, 13, 1.0f);
        }
    }

    // 4) Evolution: green spiral rings rise around the agents that evolved
    if (t >= EVOLVE_T) {
        for (size_t i = 0; i < rep.evolved.size(); i++) {
            const EvolutionNote& e = rep.evolved[i];
            const RescueBoat* b = FindByName(sim, e.name);
            if (!b) continue;
            Vector2 c = OnCanvas(b->position);
            float k = Clamp((t - EVOLVE_T - i * 0.25f) / 0.5f, 0.0f, 1.0f);
            if (k <= 0) continue;
            DrawCircleGradient((int)c.x, (int)c.y, 60 * k, Fade(COL_GOOD, 0.45f), Fade(COL_GOOD, 0.0f));
            for (int q = 0; q < 4; q++) {
                float ph = fmodf(animTime * 0.9f + q / 4.0f, 1.0f);
                Vector2 rc = { c.x, c.y - 40 * ph };
                DrawRing(rc, 16 + 10 * ph, 18.5f + 10 * ph, animTime * 200 + q * 90, animTime * 200 + q * 90 + 260, 24, Fade(COL_GOOD, (1 - ph)));
            }
            float bob = sinf(animTime * 6) * 3;
            ui::triangle({ c.x, c.y - 70 + bob }, { c.x - 9, c.y - 56 + bob }, { c.x + 9, c.y - 56 + bob }, COL_GOOD);
            Tag(TextFormat("+ %s  %.1f -> %.1f %s", e.after.name, e.before.value * e.before.shownScale, e.after.value * e.after.shownScale, e.after.unit),
                { c.x, c.y + 26 }, COL_GOOD, 13, k);
        }
    }

    // 5) Compact summary card along the bottom
    Rectangle r = { WORLD_CX - 470, VIEW_Y + WORLD_H - 120, 940, 108 };
    ui::panel(r);
    float y = r.y + 12;
    std::string rank = "RANKING  ";
    for (size_t i = 0; i < rep.ranking.size(); i++) rank += TextFormat("#%d %s %d   ", (int)i + 1, rep.ranking[i].name.c_str(), rep.ranking[i].metrics.score());
    ui::text(rank.c_str(), r.x + 16, y, 13, COL_PAINT);
    y += 20;
    std::string hy = TextFormat("HYBRIDS (Striker + Navigator within %.0f m at the horn, %d%% chance)  ", HYBRID_RANGE * METERS_PER_UNIT, (int)(HYBRID_CHANCE * 100));
    if (rep.hybrids.empty()) hy += "no pair finished close enough";
    for (size_t i = 0; i < rep.hybrids.size(); i++) hy += TextFormat("%s+%s %s   ", rep.hybrids[i].striker.c_str(), rep.hybrids[i].navigator.c_str(),
                                                                       rep.hybrids[i].success ? TextFormat("-> %s", rep.hybrids[i].child.c_str()) : "no match");
    ui::text(hy.c_str(), r.x + 16, y, 13, t >= HYBRID_T ? COL_HYBRID : Fade(COL_HYBRID, 0.3f));
    y += 20;
    std::string ev = "EVOLVED (top 3 upgrade their weakest gene)  ";
    for (size_t i = 0; i < rep.evolved.size(); i++) ev += TextFormat("%s +%s   ", rep.evolved[i].name.c_str(), rep.evolved[i].after.name);
    std::string ret = "RETIRED  ";
    for (size_t i = 0; i < rep.retired.size(); i++) ret += rep.retired[i] + "   ";
    ui::text(ret.c_str(), r.x + 16, y, 13, t >= RETIRE_T ? COL_BAD : Fade(COL_BAD, 0.3f));
    ui::text(ev.c_str(), r.x + 300, y, 13, t >= EVOLVE_T ? COL_GOOD : Fade(COL_GOOD, 0.3f));
    y += 20;
    std::string born = "NEW  ";
    if (rep.born.empty()) born += "none needed";
    for (size_t i = 0; i < rep.born.size(); i++) born += rep.born[i] + "   ";
    ui::text(born.c_str(), r.x + 16, y, 13, t >= BORN_T ? COL_LABEL : Fade(COL_LABEL, 0.3f));
    ui::textRight(TextFormat("next round in %.0f s", fmaxf(0.0f, SEASON_REPORT_SECONDS - t)), r.x + r.width - 16, y, 13, COL_MUTED);
}

// =============================================================================
//  Benchmark
// =============================================================================
UiAction DrawBenchmark(const BenchmarkRunner& bench, const HudState& hud, const UiInput& input) {
    UiAction action = ACTION_NONE;
    DrawRectangle((int)VIEW_X, (int)VIEW_Y, (int)WORLD_W, (int)WORLD_H, Fade(COL_BACKDROP, 0.8f));
    Rectangle r = { VIEW_X + 30, VIEW_Y + 24, WORLD_W - 60, WORLD_H - 48 };
    ui::panel(r);
    ui::text("BENCHMARK", r.x + 28, r.y + 22, 26, COL_LABEL);
    ui::text(TextFormat("%d seeds (%u-%u) x 3 scenarios, 90 s rounds, real simulation runs", bench.seedCount, bench.firstSeed,
                        bench.firstSeed + bench.seedCount - 1), r.x + 30, r.y + 56, 14, COL_MUTED);
    Rectangle bar = { r.x + 28, r.y + 84, r.width - 56, 10 };
    ui::roundRect(bar, 5, Color{ 30, 44, 66, 255 });
    ui::roundRect({ bar.x, bar.y, fmaxf(bar.width * bench.progress(), 10.0f), bar.height }, 5, COL_NAVIGATOR);
    ui::textRight(bench.finished() ? "done" : TextFormat("%.0f%%", bench.progress() * 100.0f), bar.x + bar.width, r.y + 60, 14, COL_LABEL);

    float y = r.y + 118;
    ui::text("ISOLATED: each controller alone, same berth and capsule schedule (pure controller performance)", r.x + 28, y, 13, COL_PAINT);
    ui::text("HEAD-TO-HEAD: shared race, run twice per seed with berths and tie priority swapped (competition)", r.x + 28, y + 18, 13, COL_PAINT);
    y += 50;
    const char* head[8] = { "scenario", "controller", "deliv/run", "coll/run", "score/run", "avg cycle", "H2H wins", "H2H score/run" };
    const float cols[8] = { 0, 170, 310, 410, 500, 600, 710, 830 };
    for (int c = 0; c < 8; c++) ui::text(head[c], r.x + 28 + cols[c], y, 12, COL_MUTED);
    y += 22;
    for (int p = 0; p < PRESET_COUNT; p++) {
        for (int k = 0; k < 2; k++) {
            ControllerType t = k == 0 ? CONTROLLER_STRIKER : CONTROLLER_NAVIGATOR;
            ControllerSummary iso = bench.summary((Preset)p, "isolated", t);
            ControllerSummary h2h = bench.summary((Preset)p, "head_to_head", t);
            if (k == 0) ui::text(PresetName((Preset)p), r.x + 28, y, 15, COL_LABEL);
            ui::text(ControllerName(t), r.x + 28 + cols[1], y, 15, ControllerColor(t));
            if (iso.runs > 0) {
                ui::text(TextFormat("%.2f", iso.deliveries / iso.runs), r.x + 28 + cols[2], y, 15, COL_LABEL);
                ui::text(TextFormat("%.2f", iso.collisions / iso.runs), r.x + 28 + cols[3], y, 15, COL_LABEL);
                ui::text(TextFormat("%.0f", iso.score / iso.runs), r.x + 28 + cols[4], y, 15, COL_LABEL);
                ui::text(iso.cycleRuns > 0 ? TextFormat("%.1f s", iso.cycleTotal / iso.cycleRuns) : "N/A", r.x + 28 + cols[5], y, 15, COL_LABEL);
            }
            if (h2h.runs > 0) {
                ui::text(TextFormat("%d / %d", h2h.wins, h2h.runs), r.x + 28 + cols[6], y, 15, COL_LABEL);
                ui::text(TextFormat("%.0f", h2h.score / h2h.runs), r.x + 28 + cols[7], y, 15, COL_LABEL);
            }
            y += 26;
        }
        y += 10;
    }
    y += 8;
    ui::wrapText("Averages are plain means over finished runs. H2H wins count runs won outright; the rest are losses or draws. "
                 "Every number above is also in the CSV, row by row.", r.x + 28, y, r.width - 56, 13, 18, COL_MUTED, 3);
    if (bench.finished() && !hud.csvPath.empty())
        ui::text(TextFormat("CSV saved: %s", hud.csvPath.c_str()), r.x + 28, r.y + r.height - 92, 13, COL_GOOD);
    if (ui::button({ r.x + 28, r.y + r.height - 60, 180, 38 }, "Back  (Esc)", input, false, COL_NAVIGATOR)) action = ACTION_TITLE;
    if (bench.finished() && ui::button({ r.x + 220, r.y + r.height - 60, 200, 38 }, "Run again  (Enter)", input, true, COL_NAVIGATOR))
        action = ACTION_START_BENCHMARK;
    return action;
}
