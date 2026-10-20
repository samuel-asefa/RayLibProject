# Video Script (about 7 minutes)

**P1** = Partner 1 (Wanderer) · **P2** = Partner 2 (Sensor) · **[brackets]** = what to do on screen.
Record the game full screen. Have Visual Studio ready to switch to for the code parts. Use your own words; this is a guide, not something to read word for word.

---

### 0:00–0:30 · Intro (both)
[Launch the game. Let the title card play.]

**P1:** "This is Evolution Arena, our Part 2 world. Two species compete for food: my agent, the Wanderer, and..."
**P2:** "...my agent, the Sensor. Every 25 seconds the round ends, the best agents evolve, the worst are removed, and if a Wanderer and a Sensor are close together when time runs out, they can hybridize."

### 0:30–1:00 · The world (both)
[Press **H** to show the legend, then close it.]

**P2:** "Everything on screen has a meaning, so we built this legend. On the right are the generation timer, the species battle scoreboard, a live leaderboard, and a graph of each species' food per agent across generations."
**P1:** "Food spawns on a time-based counter, one every 0.4 seconds, and some of it grows in food patches that move every round."

### 1:00–2:15 · Agent 1: the Wanderer (P1)
[Click a Wanderer to open the inspector. Point at the dashed ring.]

**P1:** "The Wanderer is fast but blind. It can't see food, so it uses Reynolds wander steering to search."
[Press **TAB**.] "Here's the math: the white circle is the wander circle. A point slides randomly around it, and the agent seeks that point, so it moves in smooth curves. Green is velocity, yellow is desired velocity, red is the steering force: desired minus velocity, limited by max force."
[Press **TAB** again.] "Its evolutionary feature is a tractor beam. When it's charged, the dashed ring is bright. Food inside the ring gets locked and reeled in along this beam. Then it has to recharge; you can see the arc fill from red to blue."
[Switch to Visual Studio → `TractorBeam::update`.] "Each step it reels in food on its tethers, recharges, finds the closest food in range, and fires. It also records why it missed food: blocked by the recharge, or nothing in range."
[Show `chooseGeneToEvolve`.] "At the end of the round it upgrades whatever held it back the most: Recharge, Beam Range, Speed, or Tethers, which lets it grab up to 3 foods at once."

### 2:15–3:30 · Agent 2: the Sensor (P2)
[Back to the game. Click a Sensor.]

**P2:** "The Sensor is slow and has to touch food to eat it, but it has a radar. The sweep rotates, and food is only detected when the beam passes over it. You'll see a ping."
"Detected food is remembered: those are the brackets. It locks the best one with this spinning reticle and uses Reynolds arrive steering, so it slows down instead of circling the food."
[Switch to `RadarScanner::update`.] "Detection compares the angle to the food with the beam's old and new angle this step. We wrap the angle so it still works when the beam crosses zero degrees."
[Show `chooseTarget`.] "It also predicts a race. For every food it estimates its own time to get there and every rival's time. If a rival would clearly win, it skips that food. That's the red X."
"Its evolvable genes are Radar Range, Sweep Speed, Speed and Agility, again chosen by what held it back."

### 3:30–4:15 · How they interact (both)
[Find a Wanderer showing ripples + a dashed line, or wait for a "STOLEN!".]

**P1:** "This is the relationship we're proudest of. When a Sensor locks food, it pings it. A Wanderer inside that Sensor's radar can overhear the ping and go after the same food."
**P2:** "And because the Wanderer's beam has longer reach, it can steal it. That's the STOLEN! message. The Sensor fights back by predicting races and skipping food it would lose. They also keep personal space with separation steering, so they never overlap."

### 4:15–6:00 · End of the round (both)
[Press **N** to end the round, or wait. Narrate each step as the banner changes.]

**P2:** "Time's up. Everyone stops, and their positions now decide hybridization."
**P1:** "Hybridization check: every Wanderer and Sensor within 150 pixels gets a DNA link and a 50% roll." [If one is born:] "There's a Hybrid. It has both our abilities, the radar and the beam, at 75% strength, its speed is the average of its parents, and its picture is literally half of each of ours."
**P2:** "Ranking by food eaten: gold, silver, bronze."
**P1:** "Natural selection: last place is removed, plus a second agent if it starved. The last of a species is protected so the competition can continue."
**P2:** "Evolution: the top three upgrade their bottleneck gene. Gold closes 40% of the gap to that gene's limit, silver 28%, bronze 18%. Because it's a fraction of the gap, genes can never explode past their limits."
**P1:** "If the population is low, the best survivors have children that copy their genes with a small mutation. Then the world resets: new food, agents warp to new spots, and the next generation starts."

### 6:00–6:45 · Comparing the species (both)
[Press **4** to run at 8x for a few rounds, then back to **1**. Point at the graph.]

**P2:** "We compare species by food per agent, since the populations aren't the same size. In our tests, Sensors usually win the early generations..."
**P1:** "...and Wanderers catch up once their beams evolve. Over 180 test generations they averaged almost exactly the same, about 11 food per agent each."

### 6:45–7:00 · Wrap up (both)
**P1:** "I wrote the Wanderer and its tractor beam."
**P2:** "I wrote the Sensor and its radar, and together we built the world, the hybrid, the evolution rules, and the interface. Thanks for watching."

---

**Recording tips**
- Speed up with **2**/**3**/**4** to get to later generations with evolved agents, then press **1** before narrating.
- **SPACE** pauses so you can point at something.
- If a hybrid doesn't happen naturally, keep ending rounds with **N**; one shows up within a few tries.
