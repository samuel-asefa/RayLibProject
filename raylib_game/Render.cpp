#include "Render.h"
#include "NavigatorBoat.h"
#include "StrikerCraft.h"

static Texture2D strikerTexture = { 0 };
void SetStrikerTexture(Texture2D t) { strikerTexture = t; }
#include "Ui.h"
#include <cstdio>

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
static float Hash01(float n) {
    float x = sinf(n * 12.9898f + 78.233f) * 43758.5453f;
    return x - floorf(x);
}

// Local boat coordinates (x toward the bow, y toward starboard) -> world
static Vector2 Local(Vector2 position, float heading, float x, float y, float scale) {
    float c = cosf(heading), s = sinf(heading);
    return { position.x + (c * x - s * y) * scale, position.y + (s * x + c * y) * scale };
}

static void LocalRect(Vector2 position, float heading, float cx, float cy, float length, float width, float scale, Color color) {
    Vector2 center = Local(position, heading, cx, cy, scale);
    Rectangle r = { center.x, center.y, length * scale, width * scale };
    DrawRectanglePro(r, { r.width / 2.0f, r.height / 2.0f }, heading * RAD2DEG, color);
}

static void DrawThickSegment(Vector2 a, Vector2 b, float halfWidth, Color color) {
    DrawLineEx(a, b, halfWidth * 2.0f, color);
    DrawCircleV(a, halfWidth, color);
    DrawCircleV(b, halfWidth, color);
}

// ---------------------------------------------------------------------------
// Boats and capsules (also used by the interface for icons)
// ---------------------------------------------------------------------------
void DrawCapsuleShape(Vector2 p, float angle, float scale, float alpha, float beacon) {
    Vector2 dir = { cosf(angle), sinf(angle) };
    Vector2 a = Vector2Add(p, Vector2Scale(dir, -5.0f * scale));
    Vector2 b = Vector2Add(p, Vector2Scale(dir, 5.0f * scale));
    Vector2 shadow = { 2.0f * scale, 3.0f * scale };
    DrawThickSegment(Vector2Add(a, shadow), Vector2Add(b, shadow), 4.6f * scale, Fade(BLACK, 0.28f * alpha));
    DrawThickSegment(a, b, 5.4f * scale, Fade(Color{ 30, 34, 44, 255 }, 0.85f * alpha));     // outline
    DrawThickSegment(a, b, 4.5f * scale, Fade(COL_CAPSULE_BAND, alpha));                      // red end caps
    DrawLineEx(Vector2Add(a, Vector2Scale(dir, 2.2f * scale)), Vector2Subtract(b, Vector2Scale(dir, 2.2f * scale)),
               9.0f * scale, Fade(COL_CAPSULE, alpha));                                       // white body
    DrawCircleV(p, 1.9f * scale, Fade(COL_BEACON, alpha * (0.45f + 0.55f * beacon)));
    if (beacon > 0.5f) DrawCircleV(p, 4.0f * scale, Fade(COL_BEACON, 0.25f * alpha * beacon));
}

// The partner's X-wing: its picture (resources/xwing.png), flying high so its
// shadow falls well below it. Without the picture a simple drawn X-wing is used.
static void DrawStrikerShape(Vector2 pos, float heading, float scale, float alpha, bool carrying) {
    float size = 56.0f * scale;
    float rotation = heading * RAD2DEG + 90.0f;
    if (strikerTexture.id > 0) {
        Rectangle src = { 0, 0, (float)strikerTexture.width, (float)strikerTexture.height };
        DrawTexturePro(strikerTexture, src, { pos.x + 9 * scale, pos.y + 12 * scale, size, size }, { size / 2, size / 2 }, rotation, Fade(BLACK, 0.35f * alpha));
        DrawTexturePro(strikerTexture, src, { pos.x, pos.y, size, size }, { size / 2, size / 2 }, rotation, Fade(WHITE, alpha));
    } else {
        Vector2 nose = Local(pos, heading, 18, 0, scale), tail = Local(pos, heading, -14, 0, scale);
        DrawLineEx(Local(pos, heading, -8, -16, scale), Local(pos, heading, -8, 16, scale), 3.0f * scale, Fade(COL_LABEL, alpha));
        DrawLineEx(tail, nose, 5.0f * scale, Fade(COL_LABEL, alpha));
        DrawLineEx(Local(pos, heading, 2, 0, scale), nose, 2.0f * scale, Fade(COL_STRIKER, alpha));
    }
    if (carrying) DrawCapsuleShape(Local(pos, heading, -6.0f, 0, scale), heading + PI / 2.0f, 0.5f * scale, alpha, 0.0f);
}

static void DrawHullShape(Vector2 pos, float heading, ControllerType type, float scale, float alpha, bool carrying);

void DrawBoatShape(Vector2 pos, float heading, ControllerType type, float scale, float alpha, bool carrying) {
    if (type == CONTROLLER_STRIKER) { DrawStrikerShape(pos, heading, scale, alpha, carrying); return; }
    DrawHullShape(pos, heading, type, scale, alpha, carrying);
    if (type == CONTROLLER_HYBRID) {          // the X-wing half rides on deck: wings + launcher
        if (strikerTexture.id > 0) {
            float size = 30.0f * scale;
            Rectangle src = { 0, 0, (float)strikerTexture.width, (float)strikerTexture.height };
            Vector2 c = Local(pos, heading, -2.0f, 0.0f, scale);
            DrawTexturePro(strikerTexture, src, { c.x, c.y, size, size }, { size / 2, size / 2 }, heading * RAD2DEG + 90.0f, Fade(WHITE, 0.95f * alpha));
        }
        DrawRing(pos, 21.0f * scale, 22.5f * scale, 0, 360, 32, Fade(COL_HYBRID, 0.6f * alpha));
    }
}

static void DrawHullShape(Vector2 pos, float heading, ControllerType type, float scale, float alpha, bool carrying) {
    Color hull = ControllerColor(type);
    const Vector2 hullPts[9] = { { 17, 0 }, { 11, -5.5f }, { 2, -7 }, { -14, -7 }, { -16, -5.5f },
                                 { -16, 5.5f }, { -14, 7 }, { 2, 7 }, { 11, 5.5f } };
    const Vector2 deckPts[7] = { { 11, 0 }, { 7, -4 }, { -12, -4.6f }, { -13.6f, -3.6f },
                                 { -13.6f, 3.6f }, { -12, 4.6f }, { 7, 4 } };
    Vector2 world[9];

    // shadow on the water
    for (int i = 0; i < 9; i++) world[i] = Vector2Add(Local(pos, heading, hullPts[i].x, hullPts[i].y, scale), { 3.0f * scale, 4.0f * scale });
    ui::fillConvex(world, 9, Fade(BLACK, 0.32f * alpha));
    // dark outline, then the painted hull
    for (int i = 0; i < 9; i++) world[i] = Local(pos, heading, hullPts[i].x * 1.08f + 0.6f, hullPts[i].y * 1.12f, scale);
    ui::fillConvex(world, 9, Fade(Color{ 16, 22, 32, 255 }, alpha));
    for (int i = 0; i < 9; i++) world[i] = Local(pos, heading, hullPts[i].x, hullPts[i].y, scale);
    ui::fillConvex(world, 9, Fade(hull, alpha));
    // deck
    for (int i = 0; i < 7; i++) world[i] = Local(pos, heading, deckPts[i].x, deckPts[i].y, scale);
    ui::fillConvex(world, 7, Fade(Color{ 230, 232, 226, 255 }, alpha));

    // Markings so the controllers differ by more than color
    if (type == CONTROLLER_HYBRID) {
        Vector2 bow[3] = { Local(pos, heading, 11, 0, scale), Local(pos, heading, 6, -3.4f, scale), Local(pos, heading, 6, 3.4f, scale) };
        ui::fillConvex(bow, 3, Fade(hull, alpha));
        LocalRect(pos, heading, 3.5f, 0, 1.6f, 8.0f, scale, Fade(hull, alpha));          // a single bold slash
    }
    if (type == CONTROLLER_NAVIGATOR || type == CONTROLLER_HYBRID) {
        LocalRect(pos, heading, -3.0f, -3.1f, 17.0f, 1.0f, scale, Fade(hull, alpha));   // twin chart stripes
        LocalRect(pos, heading, -3.0f, 3.1f, 17.0f, 1.0f, scale, Fade(hull, alpha));
        Vector2 a = Local(pos, heading, 10, 0, scale), b = Local(pos, heading, 6.5f, -2.6f, scale), c = Local(pos, heading, 6.5f, 2.6f, scale);
        DrawLineEx(a, b, 1.2f * scale, Fade(hull, alpha));
        DrawLineEx(a, c, 1.2f * scale, Fade(hull, alpha));
    }

    // cabin, windshield, outboard engine, navigation lights
    LocalRect(pos, heading, -1.5f, 0, 9.0f, 8.0f, scale, Fade(Color{ 44, 54, 70, 255 }, alpha));
    LocalRect(pos, heading, 2.6f, 0, 1.8f, 7.0f, scale, Fade(Color{ 150, 196, 222, 255 }, alpha));
    LocalRect(pos, heading, -17.6f, 0, 3.4f, 5.6f, scale, Fade(Color{ 28, 32, 38, 255 }, alpha));
    DrawCircleV(Local(pos, heading, 7, -5.4f, scale), 0.9f * scale, Fade(Color{ 230, 70, 60, 255 }, alpha));
    DrawCircleV(Local(pos, heading, 7, 5.4f, scale), 0.9f * scale, Fade(Color{ 90, 220, 120, 255 }, alpha));
    if (carrying) DrawCapsuleShape(Local(pos, heading, -9.5f, 0, scale), heading + PI / 2.0f, 0.55f * scale, alpha, 0.0f);
}

// ---------------------------------------------------------------------------
// The harbor
// ---------------------------------------------------------------------------
struct WaveGlyph { Vector2 base; float phase; };

static const std::vector<WaveGlyph>& WavesFor(const Harbor& harbor) {
    static std::vector<WaveGlyph> waves;
    static int builtFor = -1;
    if (builtFor == (int)harbor.preset) return waves;
    builtFor = harbor.preset;
    waves.clear();
    for (int i = 0; i < 520 && waves.size() < 210; i++) {
        Vector2 p = { 70.0f + Hash01(i * 3.1f) * (WORLD_W - 90.0f), 14.0f + Hash01(i * 7.7f + 1.0f) * (WORLD_H - 28.0f) };
        if (harbor.distance(p) < 22.0f || Vector2Length(harbor.currentAt(p)) > 6.0f) continue;
        WaveGlyph w = { p, Hash01(i * 1.3f) * 6.28f };
        waves.push_back(w);
    }
    return waves;
}

static void DrawWater(const Harbor& harbor, float t) {
    DrawRectangleGradientH(0, 0, (int)WORLD_W, (int)WORLD_H, COL_WATER, COL_WATER_DEEP);

    // chart grid
    for (int x = 80; x < (int)WORLD_W; x += 80) DrawLineV({ (float)x, 0 }, { (float)x, WORLD_H }, Fade(WHITE, 0.035f));
    for (int y = 80; y < (int)WORLD_H; y += 80) DrawLineV({ 0, (float)y }, { WORLD_W, (float)y }, Fade(WHITE, 0.035f));

    // depth soundings (chart flavour)
    for (int i = 0; i < 40; i++) {
        Vector2 p = { 280.0f + Hash01(i * 5.3f + 9.0f) * (WORLD_W - 320.0f), 30.0f + Hash01(i * 2.9f + 4.0f) * (WORLD_H - 60.0f) };
        if (harbor.distance(p) < 36.0f || Vector2Length(harbor.currentAt(p)) > 4.0f) continue;
        ui::text(TextFormat("%d", 6 + (int)(Hash01(i * 0.7f) * 22.0f)), p.x, p.y, 11, Fade(COL_LABEL, 0.16f));
    }

    // gentle wave crests
    const std::vector<WaveGlyph>& waves = WavesFor(harbor);
    for (size_t i = 0; i < waves.size(); i++) {
        const WaveGlyph& w = waves[i];
        float x = w.base.x + sinf(t * 0.35f + w.phase) * 6.0f;
        float y = w.base.y + sinf(t * 0.21f + w.phase * 2.0f) * 2.0f;
        float alpha = 0.10f + 0.09f * sinf(t * 0.9f + w.phase);
        Color c = Fade(COL_WAVE, alpha);
        DrawLineEx({ x - 8, y + 1.5f }, { x - 3, y - 1.2f }, 1.2f, c);
        DrawLineEx({ x - 3, y - 1.2f }, { x + 3, y - 1.2f }, 1.2f, c);
        DrawLineEx({ x + 3, y - 1.2f }, { x + 8, y + 1.5f }, 1.2f, c);
    }
}

// Streaks drift along each current at a speed proportional to its strength
static void DrawCurrents(const Harbor& harbor, float t) {
    for (size_t z = 0; z < harbor.currents.size(); z++) {
        const CurrentZone& zone = harbor.currents[z];
        float strength = Vector2Length(zone.flow);
        Rectangle r = zone.area;
        float x0 = fmaxf(r.x, 0.0f), x1 = fminf(r.x + r.width, WORLD_W);
        float y0 = fmaxf(r.y, 0.0f), y1 = fminf(r.y + r.height, WORLD_H);
        if (strength > 10.0f) DrawRectangleRec({ x0 + 10, y0, x1 - x0 - 20, y1 - y0 }, Fade(COL_CURRENT, 0.035f));
        if (strength < 1.0f) continue;
        Vector2 dir = Vector2Scale(zone.flow, 1.0f / strength);
        int k = 0;
        for (float y = y0 + 14.0f; y < y1; y += 44.0f) {
            for (float x = x0 + 14.0f; x < x1; x += 30.0f, k++) {
                float jitter = Hash01(k * 1.7f + z * 31.0f);
                Vector2 seed = { x + (jitter - 0.5f) * 14.0f, y + Hash01(k * 2.3f) * 30.0f };
                float cycle = fmodf(t * strength * 0.7f + jitter * 44.0f, 44.0f);
                Vector2 p = Vector2Add(seed, Vector2Scale(dir, cycle - 22.0f));
                if (harbor.distance(p) < 12.0f) continue;
                float local = Vector2Length(harbor.currentAt(p));
                if (local < 5.0f) continue;
                float fade = sinf(cycle / 44.0f * PI);
                Color c = Fade(COL_CURRENT, (0.08f + 0.22f * fminf(local / 40.0f, 1.0f)) * fade);
                Vector2 tail = Vector2Subtract(p, Vector2Scale(dir, 7.0f + local * 0.15f));
                DrawLineEx(tail, p, 1.4f, c);
                Vector2 side = { -dir.y, dir.x };
                DrawLineEx(p, Vector2Add(Vector2Subtract(p, Vector2Scale(dir, 4.0f)), Vector2Scale(side, 3.0f)), 1.4f, c);
                DrawLineEx(p, Vector2Subtract(Vector2Subtract(p, Vector2Scale(dir, 4.0f)), Vector2Scale(side, 3.0f)), 1.4f, c);
            }
        }
        if (zone.label[0]) {
            float cx = (x0 + x1) / 2.0f;
            float ly = r.y < 0 ? 22.0f : r.y + r.height / 2.0f - 8.0f;
            const char* label = TextFormat("%s  %.0f kn", zone.label, strength * KNOTS_PER_UNIT);
            float w = ui::measure(label, 12) + 26.0f;
            ui::roundRect({ cx - w / 2, ly - 3, w, 19 }, 4, Fade(COL_WATER_DEEP, 0.75f));
            ui::text(label, cx - w / 2 + 20, ly, 12, Fade(COL_LABEL, 0.8f));
            Vector2 a = { cx - w / 2 + 10, ly + 6.5f };
            ui::triangle(Vector2Add(a, Vector2Scale(dir, 5)), Vector2Add(a, { -dir.y * 4 - dir.x * 3, dir.x * 4 - dir.y * 3 }),
                         Vector2Add(a, { dir.y * 4 - dir.x * 3, -dir.x * 4 - dir.y * 3 }), Fade(COL_CURRENT, 0.9f));
        }
    }
}

static Color LandColor(LandKind kind, bool edge) {
    if (kind == LAND_ROCK) return edge ? COL_ROCK_DARK : COL_ROCK;
    return edge ? COL_SAND_DARK : COL_SAND;
}

static void DrawLand(const Harbor& h, float t) {
    // 1) Shallow water halos, widest first, so overlapping islands blend into one shape
    const float halo[3] = { 24.0f, 14.0f, 6.0f };
    const Color haloColor[3] = { Fade(COL_SHALLOW_DEEP, 0.45f), Fade(COL_SHALLOW, 0.55f), Fade(COL_SHALLOW_LIGHT, 0.7f) };
    for (int layer = 0; layer < 3; layer++) {
        for (size_t i = 0; i < h.circles.size(); i++) DrawCircleV(h.circles[i].center, h.circles[i].radius + halo[layer], haloColor[layer]);
        for (size_t i = 0; i < h.segments.size(); i++) DrawThickSegment(h.segments[i].a, h.segments[i].b, h.segments[i].halfWidth + halo[layer] * 0.6f, haloColor[layer]);
        DrawRectangleRec({ 0, 0, 58 + halo[layer], WORLD_H }, haloColor[layer]);
    }
    // surf line just outside the sand
    float surf = 0.18f + 0.08f * sinf(t * 1.3f);
    for (size_t i = 0; i < h.circles.size(); i++) ui::ring(h.circles[i].center, h.circles[i].radius + 3.0f, 1.2f, Fade(WHITE, surf));
    DrawRectangle(59, 0, 2, (int)WORLD_H, Fade(WHITE, surf));

    // 2) Soft shadow, then sand / rock with a darker rim (this rim IS the collision edge)
    for (size_t i = 0; i < h.circles.size(); i++) DrawCircleV(Vector2Add(h.circles[i].center, { 3, 4 }), h.circles[i].radius, Fade(Color{ 8, 28, 40, 255 }, 0.3f));
    DrawRectangle(0, 0, 58, (int)WORLD_H, COL_SAND_DARK);
    for (size_t i = 0; i < h.circles.size(); i++) DrawCircleV(h.circles[i].center, h.circles[i].radius, LandColor(h.circles[i].kind, true));
    DrawRectangle(0, 0, 55, (int)WORLD_H, COL_SAND);
    for (size_t i = 0; i < h.circles.size(); i++) DrawCircleV(h.circles[i].center, h.circles[i].radius - 2.5f, LandColor(h.circles[i].kind, false));
    for (size_t i = 0; i < h.circles.size(); i++) {           // rock highlights
        if (h.circles[i].kind != LAND_ROCK) continue;
        Vector2 c = h.circles[i].center;
        float r = h.circles[i].radius;
        DrawCircleV({ c.x - r * 0.3f, c.y - r * 0.3f }, r * 0.4f, Fade(COL_LABEL, 0.12f));
    }

    // 3) Grass: an island is grassy if any of its circles is grass, and then
    //    every circle of that island gets grass, so it reads as one landmass
    bool grassyGroup[16] = { false };
    for (size_t i = 0; i < h.circles.size(); i++) {
        int g = h.circles[i].group;
        if (g >= 0 && g < 16 && (g == 0 || h.circles[i].kind == LAND_GRASS)) grassyGroup[g] = true;
    }
    DrawRectangle(0, 0, 44, (int)WORLD_H, COL_GRASS);
    for (size_t i = 0; i < h.circles.size(); i++) {
        const CircleShape& c = h.circles[i];
        if (c.group < 16 && grassyGroup[c.group] && c.radius > 22.0f) DrawCircleV(c.center, c.radius - 11.0f, COL_GRASS);
    }
    // trees: a few per grassy circle, plus a band along the mainland
    for (size_t i = 0; i < h.circles.size(); i++) {
        const CircleShape& c = h.circles[i];
        if (c.group >= 16 || !grassyGroup[c.group] || c.radius < 30.0f) continue;
        int count = (int)(c.radius / 9.0f);
        for (int k = 0; k < count; k++) {
            float a = Hash01(i * 17.0f + k * 3.1f) * 6.28f;
            float d = sqrtf(Hash01(i * 5.0f + k * 7.7f)) * (c.radius - 20.0f);
            Vector2 p = { c.center.x + cosf(a) * d, c.center.y + sinf(a) * d };
            if (p.x < 2.0f || p.y < 2.0f || p.y > WORLD_H - 2.0f || CheckCollisionPointRec(p, h.quay)) continue;
            float r = 3.5f + Hash01(i * 2.2f + k) * 4.0f;
            DrawCircleV({ p.x + 2, p.y + 2 }, r, Fade(Color{ 30, 50, 30, 255 }, 0.35f));
            DrawCircleV(p, r, COL_GRASS_DARK);
            DrawCircleV({ p.x - r * 0.3f, p.y - r * 0.3f }, r * 0.45f, Fade(COL_GRASS, 0.85f));
        }
    }
    for (int k = 0; k < 46; k++) {
        Vector2 p = { 5.0f + Hash01(k * 3.7f) * 34.0f, Hash01(k * 9.1f) * WORLD_H };
        if (CheckCollisionPointRec(p, { h.quay.x, h.quay.y - 10, h.quay.width, h.quay.height + 20 })) continue;
        float r = 3.5f + Hash01(k * 2.2f) * 4.0f;
        DrawCircleV({ p.x + 2, p.y + 2 }, r, Fade(Color{ 30, 50, 30, 255 }, 0.35f));
        DrawCircleV(p, r, COL_GRASS_DARK);
        DrawCircleV({ p.x - r * 0.3f, p.y - r * 0.3f }, r * 0.45f, Fade(COL_GRASS, 0.85f));
    }

    // 4) Breakwaters: dark rock with lighter boulders
    for (size_t i = 0; i < h.segments.size(); i++) {
        const SegmentShape& s = h.segments[i];
        DrawThickSegment(Vector2Add(s.a, { 2, 3 }), Vector2Add(s.b, { 2, 3 }), s.halfWidth, Fade(BLACK, 0.3f));
        DrawThickSegment(s.a, s.b, s.halfWidth, COL_ROCK_DARK);
        float length = Vector2Distance(s.a, s.b);
        for (float d = 0.0f; d <= length; d += 7.0f) {
            Vector2 p = Vector2Lerp(s.a, s.b, d / length);
            float k = Hash01(d + i * 13.0f);
            Vector2 side = { -(s.b.y - s.a.y) / length, (s.b.x - s.a.x) / length };
            p = Vector2Add(p, Vector2Scale(side, (k - 0.5f) * s.halfWidth));
            DrawCircleV(p, s.halfWidth * (0.35f + 0.25f * k), LerpColor(COL_ROCK, COL_LABEL, 0.15f * k));
        }
    }
}

static void DrawStation(const Simulation& sim, float t) {
    const Harbor& h = sim.harbor;
    Rectangle q = h.quay;
    DrawRectangle((int)q.x, (int)q.y + 4, (int)q.width + 3, (int)q.height, Fade(BLACK, 0.3f));
    DrawRectangleRec(q, COL_CONCRETE_DARK);
    DrawRectangleRec({ q.x, q.y + 2, q.width - 2, q.height - 4 }, COL_CONCRETE);
    for (float y = q.y + 34; y < q.y + q.height; y += 34) DrawLineV({ q.x, y }, { q.x + q.width - 4, y }, Fade(COL_CONCRETE_DARK, 0.35f));
    DrawRectangle((int)(q.x + q.width - 7), (int)q.y + 2, 3, (int)q.height - 4, COL_PAINT);   // safety edge

    // station building (roof seen from above), helipad, service truck
    DrawRectangle(12, 292, 60, 56, Fade(BLACK, 0.25f));
    DrawRectangle(8, 288, 60, 56, Color{ 150, 72, 62, 255 });
    DrawRectangle(8, 315, 60, 2, Color{ 112, 52, 46, 255 });
    DrawRectangle(30, 300, 16, 4, COL_LABEL);
    DrawRectangle(36, 294, 4, 16, COL_LABEL);
    ui::text("RESCUE", 12, 352, 11, Fade(Color{ 60, 66, 76, 255 }, 0.9f));
    DrawCircleV({ 52, 482 }, 24, Color{ 70, 76, 84, 255 });
    ui::ring({ 52, 482 }, 19, 1.5f, Fade(WHITE, 0.8f));
    ui::textCentered("H", 52, 472, 20, Fade(WHITE, 0.85f));
    DrawRectangle(78, 382, 14, 30, Color{ 214, 216, 220, 255 });     // truck bed
    DrawRectangle(78, 412, 14, 10, Color{ 92, 104, 120, 255 });      // cab
    DrawRectangle(80, 414, 10, 3, Color{ 150, 196, 222, 255 });

    // berths: painted numbers, bollards and lane markers on the water
    for (int i = 0; i < BERTH_COUNT; i++) {
        float y = h.berths[i].parking.y;
        ui::textCentered(TextFormat("%d", h.berths[i].number), 104, y - 7, 14, Fade(Color{ 70, 74, 82, 255 }, 0.85f));
        DrawCircleV({ 113, y - 16 }, 2.6f, Color{ 40, 42, 48, 255 });
        ui::dashedLine({ 122, y - 16 }, { 186, y - 16 }, 6, 5, 1.0f, Fade(WHITE, 0.22f));
    }
    ui::dashedLine({ 122, h.berths[BERTH_COUNT - 1].parking.y + 16 }, { 186, h.berths[BERTH_COUNT - 1].parking.y + 16 }, 6, 5, 1.0f, Fade(WHITE, 0.22f));

    // each boat's home berth is marked in its color; delivered capsules sit on the quay
    for (size_t b = 0; b < sim.boats.size(); b++) {
        const RescueBoat* boat = sim.boats[b];
        float y = h.berths[boat->berth].parking.y;
        DrawRectangle(114, (int)y - 11, 4, 22, ControllerColor(boat->type));
        int shown = boat->metrics.deliveries > 8 ? 8 : boat->metrics.deliveries;
        for (int k = 0; k < shown; k++) {
            float x = 92.0f - (k % 4) * 9.0f;
            float yy = y - 5.0f + (k / 4) * 9.0f;
            DrawCapsuleShape({ x, yy }, PI / 2.0f, 0.42f, 1.0f, 0.0f);
        }
    }

    // lighthouse with a slowly sweeping beam
    Vector2 lh = h.lighthouse;
    float beam = fmodf(t * 35.0f, 360.0f);
    DrawCircleSector(lh, 130, beam - 8, beam + 8, 10, Fade(COL_BEACON, 0.03f));
    DrawCircleV(lh, 7.0f, COL_LABEL);
    ui::ring(lh, 4.5f, 2.0f, Color{ 196, 64, 56, 255 });
    DrawCircleV(lh, 2.0f, Fade(COL_BEACON, 0.6f + 0.4f * sinf(t * 3.0f)));
}

static void DrawChartFurniture() {
    // compass rose
    Vector2 c = { 1218, 758 };
    Color ink = Fade(COL_LABEL, 0.5f);
    ui::ring(c, 26, 1.0f, Fade(COL_LABEL, 0.25f));
    for (int i = 0; i < 4; i++) {
        float a = i * PI / 2.0f - PI / 2.0f;
        Vector2 tip = { c.x + cosf(a) * 24, c.y + sinf(a) * 24 };
        Vector2 l = { c.x + cosf(a + 1.2f) * 5, c.y + sinf(a + 1.2f) * 5 };
        Vector2 r = { c.x + cosf(a - 1.2f) * 5, c.y + sinf(a - 1.2f) * 5 };
        ui::triangle(tip, l, r, i == 0 ? Fade(COL_LABEL, 0.75f) : Fade(COL_LABEL, 0.3f));
    }
    ui::textCentered("N", c.x, c.y - 44, 13, ink);
    // scale bar: 100 units = 25 m
    float x = 130, y = 800;
    for (int i = 0; i < 4; i++) DrawRectangle((int)(x + i * 25), (int)y, 25, 4, i % 2 == 0 ? Fade(COL_LABEL, 0.55f) : Fade(COL_LABEL, 0.15f));
    ui::text("0", x - 3, y - 15, 11, ink);
    ui::text("25 m", x + 88, y - 15, 11, ink);
}

// ---------------------------------------------------------------------------
// Capsules, routes, boats, debug
// ---------------------------------------------------------------------------
static bool BoatKnows(const RescueBoat* b, int capsuleId) { return b->knows(capsuleId); }

static void DrawCapsules(const Simulation& sim, const WorldView& view, float t) {
    for (size_t i = 0; i < sim.capsules.size(); i++) {
        const Capsule& c = sim.capsules[i];
        float angle = Hash01(c.id * 3.3f) * PI;
        if (c.state == CAPSULE_SCHEDULED) {
            float until = c.spawnTime - sim.time;
            if (until < 1.5f) {              // bubbles just before it surfaces
                for (int k = 0; k < 4; k++) {
                    float a = Hash01(k * 5.0f + c.id) * 6.28f + t;
                    DrawCircleLines((int)(c.position.x + cosf(a) * 6), (int)(c.position.y + sinf(a) * 6), 1.6f, Fade(WHITE, 0.5f * (1.5f - until)));
                }
            }
            continue;
        }
        if (c.state != CAPSULE_AVAILABLE) continue;
        float age = sim.time - c.stateTime;
        float pop = EaseOutBack(Clamp(age / 0.5f, 0.0f, 1.0f));
        for (int k = 0; k < 2; k++) {               // slow ripple rings
            float phase = fmodf(t * 0.5f + k * 0.5f + c.id * 0.13f, 1.0f);
            ui::ring(c.position, 8.0f + phase * 16.0f, 1.0f, Fade(WHITE, 0.18f * (1.0f - phase)));
        }
        float bob = sinf(t * 2.0f + c.id) * 0.12f;
        float beacon = fmodf(t + c.id * 0.37f, 1.4f) < 0.3f ? 1.0f : 0.0f;
        DrawCapsuleShape(c.position, angle + bob, 1.15f * pop, 1.0f, beacon);

        // which boats' sonar has found it (a small dot per boat, in its color)
        if (!view.attract) {
            int dot = 0;
            for (size_t b = 0; b < sim.boats.size() && sim.boats.size() <= 3; b++) {
                if (!BoatKnows(sim.boats[b], c.id)) continue;
                DrawCircleV({ c.position.x - 6.0f + dot * 7.0f, c.position.y - 15.0f }, 2.6f, ControllerColor(sim.boats[b]->type));
                dot++;
            }
        }
        if (view.debug) ui::text(TextFormat("C%d", c.id), c.position.x + 10, c.position.y + 6, 11, Fade(COL_LABEL, 0.8f));
    }
}

static void DrawIntentions(const Simulation& sim, const WorldView& view) {
    for (size_t b = 0; b < sim.boats.size(); b++) {
        const RescueBoat* boat = sim.boats[b];
        if (boat->state == STATE_FINISHED) continue;
        Color c = ControllerColor(boat->type);
        bool selected = boat->id == view.selectedBoat;
        float alpha = selected || view.debug ? 0.85f : 0.45f;
        if (boat->type == CONTROLLER_STRIKER) {
            // Striker: one straight dashed line - it only knows "that way"
            if (boat->route.size() >= 2) {
                for (size_t i = 0; i + 1 < boat->route.size(); i++) {
                    Vector2 a = i == 0 ? boat->position : boat->route[i];
                    ui::dashedLine(a, boat->route[i + 1], 7, 6, 1.6f, Fade(c, alpha));
                }
            }
        } else if (boat->route.size() >= 2) {
            // Navigator / Hybrid: the planned route as a dotted chart line
            Vector2 previous = boat->position;
            for (size_t i = 1; i < boat->route.size(); i++) {
                Vector2 next = boat->route[i];
                float length = Vector2Distance(previous, next);
                for (float d = 0.0f; d < length; d += 9.0f) DrawCircleV(Vector2Lerp(previous, next, d / length), 1.6f, Fade(c, alpha));
                previous = next;
            }
            DrawCircleV(boat->route.back(), 3.0f, Fade(c, alpha));
        }
        // target highlight
        const Capsule* target = sim.capsule(boat->target);
        if (target && target->state == CAPSULE_AVAILABLE) {
            ui::ring(target->position, 13.0f, 1.6f, Fade(c, alpha));
            if (selected && !view.debug) ui::text(TextFormat("C%d", target->id), target->position.x + 12, target->position.y + 6, 12, COL_LABEL);
            if (boat->pickupProgress > 0.0f) ui::arc(target->position, 17.0f, 3.0f, boat->pickupProgress / PICKUP_DWELL, c);
        }
        if (boat->carrying >= 0 && boat->deliveryProgress > 0.0f)
            ui::arc(boat->homePoint(sim), DELIVERY_RADIUS - 6.0f, 3.0f, boat->deliveryProgress / DELIVERY_DWELL, c);
    }
}

static void DrawBoats(const Simulation& sim, const WorldView& view, float t) {
    // sonar pings: a faint ring sweeping outward
    for (size_t b = 0; b < sim.boats.size(); b++) {
        const RescueBoat* boat = sim.boats[b];
        const MissileLauncher* launcher = boat->getLauncher();
        if (launcher && boat->state != STATE_FINISHED) {
            Color lc = ControllerColor(boat->type);
            float reload = boat->genes[GENE_PING_INTERVAL].value;
            if (boat->type == CONTROLLER_STRIKER) ui::ring(boat->position, boat->sonarRange(), 1.0f, Fade(lc, 0.10f));   // detection range
            float f = launcher->fraction(reload);
            float pulse = 0.6f + 0.4f * sinf(t * 8.0f);
            ui::arc(boat->position, 29.0f, 3.0f, f, f >= 1.0f ? Fade(COL_BAD, pulse) : Fade(lc, 0.7f));
            for (size_t m = 0; m < launcher->missiles.size(); m++) {
                const Missile& mi = launcher->missiles[m];
                for (int k = 1; k < mi.trailCount; k++) {             // smoke trail, thick and fading
                    float fade = 1.0f - k / 10.0f;
                    DrawCircleV(mi.trail[k], 2.0f + 4.0f * (1.0f - fade), Fade(Color{ 190, 196, 210, 255 }, 0.35f * fade));
                }
                Vector2 dir = { cosf(mi.heading), sinf(mi.heading) };
                Vector2 tail = Vector2Subtract(mi.position, Vector2Scale(dir, 8));
                DrawCircleV(tail, 5.0f + 2.0f * sinf(t * 40.0f), Fade(Color{ 255, 150, 60, 255 }, 0.55f));   // engine flame
                DrawCircleV(tail, 2.5f, Fade(COL_BEACON, 0.9f));
                DrawLineEx(tail, Vector2Add(mi.position, Vector2Scale(dir, 4)), 3.5f, COL_LABEL);
                DrawCircleV(Vector2Add(mi.position, Vector2Scale(dir, 4)), 2.0f, COL_BAD);
                const Capsule* lock = sim.capsule(mi.target);
                if (lock && lock->state == CAPSULE_AVAILABLE) {       // lock-on brackets close in and rotate
                    float dist = Vector2Distance(lock->position, mi.position);
                    float r = 14.0f + fminf(dist, 200.0f) * 0.06f;
                    float spin = t * 3.0f;
                    for (int q = 0; q < 4; q++) {
                        float a = spin + q * PI / 2.0f;
                        Vector2 c = { lock->position.x + cosf(a) * r, lock->position.y + sinf(a) * r };
                        Vector2 along = { cosf(a + PI / 2.0f), sinf(a + PI / 2.0f) };
                        DrawLineEx(Vector2Subtract(c, Vector2Scale(along, 5)), Vector2Add(c, Vector2Scale(along, 5)), 2.5f, COL_BAD);
                    }
                    ui::ring(lock->position, mi.blastRadius, 1.2f, Fade(COL_BAD, 0.25f + 0.15f * pulse));
                }
            }
            if (boat->type == CONTROLLER_STRIKER) continue;
        }
        if (boat->isStunned()) {
            float a = boat->stunTimer * 300.0f;
            DrawRing(boat->position, 22, 24.5f, a, a + 220, 24, Fade(SKYBLUE, 0.85f));
            DrawCircleV(boat->position, 20, Fade(SKYBLUE, 0.12f));
        }
        if (!boat->sonarActive || boat->state == STATE_FINISHED) continue;
        float fraction = boat->sonarWave / boat->sonarRange();
        ui::ring(boat->position, boat->sonarWave, 1.4f, Fade(ControllerColor(boat->type), 0.3f * (1.0f - fraction)));
    }
    for (size_t b = 0; b < sim.boats.size(); b++) {
        const RescueBoat* boat = sim.boats[b];
        if (boat->id == view.selectedBoat) {
            float spin = t * 50.0f;
            for (int i = 0; i < 10; i++) DrawRing(boat->position, 25, 27, spin + i * 36, spin + i * 36 + 20, 4, Fade(COL_LABEL, 0.85f));
        }
        if (boat->inContactEpisode && boat->contactClear < 0.3f) ui::ring(boat->position, 22.0f, 2.0f, Fade(COL_BAD, 0.8f));
        DrawBoatShape(boat->position, boat->heading, boat->type, 1.0f, 1.0f, boat->carrying >= 0);
    }
    if (view.attract) return;
    // name tags (always upright, so color is never the only identifier)
    for (size_t b = 0; b < sim.boats.size(); b++) {
        const RescueBoat* boat = sim.boats[b];
        char labelText[32];
        if (boat->type == CONTROLLER_STRIKER && boat->carrying >= 0)
            snprintf(labelText, sizeof(labelText), "%s x%d", boat->name.c_str(), static_cast<const StrikerCraft*>(boat)->cargoCount());
        else snprintf(labelText, sizeof(labelText), "%s", boat->name.c_str());
        const char* label = labelText;
        float w = ui::measure(label, 13) + 18.0f + (boat->carrying >= 0 ? 16.0f : 0.0f);
        Rectangle r = { boat->position.x - w / 2.0f, boat->position.y - 38.0f, w, 19.0f };
        ui::roundRect(r, 4, Fade(COL_PANEL, 0.88f));
        DrawRectangle((int)r.x + 3, (int)r.y + 4, 3, 11, ControllerColor(boat->type));
        ui::text(label, r.x + 11, r.y + 3, 13, COL_LABEL);
        if (boat->carrying >= 0) DrawCapsuleShape({ r.x + w - 10, r.y + 9.5f }, 0.0f, 0.5f, 1.0f, 0.0f);
        int level = 0;
        for (size_t g = 0; g < boat->genes.size(); g++) level += boat->genes[g].level;
        for (int k = 0; k < level && k < 8; k++) DrawPoly({ r.x + 6 + k * 7.0f, r.y + 23 }, 4, 2.6f, 0, COL_PAINT);
    }
}

static void DrawDebug(const Simulation& sim, const WorldView& view) {
    const NavGrid& g = sim.grid;
    for (int i = 0; i < (int)g.blocked.size(); i++) {
        if (!g.blocked[i]) continue;
        Vector2 c = g.cellCenter(i);
        DrawRectangle((int)(c.x - NAV_CELL / 2), (int)(c.y - NAV_CELL / 2), (int)NAV_CELL, (int)NAV_CELL, Fade(COL_BAD, 0.12f));
    }
    for (int x = 0; x <= g.cols; x++) DrawLineV({ x * NAV_CELL, 0 }, { x * NAV_CELL, WORLD_H }, Fade(WHITE, 0.03f));
    for (int y = 0; y <= g.rows; y++) DrawLineV({ 0, y * NAV_CELL }, { WORLD_W, y * NAV_CELL }, Fade(WHITE, 0.03f));

    // current vectors
    for (float y = 40; y < WORLD_H; y += 80) {
        for (float x = 40; x < WORLD_W; x += 80) {
            Vector2 f = sim.harbor.currentAt({ x, y });
            if (Vector2Length(f) < 3.0f) continue;
            DrawLineEx({ x, y }, Vector2Add({ x, y }, Vector2Scale(f, 0.6f)), 1.5f, Fade(COL_CURRENT, 0.8f));
            DrawCircleV(Vector2Add({ x, y }, Vector2Scale(f, 0.6f)), 2.0f, COL_CURRENT);
        }
    }
    for (size_t i = 0; i < sim.capsules.size(); i++) {
        if (sim.capsules[i].state == CAPSULE_AVAILABLE) ui::ring(sim.capsules[i].position, PICKUP_RADIUS, 1.0f, Fade(COL_BEACON, 0.5f));
    }
    for (size_t b = 0; b < sim.boats.size(); b++) {
        const RescueBoat* boat = sim.boats[b];
        Color c = ControllerColor(boat->type);
        ui::ring(boat->homePoint(sim), DELIVERY_RADIUS, 1.0f, Fade(c, 0.6f));
        ui::ring(boat->position, boat->sonarRange(), 1.0f, Fade(c, 0.25f));
        if (!boat->isAirborne())
            for (int k = 0; k < 2; k++) DrawCircleLines((int)boat->hullCircle(k).x, (int)boat->hullCircle(k).y, HULL_CIRCLE_RADIUS, YELLOW);
        for (int k = 0; k < 5; k++) {
            const Feeler& f = boat->feelers[k];
            DrawLineEx(f.from, f.to, 1.2f, f.fraction < 0.999f ? COL_BAD : Fade(COL_GOOD, 0.7f));
        }
        DrawLineEx(boat->position, boat->aimPoint, 1.0f, Fade(WHITE, 0.6f));
        Vector2 hd = { cosf(boat->desiredHeading), sinf(boat->desiredHeading) };
        DrawLineEx(boat->position, Vector2Add(boat->position, Vector2Scale(hd, 34)), 2.0f, Fade(COL_BEACON, 0.8f));
        if (boat->type != CONTROLLER_STRIKER) {
            for (size_t i = 0; i < boat->route.size(); i++) DrawCircleV(boat->route[i], 3.0f, c);
            const NavigatorBoat* nav = static_cast<const NavigatorBoat*>(boat);
            if (nav->searchSector >= 0 && boat->target < 0) {
                Vector2 sc = NavigatorBoat::sectorCenter(nav->searchSector);
                DrawRectangleLines((int)(sc.x - WORLD_W / SECTOR_COLS / 2), (int)(sc.y - WORLD_H / SECTOR_ROWS / 2),
                                   (int)(WORLD_W / SECTOR_COLS), (int)(WORLD_H / SECTOR_ROWS), Fade(c, 0.7f));
            }
        }
        const char* info = TextFormat("%s  %s%s  %.0f kn", boat->name.c_str(), BoatStateName(boat->state),
                                      boat->avoiding ? " +avoid" : "", boat->groundSpeed() * KNOTS_PER_UNIT);
        ui::text(info, boat->position.x + 22, boat->position.y + 10, 12, COL_LABEL);
    }
    ui::roundRect({ 8, 8, 150, 22 }, 4, Fade(COL_BAD, 0.85f));
    ui::text("DEBUG OVERLAY", 16, 12, 14, COL_LABEL);
    if (sim.boats.size() >= 2)
        ui::text(TextFormat("tie priority: %s", sim.boats[0]->name.c_str()), 166, 12, 13, COL_LABEL);
}

static void DrawEditGhost(const Simulation& sim, const WorldView& view) {
    if (!view.ghostVisible) return;
    Color c = view.ghostValid ? COL_GOOD : COL_BAD;
    ui::ring(view.ghost, 18.0f, 2.0f, c);
    DrawCapsuleShape(view.ghost, 0.4f, 1.0f, 0.55f, 0.0f);
    if (!view.ghostValid) {
        DrawLineEx({ view.ghost.x - 8, view.ghost.y - 8 }, { view.ghost.x + 8, view.ghost.y + 8 }, 2.5f, c);
        DrawLineEx({ view.ghost.x - 8, view.ghost.y + 8 }, { view.ghost.x + 8, view.ghost.y - 8 }, 2.5f, c);
        if (view.ghostReason) {
            float w = ui::measure(view.ghostReason, 13) + 14;
            ui::roundRect({ view.ghost.x + 22, view.ghost.y - 10, w, 20 }, 4, Fade(COL_PANEL, 0.9f));
            ui::text(view.ghostReason, view.ghost.x + 29, view.ghost.y - 7, 13, COL_BAD);
        }
    }
}

void DrawWorld(const Simulation& sim, const Visuals& fx, const WorldView& view, float t) {
    DrawWater(sim.harbor, t);
    DrawCurrents(sim.harbor, t);
    DrawLand(sim.harbor, t);
    DrawStation(sim, t);
    DrawChartFurniture();
    DrawCapsules(sim, view, t);
    if (!view.attract) DrawIntentions(sim, view);
    fx.drawUnder();
    DrawBoats(sim, view, t);
    fx.drawOver();
    if (view.debug) DrawDebug(sim, view);
    if (view.editMode) DrawEditGhost(sim, view);
}

// ---------------------------------------------------------------------------
// Visual-only effects
// ---------------------------------------------------------------------------
void Visuals::reset() {
    puffs.clear();
    ripples.clear();
    texts.clear();
    sparks.clear();
    fireballs.clear();
    for (int i = 0; i < 16; i++) emitClock[i] = 0.0f;
}

// A private random stream for effects only (never touches the simulation's seeds)
float Visuals::random(float a, float b) {
    noise ^= noise << 13; noise ^= noise >> 17; noise ^= noise << 5;
    return a + (b - a) * ((noise & 0xFFFFFF) / 16777216.0f);
}

void Visuals::burst(Vector2 at, Color color, int count, float speed, float size, float life, float drag, Vector2 bias) {
    for (int i = 0; i < count && sparks.size() < 1200; i++) {
        float angle = random(0.0f, 2.0f * PI);
        float s = speed * random(0.3f, 1.0f);
        Spark p = { at, { cosf(angle) * s + bias.x, sinf(angle) * s + bias.y }, color, 0.0f, life * random(0.6f, 1.2f), size * random(0.6f, 1.3f), drag };
        sparks.push_back(p);
    }
}

void Visuals::onEvent(const Simulation& sim, const SimEvent& e) {
    const RescueBoat* boat = sim.boatById(e.boatId);
    Color c = boat ? ControllerColor(boat->type) : WHITE;
    Ripple r = { e.position, c, 0.0f, 0.8f, 30.0f };
    FloatText ft;
    ft.position = { e.position.x, e.position.y - 26 };
    ft.age = 0.0f;
    ft.life = 1.5f;
    ft.size = 18.0f;
    ft.text[0] = '\0';
    const Color fire = { 255, 150, 60, 255 }, hot = { 255, 230, 140, 255 };
    switch (e.type) {
        case EVENT_CAPSULE_SURFACED:
            r.color = WHITE; r.radius = 26.0f; ripples.push_back(r);
            burst(e.position, WHITE, 8, 60.0f, 2.0f, 0.6f);
            break;
        case EVENT_DETECTED:
            if (sim.boats.size() <= 3) { r.radius = 16.0f; r.life = 0.5f; ripples.push_back(r); }
            break;
        case EVENT_MISSILE_FIRED:
            if (boat) {
                Vector2 dir = boat->forward();
                burst(e.position, hot, 10, 90.0f, 2.5f, 0.3f, 3.0f, Vector2Scale(dir, 120.0f));
                r.color = hot; r.radius = 14.0f; r.life = 0.25f; ripples.push_back(r);
            }
            break;
        case EVENT_PICKUP:
            ripples.push_back(r);
            r.color = WHITE; r.radius = 22.0f; ripples.push_back(r);
            burst(e.position, c, 12, 110.0f, 2.6f, 0.6f);
            burst(e.position, WHITE, 8, 70.0f, 2.0f, 0.5f);
            snprintf(ft.text, sizeof(ft.text), "C%d aboard", e.capsuleId);
            ft.color = c;
            texts.push_back(ft);
            break;
        case EVENT_DELIVERY:
            r.radius = 56.0f; r.life = 1.0f; ripples.push_back(r);
            r.color = COL_GOOD; r.radius = 36.0f; r.life = 0.8f; ripples.push_back(r);
            burst(e.position, COL_GOOD, 18, 140.0f, 3.0f, 1.0f, 1.8f, { 0, -60.0f });
            burst(e.position, COL_PAINT, 12, 120.0f, 2.5f, 0.9f, 1.8f, { 0, -50.0f });
            snprintf(ft.text, sizeof(ft.text), "+%d", POINTS_PER_DELIVERY);
            ft.color = COL_GOOD;
            ft.size = 26.0f;
            ft.position = { e.position.x + 34, e.position.y - 22 };
            texts.push_back(ft);
            break;
        case EVENT_DETONATION: {
            Fireball fb = { e.position, e.value, 0.0f, 0.55f };
            fireballs.push_back(fb);
            r.color = fire; r.radius = e.value * 1.15f; r.life = 0.6f; ripples.push_back(r);
            r.color = WHITE; r.radius = e.value * 0.6f; r.life = 0.3f; ripples.push_back(r);
            burst(e.position, hot, 26, 260.0f, 3.0f, 0.55f, 3.5f);
            burst(e.position, fire, 18, 180.0f, 3.5f, 0.7f, 3.0f);
            burst(e.position, Color{ 120, 124, 136, 255 }, 10, 40.0f, 7.0f, 1.2f, 1.2f);    // smoke
            if (e.capsuleId > 0) {
                snprintf(ft.text, sizeof(ft.text), "BLAST x%d", e.capsuleId);
                ft.color = hot;
                ft.size = 22.0f;
                texts.push_back(ft);
            }
            break;
        }
        case EVENT_STUN:
            r.color = SKYBLUE; r.radius = 40.0f; ripples.push_back(r);
            burst(e.position, SKYBLUE, 18, 150.0f, 2.5f, 0.6f);
            snprintf(ft.text, sizeof(ft.text), "STUNNED");
            ft.color = SKYBLUE;
            ft.size = 20.0f;
            texts.push_back(ft);
            break;
        case EVENT_COLLISION:
            r.color = COL_BAD; r.radius = 28.0f; r.life = 0.6f; ripples.push_back(r);
            burst(e.position, COL_BAD, 12, 120.0f, 2.5f, 0.5f);
            burst(e.position, WHITE, 6, 90.0f, 2.0f, 0.4f);
            snprintf(ft.text, sizeof(ft.text), "-%d", COLLISION_PENALTY);
            ft.color = COL_BAD;
            texts.push_back(ft);
            break;
        default: break;
    }
    if (ripples.size() > 100) ripples.erase(ripples.begin(), ripples.begin() + 25);
    if (texts.size() > 30) texts.erase(texts.begin(), texts.begin() + 10);
}

void Visuals::update(const Simulation& sim, float dt) {
    if (dt <= 0.0f) return;
    // wake: puffs left behind the stern, spreading out to both sides
    for (size_t b = 0; b < sim.boats.size() && b < 16; b++) {
        const RescueBoat* boat = sim.boats[b];
        float speed = fabsf(boat->speed);
        if (speed < 10.0f || boat->isAirborne()) continue;      // aircraft leave no wake
        emitClock[b] += dt;
        while (emitClock[b] >= 0.04f) {
            emitClock[b] -= 0.04f;
            Vector2 fwd = boat->forward();
            Vector2 side = { -fwd.y, fwd.x };
            Vector2 stern = Vector2Add(boat->position, Vector2Scale(fwd, -16.0f));
            for (int s = -1; s <= 1; s += 2) {
                Puff p;
                p.position = Vector2Add(stern, Vector2Scale(side, 4.0f * s));
                p.drift = Vector2Add(Vector2Scale(side, s * (6.0f + speed * 0.14f)), Vector2Scale(fwd, -speed * 0.08f));
                p.age = 0.0f;
                p.life = 0.9f + speed / BOAT_MAX_SPEED * 0.9f;
                p.size = 1.4f + speed * 0.012f;
                puffs.push_back(p);
            }
        }
    }
    if (puffs.size() > 900) puffs.erase(puffs.begin(), puffs.begin() + (puffs.size() - 900));
    for (size_t i = 0; i < puffs.size();) {
        puffs[i].age += dt;
        if (puffs[i].age >= puffs[i].life) { puffs[i] = puffs.back(); puffs.pop_back(); continue; }
        puffs[i].position = Vector2Add(puffs[i].position, Vector2Scale(puffs[i].drift, dt));
        puffs[i].drift = Vector2Scale(puffs[i].drift, 1.0f - 1.5f * dt);
        i++;
    }
    for (size_t i = 0; i < sparks.size();) {
        Spark& p = sparks[i];
        p.age += dt;
        if (p.age >= p.life) { sparks[i] = sparks.back(); sparks.pop_back(); continue; }
        p.position = Vector2Add(p.position, Vector2Scale(p.velocity, dt));
        p.velocity = Vector2Scale(p.velocity, 1.0f - fminf(p.drag * dt, 0.9f));
        i++;
    }
    for (size_t i = 0; i < fireballs.size();) {
        fireballs[i].age += dt;
        if (fireballs[i].age >= fireballs[i].life) { fireballs.erase(fireballs.begin() + i); continue; }
        i++;
    }
    for (size_t i = 0; i < ripples.size();) {
        ripples[i].age += dt;
        if (ripples[i].age >= ripples[i].life) { ripples.erase(ripples.begin() + i); continue; }
        i++;
    }
    for (size_t i = 0; i < texts.size();) {
        texts[i].age += dt;
        if (texts[i].age >= texts[i].life) { texts.erase(texts.begin() + i); continue; }
        texts[i].position.y -= 22.0f * dt;
        i++;
    }
}

void Visuals::drawUnder() const {
    for (size_t i = 0; i < puffs.size(); i++) {
        float t = puffs[i].age / puffs[i].life;
        DrawCircleV(puffs[i].position, puffs[i].size * (1.0f + t * 2.2f), Fade(WHITE, 0.32f * (1.0f - t)));
    }
    for (size_t i = 0; i < ripples.size(); i++) {
        float t = ripples[i].age / ripples[i].life;
        ui::ring(ripples[i].position, ripples[i].radius * EaseOutCubic(t), 2.0f * (1.0f - t) + 0.5f, Fade(ripples[i].color, 0.8f * (1.0f - t)));
    }
}

void Visuals::drawOver() const {
    for (size_t i = 0; i < fireballs.size(); i++) {               // fireball: hot core, orange shell, fading
        const Fireball& f = fireballs[i];
        float t = f.age / f.life;
        float radius = f.radius * (0.35f + 0.65f * EaseOutCubic(fminf(t * 2.0f, 1.0f)));
        float alpha = 1.0f - t;
        DrawCircleGradient((int)f.position.x, (int)f.position.y, radius, Fade(Color{ 255, 236, 170, 255 }, 0.85f * alpha),
                           Fade(Color{ 255, 110, 40, 255 }, 0.0f));
        DrawCircleV(f.position, radius * 0.45f * (1.0f - t), Fade(WHITE, 0.8f * alpha));
    }
    for (size_t i = 0; i < sparks.size(); i++) {
        const Spark& p = sparks[i];
        float t = p.age / p.life;
        DrawCircleV(p.position, p.size * (1.0f - 0.5f * t), Fade(p.color, 0.9f * (1.0f - t)));
    }
    for (size_t i = 0; i < texts.size(); i++) {
        float t = texts[i].age / texts[i].life;
        float alpha = t < 0.7f ? 1.0f : 1.0f - (t - 0.7f) / 0.3f;
        float size = texts[i].size * (0.6f + 0.4f * EaseOutBack(fminf(texts[i].age / 0.25f, 1.0f)));
        float w = ui::measure(texts[i].text, size);
        ui::text(texts[i].text, texts[i].position.x - w / 2 + 1.5f, texts[i].position.y + 1.5f, size, Fade(BLACK, 0.65f * alpha));
        ui::text(texts[i].text, texts[i].position.x - w / 2, texts[i].position.y, size, Fade(texts[i].color, alpha));
    }
}
