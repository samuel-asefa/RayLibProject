# Code Guide: how Evolution Arena works

Read this before the video and the written quiz. It goes from the big picture down to the math, and ends with practice questions.

---

## 1. The big picture

```
game.cpp  main loop (60 times a second)
   |-- read view keys (pause, speed, TAB...). They never steer an agent.
   |-- world.step()   one fixed 1/60 s physics step (repeated 2x/4x/8x when sped up)
   |      |-- FORAGING: spawn food on a timer -> every agent update() (think) -> every agent move()
   |      '-- REPORT:   hybrid roll -> ranking -> elimination -> evolution -> reset
   '-- world.draw() + DrawHud()

Player  (base class: physics, steering, genes, drawing)
   |-- WandererAgent  (Partner 1)  has-a TractorBeam
   |-- SensingAgent   (Partner 2)  has-a RadarScanner
   '-- HybridAgent    (group)      has-a TractorBeam AND a RadarScanner
```

`World` keeps every agent in **one** `std::vector<Player*>`. Calling `agent->update(world)` runs the right brain for each agent type. That is **polymorphism**: `update` is `virtual` in `Player`, and each subclass `override`s it.

## 2. What we kept from Part 1 and what's new

**Kept (still in `Player`):**
- `applyForce(force)`: forces add into `acceleration`.
- `seek(target)`: Reynolds steering, `steer = desired - velocity`, limited by `maxForce`.
- `move()`: `velocity += acceleration`, cap the speed at `maxSpeed`, `position += velocity`, reset `acceleration`, face the heading. This is the Part 1 motion code.
- Food is still a `struct` (`Food.h`) and spawns on a **time-based** counter (`FOOD_SPAWN_INTERVAL`, measured in seconds, not frames).

**New:**

| New idea | Where |
|---|---|
| Inheritance + `virtual`/`override` + pure virtual (`= 0`) | `Player.h` |
| More Reynolds behaviors: arrive, wander, separation, containment | `Player.cpp` |
| Genes that can evolve, with limits | `Gene` in `Player.h` |
| Two agent brains, each with an evolutionary feature | `WandererAgent`, `SensingAgent` |
| Composition: the Hybrid *has* both features | `HybridAgent` |
| Rounds, ranking, natural selection, hybrid rolls, reproduction | `World.cpp` |
| Fixed time step | `game.cpp` |

## 3. Steering behaviors (Craig Reynolds / The Nature of Code)

Every behavior follows the same recipe:

```
desired  = where I want to go, scaled to maxSpeed
steering = desired - velocity
steering = limit(steering, maxForce)   // small force = gradual, curved turns
applyForce(steering * weight)
```

| Behavior | What "desired" is | Used for |
|---|---|---|
| **seek** | straight at the target, full speed | chasing a target |
| **arrive** | toward the target, but slower inside `slowRadius` | Sensors easing onto food instead of circling it |
| **wander** | seek a point on a circle 75 px ahead; that point slides a little randomly each step | natural searching when nothing is in range |
| **separate** | away from neighbours inside personal space, weighted by 1/distance | agents never overlap |
| **stayInsideArena** | back toward the inside when within 80 px of a wall | smooth turns away from walls (Part 2's old code teleported across the screen, which looks unnatural) |

Several behaviors can run in the same step. Their forces just add up, for example `seek(target, 0.9)` + `wander(0.35)` when a Wanderer eavesdrops.

**Wander in detail** (`Player::wander`):
1. `wanderAngle += random(-0.30, +0.30)`: the target slides around the circle.
2. `wanderAngle *= 0.985`: a gentle pull back to straight ahead, so it never spins in circles.
3. center = position + heading × 75; target = center + (cos, sin)(heading + wanderAngle) × 34.
4. `seek(target)`.

Press **TAB** in the game to see it: green = velocity, yellow = desired, red = steering force, white = wander circle and target.

## 4. Fixed time step

`game.cpp` adds the real frame time to an `accumulator` and calls `world.step()` once for every 1/60 s it has collected. So:
- physics behaves the same at any frame rate,
- the 2x/4x/8x speed keys just run more steps per frame,
- every timer (round, recharge, food spawning, radar sweep) is in **seconds** (`SIM_DT = 1/60`).

## 5. Genes and evolution

```cpp
struct Gene { name, unit, value, start, limit, displayScale, wholeNumber, level };
```

Each agent has a `std::vector<Gene>`. The brain reads its current values every step, for example `maxSpeed = gene(WG_SPEED)`.

### How much a gene improves: `evolveGene(index, fraction)`

```
value = value + (limit - value) * fraction
```

The gene closes a **fraction of the remaining gap** to its limit: gold 40%, silver 28%, bronze 18%.

Example: Sensor radar range 175 px, limit 380 px, gold → 175 + 0.40 × (380 − 175) = **257 px**. Gold again → 257 + 0.40 × 123 = **306 px**.

The gap shrinks every time, so upgrades get smaller and a gene can **never pass its limit**. Our old version multiplied stats by 2.0 every round, so speed and range exploded after a few rounds. The formula also works for genes where lower is better: Recharge goes 1.30 s → limit 0.45 s.

### Which gene improves: bottleneck evolution

During the round each agent records **why it missed food**. At the end it upgrades the gene that held it back the most. Each gene gets a "need" score, and the biggest unmaxed one wins (`Player::pickNeediestGene`).

**Wanderer** (`WandererAgent::chooseGeneToEvolve`)

| Gene | Need = | Meaning |
|---|---|---|
| Recharge | `blockedTime × 1.0` | food was inside the beam but the beam was still recharging |
| Beam Range | `emptyTime × 0.11` | long stretches with nothing in reach |
| Speed | `emptyTime × 0.06 + eavesdropTime × 0.12` | too slow to cover ground or reach overheard food |
| Tethers | `crowdedShots × 0.75` | fired while more food was in range than it could grab |

**Sensor** (`SensingAgent::chooseGeneToEvolve`)

| Gene | Need = | Meaning |
|---|---|---|
| Radar Range | `searchTime × 0.12` | knew of no food at all |
| Sweep Speed | `unseenTime × 0.08` | food sat inside the range but the sweep hadn't reached it yet |
| Speed | `lostTargets × 0.6 + chaseTime × 0.02` | rivals took the food it was chasing |
| Agility | `orbitTime × 1.5` | circled food because it couldn't turn tightly enough |

Click any agent to see its current bottleneck live in the inspector ("Bottleneck so far").

## 6. Agent 1: the Wanderer (Partner 1), `WandererAgent.cpp`

**Personality:** fast (201 px/s), blind, with a long-reach beam.

`update(world)` each step:
1. Sync `maxSpeed` from its gene.
2. `beam.update(...)`, the evolutionary feature (below).
3. Move: if it can hear a Sensor's ping, `seek` that food (+ a little wander); otherwise `wander()`.
4. `separate()` and `stayInsideArena()`.

**`TractorBeam::update`, step by step**
1. **Reel in:** each tether's `progress` goes up by `SIM_DT / 0.32 s`. The food moves along `lerp(start, agent, progress²)`. Squaring gives an ease-in: it accelerates toward the agent. At progress 1 → `eat()`.
2. **Recharge:** `cooldown -= SIM_DT`.
3. **Sense:** find the closest foods inside `Beam Range`, keeping up to `Tethers` of them in a small sorted array.
4. Nothing in range → count `emptyTime`. In range but recharging → count `blockedTime`.
5. **Fire:** mark each chosen food `captured` (nobody else can take it now), check whether a Sensor had `claimedBy` it (→ **STOLEN!**), start the tethers, set `cooldown = Recharge`.

**Visual cues:** a rotating dashed range ring (bright and pulsing when charged, dim while recharging), a recharge arc around the body that fills red → cyan, a wavy additive-blended beam, and the food glowing on the tether.

**Eavesdropping, `listenForRadarPings()` (relationship):** if the Wanderer is **inside a Sensor's radar range** and that Sensor has a locked target, it "hears the ping" and heads for that food. It skips the ping if another Wanderer is already closer to that food, so they don't all pile on. Cue: listening ripples + a dashed line to the target.

## 7. Agent 2: the Sensor (Partner 2), `SensingAgent.cpp`

**Personality:** slow (147 px/s), sees far, must touch food.

`update(world)` each step:
1. Sync `maxSpeed` and `maxForce` (Agility) from genes.
2. `radar.update(...)`, the evolutionary feature.
3. `radar.chooseTarget(...)`: `arrive()` at it, or `wander()` if there's nothing worth chasing.
4. Eat any food it touches (`distance ≤ AGENT_RADIUS + FOOD_RADIUS`).
5. `separate()` and `stayInsideArena()`.

**How the sweep detects food**

```
previousAngle = sweepAngle
sweepAngle   += sweepSpeed (deg/s) * DEG2RAD * SIM_DT

for each food in range that we don't already know:
    angleToFood = atan2(food.y - me.y, food.x - me.x)
    sinceBeam   = WrapAngle(angleToFood - previousAngle)   // 0..2PI
    if sinceBeam <= angle swept this step  ->  DETECTED (ping + remember it)
    else                                    ->  in range but unseen (unseenTime)
```

`WrapAngle` keeps angles between 0 and 2π, so detection works when the beam crosses 360° → 0°. Food right next to the agent is always detected.

**Memory:** detected food becomes a `Contact`. It is forgotten when eaten, captured by a beam, or after 8 s.

**Smart target choice (relationship), `chooseTarget()`:** for every remembered food it estimates a race:

```
myTime    = (my distance - my reach) / my speed
rivalTime = same for every other agent (best one)
            (a blind Wanderer only counts if the food is already inside its beam)
if rivalTime < myTime * 0.6  ->  contested: skip it (red X)
else score = myTime  (x0.8 if it's the current target, so it doesn't flip-flop)
```

The best food is **claimed** (`food.claimedBy = my id`). That claim is exactly what a Wanderer overhears and steals.

**Visual cues:** radar disc and rings, a glowing wedge trailing the beam, ping rings on detection, corner brackets on remembered food (fading with age), a spinning reticle + dashed line on the target, and a red X on contested food.

## 8. The Hybrid (group), `HybridAgent.cpp`

- **Composition vs inheritance:** a Hybrid **is a** `Player` (inheritance) and **has a** `TractorBeam` and a `RadarScanner` (composition). Both partners' code runs inside it unchanged.
- **Crossover** (`crossover(w, s)`): speed = average of both parents (± a little mutation); beam genes from the Wanderer parent, radar genes from the Sensor parent, each at 75% strength. It eats only with its beam.
- **Picture:** `MakeHybridTexture()` in `game.cpp` scales both pictures to the same height and joins Agent1's left half to Agent2's right half with a violet seam. If you add `resources/Agent3Pic.png`, that is used instead.

## 9. The World (group), `World.cpp`

**Food:** 36 at the start of each round, then one every 0.4 s up to 60 on the map. 45% of new food grows inside one of 3 **food patches** that move each round. Patches reward radar range and multi-tether shots.

**One step while foraging:** every agent `update()`s (thinks) first, then every agent `move()`s. This is fair: nobody moves before the others decide.

**The report: a 10-second timeline** (times in `Config.h`)

| Time | Step | Code |
|---|---|---|
| 0.0 s | **Time's up.** Ranking snapshot, species comparison, plan hybrids and eliminations | `beginReport` |
| 1.0 s | **Hybridization check:** DNA strands link every Wanderer + Sensor pair within 150 px | `planHybrids` |
| 2.2 s | Roll < 0.50 → a Hybrid is born at the pair's midpoint | `birthHybrids` |
| 3.2 s | **Ranking:** gold/silver/bronze medals pop in, "LAST" marker | overlays |
| 4.4 s | **Natural selection:** agents dissolve into red sparks | `applyEliminations` |
| 6.0 s | **Evolution** + reproduction | `applyEvolution` |
| 10 s | **Reset:** delete eliminated agents (`delete`), new food and patches, agents warp to new spots, scores cleared | `startRound` |

**Rules, word for word:**
- **Ranking:** most food this round; ties go to more lifetime food, then the older agent.
- **Elimination:** last place is always removed; a second agent is removed if it also starved (fewer than 3 food). The last surviving member of a species is never removed.
- **Evolution:** top 3 evolve their bottleneck gene by 40% / 28% / 18% of the gap.
- **Reproduction:** if a pure species has fewer than 2 members, its best member has a child (endangered species). Then the best survivors have children until there are 8 agents. Children copy the parent's genes ± 6%.
- **Species winner:** best **food per agent**. Totals wouldn't be fair when one species has more members.

## 10. Every relationship between the agents

1. **Competition** for the same food (a food can only be eaten once).
2. **Eavesdropping:** Wanderers hear Sensor pings and follow them.
3. **Stealing:** a beam can grab food a Sensor has claimed (STOLEN!).
4. **Race prediction:** Sensors skip food a rival will clearly reach first.
5. **Separation:** everyone keeps personal space.
6. **Hybridization:** proximity at the buzzer can fuse the two species.
7. **Species-level selection:** the better species reproduces more, but an endangered species is protected so the comparison continues.

## 11. C++ concepts you should be able to point at

| Concept | Example |
|---|---|
| class + header/source split | `Player.h` / `Player.cpp` |
| struct | `Food`, `Gene`, `Particle` |
| inheritance | `class WandererAgent : public Player` |
| virtual / override | `void update(World& world) override;` |
| pure virtual / abstract class | `virtual void update(World& world) = 0;` (you can't make a plain `Player`) |
| polymorphism | `std::vector<Player*> agents;` → `agents[i]->update(*this)` |
| composition | `HybridAgent` has `TractorBeam beam; RadarScanner radar;` |
| pointers, `new` / `delete` | `createAgent()` uses `new`; `deleteEliminated()` uses `delete` |
| references | `update(World& world)` changes the real world, not a copy |
| const methods | `int getFoodThisRound() const` can't change the object |
| enum | `Species`, `WandererGene`, `Phase` |
| forward declaration | `class World;` in `Player.h` avoids a circular include |
| `#pragma once` | stops a header from being included twice |
| namespace | `ui::text(...)`, `Sfx::play(...)` |
| static helper functions | `static bool RanksAbove(...)` is only visible in its own .cpp |

## 12. Practice quiz questions

1. **What is the steering formula?** `steering = desired − velocity`, limited to `maxForce`, then applied as a force.
2. **Why limit the steering force?** So the velocity changes a little each step and the agent turns in a smooth curve instead of snapping.
3. **What does `arrive` do differently from `seek`?** Inside the slow radius the desired speed shrinks with distance, so the agent eases in instead of overshooting.
4. **How does wander stay smooth?** The target only slides a small random amount around a circle in front of the agent each step.
5. **Why does `update` need to be `virtual`?** So `agents[i]->update()` on a `Player*` calls the Wanderer or Sensor version at runtime.
6. **What does `= 0` mean?** Pure virtual. `Player` is abstract and every agent type must write its own `update`.
7. **Difference between inheritance and composition here?** A Hybrid *is a* Player (inheritance) and *has a* TractorBeam and RadarScanner (composition).
8. **Why can't a gene go past its limit?** Each upgrade adds a fraction of the remaining gap `(limit − value)`, which gets smaller every time.
9. **Radar range 175, limit 380, silver (28%). New value?** 175 + 0.28 × 205 = **232.4 px**.
10. **How does the Wanderer pick which gene to evolve?** It compares need scores from what went wrong (blocked by recharge, empty range, crowded shots) and picks the highest one that isn't maxed.
11. **How does the radar know the beam passed a food?** It checks whether the angle to the food lies between the beam's old and new angle this step, using `WrapAngle` to handle 360° → 0°.
12. **When is food "contested"?** When the fastest rival's estimated time to reach it is less than 60% of the Sensor's own time.
13. **What makes a steal?** The beam captures a food whose `claimedBy` belongs to a Sensor.
14. **What are the two elimination rules and the protection rule?** Last place is out; a second agent is out if it ate fewer than 3; the last of a species is never removed.
15. **What has to be true for a hybrid?** A Wanderer and a Sensor within 150 px when time runs out, a random roll below 0.50, and room in the population.
16. **Why compare species by food per agent?** Populations differ, so totals would favor the bigger species.
17. **Why use `new` and `delete`?** Agents are created and removed during the simulation, so they live on the heap. `delete` frees the memory of eliminated agents.
18. **Why is the time step fixed?** So physics and timers behave the same on every computer and at every speed setting.
19. **Why think first, then move?** So no agent reacts to another agent's new position before everyone has decided. That keeps it fair.
20. **What does `const` after a method mean?** The method promises not to change the object, for example the getters and `draw`.
