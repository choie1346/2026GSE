import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from analyze_performance import analyze


class AnalysisTests(unittest.TestCase):
    def test_rotation_deduplication_warmup_and_delayed_gpu(self):
        def frame(number):
            return dict(schema_version=1, event="frame", session_id="run", frame_id=number,
                        scene="forest", frame_interval_ms=10, cpu_scopes={}, counters={},
                        gauges={"render.draw_calls":5}, logging_ms_previous=.01)
        gpu = dict(schema_version=1, event="gpu_pass", session_id="run", frame_id=2,
                   available_at_frame_id=4, pass_name="world", gpu_ms=2)
        gpu["pass"] = gpu.pop("pass_name")
        with tempfile.TemporaryDirectory() as folder:
            paths = [Path(folder) / name for name in ("old.jsonl", "current.jsonl")]
            paths[0].write_text("\n".join(json.dumps(x) for x in (frame(1), frame(2))), encoding="utf-8")
            paths[1].write_text("\n".join(json.dumps(x) for x in (frame(2), frame(3), gpu)) + '\n{"truncated":', encoding="utf-8")
            result = analyze(paths, 1)
        report = result["reports"][0]
        self.assertEqual(report["retained_frames"], 2)
        self.assertEqual(report["fps_from_mean_interval"], 100)
        self.assertEqual(report["gpu_frame_coverage"]["world"], .5)
        self.assertEqual(report["gpu_pass_ms"]["world"]["mean"], 2)
        self.assertNotIn("ui", report["gpu_pass_ms"])
        self.assertEqual(len(result["invalid_json_lines"]), 1)


if __name__ == "__main__":
    unittest.main()
