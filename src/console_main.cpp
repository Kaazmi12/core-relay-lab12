// Console checks for Tasks 1-6. Usage: core_relay_console [--compact] [task] [seed]
//   task: 1, 3, 4 (or 4a 4b 4r 4c1 4c2 4c3 4c4), 5, 6 (or 6a 6b) or "all" (default); seed: default 2026
//   --compact hides idle lines ("no orders", frozen cart) so a trace fits on one screen

#include "sim.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

using namespace relay;

static bool gCompact = false;   // --compact: hide idle "no orders" and "frozen" cart lines

static void printLines(const std::vector<std::string>& lines) {
    for (const auto& l : lines) {
        if (gCompact && (l.find("| no orders |") != std::string::npos || l.find("| frozen") != std::string::npos))
            continue;
        std::cout << l << "\n";
    }
}

static void printPlan(const Plans& plans) {
    for (int r = 0; r < RobotCount; ++r) {
        std::cout << "  " << robotName(r) << ": ";
        const auto& p = planOf(plans, r);
        if (p.empty()) std::cout << "(empty)";
        for (size_t i = 0; i < p.size(); ++i) std::cout << (i ? " -> " : "") << commandName(p[i]);
        std::cout << "\n";
    }
}

// Runs a plan to completion and prints the full trace. Returns the result.
static ReplayResult runTrace(const std::string& title, const Level& level, const Plans& plans,
                             Simulation* keep = nullptr) {
    std::cout << "\n--- " << title << " ---\n";
    printPlan(plans);
    Simulation sim;
    sim.start(level, plans);
    std::cout << "Tick 0 | " << sim.stateLine() << "\n";
    while (sim.stepTick() == ReplayResult::Running) {}
    printLines(sim.history);
    std::cout << "Outcome: "
              << (sim.result == ReplayResult::Delivered ? "DELIVERED on tick " : "FAILED at tick ")
              << sim.tick << "\n";
    if (keep) *keep = sim;
    return sim.result;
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

static void task23() {
    std::cout << "\n================ TASKS 2-3 - Queues and one tick at a time ================\n";
    Level level = trainingLevel();
    Plans plans = trainingPlan();
    Simulation sim;
    sim.start(level, plans);
    std::cout << "Tick 0 | " << sim.stateLine() << "\n";
    for (int i = 0; i < 2; ++i) {
        sim.stepTick();
        printLines(sim.takeNewEvents());
        for (int r = 0; r < RobotCount; ++r)
            std::cout << "  queue front " << robotName(r) << ": " << sim.nextCommand(r) << "\n";
    }
    sim.reset();
    std::cout << "After Reset: tick " << sim.tick << ", history " << sim.history.size()
              << " lines, editable Runner plan still " << sim.plans.runner.size() << " commands\n"
              << "Tick 0 | " << sim.stateLine() << "\n";
}

// Task 4 parts: 4 (all), 4a success, 4b broken, 4r repair, 4c1 no Scout, 4c2 late Scout,
// 4c3 wall waypoint, 4c4 reset and repeat.
static void task4(const std::string& part) {
    Level level = trainingLevel();
    auto want = [&](const char* p) { return part == "4" || part == p; };
    if (want("4a")) {
        std::cout << "\n================ TASK 4 - Successful plan ================\n";
        runTrace("Successful plan", level, trainingPlan());
    }
    if (want("4b")) {
        std::cout << "\n================ TASK 4 - Broken plan ================\n";
        Plans broken = trainingPlan();
        broken.engineer = {Cell{1, 1}, Cell{1, 0}};
        std::cout << "Prediction: tick 2 is the first blocked tick; Runner keeps Move C3 at the front.\n";
        runTrace("Broken plan (both Engineer waits removed)", level, broken);
    }
    if (want("4r")) {
        std::cout << "\n================ TASK 4 - Repairing the plan ================\n";
        std::cout << "Fewest Engineer waits that restore success:\n";
        int minimum = -1;
        for (int waits = 0; waits <= 2 && minimum < 0; ++waits) {
            Plans p = trainingPlan();
            p.engineer = {Cell{1, 1}};
            for (int i = 0; i < waits; ++i) p.engineer.push_back(std::nullopt);
            p.engineer.push_back(Cell{1, 0});
            Simulation s;
            s.start(level, p);
            while (s.stepTick() == ReplayResult::Running) {}
            std::cout << "  " << waits << " wait(s): "
                      << (s.result == ReplayResult::Delivered ? "delivered on tick " : "failed at tick ")
                      << s.tick << "\n";
            if (s.result == ReplayResult::Delivered) minimum = waits;
        }
        Plans repaired = trainingPlan();
        repaired.engineer = {Cell{1, 1}, std::nullopt, Cell{1, 0}};
        runTrace("Repaired plan (" + std::to_string(minimum) + " Engineer wait)", level, repaired);
    }
    if (want("4c1")) {
        Plans noScout = trainingPlan();
        noScout.scout.clear();
        runTrace("Check 1: Scout plan cleared (expect E3 blocked on tick 4, win on tick 5)", level, noScout);
    }
    if (want("4c2")) {
        Plans lateScout = trainingPlan();
        lateScout.scout.insert(lateScout.scout.begin(), std::nullopt);
        runTrace("Check 2: Scout delayed one tick (expect cart frozen on E3, failure)", level, lateScout);
    }
    if (want("4c3")) {
        std::cout << "\n--- Check 3: append waypoint C2 to the Runner ---\n";
        Plans withC2 = trainingPlan();
        size_t before = withC2.runner.size();
        std::string msg;
        bool ok = appendWaypoint(level, withC2, Runner, Cell{1, 2}, msg);
        std::cout << msg << "\nAccepted: " << (ok ? "yes" : "no") << ", Runner commands before "
                  << before << " after " << withC2.runner.size() << "\n";
        printPlan(withC2);
    }
    if (want("4c4")) {
        std::cout << "\n--- Check 4: Reset and repeat ---\n";
        Simulation s;
        s.start(level, trainingPlan());
        while (s.stepTick() == ReplayResult::Running) {}
        auto first = s.history;
        int firstTick = s.tick;
        s.reset();
        while (s.stepTick() == ReplayResult::Running) {}
        std::cout << "Run 1: " << first.size() << " events, delivered tick " << firstTick << "\n"
                  << "Run 2: " << s.history.size() << " events, delivered tick " << s.tick << "\n"
                  << "Identical event sequence: " << (first == s.history ? "YES" : "NO") << "\n";
    }
}

static void task5(unsigned seed) {
    std::cout << "\n================ TASK 5 - Seeded iterative DFS maze ================\n";
    std::mt19937 rng(seed);
    MazeStats st;
    auto grid = carveMaze(rng, st);
    std::cout << "Seed " << seed << " first maze:\n";
    for (const auto& row : grid) std::cout << "  " << row << "\n";
    std::cout << "Visited rooms: " << st.visitedRooms << " (need 9)\n"
              << "Carved passages: " << st.carvedPassages << " (need 8)\n"
              << "Floor tiles reachable by BFS: " << st.reachableFloor << " (need 17)\n"
              << ((st.visitedRooms == 9 && st.carvedPassages == 8 && st.reachableFloor == 17)
                      ? "Maze checks PASS\n" : "Maze checks FAIL\n");
}

// Task 6 parts: 6 (all), 6a generation log, board and repeat checks, 6b winning replay trace.
static void task6(unsigned seed, const std::string& part) {
    const bool all = part == "6";
    std::cout << "\n================ TASK 6 - Objectives and winning replay ================\n";
    GenerationResult g = generateLevel(seed);
    if (all || part == "6a") {
        printLines(g.log);
        if (!g.ok) return;
        std::cout << "Seed " << g.seed << " accepted on attempt " << g.acceptedAttempt << "\n";
        printLines(renderLevel(g.level));
        std::cout << "Gate " << cellName(g.level.gate) << ", core " << cellName(g.level.core) << ", exit "
                  << cellName(g.level.exit) << ", parking " << cellName(g.level.cartParking) << "\n";
        GenerationResult again = generateLevel(seed);
        std::cout << "\nSame seed generated twice -> identical layout: "
                  << (again.ok && sameLayout(g.level, again.level) ? "YES" : "NO") << " (attempt "
                  << again.acceptedAttempt << ")\n";
        std::cout << "\nForced rejection test:\n";
        GenerationResult forced = generateLevel(seed, true);
        std::cout << "  attempts used: " << forced.attemptsUsed << ", ok = " << (forced.ok ? "true" : "false")
                  << "\n  " << forced.log.back() << "\n";
    }
    if ((all || part == "6b") && g.ok)
        runTrace("Winning replay for seed " + std::to_string(seed) + " (accepted attempt " +
                     std::to_string(g.acceptedAttempt) + ")", g.level, g.winningPlans);
}

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    for (size_t i = 0; i < args.size(); ++i)
        if (args[i] == "--compact") { gCompact = true; args.erase(args.begin() + i); break; }
    std::string task = !args.empty() ? args[0] : "all";
    unsigned seed = args.size() > 1 ? static_cast<unsigned>(std::strtoul(args[1].c_str(), nullptr, 10)) : 2026u;
    if (task == "all" || task == "1") task1();
    if (task == "all" || task == "2" || task == "3") task23();
    if (task == "all" || task.rfind("4", 0) == 0) task4(task == "all" ? "4" : task);
    if (task == "all" || task == "5") task5(seed);
    if (task == "all" || task.rfind("6", 0) == 0) task6(seed, task == "all" ? "6" : task);
    return 0;
}
