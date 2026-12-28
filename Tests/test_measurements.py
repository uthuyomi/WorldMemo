"""All numbers here are synthetic fixtures for checking the report math."""
from pathlib import Path
import tempfile
import unittest

from Tools import measurements as meter


class Measurements(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def fixture(self, name, base, extra):
        path = self.root/name
        path.mkdir()
        with (path/"timings.csv").open("w",encoding="ascii") as f:
            f.write("count,phase,frames," + ",".join(meter.TIMINGS) + "\n")
            for n in meter.SIZES:
                for phase in meter.PHASES:
                    value = base if phase=="idle" else base+extra
                    f.write(f"{n},{phase},600," + ",".join([str(value)]*len(meter.TIMINGS))+"\n")
        with (path/"result.txt").open("w",encoding="utf8") as f:
            f.write("this line stays private\n")
            for n in meter.SIZES:
                f.write(f"n={n} mean_commit_ms={base} mean_first32_ms={base} mean_search_ms={base}\n")
                f.write(f"n={n} notebook_first_paint_ms={base}\n")
            f.write("PASS benchmark\n")
        return path

    def test_paired_delta_and_sanitized_tables(self):
        paths=[self.fixture("a",5,13),self.fixture("b",10,1),self.fixture("c",20,4)]
        out=self.root/"tables"
        result=meter.summarize(paths,out)
        self.assertEqual(result[100]["mean_search_ms"],10)
        self.assertEqual(result[10000]["markers"]["paired_delta_ms"],4)
        for stem, count in [("frames",27),("operations",9)]:
            text=(out/(stem+".csv")).read_text(encoding="ascii")
            self.assertNotIn("private\n",text)
            self.assertEqual(len(text.splitlines()),count+1)
        with self.assertRaises(FileExistsError):
            meter.summarize(paths,out)

    def test_missing_or_repeated_measurement(self):
        path=self.fixture("a",1,1)
        with self.assertRaises(ValueError):
            meter.summarize([path,path])
        table=path/"timings.csv"
        original=table.read_text(encoding="ascii")
        for change in (original.replace("600","150"), original.replace(",1,",",nan,"),
                       original.replace("idle","notebook"),"\n".join(original.splitlines()[:-1])):
            table.write_text(change,encoding="ascii")
            with self.assertRaises(ValueError):
                meter.summarize([path])
        table.write_text(original,encoding="ascii")
        (path/"result.txt").write_text("FAIL test", encoding="utf8")
        with self.assertRaises(ValueError):
            meter.summarize([path])


if __name__ == "__main__":
    unittest.main()
