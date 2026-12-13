// Console checks for Tasks 1-6. Usage: core_relay_console [task] [seed]
//   task: 1..6 or "all" (default all); seed: generation seed (default 2026)

#include "sim.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

using namespace relay;

static void printLines(const std::vector<std::string>& lines) {
    for (const auto& l : lines) std::cout << l << "\n";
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

static void task4() {
    std::cout << "\n================ TASK 4 - Fixed mission traces ================\n";
    Level level = trainingLevel();
    runTrace("Successful plan", level, trainingPlan());

    Plans broken = trainingPlan();
    broken.engineer = {Cell{1, 1}, Cell{1, 0}};
    std::cout << "\nPrediction: tick 2 is the first blocked tick; Runner keeps Move C3 at the front.\n";
    Simulation b;
    runTrace("Broken plan (both Engineer waits removed)", level, broken, &b);

    std::cout << "\nSearching for the fewest Engineer waits that restore success:\n";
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

    std::cout << "\n================ TASK 4 - Additional checks ================\n";
    Plans noScout = trainingPlan();
    noScout.scout.clear();
    runTrace("Check 1: Scout plan cleared (expect E3 blocked on tick 4, win on tick 5)", level, noScout);

    Plans lateScout = trainingPlan();
    lateScout.scout.insert(lateScout.scout.begin(), std::nullopt);
    runTrace("Check 2: Scout delayed one tick (expect cart frozen on E3, failure)", level, lateScout);

    std::cout << "\n--- Check 3: append waypoint C2 to the Runner ---\n";
    Plans withC2 = trainingPlan();
    size_t before = withC2.runner.size();
    std::string msg;
    bool ok = appendWaypoint(level, withC2, Runner, Cell{1, 2}, msg);
    std::cout << msg << "\nAccepted: " << (ok ? "yes" : "no") << ", Runner commands before "
              << before << " after " << withC2.runner.size() << "\n";
    printPlan(withC2);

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

static void task6(unsigned seed) {
    std::cout << "\n================ TASK 6 - Objectives and winning replay ================\n";
    GenerationResult g = generateLevel(seed);
    printLines(g.log);
    if (!g.ok) return;
    std::cout << "Seed " << g.seed << " accepted on attempt " << g.acceptedAttempt << "\n";
    printLines(renderLevel(g.level));
    std::cout << "Gate " << cellName(g.level.gate) << ", core " << cellName(g.level.core)
              << ", exit " << cellName(g.level.exit) << ", parking " << cellName(g.level.cartParking) << "\n";
    runTrace("Winning replay for seed " + std::to_string(seed), g.level, g.winningPlans);

    GenerationResult again = generateLevel(seed);
    std::cout << "\nSame seed generated twice -> identical layout: "
              << (again.ok && sameLayout(g.level, again.level) ? "YES" : "NO")
              << " (attempt " << again.acceptedAttempt << ")\n";

    std::cout << "\nForced rejection test:\n";
    GenerationResult forced = generateLevel(seed, true);
    std::cout << "  attempts used: " << forced.attemptsUsed << ", ok = " << (forced.ok ? "true" : "false")
              << "\n  " << forced.log.back() << "\n";
}

int main(int argc, char** argv) {
    std::string task = argc > 1 ? argv[1] : "all";
    unsigned seed = argc > 2 ? static_cast<unsigned>(std::strtoul(argv[2], nullptr, 10)) : 2026u;
    if (task == "all" || task == "1") task1();
    if (task == "all" || task == "2" || task == "3") task23();
    if (task == "all" || task == "4") task4();
    if (task == "all" || task == "5") task5(seed);
    if (task == "all" || task == "6") task6(seed);
    return 0;
}
