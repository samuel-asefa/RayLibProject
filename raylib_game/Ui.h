#pragma once
// =============================================================================
//  Ui.h  -  small drawing helpers for text, panels and buttons.
// =============================================================================
#include "Config.h"

// Mouse state in canvas coordinates (already corrected for window scaling)
struct UiInput {
    Vector2 mouse;
    bool clicked;
    bool rightClicked;
};

namespace ui {
    extern Font font;
    bool  loadFont(const char* path);
    void  unloadFont();
    float measure(const char* text, float size);
    void  text(const char* text, float x, float y, float size, Color color);
    void  textCentered(const char* text, float centerX, float y, float size, Color color);
    void  textRight(const char* text, float rightX, float y, float size, Color color);
    void  textSpaced(const char* text, float x, float y, float size, float spacing, Color color);
    int   wrapText(const char* text, float x, float y, float width, float size, float lineHeight, Color color, int maxLines);
    void  roundRect(Rectangle r, float radius, Color color);
    void  roundRectLines(Rectangle r, float radius, float thickness, Color color);
    void  panel(Rectangle r);
    bool  button(Rectangle r, const char* label, const UiInput& input, bool primary, Color accent);
    float chip(float x, float y, const char* label, Color color, bool filled);
    void  triangle(Vector2 a, Vector2 b, Vector2 c, Color color);
    void  fillConvex(const Vector2* points, int count, Color color);
    void  dashedLine(Vector2 a, Vector2 b, float dash, float gap, float thickness, Color color);
    void  ring(Vector2 center, float radius, float thickness, Color color);
    void  arc(Vector2 center, float radius, float thickness, float fraction, Color color);
}
