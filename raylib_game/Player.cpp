#include "Player.h"
#include "World.h"
#include "Hud.h"
#include <cstdio>

// Wander settings (Reynolds wander, see wander() below)
const float WANDER_DISTANCE = 75.0f;   // how far ahead of the agent the wander circle sits
const float WANDER_RADIUS   = 34.0f;   // size of the wander circle (bigger = wider curves)
const float WANDER_JITTER   = 0.30f;   // how far the target can slide each step (radians)
const float PERSONAL_SPACE  = AGENT_RADIUS * 2.6f;   // separation distance
const float TOP_CLEARANCE   = 48.0f;   // keeps the standing sprite's head inside the arena

// =============================================================================
//  Gene
// =============================================================================
float Gene::progress() const {
    float span = limit - start;
    if (fabsf(span) < 0.0001f) return 1.0f;
    return Clamp((value - start) / span, 0.0f, 1.0f);
}

bool Gene::isMaxed() const {
    return fabsf(limit - value) <= fabsf(limit - start) * 0.02f + 0.0001f;
}

Gene MakeGene(const char* name, const char* unit, float value, float limit,
              float displayScale, bool wholeNumber) {
    Gene g;
    g.name = name;
    g.unit = unit;
    g.value = value;
    g.start = value;
    g.limit = limit;
    g.displayScale = displayScale;
    g.wholeNumber = wholeNumber;
    g.level = 0;
    return g;
}

const char* FormatGene(const Gene& gene, float value) {
    float shown = value * gene.displayScale;
    if (gene.wholeNumber) return TextFormat("%d", (int)(shown + 0.01f));
    if (shown < 3.0f) return TextFormat("%.2f%s", shown, gene.unit);
    if (shown < 100.0f) return TextFormat("%.1f%s", shown, gene.unit);
    return TextFormat("%.0f%s", shown, gene.unit);
}

// =============================================================================
//  Construction
// =============================================================================
Player::Player(Species species, Vector2 position, Texture2D texture) {
    this->species = species;
    this->position = position;
    this->texture = texture;

    float angle = RandFloat(0.0f, 2.0f * PI);
    velocity = { cosf(angle), sinf(angle) };
    acceleration = { 0.0f, 0.0f };
    maxSpeed = 3.0f;
    maxForce = 0.1f;
    heading = angle;

    id = -1;
    name[0] = '\0';
    parents[0] = '\0';
    bornGeneration = 1;
    foodThisRound = 0;
    foodTotal = 0;
    roundsSurvived = 0;
    wins = 0;
    state = "Spawning";
    wanderAngle = 0.0f;

    facing = velocity.x >= 0.0f ? 1.0f : -1.0f;
    targetFacing = facing;
    lean = 0.0f;
    walkPhase = RandFloat(0.0f, 6.0f);
    eatFlash = 0.0f;
    auraTime = 0.0f;
    auraMax = 1.0f;
    auraColor = WHITE;
    spawnTime = 10.0f;
    dissolve = 0.0f;
    animTime = RandFloat(0.0f, 10.0f);
    eliminated = false;

    trailCount = 0;
    trailHead = 0;
    trailTick = 0;
    clearDebug();
    debugSteer = Vector2Zero();
}

void Player::setIdentity(int newId, const char* newName, int generation) {
    id = newId;
    snprintf(name, sizeof(name), "%s", newName);
    bornGeneration = generation;
}

void Player::setParents(const char* text) {
    snprintf(parents, sizeof(parents), "%s", text);
}

void Player::beginRound() {
    foodThisRound = 0;
    eatFlash = 0.0f;
    trailCount = 0;
}

// =============================================================================
//  Steering behaviors
// =============================================================================
void Player::applyForce(Vector2 force) {
    acceleration = Vector2Add(acceleration, force);   // forces add up into acceleration
}

// Seek (Reynolds): steering = desired velocity - current velocity.
// The force is limited by maxForce, so the agent turns gradually in a curve.
void Player::seek(Vector2 target, float weight) {
    Vector2 desired = Vector2Subtract(target, position);      // arrow to the target
    if (Vector2Length(desired) < 0.001f) return;
    desired = Vector2Scale(Vector2Normalize(desired), maxSpeed); // full speed toward it
    Vector2 steer = Limit(Vector2Subtract(desired, velocity), maxForce);
    applyForce(Vector2Scale(steer, weight));
    debugDesired = desired;
}

// Arrive (Reynolds): like seek, but the desired speed shrinks inside slowRadius
// so the agent eases in instead of overshooting and circling the target.
void Player::arrive(Vector2 target, float slowRadius, float weight) {
    Vector2 desired = Vector2Subtract(target, position);
    float distance = Vector2Length(desired);
    if (distance < 0.001f) return;
    float speed = maxSpeed;
    if (distance < slowRadius) speed = maxSpeed * fmaxf(distance / slowRadius, 0.4f);
    desired = Vector2Scale(Vector2Normalize(desired), speed);
    Vector2 steer = Limit(Vector2Subtract(desired, velocity), maxForce);
    applyForce(Vector2Scale(steer, weight));
    debugDesired = desired;
}

// Wander (Reynolds): imagine a circle in front of the agent. A target point
// slides randomly around that circle a little each step, and the agent seeks
// it. Small random changes produce smooth, natural looking curves.
void Player::wander(float weight) {
    wanderAngle += RandFloat(-WANDER_JITTER, WANDER_JITTER);
    wanderAngle *= 0.985f;   // gently pull back to "straight ahead" so it never spins in circles

    Vector2 forward = { cosf(heading), sinf(heading) };
    Vector2 center = Vector2Add(position, Vector2Scale(forward, WANDER_DISTANCE));
    float theta = heading + wanderAngle;
    Vector2 target = { center.x + cosf(theta) * WANDER_RADIUS, center.y + sinf(theta) * WANDER_RADIUS };

    debugWanderCenter = center;
    debugWanderTarget = target;
    debugHasWander = true;
    seek(target, weight);
}

// Separation (Reynolds flocking): steer away from agents inside our personal
// space. Closer neighbours push harder (divide by distance).
void Player::separate(const std::vector<Player*>& others, float weight) {
    Vector2 sum = { 0.0f, 0.0f };
    int count = 0;
    for (size_t i = 0; i < others.size(); i++) {
        const Player* other = others[i];
        if (other == this || other->eliminated) continue;
        float d = Vector2Distance(position, other->position);
        if (d > 0.0f && d < PERSONAL_SPACE) {
            Vector2 away = Vector2Normalize(Vector2Subtract(position, other->position));
            sum = Vector2Add(sum, Vector2Scale(away, 1.0f / d));
            count++;
        }
    }
    if (count == 0) return;
    Vector2 desired = Vector2Scale(Vector2Normalize(sum), maxSpeed);
    Vector2 steer = Limit(Vector2Subtract(desired, velocity), maxForce);
    applyForce(Vector2Scale(steer, weight));
}

// Containment (Nature of Code "stay within walls"): near a wall, desire to move
// back toward the inside. The agent curves away from walls instead of
// teleporting or bouncing, which keeps the motion natural.
void Player::stayInsideArena(float weight) {
    const float MARGIN = 80.0f;
    Rectangle a = ArenaRect();
    Vector2 desired = velocity;
    bool nearWall = false;

    if (position.x < a.x + MARGIN) { desired.x = maxSpeed; nearWall = true; }
    else if (position.x > a.x + a.width - MARGIN) { desired.x = -maxSpeed; nearWall = true; }
    if (position.y < a.y + MARGIN + TOP_CLEARANCE) { desired.y = maxSpeed; nearWall = true; }
    else if (position.y > a.y + a.height - MARGIN) { desired.y = -maxSpeed; nearWall = true; }

    if (!nearWall) return;
    desired = Vector2Scale(Vector2Normalize(desired), maxSpeed);
    Vector2 steer = Limit(Vector2Subtract(desired, velocity), maxForce);
    applyForce(Vector2Scale(steer, weight));
}

// Part 1 physics: acceleration changes velocity, velocity changes position,
// the speed is capped, and the agent faces the direction it is moving.
void Player::move() {
    debugSteer = acceleration;
    velocity = Vector2Add(velocity, acceleration);
    velocity = Limit(velocity, maxSpeed);
    position = Vector2Add(position, velocity);
    acceleration = { 0.0f, 0.0f };   // forces are re-applied every step

    float speed = Vector2Length(velocity);
    if (speed > 0.05f) heading = atan2f(velocity.y, velocity.x);

    // Safety net: never leave the arena (stayInsideArena normally prevents this)
    Rectangle a = ArenaRect();
    if (position.x < a.x + AGENT_RADIUS) { position.x = a.x + AGENT_RADIUS; velocity.x = fabsf(velocity.x); }
    if (position.x > a.x + a.width - AGENT_RADIUS) { position.x = a.x + a.width - AGENT_RADIUS; velocity.x = -fabsf(velocity.x); }
    if (position.y < a.y + TOP_CLEARANCE) { position.y = a.y + TOP_CLEARANCE; velocity.y = fabsf(velocity.y); }
    if (position.y > a.y + a.height - AGENT_RADIUS) { position.y = a.y + a.height - AGENT_RADIUS; velocity.y = -fabsf(velocity.y); }

    // Animation bookkeeping
    walkPhase += speed * 0.17f;
    // only turn around when clearly moving the other way (stops flickering)
    if (velocity.x > 0.4f * maxSpeed) targetFacing = 1.0f;
    else if (velocity.x < -0.4f * maxSpeed) targetFacing = -1.0f;
    facing = Lerp(facing, targetFacing, 0.3f);
    float wantedLean = Clamp(velocity.x / fmaxf(maxSpeed, 0.1f), -1.0f, 1.0f) * 9.0f;
    lean = Lerp(lean, wantedLean, 0.1f);

    // Remember recent positions for the motion trail
    trailTick++;
    if (trailTick >= 3) {
        trailTick = 0;
        trail[trailHead] = position;
        trailHead = (trailHead + 1) % TRAIL_LENGTH;
        if (trailCount < TRAIL_LENGTH) trailCount++;
    }
}

void Player::brake(float factor) {
    velocity = Vector2Scale(velocity, factor);
}

void Player::tickVisuals(float dt) {
    animTime += dt;
    spawnTime += dt;
    if (eatFlash > 0.0f) eatFlash = fmaxf(0.0f, eatFlash - dt * 3.5f);
    if (auraTime > 0.0f) auraTime -= dt;
    if (eliminated && dissolve < 1.0f) dissolve = fminf(1.0f, dissolve + dt / 1.6f);
}

void Player::clearDebug() {
    debugDesired = Vector2Zero();
    debugHasWander = false;
}

// =============================================================================
//  Food and evolution
// =============================================================================
void Player::eat(World& world, Food& food) {
    if (!food.active) return;
    food.active = false;
    food.captured = false;
    foodThisRound++;
    foodTotal++;
    eatFlash = 1.0f;
    world.onFoodEaten(*this, food);
}

// Close `fraction` of the gap between the gene and its limit. Because the gap
// shrinks every time, upgrades have diminishing returns and never overshoot.
void Player::evolveGene(int index, float fraction) {
    Gene& g = genes[index];
    if (g.wholeNumber) g.value = fminf(g.value + 1.0f, g.limit);
    else g.value += (g.limit - g.value) * fraction;
    g.level++;
}

// Offspring copy their parent's genes with a small random mutation.
void Player::inheritFrom(const Player& parent, float mutation) {
    for (size_t i = 0; i < genes.size() && i < parent.genes.size(); i++) {
        Gene& g = genes[i];
        const Gene& p = parent.genes[i];
        g.value = p.value;
        g.level = p.level;
        if (!g.wholeNumber) {
            g.value *= RandFloat(1.0f - mutation, 1.0f + mutation);
            float low = fminf(g.start, g.limit), high = fmaxf(g.start, g.limit);
            g.value = Clamp(g.value, low, high);
        }
    }
}

// Each agent gives every gene a "need" score from what went wrong this round.
// The neediest gene that is not already maxed out is the one that evolves.
int Player::pickNeediestGene(const float* need, int count) const {
    int best = -1;
    float bestNeed = -1.0f;
    for (int i = 0; i < count; i++) {
        if (genes[i].isMaxed()) continue;
        if (need[i] > bestNeed) { bestNeed = need[i]; best = i; }
    }
    return best;
}

int Player::getLevel() const {
    int total = 0;
    for (size_t i = 0; i < genes.size(); i++) total += genes[i].level;
    return total;
}

void Player::setAura(Color color, float seconds) {
    auraColor = color;
    auraTime = seconds;
    auraMax = seconds;
}

void Player::startSpawnEffect() { spawnTime = 0.0f; }

void Player::markEliminated() {
    eliminated = true;
    state = "Eliminated";
    velocity = Vector2Zero();
    setAura(COLOR_DANGER, 2.5f);
}

// =============================================================================
//  Drawing
// =============================================================================
float Player::visualScale() const {
    float growth = 1.0f + fminf((float)getLevel(), 10.0f) * 0.03f;    // evolved agents grow
    float pop = EaseOutBack(Clamp(spawnTime / 0.55f, 0.0f, 1.0f));    // pop in when born
    float fade = 1.0f - dissolve * 0.6f;
    return growth * pop * fade;
}

// Where and how the sprite is drawn. Two modes:
//  * upright (default): the character stands on its ground ring, faces left or
//    right, leans into its motion and bobs as it walks. The heading chevron on
//    the ring points exactly where it is going.
//  * rotate (V key): the whole picture rotates to the heading (like Part 1).
void Player::spriteTransform(bool rotateSprite, Rectangle& dest, Vector2& origin, float& rotation) const {
    float s = visualScale();
    float h = SPRITE_SIZE * s;
    float aspect = texture.height > 0 ? (float)texture.width / (float)texture.height : 1.0f;
    float w = h * aspect;

    if (rotateSprite) {
        dest = { position.x, position.y, w * 0.85f, h * 0.85f };
        origin = { dest.width / 2.0f, dest.height / 2.0f };
        rotation = heading * RAD2DEG + 90.0f;   // top of the picture points forward
        return;
    }
    float speedFraction = Clamp(Vector2Length(velocity) / fmaxf(maxSpeed, 0.1f), 0.0f, 1.0f);
    float bob = fabsf(sinf(walkPhase)) * 4.0f * speedFraction;
    float squash = 1.0f + 0.045f * sinf(walkPhase * 2.0f) * speedFraction;
    float flipWidth = fmaxf(fabsf(facing), 0.55f);   // quick squash while turning around
    dest = { position.x, position.y + 6.0f - bob, w * flipWidth, h * squash };
    origin = { dest.width / 2.0f, dest.height };       // pivot at the feet
    rotation = lean;
}

void Player::drawSprite(Rectangle dest, Vector2 origin, float rotation, bool flip, Color tint) const {
    Rectangle source = { 0.0f, 0.0f, (float)texture.width * (flip ? -1.0f : 1.0f), (float)texture.height };
    DrawTexturePro(texture, source, dest, origin, rotation, tint);
}

Vector2 Player::headPosition(bool rotateSprite) const {
    float s = visualScale();
    if (rotateSprite) return { position.x, position.y - 34.0f * s };
    return { position.x, position.y + 6.0f - SPRITE_SIZE * s };
}

void Player::drawTrail() const {
    if (trailCount < 2 || eliminated) return;
    Color c = SpeciesColor(species);
    Vector2 previous = trail[(trailHead - trailCount + TRAIL_LENGTH) % TRAIL_LENGTH];
    for (int k = 1; k <= trailCount; k++) {
        Vector2 point = (k == trailCount) ? position : trail[(trailHead - trailCount + k + TRAIL_LENGTH) % TRAIL_LENGTH];
        float t = (float)k / (float)trailCount;   // 0 = oldest, 1 = newest
        DrawLineEx(previous, point, 1.0f + 3.0f * t, Fade(c, 0.28f * t));
        previous = point;
    }
}

void Player::drawBody(bool rotateSprite) const {
    Color c = SpeciesColor(species);
    float s = visualScale();
    if (s <= 0.02f) return;
    float alpha = 1.0f - dissolve;

    // Aura: green = evolved, red = eliminated, violet = hybrid, gold = champion
    if (auraTime > 0.0f) {
        float t = auraTime / auraMax;
        float pulse = 0.5f + 0.5f * sinf(animTime * 9.0f);
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleGradient((int)position.x, (int)(position.y - 18.0f * s), 64.0f * s,
                           Fade(auraColor, 0.45f * t), Fade(auraColor, 0.0f));
        EndBlendMode();
        float r = (AGENT_RADIUS + 9.0f + pulse * 5.0f) * s;
        DrawRing(position, r, r + 3.0f, 0.0f, 360.0f, 48, Fade(auraColor, 0.9f * t));
    }

    // Shadow and ground ring
    DrawEllipse((int)position.x, (int)position.y + 3, 21.0f * s, 8.0f * s, Fade(BLACK, 0.5f * alpha));
    DrawCircleV(position, AGENT_RADIUS * s, Fade(c, 0.12f * alpha));
    DrawRing(position, AGENT_RADIUS * s - 2.5f, AGENT_RADIUS * s, 0.0f, 360.0f, 40, Fade(c, 0.85f * alpha));

    // Heading chevron: always points in the direction of travel
    Vector2 dir = { cosf(heading), sinf(heading) };
    Vector2 side = { -dir.y, dir.x };
    Vector2 tip = Vector2Add(position, Vector2Scale(dir, AGENT_RADIUS * s + 12.0f));
    Vector2 base = Vector2Add(position, Vector2Scale(dir, AGENT_RADIUS * s + 2.0f));
    ui::triangle(tip, Vector2Add(base, Vector2Scale(side, 7.0f)), Vector2Subtract(base, Vector2Scale(side, 7.0f)), Fade(c, alpha));

    // Sprite
    Rectangle dest; Vector2 origin; float rotation;
    spriteTransform(rotateSprite, dest, origin, rotation);
    bool flip = !rotateSprite && facing < 0.0f;
    Color tint = WHITE;
    if (eliminated) tint = LerpColor(WHITE, COLOR_DANGER, fminf(1.0f, dissolve * 2.5f));
    tint.a = (unsigned char)(255.0f * alpha);
    drawSprite(dest, origin, rotation, flip, tint);

    // White flash when it eats (draw the sprite again with additive light)
    if (eatFlash > 0.0f) {
        BeginBlendMode(BLEND_ADDITIVE);
        drawSprite(dest, origin, rotation, flip, Fade(WHITE, eatFlash * 0.55f));
        EndBlendMode();
    }
}

void Player::drawLabel(bool rotateSprite, bool selected) const {
    if (dissolve >= 1.0f) return;
    Color c = SpeciesColor(species);
    float alpha = 1.0f - dissolve;
    Vector2 head = headPosition(rotateSprite);

    const char* count = TextFormat("%d", foodThisRound);
    float nameWidth = ui::measure(name, 15.0f);
    float countWidth = ui::measure(count, 15.0f);
    float w = nameWidth + countWidth + 30.0f;
    float h = 20.0f;
    Rectangle r = { head.x - w / 2.0f, head.y - h - 8.0f, w, h };

    ui::roundRect(r, 10.0f, Fade(Color{ 6, 8, 16, 255 }, 0.82f * alpha));
    ui::roundRectLines(r, 10.0f, selected ? 2.5f : 1.5f, Fade(selected ? WHITE : c, 0.95f * alpha));
    ui::text(name, r.x + 8.0f, r.y + 2.5f, 15.0f, Fade(c, alpha));
    DrawCircleV({ r.x + 8.0f + nameWidth + 9.0f, r.y + h / 2.0f }, 3.5f, Fade(COLOR_FOOD, alpha));
    ui::text(count, r.x + 8.0f + nameWidth + 16.0f, r.y + 2.5f, 15.0f, Fade(COLOR_TEXT, alpha));

    // Gold diamonds = how many times this agent has evolved
    int level = getLevel();
    int pips = level > 10 ? 10 : level;
    float startX = head.x - (pips - 1) * 5.0f;
    for (int i = 0; i < pips; i++) {
        ui::diamond({ startX + i * 10.0f, r.y + h + 7.0f }, 3.6f, Fade(COLOR_GOLD, alpha));
    }

    if (selected) {
        float spin = animTime * 60.0f;
        for (int i = 0; i < 12; i++) {
            float a0 = spin + i * 30.0f;
            DrawRing(position, AGENT_RADIUS + 22.0f, AGENT_RADIUS + 25.0f, a0, a0 + 16.0f, 4, WHITE);
        }
    }
}

// TAB view: shows the actual steering math every step.
//   green  = velocity          yellow = desired velocity
//   red    = steering force (scaled up so it is visible)
//   white  = wander circle and the wander target on it
void Player::drawDebug() const {
    if (eliminated) return;
    DrawRing(position, PERSONAL_SPACE - 1.0f, PERSONAL_SPACE, 0.0f, 360.0f, 48, Fade(WHITE, 0.15f));
    if (debugHasWander) {
        DrawLineEx(position, debugWanderCenter, 1.0f, Fade(WHITE, 0.35f));
        DrawRing(debugWanderCenter, WANDER_RADIUS - 1.0f, WANDER_RADIUS, 0.0f, 360.0f, 40, Fade(WHITE, 0.6f));
        DrawCircleV(debugWanderTarget, 4.0f, WHITE);
    }
    DrawLineEx(position, Vector2Add(position, Vector2Scale(debugDesired, 14.0f)), 2.0f, YELLOW);
    DrawLineEx(position, Vector2Add(position, Vector2Scale(velocity, 14.0f)), 3.0f, GREEN);
    DrawLineEx(position, Vector2Add(position, Vector2Scale(debugSteer, 220.0f)), 3.0f, RED);
}
