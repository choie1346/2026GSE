"""Compare identical finite scenes and capture the game's actual framebuffer."""
import argparse
import json
import os
from pathlib import Path
import statistics
import subprocess

from PIL import Image

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument("label")
parser.add_argument("--width", type=int, default=1600)
parser.add_argument("--height", type=int, default=1000)
parser.add_argument("--frames", type=int, default=180)
parser.add_argument("--scenes", nargs="+", default=["village", "forest", "lake"])
parser.add_argument("--quality")
parser.add_argument("--stride", type=int, default=1)
parser.add_argument("--selftest", action="store_true")
args = parser.parse_args()
out = root / "verification" / "atmosphere" / args.label
out.mkdir(parents=True, exist_ok=True)
report = {}
for scene in args.scenes:
    profile = out / f"{scene}.jsonl"
    profile.unlink(missing_ok=True)
    env = os.environ.copy()
    env.update(SG_BENCHMARK_FRAMES=str(args.frames), SG_BENCHMARK_SCENE=scene,
               SG_BENCHMARK_WIDTH=str(args.width), SG_BENCHMARK_HEIGHT=str(args.height),
               SG_SEED="12345", SG_VSYNC="0", SG_MONITOR="0", SG_PROFILE="2",
               SG_PROFILE_FRAME_STRIDE=str(args.stride), SG_PROFILE_PATH=str(profile),
               SG_CAPTURE_PATH=str(out / f"{scene}.ppm"),
               SG_WORLD_SELFTEST="1" if args.selftest and scene == "village" else "0",
               SG_CHARACTER_SELFTEST="1" if args.selftest and scene == "village" else "0")
    if args.selftest and scene == "village":
        env["SG_LAYOUT_REPORT_PATH"] = str((out / "layout.json").relative_to(root))
    if args.quality:
        env["SG_QUALITY"] = args.quality
    else:
        env.pop("SG_QUALITY", None)
    with (out / f"{scene}.log").open("w", encoding="utf-8") as log:
        subprocess.run([str(root / "x64/Release/MoonlitOpenWorld.exe")], cwd=root,
                       env=env, check=True, timeout=180, stdout=log, stderr=subprocess.STDOUT)
    Image.open(out / f"{scene}.ppm").save(out / f"{scene}.png")
    (out / f"{scene}.ppm").unlink()
    rows = [json.loads(line) for line in profile.read_text(encoding="utf-8").splitlines()]
    frames = [r for r in rows if r.get("event") == "frame" and r["frame_id"] > 60]
    assert all(r["frame_id"] % args.stride == 0 for r in frames)
    times = sorted(r["frame_interval_ms"] for r in frames)
    gpu = [r["gpu_ms"] for r in rows if r.get("event") == "gpu_pass"
           and r["frame_id"] > 60 and r["pass"] == "world"]
    errors = sorted({k for r in frames for k in r["counters"] if k.startswith("opengl.error.")})
    assert not errors, errors
    report[scene] = dict(width=args.width, height=args.height, samples=len(times),
                         median_ms=round(statistics.median(times), 3),
                         p95_ms=round(times[min(len(times)-1, int(len(times)*.95))], 3),
                         median_fps=round(1000/statistics.median(times), 1),
                         average_fps=round(1000/statistics.mean(times), 1),
                         world_gpu_ms=round(statistics.median(gpu), 3) if gpu else None,
                         draw_calls=statistics.median(r["gauges"]["render.draw_calls"] for r in frames),
                         vertices=statistics.median(r["gauges"]["render.vertices_submitted"] for r in frames),
                         gl_errors=errors)
    if args.selftest and scene == "village":
        assert "OPEN_WORLD_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "HUD_INPUT_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "VILLAGE_LAYOUT_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "STORY_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "CAMPAIGN_INTEGRATION_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "LIVING_VILLAGE_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "MAYOR_HOUSE_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "COMBAT_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "SUMMON_LIFECYCLE_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "CHARACTER_INPUT_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "CAMERA_COLLISION_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "TITLE_INPUT_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "SUPPLIES_DIALOGUE_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "AUDIO_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "AUDIO_UI_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "HUD_TITLE_ASPECT_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "NARRATIVE_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "MEMORY_UI_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
        assert "NARRATIVE_LAYOUT_SELFTEST PASS" in (out / f"{scene}.log").read_text(encoding="utf-8")
    print(scene, json.dumps(report[scene]), flush=True)
(out / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
