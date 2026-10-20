#pragma once
// =============================================================================
//  Player.h  (SHARED BASE CLASS - grown from our Part 1 Player class)
//  What every agent has in common:
//    * Reynolds steering physics (applyForce, seek, arrive, wander, separate,
//      stay inside the arena) and the Part 1 motion code in move()
//    * a list of Genes that evolution can improve
//    * food score, drawing of the sprite, heading ring, name plate and auras
//  WandererAgent (Partner 1), SensingAgent (Partner 2) and HybridAgent inherit
//  from it and override update() with their own "brain".
// =============================================================================
#include "raylib.h"
#include "raymath.h"
#include <vector>
#include "Config.h"
#include "Food.h"

class World;   // forward declaration (World.h includes this file)

// One evolvable trait such as speed or sensor range.
struct Gene {
    const char* name;      // label shown in the HUD
    const char* unit;      // unit shown in the HUD ("px", "s", ...)
    float value;           // current value
    float start;           // value the species is born with (start of the progress bar)
    float limit;           // best value evolution can ever reach (a maximum OR a minimum)
    float displayScale;    // the HUD prints value * displayScale
    bool  wholeNumber;     // evolves in +1 steps (for example the number of tethers)
    int   level;           // how many times this gene has evolved

    float progress() const;   // 0 = birth value, 1 = reached its limit
    bool  isMaxed() const;
};

Gene MakeGene(const char* name, const char* unit, float value, float limit,
              float displayScale = 1.0f, bool wholeNumber = false);

// Text for a gene value with its unit, e.g. "1.40s" or "175px"
const char* FormatGene(const Gene& gene, float value);

class Player {
public:
    Player(Species species, Vector2 position, Texture2D texture);
    virtual ~Player() {}

    // ----- The brain: each agent type decides its own steering ----------------
    virtual void update(World& world) = 0;          // choose forces for this step
    virtual int  chooseGeneToEvolve() const = 0;    // the gene that held it back the most
    virtual void beginRound();                      // reset the per-round stats
    virtual void endRound(World& world) {}          // time is up: release anything held

    // What other agents can learn about this one
    virtual int   lockedFoodIndex() const { return -1; }   // radar target (Sensors, Hybrids)
    virtual float radarRange() const { return 0.0f; }      // 0 = has no radar
    virtual float grabReach() const { return AGENT_RADIUS + FOOD_RADIUS; }  // how far away it can take food

    // ----- Steering behaviors (Craig Reynolds / The Nature of Code) ---------------
    void applyForce(Vector2 force);
    void seek(Vector2 target, float weight = 1.0f);
    void arrive(Vector2 target, float slowRadius, float weight = 1.0f);
    void wander(float weight = 1.0f);
    void separate(const std::vector<Player*>& others, float weight = 1.0f);
    void stayInsideArena(float weight = 2.5f);
    void move();                    // physics: acceleration -> velocity -> position
    void brake(float factor);       // glide to a stop when the round ends
    void tickVisuals(float dt);     // animation timers
    void clearDebug();

    // ----- Food and evolution ---------------------------------------------------
    void  eat(World& world, Food& food);
    void  evolveGene(int index, float fraction);
    void  inheritFrom(const Player& parent, float mutation);
    float gene(int index) const { return genes[index].value; }
    int   pickNeediestGene(const float* need, int count) const;

    // ----- Drawing -----------------------------------------------------------------
    virtual void drawAbility(const World& world) const {}   // rings / radar / beams (under bodies)
    void drawTrail() const;
    void drawBody(bool rotateSprite) const;
    void drawLabel(bool rotateSprite, bool selected) const;
    void drawDebug() const;
    void setAura(Color color, float seconds);
    void startSpawnEffect();
    void markEliminated();
    Vector2 headPosition(bool rotateSprite) const;   // top of the sprite (for badges)

    // ----- Getters / setters --------------------------------------------------------
    void setIdentity(int newId, const char* newName, int generation);
    void setParents(const char* text);
    int  getId() const { return id; }
    const char* getName() const { return name; }
    const char* getParents() const { return parents; }
    int  getBornGeneration() const { return bornGeneration; }
    Species getSpecies() const { return species; }
    Vector2 getPosition() const { return position; }
    Vector2 getVelocity() const { return velocity; }
    float getMaxSpeed() const { return maxSpeed; }
    void setPosition(Vector2 p) { position = p; }
    int  getFoodThisRound() const { return foodThisRound; }
    int  getFoodTotal() const { return foodTotal; }
    int  getLevel() const;                 // total number of evolutions across all genes
    int  getRoundsSurvived() const { return roundsSurvived; }
    int  getWins() const { return wins; }
    void addWin() { wins++; }
    bool isEliminated() const { return eliminated; }
    const char* getState() const { return state; }
    const std::vector<Gene>& getGenes() const { return genes; }

protected:
    void drawSprite(Rectangle dest, Vector2 origin, float rotation, bool flip, Color tint) const;
    void spriteTransform(bool rotateSprite, Rectangle& dest, Vector2& origin, float& rotation) const;
    float visualScale() const;

    // identity
    int id;
    char name[8];
    char parents[32];
    int bornGeneration;
    Species species;

    // physics (from Part 1)
    Vector2 position;
    Vector2 velocity;
    Vector2 acceleration;
    float maxSpeed;
    float maxForce;
    float heading;          // direction of travel in radians

    // evolution and score
    std::vector<Gene> genes;
    int foodThisRound;
    int foodTotal;
    int roundsSurvived;
    int wins;
    const char* state;      // what the brain is doing right now (shown in the inspector)
    float wanderAngle;      // Reynolds wander: where the target sits on the wander circle

    // looks and animation
    Texture2D texture;
    float facing;           // -1 = facing left, +1 = facing right (smoothly animated)
    float targetFacing;
    float lean;             // upright sprite leans into its movement (degrees)
    float walkPhase;        // drives the walking bob
    float eatFlash;         // white flash when eating
    float auraTime;
    float auraMax;
    Color auraColor;
    float spawnTime;        // seconds since spawn (pop-in animation)
    float dissolve;         // 0..1 when eliminated
    float animTime;
    bool  eliminated;

    static const int TRAIL_LENGTH = 26;
    Vector2 trail[TRAIL_LENGTH];
    int trailCount;
    int trailHead;
    int trailTick;

    // steering vectors kept for the TAB debug view
    Vector2 debugDesired;
    Vector2 debugSteer;
    Vector2 debugWanderCenter;
    Vector2 debugWanderTarget;
    bool debugHasWander;
};
