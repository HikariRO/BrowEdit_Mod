import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "hybrid"))
from worker import audit, read_snapshot, bank_distances, spatial_metrics

class HybridTests(unittest.TestCase):
    def fixtures(self, w=6, h=5):
        ground = np.zeros((h,w), dtype=[("z","<f4",(4,)),("faces","u1")])
        cells = np.zeros((2*h,2*w), dtype=[("z","<f4",(4,)),("type","u1")])
        return ground, cells

    def test_quality(self):
        g,t = self.fixtures()
        a=audit(g,t)
        self.assertEqual(a["cells"],99)
        self.assertEqual(a["regions"],1)
        self.assertEqual(a["largest"],99)
        self.assertFalse(any(a[k] for k in a if k not in ("cells","regions","largest")))
        t["type"][:,5]=1
        self.assertEqual(audit(g,t)["regions"],2)
        t["type"][3,5]=0
        self.assertEqual(audit(g,t)["regions"],1)
        t["type"][1,1]=7
        t["z"][2,2]=5
        t["z"][4,4,0]=float("nan")
        g["z"][0,0]=4
        a=audit(g,t)
        self.assertEqual(a["invalid_types"],1)
        self.assertEqual(a["nonfinite"],1)
        self.assertEqual(a["missing_faces"],2)
        self.assertGreater(a["unsupported_height"],0)
        self.assertGreater(a["walk_edge_gaps"],0)
        g["faces"][0,0]=3
        self.assertEqual(audit(g,t)["missing_faces"],0)

    def test_spatial_metrics(self):
        _, t = self.fixtures(20,20)
        a = spatial_metrics(t)
        t["type"][:] = 1
        t["type"][1:-1, 10:12] = 0
        b = spatial_metrics(t)
        self.assertGreater(a["open"], b["open"])
        self.assertEqual(b["narrow"], 100.)
        self.assertEqual(b["relief"], 0.)
        t["type"][:] = 1
        self.assertEqual(spatial_metrics(t), dict(narrow=0.,open=0.,relief=0.))

    def test_bank_exact(self):
        rng=np.random.default_rng(42)
        for h,w in ((1,1),(5,7),(15,21),(32,13)):
            for mode in ("empty","full","random"):
                floor=(rng.random((h,w))<.2) if mode=="random" else np.full((h,w),mode=="full")
                coords=np.argwhere(floor)
                for width in (1,4,12):
                    # Independent brute force of the four vertices of each tile.
                    expected=np.full((h+1,w+1),width)
                    for y in range(h+1):
                        for x in range(w+1):
                            if len(coords):
                                ds=np.maximum(np.maximum(coords[:,0]-y,y-coords[:,0]-1),0)+np.maximum(np.maximum(coords[:,1]-x,x-coords[:,1]-1),0)
                                expected[y,x]=min(width,int(ds.min()))
                    np.testing.assert_array_equal(bank_distances(floor,width),expected)

    def test_bad_snapshot(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"x"
            p.write_bytes(b"HROAUD01"+b"\x00"*8)
            with self.assertRaises(ValueError):read_snapshot(p)

    def test_native_interop(self):
        exe=os.environ.get("HRO_HYBRID_TEST_EXE")
        if not exe:self.skipTest("C++ fixture not provided")
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"snapshot.bin"
            output=subprocess.check_output([exe,str(p)],text=True)
            a=audit(*read_snapshot(p))
            self.assertIn(f"Snapshot C++: {a['cells']} / {a['regions']} / {a['largest']}",output)
            self.assertEqual(a["regions"],1)
            for k in ("invalid_types","nonfinite","missing_faces","redundant_faces","unsupported_height","walk_edge_gaps"):
                self.assertEqual(a[k],0,k)
            report=Path(d)/"report.txt"
            subprocess.run([sys.executable,str(ROOT/"hybrid/worker.py"),str(p),str(report)],check=True)
            self.assertTrue(report.read_text(encoding="utf-8").startswith("HROAUD01\n"))

if __name__=="__main__":unittest.main()
