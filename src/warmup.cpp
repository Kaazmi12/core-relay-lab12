// Raylib warm-up: 5 x 5 practice grid, tile selection, and Step / Run / Pause playback.
#include "raylib.h"

#include <cstdio>

namespace {
const int kRows = 5, kCols = 5, kTile = 80;
const int kOriginX = 40, kOriginY = 90;

struct Button {
    Rectangle box;
    const char* label;
};

bool clicked(const Button& b) {
    return IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), b.box);
}

void drawButton(const Button& b, bool active) {
    bool hover = CheckCollisionPointRec(GetMousePosition(), b.box);
    DrawRectangleRec(b.box, active ? SKYBLUE : hover ? LIGHTGRAY : Color{225, 225, 225, 255});
    DrawRectangleLinesEx(b.box, 2, DARKGRAY);
    int w = MeasureText(b.label, 20);
    DrawText(b.label, (int)(b.box.x + (b.box.width - w) / 2), (int)(b.box.y + 10), 20, BLACK);
}
} // namespace

int main() {
    InitWindow(960, 640, "Core Relay - raylib warm-up");
    SetTargetFPS(60);

    int tick = 0;
    int selRow = -1, selCol = -1;
    bool running = false;
    float timer = 0.0f;

    const Button stepBtn{{520, 120, 140, 44}, "Step"};
    const Button runBtn{{520, 180, 140, 44}, "Run"};
    const Button pauseBtn{{520, 240, 140, 44}, "Pause"};

    while (!WindowShouldClose()) {
        // ---- input ----
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Vector2 m = GetMousePosition();
            bool inside = m.x >= kOriginX && m.x < kOriginX + kCols * kTile &&
                          m.y >= kOriginY && m.y < kOriginY + kRows * kTile;
            if (inside) {                                   // subtract origin, divide, round down
                selCol = (int)((m.x - kOriginX) / kTile);
                selRow = (int)((m.y - kOriginY) / kTile);
                std::printf("Selected row %d, col %d\n", selRow, selCol);
            }                                               // outside: keep old selection
        }
        if (clicked(runBtn)) running = true;
        if (clicked(pauseBtn)) running = false;
        if (clicked(stepBtn) && !running) ++tick;

        // ---- update ----
        if (running) {
            timer += GetFrameTime();
            while (timer >= 0.5f) {                        // one increment per 0.5 s
                ++tick;
                timer -= 0.5f;
            }
        }

        // ---- draw ----
        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawText(TextFormat("Tick %d", tick), kOriginX, 30, 36, DARKGRAY);
        DrawText(running ? "RUNNING" : "PAUSED", 220, 38, 24, running ? DARKGREEN : MAROON);
        for (int r = 0; r < kRows; ++r)
            for (int c = 0; c < kCols; ++c) {
                int x = kOriginX + c * kTile, y = kOriginY + r * kTile;
                bool sel = r == selRow && c == selCol;
                DrawRectangle(x, y, kTile, kTile, sel ? GOLD : ((r + c) % 2 ? LIGHTGRAY : BEIGE));
                DrawRectangleLines(x, y, kTile, kTile, GRAY);
            }
        drawButton(stepBtn, false);
        drawButton(runBtn, running);
        drawButton(pauseBtn, !running);
        DrawText(selRow < 0 ? "Selected: none" : TextFormat("Selected: row %d, col %d", selRow, selCol),
                 520, 320, 22, DARKGRAY);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
