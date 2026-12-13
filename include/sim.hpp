#pragma once
// Core Relay simulation: routing (BFS), command queues, ticks and maze generation.
// Nothing in this file depends on raylib, so the console checks and the window
// both run exactly the same rules.

#include "relay_support.hpp"

#include <optional>
#include <queue>
#include <random>
#include <string>
#include <vector>

namespace relay {

enum Robot { Engineer = 0, Scout = 1, Runner = 2, RobotCount = 3 };

const char* robotName(int robot);
std::string cellName(Cell c);                 // {2,0} -> "A3"
std::string commandName(const Plans::Command& cmd);

// ---------- Task 1: board queries and BFS ----------
int rowsOf(const Level& level);
int colsOf(const Level& level);
bool inBounds(const Level& level, Cell c);
bool isWall(const Level& level, Cell c);

// BFS route from start to goal. Neighbours are examined up, right, down, left.
// The returned route omits start and ends at goal. Planning ignores the gate state
// and moving occupants unless gateBlocked is true (used by generation checks).
std::optional<std::vector<Cell>> findPath(const Level& level, Cell start, Cell goal,
                                          bool gateBlocked = false);

// BFS distance to every floor tile (-1 = unreachable).
std::vector<std::vector<int>> bfsDistances(const Level& level, Cell start, bool gateBlocked = false);
// Floor tiles reachable from start, in BFS order.
std::vector<Cell> bfsReachable(const Level& level, Cell start, bool gateBlocked = false);

std::vector<std::string> renderLevel(const Level& level);   // ASCII board for console output

// ---------- Task 2: editable plans ----------
std::vector<Plans::Command>& planOf(Plans& plans, int robot);
const std::vector<Plans::Command>& planOf(const Plans& plans, int robot);
Cell startOf(const Level& level, int robot);
Cell plannedEndpoint(const Level& level, const Plans& plans, int robot);

// Appends a BFS route from the robot's planned endpoint. Returns false (plan untouched)
// for a wall, out-of-bounds or unreachable waypoint. message explains the outcome.
bool appendWaypoint(const Level& level, Plans& plans, int robot, Cell dest, std::string& message);
void appendWait(Plans& plans, int robot);
void clearPlan(Plans& plans, int robot);

// ---------- Tasks 2-3: execution ----------
struct BlockedMove {
    bool active = false;
    Cell target{0, 0};
    std::string reason;
};

class Simulation {
public:
    // Fresh state from a level and copies of the plans (rebuilds the FIFO queues).
    void start(const Level& level, const Plans& plans);
    // Restore the initial level, tick 0, empty history; queues rebuilt from the same plans.
    void reset();
    // Advance exactly one tick. Order: Engineer, Scout, Runner, cart.
    ReplayResult stepTick();

    std::string nextCommand(int robot) const;      // front of queue, for display
    std::string stateLine() const;                 // positions, gate, core, result
    std::vector<std::string> takeNewEvents();      // events since the last call

    // State (read-only for the UI)
    Level level;
    Plans plans;
    Cell robots[RobotCount]{};
    Cell cart{0, 0};
    bool cartFrozen = false;
    bool gateOpen = false;
    bool carryingCore = false;
    int tick = 0;
    ReplayResult result = ReplayResult::Running;
    std::queue<Plans::Command> queues[RobotCount];
    BlockedMove blocked[RobotCount];
    std::vector<std::string> history;              // full event log of this run

private:
    void log(const std::string& line);
    std::string blockReason(int robot, Cell to) const;
    std::string occupantAt(Cell c, int ignoreRobot) const;
    void actRobot(int robot);
    void moveCart();
    size_t reported_ = 0;
};

// ---------- Task 5: maze ----------
struct MazeStats {
    int visitedRooms = 0;
    int carvedPassages = 0;
    int reachableFloor = 0;
};
std::vector<std::string> carveMaze(std::mt19937& rng, MazeStats& stats);

// ---------- Task 6: generation ----------
struct GenerationResult {
    bool ok = false;
    unsigned seed = 0;
    int acceptedAttempt = 0;     // 1-based attempt number that was accepted
    int attemptsUsed = 0;
    Level level{};
    Plans winningPlans{};
    int deliveryTick = 0;
    MazeStats stats{};
    std::vector<std::string> log;
};

inline constexpr int maxGenerationAttempts = 100;
GenerationResult generateLevel(unsigned seed, bool forceReject = false,
                               int maxAttempts = maxGenerationAttempts);
bool sameLayout(const Level& a, const Level& b);

} // namespace relay
