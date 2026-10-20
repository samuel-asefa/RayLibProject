#pragma once
// =============================================================================
//  HybridAgent.h  (GROUP FILE)
//
//  THE HYBRID: born when a Wanderer and a Sensor are close together when the
//  round timer runs out (and the 50% chance succeeds).
//  It literally combines both partners' code:
//    * it owns a RadarScanner (Partner 2) to find food, and
//    * it owns a TractorBeam  (Partner 1) to grab it from a distance.
//  Its genes are a crossover of both parents: speed is the parents' average,
//  beam genes come from the Wanderer parent, radar genes from the Sensor
//  parent. Each inherited ability is 75% as strong (a "jack of all trades"),
//  and it can only eat with its beam (no touch-eating like a Sensor).
//  Its picture is spliced from both partners' pictures in game.cpp (left half
//  Agent1Pic + right half Agent2Pic), or resources/Agent3Pic.png if you add one.
// =============================================================================
#include "Player.h"
#include "WandererAgent.h"
#include "SensingAgent.h"

enum HybridGene { HG_SPEED = 0, HG_BEAM_RANGE, HG_RECHARGE, HG_RADAR_RANGE, HG_SWEEP_SPEED, HG_COUNT };

class HybridAgent : public Player {
public:
    HybridAgent(Vector2 position, Texture2D texture);

    // Genetic crossover: build this hybrid's genes from one parent of each species
    void crossover(const Player& wandererParent, const Player& sensorParent);

    void  update(World& world) override;
    int   chooseGeneToEvolve() const override;
    void  beginRound() override;
    void  endRound(World& world) override;
    int   lockedFoodIndex() const override { return eliminated ? -1 : radar.target(); }
    float radarRange() const override { return gene(HG_RADAR_RANGE); }
    float grabReach() const override { return gene(HG_BEAM_RANGE); }
    void  drawAbility(const World& world) const override;

private:
    TractorBeam beam;          // from the Wanderer (Partner 1)
    RadarScanner radar;        // from the Sensor (Partner 2)
    float chaseTime;
};
