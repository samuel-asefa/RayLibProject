#include "Ui.h"
#include <cstring>
#include <cstdio>

namespace ui {

Font font;
static bool customFont = false;

bool loadFont(const char* path) {
    customFont = false;
    font = GetFontDefault();
    if (!path || !FileExists(path)) return false;
    Font loaded = LoadFontEx(path, 64, 0, 0);
    if (loaded.texture.id == 0 || loaded.texture.id == GetFontDefault().texture.id) return false;
    GenTextureMipmaps(&loaded.texture);                       // stays crisp when drawn small
    SetTextureFilter(loaded.texture, TEXTURE_FILTER_TRILINEAR);
    font = loaded;
    customFont = true;
    return true;
}

void unloadFont() {
    if (customFont) UnloadFont(font);
    customFont = false;
}

static float spacingFor(float size) { return customFont ? 0.0f : size / 10.0f; }

float measure(const char* t, float size) { return MeasureTextEx(font, t, size, spacingFor(size)).x; }

void text(const char* t, float x, float y, float size, Color color) {
    DrawTextEx(font, t, Vector2{ x, y }, size, spacingFor(size), color);
}

void textCentered(const char* t, float centerX, float y, float size, Color color) {
    text(t, centerX - measure(t, size) / 2.0f, y, size, color);
}

void textRight(const char* t, float rightX, float y, float size, Color color) {
    text(t, rightX - measure(t, size), y, size, color);
}

void textSpaced(const char* t, float x, float y, float size, float spacing, Color color) {
    DrawTextEx(font, t, Vector2{ x, y }, size, spacing, color);
}

// Word-wraps text into a column. Returns the number of lines drawn.
int wrapText(const char* t, float x, float y, float width, float size, float lineHeight, Color color, int maxLines) {
    char line[256] = "";
    char word[128];
    int lines = 0;
    const char* p = t;
    while (*p && lines < maxLines) {
        int n = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && n < 127) word[n++] = *p++;
        word[n] = '\0';
        if (n == 0) break;
        char attempt[256];
        if (line[0]) snprintf(attempt, sizeof(attempt), "%s %s", line, word);
        else snprintf(attempt, sizeof(attempt), "%s", word);
        if (measure(attempt, size) > width && line[0]) {
            text(line, x, y + lines * lineHeight, size, color);
            lines++;
            snprintf(line, sizeof(line), "%s", word);
        } else {
            snprintf(line, sizeof(line), "%s", attempt);
        }
    }
    if (line[0] && lines < maxLines) { text(line, x, y + lines * lineHeight, size, color); lines++; }
    return lines;
}

static float roundnessFor(Rectangle r, float radius) {
    float m = fminf(r.width, r.height);
    return m <= 0.0f ? 0.0f : Clamp(2.0f * radius / m, 0.0f, 1.0f);
}

void roundRect(Rectangle r, float radius, Color color) {
    if (r.width <= 0.0f || r.height <= 0.0f) return;
    DrawRectangleRounded(r, roundnessFor(r, radius), 8, color);
}

void roundRectLines(Rectangle r, float radius, float thickness, Color color) {
    if (r.width <= 0.0f || r.height <= 0.0f) return;
    DrawRectangleRoundedLines(r, roundnessFor(r, radius), 8, thickness, color);
}

void panel(Rectangle r) {
    roundRect({ r.x + 2, r.y + 3, r.width, r.height }, 8.0f, Fade(BLACK, 0.25f));   // soft drop shadow
    roundRect(r, 8.0f, COL_PANEL);
    roundRectLines(r, 8.0f, 1.0f, COL_PANEL_EDGE);
}

bool button(Rectangle r, const char* label, const UiInput& input, bool primary, Color accent) {
    bool hover = CheckCollisionPointRec(input.mouse, r);
    Color fill = primary ? accent : Color{ 22, 36, 58, 255 };
    if (hover) fill = primary ? LerpColor(accent, WHITE, 0.15f) : Color{ 32, 52, 80, 255 };
    roundRect(r, 6.0f, fill);
    roundRectLines(r, 6.0f, 1.0f, primary ? Fade(WHITE, 0.25f) : COL_PANEL_EDGE);
    float size = r.height > 40.0f ? 20.0f : 16.0f;
    textCentered(label, r.x + r.width / 2.0f, r.y + (r.height - size) / 2.0f, size, primary ? Color{ 10, 20, 34, 255 } : COL_LABEL);
    return hover && input.clicked;
}

float chip(float x, float y, const char* label, Color color, bool filled) {
    float w = measure(label, 13.0f) + 14.0f;
    Rectangle r = { x, y, w, 20.0f };
    if (filled) roundRect(r, 4.0f, color);
    else { roundRect(r, 4.0f, Fade(color, 0.14f)); roundRectLines(r, 4.0f, 1.0f, Fade(color, 0.7f)); }
    text(label, x + 7.0f, y + 3.5f, 13.0f, filled ? Color{ 10, 20, 34, 255 } : color);
    return w;
}

// raylib only fills triangles whose corners run counter-clockwise on screen,
// so check the winding and swap two corners if needed.
void triangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) DrawTriangle(a, c, b, color);
    else DrawTriangle(a, b, c, color);
}

void fillConvex(const Vector2* points, int count, Color color) {
    Vector2 center = { 0, 0 };
    for (int i = 0; i < count; i++) center = Vector2Add(center, points[i]);
    center = Vector2Scale(center, 1.0f / count);
    for (int i = 0; i < count; i++) triangle(center, points[i], points[(i + 1) % count], color);
}

void dashedLine(Vector2 a, Vector2 b, float dash, float gap, float thickness, Color color) {
    Vector2 delta = Vector2Subtract(b, a);
    float length = Vector2Length(delta);
    if (length < 1.0f) return;
    Vector2 dir = Vector2Scale(delta, 1.0f / length);
    for (float s = 0.0f; s < length; s += dash + gap) {
        float e = fminf(s + dash, length);
        DrawLineEx(Vector2Add(a, Vector2Scale(dir, s)), Vector2Add(a, Vector2Scale(dir, e)), thickness, color);
    }
}

void ring(Vector2 center, float radius, float thickness, Color color) {
    DrawRing(center, fmaxf(0.0f, radius - thickness * 0.5f), radius + thickness * 0.5f, 0.0f, 360.0f, 48, color);
}

void arc(Vector2 center, float radius, float thickness, float fraction, Color color) {
    fraction = Clamp(fraction, 0.0f, 1.0f);
    if (fraction <= 0.0f) return;
    DrawRing(center, radius - thickness * 0.5f, radius + thickness * 0.5f, -90.0f, -90.0f + 360.0f * fraction, 36, color);
}

}
