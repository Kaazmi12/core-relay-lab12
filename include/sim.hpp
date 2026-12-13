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

} // namespace relay
