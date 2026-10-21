# How TIDELINE works (in plain language)

This guide follows the rubric's order: first each agent's feature and how it evolves, then the world rules (reset, selection, evolution, hybrids, relationships). Section 7 has likely questions and answers.

## 1. The simulation step (shared by everything)
Everything happens in fixed steps of 1/60 s (`Simulation::step`):

1. Capsules due on the seeded schedule surface (trial: 10 at the start, then one every 5 s, 28 total; Season: 14, then one every 3 s, 36 total). Each is labelled C1, C2... in spawn order. The schedule spreads them **evenly over all the open water** (see below).
2. Every agent **senses** and then **decides**. A stunned agent skips its decision.
3. Every agent **moves**: boats with boat physics, the Striker with flight physics. Boats are pushed out of land and out of each other.
4. Missiles fly and explode.
5. Contact between boats turns into collision penalties, once per contact episode.
6. Pickups and deliveries are checked in a fixed priority order, so a capsule can never be awarded twice.

**Even capsule spawning (`Simulation::generateSchedule`):**
- The water is split into an 8 × 5 grid. Each cell's fair share of capsules is proportional to how much usable water it holds.
- Each new capsule goes to a random cell, weighted by how far that cell is *below* its fair share, and lands on a random valid spot inside it.
- The result is that every part of the harbor, left, middle and right, gets capsules in proportion to its water.
- Capsules never spawn on land, inside the station basin, within 80 units of the harbor entrance (the lane every boat uses to get home), or in strong current near the map edge.

Speed 2x/4x runs 2 or 4 of these steps per frame, so the results are identical. Every random choice comes from a seeded generator (`Rng.h`), so a seed replays exactly.

## 2. STRIKER (Partner 1): the X-wing

**Movement (Reynolds steering, `StrikerCraft::decide` / `integrate`)**
- Each step it adds up steering forces: `steer = desired velocity − current velocity`, limited to a maximum force. Force changes velocity, velocity (capped at 48 units/s) changes position, and the nose eases toward the direction of travel.
- It has three behaviours: **wander**, **seek** (a capsule, or the helipad) and **memory** (fly back to where it last found a capsule, for 8 s).
- The behaviours are *blended*. Each has a weight that eases toward 1 for the chosen behaviour and toward 0 for the others. So when a capsule appears it curves smoothly into the chase rather than snapping onto it.
- **Wander:** a point slides randomly around a small circle in front of the nose, and the craft seeks that point. It roams the whole harbor. Only when it strays over the coast or near the map edge is the point nudged back toward the middle of the water.

**Finding food:** every capsule inside its **Detect Range** is visible at once (it's an aircraft with a wide view). It seeks the nearest one and collects it by hovering over it (same radius, speed and 0.6 s hold as the boats). It holds 2 capsules, then flies them to the helipad.

**The evolutionary feature: homing missiles (`Missiles.cpp`)**
1. **Reload:** after each shot the launcher reloads for **Reload Time** seconds. The ring around the X-wing fills up as it reloads.
2. **Target choice:** among the capsules in sight, roughly ahead of the nose and not too close, it counts how many other capsules lie inside the **Blast Radius** of each. The best cluster wins.
3. **Fire:** it only fires at a cluster of 2 or more, unless it has been loaded and idle for 1.5 s. The launch is slightly inaccurate.
4. **Flight:** the missile flies at 230 units/s and turns toward its target at a limited rate (4 rad/s), with a smoke trail and lock-on brackets closing around the target.
5. **Explosion:** when it reaches the target, runs out of fuel (2.6 s), or passes a boat, it explodes in a fireball and shockwave ring. Every capsule inside the blast is collected for the owner, closest first, up to the free hold space. **A boat caught by the missile is stunned for 2 s.**

**Genes:**
- Detect Range: 50 → 105 m.
- Reload Time: 10 → 4 s.
- Blast Radius: 14 → 28 m.

## 3. NAVIGATOR (Partner 2): the planning boat

**Boat physics (shared by Navigator and Hybrid, `RescueBoat::integrate`)**
- **Throttle:** sets a target speed, and speed moves toward it at a limited rate.
- **Rudder:** turns the heading.
  - The rudder itself swings at a limited rate (`RUDDER_RATE`), so a new decision becomes a curve, not a snap.
  - Turning is faster at speed, so boats carve arcs.
- **Ground velocity** = heading × speed **+ the current**.

**Autopilot (`RescueBoat::driveToward`):** Reynolds seek/arrive adapted to a boat.
- It subtracts the current from the wanted ground velocity, so the bow points slightly into the current ("crabbing").
- `rudder = heading error × gain − turn rate × damping`. The damping term stops the bow swinging past its new heading.
- It slows down for tight turns, and "arrive" slows it near a capsule.
- **Whiskers:** five rays look ahead. If one hits land, the boat turns toward the side with more room. A boat close ahead triggers the **rule of the road**: slow down and turn to starboard.

**Finding food: the sonar.** Every **Ping Interval** a wave grows outward at 420 units/s up to the **Sonar Range**. A capsule is detected the moment the wave passes it, and is remembered until someone collects it.

**The evolutionary feature: the chart planner**
- **The chart (`NavGrid`):**
  - The harbor is split into 16×16-unit cells.
  - Cells within 18 units of land are blocked, which "inflates" the land by the boat's size.
  - The cost of a move is *time*: distance divided by ground speed, where ground speed counts the current along the move.
- **Two Dijkstra fields:**
  - "How long to reach every cell from here".
  - "How long from every cell back to my berth", computed backwards so the return trip respects the current.
  - Dijkstra is used (rather than A\*) because one run gives the time to *every* capsule at once.
- **Choice:**
  - Each known capsule is scored by **out + 0.6 s pickup + home**, and the smallest wins.
  - The current target gets a 15% bonus so the boat doesn't flip-flop.
  - The inspector shows the arithmetic.
- **Race prediction:** if a rival is already heading for a capsule and will get there in less than 60% of the Navigator's time, the Navigator leaves it to them ("S1 will get there first") instead of wasting the trip. This is the race prediction from your original Sensing agent.
- **Smooth route following:**
  - The route is smoothed by string-pulling.
  - The boat steers at a **carrot**: a point that slides along the route 55–90 units ahead of it. If an island blocks the straight line to the carrot, the carrot is pulled closer. Corners become curves instead of sharp waypoint turns.
- **When it re-plans:**
  - Every **Replan Interval** it re-checks *which* capsule is best. If the answer is unchanged, it keeps the route it is on.
  - The route is rebuilt only when the target changes or disappears, when it is pushed more than 70 units off course, or after it gets stuck.
- **Wander (nothing on sonar):**
  - Reynolds wander: a point drifts around a circle ahead of the bow, and the boat steers at it.
  - The point is kept within ±70° of the bow, so it never loops.
  - It is blended 65/35 with a gentle drift toward the search sector its sonar hasn't covered for the longest (anywhere in the harbor, left side included), and softly pushed away from the map edges and the station basin.
  - It never stops moving.

**Genes:**
- Sonar Range: 85 → 140 m.
- Ping Interval: 1.6 → 0.5 s.
- Replan Interval: 2.0 → 0.5 s.

## 4. HYBRID (born during the Season)
A child of a Striker and a Navigator. It combines both agents:

| From the Navigator | From the Striker |
|---|---|
| boat hull, sonar, chart planner, route following, delivery at its berth | the **missile launcher** (fires at clusters whenever it is empty-handed; its missiles explode on land) |
| | target choice: **the densest capsule cluster** |

**Crossover genes:**
- **Sight:** the average of the Striker's Detect Range and the Navigator's Sonar Range.
- **Reload:** the Striker's Reload Time × 1.2.
- **Blast:** the Striker's Blast Radius × 0.8.
- Each is kept within the Hybrid's limits: Sonar 85–140 m, Reload 12 → 5 s, Blast 11–25 m.

It is drawn as a violet hull with a small X-wing on deck and a ring.

## 5. The Training Season: evolution between generations (`Season::concludeRound`)
A fleet of 3 Strikers and 3 Navigators plays a 70 s round. When the horn sounds, the report plays on the map:

1. **Ranking:** by score, tie-break average delivery cycle. Gold, silver and bronze medals are shown.
2. **Hybridization:**
   - Every Striker–Navigator pair within **240 units (60 m)** of each other at the horn is listed, closest first.
   - Up to 2 pairs roll once each (an agent can only be in one pair).
   - A roll below **0.6** creates a Hybrid, as long as the fleet has fewer than 2 Hybrids.
   - A DNA beam joins the parents, and the child appears.
3. **Natural selection:**
   - Last place retires, and the next-worst also retires if it delivered nothing (so 1 or 2 agents leave).
   - The last Striker and the last Navigator are never retired, so neither species dies out.
   - On screen: a red X and debris.
4. **Evolution:**
   - The top 3 agents that delivered something each evolve **one gene: the one that held them back most** that round.
   - The gene moves 40% (gold), 28% (silver) or 18% (bronze) of the remaining gap to its limit: `value += (limit − value) × fraction`. Upgrades shrink as a gene nears its limit, and it can never pass it.
   - On screen: green spiral rings and a "+GENE old → new" tag.

   How each agent decides which gene held it back:
   - **Striker:**
     - long time with nothing in range → Detect Range
     - fired missiles → Reload Time
     - explosions that caught nothing → Blast Radius
   - **Navigator:**
     - long time with no known capsule → Sonar Range
     - capsules sat in range before a ping found them → Ping Interval
     - routes went stale or it got stuck → Replan Interval
   - **Hybrid:**
     - long time searching → Sonar Range
     - fired missiles → Reload Time
     - empty blasts → Blast Radius
5. **New generation:**
   - A species with fewer than 2 agents gets a child from its best agent.
   - Then the best survivors reproduce until the fleet has at least 5 agents (8 at most).
   - Children copy their parent's genes ±6%.
6. **Reset (`Season::startRound`):** a fresh harbor, a new capsule schedule, and every agent back at its berth with its evolved genes.

Measured over 75 generations: 81 hybrid rolls, 30 Hybrids born, 225 gene upgrades, 75 retirements.

## 6. How the agents relate to each other
- **Competition:** they race for the same capsules. When one collects a capsule, everyone else is told immediately and chooses again.
- **Missiles stun boats:** a Striker (or Hybrid) missile that hits a boat freezes it for 2 s. A cluster shot can also collect the capsule a Navigator was about to pick up.
- **Race prediction:** the Navigator leaves a capsule to a rival that will clearly win the race.
- **Rule of the road:** boats close ahead slow down and turn to starboard. Contact costs both boats 20 points.
- **Season:** being close at the horn creates Hybrids, and rank decides who evolves, survives and reproduces.

## 7. Questions you may be asked
- **Why Dijkstra and not A\*?** One Dijkstra run gives the travel time to every cell, so all capsules are compared at once. A\* would have to run once per capsule.
- **Are the costs valid for Dijkstra?** Yes. Every step costs distance divided by ground speed, and ground speed never drops below 30% of cruise, so every cost is positive.
- **Why "inflate" obstacles?** The grid treats the boat as a point. Blocking every cell within the boat's clearance keeps the whole hull off land.
- **Why doesn't the Navigator jerk when it replans?** A periodic replan only re-checks the target. The route is kept unless the target changes or the boat is pushed off course. Steering follows a sliding carrot point, and the rudder moves at a limited rate with damping.
- **How can a capsule never be awarded twice?** Pickups and blasts are resolved one at a time, in a fixed order, inside the same step. The first one changes the capsule to CARRIED, and every later check sees it's gone.
- **Is it fair?** Both agents follow the same pickup, delivery and scoring rules on the same capsule schedule. The benchmark swaps berths and tie priority. Yes. The rules and the capsule schedule are identical, and the benchmark swaps berths and tie priority. Only the Striker's flight speed and starting detect range were tuned, so that head-to-head comes out roughly even (26–34 of 60 wins on every map, over 30 seeds).
- **Does 2x/4x change the result?** No. It runs the same fixed steps; the self-test checks this.
- **Where is "the food"?** Rescue capsules: a `struct` (`Capsule.h`) with the states SCHEDULED, AVAILABLE, CARRIED, DELIVERED.
