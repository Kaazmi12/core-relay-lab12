#include "sim.hpp"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace relay {

namespace {
const int dRow[4] = {-1, 0, 1, 0};   // up, right, down, left
const int dCol[4] = {0, 1, 0, -1};
} // namespace

const char* robotName(int robot) {
    static const char* names[] = {"Engineer", "Scout", "Runner"};
    return names[robot];
}

std::string cellName(Cell c) {
    std::string s(1, static_cast<char>('A' + c.col));
    return s + std::to_string(c.row + 1);
}

std::string commandName(const Plans::Command& cmd) {
    return cmd ? cellName(*cmd) : std::string("Wait");
}

// ===================== Task 1: board and BFS =====================

int rowsOf(const Level& level) { return static_cast<int>(level.terrain.size()); }
int colsOf(const Level& level) { return level.terrain.empty() ? 0 : static_cast<int>(level.terrain[0].size()); }

bool inBounds(const Level& level, Cell c) {
    return c.row >= 0 && c.row < rowsOf(level) && c.col >= 0 && c.col < colsOf(level);
}

bool isWall(const Level& level, Cell c) {
    return !inBounds(level, c) || level.terrain[c.row][c.col] == '#';
}

static bool passable(const Level& level, Cell c, bool gateBlocked) {
    return !isWall(level, c) && !(gateBlocked && c == level.gate);
}

std::optional<std::vector<Cell>> findPath(const Level& level, Cell start, Cell goal, bool gateBlocked) {
    if (!passable(level, goal, gateBlocked)) return std::nullopt;
    if (start == goal) return std::vector<Cell>{};           // zero moves

    const int R = rowsOf(level), C = colsOf(level);
    std::vector<int> parent(R * C, -2);                       // -2 = not visited
    std::queue<Cell> frontier;
    parent[start.row * C + start.col] = -1;                   // mark when enqueued
    frontier.push(start);

    while (!frontier.empty()) {
        Cell cur = frontier.front();
        frontier.pop();
        if (cur == goal) break;
        for (int d = 0; d < 4; ++d) {
            Cell next{cur.row + dRow[d], cur.col + dCol[d]};
            if (!passable(level, next, gateBlocked)) continue;
            int& p = parent[next.row * C + next.col];
            if (p != -2) continue;
            p = cur.row * C + cur.col;                        // record parent
            frontier.push(next);
        }
    }
    if (parent[goal.row * C + goal.col] == -2) return std::nullopt;   // unreachable

    std::vector<Cell> route;                                  // follow parents back
    for (Cell c = goal; !(c == start);) {
        route.push_back(c);
        int p = parent[c.row * C + c.col];
        c = Cell{p / C, p % C};
    }
    std::reverse(route.begin(), route.end());                 // start omitted
    return route;
}

std::vector<std::vector<int>> bfsDistances(const Level& level, Cell start, bool gateBlocked) {
    const int R = rowsOf(level), C = colsOf(level);
    std::vector<std::vector<int>> dist(R, std::vector<int>(C, -1));
    if (!passable(level, start, gateBlocked)) return dist;
    std::queue<Cell> frontier;
    dist[start.row][start.col] = 0;
    frontier.push(start);
    while (!frontier.empty()) {
        Cell cur = frontier.front();
        frontier.pop();
        for (int d = 0; d < 4; ++d) {
            Cell next{cur.row + dRow[d], cur.col + dCol[d]};
            if (!passable(level, next, gateBlocked) || dist[next.row][next.col] != -1) continue;
            dist[next.row][next.col] = dist[cur.row][cur.col] + 1;
            frontier.push(next);
        }
    }
    return dist;
}

std::vector<Cell> bfsReachable(const Level& level, Cell start, bool gateBlocked) {
    std::vector<Cell> order;
    const int R = rowsOf(level), C = colsOf(level);
    std::vector<char> seen(R * C, 0);
    if (!passable(level, start, gateBlocked)) return order;
    std::queue<Cell> frontier;
    seen[start.row * C + start.col] = 1;
    frontier.push(start);
    while (!frontier.empty()) {
        Cell cur = frontier.front();
        frontier.pop();
        order.push_back(cur);
        for (int d = 0; d < 4; ++d) {
            Cell next{cur.row + dRow[d], cur.col + dCol[d]};
            if (!passable(level, next, gateBlocked) || seen[next.row * C + next.col]) continue;
            seen[next.row * C + next.col] = 1;
            frontier.push(next);
        }
    }
    return order;
}

std::vector<std::string> renderLevel(const Level& level) {
    std::vector<std::string> lines;
    std::string header = "    ";
    for (int c = 0; c < colsOf(level); ++c) header += std::string(1, 'A' + c) + " ";
    lines.push_back(header);
    for (int r = 0; r < rowsOf(level); ++r) {
        std::string line = (r + 1 < 10 ? "  " : " ") + std::to_string(r + 1) + " ";
        for (int c = 0; c < colsOf(level); ++c) {
            Cell x{r, c};
            char ch = level.terrain[r][c] == '#' ? '#' : '.';
            if (x == level.plate) ch = 'p';
            if (x == level.switchTile) ch = 's';
            if (x == level.gate) ch = 'G';
            if (x == level.core) ch = '*';
            if (x == level.exit) ch = 'X';
            if (x == level.cartParking) ch = 'C';
            if (x == level.engineer) ch = 'E';
            if (x == level.scout) ch = 'S';
            if (x == level.runner) ch = 'R';
            line += std::string(1, ch) + " ";
        }
        lines.push_back(line);
    }
    lines.push_back("  E/S/R robots, p plate, s switch, G gate, * core, X exit, C cart parking");
    return lines;
}


// ===================== Task 2: editable plans =====================

std::vector<Plans::Command>& planOf(Plans& plans, int robot) {
    return robot == Engineer ? plans.engineer : robot == Scout ? plans.scout : plans.runner;
}
const std::vector<Plans::Command>& planOf(const Plans& plans, int robot) {
    return robot == Engineer ? plans.engineer : robot == Scout ? plans.scout : plans.runner;
}

Cell startOf(const Level& level, int robot) {
    return robot == Engineer ? level.engineer : robot == Scout ? level.scout : level.runner;
}

Cell plannedEndpoint(const Level& level, const Plans& plans, int robot) {
    Cell end = startOf(level, robot);
    for (const auto& cmd : planOf(plans, robot))
        if (cmd) end = *cmd;                                  // a Wait keeps the position
    return end;
}

bool appendWaypoint(const Level& level, Plans& plans, int robot, Cell dest, std::string& message) {
    const std::string who = robotName(robot);
    if (!inBounds(level, dest)) {
        message = who + ": " + cellName(dest) + " is outside the board - rejected, plan unchanged";
        return false;
    }
    if (isWall(level, dest)) {
        message = who + ": " + cellName(dest) + " is a wall - rejected, plan unchanged";
        return false;
    }
    Cell from = plannedEndpoint(level, plans, robot);
    auto route = findPath(level, from, dest);
    if (!route) {
        message = who + ": " + cellName(dest) + " is unreachable from " + cellName(from) +
                  " - rejected, plan unchanged";
        return false;
    }
    for (Cell c : *route) planOf(plans, robot).push_back(c);
    std::ostringstream out;
    out << who << ": route " << cellName(from) << " -> " << cellName(dest) << " adds "
        << route->size() << " move(s)";
    message = out.str();
    return true;
}

void appendWait(Plans& plans, int robot) { planOf(plans, robot).push_back(std::nullopt); }
void clearPlan(Plans& plans, int robot) { planOf(plans, robot).clear(); }

// ===================== Tasks 2-3: execution =====================

void Simulation::start(const Level& lvl, const Plans& p) {
    level = lvl;
    plans = p;
    reset();
}

void Simulation::reset() {
    for (int r = 0; r < RobotCount; ++r) {
        robots[r] = startOf(level, r);
        queues[r] = std::queue<Plans::Command>();
        for (const auto& cmd : planOf(plans, r)) queues[r].push(cmd);   // copy into FIFO
        blocked[r] = BlockedMove{};
    }
    cart = level.cartParking;
    cartFrozen = false;
    carryingCore = false;
    gateOpen = robots[Engineer] == level.plate;
    tick = 0;
    result = ReplayResult::Running;
    history.clear();
    reported_ = 0;
}

void Simulation::log(const std::string& line) { history.push_back(line); }

std::vector<std::string> Simulation::takeNewEvents() {
    std::vector<std::string> fresh(history.begin() + reported_, history.end());
    reported_ = history.size();
    return fresh;
}

std::string Simulation::occupantAt(Cell c, int ignoreRobot) const {
    for (int r = 0; r < RobotCount; ++r)
        if (r != ignoreRobot && robots[r] == c) return robotName(r);
    if (cart == c) return "cart";
    return "";
}

std::string Simulation::blockReason(int robot, Cell to) const {
    Cell at = robots[robot];
    if (std::abs(at.row - to.row) + std::abs(at.col - to.col) != 1) return "non-adjacent order";
    if (!inBounds(level, to)) return "board edge";
    if (isWall(level, to)) return "wall";
    if (to == level.gate && !gateOpen) return "closed gate";
    std::string who = occupantAt(to, robot);
    if (!who.empty()) return who;
    return "";
}

void Simulation::actRobot(int robot) {
    const std::string head = "Tick " + std::to_string(tick) + " | " + robotName(robot) + " at " +
                             cellName(robots[robot]);
    auto& q = queues[robot];
    if (q.empty()) {
        log(head + " | no orders | stays");
        return;
    }
    Plans::Command cmd = q.front();
    if (!cmd) {
        q.pop();
        log(head + " | Wait | stays");
        return;
    }
    Cell to = *cmd;
    std::string reason = blockReason(robot, to);
    if (!reason.empty()) {
        blocked[robot] = BlockedMove{true, to, reason};
        log(head + " | " + cellName(to) + " blocked by " + reason + " | Move retained");
        return;
    }
    q.pop();
    robots[robot] = to;
    std::string effects;
    if (robot == Engineer) {
        bool open = robots[Engineer] == level.plate;
        if (open && !gateOpen) effects = " | gate opens";
        if (!open && gateOpen) effects = " | gate closes";
        gateOpen = open;
    } else if (robot == Scout) {
        if (to == level.switchTile && !cartFrozen) {
            cartFrozen = true;
            effects = " | switch freezes cart at " + cellName(cart);
        }
    } else {
        if (to == level.core && !carryingCore) {
            carryingCore = true;
            effects = " | collects core";
        }
        if (to == level.exit && carryingCore) {
            result = ReplayResult::Delivered;
            effects += " | delivers core - MISSION COMPLETE";
        }
    }
    log(head + " | moves to " + cellName(to) + effects);
}

void Simulation::moveCart() {
    const std::string head = "Tick " + std::to_string(tick) + " | Cart at " + cellName(cart);
    if (cartFrozen) {
        log(head + " | frozen");
        return;
    }
    Cell target = cart == level.cartParking ? level.exit : level.cartParking;
    std::string who = occupantAt(target, -1);
    if (!who.empty()) {
        log(head + " | " + cellName(target) + " occupied by " + who + " | stays");
        return;
    }
    cart = target;
    log(head + " | moves to " + cellName(target));
}

ReplayResult Simulation::stepTick() {
    if (result != ReplayResult::Running) return result;
    ++tick;
    for (auto& b : blocked) b = BlockedMove{};
    for (int r = 0; r < RobotCount; ++r) {
        actRobot(r);
        if (result == ReplayResult::Delivered) {          // win stops the tick immediately
            log("Tick " + std::to_string(tick) + " | " + stateLine());
            return result;
        }
    }
    moveCart();
    if (tick >= tickLimit) {
        result = ReplayResult::Failed;
        log("Tick " + std::to_string(tick) + " | deadline reached without delivery - MISSION FAILED");
    }
    log("Tick " + std::to_string(tick) + " | " + stateLine());
    return result;
}

std::string Simulation::nextCommand(int robot) const {
    if (queues[robot].empty()) return "(empty)";
    return commandName(queues[robot].front());
}

std::string Simulation::stateLine() const {
    std::ostringstream out;
    out << "STATE E=" << cellName(robots[Engineer]) << " S=" << cellName(robots[Scout])
        << " R=" << cellName(robots[Runner]) << " Cart=" << cellName(cart)
        << (cartFrozen ? "(frozen)" : "(moving)") << " gate=" << (gateOpen ? "open" : "closed")
        << " core=" << (carryingCore ? "carried" : "not carried") << " result="
        << (result == ReplayResult::Delivered ? "DELIVERED"
            : result == ReplayResult::Failed  ? "FAILED"
                                              : "running");
    return out.str();
}

// ===================== Task 5: iterative DFS maze =====================

std::vector<std::string> carveMaze(std::mt19937& rng, MazeStats& stats) {
    const int N = 7;
    std::vector<std::string> grid(N, std::string(N, '#'));
    std::vector<std::vector<bool>> visited(N, std::vector<bool>(N, false));
    std::vector<Cell> stack;
    stats = MazeStats{};

    grid[1][1] = '.';                         // 1. carve (1,1), mark, push
    visited[1][1] = true;
    stats.visitedRooms = 1;
    stack.push_back({1, 1});

    while (!stack.empty()) {
        Cell cur = stack.back();              // 2. inspect the top room
        std::vector<int> candidates;
        for (int d = 0; d < 4; ++d) {
            int r = cur.row + 2 * dRow[d], c = cur.col + 2 * dCol[d];
            if (r < 1 || r > N - 2 || c < 1 || c > N - 2) continue;   // keep outer border
            if (!visited[r][c]) candidates.push_back(d);
        }
        if (candidates.empty()) {             // 3b. dead end: pop
            stack.pop_back();
            continue;
        }
        std::uniform_int_distribution<int> pick(0, static_cast<int>(candidates.size()) - 1);
        int d = candidates[pick(rng)];        // 3a. random unvisited neighbour room
        grid[cur.row + dRow[d]][cur.col + dCol[d]] = '.';             // wall between
        Cell next{cur.row + 2 * dRow[d], cur.col + 2 * dCol[d]};
        grid[next.row][next.col] = '.';
        visited[next.row][next.col] = true;
        ++stats.visitedRooms;
        ++stats.carvedPassages;
        stack.push_back(next);
    }

    Level probe{};
    probe.terrain = grid;
    probe.gate = Cell{-1, -1};
    stats.reachableFloor = static_cast<int>(bfsReachable(probe, Cell{1, 1}).size());
    return grid;
}

// ===================== Task 6: objectives and replay =====================

static std::vector<Plans::Command> toCommands(const std::vector<Cell>& cells) {
    return std::vector<Plans::Command>(cells.begin(), cells.end());
}

GenerationResult generateLevel(unsigned seed, bool forceReject, int maxAttempts) {
    GenerationResult out;
    out.seed = seed;
    std::mt19937 rng(seed);                   // one engine, reused by every attempt
    auto note = [&](int attempt, const std::string& s) {
        out.log.push_back("Attempt " + std::to_string(attempt) + ": " + s);
    };

    for (int attempt = 1; attempt <= maxAttempts; ++attempt) {
        out.attemptsUsed = attempt;
        MazeStats stats;
        auto grid = carveMaze(rng, stats);
        if (stats.visitedRooms != 9 || stats.carvedPassages != 8 || stats.reachableFloor != 17) {
            note(attempt, "maze check failed");
            continue;
        }

        Level lv{};
        lv.terrain = grid;
        lv.gate = Cell{-1, -1};

        // Runner in a random carved room.
        std::vector<Cell> rooms;
        for (int r = 1; r <= 5; r += 2)
            for (int c = 1; c <= 5; c += 2) rooms.push_back({r, c});
        std::uniform_int_distribution<int> roomPick(0, static_cast<int>(rooms.size()) - 1);
        Cell runner = rooms[roomPick(rng)];

        // Farthest floor tile; ties -> smallest row, then smallest column.
        auto dist = bfsDistances(lv, runner);
        Cell far = runner;
        int best = -1;
        for (int r = 0; r < rowsOf(lv); ++r)
            for (int c = 0; c < colsOf(lv); ++c)
                if (dist[r][c] > best) { best = dist[r][c]; far = {r, c}; }

        std::vector<Cell> route{runner};      // route including the start
        auto tail = findPath(lv, runner, far);
        route.insert(route.end(), tail->begin(), tail->end());

        Cell parking = route.back();          // final dead end parks the cart
        route.pop_back();                     // remove parking from the route
        Cell exit = route.back();             // preceding tile is the exit
        int L = static_cast<int>(route.size()) - 1;
        if (L < 4) {
            note(attempt, "Runner route of " + std::to_string(L) + " moves is shorter than 4 - rejected");
            continue;
        }

        lv.runner = runner;
        lv.cartParking = parking;
        lv.exit = exit;
        lv.gate = route[L / 2];
        lv.core = route[L / 2 + 1];

        auto reachable = bfsReachable(lv, runner, true);      // gate blocked
        if (std::find(reachable.begin(), reachable.end(), lv.core) != reachable.end()) {
            note(attempt, "core reachable with gate closed - rejected");
            continue;
        }

        if (forceReject) {
            note(attempt, "forced rejection (testing the exhaustion branch)");
            continue;
        }

        Simulation trial;                     // separate instance: player's board untouched
        ReplayHooks hooks{
            [&trial](const Level& l, const Plans& p) { trial.start(l, p); },
            [&trial]() { return trial.stepTick(); }};

        bool accepted = false;
        int tried = 0;
        const auto placements = supportPlacements(reachable, route);
        for (const SupportPlacement& place : placements) {
            lv.engineer = place.engineer;
            lv.plate = place.plate;
            lv.scout = place.scout;
            lv.switchTile = place.switchTile;
            auto engRoute = findPath(lv, lv.engineer, lv.plate, true);
            auto scoutRoute = findPath(lv, lv.scout, lv.switchTile, true);
            if (!engRoute || !scoutRoute) continue;           // support must reach objective
            ++tried;
            Plans direct;
            direct.engineer = toCommands(*engRoute);
            direct.scout = toCommands(*scoutRoute);
            direct.runner = toCommands(std::vector<Cell>(route.begin() + 1, route.end()));
            auto win = validateReplay(lv, direct, hooks);
            if (win) {
                out.ok = true;
                out.acceptedAttempt = attempt;
                out.level = lv;
                out.winningPlans = win->plans;
                out.deliveryTick = win->deliveryTick;
                out.stats = stats;
                note(attempt, "accepted after " + std::to_string(tried) +
                                  " placement replay(s); delivery on tick " +
                                  std::to_string(win->deliveryTick));
                accepted = true;
                break;
            }
        }
        if (accepted) return out;
        if (placements.empty())
            note(attempt, "only " + std::to_string(reachable.size() - (L / 2)) +
                              " free tile(s) off the Runner route; four are needed - rejected");
        else
            note(attempt, std::to_string(tried) + " placement replay(s) failed - rejected");
    }
    out.log.push_back("Generation failed after " + std::to_string(maxAttempts) +
                      " attempts - falling back to the fixed map");
    return out;
}

bool sameLayout(const Level& a, const Level& b) {
    return a.terrain == b.terrain && a.engineer == b.engineer && a.scout == b.scout &&
           a.runner == b.runner && a.plate == b.plate && a.gate == b.gate &&
           a.switchTile == b.switchTile && a.core == b.core && a.exit == b.exit &&
           a.cartParking == b.cartParking;
}

} // namespace relay
