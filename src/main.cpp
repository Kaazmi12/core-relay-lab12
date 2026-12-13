// Core Relay - raylib interface (Tasks 7-9). All mission rules live in sim.cpp.
#include "raylib.h"
#include "sim.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

using namespace relay;

namespace {

const int kScreenW = 1280, kScreenH = 760;
const int kBoardX = 50, kBoardY = 110, kBoardMax = 600;
const int kPanelX = 690;

const Color kRobotColor[RobotCount] = {{230, 126, 34, 255}, {142, 68, 173, 255}, {41, 128, 185, 255}};
const char* kRobotLetter[RobotCount] = {"E", "S", "R"};

enum class Mode { Planning, Running, Paused, Ended };

struct Button {
    Rectangle box;
    std::string label;
};

struct App {
    Level level = trainingLevel();
    std::string levelName = "Fixed training map";
    Plans plans = trainingPlan();
    Plans generatedWin{};
    bool haveGeneratedWin = false;
    Simulation sim;
    Mode mode = Mode::Planning;
    float timer = 0.0f;
    int selected = -1;
    std::string seedText = "2026";
    bool seedActive = false;
    bool forceReject = false;
    std::string message = "Click a robot, then click destination tiles to plan its route.";
    std::deque<std::string> events;

    int tile() const { return std::min(kBoardMax / colsOf(level), kBoardMax / rowsOf(level)); }
};

// ------------------------------------------------------------------ helpers
Rectangle tileRect(const App& app, Cell c) {
    int t = app.tile();
    return Rectangle{(float)(kBoardX + c.col * t), (float)(kBoardY + c.row * t), (float)t, (float)t};
}

Vector2 tileCenter(const App& app, Cell c) {
    Rectangle r = tileRect(app, c);
    return Vector2{r.x + r.width / 2, r.y + r.height / 2};
}

// Converts a click into a board cell. Returns false when the click is outside the board.
bool cellAtMouse(const App& app, Cell& out) {
    Vector2 m = GetMousePosition();
    int t = app.tile();
    float w = (float)(colsOf(app.level) * t), h = (float)(rowsOf(app.level) * t);
    if (m.x < kBoardX || m.y < kBoardY || m.x >= kBoardX + w || m.y >= kBoardY + h) return false;
    out.col = (int)((m.x - kBoardX) / t);    // subtract origin, divide by tile size, round down
    out.row = (int)((m.y - kBoardY) / t);
    return true;
}

bool hovered(const Button& b) { return CheckCollisionPointRec(GetMousePosition(), b.box); }
bool pressed(const Button& b, bool enabled = true) {
    return enabled && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hovered(b);
}

void drawButton(const Button& b, bool enabled = true, bool active = false) {
    Color fill = !enabled ? Color{235, 235, 235, 255}
                 : active ? Color{120, 190, 240, 255}
                 : hovered(b) ? Color{210, 225, 240, 255}
                              : Color{245, 245, 245, 255};
    DrawRectangleRec(b.box, fill);
    DrawRectangleLinesEx(b.box, 2, enabled ? DARKGRAY : LIGHTGRAY);
    int w = MeasureText(b.label.c_str(), 18);
    DrawText(b.label.c_str(), (int)(b.box.x + (b.box.width - w) / 2), (int)(b.box.y + (b.box.height - 18) / 2),
             18, enabled ? BLACK : GRAY);
}

void addEvent(App& app, const std::string& line) {
    app.events.push_back(line);
    while (app.events.size() > 13) app.events.pop_front();
}

void pullEvents(App& app) {
    for (const auto& e : app.sim.takeNewEvents()) {
        std::printf("%s\n", e.c_str());           // same trace as the console version
        if (e.find("STATE") == std::string::npos) addEvent(app, e);
    }
    std::fflush(stdout);
}

// Planning view: the simulation sits at tick 0 with the current editable plans.
void backToPlanning(App& app) {
    app.sim.start(app.level, app.plans);
    app.sim.takeNewEvents();
    app.mode = Mode::Planning;
    app.timer = 0.0f;
}

void loadLevel(App& app, const Level& level, const std::string& name, const Plans& plans) {
    app.level = level;
    app.levelName = name;
    app.plans = plans;                             // switching levels clears the old plans
    app.selected = -1;
    app.events.clear();
    backToPlanning(app);
}

void beginRun(App& app) {
    app.sim.start(app.level, app.plans);           // rebuild the queues from the editable lists
    app.sim.takeNewEvents();
    std::printf("=== Run started on %s ===\nTick 0 | %s\n", app.levelName.c_str(), app.sim.stateLine().c_str());
    app.events.clear();
    addEvent(app, "Tick 0 | run started");
}

void doTick(App& app) {
    ReplayResult r = app.sim.stepTick();
    pullEvents(app);
    if (r != ReplayResult::Running) {
        app.mode = Mode::Ended;
        app.message = r == ReplayResult::Delivered
                          ? "Core delivered on tick " + std::to_string(app.sim.tick) + "!"
                          : "Mission failed - press Reset, edit the plans and try again.";
    }
}

std::string joinPlan(const std::vector<Plans::Command>& cmds, int maxChars) {
    std::string s;
    for (size_t i = 0; i < cmds.size(); ++i) s += (i ? " " : "") + commandName(cmds[i]);
    if (s.empty()) s = "(empty)";
    if ((int)s.size() > maxChars) s = s.substr(0, maxChars - 3) + "...";
    return s;
}

std::vector<Plans::Command> remainingQueue(const Simulation& sim, int robot) {
    std::vector<Plans::Command> out;
    auto copy = sim.queues[robot];
    while (!copy.empty()) {
        out.push_back(copy.front());
        copy.pop();
    }
    return out;
}

// ------------------------------------------------------------------ drawing
void drawLabel(const App& app, Cell c, const char* text, Color color) {
    Rectangle r = tileRect(app, c);
    int size = std::max(10, app.tile() / 7);
    while (size > 10 && MeasureText(text, size) > r.width - 6) --size;   // keep label inside tile
    int w = MeasureText(text, size);
    DrawText(text, (int)(r.x + (r.width - w) / 2), (int)(r.y + 4), size, color);
}

void drawBoard(const App& app) {
    const Simulation& sim = app.sim;
    const Level& lv = app.level;
    int t = app.tile();

    for (int c = 0; c < colsOf(lv); ++c) {
        char letter[2] = {(char)('A' + c), 0};
        DrawText(letter, kBoardX + c * t + t / 2 - 6, kBoardY - 26, 22, DARKGRAY);
    }
    for (int r = 0; r < rowsOf(lv); ++r)
        DrawText(TextFormat("%d", r + 1), kBoardX - 28, kBoardY + r * t + t / 2 - 11, 22, DARKGRAY);

    for (int r = 0; r < rowsOf(lv); ++r) {
        for (int c = 0; c < colsOf(lv); ++c) {
            Cell cell{r, c};
            Rectangle rect = tileRect(app, cell);
            Color fill = isWall(lv, cell) ? Color{55, 58, 68, 255} : Color{238, 234, 222, 255};
            if (cell == lv.plate) fill = Color{247, 214, 120, 255};
            if (cell == lv.switchTile) fill = Color{206, 178, 232, 255};
            if (cell == lv.exit) fill = Color{156, 222, 156, 255};
            if (cell == lv.cartParking) fill = Color{214, 206, 190, 255};
            if (cell == lv.gate) fill = sim.gateOpen ? Color{190, 240, 190, 255} : Color{196, 64, 64, 255};
            DrawRectangleRec(rect, fill);
            DrawRectangleLinesEx(rect, 1, Color{150, 150, 150, 255});

            if (cell == lv.plate) drawLabel(app, cell, "PLATE", DARKBROWN);
            if (cell == lv.switchTile) drawLabel(app, cell, "SWITCH", DARKPURPLE);
            if (cell == lv.exit) drawLabel(app, cell, "EXIT", DARKGREEN);
            if (cell == lv.cartParking) drawLabel(app, cell, "PARKING", DARKBROWN);
            if (cell == lv.gate) {
                if (!sim.gateOpen)
                    for (int i = 1; i <= 3; ++i)
                        DrawRectangle((int)(rect.x + rect.width * i / 4 - 3), (int)rect.y + 4, 6,
                                      (int)rect.height - 8, Color{110, 20, 20, 255});
                drawLabel(app, cell, sim.gateOpen ? "GATE OPEN" : "GATE CLOSED", sim.gateOpen ? DARKGREEN : WHITE);
            }
        }
    }

    // Core on the floor (until collected)
    if (!sim.carryingCore) {
        Vector2 p = tileCenter(app, lv.core);
        DrawPoly(p, 4, t * 0.22f, 0, GOLD);
        DrawPolyLines(p, 4, t * 0.22f, 0, ORANGE);
        drawLabel(app, lv.core, "CORE", DARKBROWN);
    }

    // Hover highlight
    Cell hover;
    if (cellAtMouse(app, hover)) DrawRectangleLinesEx(tileRect(app, hover), 3, Color{80, 160, 255, 180});

    // Planned / remaining routes
    for (int r = 0; r < RobotCount; ++r) {
        std::vector<Plans::Command> cmds =
            app.mode == Mode::Planning ? planOf(app.plans, r) : remainingQueue(sim, r);
        Cell cur = sim.robots[r];
        float off = (r - 1) * t * 0.08f;
        int step = 0;
        for (const auto& cmd : cmds) {
            ++step;
            if (!cmd) continue;
            Vector2 a = tileCenter(app, cur), b = tileCenter(app, *cmd);
            a.x += off; a.y += off; b.x += off; b.y += off;
            DrawLineEx(a, b, 4, Fade(kRobotColor[r], 0.75f));
            DrawCircleV(b, 7, kRobotColor[r]);
            cur = *cmd;
        }
    }

    // Cart
    {
        Rectangle rc = tileRect(app, sim.cart);
        Rectangle body{rc.x + t * 0.18f, rc.y + t * 0.40f, t * 0.64f, t * 0.36f};
        DrawRectangleRounded(body, 0.3f, 6, sim.cartFrozen ? Color{120, 170, 220, 255} : Color{139, 90, 43, 255});
        DrawCircle((int)(body.x + body.width * 0.2f), (int)(body.y + body.height), t * 0.06f, BLACK);
        DrawCircle((int)(body.x + body.width * 0.8f), (int)(body.y + body.height), t * 0.06f, BLACK);
        const char* tag = sim.cartFrozen ? "FROZEN" : "MOVING";
        int size = std::max(10, t / 8);
        DrawText(tag, (int)(body.x + (body.width - MeasureText(tag, size)) / 2),
                 (int)(body.y + (body.height - size) / 2), size, WHITE);
    }

    // Robots
    for (int r = 0; r < RobotCount; ++r) {
        Vector2 p = tileCenter(app, sim.robots[r]);
        float radius = t * 0.28f;
        if (r == app.selected) DrawCircleV(p, radius + 8, YELLOW);
        if (r == Runner && sim.carryingCore) DrawCircleV(p, radius + 5, GOLD);
        DrawCircleV(p, radius, kRobotColor[r]);
        DrawCircleLines((int)p.x, (int)p.y, radius, BLACK);
        int size = (int)(radius * 1.1f);
        DrawText(kRobotLetter[r], (int)(p.x - MeasureText(kRobotLetter[r], size) / 2), (int)(p.y - size / 2), size, WHITE);
        if (r == Runner && sim.carryingCore) DrawPoly({p.x + radius * 0.8f, p.y - radius * 0.8f}, 4, t * 0.09f, 0, GOLD);
    }

    // Blocked destinations this tick
    for (int r = 0; r < RobotCount; ++r) {
        const BlockedMove& b = sim.blocked[r];
        if (!b.active || !inBounds(lv, b.target)) continue;
        Rectangle rect = tileRect(app, b.target);
        DrawRectangleLinesEx(rect, 6, RED);
        DrawLineEx({rect.x + 8, rect.y + 8}, {rect.x + rect.width - 8, rect.y + rect.height - 8}, 4, RED);
        DrawLineEx({rect.x + rect.width - 8, rect.y + 8}, {rect.x + 8, rect.y + rect.height - 8}, 4, RED);
    }
}

} // namespace

int main(int argc, char** argv) {
    InitWindow(kScreenW, kScreenH, "Core Relay");
    SetTargetFPS(60);

    App app;
    backToPlanning(app);

    // Optional demo start states used for report screenshots:
    //   core_relay --demo blocked   broken Engineer plan, stepped to the blocked tick
    //   core_relay --demo win       generated seed 42 with its winning replay, run to delivery
    std::string demo = argc > 2 && std::string(argv[1]) == "--demo" ? argv[2] : "";
    if (demo == "blocked") {
        app.plans.engineer = {Cell{1, 1}, Cell{1, 0}};
        backToPlanning(app);
        beginRun(app);
        app.mode = Mode::Paused;
        doTick(app);
        doTick(app);
        app.message = "Broken plan stepped to tick 2: Runner blocked by the closed gate.";
    } else if (demo == "win") {
        GenerationResult g = generateLevel(42);
        for (const auto& l : g.log) std::printf("%s\n", l.c_str());
        if (g.ok) {
            app.seedText = "42";
            app.generatedWin = g.winningPlans;
            app.haveGeneratedWin = true;
            loadLevel(app, g.level, "Generated seed 42 (attempt " + std::to_string(g.acceptedAttempt) + ")",
                      g.winningPlans);
            beginRun(app);
            app.mode = Mode::Paused;
            while (app.mode == Mode::Paused) doTick(app);
        }
    }

    const int bx = kPanelX, bw = 132, bh = 40, gap = 10;
    Button fixedBtn{{(float)bx, 20, 150, (float)bh}, "Fixed map"};
    Button seedBox{{(float)bx + 160, 20, 140, (float)bh}, ""};
    Button genBtn{{(float)bx + 310, 20, 130, (float)bh}, "Generate"};
    Button forceBtn{{(float)bx + 450, 20, 130, (float)bh}, "Force reject"};
    Button runBtn{{(float)bx, 70, (float)bw, (float)bh}, "Run"};
    Button pauseBtn{{(float)bx + (bw + gap), 70, (float)bw, (float)bh}, "Pause"};
    Button stepBtn{{(float)bx + 2 * (bw + gap), 70, (float)bw, (float)bh}, "Step"};
    Button resetBtn{{(float)bx + 3 * (bw + gap), 70, (float)bw, (float)bh}, "Reset"};
    Button waitBtn{{(float)bx, 120, (float)bw, (float)bh}, "Wait"};
    Button clearBtn{{(float)bx + (bw + gap), 120, (float)bw, (float)bh}, "Clear Plan"};
    Button sampleBtn{{(float)bx + 2 * (bw + gap), 120, (float)bw, (float)bh}, "Sample plan"};
    Button brokenBtn{{(float)bx + 3 * (bw + gap), 120, (float)bw, (float)bh}, "Broken plan"};

    while (!WindowShouldClose()) {
        const bool planning = app.mode == Mode::Planning;
        const bool onFixed = app.levelName.rfind("Fixed", 0) == 0;

        // ------------------------------------------------------------ input
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) app.seedActive = hovered(seedBox);
        if (app.seedActive) {
            for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed())
                if (ch >= '0' && ch <= '9' && app.seedText.size() < 9) app.seedText.push_back((char)ch);
            if (IsKeyPressed(KEY_BACKSPACE) && !app.seedText.empty()) app.seedText.pop_back();
        }

        if (pressed(fixedBtn)) {
            loadLevel(app, trainingLevel(), "Fixed training map", trainingPlan());
            app.haveGeneratedWin = false;
            app.message = "Fixed map loaded with the sample plan.";
        }
        if (pressed(forceBtn)) app.forceReject = !app.forceReject;
        if (pressed(genBtn) && !app.seedText.empty()) {
            unsigned seed = (unsigned)std::strtoul(app.seedText.c_str(), nullptr, 10);
            GenerationResult g = generateLevel(seed, app.forceReject);
            for (const auto& l : g.log) std::printf("%s\n", l.c_str());
            if (g.ok) {
                std::printf("Seed %u accepted on attempt %d (winning replay delivers on tick %d)\n", seed,
                            g.acceptedAttempt, g.deliveryTick);
                app.generatedWin = g.winningPlans;
                app.haveGeneratedWin = true;
                loadLevel(app, g.level, "Generated seed " + std::to_string(seed) + " (attempt " +
                                            std::to_string(g.acceptedAttempt) + ")", Plans{});
                app.message = "Seed " + std::to_string(seed) + " accepted on attempt " +
                              std::to_string(g.acceptedAttempt) + ". Plan routes, or press Sample plan for the winning replay.";
            } else {
                loadLevel(app, trainingLevel(), "Fixed training map", trainingPlan());
                app.haveGeneratedWin = false;
                app.message = "Generation failed after " + std::to_string(g.attemptsUsed) +
                              " attempts - fixed map loaded instead.";
            }
            std::fflush(stdout);
        }

        if (pressed(runBtn, app.mode != Mode::Running && app.mode != Mode::Ended)) {
            if (app.mode == Mode::Planning) beginRun(app);
            app.mode = Mode::Running;
            app.selected = -1;
            app.message = "Running...";
        }
        if (pressed(pauseBtn, app.mode == Mode::Running)) {
            app.mode = Mode::Paused;
            app.message = "Paused at tick " + std::to_string(app.sim.tick) + ".";
        }
        if (pressed(stepBtn, app.mode == Mode::Planning || app.mode == Mode::Paused)) {
            if (app.mode == Mode::Planning) beginRun(app);
            app.mode = Mode::Paused;
            app.selected = -1;
            doTick(app);
            if (app.mode == Mode::Paused) app.message = "Stepped to tick " + std::to_string(app.sim.tick) + ".";
        }
        if (pressed(resetBtn)) {
            backToPlanning(app);
            app.events.clear();
            app.message = "Reset - back to planning on the same map.";
            std::printf("=== Reset ===\n");
        }
        if (pressed(waitBtn, planning && app.selected >= 0)) {
            appendWait(app.plans, app.selected);
            backToPlanning(app);
            app.message = std::string(robotName(app.selected)) + ": Wait appended.";
        }
        if (pressed(clearBtn, planning && app.selected >= 0)) {
            clearPlan(app.plans, app.selected);
            backToPlanning(app);
            app.message = std::string(robotName(app.selected)) + ": plan cleared.";
        }
        if (pressed(sampleBtn, planning && (onFixed || app.haveGeneratedWin))) {
            app.plans = onFixed ? trainingPlan() : app.generatedWin;
            backToPlanning(app);
            app.message = onFixed ? "Sample (successful) plan loaded." : "Generated winning replay loaded.";
        }
        if (pressed(brokenBtn, planning && onFixed)) {
            app.plans = trainingPlan();
            app.plans.engineer = {Cell{1, 1}, Cell{1, 0}};
            backToPlanning(app);
            app.message = "Broken plan loaded: Engineer has no waits.";
        }

        // Board clicks: select a robot, or append a route for the selected robot.
        Cell clickedCell;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && cellAtMouse(app, clickedCell)) {
            if (!planning) {
                app.message = "Press Reset to edit plans.";
            } else {
                int robotHere = -1;
                for (int r = 0; r < RobotCount; ++r)
                    if (app.sim.robots[r] == clickedCell) robotHere = r;
                if (robotHere >= 0 && robotHere != app.selected) {
                    app.selected = robotHere;
                    app.message = std::string(robotName(robotHere)) + " selected. Click destination tiles.";
                } else if (app.selected >= 0) {
                    std::string msg;
                    appendWaypoint(app.level, app.plans, app.selected, clickedCell, msg);
                    backToPlanning(app);
                    app.message = msg;
                    std::printf("%s\n", msg.c_str());
                    std::fflush(stdout);
                } else {
                    app.message = "Select a robot first.";
                }
            }
        }

        // ------------------------------------------------------------ update
        if (app.mode == Mode::Running) {
            app.timer += GetFrameTime();
            while (app.timer >= 0.5f && app.mode == Mode::Running) {
                app.timer -= 0.5f;
                doTick(app);
            }
        }

        // ------------------------------------------------------------ draw
        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawText("Core Relay", kBoardX - 28, 18, 34, DARKGRAY);
        DrawText(app.levelName.c_str(), kBoardX - 28, 58, 20, GRAY);
        drawBoard(app);

        drawButton(fixedBtn);
        drawButton(seedBox, true, app.seedActive);
        DrawText(("Seed: " + app.seedText + (app.seedActive && ((int)(GetTime() * 2) % 2) ? "|" : "")).c_str(),
                 (int)seedBox.box.x + 10, (int)seedBox.box.y + 11, 18, BLACK);
        drawButton(genBtn);
        drawButton(forceBtn, true, app.forceReject);
        drawButton(runBtn, app.mode != Mode::Running && app.mode != Mode::Ended, app.mode == Mode::Running);
        drawButton(pauseBtn, app.mode == Mode::Running, app.mode == Mode::Paused);
        drawButton(stepBtn, app.mode == Mode::Planning || app.mode == Mode::Paused);
        drawButton(resetBtn);
        drawButton(waitBtn, planning && app.selected >= 0);
        drawButton(clearBtn, planning && app.selected >= 0);
        drawButton(sampleBtn, planning && (onFixed || app.haveGeneratedWin));
        drawButton(brokenBtn, planning && onFixed);

        // Status
        const char* modeText = app.mode == Mode::Planning ? "PLANNING"
                               : app.mode == Mode::Running ? "RUNNING"
                               : app.mode == Mode::Paused  ? "PAUSED"
                                                           : "ENDED";
        int y = 178;
        DrawText(TextFormat("Tick %d / %d", app.sim.tick, tickLimit), bx, y, 28, BLACK);
        DrawText(modeText, bx + 200, y + 4, 22, app.mode == Mode::Running ? DARKGREEN : MAROON);
        const char* outcome = app.sim.result == ReplayResult::Delivered ? "Outcome: DELIVERED"
                              : app.sim.result == ReplayResult::Failed  ? "Outcome: FAILED"
                                                                        : "Outcome: in progress";
        DrawText(outcome, bx + 330, y + 4, 22,
                 app.sim.result == ReplayResult::Delivered ? DARKGREEN
                 : app.sim.result == ReplayResult::Failed  ? RED
                                                           : DARKGRAY);
        y += 38;
        DrawText(TextFormat("Gate: %s   Cart: %s   Core: %s", app.sim.gateOpen ? "open" : "closed",
                            app.sim.cartFrozen ? "frozen" : "moving",
                            app.sim.carryingCore ? "carried by Runner" : "on floor"),
                 bx, y, 18, DARKGRAY);

        // One row per robot: plan / remaining queue, next command, blocked reason
        y += 30;
        for (int r = 0; r < RobotCount; ++r) {
            Rectangle row{(float)bx, (float)y, 560, 52};
            DrawRectangleRec(row, r == app.selected ? Color{255, 249, 196, 255} : Color{246, 246, 246, 255});
            DrawRectangleLinesEx(row, 1, LIGHTGRAY);
            DrawCircle(bx + 18, y + 26, 12, kRobotColor[r]);
            DrawText(robotName(r), bx + 38, y + 6, 18, BLACK);
            DrawText(TextFormat("at %s", cellName(app.sim.robots[r]).c_str()), bx + 140, y + 6, 18, DARKGRAY);
            std::string next = app.mode == Mode::Planning ? "" : "next: " + app.sim.nextCommand(r);
            DrawText(next.c_str(), bx + 230, y + 6, 18, DARKBLUE);
            if (app.sim.blocked[r].active)
                DrawText(TextFormat("BLOCKED: %s by %s", cellName(app.sim.blocked[r].target).c_str(),
                                    app.sim.blocked[r].reason.c_str()),
                         bx + 340, y + 6, 16, RED);
            auto cmds = app.mode == Mode::Planning ? planOf(app.plans, r) : remainingQueue(app.sim, r);
            DrawText((std::string(app.mode == Mode::Planning ? "plan: " : "queue: ") + joinPlan(cmds, 52)).c_str(),
                     bx + 38, y + 30, 16, GRAY);
            y += 58;
        }

        // Message and recent events
        y += 4;
        DrawText(app.message.c_str(), bx, y, 17, MAROON);
        y += 28;
        DrawText("Recent events", bx, y, 20, BLACK);
        y += 26;
        DrawRectangle(bx, y, 570, kScreenH - y - 15, Color{248, 248, 248, 255});
        DrawRectangleLines(bx, y, 570, kScreenH - y - 15, LIGHTGRAY);
        int ey = y + 6;
        for (const auto& e : app.events) {
            Color col = e.find("blocked") != std::string::npos ? RED
                        : (e.find("COMPLETE") != std::string::npos ? DARKGREEN : DARKGRAY);
            DrawText(e.c_str(), bx + 8, ey, 15, col);
            ey += 19;
        }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
