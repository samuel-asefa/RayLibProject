#pragma once
// =============================================================================
//  WandererAgent.h  (PARTNER 1)
//
//  AGENT TYPE 1: THE WANDERER (fast, blind, long reach)
//  * It cannot see food. It wanders the map using Reynolds wander steering.
//  * Evolutionary feature: a TRACTOR BEAM. When charged, the beam locks onto
//    the nearest food inside its range and reels it in along an animated
//    beam. Then it has to recharge before it can fire again.
//  * Evolvable genes: Speed, Beam Range, Recharge time, and Tethers (how many
//    foods one shot can grab at once, 1 -> 3).
//  * Relationship: it can "eavesdrop" on a Sensor's radar ping when it is
//    inside that Sensor's radar range, then chase the Sensor's locked food and
//    steal it with its beam.
// =============================================================================
#include "Player.h"

// Gene slots for the Wanderer (index into the genes vector)
enum WandererGene { WG_SPEED = 0, WG_BEAM_RANGE, WG_RECHARGE, WG_TETHERS, WG_COUNT };

// The tractor beam is its own class so the Hybrid can reuse it.
class TractorBeam {
public:
    struct Tether {
        int foodIndex;     // which food is on this tether
        Vector2 from;      // where the food was when the beam caught it
        float progress;    // 0 = just caught, 1 = arrived (eaten)
    };

    TractorBeam();
    void update(Player& owner, World& world, float range, float recharge, int maxTethers);
    void cancel(World& world);      // round over: let go of any food on a tether
    void resetStats();
    void draw(const Player& owner, const World& world, float range, float recharge, Color color, float time) const;

    bool  isCharged() const { return cooldown <= 0.0f; }
    bool  isReeling() const { return !tethers.empty(); }
    float charge(float recharge) const;   // 0 = just fired, 1 = ready

    // Bottleneck stats for this round (they decide which gene evolves)
    float blockedTime;    // food was in range but the beam was still recharging
    float emptyTime;      // nothing at all in range
    int   crowdedShots;   // fired while more food was in range than it had tethers
    int   steals;         // food grabbed that a Sensor had locked

private:
    float cooldown;
    std::vector<Tether> tethers;
};

class WandererAgent : public Player {
public:
    WandererAgent(Vector2 position, Texture2D texture);

    void  update(World& world) override;
    int   chooseGeneToEvolve() const override;
    void  beginRound() override;
    void  endRound(World& world) override;
    float grabReach() const override { return gene(WG_BEAM_RANGE); }
    void  drawAbility(const World& world) const override;

    const TractorBeam& getBeam() const { return beam; }
    int getListeningTo() const { return listeningTo; }

private:
    bool listenForRadarPings(const World& world);   // the eavesdropping relationship

    TractorBeam beam;
    int listeningTo;          // id of the Sensor/Hybrid we are eavesdropping on (-1 = none)
    Vector2 listenTarget;     // the food that Sensor has locked
    float eavesdropTime;      // seconds spent eavesdropping this round
};
