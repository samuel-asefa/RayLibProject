#include "Harbor.h"

static float SegmentDistance(Vector2 p, Vector2 a, Vector2 b) {
    Vector2 ab = Vector2Subtract(b, a);
    float lengthSq = Vector2DotProduct(ab, ab);
    float t = lengthSq > 0.0f ? Clamp(Vector2DotProduct(Vector2Subtract(p, a), ab) / lengthSq, 0.0f, 1.0f) : 0.0f;
    return Vector2Distance(p, Vector2Add(a, Vector2Scale(ab, t)));
}

static float BoxDistance(Vector2 p, Rectangle r) {
    float hx = r.width * 0.5f, hy = r.height * 0.5f;
    float dx = fabsf(p.x - (r.x + hx)) - hx;
    float dy = fabsf(p.y - (r.y + hy)) - hy;
    float outside = sqrtf(fmaxf(dx, 0.0f) * fmaxf(dx, 0.0f) + fmaxf(dy, 0.0f) * fmaxf(dy, 0.0f));
    float inside = fminf(fmaxf(dx, dy), 0.0f);
    return outside + inside;
}

static void AddCircle(Harbor& h, float x, float y, float r, int group, LandKind kind) {
    CircleShape c = { { x, y }, r, group, kind };
    h.circles.push_back(c);
}

static void AddSegment(Harbor& h, float ax, float ay, float bx, float by, float halfWidth) {
    SegmentShape s = { { ax, ay }, { bx, by }, halfWidth };
    h.segments.push_back(s);
}

static void AddCurrent(Harbor& h, Rectangle area, float fx, float fy, const char* label) {
    CurrentZone z = { area, { fx, fy }, label };
    h.currents.push_back(z);
}

static void AddSpawn(Harbor& h, float x, float y, float w, float hgt, float weight) {
    SpawnRegion s = { { x, y, w, hgt }, weight };
    h.spawnRegions.push_back(s);
}

// Builds the harbor for a preset. The coast, the rescue station and its
// breakwaters are the same in every preset; the presets change the islands,
// the currents and where capsules tend to surface.
void Harbor::build(Preset p) {
    preset = p;
    circles.clear();
    segments.clear();
    boxes.clear();
    currents.clear();
    spawnRegions.clear();

    // ---- Shared coast and rescue station -----------------------------------
    BoxShape mainland = { { 0, 0, 58, WORLD_H }, LAND_GRASS };
    boxes.push_back(mainland);
    quay = { 0, 276, 120, 272 };
    BoxShape quayBox = { quay, LAND_CONCRETE };
    boxes.push_back(quayBox);
    AddCircle(*this, -84, 64, 150, 0, LAND_SAND);       // big, shallow curves: a natural coastline
    AddCircle(*this, -60, 196, 124, 0, LAND_SAND);
    AddCircle(*this, -96, 660, 160, 0, LAND_SAND);
    AddCircle(*this, -70, 786, 136, 0, LAND_SAND);
    AddSegment(*this, 30, 262, 244, 238, 9);          // north breakwater
    AddSegment(*this, 30, 562, 244, 586, 9);          // south breakwater
    AddCircle(*this, 250, 236, 13, 1, LAND_ROCK);     // lighthouse rock
    AddCircle(*this, 250, 588, 10, 1, LAND_ROCK);
    lighthouse = { 250, 236 };
    stationBasin = { 120, 244, 136, 336 };

    for (int i = 0; i < BERTH_COUNT; i++) {
        float y = 300.0f + 32.0f * i;
        berths[i].parking = { 150, y };
        berths[i].dropPoint = { 162, y };
        berths[i].number = i + 1;
    }

    // ---- Preset-specific water -----------------------------------------------
    if (p == PRESET_OPEN_WATER) {
        AddCircle(*this, 720, 170, 34, 2, LAND_SAND);
        AddCircle(*this, 748, 190, 24, 2, LAND_SAND);
        AddCircle(*this, 700, 196, 18, 2, LAND_SAND);
        AddCircle(*this, 930, 640, 40, 3, LAND_GRASS);
        AddCircle(*this, 900, 664, 26, 3, LAND_SAND);
        AddCircle(*this, 964, 616, 24, 3, LAND_SAND);
        AddCircle(*this, 1120, 300, 14, 4, LAND_ROCK);
        AddCircle(*this, 1144, 318, 10, 4, LAND_ROCK);
        AddCurrent(*this, { 560, -100, 130, WORLD_H + 200 }, 0, 16, "TIDAL DRIFT");
        AddSpawn(*this, 320, 50, 900, 720, 1.0f);
    } else if (p == PRESET_ISLAND_CHANNELS) {
        // Kestrel Isle in the middle hides the far side of the harbor
        AddCircle(*this, 590, 410, 92, 2, LAND_GRASS);
        AddCircle(*this, 650, 340, 66, 2, LAND_GRASS);
        AddCircle(*this, 560, 490, 64, 2, LAND_GRASS);
        AddCircle(*this, 676, 452, 52, 2, LAND_SAND);
        AddCircle(*this, 520, 380, 48, 2, LAND_SAND);
        // North and south islands form two channels around it
        AddCircle(*this, 710, 120, 64, 3, LAND_GRASS);
        AddCircle(*this, 780, 166, 48, 3, LAND_SAND);
        AddCircle(*this, 640, 96, 40, 3, LAND_SAND);
        AddCircle(*this, 710, 700, 64, 4, LAND_GRASS);
        AddCircle(*this, 780, 654, 48, 4, LAND_SAND);
        AddCircle(*this, 640, 724, 40, 4, LAND_SAND);
        // East mole: a long breakwater with sheltered water behind it
        AddSegment(*this, 1070, 300, 1070, 560, 10);
        AddCircle(*this, 1070, 294, 13, 5, LAND_ROCK);
        AddCircle(*this, 1070, 566, 13, 5, LAND_ROCK);
        AddCurrent(*this, { 820, -100, 90, WORLD_H + 200 }, 0, -18, "HARBOR EBB");
        AddSpawn(*this, 740, 250, 300, 320, 2.0f);   // behind Kestrel Isle
        AddSpawn(*this, 1096, 190, 150, 460, 2.0f);  // behind the east mole
        AddSpawn(*this, 320, 60, 340, 150, 1.0f);
        AddSpawn(*this, 320, 610, 340, 160, 1.0f);
        AddSpawn(*this, 840, 40, 380, 160, 1.0f);
        AddSpawn(*this, 840, 640, 380, 150, 1.0f);
    } else {
        // Salt River flows south across the harbor, with a slack-water gap
        AddCurrent(*this, { 470, -100, 140, 430 }, 0, 44, "SALT RIVER");
        AddCurrent(*this, { 470, 490, 140, 430 }, 0, 44, "");
        AddCurrent(*this, { 470, 330, 140, 160 }, 0, 8, "SLACK WATER");
        // A second, weaker northbound band further out
        AddCurrent(*this, { 860, -100, 110, WORLD_H + 200 }, 0, -34, "FLOOD TIDE");
        AddCircle(*this, 540, 190, 16, 2, LAND_ROCK);     // rocks inside the river
        AddCircle(*this, 546, 640, 16, 3, LAND_ROCK);
        AddCircle(*this, 740, 230, 48, 4, LAND_SAND);
        AddCircle(*this, 770, 262, 30, 4, LAND_SAND);
        AddCircle(*this, 760, 610, 52, 5, LAND_GRASS);
        AddCircle(*this, 722, 640, 30, 5, LAND_SAND);
        AddCircle(*this, 1110, 420, 56, 6, LAND_GRASS);
        AddCircle(*this, 1150, 470, 38, 6, LAND_SAND);
        AddCircle(*this, 1080, 470, 30, 6, LAND_SAND);
        AddSpawn(*this, 640, 50, 600, 720, 3.0f);
        AddSpawn(*this, 480, 50, 120, 720, 1.0f);
        AddSpawn(*this, 300, 50, 150, 720, 1.0f);
    }
}

float Harbor::distance(Vector2 p) const {
    // The edge of the world counts as a wall
    float d = fminf(fminf(p.x, WORLD_W - p.x), fminf(p.y, WORLD_H - p.y));
    for (size_t i = 0; i < circles.size(); i++) d = fminf(d, Vector2Distance(p, circles[i].center) - circles[i].radius);
    for (size_t i = 0; i < segments.size(); i++) d = fminf(d, SegmentDistance(p, segments[i].a, segments[i].b) - segments[i].halfWidth);
    for (size_t i = 0; i < boxes.size(); i++) d = fminf(d, BoxDistance(p, boxes[i].rect));
    return d;
}

// The direction in which the distance grows fastest (numerical gradient)
Vector2 Harbor::normal(Vector2 p) const {
    const float e = 0.5f;
    Vector2 n = { distance({ p.x + e, p.y }) - distance({ p.x - e, p.y }),
                  distance({ p.x, p.y + e }) - distance({ p.x, p.y - e }) };
    float length = Vector2Length(n);
    if (length < 1e-5f) return { 1.0f, 0.0f };
    return Vector2Scale(n, 1.0f / length);
}

// Current zones are rectangles whose strength fades smoothly at the edges
Vector2 Harbor::currentAt(Vector2 p) const {
    Vector2 total = { 0.0f, 0.0f };
    for (size_t i = 0; i < currents.size(); i++) {
        const Rectangle& r = currents[i].area;
        float inside = fminf(fminf(p.x - r.x, r.x + r.width - p.x), fminf(p.y - r.y, r.y + r.height - p.y));
        float t = Clamp((inside + CURRENT_FEATHER * 0.5f) / CURRENT_FEATHER, 0.0f, 1.0f);
        float weight = t * t * (3.0f - 2.0f * t);   // smoothstep
        total = Vector2Add(total, Vector2Scale(currents[i].flow, weight));
    }
    return total;
}

// March along a ray until something solid is closer than `radius`
float Harbor::raycast(Vector2 from, Vector2 dir, float maxLength, float radius) const {
    for (float t = 0.0f; t <= maxLength; t += 5.0f) {
        Vector2 point = Vector2Add(from, Vector2Scale(dir, t));
        if (distance(point) < radius) return t;
    }
    return maxLength;
}

bool Harbor::insideStation(Vector2 p) const {
    return CheckCollisionPointRec(p, stationBasin) || CheckCollisionPointRec(p, quay);
}

bool Harbor::isValidCapsuleSpot(Vector2 p, const char** reason) const {
    const char* why = 0;
    if (p.x < 30 || p.y < 30 || p.x > WORLD_W - 30 || p.y > WORLD_H - 30) why = "too close to the edge";
    else if (distance(p) < CAPSULE_CLEARANCE) why = "too close to land";
    else if (insideStation(p)) why = "inside the station basin";
    else if (Vector2Length(currentAt(p)) > 46.0f) why = "current too strong";
    if (reason) *reason = why;
    return why == 0;
}
