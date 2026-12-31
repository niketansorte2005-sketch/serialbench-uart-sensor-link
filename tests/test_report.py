import csv
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path
from tools.report import load_trace, summarize, create_report, COLUMNS

ROOT = Path(__file__).resolve().parents[1]

class TraceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.path = Path(cls.tmp.name) / "trace.csv"
        subprocess.run([str(ROOT / "build/link_lab"), str(cls.path)], check=True)
        cls.rows = load_trace(cls.path)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_demo_counters(self):
        summary = summarize(self.rows)
        self.assertEqual(summary["observations"], 17)
        self.assertEqual({k: summary[k] for k in ("accepted","missing","duplicates","stale","invalid","resets")},
                         dict(accepted=8,missing=3,duplicates=1,stale=2,invalid=2,resets=1))

    def test_status_transitions(self):
        observed = {r["scenario"]:r["status"] for r in self.rows}
        for scenario, status in {"startup":"waiting","steady":"healthy","delayed":"degraded",
                "link_silent":"offline","dropped_packets":"degraded","corrupt_crc":"degraded",
                "reboot_recovery":"healthy","cable_disconnected":"offline"}.items():
            self.assertEqual(observed[scenario], status)

    def test_stale_keeps_last_sample(self):
        stale = next(r for r in self.rows if r["scenario"] == "old_packet")
        self.assertEqual((stale["seq"], stale["adc"]), (7,1760))
        stale = next(r for r in self.rows if r["scenario"] == "previous_boot")
        self.assertEqual((stale["boot"],stale["seq"]), (2,0))

    def test_report_files_and_markup(self):
        out = Path(self.tmp.name)/"report"
        self.assertEqual(create_report(self.rows,out)["final_status"],"offline")
        self.assertIn("Synthetic", (out/"timeline.svg").read_text())
        ET.parse(out/"timeline.svg")
        self.assertIn("old_packet", (out/"report.html").read_text())
        self.assertTrue((out/"summary.json").is_file())

    def test_malformed_header(self):
        bad = Path(self.tmp.name)/"bad.csv"
        bad.write_text("time_ms,event\n0,tick\n")
        with self.assertRaisesRegex(ValueError,"columns"):
            load_trace(bad)

    def test_counter_regression(self):
        bad = Path(self.tmp.name)/"backwards.csv"
        with bad.open("w",newline="") as f:
            writer = csv.DictWriter(f, fieldnames=COLUMNS)
            writer.writeheader()
            writer.writerows([self.rows[5],dict(self.rows[6],accepted=1)])
        with self.assertRaisesRegex(ValueError,"backward"):
            load_trace(bad)

    def test_invalid_adc(self):
        bad = Path(self.tmp.name)/"adc.csv"
        with bad.open("w",newline="") as f:
            writer = csv.DictWriter(f, fieldnames=COLUMNS)
            writer.writeheader()
            writer.writerow(dict(self.rows[1],adc=4096))
        with self.assertRaisesRegex(ValueError,"out of range"):
            load_trace(bad)

    def test_escaping_in_report(self):
        rows = [dict(self.rows[0], scenario='<script>alert("x")</script>')]
        out = Path(self.tmp.name)/"escape"
        create_report(rows, out)
        self.assertNotIn("<script>",(out/"report.html").read_text())
        ET.parse(out/"timeline.svg")

if __name__ == "__main__":
    unittest.main()
