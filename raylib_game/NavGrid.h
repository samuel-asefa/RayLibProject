#pragma once
// =============================================================================
//  NavGrid.h  -  the coarse chart the NAVIGATOR plans on.
//
//  The harbor is divided into 16x16 cells. A cell is blocked if its center is
//  closer to land than BOAT_CLEARANCE ("obstacles inflated by the boat's
//  size"), so any route through free cells keeps the hull off the rocks.
//
//  Moving between neighbouring cells costs TIME: distance divided by the speed
//  the boat makes over the ground there (cruise speed plus the current along
//  that direction). Costs are always positive, so plain Dijkstra finds the
//  quickest route. One Dijkstra run gives the travel time to EVERY cell at
//  once, which is exactly what is needed to compare all capsules.
// =============================================================================
#include "Config.h"
#include "Harbor.h"
#include <vector>

class NavGrid {
public:
    // Result of one Dijkstra run.
    //  forward field: cost = seconds from the origin to each cell, link = previous cell
    //  reverse field: cost = seconds from each cell to the origin, link = next cell toward it
    struct Field {
        std::vector<float> cost;
        std::vector<int> link;
        int origin;
        bool reverse;
        Field() : origin(-1), reverse(false) {}
    };

    void build(const Harbor& harbor);

    int  cellAt(Vector2 p) const;                 // -1 if outside the world
    Vector2 cellCenter(int cell) const;
    bool isFree(int cell) const { return cell >= 0 && cell < (int)blocked.size() && !blocked[cell]; }
    int  nearestFreeCell(Vector2 p) const;
    float costAt(const Field& field, Vector2 p) const;   // INFINITY if unreachable

    void computeFrom(int startCell, Field& out) const;   // travel time FROM start to every cell
    void computeTo(int goalCell, Field& out) const;      // travel time from every cell TO the goal

    std::vector<Vector2> routeFromField(const Field& forward, Vector2 start, Vector2 target) const;
    std::vector<Vector2> routeToGoal(const Field& reverse, Vector2 start, Vector2 goal) const;

    bool lineOfSight(Vector2 a, Vector2 b, float clearance) const;

    int cols, rows;
    std::vector<unsigned char> blocked;
    std::vector<float> shoreFactor;     // extra cost next to land so routes keep a margin
    std::vector<Vector2> flow;          // current at each cell center

private:
    float edgeTime(int from, int to) const;
    void run(int origin, bool reverse, Field& out) const;
    std::vector<Vector2> smooth(const std::vector<Vector2>& points) const;
    const Harbor* harbor;
};
