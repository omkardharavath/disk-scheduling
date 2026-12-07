import json
import math
import os
import pathlib
import random
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent
html = (ROOT / "index.html").read_text(encoding="utf-8")
engine_source = html.split('<script id="scheduler-engine">')[1].split("</script>")[0]
node_script = engine_source + """
const fs = require('fs');
const { req, cfg } = JSON.parse(fs.readFileSync(0, 'utf8'));
const results = names.map((_, policy) => simulate(req, cfg, policy));
console.log(JSON.stringify(results));
"""

with tempfile.TemporaryDirectory() as tmp:
    exe = pathlib.Path(tmp) / ("scheduler.exe" if os.name == "nt" else "scheduler")
    js = pathlib.Path(tmp) / "engine.js"
    js.write_text(node_script, encoding="utf-8")
    subprocess.run(
        [
            "g++",
            "-std=c++17",
            "-O2",
            "-Wall",
            "-Wextra",
            "-pedantic",
            str(ROOT / "disk_scheduler.cpp"),
            "-o",
            str(exe),
        ],
        check=True,
    )
    rng = random.Random(42)
    cases = [
        [
            (784, 0),
            (1464, 0),
            (296, 0),
            (976, 0),
            (112, 0),
            (992, 0),
            (520, 0),
            (536, 0),
        ],
        [(1592, 0)] + [((50 + i % 5) * 8 + i % 8, i * 3) for i in range(40)],
        [(0, 200)],
        [(424, 0), (424, 0), (424, 10)],
        [(0, 0), (1599, 0)],
        [(0, 50), (1599, 100)],
    ]
    cases += [
        [(rng.randrange(1600), rng.randrange(300)) for _ in range(rng.randrange(1, 75))]
        for _ in range(50)
    ]
    cases += [
        [(rng.randrange(1600), 0) for _ in range(n)] for n in [2, 4, 6, 8, 9, 15, 30]
    ]
    for case_index, case in enumerate(cases):
        cfg = {
            "head": 53 if case_index < 2 else rng.randrange(200),
            "up": case_index % 2 == 0 or case_index == 1,
            "rpm": [7200, 7200, 5400, 10000][case_index % 4],
            "seek": [1, 1, 0.3, 2][case_index % 4],
            "deadline": [100, 100, 25, 250][case_index % 4],
        }
        req = [dict(block=b, arrival=a) for b, a in case]
        raw = (
            " ".join(
                map(
                    str,
                    [
                        cfg["head"],
                        int(cfg["up"]),
                        cfg["rpm"],
                        cfg["seek"],
                        cfg["deadline"],
                        len(case),
                    ],
                )
            )
            + "\n"
            + "\n".join(f"{b} {a}" for b, a in case)
        )
        cpp = json.loads(
            subprocess.check_output(
                [str(exe), "--json"], input=raw, text=True, timeout=5
            )
        )
        browser = json.loads(
            subprocess.check_output(
                ["node", str(js)],
                input=json.dumps(dict(req=req, cfg=cfg)),
                text=True,
                timeout=5,
            )
        )
        assert len(cpp) == len(browser) == 10
        for c, b in zip(cpp, browser):
            assert c["name"] == b["name"]
            assert c["order"] == b["order"] and sorted(b["order"]) == list(
                range(len(case))
            ), (case_index, c, b)
            for k, v in c.items():
                if k not in ("name", "order"):
                    assert math.isclose(v, b[k], rel_tol=1e-8, abs_tol=1e-7), (
                        case_index,
                        k,
                        v,
                        b[k],
                    )
            events = b["events"]
            assert all(
                e["start"] <= e["seekEnd"] + 1e-8 <= e["end"] + 2e-8 for e in events
            )
            assert all(
                e["start"] >= req[e["id"]]["arrival"] - 1e-8
                for e in events
                if e["id"] >= 0
            )
            assert all(
                abs(events[i]["end"] - events[i + 1]["start"]) < 1e-7
                for i in range(len(events) - 1)
            )
            assert b["movement"] == sum(abs(e["to"] - e["from"]) for e in events)
        if len({a for _, a in case}) == 1:
            lo = min(b // 8 for b, _ in case)
            hi = max(b // 8 for b, _ in case)
            assert cpp[8]["movement"] == hi - lo + min(
                abs(cfg["head"] - lo), abs(cfg["head"] - hi)
            )
            assert (
                cpp[9]["avgResponse"] <= min(r["avgResponse"] for r in cpp[:9]) + 1e-7
            )
        if case_index == 1:
            print(
                "Hotspot workload, first request wait:",
                [
                    (
                        r["name"],
                        round(next(e["wait"] for e in r["events"] if e["id"] == 0), 2),
                    )
                    for r in browser
                ],
            )
    print(
        f"PASS: {len(cases)} workloads × 10 algorithms; service order, metrics and invariants match."
    )
