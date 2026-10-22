# TIDELINE: Autonomous Harbor Rescue

Two very different autonomous agents, one written by each partner, share one harbor. Each finds floating training capsules (the "food"), collects them, and brings them back to the rescue station. They follow the same pickup, delivery and scoring rules, but find and collect capsules in completely different ways:

| | **STRIKER** (Raghuram) | **NAVIGATOR** (Sammy) |
|---|---|---|
| What it is | an X-wing that **flies** over islands, boats and currents | a rescue **boat** that has to sail around islands and through currents |
| Finds capsules | sees everything inside its **Detect Range** at once | animated **sonar pings**: a capsule is found when the expanding wave passes it |
| Collects | hovers over the nearest capsule, **or fires a homing missile** at the densest cluster: the blast collects every capsule it catches (hold: 2) | sails to the capsule with the lowest **time out + time home**, planned with Dijkstra on a chart that knows the islands and currents (hold: 1) |
| Nothing in range | blended Reynolds wander over the whole harbor, or flies back to where it last found a capsule | Reynolds wander over the whole harbor, gently drifting toward the part its sonar hasn't scanned for longest |
| Delivers to | the helipad | its own berth |
| Look | X-wing sprite, orange tag, dashed intention line, missile lock brackets and reload ring | teal hull, dotted planned route, sonar rings |

During the **Training Season**, the two types compete, get ranked, retire, evolve, and can produce **HYBRIDS**: a violet boat that plans routes like a Navigator and carries a Striker's missile launcher.

Built in native C++14 with raylib. The harbor, boats and effects are drawn with raylib shapes. The only assets are one font and the partner's X-wing image (`resources/xwing.png`). If the image is missing, a drawn X-wing is used instead.

![Active round](docs/screenshots/active_round.jpg)

---

## 1. Build and run

### School PC (Visual Studio 2022)
1. Open your project folder: `raylib-game-template-main/projects/VS2022/raylib_game/`.
2. Copy everything inside this repo's `raylib_game/` into it, replacing files when asked: all `.h` / `.cpp` files, `raylib_game.vcxproj`, and `resources/` (`anonymous_pro_bold.ttf` and `xwing.png`).
3. Delete the old Part 2 files that are no longer used: `Player.*`, `Agent.*`, `WandererAgent.*`, `SensingAgent.*`, `HybridAgent.*`, `World.*`, `Hud.*`, `Effects.*`, `Food.h`, `Agent1Pic.png`, `Agent2Pic.png`. The new `.vcxproj` doesn't list them.
4. Open `raylib-game-template.sln`, right-click **raylib_game** > **Set as Startup Project**, then press **F5**.
5. Our names are set in `Config.h` (`PARTNER1_NAME` = Raghuram, `PARTNER2_NAME` = Sammy).

The code is plain C++14 (Visual Studio's default), so no project settings need to change. The program finds `resources/` next to the `.exe`, in the working folder, or in their parent folders. If the font is missing it uses raylib's default font. If there's no audio device it runs silently.

### Mac / command line (how it was tested)
```bash
RAYLIB_SRC=/path/to/raylib/src tools/build_mac.sh
```
```bash
raylib_game/tideline
```

On recent macOS, the audio engine inside this raylib version can't find CoreAudio and plays to a silent device. `build_mac.sh` fixes this by rebuilding raylib's `raudio.c` with `MA_NO_RUNTIME_LINKING`. Windows isn't affected.

### Command-line modes (no window)
```bash
raylib_game/tideline --selftest
```
```bash
raylib_game/tideline --benchmark 12 benchmark_results.csv
```
On Windows, run `raylib_game.exe --selftest` from a terminal, or add the arguments under Project Properties > Debugging > Command Arguments.

## 2. Controls

The agents are fully autonomous. These keys only control the view and the round.

| Key | Action |
|---|---|
| `Enter` / **Start Trial** | start a Striker vs Navigator trial (title screen) |
| `S` / **Evolution** | start the Training Season (title screen, or the results screen after a trial) |
| `B` / **Benchmark** | run the benchmark (title screen) |
| `Left` / `Right` | choose the scenario (title screen) |
| `Space` | pause / resume (also skips the start countdown) |
| `1` `2` `3` | 1x / 2x / 4x speed (the same fixed 1/60 s steps, just more per frame) |
| `R` | restart the same seed |
| `N` | new random seed |
| `Tab` | next scenario |
| click an agent or its card | select it. The inspector shows its target, speed, cargo, genes and **why** it made its choice |
| `I` | collapse / expand the inspector |
| `D` | debug overlay: routes, whiskers, hull circles, inflated nav grid, sonar range, current vectors, states |
| `E` | edit mode (**only while paused**): left-click water to add a capsule, right-click to remove one. The round is labelled **CUSTOM**. |
| `H` | help panel |
| `M` | mute |
| `Esc` | close a panel, leave edit mode, or go back to the title |

## 3. Rules and scoring (the same in the code, the HUD, the results and the CSV)

- **Round:** 90 s for a trial. Ten capsules float at the start, and another surfaces every 5 s from a seeded schedule (28 total). Season rounds are 70 s and denser (14 at the start, one every 3 s, 36 total), because up to 8 agents share them. Each capsule is labelled **C1, C2, C3...** in the order it spawns.
- **Even spawning:** the open water is split into an 8 × 5 grid. Each cell's fair share of capsules is proportional to how much usable water it has, and each new capsule goes to a random cell that is below its share. So the left, middle and right of the harbor each get capsules in proportion to their water (every strip is within about 1% of its water share). Capsules never spawn on land, inside the station basin, within 80 units of the harbor entrance (the lane every boat uses to get home), or in strong current near the map edge.
- **Pickup:** within 5 m (20 units) of the capsule, slower than 13 kn, held for 0.6 s; a ring fills while it holds. A Striker missile blast also collects capsules (see 4.1).
- **Delivery:** the same rule at the agent's home: the Navigator's berth, or the Striker's helipad (7.5 m radius, 0.8 s). A Striker unloads its whole hold at once.
- **One capsule, one award:** pickups are checked in a fixed priority order every step, so a capsule is never awarded twice. When any agent collects a capsule, every other agent is told immediately and chooses again.
- **Score = 100 x deliveries - 20 x collisions.** A collision is counted once per contact episode (contact must clear for 0.6 s before a new one counts). The Striker flies, so it never collides.
- **Tie-break:** the lower average delivery-cycle time. An agent with no deliveries shows **N/A**.

## 4. The two agents

### 4.1 STRIKER (Raghuram): X-wing with homing missiles (`StrikerCraft.cpp`, `Missiles.cpp`)
- **Flight:** Reynolds steering forces. Force changes velocity (capped at 48 units/s, tuned so head-to-head is roughly even), and velocity changes position. The nose eases toward the direction of travel. Islands, boats and currents don't affect it.
- **Blended behaviours:** the weights for wander, seek and return-to-memory ease toward the chosen mode, so it glides from one behaviour into the next instead of switching suddenly.
- **Sight:** every capsule inside its **Detect Range** is visible at once (no ping).
- **Main feature: homing missiles.**
  - When loaded, it picks the capsule with the most other capsules inside its **Blast Radius** that is roughly ahead of its nose.
  - It fires only at a cluster of 2 or more, unless it has been loaded and idle for 1.5 s.
  - The missile homes in with a smoke trail. The explosion collects every capsule it catches, up to the 2-capsule hold.
  - A missile that passes a boat explodes and **stuns** that boat for 2 s.
  - Then the launcher reloads (**Reload Time**). A reload ring around the X-wing shows its progress.
- **Memory:** after a pickup it remembers that spot for 8 s and flies back there if it sees nothing.
- **Genes:** Detect Range (50 → 105 m), Reload Time (10 → 4 s), Blast Radius (14 → 28 m).

### 4.2 NAVIGATOR (Sammy): route-planning boat (`NavigatorBoat.cpp`, `NavGrid.cpp`)
- **Sonar:** a ping every **Ping Interval** sends a ring outward to its **Sonar Range**. A capsule is found the moment the ring passes it.
- **Main feature: a chart planner.**
  - The harbor is a grid with the islands "inflated" by the boat's size.
  - One Dijkstra run gives the travel *time* from the boat to every cell, counting the currents.
  - A second, backwards run gives the time from every cell back home.
  - It picks the capsule with the smallest **time out + 0.6 s pickup + time home**. The inspector shows the numbers, for example "C2 is nearer in a straight line but slower".
- **Race prediction:** it skips a capsule a rival is already heading for and will clearly reach first. Your original Sensing agent had this rule.
- **Smooth sailing:**
  - It steers at a "carrot" point that slides along its route, so corners become curves.
  - The shared autopilot uses a rate-limited rudder with damping.
  - Every **Replan Interval** it re-checks *which* capsule is best, but it only rebuilds the route when the target changes, the target disappears, or it gets pushed off course.
- **Wander:** with nothing on sonar it uses Reynolds wander, with a gentle drift toward the stalest search sector anywhere in the harbor (left side included), and soft pushes away from the map edge and the station. It is never stationary.
- **Genes:** Sonar Range (85 → 140 m), Ping Interval (1.6 → 0.5 s), Replan Interval (2.0 → 0.5 s).

### 4.3 HYBRID (Season only)
A violet boat with a small X-wing on its deck. It plans and follows routes and pings sonar like its Navigator parent, aims for the densest capsule cluster (the Striker's rule), and **carries the Striker's missile launcher**, which fires whenever it is empty-handed.
- **Genes:** Sonar Range (85 → 140 m), Reload Time (12 → 5 s), Blast Radius (11 → 25 m).

## 5. Training Season: evolution, selection and hybrids (`Season.cpp`)

A fleet of **3 Strikers + 3 Navigators** plays 70 s rounds. When the horn sounds, a 9-second report plays out on the map in five stages:

| Stage | Rule | On screen |
|---|---|---|
| 1. **Ranking** | by score, tie-break average cycle | gold / silver / bronze medals over the agents |
| 2. **Hybridization** | every Striker + Navigator pair **within 60 m at the horn** rolls once (closest pairs first, at most 2 rolls). **60%** chance to produce a Hybrid, at most 2 Hybrids in the fleet | a DNA beam links the parents, and the Hybrid is born between them |
| 3. **Natural selection** | last place retires, plus one more if it delivered nothing. The last Striker and the last Navigator are always protected | red X and debris |
| 4. **Evolution** | the top 3 agents that delivered something each upgrade the gene that held them back most: gold closes 40% of the gap to that gene's limit, silver 28%, bronze 18% | green spiral rings and a "+GENE old → new" tag |
| 5. **New generation** | a type with fewer than 2 agents gets a child from its best one, then the best survivors refill the fleet to at least 5. Children copy their parent's genes ±6% | new agents appear, and the world resets |

**Which gene evolves** comes from what went wrong that round:

| Agent | Gene | Chosen when... |
|---|---|---|
| Striker | Detect Range | it spent a long time seeing nothing |
| | Reload Time | it fired missiles (it wanted to fire more) |
| | Blast Radius | explosions caught nothing |
| Navigator | Sonar Range | it spent a long time with no known capsule |
| | Ping Interval | capsules sat in range before a ping found them |
| | Replan Interval | routes went stale (pushed off route, target lost) or it got stuck |
| Hybrid | Sonar / Reload / Blast | the same rules as above |

**How a Hybrid's genes are mixed:**
- Sight = the average of the Striker's Detect Range and the Navigator's Sonar Range.
- Reload = the Striker's Reload Time × 1.2.
- Blast = the Striker's Blast Radius × 0.8.
- All three are kept within the Hybrid's limits, so better-evolved parents produce a better Hybrid.

**Measured over 75 generations** (15 seasons × 5 rounds, all three scenarios):
- 81 hybrid rolls and 30 Hybrids born.
- 225 gene upgrades and 75 retirements.
- Deliveries per agent per round: Striker 3.18, Hybrid 2.89, Navigator 2.27.

![Hybridization](docs/screenshots/season_hybrid.jpg)

## 6. Scenarios (same world, same rules)

| Preset | Navigation problem |
|---|---|
| **Open Water** | open sea with a light tidal drift: mostly target choice and traffic |
| **Island Channels** | a large central island, two channels and an east mole: the nearest capsule in a straight line is often not the quickest |
| **Crosscurrent** | a strong southbound river with a slack-water gap, plus a northbound band: routes must respect the flow |

## 7. Benchmark: measured results

30 seeds × 3 scenarios, 90 s rounds, produced by `tideline --benchmark 30` with the current code. All 540 rows are in [`docs/benchmark_results.csv`](docs/benchmark_results.csv).

- **Isolated:** each agent alone, from the same berth, with the same capsule schedule.
- **Head-to-head:** both share the capsules. Each seed runs twice with berths and tie priority swapped.

| Scenario | Agent | Isolated deliveries | Isolated score | Avg cycle | H2H wins | H2H score |
|---|---|---|---|---|---|---|
| Open Water | Striker | **5.03** | **503** | 17.1 s | 29 / 60 | 418 |
| | Navigator | 5.00 | 500 | 16.2 s | **31 / 60** | **433** |
| Island Channels | Striker | **5.67** | **567** | 14.7 s | **32 / 60** | **427** |
| | Navigator | 5.10 | 509 | 16.1 s | 28 / 60 | 425 |
| Crosscurrent | Striker | **5.33** | **533** | 15.6 s | 26 / 60 | 410 |
| | Navigator | 5.13 | 513 | 15.8 s | **34 / 60** | **452** |

What this shows:
- **Head-to-head is roughly even on every map** (26–34 of 60 wins each). The two agents win in different ways: the Striker with missiles that collect clusters, and the Navigator with time-planned routes and race prediction.
- **Balancing:** only two Striker starting numbers were tuned: flight speed (56 → 48 units/s) and stock Detect Range (55 → 50 m). Neither agent's behaviour changed. We swept speed, detect range, reload and blast radius, and checked the best settings over 30 seeds; 12 seeds turned out too noisy to judge balance.
- Alone, the Striker delivers slightly more, because it carries 2 at a time. Head-to-head the Navigator makes up for it by not chasing capsules the Striker will reach first.

## 8. Rubric checklist ("Evolutionary Autonomous Agents" rubric)

**Each agent (30 points each)**

| Rubric line | STRIKER (Raghuram) | NAVIGATOR (Sammy) |
|---|---|---|
| Substantial evolutionary feature used to find food, with animation (15) | **Homing missiles** that target the densest capsule cluster: smoke trail, rotating lock brackets, fireball, shockwave ring, reload ring. The blast collects the capsules it catches | **Sonar pings + chart planner**: animated ping rings, "found it" dots, the dotted planned route redrawn as it re-plans, race prediction against rivals |
| Evolves one feature (5) | Detect Range / Reload Time / Blast Radius; the one that held it back evolves (`StrikerCraft::chooseGeneToEvolve`) | Sonar Range / Ping Interval / Replan Interval (`RescueBoat::chooseGeneToEvolve`) |
| Clear visual cues for characteristics, changes and events (5) | X-wing sprite, detect circle, intention line, lock brackets, reload ring, cargo count on its name tag, pickup ring, stun ring on victims, "+100" bursts, gene level pips | hull colour, sonar rings, planned route, target ring, pickup/delivery rings, recovery ring, stun ring, gene level pips; inspector "WHY" text for both |
| Natural wander when nothing is in range, never stationary (5) | blended Reynolds wander plus return-to-memory | Reynolds wander with a drift toward unscanned water, smooth rudder, carrot steering |

**World (40 points)**

| Rubric line | Where |
|---|---|
| Set number of differentiated agents + food (5) | Trial: 1 Striker + 1 Navigator. Season: 3 + 3. Capsules on a seeded, time-based schedule (`Simulation::generateSchedule`) |
| World resets (5) / 1–2 removed by rules (5) / some evolve (5) | `Season::startRound` resets the harbor, capsules and positions. `Season::concludeRound` retires last place (+1 if it delivered nothing) and evolves the top 3 (40/28/18%) |
| Chance to hybridize when near each other at the timer (5) | Striker + Navigator within 60 m at the horn → 60% roll → **HYBRID**, which combines both agents: Navigator routing + sonar, Striker missiles + cluster targeting, crossover genes |
| Thoughtful relationship between agents (10) | they compete for the same capsules; **missiles stun boats** for 2 s; Navigator **race prediction** leaves capsules to a rival that will clearly win; instant re-choice when a rival takes a target; give-way rule of the road between boats; collisions cost both; a Striker cluster shot can steal a Navigator's target |
| Narrative in the video (5) | [`docs/VIDEO_SCRIPT.md`](docs/VIDEO_SCRIPT.md) |
| Bugs / quality | `--selftest` (section 9); the X-wing is the partner's transparent image with a drawn fallback; boats are drawn shapes |

## 9. What was tested (Mac, same raylib version as the school zip)

`tideline --selftest`, all passing:
- the same seed replays identically, even when stepped in uneven chunks (the way pause and 1x/2x/4x do)
- no capsule is ever awarded twice
- the score always equals 100 × deliveries − 20 × collisions, and the pickup, delivery and collision counts match their events
- agents never leave the world and never produce NaN
- every round has 4+ deliveries, and each agent averages 2+ per round in every scenario
- isolated runs give both agents the same capsule schedule
- the benchmark reproduces exactly under the same seeds
- 8 Season generations: genes stay within their limits, both types survive, fleet size stays 5–8

**Not verified:** the Visual Studio build itself (there's no Windows machine here), and live window capture. The screenshots were rendered offscreen from the same drawing code.

## 10. Files

| File | Owner | What it does |
|---|---|---|
| `StrikerCraft.h/.cpp` | **Raghuram** | the X-wing: flight, blended steering, detection, hover pickup, helipad delivery |
| `Missiles.h/.cpp` | **Raghuram** | homing-missile launcher (used by the Striker and the Hybrid) |
| `NavigatorBoat.h/.cpp` | **Sammy** | the planner boat: target choice, race prediction, route following, wander (+ `HybridBoat`) |
| `NavGrid.h/.cpp` | Sammy | inflated navigation grid, Dijkstra time fields, route smoothing |
| `RescueBoat.h/.cpp` | shared | base class: boat physics, autopilot, whiskers, sonar, stuck watchdogs, genes, metrics, stun |
| `Harbor.h/.cpp` | group | harbor shapes, berths, helipad, currents, presets |
| `Simulation.h/.cpp` | group | the fixed-step world: schedule, physics order, pickups, deliveries, collisions, events, edit mode |
| `Season.h/.cpp` | group | ranking, hybrids, retirement, evolution, reproduction, reset |
| `Benchmark.h/.cpp` | group | isolated and head-to-head runs, CSV |
| `Render.h/.cpp` | group | harbor, agents, missiles, particles and fireballs, debug overlay |
| `Screens.h/.cpp`, `Ui.h/.cpp` | group | HUD, inspector, title, results, help, animated Season report, benchmark view |
| `Sfx.h/.cpp` | group | synthesized sound cues (pickup, delivery, collision, missile whoosh, explosion boom, stun zap, horns) |
| `Config.h`, `Rng.h`, `Capsule.h` | group | every tuning value, seeded RNG, capsule struct |
| `game.cpp` | group | window, resource lookup, input, main loop, `--selftest`, `--benchmark` |

More: [`docs/HOW_IT_WORKS.md`](docs/HOW_IT_WORKS.md) (the algorithms in plain language, plus likely questions) [`docs/VIDEO_SCRIPT.md`](docs/VIDEO_SCRIPT.md) (the full narrated video script, mapped to every rubric line) and [`docs/DEMO_OUTLINE.md`](docs/DEMO_OUTLINE.md) (a short 2-minute version).
