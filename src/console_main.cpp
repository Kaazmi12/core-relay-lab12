// Console checks for Tasks 1-6. Usage: core_relay_console [task] [seed]
//   task: 1..6 or "all" (default all); seed: generation seed (default 2026)

#include "sim.hpp"

#include <iostream>
#include <string>

using namespace relay;

static void printLines(const std::vector<std::string>& lines) {
    for (const auto& l : lines) std::cout << l << "\n";
}

static void task1() {
    std::cout << "\n================ TASK 1 - Board and BFS route ================\n";
    Level level = trainingLevel();
    printLines(renderLevel(level));
    std::cout << "Board " << rowsOf(level) << " x " << colsOf(level) << ", gate starts closed.\n";

    auto path = findPath(level, Cell{2, 0}, Cell{2, 4});
    std::cout << "findPath(A3, E3): ";
    for (Cell c : *path) std::cout << cellName(c) << " ";
    std::cout << (path->size() == 4 ? "  [checkpoint PASS]" : "  [checkpoint FAIL]") << "\n";

    Plans plans;
    std::string msg;
    appendWaypoint(level, plans, Runner, Cell{2, 4}, msg);
    std::cout << msg << "\n";
    appendWaypoint(level, plans, Runner, Cell{2, 4}, msg);
    std::cout << "Select current endpoint again -> " << msg << "\n";
    appendWaypoint(level, plans, Runner, Cell{1, 2}, msg);
    std::cout << "Waypoint C2 -> " << msg << "\n";
    appendWaypoint(level, plans, Runner, Cell{7, 9}, msg);
    std::cout << "Waypoint J8 -> " << msg << "\n";
    std::cout << "Runner plan now has " << plans.runner.size() << " moves (unchanged by rejections)\n";
}

int main(int argc, char** argv) {
    std::string task = argc > 1 ? argv[1] : "all";
    if (task == "all" || task == "1") task1();
    return 0;
}
