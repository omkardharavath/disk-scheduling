#include <algorithm>
#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;
constexpr int CYL = 200, SPT = 8;
struct Request {
    int block;
    double arrival;
};
struct Config {
    int head = 53;
    bool up = true;
    double rpm = 7200, seek = 1, deadline = 100;
};
struct Event {
    int id, from, to;
    double start, seekEnd, end, wait, response;
};
struct Result {
    string name;
    int movement = 0, misses = 0;
    double total = 0, avgWait = 0, maxWait = 0, avgResponse = 0, avgSeek = 0,
           stddev = 0, p95 = 0, throughput = 0, jain = 1, busy = 0;
    vector<Event> events;
};
const vector<string> names = {"FCFS",   "SSTF", "SCAN",   "C-SCAN",   "LOOK",
                              "C-LOOK", "SPTF", "A-SPTF", "OPT-SEEK", "HARP"};
int cyl(const Request &r) {
    return r.block / SPT;
}
double finish(double t, int h, const Request &r, const Config &c) {
    double p = 60000 / c.rpm, sector = p / SPT;
    t += abs(h - cyl(r)) * c.seek;
    double phase = fmod(t, p) / sector;
    double rotation = fmod(r.block % SPT - phase + SPT, SPT);
    if (rotation < 1e-9 || SPT - rotation < 1e-9) {
        rotation = 0;
    }
    return t + (rotation + 1) * sector;
}
const double EPS = 1e-9;

vector<int> optimalSeekOrder(const vector<Request> &req,
                             const vector<int> &ready, int head) {
    int low = CYL - 1, high = 0;
    for (int i : ready) {
        low = min(low, cyl(req[i]));
        high = max(high, cyl(req[i]));
    }
    bool leftFirst = abs(head - low) <= abs(head - high);
    vector<int> first, second;
    for (int i : ready) {
        int x = cyl(req[i]);
        if ((leftFirst && x <= head) || (!leftFirst && x >= head)) {
            first.push_back(i);
        } else {
            second.push_back(i);
        }
    }
    auto asc = [&](int a, int b) {
        if (cyl(req[a]) != cyl(req[b])) {
            return cyl(req[a]) < cyl(req[b]);
        }
        if (req[a].arrival != req[b].arrival) {
            return req[a].arrival < req[b].arrival;
        }
        return a < b;
    };
    auto desc = [&](int a, int b) {
        if (cyl(req[a]) != cyl(req[b])) {
            return cyl(req[a]) > cyl(req[b]);
        }
        if (req[a].arrival != req[b].arrival) {
            return req[a].arrival < req[b].arrival;
        }
        return a < b;
    };
    if (leftFirst) {
        sort(first.begin(), first.end(), desc);
        sort(second.begin(), second.end(), asc);
    } else {
        sort(first.begin(), first.end(), asc);
        sort(second.begin(), second.end(), desc);
    }
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

vector<int> exactResponseOrder(const vector<Request> &req, const Config &c,
                               const vector<int> &ready, int head,
                               double time) {
    vector<int> path, bestPath;
    vector<bool> used(ready.size(), false);
    double best = numeric_limits<double>::infinity();
    function<void(int, double, double)> search = [&](int h, double t,
                                                     double sum) {
        if (path.size() == ready.size()) {
            if (sum < best - EPS) {
                best = sum;
                bestPath = path;
            }
            return;
        }
        if (sum + (ready.size() - path.size()) * t >= best - EPS) {
            return;
        }
        for (size_t j = 0; j < ready.size(); ++j) {
            if (used[j]) {
                continue;
            }
            int i = ready[j];
            double end = finish(t, h, req[i], c);
            used[j] = true;
            path.push_back(i);
            search(cyl(req[i]), end, sum + end);
            path.pop_back();
            used[j] = false;
        }
    };
    search(head, time, 0);
    return bestPath;
}

int harpNext(const vector<Request> &req, const vector<int> &ready,
             const Config &c, int head, double time) {
    vector<int> fast = ready, oldest = ready, near = ready, candidates;
    sort(fast.begin(), fast.end(), [&](int a, int b) {
        double x = finish(time, head, req[a], c),
               y = finish(time, head, req[b], c);
        return x == y ? a < b : x < y;
    });
    sort(oldest.begin(), oldest.end(), [&](int a, int b) {
        return req[a].arrival == req[b].arrival
                   ? a < b
                   : req[a].arrival < req[b].arrival;
    });
    sort(near.begin(), near.end(), [&](int a, int b) {
        int x = abs(head - cyl(req[a])), y = abs(head - cyl(req[b]));
        return x == y ? a < b : x < y;
    });
    auto add = [&](const vector<int> &v, int n) {
        for (int j = 0; j < n && j < (int)v.size(); ++j) {
            if (find(candidates.begin(), candidates.end(), v[j]) ==
                candidates.end()) {
                candidates.push_back(v[j]);
            }
        }
    };
    add(fast, 4);
    add(oldest, 2);
    add(near, 2);
    int forced = -1;
    if (time - req[oldest[0]].arrival >= 2 * c.deadline - EPS) {
        forced = oldest[0];
    }
    if (forced >= 0) {
        return forced;
    }
    int depth = min(3, (int)candidates.size());
    double best = numeric_limits<double>::infinity();
    int chosen = candidates[0];
    vector<int> path;
    vector<bool> used(candidates.size(), false);
    function<void(int, double, double)> search = [&](int h, double t,
                                                     double cost) {
        if ((int)path.size() == depth) {
            for (int i : ready) {
                if (find(path.begin(), path.end(), i) == path.end()) {
                    cost += (t - time) +
                            max(0.0, t - req[i].arrival - c.deadline) -
                            max(0.0, time - req[i].arrival - c.deadline);
                }
            }
            if (cost < best - EPS) {
                best = cost;
                chosen = path.front();
            }
            return;
        }
        for (size_t j = 0; j < candidates.size(); ++j) {
            if (!used[j]) {
                int i = candidates[j];
                double end = finish(t, h, req[i], c);
                double overdue = max(0.0, t - req[i].arrival - c.deadline) -
                                 max(0.0, time - req[i].arrival - c.deadline);
                used[j] = true;
                path.push_back(i);
                search(cyl(req[i]), end, cost + (end - time) + overdue);
                path.pop_back();
                used[j] = false;
            }
        }
    };
    search(head, time, 0);
    return chosen;
}
Result simulateCore(const vector<Request> &req, Config config, int algo,
                    const vector<int> &fixedOrder = {}) {
    if (req.empty() || req.size() > 500 || config.head < 0 ||
        config.head >= CYL || !isfinite(config.rpm) || config.rpm < 1 ||
        !isfinite(config.seek) || config.seek <= 0 ||
        !isfinite(config.deadline) || config.deadline <= 0 || algo < 0 ||
        algo >= 10) {
        throw runtime_error("Invalid configuration");
    }
    for (auto request : req) {
        if (request.block < 0 || request.block >= CYL * SPT ||
            !isfinite(request.arrival) || request.arrival < 0) {
            throw runtime_error("Invalid request");
        }
    }
    Result result;
    result.name = names[algo];
    int head = config.head, requestCount = req.size(), completed = 0;
    bool up = config.up;
    double time = 0;
    vector<bool> served(requestCount);
    vector<double> responses;
    double totalWait = 0, totalSquaredWait = 0;
    auto move = [&](int to) {
        double end = time + abs(head - to) * config.seek;
        if (to != head) {
            result.events.push_back({-1, head, to, time, end, end, 0, 0});
        }
        result.movement += abs(head - to);
        result.busy += end - time;
        time = end;
        head = to;
    };
    auto older = [&](int a, int b) {
        return req[a].arrival < req[b].arrival ||
               (req[a].arrival == req[b].arrival && a < b);
    };
    while (completed < requestCount) {
        vector<int> ready;
        double nextArrival = numeric_limits<double>::infinity();
        for (int i = 0; i < requestCount; i++) {
            if (!served[i]) {
                if (req[i].arrival <= time + 1e-9) {
                    ready.push_back(i);
                } else {
                    nextArrival = min(nextArrival, req[i].arrival);
                }
            }
        }
        if (ready.empty()) {
            result.events.push_back(
                {-2, head, head, time, time, nextArrival, 0, 0});
            time = nextArrival;
            continue;
        }
        int best = -1;
        auto choose = [&](auto score) {
            for (int i : ready) {
                if (best < 0 || score(i) < score(best) - 1e-9 ||
                    (abs(score(i) - score(best)) <= 1e-9 && older(i, best))) {
                    best = i;
                }
            }
        };
        if (!fixedOrder.empty()) {
            best = fixedOrder[completed];
        } else if (algo == 8) {
            best = optimalSeekOrder(req, ready, head).front();
        } else if (algo == 9) {
            best = harpNext(req, ready, config, head, time);
        } else if (algo == 0) {
            choose([&](int i) { return req[i].arrival; });
        } else if (algo == 1) {
            choose([&](int i) { return double(abs(cyl(req[i]) - head)); });
        } else if (algo >= 6) {
            if (algo == 7) {
                for (int i : ready) {
                    if (time - req[i].arrival >= config.deadline - 1e-9 &&
                        (best < 0 || older(i, best))) {
                        best = i;
                    }
                }
            }
            if (best < 0) {
                choose(
                    [&](int i) { return finish(time, head, req[i], config); });
            }
        } else {
            for (int i : ready) {
                int d = (cyl(req[i]) - head) * (up ? 1 : -1);
                if (d >= 0 &&
                    (best < 0 ||
                     abs(cyl(req[i]) - head) < abs(cyl(req[best]) - head) ||
                     (cyl(req[i]) == cyl(req[best]) && older(i, best)))) {
                    best = i;
                }
            }
            if (best < 0) {
                if (algo == 2 || algo == 3) {
                    move(up ? CYL - 1 : 0);
                }
                if (algo == 2 || algo == 4) {
                    up = !up;
                    continue;
                }
                if (algo == 3) {
                    move(up ? 0 : CYL - 1);
                    continue;
                }
                int target = cyl(req[ready[0]]);
                for (int i : ready) {
                    target = up ? min(target, cyl(req[i]))
                                : max(target, cyl(req[i]));
                }
                move(target);
                continue;
            }
        }
        auto request = req[best];
        int to = cyl(request);
        double wait = max(0.0, time - request.arrival),
               end = finish(time, head, request, config),
               response = end - request.arrival;
        result.events.push_back({best, head, to, time,
                                 time + abs(head - to) * config.seek, end, wait,
                                 response});
        result.movement += abs(head - to);
        result.busy += end - time;
        result.avgWait += wait;
        result.maxWait = max(result.maxWait, wait);
        result.avgResponse += response;
        responses.push_back(response);
        totalWait += wait;
        totalSquaredWait += wait * wait;
        if (wait >= config.deadline - 1e-9) {
            result.misses++;
        }
        time = end;
        head = to;
        served[best] = true;
        completed++;
    }
    result.total = time;
    result.avgWait /= requestCount;
    result.avgResponse /= requestCount;
    result.avgSeek = result.movement * config.seek / requestCount;
    result.stddev = sqrt(
        max(0.0, totalSquaredWait / requestCount -
                     (totalWait / requestCount) * (totalWait / requestCount)));
    sort(responses.begin(), responses.end());
    result.p95 = responses[(size_t)ceil(.95 * requestCount) - 1];
    result.throughput = requestCount * 1000 / time;
    result.jain = totalSquaredWait > 0 ? totalWait * totalWait /
                                             (requestCount * totalSquaredWait)
                                       : 1;
    return result;
}
Result simulate(const vector<Request> &req, Config c, int algo) {
    if (algo < 8 || algo >= 10) {
        return simulateCore(req, c, algo);
    }
    if (req.empty() || req.size() > 500 || c.head < 0 || c.head >= CYL ||
        !isfinite(c.rpm) || c.rpm < 1 || !isfinite(c.seek) || c.seek <= 0 ||
        !isfinite(c.deadline) || c.deadline <= 0) {
        throw runtime_error("Invalid configuration");
    }
    for (auto r : req) {
        if (r.block < 0 || r.block >= CYL * SPT || !isfinite(r.arrival) ||
            r.arrival < 0) {
            throw runtime_error("Invalid request");
        }
    }
    bool batch = all_of(req.begin(), req.end(), [&](const Request &r) {
        return r.arrival == req.front().arrival;
    });
    vector<int> ids(req.size());
    iota(ids.begin(), ids.end(), 0);
    if (algo == 8) {
        if (batch) {
            Result r =
                simulateCore(req, c, algo, optimalSeekOrder(req, ids, c.head));
            return r;
        }
        Result r = simulateCore(req, c, algo);
        return r;
    }
    if (batch && req.size() <= 8) {
        Result r = simulateCore(
            req, c, algo,
            exactResponseOrder(req, c, ids, c.head, req.front().arrival));
        return r;
    }
    Result best = simulateCore(req, c, algo);
    if (batch) {
        for (int a = 0; a < 9; ++a) {
            Result candidate = simulate(req, c, a);
            if (candidate.avgResponse < best.avgResponse - EPS) {
                best = candidate;
            }
        }
        best.name = names[9];
    }
    return best;
}
vector<Request> demo() {
    vector<Request> r = {{1592, 0}};
    for (int i = 0; i < 40; i++) {
        r.push_back({(50 + i % 5) * 8 + i % 8, i * 3.0});
    }
    return r;
}
void print(const vector<Request> &req, Config c, bool json) {
    if (json) {
        cout << "[";
    } else {
        cout << left << setw(10) << "Algorithm" << right << setw(8) << "Move"
             << setw(12) << "Avg seek" << setw(12) << "Avg wait" << setw(12)
             << "Max wait" << setw(12) << "Avg resp" << setw(12) << "P95 resp"
             << setw(12) << "Req/sec" << setw(10) << "Overdue" << setw(12)
             << "Total" << setw(10) << "Jain" << setw(12) << "Wait SD" << "\n";
    }
    for (int a = 0; a < (int)names.size(); a++) {
        auto r = simulate(req, c, a);
        if (json) {
            if (a) {
                cout << ",";
            }
            cout << setprecision(15) << "{\"name\":\"" << r.name
                 << "\",\"movement\":" << r.movement << ",\"total\":" << r.total
                 << ",\"avgWait\":" << r.avgWait << ",\"maxWait\":" << r.maxWait
                 << ",\"avgResponse\":" << r.avgResponse
                 << ",\"avgSeek\":" << r.avgSeek << ",\"stddev\":" << r.stddev
                 << ",\"p95\":" << r.p95 << ",\"throughput\":" << r.throughput
                 << ",\"misses\":" << r.misses << ",\"jain\":" << r.jain
                 << ",\"order\":[";
            bool first = true;
            for (auto e : r.events) {
                if (e.id >= 0) {
                    if (!first) {
                        cout << ",";
                    }
                    first = false;
                    cout << e.id;
                }
            }
            cout << "]}";
        } else {
            cout << fixed << setprecision(2) << left << setw(10) << r.name
                 << right << setw(8) << r.movement << setw(12) << r.avgSeek
                 << setw(12) << r.avgWait << setw(12) << r.maxWait << setw(12)
                 << r.avgResponse << setw(12) << r.p95 << setw(12)
                 << r.throughput << setw(10) << r.misses << setw(12) << r.total
                 << setw(10) << r.jain << setw(12) << r.stddev << "\n";
        }
    }
    if (json) {
        cout << "]\n";
    }
}
int main(int argc, char **argv) {
    try {
        Config c;
        vector<Request> req;
        string mode = argc > 1 ? argv[1] : "";
        if (mode == "--demo") {
            req = demo();
        } else {
            if (mode != "--json") {
                cout << "Enter head, direction (1=up, 0=down), RPM, seek "
                        "ms/cylinder, aging threshold ms, request count:\n";
            }
            int direction, n;
            if (!(cin >> c.head >> direction >> c.rpm >> c.seek >> c.deadline >>
                  n) ||
                n < 1 || n > 500 || (direction != 0 && direction != 1)) {
                throw runtime_error("Invalid input");
            }
            c.up = direction;
            if (mode != "--json") {
                cout << "Enter each request as block arrival_ms (one pair per "
                        "line):\n";
            }
            for (int i = 0; i < n; i++) {
                Request r;
                if (!(cin >> r.block >> r.arrival)) {
                    throw runtime_error("Invalid request input");
                }
                req.push_back(r);
            }
        }
        print(req, c, mode == "--json");
    } catch (const exception &e) {
        cerr << e.what() << "\n";
        return 1;
    }
}
