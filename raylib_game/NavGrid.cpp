#include "NavGrid.h"
#include <queue>
#include <functional>
#include <algorithm>

void NavGrid::build(const Harbor& h) {
    harbor = &h;
    cols = (int)ceilf(WORLD_W / NAV_CELL);
    rows = (int)ceilf(WORLD_H / NAV_CELL);
    int count = cols * rows;
    blocked.assign(count, 0);
    shoreFactor.assign(count, 1.0f);
    flow.assign(count, Vector2Zero());
    for (int i = 0; i < count; i++) {
        Vector2 c = cellCenter(i);
        float d = h.distance(c);
        blocked[i] = d < BOAT_CLEARANCE ? 1 : 0;
        // up to +60% cost right next to the inflated shore, fading out by 40 units
        shoreFactor[i] = 1.0f + 0.6f * Clamp(1.0f - (d - BOAT_CLEARANCE) / 40.0f, 0.0f, 1.0f);
        flow[i] = h.currentAt(c);
    }
}

int NavGrid::cellAt(Vector2 p) const {
    int c = (int)(p.x / NAV_CELL), r = (int)(p.y / NAV_CELL);
    if (c < 0 || r < 0 || c >= cols || r >= rows) return -1;
    return r * cols + c;
}

Vector2 NavGrid::cellCenter(int cell) const {
    return { (cell % cols + 0.5f) * NAV_CELL, (cell / cols + 0.5f) * NAV_CELL };
}

// When a boat is squeezed against the shore its own cell can be blocked; plan
// from the closest free cell instead.
int NavGrid::nearestFreeCell(Vector2 p) const {
    int start = cellAt(Vector2Clamp(p, { 1, 1 }, { WORLD_W - 1, WORLD_H - 1 }));
    if (isFree(start)) return start;
    int c0 = start % cols, r0 = start / cols;
    int best = -1;
    float bestDistance = 1e9f;
    for (int radius = 1; radius < 12 && best < 0; radius++) {
        for (int r = r0 - radius; r <= r0 + radius; r++) {
            for (int c = c0 - radius; c <= c0 + radius; c++) {
                if (c < 0 || r < 0 || c >= cols || r >= rows) continue;
                int cell = r * cols + c;
                if (!isFree(cell)) continue;
                float d = Vector2Distance(p, cellCenter(cell));
                if (d < bestDistance) { bestDistance = d; best = cell; }
            }
        }
    }
    return best;
}

float NavGrid::costAt(const Field& field, Vector2 p) const {
    int cell = nearestFreeCell(p);
    if (cell < 0 || field.cost.empty()) return INFINITY;
    return field.cost[cell];
}

// Seconds to sail from one cell to a neighbour: distance / ground speed.
// Ground speed = cruise speed + the part of the current pointing our way,
// never below 30% of cruise, so every cost stays positive.
float NavGrid::edgeTime(int from, int to) const {
    Vector2 a = cellCenter(from), b = cellCenter(to);
    Vector2 delta = Vector2Subtract(b, a);
    float length = Vector2Length(delta);
    Vector2 dir = Vector2Scale(delta, 1.0f / length);
    Vector2 current = Vector2Scale(Vector2Add(flow[from], flow[to]), 0.5f);
    float cruise = BOAT_MAX_SPEED * CRUISE_FRACTION;
    float groundSpeed = fmaxf(cruise + Vector2DotProduct(current, dir), cruise * 0.3f);
    return length / groundSpeed * shoreFactor[to];
}

// Dijkstra over the grid (8 neighbours, no cutting past blocked corners).
void NavGrid::run(int origin, bool reverse, Field& out) const {
    int count = cols * rows;
    out.cost.assign(count, INFINITY);
    out.link.assign(count, -1);
    out.origin = origin;
    out.reverse = reverse;
    if (!isFree(origin)) return;

    typedef std::pair<float, int> Entry;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry> > open;
    out.cost[origin] = 0.0f;
    open.push(Entry(0.0f, origin));
    const int dc[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
    const int dr[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };

    while (!open.empty()) {
        Entry top = open.top();
        open.pop();
        int cell = top.second;
        if (top.first > out.cost[cell]) continue;   // an older, worse entry
        int c = cell % cols, r = cell / cols;
        for (int k = 0; k < 8; k++) {
            int nc = c + dc[k], nr = r + dr[k];
            if (nc < 0 || nr < 0 || nc >= cols || nr >= rows) continue;
            int next = nr * cols + nc;
            if (!isFree(next)) continue;
            if (k >= 4 && (!isFree(r * cols + nc) || !isFree(nr * cols + c))) continue;  // no corner cutting
            // Forward: we sail cell -> next. Reverse: we are walking backwards
            // from the goal, so the real boat would sail next -> cell.
            float step = reverse ? edgeTime(next, cell) : edgeTime(cell, next);
            float total = out.cost[cell] + step;
            if (total < out.cost[next]) {
                out.cost[next] = total;
                out.link[next] = cell;
                open.push(Entry(total, next));
            }
        }
    }
}

void NavGrid::computeFrom(int startCell, Field& out) const { run(startCell, false, out); }
void NavGrid::computeTo(int goalCell, Field& out) const { run(goalCell, true, out); }

std::vector<Vector2> NavGrid::routeFromField(const Field& forward, Vector2 start, Vector2 target) const {
    std::vector<Vector2> points;
    int cell = nearestFreeCell(target);
    if (cell < 0 || forward.cost.empty() || forward.cost[cell] == INFINITY) return points;
    while (cell >= 0) {                          // walk the parent links back to the start
        points.push_back(cellCenter(cell));
        if (cell == forward.origin) break;
        cell = forward.link[cell];
    }
    std::reverse(points.begin(), points.end());
    points.insert(points.begin(), start);
    points.push_back(target);
    return smooth(points);
}

std::vector<Vector2> NavGrid::routeToGoal(const Field& reverse, Vector2 start, Vector2 goal) const {
    std::vector<Vector2> points;
    int cell = nearestFreeCell(start);
    if (cell < 0 || reverse.cost.empty() || reverse.cost[cell] == INFINITY) return points;
    points.push_back(start);
    int guard = 0;
    while (cell >= 0 && guard++ < cols * rows) {  // follow the "next hop" links to the goal
        points.push_back(cellCenter(cell));
        if (cell == reverse.origin) break;
        cell = reverse.link[cell];
    }
    points.push_back(goal);
    return smooth(points);
}

// A straight line is safe if every point on it keeps `clearance` from land.
bool NavGrid::lineOfSight(Vector2 a, Vector2 b, float clearance) const {
    float length = Vector2Distance(a, b);
    int steps = (int)(length / 6.0f) + 1;
    for (int i = 0; i <= steps; i++) {
        Vector2 p = Vector2Lerp(a, b, (float)i / steps);
        if (harbor->distance(p) < clearance) return false;
    }
    return true;
}

// String pulling: skip grid corners when a straight line is clear. A shortcut
// is only taken if it doesn't run through stronger current than the original
// path did, so smoothing never undoes the planner's current avoidance.
std::vector<Vector2> NavGrid::smooth(const std::vector<Vector2>& points) const {
    if (points.size() <= 2) return points;
    std::vector<Vector2> result;
    result.push_back(points[0]);
    size_t anchor = 0;
    while (anchor < points.size() - 1) {
        size_t best = anchor + 1;
        float strongest = Vector2Length(harbor->currentAt(points[anchor]));
        size_t last = std::min(points.size() - 1, anchor + 30);   // look at most 30 points ahead
        for (size_t j = anchor + 1; j <= last; j++) {
            strongest = fmaxf(strongest, Vector2Length(harbor->currentAt(points[j])));
            if (!lineOfSight(points[anchor], points[j], BOAT_CLEARANCE - 3.0f)) continue;
            bool calmEnough = true;
            for (int s = 1; s < 8 && calmEnough; s++) {
                Vector2 p = Vector2Lerp(points[anchor], points[j], s / 8.0f);
                if (Vector2Length(harbor->currentAt(p)) > strongest + 6.0f) calmEnough = false;
            }
            if (calmEnough) best = j;
        }
        result.push_back(points[best]);
        anchor = best;
    }
    return result;
}
