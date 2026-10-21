#pragma once
// =============================================================================
//  Harbor.h  -  the shared world: land, breakwaters, the rescue station, its
//  berths, current zones and where capsules may surface.
//
//  Everything solid is built from three simple shapes (circles, thick line
//  segments and boxes). The SAME shapes are used for drawing and for
//  collisions, so what you see is exactly what a boat can hit.
// =============================================================================
#include "Config.h"
#include <vector>

enum LandKind { LAND_SAND = 0, LAND_ROCK = 1, LAND_GRASS = 2, LAND_CONCRETE = 3 };

struct CircleShape  { Vector2 center; float radius; int group; LandKind kind; };
struct SegmentShape { Vector2 a; Vector2 b; float halfWidth; };     // breakwater / mole
struct BoxShape     { Rectangle rect; LandKind kind; };

struct CurrentZone {
    Rectangle area;      // full-strength area (edges fade out over CURRENT_FEATHER)
    Vector2 flow;        // water velocity in units per second
    const char* label;
};

struct Berth {
    Vector2 parking;     // where a boat starts, facing out of the station
    Vector2 dropPoint;   // where a boat delivers capsules
    int number;          // painted on the quay (1..8)
};

struct SpawnRegion { Rectangle area; float weight; };

const float CURRENT_FEATHER = 60.0f;
const int   BERTH_COUNT = 8;

class Harbor {
public:
    void build(Preset preset);

    // Distance from p to the nearest solid thing (land, breakwater, world edge).
    // Positive = open water, negative = inside something solid.
    float distance(Vector2 p) const;
    Vector2 normal(Vector2 p) const;              // points away from the nearest solid
    Vector2 currentAt(Vector2 p) const;           // water flow at p (units/s)
    float raycast(Vector2 from, Vector2 dir, float maxLength, float radius) const;  // distance to first hit (or maxLength)
    bool isValidCapsuleSpot(Vector2 p, const char** reason) const;
    bool insideStation(Vector2 p) const;

    Preset preset;
    std::vector<CircleShape> circles;
    std::vector<SegmentShape> segments;
    std::vector<BoxShape> boxes;
    std::vector<CurrentZone> currents;
    std::vector<SpawnRegion> spawnRegions;
    Berth berths[BERTH_COUNT];
    Rectangle stationBasin;     // the sheltered water in front of the quay
    Rectangle quay;             // the concrete station platform
    Vector2 lighthouse;         // decoration on the north breakwater tip
};
