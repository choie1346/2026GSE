"""Summarize schema-v1 engine JSONL. Standard library only; never modifies logs."""
import argparse
from collections import defaultdict
import json
import math
from pathlib import Path
import statistics


def describe(values):
    values = sorted(values)
    if not values:
        return None
    def percentile(p):
        return values[min(len(values) - 1, max(0, math.ceil(len(values) * p) - 1))]
    return dict(samples=len(values), mean=statistics.mean(values),
                p50=percentile(.5), p95=percentile(.95), p99=percentile(.99), maximum=values[-1])


def analyze(paths, warmup):
    sessions = defaultdict(lambda: dict(metadata={}, frames={}, gpu={}, paths=set(), invalid_lines=0))
    invalid = []
    for path in paths:
        with path.open(encoding="utf-8-sig") as handle:
            for number, line in enumerate(handle, 1):
                try:
                    item = json.loads(line)
                except json.JSONDecodeError:
                    invalid.append(dict(path=str(path), line=number))
                    continue
                if item.get("schema_version") != 1 or "session_id" not in item:
                    continue
                session = sessions[item["session_id"]]
                session["paths"].add(str(path))
                if item["event"] == "session":
                    session["metadata"] = item
                elif item["event"] == "frame":
                    session["frames"][item["frame_id"]] = item
                elif item["event"] == "gpu_pass":
                    session["gpu"][(item["frame_id"], item["pass"])] = item["gpu_ms"]
    reports = []
    for session_id, session in sessions.items():
        scenes = defaultdict(list)
        for frame_id, frame in sorted(session["frames"].items()):
            if frame_id > warmup:
                scenes[frame["scene"]].append(frame)
        for scene, frames in scenes.items():
            cpu, gauges, counters, gpu = (defaultdict(list) for _ in range(4))
            scope_names = set().union(*(f["cpu_scopes"].keys() for f in frames))
            counter_names = set().union(*(f["counters"].keys() for f in frames))
            for frame in frames:
                for name in scope_names:
                    cpu[name].append(frame["cpu_scopes"].get(name, {}).get("total_ms", 0))
                for name in counter_names:
                    counters[name].append(frame["counters"].get(name, 0))
                for name, value in frame["gauges"].items():
                    gauges[name].append(value)
                for name in ("world", "postprocess", "ui"):
                    value = session["gpu"].get((frame["frame_id"], name))
                    if value is not None:
                        gpu[name].append(value)
            intervals = [f["frame_interval_ms"] for f in frames if f["frame_interval_ms"] is not None]
            stats = describe(intervals)
            reports.append(dict(session_id=session_id, scene=scene, source_files=sorted(session["paths"]),
                metadata=session["metadata"], retained_frames=len(frames), warmup_frame_id_cutoff=warmup,
                frame_interval_ms=stats, fps_from_mean_interval=1000 / stats["mean"] if stats and stats["mean"] else None,
                over_120fps_budget_ratio=sum(x > 1000 / 120 for x in intervals) / len(intervals) if intervals else None,
                cpu_scopes_ms={k: describe(v) for k, v in sorted(cpu.items(), key=lambda kv: -statistics.mean(kv[1]))},
                gpu_pass_ms={k: describe(v) for k, v in gpu.items()},
                gpu_frame_coverage={k: len(v) / len(frames) for k, v in gpu.items()},
                gauges={k: describe(v) for k, v in gauges.items()}, counters={k: describe(v) for k, v in counters.items()},
                logging_ms=describe([f["logging_ms_previous"] for f in frames])))
    return dict(schema_version=1, event="analysis", reports=reports, invalid_json_lines=invalid,
                notes=["CPU scopes are inclusive/nested: do not sum them.",
                       "GPU spans are elapsed query time, not GPU utilization.",
                       "Missing GPU samples are unknown, never zero.",
                       "Hidden benchmark FPS does not establish visible-window/VSync performance."])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument("--warmup", type=int, default=60)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    result = analyze(args.logs, args.warmup)
    text = json.dumps(result, ensure_ascii=False, indent=2, allow_nan=False)
    if args.out:
        args.out.write_text(text + "\n", encoding="utf-8")
    else:
        print(text)


if __name__ == "__main__":
    main()
