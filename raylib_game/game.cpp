// =============================================================================
//  game.cpp  (GROUP FILE)
//  EVOLUTION ARENA  -  Autonomous Agents Part 2
//
//  Opens the window, loads the pictures, then runs the main loop:
//    1. read the view keys (they never control the agents)
//    2. advance the simulation in fixed 1/60 s steps
//    3. draw the world and the HUD
// =============================================================================
#include "raylib.h"
#include "Config.h"
#include "World.h"
#include "Hud.h"
#include "Sfx.h"
#include <ctime>

// Load an agent picture. If the file is missing, make a simple colored badge
// so the program still runs (and tells you which file to add).
static Texture2D LoadAgentTexture(const char* path, Color color, const char* letter) {
    if (FileExists(path)) {
        Image picture = LoadImage(path);
        ImageAlphaCrop(&picture, 0.05f);                        // trim empty transparent borders
        Texture2D t = LoadTextureFromImage(picture);
        UnloadImage(picture);
        if (t.id > 0) {
            GenTextureMipmaps(&t);                              // keeps big pictures smooth when drawn small
            SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
            return t;
        }
    }
    TraceLog(LOG_WARNING, "Missing %s - using a placeholder picture", path);
    Image img = GenImageColor(128, 128, BLANK);
    ImageDrawCircle(&img, 64, 64, 60, color);
    ImageDrawCircle(&img, 64, 64, 50, Fade(BLACK, 0.35f));
    ImageDrawText(&img, letter, 46, 36, 60, WHITE);
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    return t;
}

// The Hybrid's picture is spliced from both partners' pictures: the left half
// of Agent1Pic joined to the right half of Agent2Pic (same height), with a
// glowing violet seam where they meet. Used when there is no Agent3Pic.png.
static Texture2D MakeHybridTexture(const char* leftPath, const char* rightPath) {
    const int HEIGHT = 512;
    Image left = FileExists(leftPath) ? LoadImage(leftPath) : GenImageColor(256, 256, COLOR_WANDERER);
    Image right = FileExists(rightPath) ? LoadImage(rightPath) : GenImageColor(256, 256, COLOR_SENSOR);
    ImageFormat(&left, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    ImageFormat(&right, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    ImageAlphaCrop(&left, 0.05f);
    ImageAlphaCrop(&right, 0.05f);
    ImageResize(&left, left.width * HEIGHT / left.height, HEIGHT);
    ImageResize(&right, right.width * HEIGHT / right.height, HEIGHT);

    int leftWidth = left.width / 2;
    int rightWidth = right.width - right.width / 2;
    Image spliced = GenImageColor(leftWidth + rightWidth, HEIGHT, BLANK);
    ImageDraw(&spliced, left, { 0, 0, (float)leftWidth, (float)HEIGHT }, { 0, 0, (float)leftWidth, (float)HEIGHT }, WHITE);
    ImageDraw(&spliced, right, { (float)(right.width / 2), 0, (float)rightWidth, (float)HEIGHT },
              { (float)leftWidth, 0, (float)rightWidth, (float)HEIGHT }, WHITE);

    // Seam: tint the pixels along the join violet (only where the picture is solid)
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = leftWidth - 3; x <= leftWidth + 3; x++) {
            Color c = GetImageColor(spliced, x, y);
            if (c.a > 40) ImageDrawPixel(&spliced, x, y, LerpColor(c, COLOR_HYBRID, 0.75f));
        }
    }
    Texture2D t = LoadTextureFromImage(spliced);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    UnloadImage(left);
    UnloadImage(right);
    UnloadImage(spliced);
    return t;
}

int main(void) {
    srand((unsigned int)time(0));

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Evolution Arena - Autonomous Agents Part 2");
    SetWindowMinSize(800, 450);

    // If the monitor is smaller than 1600x900, shrink the window to fit.
    int monitor = GetCurrentMonitor();
    int monitorW = GetMonitorWidth(monitor), monitorH = GetMonitorHeight(monitor);
    if (monitorW > 0 && monitorH > 0 && (monitorW < SCREEN_WIDTH + 40 || monitorH < SCREEN_HEIGHT + 90)) {
        float fit = fminf((monitorW - 40) / (float)SCREEN_WIDTH, (monitorH - 90) / (float)SCREEN_HEIGHT);
        int w = (int)(SCREEN_WIDTH * fit), h = (int)(SCREEN_HEIGHT * fit);
        SetWindowSize(w, h);
        SetWindowPosition((monitorW - w) / 2, (monitorH - h) / 2);
    }
    SetTargetFPS(60);
    InitAudioDevice();
    Sfx::init();

    ui::loadFont("resources/anonymous_pro_bold.ttf");
    Texture2D wandererTexture = LoadAgentTexture("resources/Agent1Pic.png", COLOR_WANDERER, "W");
    Texture2D sensorTexture = LoadAgentTexture("resources/Agent2Pic.png", COLOR_SENSOR, "S");
    Texture2D hybridTexture = FileExists("resources/Agent3Pic.png")
        ? LoadAgentTexture("resources/Agent3Pic.png", COLOR_HYBRID, "H")
        : MakeHybridTexture("resources/Agent1Pic.png", "resources/Agent2Pic.png");

    World* world = new World();
    world->init(wandererTexture, sensorTexture, hybridTexture);

    ViewSettings view;
    float accumulator = 0.0f;
    Camera2D camera;
    camera.offset = { 0.0f, 0.0f };
    camera.target = { 0.0f, 0.0f };
    camera.rotation = 0.0f;
    camera.zoom = 1.0f;

    while (!WindowShouldClose()) {
        float frameTime = fminf(GetFrameTime(), 0.1f);
        view.appTime += frameTime;

        // ---- Fit the 1600x900 canvas into the window (letterboxed) ----
        float scale = fminf(GetScreenWidth() / (float)SCREEN_WIDTH, GetScreenHeight() / (float)SCREEN_HEIGHT);
        Vector2 shake = world->fx.shakeOffset();
        camera.zoom = scale;
        camera.offset = { (GetScreenWidth() - SCREEN_WIDTH * scale) / 2.0f + shake.x * scale,
                          (GetScreenHeight() - SCREEN_HEIGHT * scale) / 2.0f + shake.y * scale };

        // ---- View keys (the agents themselves are never controlled) ----
        if (IsKeyPressed(KEY_SPACE)) view.paused = !view.paused;
        if (IsKeyPressed(KEY_ONE)) view.speed = 1;
        if (IsKeyPressed(KEY_TWO)) view.speed = 2;
        if (IsKeyPressed(KEY_THREE)) view.speed = 4;
        if (IsKeyPressed(KEY_FOUR)) view.speed = 8;
        if (IsKeyPressed(KEY_TAB)) view.showVectors = !view.showVectors;
        if (IsKeyPressed(KEY_V)) view.rotateSprites = !view.rotateSprites;
        if (IsKeyPressed(KEY_H)) view.showHelp = !view.showHelp;
        if (IsKeyPressed(KEY_M)) { view.muted = !view.muted; Sfx::setMuted(view.muted); }
        if (IsKeyPressed(KEY_N)) world->endRoundNow();
        if (IsKeyPressed(KEY_R)) { world->restart(); view.selectedId = -1; }
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Vector2 mouse = GetScreenToWorld2D(GetMousePosition(), camera);
            Player* clicked = world->agentAt(mouse, view.rotateSprites);
            view.selectedId = clicked ? clicked->getId() : -1;
        }

        // ---- Fixed time step: the physics always advances 1/60 s at a time ----
        if (!view.paused) {
            accumulator += frameTime * view.speed;
            int steps = 0;
            while (accumulator >= SIM_DT && steps < 8 * view.speed) {
                world->step();
                accumulator -= SIM_DT;
                steps++;
            }
            if (steps >= 8 * view.speed) accumulator = 0.0f;
        }
        if (view.selectedId >= 0 && !world->findAgent(view.selectedId)) view.selectedId = -1;

        // ---- Draw ----
        BeginDrawing();
        ClearBackground(COLOR_BG);
        BeginMode2D(camera);
        world->draw(view);
        DrawHud(*world, view);
        EndMode2D();
        EndDrawing();
    }

    delete world;
    UnloadTexture(wandererTexture);
    UnloadTexture(sensorTexture);
    UnloadTexture(hybridTexture);
    ui::unloadFont();
    Sfx::shutdown();
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
