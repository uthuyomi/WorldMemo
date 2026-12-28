"""Keep the two user-facing reports in sync with the published, anonymous runs."""
import csv
import math
from pathlib import Path
from statistics import median
import unittest

from Tools import measurements as meter

DOCS = Path(__file__).resolve().parents[1] / "Docs"
LANGUAGES = {
    "en": ("Idle", "Notebook", "Markers"),
    "ja": ("待機", "一覧表示中", "マーカー表示中"),
}


class PublishedMeasurements(unittest.TestCase):
    def rows(self, name, columns):
        with (DOCS / "measurements" / (name + ".csv")).open(encoding="ascii", newline="") as src:
            reader = csv.DictReader(src)
            self.assertEqual(tuple(reader.fieldnames), columns)
            for row in reader:
                self.assertNotIn(None, row)
                self.assertTrue(all(row.values()))
                yield row

    def read_table(self, name, metrics, phases):
        extra = ("phase", "frames") if phases else ()
        results = {}
        for row in self.rows(name, ("run", "count", *extra, *metrics)):
            key = (int(row["run"]), int(row["count"]), row.get("phase"))
            self.assertNotIn(key, results)
            if phases:
                self.assertEqual(int(row["frames"]), 600)
            values = {k: float(row[k]) for k in metrics}
            for key_name, value in values.items():
                self.assertTrue(math.isfinite(value) and value > 0, (key, key_name))
            results[key] = values
        expected = {(r, n, phase) for r in range(1, 4) for n in meter.SIZES
                    for phase in (meter.PHASES if phases else (None,))}
        self.assertEqual(set(results), expected)
        return results

    def assert_cells(self, cells, expected):
        self.assertEqual(len(cells), len(expected))
        for cell, (value, places) in zip(cells, expected):
            self.assertAlmostEqual(float(cell), value, delta=0.50001 * 10**(-places))

    def gpu_table(self, name):
        columns = ("count", "phase", "intervals", "gpu_3d_percent", "dedicated_mib", "frame_mean_ms")
        timings = {}
        for row in self.rows(name, columns):
            key = int(row["count"]), row["phase"]
            self.assertNotIn(key, timings)
            intervals, utilization, memory, frame = (float(row[k]) for k in columns[2:])
            self.assertTrue(intervals.is_integer() and intervals >= 5)
            self.assertTrue(0 <= utilization <= 100)
            self.assertTrue(all(math.isfinite(v) and v > 0 for v in (memory, frame)))
            timings[key] = intervals, utilization, memory, frame
        self.assertEqual(set(timings), {(n, phase) for n in meter.SIZES for phase in meter.PHASES})
        return timings

    def test_observed_background_work(self):
        columns = ("run", "elapsed_ms", "editors", "build_processes")
        observed = {r: [] for r in range(1, 4)}
        for data in self.rows("activity", columns):
            run, elapsed, editors, builders = (int(data[key]) for key in columns)
            self.assertIn(run, observed)
            self.assertGreaterEqual(min(elapsed, editors, builders), 0)
            if observed[run]:
                self.assertGreater(elapsed, observed[run][-1][0])
            observed[run].append((elapsed, editors + builders))
        for language in LANGUAGES:
            report = (DOCS / language / "Verification.md").read_text(encoding="utf8")
            self.assertIn("../measurements/activity.csv", report)
            for run, samples in observed.items():
                self.assertGreater(len(samples), 4)
                busy = sum(number > 0 for _, number in samples)
                self.assertIn(f"{busy}/{len(samples)}", report)

    def test_contention_runs(self):
        self.read_table("contention/frames", meter.TIMINGS, True)
        ops = self.read_table("contention/operations", meter.STORAGE, False)
        gpu = self.gpu_table("contention/gpu")
        values = [median(ops[r, 10000, None][m] for r in range(1, 4)) for m in meter.STORAGE]
        spans, busy, memory, mean = gpu[10000, "notebook"]
        self.assertEqual({v[0] for v in gpu.values()}, {9})
        for language in LANGUAGES:
            text = (DOCS/language/"Verification.md").read_text(encoding="utf8")
            for name in ("operations", "frames", "gpu"):
                self.assertIn("../measurements/contention/" + name + ".csv", text)
            for value in values + [mean]:
                self.assertIn(f"{value:.2f} ms", text)
            self.assertIn(f"{busy:.1f}%", text)
            self.assertIn(f"{memory:.1f} MiB", text)

    def test_capped_windows_gpu_counters(self):
        timings = self.gpu_table("gpu")
        for language, labels in LANGUAGES.items():
            text = (DOCS/language/"Verification.md").read_text(encoding="utf8")
            rows = [[part.strip() for part in line.split("|")[1:-1]]
                    for line in text.splitlines() if line.startswith("| ")]
            for n in meter.SIZES:
                for phase, label in zip(meter.PHASES, labels):
                    matches = [r[2:] for r in rows if len(r) == 6 and r[:2] == [format(n, ","), label]]
                    self.assertEqual(len(matches), 1)
                    self.assert_cells(matches[0], list(zip(timings[n, phase], (0, 1, 1, 2))))

    def test_both_languages_match_the_measured_sessions(self):
        operations = self.read_table("operations", meter.STORAGE, False)
        frames = self.read_table("frames", meter.TIMINGS, True)
        formatted = (("cpu_process_percent", 1), ("game_mean_ms", 2), ("gpu_mean_ms", 2),
                     ("rss_mib", 1), ("private_mib", 1), ("frame_mean_ms", 2), ("frame_p95_ms", 2))
        runs = range(1, 4)
        for language, labels in LANGUAGES.items():
            text = (DOCS/language/"Verification.md").read_text(encoding="utf8")
            tables = [[part.strip() for part in line.split("|")[1:-1]]
                      for line in text.splitlines() if line.startswith("| ")]
            for n in meter.SIZES:
                rows = [row for row in tables if row and row[0] == format(n, ",")]
                with self.subTest(language=language, count=n):
                    storage = [row for row in rows if len(row) == 5]
                    self.assertEqual(len(storage), 1)
                    self.assert_cells(storage[0][1:], [
                        (median(operations[r, n, None][k] for r in runs), 2) for k in meter.STORAGE
                    ])
                    for phase, label in zip(meter.PHASES, labels):
                        phases = [row for row in rows if len(row) == 10 and row[1] == label]
                        self.assertEqual(len(phases), 1)
                        row = phases[0]
                        self.assert_cells(row[2:-1], [
                            (median(frames[r, n, phase][k] for r in runs), places)
                            for k, places in formatted
                        ])
                        if phase == "idle":
                            self.assertEqual(row[-1], "—")
                        else:
                            paired = median(frames[r, n, phase]["frame_mean_ms"] -
                                            frames[r, n, "idle"]["frame_mean_ms"] for r in runs)
                            self.assert_cells(row[-1:], [(paired, 2)])


if __name__ == "__main__":
    unittest.main()
