# Evolution Arena: Autonomous Agents Part 2

Two partner-built agent species compete for food in one shared world. Every 25-second round ends with an on-screen report: a hybridization roll, a ranking, natural selection, and evolution. Then the world resets for the next generation.

| | **Wanderer** (Agent 1, Partner 1) | **Sensor** (Agent 2, Partner 2) | **Hybrid** (group) |
|---|---|---|---|
| Picture | `Agent1Pic.png` | `Agent2Pic.png` | left half of 1 + right half of 2 (or `Agent3Pic.png`) |
| Finds food by | nothing: it's blind and wanders | rotating **radar sweep** + memory | radar |
| Takes food with | **tractor beam** (range + recharge) | touching it | tractor beam |
| Evolvable genes | Speed, Beam Range, Recharge, Tethers (1→3) | Speed, Radar Range, Sweep Speed, Agility | all of the radar + beam genes |
| Relationship | eavesdrops on Sensor pings and **steals** their locked food | predicts who reaches food first and **skips contested food** | born when the two meet at the buzzer |

---

## 1. Put it on the school computer (Visual Studio)

1. Open your project folder: `raylib-game-template-main/projects/VS2022/raylib_game/`
2. **Delete the old `Agent.h` and `Agent.cpp`.** They are replaced by `WandererAgent` and `SensingAgent`.
3. Copy **everything inside** this repo's `raylib_game/` folder into that folder, replacing files when asked:
   - all `.h` / `.cpp` files
   - `raylib_game.vcxproj` (already lists every new file, so you don't have to add them by hand)
   - `resources/` (your `Agent1Pic.png`, `Agent2Pic.png` and the HUD font `anonymous_pro_bold.ttf`)
4. Open `raylib-game-template.sln`, right-click **raylib_game** → **Set as Startup Project**, press **F5**.
5. Open `Config.h` and put your names in `PARTNER1_NAME` / `PARTNER2_NAME`. They show on the title card and scoreboard.

The code is plain C++14 (Visual Studio's default), so no project settings need to change. If a picture is missing, the game still runs with a placeholder badge.

## 2. Controls (view only: the agents are 100% autonomous)

| Key | What it does |
|---|---|
| `SPACE` | pause / resume |
| `1` `2` `3` `4` | simulation speed 1x / 2x / 4x / 8x |
| `TAB` | show the steering math (velocity, desired velocity, steering force, wander circle) |
| `H` | legend that explains every visual cue |
| `V` | sprite mode: upright character (default) or fully rotating picture (Part 1 style) |
| click an agent | inspector: genes, limits, what it's doing, what it will evolve next |
| `N` | end the round now (great for the video) |
| `R` | restart from generation 1 |
| `M` | mute sound |
| `F12` | save a screenshot (built into raylib) |

## 3. Files and who owns what

| File | Owner | What's in it |
|---|---|---|
| `Player.h/.cpp` | shared (from Part 1) | base class: Reynolds steering (`seek`, `arrive`, `wander`, `separate`, `stayInsideArena`), the Part 1 physics in `move()`, genes, drawing |
| `WandererAgent.h/.cpp` | **Partner 1** | `TractorBeam` class + `WandererAgent` brain, eavesdropping, bottleneck evolution |
| `SensingAgent.h/.cpp` | **Partner 2** | `RadarScanner` class + `SensingAgent` brain, race prediction, bottleneck evolution |
| `HybridAgent.h/.cpp` | group | owns a `TractorBeam` **and** a `RadarScanner`; genetic crossover |
| `World.h/.cpp` | group | food spawning, round timer, report timeline, ranking, elimination, evolution, reproduction |
| `Food.h` | group | the food `struct` |
| `Config.h` | group | every rule and number in one place |
| `Hud.h/.cpp`, `Effects.h/.cpp`, `Sfx.h/.cpp` | group | HUD, particles/rings/floating text, generated sound effects |
| `game.cpp` | group | window, picture loading (builds the Hybrid picture), main loop |

## 4. Rubric map: where every point is earned

**Each agent (30 pts each)**

| Rubric line | Wanderer (Partner 1) | Sensor (Partner 2) |
|---|---|---|
| Substantial evolutionary feature + animation (15) | Tractor beam: locks onto food, reels it in along an animated wavy beam, then a recharge arc fills. Multi-tether shots after evolving. `TractorBeam::update/draw` | Radar sweep: a rotating beam detects food only when it passes over it (ping ring), remembers it (brackets), locks a target (spinning reticle). `RadarScanner::update/draw` |
| Evolves a feature (5) | Bottleneck evolution picks Speed, Beam Range, Recharge or Tethers. `chooseGeneToEvolve()` | Picks Speed, Radar Range, Sweep Speed or Agility. `chooseGeneToEvolve()` |
| Clear visual cues (5) | dashed range ring (bright = charged), recharge arc, beam, "+1", STOLEN!, eavesdrop ripples, level diamonds, size growth | radar wedge, ping rings, memory brackets, lock reticle + dashed line, red X on contested food |
| Natural wander when nothing in range (5) | Reynolds wander circle (`Player::wander`), curves away from walls (`stayInsideArena`) instead of wrapping/teleporting | same wander while the radar keeps scanning |

**World (40 pts, group)**

| Rubric line | How |
|---|---|
| Set number of differentiated agents + food (5) | 5 Wanderers + 5 Sensors (`Config.h`), different pictures, colors and abilities; 36 food at start and one every 0.4 s (time-based counter), with 3 moving "food patches" |
| Reset (5), remove 1–2 by rules (5), some evolve (5) | Reset: new food, new patches, agents warp to new spots, scores cleared. Removal: last place, plus one more if it starved (< 3 food); the last of a species is protected. Evolution: top 3 close 40% / 28% / 18% of the gap to the gene's limit. The rules are shown on screen during each step |
| Chance to hybridize when near each other at the timer (5) | Every Wanderer + Sensor pair within 150 px rolls; 50% → a Hybrid with crossover genes, both abilities and a spliced picture. DNA strand and roll shown on screen |
| Thoughtful relationship between agents (10) | eavesdropping → stealing; Sensor race prediction (skips food a rival will win); separation (personal space); hybridization; species competition scored fairly as food per agent; endangered-species reproduction |
| Narrative in the video (5) | see `docs/VIDEO_SCRIPT.md` |

## 5. Tested

Run on a Mac with the same raylib version as the school zip, using a headless test harness:

- 180 generations over 12 random seeds: **zero invariant violations** (no agent leaves the arena; no gene passes its limit).
- AddressSanitizer + UndefinedBehaviorSanitizer: no memory errors.
- Balance: Wanderers average **10.95** food per agent, Sensors **10.96**, Hybrids 7.7. Round wins 78 / 90 / 12. Sensors tend to win early generations and Wanderers catch up once their beams evolve, which gives the video a story.

To build on a Mac: `RAYLIB_SRC=/path/to/raylib/src tools/build_mac.sh`

## 6. More docs

- `docs/CODE_GUIDE.md`: how every part works, what changed since Part 1, and practice quiz questions
- `docs/VIDEO_SCRIPT.md`: a timed narration script for both partners
