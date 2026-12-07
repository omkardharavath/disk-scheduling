# Adaptive Disk Scheduling Lab

This Operating Systems project simulates disk scheduling on a hard drive. The browser dashboard and C++ program compare ten policies on the same workload. Requests can arrive at different times, and you can change the disk settings and the aging threshold to see how they affect wait times.

## Run

**Browser:** Extract the ZIP, then open `index.html` in Chrome, Edge or Firefox. It is self-contained and needs no server, Internet connection, or package installation. The default workload is Hotspot + distant request. Use Run comparison after changing configuration; choose an algorithm and Play or Next event. Both CSV exports use the last successfully simulated workload.

**C++17:**

```sh
g++ -std=c++17 -O2 disk_scheduler.cpp -o disk_scheduler
./disk_scheduler --demo
./disk_scheduler
```

On Windows with MinGW, use `g++ -std=c++17 -O2 disk_scheduler.cpp -o disk_scheduler.exe` and `./disk_scheduler.exe --demo` in PowerShell. For custom input, the first line is head, direction (1 up/0 down), RPM, seek ms per cylinder, aging threshold ms, number of requests. Subsequent lines are block and arrival ms. Example:

```
53 1 7200 1 100 4
1592 0
424 0
432 3
440 6
```

`--json` accepts the same input without interactive prompts and returns JSON metrics and request IDs in zero-based service order. The C++ program and the browser independently implement the same model; they are not connected by an API.

## Changes and algorithm

- Each request has a block number, arrival timestamp and unique index. Only arrived, unserved requests can be selected. When no request is ready, the simulation jumps to the next arrival.
- Existing policies: FCFS, SSTF, SCAN, C-SCAN, LOOK, C-LOOK, SPTF. Added **A-SPTF (Aging-aware Shortest Positioning Time First)**, a simple heuristic combining SPTF with an oldest-overdue override. Aging and deadline-based scheduling are established concepts; this is an educational implementation, not a claim of a novel research algorithm.
- A-SPTF: at each dispatch, if any pending request has waited at least threshold T, serve the oldest of these (tie: input index). Otherwise select earliest predicted completion, then earliest arrival and input index for ties. Non-preemptive.
- The browser provides static, hotspot, sequential, clustered, burst and seeded random workloads; bar comparisons; a single-policy head movement chart with play, scrub and event stepping; decision trace; and metrics/trace CSV exports. The C++ terminal supports arbitrary timestamped inputs and the hotspot demo.
- Both versions report movement, mean seek, mean/max dispatch wait, mean/p95 response, throughput, waiting-time standard deviation, Jain's index and overdue dispatches. P95 uses the nearest-rank method.

## Model and scope

200 cylinders, eight sectors per track, blocks 0–1599. Cylinder = block / 8 (integer division), sector = block % 8. Default 7200 RPM and linear seek time 1 ms per cylinder. Rotation is continuous even during seeks and idle periods. Transfer of one sector takes one eighth of the rotation period. Response = completion minus arrival; dispatch wait = start minus arrival. Mean seek includes boundary/wrap movement divided by request count. Throughput = completed requests / makespan, including idle time from t=0. The overdue count is wait >= T, not a real-time completion deadline. Jain's index on waiting times measures equality, not necessarily good latency.

Sweep policies are simplified online dispatch models. A selected seek, edge move or wrap is non-preemptive; intermediate arrivals are not intercepted while moving. A sweep stops once the last request is completed, so movement after the last completion is not counted (unlike the original SCAN/C-SCAN code's unconditional edge stop). Physical wraps cost movement and time. The model ignores caching, command queuing inside drives, acceleration-dependent seek curves, multi-sector transfers and SSD behavior. All workloads are finite, so long waits are demonstrated, not literal infinite starvation. A-SPTF gives priority to aged requests at dispatch, not a hard bound on waiting or a guarantee of improved global fairness or throughput.

## Reproducible experiment

The hotspot workload has one distant request at cylinder 199 and 40 requests near cylinders 50–54 arriving every 3 ms. Initial head 53, RPM 7200, seek 1 ms/cylinder, threshold 100 ms. The measured simulated results are:

| Policy | Distant request wait (ms) | Mean wait (ms) | Max wait (ms) | Throughput (requests/s) |
|---|---:|---:|---:|---:|
| SSTF | 225.00 | 57.87 | 225.00 | 109.03 |
| SPTF | 148.96 | 23.11 | 148.96 | 136.19 |
| A-SPTF | 103.125 | 123.34 | 390.29 | 79.35 |

A-SPTF reduces the distant request's wait by about 30.8% relative to SPTF, but reduces throughput by about 41.7% and raises global maximum wait. The long seek to the distant request delays the local stream. The result illustrates a trade-off, not unconditional improvement.

Run `node experiment.js > threshold_experiment.csv` to reproduce the included eight-threshold sweep (requires Node.js). Plot threshold vs distant wait and throughput using the CSV. Thresholds below 150 ms activate the aging rule in this particular workload; at 150 ms or above, it matches SPTF. A small threshold is not necessarily better. Try other workload presets and vary RPM and seek speed to discover different results.

## Validation

`python test_parity.py` requires Python 3, g++ and Node.js. It compiles the C++ source, extracts the browser's simulation engine, and runs 63 deterministic workloads (including static, hotspot, duplicates, delayed arrivals, boundary cylinders 50 seeded random workloads and seven extra static batches). It checks all ten policies for identical request service orders and numerical metric agreement, unique completion, no dispatch before arrival, contiguous events and correct head movement. Passed 630 policy/workload comparisons during this upgrade. Static tests also check the exact seek formula and HARP’s mean-response comparison. JavaScript syntax was also checked. The self-contained HTML content was smoke-tested in Chromium (table, graph, new policies, playback, stepping, presets and CSV downloads). Direct file:// navigation was blocked by the test environment policy, so verify opening the file on your own machine before presenting.

## Suggested presentation (5–7 minutes)

1. Problem: conventional seek-optimized policies can repeatedly bypass a distant request during a local stream.
2. Baseline: show the textbook static queue, compare algorithms, then explain why static queues cannot capture ongoing arrivals.
3. Model: draw arrival -> pending queue -> policy selection -> seek -> rotation -> transfer -> completion. Explain non-preemptive events.
4. Contribution: explain the A-SPTF aging override using the two branches above. Compare with ordinary SPTF.
5. Demo: load hotspot workload and inspect R1 wait cards. Select A-SPTF, inspect the trace for `Aging override: oldest overdue`. Change T to 25, 100, 150 ms and observe the throughput/distant-wait trade-off. Export CSV.
6. Results and limitations: show the threshold experiment, explain why A-SPTF does not always improve aggregate metrics, and mention the simulation assumptions and engine consistency tests.

Before submission, run your own additional experiments, inspect the implementation, and follow your course rules for disclosing AI-assisted work. Do not claim this heuristic or the existing algorithms as a new invention.

## Added policies: OPT-SEEK and HARP

The original dashboard layout, controls, C++ CLI input and CSV formats are retained. No Python server is needed. Both C++ and embedded JavaScript implement the same ten policies.

**OPT-SEEK:** For a simultaneous batch with requested cylinder extremes L and R and starting head H, the minimum total movement is (R-L) + min(|H-L|, |H-R|). Visit the closer extreme first while serving requests along the route, then traverse to the other extreme. This is exact for simultaneous arrivals, with no required final head position. For staggered arrivals, recompute the minimum-seek route of the currently ready requests at each dispatch; that is an online heuristic, not a global optimum.

**HARP (Horizon-Aware Response Planner):** For up to eight simultaneous requests, branch-and-bound searches service orders to minimize the sum of completion times (equivalent to mean response time when all arrivals are equal). For larger simultaneous batches it chooses the lowest mean response among nine other policies and its own look-ahead route. For staggered arrivals, it uses only ready requests: shortlist up to eight by predicted finish, age and seek; evaluate routes of up to three dispatches; penalize predicted overdue wait; force the oldest at twice the threshold. The online mode can perform worse than another scheduler. No universal superiority or hard wait guarantee is claimed.

**Demo:** Use the original default settings (head 53, 7200 RPM, seek 1, direction up). Load Textbook static queue to see OPT-SEEK movement of 208 cylinders. Load Exact response demo to see HARP improve mean response compared with the original policies. Load Online look-ahead demo and set the aging threshold to 200 ms, then Run comparison. These are selected examples, not a representative benchmark.
