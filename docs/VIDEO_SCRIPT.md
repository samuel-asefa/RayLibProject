# TIDELINE: video script (about 5 minutes)

Two speakers. **Raghuram** presents the STRIKER (the X-wing) and **Sammy** presents the NAVIGATOR (the boat). Each partner explains their own agent, since each agent is graded separately (30 points each), and you share the world section (40 points).

Each scene shows the **rubric line it covers, with its points** in a box, so the grader can tick items off as you go. You don't read the box aloud.

---

## Before you record (checklist)

- [x] Names are set in `raylib_game/Config.h`: Raghuram (Striker) and Sammy (Navigator). The agent cards show them on screen.
- [ ] Build and run. Make the window large: 1600×900 or full screen.
- [ ] On the title screen, select **Island Channels** (use the left/right arrow keys). It is the best map for showing both agents.
- [ ] Sound **on**, but low (it adds missile, ping and delivery sounds).
- [ ] Do one practice run of the Evolution Season at 4x speed (`3`) so you know when the horn sounds.
- [ ] Keys you'll use: `Enter` start trial · click an agent to inspect it · `Space` pause · `1`/`2`/`3` speed · `D` debug view · `E` edit (while paused) · `S` Evolution Season · `Esc` back.

---

## Scene 1: Introduction (0:00–0:25)

**On screen:** title screen (the harbor animates behind the menu).

**RAGHURAM:** "Hi, I'm Raghuram, and this is Sammy. Our project is called **TIDELINE**. Two completely different autonomous agents share one harbor and compete to rescue floating capsules. The capsules are the 'food' in this world."

**SAMMY:** "Each of us built one agent. Raghuram built the **Striker**, an X-wing that flies and fires homing missiles. I built the **Navigator**, a rescue boat that plans its routes on a chart. Both agents follow the same rules for picking up and delivering capsules. Only the way they think is different."

> **Rubric (World, 5 pts):** *"You generate a set number of agents (which are differentiated from each other) as well as some food."*

---

## Scene 2: The world and the food (0:25–0:45)

**On screen:** press **Enter** to start the trial. Let the countdown run.

**SAMMY:** "A round lasts 90 seconds. Ten capsules start in the water, and a new one surfaces every five seconds. They spread evenly over all the open water, never on land or in the harbor entrance. Every capsule is labelled C1, C2 and so on, in the order it appears."

**RAGHURAM:** "To collect a capsule, an agent has to slow down and hold over it for a moment; you can see a ring fill up. Then it carries it home. A delivery is worth 100 points, and a collision costs 20."

> **Rubric (World, 5 pts):** set number of agents and food, *"…a simulation that works well with both people in the group."*

---

## Scene 3: STRIKER, Raghuram's agent (0:45–1:45)

**On screen:** click the **Striker** (the X-wing). The inspector opens on the right. Leave it at 1x speed.

**RAGHURAM:** "This is my agent, the Striker. It's an X-wing, so it flies over islands, boats and currents. It moves with Reynolds steering forces. Force changes its velocity and velocity changes its position, so it banks and curves instead of turning instantly."

**RAGHURAM (point to the faint circle around it):** "This circle is its **Detect Range**. Any capsule inside it is visible straight away."

**RAGHURAM (wait for a missile, about 10 seconds):** "Its main feature is the **homing missile**. When it's loaded, it looks for the capsule with the most other capsules around it. Watch: lock-on brackets close in, the missile flies out with a smoke trail and steers toward the target, and then it explodes. The blast collects every capsule inside its **Blast Radius**, and the Striker can carry two at a time. Then this ring around the X-wing fills back up while it reloads."

> **Rubric (Agent, 15 pts):** *"A substantial evolutionary feature that it uses to find food… room for evolution… some type of animation."*
> Missiles find and collect food; lock-on, smoke, fireball and shockwave are the animation; Detect Range, Reload Time and Blast Radius can all evolve.

**RAGHURAM (point to the inspector):** "The inspector shows what it's doing and *why*, in plain words, for example 'Seeking C7, the nearest capsule in range'. On the map you can see its target line, the reload ring, how many capsules it's carrying, and a bright '+100' when it delivers to the helipad."

> **Rubric (Agent, 5 pts):** *"Clear visible cues for all of the characteristics, changes, and important events."*

**RAGHURAM (when nothing is in range):** "When there's nothing in range, it doesn't stop. It **wanders**: a point drifts randomly around a circle in front of its nose, and it steers toward that point, so the path is smooth and curving. If it recently found a capsule somewhere, it flies back to check that spot first."

> **Rubric (Agent, 5 pts):** *"Wander ability if nothing is in range… should look natural… cannot be stationary."*

---

## Scene 4: NAVIGATOR, Sammy's agent (1:45–2:50)

**On screen:** click the **Navigator** (the teal boat).

**SAMMY:** "My agent is the Navigator, a real boat. It can't fly over land, and currents push it around, so it has to *think* about where it goes."

**SAMMY (point to the expanding rings):** "It finds capsules with **sonar**. Every ping sends out a ring, and a capsule is only detected when the ring passes over it. That's this little dot that appears on the capsule."

**SAMMY (point to the dotted line and the inspector):** "Its main feature is a **planner**. It splits the harbor into a grid and uses Dijkstra's algorithm to work out how long it takes to reach every part of the map, counting islands and currents. Then it picks the capsule with the lowest **time out plus time back home**. The inspector shows the actual numbers. Sometimes it even says 'C2 is nearer in a straight line but slower', because there's an island in the way. The dotted line is its planned route."

> **Rubric (Agent, 15 pts):** substantial evolutionary feature used to find food, with animation.
> Sonar pings and the route planner find the food; ping rings, detection dots and the redrawn route are the animation; Sonar Range, Ping Interval and Replan Interval can evolve.

**SAMMY:** "It follows the route smoothly. It steers at a point that slides along the route ahead of it, and the rudder eases over instead of snapping, so it carves real curves around the islands."

**SAMMY (if it has nothing on sonar; otherwise just say it):** "With nothing on sonar it **wanders** naturally, drifting toward the part of the harbor it hasn't scanned for the longest. It never just sits still."

> **Rubric (Agent, 5 pts):** natural wander, never stationary.
> **Rubric (Agent, 5 pts):** visible cues: sonar rings, detection dots, route, target ring, pickup and delivery rings, inspector "WHY".

---

## Scene 5: How the agents relate (2:50–3:25)

**On screen:** press **3** (4x speed) until a missile flies near the Navigator, then press **1**. A replay with **R** helps if you missed it.

**RAGHURAM:** "The two agents interact. If my missile hits the Navigator, the boat is **stunned for two seconds**. You can see the stun ring. A missile can also blow up a cluster the Navigator was heading for."

**SAMMY:** "My Navigator fights back with **race prediction**. If the Striker is already heading for a capsule and will clearly get there first, the Navigator leaves it alone and picks a different one. The inspector says so. Whenever either agent takes a capsule, the other immediately re-plans. Boats also follow a rule of the road: they slow down and turn to starboard instead of crashing."

**RAGHURAM:** "Because of all this, neither agent dominates. Over 30 test seeds the head-to-head comes out roughly even on every map, with the Striker winning through missiles and the Navigator through planning."

> **Rubric (World, 10 pts):** *"Thoughtful relationship between the agents and their ability to interact with each other."*

---

## Scene 6: Evolution Season: reset, selection, evolution, hybrids (3:25–4:40)

**On screen:** press **Esc**, then **S** (or click **Evolution**). Press **3** for 4x speed. Slow to **1** just before the horn.

**SAMMY:** "Now the evolution part. The **Evolution Season** starts with three Strikers and three Navigators. Each round lasts 70 seconds. When the horn sounds, a report plays out on the map in five stages."

**RAGHURAM (stage: RANKING):** "First, **ranking**: gold, silver and bronze medals by score."

**SAMMY (stage: HYBRIDIZATION):** "Second, **hybridization**. Every Striker and Navigator that are within 60 metres of each other when the timer runs out get a 60% chance to produce a **Hybrid**. That's this DNA beam. The Hybrid really combines both of us: it's a boat that plans routes and pings sonar like my Navigator, but it carries the Striker's missile launcher and goes for the biggest cluster. Its genes are mixed from both parents: its sight is the average of the two parents' ranges, and its missile genes come from the Striker."

> **Rubric (World, 5 pts):** *"A chance that two different types of agents can mutate and combine attributes if they are near each other when the timer is up… a hybrid of both agents."*

**RAGHURAM (stage: NATURAL SELECTION):** "Third, **natural selection**. Last place is removed, and a second agent is removed too if it delivered nothing. So it's always one or two. We never remove the last Striker or the last Navigator, so neither species dies out."

> **Rubric (World, 5 pts):** *"One or two agents will be removed based on a set of rules that you provide."*

**SAMMY (stage: EVOLUTION):** "Fourth, **evolution**. The top three agents each upgrade the one gene that held them back most that round. For example, if my Navigator spent a long time not knowing where any capsule was, it upgrades Sonar Range. If a Striker's explosions caught nothing, it upgrades Blast Radius. Gold moves 40% of the way to that gene's limit, silver 28% and bronze 18%. You can see the green rings and the 'old → new' value."

> **Rubric (World, 5 pts):** *"…and some will evolve."*
> **Rubric (Agent, 5 pts each):** *"The agent is able to evolve one of the features."*

**RAGHURAM (stage: NEW GENERATION):** "Finally, a **new generation**. The best survivors have children, which copy their genes with a small mutation. Then the **world resets**: a fresh harbor, new capsules, and everyone back at their start, with their evolved genes."

> **Rubric (World, 5 pts):** *"After each round the world will reset."*

**On screen:** in the next round, click an agent and point to its genes in the inspector.

**SAMMY:** "Here you can see an agent's genes and their levels. These pips go up every time it evolves."

> *If no Hybrid was born this time:* "This time the roll failed. It's a 60% chance, so it's random." Let one more round play at 4x until one is born.

---

## Scene 7: Wrap-up (4:40–5:00)

**On screen:** (optional) pause with **Space** and press **D** for the debug view (whiskers, inflated islands, routes), then back to the harbor.

**RAGHURAM:** "So, to sum up: two very different agents. My Striker uses homing missiles; Sammy's Navigator plans with sonar and Dijkstra."

**SAMMY:** "Both wander naturally, both show what they're doing, and they interact through missiles, stuns and race prediction. Every round the world resets, the weakest are removed, the best evolve, and nearby rivals can create hybrids. Thanks for watching."

> **Rubric (World, 5 pts):** *"Explanation / narrative during video"*: covered by the whole script.

---

## Rubric coverage at a glance

| Rubric line | Points | Scene |
|---|---|---|
| Striker: substantial evolutionary feature + animation | 15 | 3 |
| Striker: evolves one feature | 5 | 3, 6 |
| Striker: clear visual cues | 5 | 3 |
| Striker: natural wander, never stationary | 5 | 3 |
| Navigator: substantial evolutionary feature + animation | 15 | 4 |
| Navigator: evolves one feature | 5 | 4, 6 |
| Navigator: clear visual cues | 5 | 4 |
| Navigator: natural wander, never stationary | 5 | 4 |
| World: differentiated agents + food | 5 | 1, 2 |
| World: reset / remove 1–2 by rules / some evolve | 15 | 6 |
| World: hybrid when near at the timer | 5 | 6 |
| World: thoughtful relationship between agents | 10 | 5 |
| World: explanation / narrative | 5 | all |

**Recording tips**
- Speak over **1x** speed whenever you explain something, and use **4x** only to skip waiting.
- In a **trial**, if a moment doesn't happen on its own (like a missile near the Navigator), press **R** to replay the same seed, or **N** for a new one.
- In the **Season**, don't press **R**: it restarts the whole Season. If no Hybrid is born, just let another round play at 4x.
- Keep the inspector open: it is the easiest proof of *why* each agent does what it does.
