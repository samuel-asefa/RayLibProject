#include "Hud.h"
#include "World.h"
#include "Config.h"
#include <vector>
#include <string>
#include <algorithm>

// =============================================================================
//  ui:: text and shape helpers
// =============================================================================
namespace ui {

Font font;
static bool customFont = false;

void loadFont(const char* path) {
    customFont = false;
    font = GetFontDefault();
    if (!FileExists(path)) return;
    Font loaded = LoadFontEx(path, 64, 0, 0);
    if (loaded.texture.id == 0 || loaded.texture.id == GetFontDefault().texture.id) return;
    GenTextureMipmaps(&loaded.texture);                          // smooth when drawn small
    SetTextureFilter(loaded.texture, TEXTURE_FILTER_TRILINEAR);
    font = loaded;
    customFont = true;
}

void unloadFont() {
    if (customFont) UnloadFont(font);
    customFont = false;
}

static float spacingFor(float size) { return customFont ? 0.0f : size / 10.0f; }

float measure(const char* t, float size) {
    return MeasureTextEx(font, t, size, spacingFor(size)).x;
}

void text(const char* t, float x, float y, float size, Color color) {
    DrawTextEx(font, t, Vector2{ x, y }, size, spacingFor(size), color);
}

void textCentered(const char* t, float centerX, float y, float size, Color color) {
    text(t, centerX - measure(t, size) / 2.0f, y, size, color);
}

void textRight(const char* t, float rightX, float y, float size, Color color) {
    text(t, rightX - measure(t, size), y, size, color);
}

static float roundnessFor(Rectangle r, float radius) {
    float m = fminf(r.width, r.height);
    if (m <= 0.0f) return 0.0f;
    return Clamp(2.0f * radius / m, 0.0f, 1.0f);
}

void roundRect(Rectangle r, float radius, Color color) {
    if (r.width <= 0.0f || r.height <= 0.0f) return;
    DrawRectangleRounded(r, roundnessFor(r, radius), 8, color);
}

void roundRectLines(Rectangle r, float radius, float thickness, Color color) {
    if (r.width <= 0.0f || r.height <= 0.0f) return;
    DrawRectangleRoundedLines(r, roundnessFor(r, radius), 8, thickness, color);
}

void panel(Rectangle r, Color accent) {
    roundRect(r, 10.0f, COLOR_PANEL);
    roundRectLines(r, 10.0f, 1.2f, Fade(accent, 0.30f));
    int half = (int)((r.width - 28.0f) / 2.0f);
    DrawRectangleGradientH((int)r.x + 14, (int)r.y, half, 2, Fade(accent, 0.0f), Fade(accent, 0.95f));
    DrawRectangleGradientH((int)r.x + 14 + half, (int)r.y, half, 2, Fade(accent, 0.95f), Fade(accent, 0.0f));
}

void bar(Rectangle r, float fraction, Color fill) {
    roundRect(r, r.height / 2.0f, Fade(BLACK, 0.5f));
    fraction = Clamp(fraction, 0.0f, 1.0f);
    if (fraction <= 0.0f) return;
    Rectangle f = r;
    f.width = fmaxf(r.width * fraction, r.height);
    roundRect(f, r.height / 2.0f, fill);
}

// raylib only draws triangles whose corners are in counter-clockwise order on
// screen, so check the winding and swap two corners if needed.
void triangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) DrawTriangle(a, c, b, color);
    else DrawTriangle(a, b, c, color);
}

void diamond(Vector2 center, float radius, Color color) {
    DrawPoly(center, 4, radius, 0.0f, color);
}

void dashedLine(Vector2 a, Vector2 b, float dash, float gap, float thickness, Color color, float offset) {
    Vector2 delta = Vector2Subtract(b, a);
    float length = Vector2Length(delta);
    if (length < 1.0f) return;
    Vector2 dir = Vector2Scale(delta, 1.0f / length);
    float period = dash + gap;
    for (float s = fmodf(offset, period) - period; s < length; s += period) {
        float s0 = fmaxf(s, 0.0f);
        float s1 = fminf(s + dash, length);
        if (s1 > s0) DrawLineEx(Vector2Add(a, Vector2Scale(dir, s0)), Vector2Add(a, Vector2Scale(dir, s1)), thickness, color);
    }
}

}   // namespace ui

// =============================================================================
//  HUD
// =============================================================================
static const float SIDE_X = 1260.0f;
static const float SIDE_W = 324.0f;

static bool RanksAbove(const Player* a, const Player* b) {
    if (a->getFoodThisRound() != b->getFoodThisRound()) return a->getFoodThisRound() > b->getFoodThisRound();
    if (a->getFoodTotal() != b->getFoodTotal()) return a->getFoodTotal() > b->getFoodTotal();
    return a->getId() < b->getId();
}

// Small round portrait of a species
static void DrawPortrait(const World& world, Species s, Vector2 center, float size) {
    Color c = SpeciesColor(s);
    DrawCircleV(center, size / 2.0f + 2.0f, Fade(c, 0.22f));
    DrawRing(center, size / 2.0f, size / 2.0f + 2.0f, 0.0f, 360.0f, 36, c);
    float box = size * 0.86f;

    Texture2D t = world.textures[s];
    if (t.id == 0) return;
    float aspect = (float)t.width / (float)t.height;
    float w = aspect >= 1.0f ? box : box * aspect;
    float h = aspect >= 1.0f ? box / aspect : box;
    DrawTexturePro(t, { 0, 0, (float)t.width, (float)t.height },
                   { center.x - w / 2.0f, center.y - h / 2.0f, w, h }, Vector2Zero(), 0.0f, WHITE);
}

// ---- Sidebar: generation + timer -------------------------------------------
static void DrawHeader(const World& world, const ViewSettings& view) {
    Rectangle r = { SIDE_X, 16.0f, SIDE_W, 104.0f };
    bool report = world.phase == PHASE_REPORT;
    ui::panel(r, report ? COLOR_HYBRID : COLOR_FOOD);

    ui::text("GENERATION", r.x + 16, r.y + 12, 13, COLOR_MUTED);
    ui::text(TextFormat("%02d", world.generation), r.x + 14, r.y + 26, 42, COLOR_TEXT);

    if (report) {
        ui::textRight("EVOLVING", r.x + r.width - 16, r.y + 12, 13, COLOR_HYBRID);
        ui::textRight(TextFormat("%.1fs", fmaxf(0.0f, REPORT_DURATION - world.reportTime)), r.x + r.width - 16, r.y + 30, 30, COLOR_TEXT);
        ui::bar({ r.x + 16, r.y + 80, r.width - 32, 10 }, world.reportTime / REPORT_DURATION, COLOR_HYBRID);
    } else {
        float left = fmaxf(0.0f, ROUND_DURATION - world.roundTime);
        float fraction = left / ROUND_DURATION;
        Color c = fraction > 0.5f ? COLOR_FOOD : (fraction > 0.2f ? COLOR_GOLD : COLOR_DANGER);
        ui::textRight("FORAGING", r.x + r.width - 16, r.y + 12, 13, c);
        ui::textRight(TextFormat("%.1fs", left), r.x + r.width - 16, r.y + 30, 30, COLOR_TEXT);
        ui::bar({ r.x + 16, r.y + 80, r.width - 32, 10 }, fraction, c);
    }

    // speed / pause chips
    float chipX = r.x + 112;
    if (view.speed > 1) {
        Rectangle chip = { chipX, r.y + 40, 40, 20 };
        ui::roundRect(chip, 10, Fade(COLOR_GOLD, 0.2f));
        ui::textCentered(TextFormat("x%d", view.speed), chip.x + chip.width / 2, chip.y + 3, 15, COLOR_GOLD);
        chipX += 46;
    }
    if (view.paused) {
        Rectangle chip = { chipX, r.y + 40, 66, 20 };
        ui::roundRect(chip, 10, Fade(COLOR_DANGER, 0.25f));
        ui::textCentered("PAUSED", chip.x + chip.width / 2, chip.y + 3, 14, COLOR_DANGER);
    }
}

// ---- Sidebar: species battle --------------------------------------------------
static void DrawSpeciesBattle(const World& world) {
    Rectangle r = { SIDE_X, 132.0f, SIDE_W, 204.0f };
    ui::panel(r, COLOR_GOLD);
    ui::text("SPECIES BATTLE", r.x + 16, r.y + 12, 15, COLOR_TEXT);
    ui::textRight("food per agent", r.x + r.width - 16, r.y + 14, 12, COLOR_MUTED);

    bool report = world.phase == PHASE_REPORT;
    float averages[SPECIES_COUNT];
    int totals[SPECIES_COUNT];
    int leader = -1;
    float best = -1.0f;
    for (int s = 0; s < SPECIES_COUNT; s++) {
        int pop = report ? world.report.population[s] : world.countAlive((Species)s);
        totals[s] = world.foodThisRound((Species)s);
        averages[s] = report ? world.report.avgFood[s] : (pop > 0 ? (float)totals[s] / pop : 0.0f);
        if (pop > 0 && averages[s] > best) { best = averages[s]; leader = s; }
    }

    for (int s = 0; s < SPECIES_COUNT; s++) {
        Species sp = (Species)s;
        Color c = SpeciesColor(sp);
        float y = r.y + 38 + s * 46;
        int pop = world.countAlive(sp);
        bool present = pop > 0;
        if (s == leader && best > 0.0f) ui::roundRect({ r.x + 8, y - 3, r.width - 16, 42 }, 8, Fade(c, 0.10f));

        DrawPortrait(world, sp, { r.x + 34, y + 18 }, 34);
        ui::text(SpeciesPlural(sp), r.x + 60, y + 2, 16, present ? c : Fade(c, 0.4f));
        const char* by = s == SPECIES_WANDERER ? TextFormat("by %s", PARTNER1_NAME)
                       : s == SPECIES_SENSOR ? TextFormat("by %s", PARTNER2_NAME) : "fusion of both";
        ui::text(by, r.x + 60, y + 21, 12, COLOR_MUTED);

        if (!present && s == SPECIES_HYBRID) {
            ui::textRight("none yet", r.x + r.width - 16, y + 10, 14, COLOR_MUTED);
            continue;
        }
        if (report && world.report.population[s] == 0) {   // just born during this report
            ui::textRight("new", r.x + r.width - 16, y + 2, 20, c);
            ui::textRight(TextFormat("pop %d  wins %d", pop, world.speciesWins[s]), r.x + r.width - 16, y + 24, 12, COLOR_MUTED);
            continue;
        }
        ui::textRight(TextFormat("%.1f", averages[s]), r.x + r.width - 16, y - 1, 24, s == leader ? COLOR_TEXT : c);
        ui::textRight(TextFormat("pop %d  wins %d", pop, world.speciesWins[s]), r.x + r.width - 16, y + 24, 12, COLOR_MUTED);
        if (s == leader && best > 0.0f) ui::diamond({ r.x + r.width - 16 - ui::measure(TextFormat("%.1f", averages[s]), 24) - 10, y + 11 }, 4, COLOR_GOLD);
    }

    // Tug-of-war bar: share of all food eaten this round
    Rectangle tug = { r.x + 16, r.y + 182, r.width - 32, 10 };
    int sum = totals[0] + totals[1] + totals[2];
    ui::roundRect(tug, 5, Fade(BLACK, 0.5f));
    if (sum > 0) {
        float x = tug.x;
        for (int s = 0; s < SPECIES_COUNT; s++) {
            float w = tug.width * totals[s] / (float)sum;
            if (w > 0.5f) DrawRectangleRec({ x, tug.y, w, tug.height }, SpeciesColor((Species)s));
            x += w;
        }
    }
}

// ---- Sidebar: leaderboard ---------------------------------------------------------
static void DrawLeaderboard(const World& world, const ViewSettings& view) {
    Rectangle r = { SIDE_X, 348.0f, SIDE_W, 326.0f };
    ui::panel(r, COLOR_WANDERER);
    bool report = world.phase == PHASE_REPORT;
    ui::text(report ? "ROUND RESULTS" : "LEADERBOARD", r.x + 16, r.y + 12, 15, COLOR_TEXT);
    ui::textRight("food", r.x + r.width - 16, r.y + 14, 12, COLOR_MUTED);

    std::vector<Player*> list;
    if (report) {
        list = world.report.ranking;
    } else {
        for (size_t i = 0; i < world.agents.size(); i++) {
            if (!world.agents[i]->isEliminated()) list.push_back(world.agents[i]);
        }
        std::stable_sort(list.begin(), list.end(), RanksAbove);
    }

    const Color medals[3] = { COLOR_GOLD, COLOR_SILVER, COLOR_BRONZE };
    const float ROW = 20.0f;
    int maxRows = (int)((r.height - 44) / ROW);
    for (int i = 0; i < (int)list.size() && i < maxRows; i++) {
        const Player* a = list[i];
        float y = r.y + 38 + i * ROW;
        Color c = SpeciesColor(a->getSpecies());
        bool out = report && world.reportTime >= REPORT_T_ELIMINATE && a->isEliminated();

        if (a->getId() == view.selectedId) ui::roundRect({ r.x + 8, y - 1, r.width - 16, ROW }, 6, Fade(WHITE, 0.08f));
        if (out) ui::roundRect({ r.x + 8, y - 1, r.width - 16, ROW }, 6, Fade(COLOR_DANGER, 0.14f));

        if (i < 3) {
            DrawCircleV({ r.x + 24, y + 9 }, 8, medals[i]);
            ui::textCentered(TextFormat("%d", i + 1), r.x + 24, y + 2, 13, Color{ 20, 16, 10, 255 });
        } else {
            ui::textCentered(TextFormat("%d", i + 1), r.x + 24, y + 2, 13, COLOR_MUTED);
        }
        DrawRectangleRec({ r.x + 40, y + 2, 3, ROW - 6 }, c);
        ui::text(a->getName(), r.x + 50, y + 1, 15, out ? Fade(c, 0.4f) : c);

        // level diamonds
        int level = a->getLevel();
        int pips = level > 6 ? 6 : level;
        for (int k = 0; k < pips; k++) ui::diamond({ r.x + 92 + k * 9.0f, y + 9 }, 3.2f, COLOR_GOLD);
        if (level > 6) ui::text(TextFormat("+%d", level - 6), r.x + 92 + 6 * 9.0f, y + 3, 11, COLOR_GOLD);

        // what happened to this agent in the report
        const char* note = 0;
        Color noteColor = COLOR_MUTED;
        if (report) {
            if (out) { note = "OUT"; noteColor = COLOR_DANGER; }
            else if (world.reportTime >= REPORT_T_EVOLVE) {
                for (size_t e = 0; e < world.report.evolutions.size(); e++) {
                    const EvolutionResult& ev = world.report.evolutions[e];
                    if (ev.agent == a) { note = TextFormat("+%s", a->getGenes()[ev.geneIndex].name); noteColor = COLOR_EVOLVE; }
                }
            }
        } else {
            note = a->getState();
        }
        if (note) ui::text(note, r.x + 168, y + 3, 12, noteColor);

        ui::textRight(TextFormat("%d", a->getFoodThisRound()), r.x + r.width - 16, y + 1, 16, out ? COLOR_MUTED : COLOR_TEXT);
    }
    if ((int)list.size() > maxRows) {
        ui::textCentered(TextFormat("+%d more", (int)list.size() - maxRows), r.x + r.width / 2, r.y + r.height - 18, 12, COLOR_MUTED);
    }
}

// ---- Sidebar: history graph ------------------------------------------------------------
static void DrawHistoryGraph(const World& world) {
    Rectangle r = { SIDE_X, 686.0f, SIDE_W, 140.0f };
    ui::panel(r, COLOR_SENSOR);
    ui::text("FOOD PER AGENT BY GENERATION", r.x + 16, r.y + 12, 13, COLOR_TEXT);

    Rectangle plot = { r.x + 34, r.y + 36, r.width - 50, r.height - 58 };
    const std::vector<GenerationStats>& h = world.history;
    if (h.empty()) {
        ui::textCentered("results appear after round 1", r.x + r.width / 2, plot.y + plot.height / 2 - 6, 13, COLOR_MUTED);
        return;
    }
    const int SHOW = 12;
    int first = (int)h.size() > SHOW ? (int)h.size() - SHOW : 0;
    int count = (int)h.size() - first;

    float maxValue = 4.0f;
    for (int i = first; i < (int)h.size(); i++) {
        for (int s = 0; s < SPECIES_COUNT; s++) maxValue = fmaxf(maxValue, h[i].avgFood[s]);
    }
    maxValue = ceilf(maxValue / 2.0f) * 2.0f;

    for (int g = 0; g <= 2; g++) {   // grid lines
        float y = plot.y + plot.height * (g / 2.0f);
        DrawLineV({ plot.x, y }, { plot.x + plot.width, y }, Fade(COLOR_MUTED, 0.18f));
    }
    ui::textRight(TextFormat("%.0f", maxValue), plot.x - 6, plot.y - 6, 11, COLOR_MUTED);
    ui::textRight("0", plot.x - 6, plot.y + plot.height - 6, 11, COLOR_MUTED);

    float stepX = count > 1 ? plot.width / (count - 1) : 0.0f;
    for (int s = 0; s < SPECIES_COUNT; s++) {
        Color c = SpeciesColor((Species)s);
        bool havePrevious = false;
        Vector2 previous = { 0, 0 };
        for (int i = 0; i < count; i++) {
            const GenerationStats& g = h[first + i];
            if (g.population[s] == 0) { havePrevious = false; continue; }
            Vector2 p = { plot.x + (count > 1 ? i * stepX : plot.width / 2), plot.y + plot.height * (1.0f - g.avgFood[s] / maxValue) };
            if (havePrevious) DrawLineEx(previous, p, 2.5f, c);
            DrawCircleV(p, g.winner == s ? 4.5f : 3.0f, c);
            previous = p;
            havePrevious = true;
        }
    }
    ui::text(TextFormat("G%d", first + 1), plot.x - 4, plot.y + plot.height + 4, 11, COLOR_MUTED);
    ui::textRight(TextFormat("G%d", (int)h.size()), plot.x + plot.width + 4, plot.y + plot.height + 4, 11, COLOR_MUTED);
}

static void DrawControls() {
    float x = SIDE_X + 4;
    ui::text("SPACE pause  1-4 speed  TAB vectors  V sprites", x, 840, 13, COLOR_MUTED);
    ui::text("H legend  M mute  N end round  R restart", x, 858, 13, COLOR_MUTED);
    ui::text("Click an agent to inspect its genes", x, 876 - 2, 12, Fade(COLOR_MUTED, 0.7f));
}

// ---- Arena overlays ---------------------------------------------------------------
static void DrawEventFeed(const World& world) {
    const float BOTTOM = ARENA_Y + ARENA_H - 14.0f;
    int shown = 0;
    for (int i = (int)world.events.size() - 1; i >= 0 && shown < 6; i--) {
        const LogEntry& e = world.events[i];
        if (e.age > 10.0f) break;
        float alpha = e.age > 8.0f ? 1.0f - (e.age - 8.0f) / 2.0f : 1.0f;
        alpha *= Clamp(e.age / 0.25f, 0.0f, 1.0f);
        float w = ui::measure(e.text.c_str(), 14) + 30.0f;
        Rectangle r = { ARENA_X + 14.0f, BOTTOM - (shown + 1) * 26.0f, w, 22.0f };
        ui::roundRect(r, 11, Fade(Color{ 6, 8, 16, 255 }, 0.78f * alpha));
        DrawCircleV({ r.x + 12, r.y + 11 }, 4, Fade(e.color, alpha));
        ui::text(e.text.c_str(), r.x + 22, r.y + 4, 14, Fade(COLOR_TEXT, alpha));
        shown++;
    }
}

static void DrawBanner(const World& world) {
    float cx = ARENA_X + ARENA_W / 2.0f;
    if (world.phase == PHASE_FORAGING) {
        if (world.roundTime > 2.4f) return;
        float t = world.roundTime;
        float alpha = t < 0.3f ? t / 0.3f : (t > 1.8f ? 1.0f - (t - 1.8f) / 0.6f : 1.0f);
        float pop = EaseOutBack(Clamp(t / 0.45f, 0.0f, 1.0f));
        ui::textCentered(TextFormat("GENERATION %d", world.generation), cx, 46, 46 * pop, Fade(COLOR_TEXT, alpha));
        ui::textCentered("FORAGE!", cx, 98, 22, Fade(COLOR_FOOD, alpha));
        return;
    }

    Color c = COLOR_TEXT;
    if (world.reportTime >= REPORT_T_HYBRIDS) c = COLOR_HYBRID;
    if (world.reportTime >= REPORT_T_RANKING) c = COLOR_GOLD;
    if (world.reportTime >= REPORT_T_ELIMINATE) c = COLOR_DANGER;
    if (world.reportTime >= REPORT_T_EVOLVE) c = COLOR_EVOLVE;
    if (world.reportTime >= REPORT_T_NEXT) c = COLOR_TEXT;

    const char* title = world.reportStepTitle();
    std::string rule = world.reportStepRule();
    float ruleWidth = ui::measure(rule.c_str(), 16) + 36;
    Rectangle pill = { cx - ruleWidth / 2, 92, ruleWidth, 28 };
    ui::textCentered(title, cx + 2, 38 + 2, 44, Fade(BLACK, 0.6f));
    ui::textCentered(title, cx, 38, 44, c);
    ui::roundRect(pill, 14, Fade(Color{ 6, 8, 16, 255 }, 0.85f));
    ui::roundRectLines(pill, 14, 1.2f, Fade(c, 0.6f));
    ui::textCentered(rule.c_str(), cx, pill.y + 6, 16, COLOR_TEXT);
}

// Shrinks the font until the text fits the given width
static void FitText(const char* t, float x, float y, float maxWidth, float size, Color color) {
    while (size > 11.0f && ui::measure(t, size) > maxWidth) size -= 1.0f;
    ui::text(t, x, y, size, color);
}

// The end-of-round summary card. Each line appears when its step happens.
static void DrawReportCard(const World& world) {
    const RoundReport& rep = world.report;
    float t = world.reportTime;
    float w = 1040.0f, h = 140.0f;
    float appear = EaseOutCubic(Clamp(t / 0.5f, 0.0f, 1.0f));
    Rectangle r = { ARENA_X + ARENA_W / 2 - w / 2, ARENA_Y + ARENA_H - h - 14 + (1.0f - appear) * 40.0f, w, h };
    ui::panel(r, COLOR_HYBRID);

    ui::text(TextFormat("ROUND %d RESULTS", world.generation), r.x + 18, r.y + 12, 18, COLOR_TEXT);
    if (rep.winner >= 0) {
        Species ws = (Species)rep.winner;
        std::string line = TextFormat("%s WIN", SpeciesPlural(ws));
        for (int s = 0; s < SPECIES_COUNT; s++) {
            if (rep.population[s] == 0) continue;
            line += TextFormat("   %c %.1f", SpeciesLetter((Species)s), rep.avgFood[s]);
        }
        line += "  food/agent";
        ui::textRight(line.c_str(), r.x + w - 18, r.y + 14, 15, SpeciesColor(ws));
    }

    const float LABEL_X = r.x + 18, VALUE_X = r.x + 118, VALUE_W = w - 136;
    const float LINE = 21.0f;
    float y = r.y + 42;

    // Hybridization
    if (t >= REPORT_T_HYBRIDS) {
        ui::text("HYBRIDS", LABEL_X, y, 14, COLOR_HYBRID);
        std::string line;
        if (rep.hybrids.empty()) line = TextFormat("no Wanderer + Sensor pair was within %d px when time ran out", (int)HYBRID_RANGE);
        for (size_t i = 0; i < rep.hybrids.size(); i++) {
            const HybridAttempt& a = rep.hybrids[i];
            line += TextFormat("%s+%s ", a.wanderer->getName(), a.sensor->getName());
            if (t < REPORT_T_BIRTH) line += "rolling...";
            else if (a.success && a.child) line += TextFormat("-> %s born (roll %.2f)", a.child->getName(), a.roll);
            else if (a.roll < HYBRID_CHANCE) line += "-> no room";
            else line += TextFormat("-> no match (roll %.2f)", a.roll);
            if (i + 1 < rep.hybrids.size()) line += "     ";
        }
        FitText(line.c_str(), VALUE_X, y, VALUE_W, 14, COLOR_TEXT);
    }
    y += LINE;

    // Ranking
    if (t >= REPORT_T_RANKING) {
        ui::text("RANKING", LABEL_X, y, 14, COLOR_GOLD);
        std::string line;
        for (size_t i = 0; i < rep.ranking.size() && i < 3; i++) {
            line += TextFormat("#%d %s (%d food)     ", (int)i + 1, rep.ranking[i]->getName(), rep.ranking[i]->getFoodThisRound());
        }
        if (rep.ranking.size() > 3) {
            const Player* last = rep.ranking.back();
            line += TextFormat("...     last: %s (%d food)", last->getName(), last->getFoodThisRound());
        }
        FitText(line.c_str(), VALUE_X, y, VALUE_W, 14, COLOR_TEXT);
    }
    y += LINE;

    // Natural selection + births
    if (t >= REPORT_T_ELIMINATE) {
        ui::text("REMOVED", LABEL_X, y, 14, COLOR_DANGER);
        std::string line;
        if (rep.eliminated.empty()) line = "nobody (every candidate was the last of its species)";
        for (size_t i = 0; i < rep.eliminated.size(); i++) {
            line += TextFormat("%s (%s)", rep.eliminated[i]->getName(), rep.eliminationReasons[i].c_str());
            if (i + 1 < rep.eliminated.size()) line += "     ";
        }
        if (t >= REPORT_T_EVOLVE && !rep.offspring.empty()) {
            line += "          BORN: ";
            for (size_t i = 0; i < rep.offspring.size(); i++) {
                line += TextFormat("%s (%s)  ", rep.offspring[i]->getName(), rep.offspring[i]->getParents());
            }
        }
        FitText(line.c_str(), VALUE_X, y, VALUE_W, 14, COLOR_TEXT);
    }
    y += LINE;

    // Evolution: one column per medal
    if (t >= REPORT_T_EVOLVE) {
        ui::text("EVOLVED", LABEL_X, y, 14, COLOR_EVOLVE);
        const Color medals[3] = { COLOR_GOLD, COLOR_SILVER, COLOR_BRONZE };
        const float COLUMN = VALUE_W / 3.0f;
        if (rep.evolutions.empty()) ui::text("nobody (no agent ate enough food)", VALUE_X, y, 14, COLOR_TEXT);
        for (size_t i = 0; i < rep.evolutions.size() && i < 3; i++) {
            const EvolutionResult& e = rep.evolutions[i];
            const Gene& g = e.agent->getGenes()[e.geneIndex];
            std::string from = FormatGene(g, e.oldValue);
            std::string to = FormatGene(g, e.newValue);
            float x = VALUE_X + i * COLUMN;
            DrawCircleV({ x + 6, y + 8 }, 6, medals[e.rank]);
            FitText(TextFormat("%s %s %s->%s", e.agent->getName(), g.name, from.c_str(), to.c_str()), x + 17, y, COLUMN - 26, 14, COLOR_TEXT);
        }
    }
}

static void DrawInspector(const World& world, int id) {
    const Player* a = world.findAgent(id);
    if (!a) return;
    Species s = a->getSpecies();
    Color c = SpeciesColor(s);
    const std::vector<Gene>& genes = a->getGenes();

    float w = 318.0f;
    float h = 170.0f + genes.size() * 40.0f;
    Rectangle r = { ARENA_X + 14, ARENA_Y + 14, w, h };
    ui::panel(r, c);

    DrawPortrait(world, s, { r.x + 38, r.y + 40 }, 46);
    ui::text(a->getName(), r.x + 72, r.y + 14, 26, c);
    ui::text(TextFormat("%s  -  born gen %d", SpeciesName(s), a->getBornGeneration()), r.x + 72, r.y + 42, 13, COLOR_MUTED);
    if (a->getParents()[0] != '\0') ui::text(a->getParents(), r.x + 72, r.y + 58, 13, COLOR_MUTED);

    float y = r.y + 80;
    ui::text(TextFormat("Doing: %s", a->getState()), r.x + 16, y, 15, COLOR_TEXT);
    y += 22;
    ui::text(TextFormat("Food %d this round / %d total    Wins %d", a->getFoodThisRound(), a->getFoodTotal(), a->getWins()),
             r.x + 16, y, 13, COLOR_MUTED);
    y += 26;

    for (size_t i = 0; i < genes.size(); i++) {
        const Gene& g = genes[i];
        ui::text(g.name, r.x + 16, y, 14, COLOR_TEXT);
        std::string value = FormatGene(g, g.value);
        std::string limit = FormatGene(g, g.limit);
        ui::textRight(TextFormat("%s  (limit %s)", value.c_str(), limit.c_str()), r.x + w - 16, y, 13, COLOR_TEXT);
        ui::bar({ r.x + 16, y + 19, w - 32, 7 }, g.progress(), c);
        for (int k = 0; k < g.level && k < 8; k++) ui::diamond({ r.x + 20 + k * 10.0f, y + 33 }, 3.0f, COLOR_GOLD);
        y += 40;
    }

    int next = a->chooseGeneToEvolve();
    ui::text("Bottleneck so far (evolves if it places top 3):", r.x + 16, y + 2, 12, COLOR_MUTED);
    ui::text(next >= 0 ? genes[next].name : "every gene is maxed", r.x + 16, y + 18, 15, COLOR_EVOLVE);
}

static void DrawLegendRow(float x, float y, Color color, const char* title, const char* body) {
    DrawCircleV({ x + 8, y + 9 }, 6, color);
    ui::text(title, x + 22, y, 15, color);
    ui::text(body, x + 22, y + 19, 13, COLOR_TEXT);
}

static void DrawHelp() {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.6f));
    Rectangle r = { 150, 80, 1300, 740 };
    ui::panel(r, COLOR_GOLD);
    ui::text("HOW TO READ THE ARENA", r.x + 28, r.y + 22, 30, COLOR_TEXT);
    ui::textRight("press H to close", r.x + r.width - 28, r.y + 30, 15, COLOR_MUTED);

    float lx = r.x + 30, rx = r.x + 670, y0 = r.y + 80, step = 52;
    ui::text("AGENTS", lx, y0 - 22, 13, COLOR_MUTED);
    DrawLegendRow(lx, y0 + step * 0, COLOR_WANDERER, "WANDERER (Agent 1)", "Fast but blind. Wanders until food is inside its tractor-beam range.");
    DrawLegendRow(lx, y0 + step * 1, COLOR_WANDERER, "Dashed ring = beam range", "Bright & pulsing = charged. A red-to-cyan arc around the body = recharging.");
    DrawLegendRow(lx, y0 + step * 2, COLOR_WANDERER, "Wavy beam = tractor beam", "Reels food in. Evolves range, recharge, speed and tethers (1 -> 3 at once).");
    DrawLegendRow(lx, y0 + step * 3, COLOR_SENSOR, "SENSOR (Agent 2)", "Slow, must touch food. A radar sweep finds food when the beam passes it.");
    DrawLegendRow(lx, y0 + step * 4, COLOR_SENSOR, "Ping / brackets / reticle", "Ping = just detected. Brackets = remembered. Spinning reticle = locked target.");
    DrawLegendRow(lx, y0 + step * 5, COLOR_DANGER, "Red X = contested food", "The Sensor predicts a rival will reach it first, so it skips it.");
    DrawLegendRow(lx, y0 + step * 6, COLOR_HYBRID, "HYBRID", "Born from a Wanderer + Sensor. Has BOTH radar and beam. Spliced picture.");
    DrawLegendRow(lx, y0 + step * 7, COLOR_TEXT, "Ground ring + chevron", "The chevron always points in the direction the agent is heading.");

    ui::text("EVENTS AND RULES", rx, y0 - 22, 13, COLOR_MUTED);
    DrawLegendRow(rx, y0 + step * 0, COLOR_WANDERER, "Ripples + dashed line = eavesdropping", "A Wanderer inside a Sensor's radar hears its ping and chases that food.");
    DrawLegendRow(rx, y0 + step * 1, COLOR_DANGER, "STOLEN!", "A Wanderer's beam grabbed food that a Sensor had locked.");
    DrawLegendRow(rx, y0 + step * 2, COLOR_EVOLVE, "Green aura = evolved", "Top 3 upgrade the gene that held them back most. Bigger = more evolved.");
    DrawLegendRow(rx, y0 + step * 3, COLOR_GOLD, "Gold diamonds / gold aura", "Diamonds = number of evolutions. Gold aura = offspring of the champion.");
    DrawLegendRow(rx, y0 + step * 4, COLOR_DANGER, "Red aura + sparks = eliminated", "Last place is removed, plus one more if it starved.");
    DrawLegendRow(rx, y0 + step * 5, COLOR_HYBRID, "DNA strand = hybridization roll", "Wanderer + Sensor close together when time is up roll for a Hybrid.");
    DrawLegendRow(rx, y0 + step * 6, COLOR_FOOD, "Food + green patches", "New food every 0.4 s. Patches are fertile zones that move every round.");
    DrawLegendRow(rx, y0 + step * 7, COLOR_TEXT, "Round timeline", "25 s foraging -> 10 s report (hybrids, ranking, selection, evolution) -> reset.");

    ui::text("TAB shows the steering math: green = velocity, yellow = desired velocity, red = steering force, white = wander circle.",
             r.x + 30, r.y + r.height - 70, 15, COLOR_GOLD);
    ui::text("The agents are fully autonomous. The keys only change the view: SPACE pause, 1-4 speed, V sprite mode, M mute, N end round, R restart.",
             r.x + 30, r.y + r.height - 44, 14, COLOR_MUTED);
}

static void DrawIntro(const World& world, float appTime) {
    const float LENGTH = 4.2f;
    if (appTime > LENGTH) return;
    float alpha = appTime < 0.3f ? appTime / 0.3f : (appTime > LENGTH - 0.8f ? (LENGTH - appTime) / 0.8f : 1.0f);
    alpha = Clamp(alpha, 0.0f, 1.0f);
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(COLOR_BG, 0.82f * alpha));

    float cx = SCREEN_WIDTH / 2.0f;
    float rise = (1.0f - EaseOutCubic(Clamp(appTime / 0.8f, 0.0f, 1.0f))) * 30.0f;
    ui::textCentered("EVOLUTION ARENA", cx, 270 + rise, 78, Fade(COLOR_TEXT, alpha));
    ui::textCentered("Autonomous Agents  -  Part 2", cx, 360 + rise, 24, Fade(COLOR_MUTED, alpha));

    DrawPortrait(world, SPECIES_WANDERER, { cx - 250, 500 }, 120 * alpha);
    DrawPortrait(world, SPECIES_SENSOR, { cx + 250, 500 }, 120 * alpha);
    ui::textCentered("VS", cx, 480, 44, Fade(COLOR_GOLD, alpha));
    ui::textCentered("WANDERERS", cx - 250, 580, 22, Fade(COLOR_WANDERER, alpha));
    ui::textCentered(TextFormat("by %s", PARTNER1_NAME), cx - 250, 608, 15, Fade(COLOR_MUTED, alpha));
    ui::textCentered("SENSORS", cx + 250, 580, 22, Fade(COLOR_SENSOR, alpha));
    ui::textCentered(TextFormat("by %s", PARTNER2_NAME), cx + 250, 608, 15, Fade(COLOR_MUTED, alpha));
    ui::textCentered("Which species evolves better?", cx, 680, 20, Fade(COLOR_TEXT, alpha));
}

void DrawHud(const World& world, const ViewSettings& view) {
    world.fx.drawScreenFlash();
    DrawHeader(world, view);
    DrawSpeciesBattle(world);
    DrawLeaderboard(world, view);
    DrawHistoryGraph(world);
    DrawControls();

    if (world.phase == PHASE_FORAGING) DrawEventFeed(world);
    DrawBanner(world);
    if (world.phase == PHASE_REPORT) DrawReportCard(world);
    if (view.selectedId >= 0) DrawInspector(world, view.selectedId);
    if (view.paused) {
        Rectangle chip = { ARENA_X + ARENA_W / 2 - 120, ARENA_Y + ARENA_H / 2 - 22, 240, 44 };
        ui::roundRect(chip, 22, Fade(BLACK, 0.7f));
        ui::textCentered("PAUSED", chip.x + chip.width / 2, chip.y + 8, 28, COLOR_TEXT);
    }
    if (view.showHelp) DrawHelp();
    DrawIntro(world, view.appTime);
}
