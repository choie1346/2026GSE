"""Run comparable, finite hidden-window scenes and produce an AI-readable report."""
import argparse
import json
import os
from pathlib import Path
import subprocess
from analyze_performance import analyze


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    root = Path(__file__).resolve().parents[1]
    parser.add_argument("--exe", type=Path, default=root / "x64/Release/SimpleGame.exe")
    parser.add_argument("--out", type=Path, default=root / "performance-results")
    parser.add_argument("--frames", type=int, default=240)
    parser.add_argument("--width", type=int, default=1600)
    parser.add_argument("--height", type=int, default=1000)
    parser.add_argument("--timeout", type=float, default=120)
    args = parser.parse_args()
    if args.frames <= 60:
        parser.error("--frames must exceed the 60-frame warmup")
    args.out.mkdir(parents=True, exist_ok=True)
    logs = []
    # Sequential execution avoids competing GPU workloads.
    for scene in ("forest", "village"):
        for batching in (0, 1):
            name = f"{scene}-{'optimized' if batching else 'reference'}"
            path = (args.out / f"{name}.jsonl").resolve()
            env = os.environ.copy()
            env.update(SG_VSYNC="0", SG_SEED="12345", SG_PROFILE="1", SG_PROFILE_FRAME_STRIDE="1",
                       SG_PROFILE_PATH=str(path), SG_BATCHING=str(batching), SG_STATIC_CACHE=str(batching),
                       SG_POSTPROCESS="1", SG_LOG_EVERY_FRAME="0", SG_BENCHMARK_SCENE=scene,
                       SG_BENCHMARK_FRAMES=str(args.frames), SG_BENCHMARK_WIDTH=str(args.width), SG_BENCHMARK_HEIGHT=str(args.height))
            with (args.out / f"{name}.console.txt").open("w", encoding="utf-8") as console:
                subprocess.run([str(args.exe.resolve())], cwd=root, env=env, check=True,
                               timeout=args.timeout, stdout=console, stderr=subprocess.STDOUT)
            logs.append(path)
    report = analyze(logs, 60)
    report["benchmark_conditions"] = dict(hidden_window=True, vsync_requested=0, seed=12345,
                                           width=args.width, height=args.height, frames=args.frames,
                                           reference="same binary, batching and static cache disabled")
    destination = args.out / "report.json"
    destination.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(destination)


if __name__ == "__main__":
    main()
