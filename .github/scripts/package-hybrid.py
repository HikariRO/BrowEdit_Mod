"""Bundle the same setup-python interpreter used by CI, with pinned wheels.
The application never installs anything at runtime or uses a system Python.
"""
import os
import shutil
import subprocess
import sys
import tempfile
import struct
from pathlib import Path

root=Path(__file__).resolve().parents[2]
target=Path(sys.argv[1]).resolve()/"hybrid"
runtime=target/"runtime"
base=Path(sys.base_prefix)
if sys.platform!="win32" or sys.version_info[:2]!=(3,12):
    raise RuntimeError("Expected Windows Python 3.12 from setup-python")
runtime.mkdir(parents=True,exist_ok=False)
for name in ("python.exe","python312.dll","python3.dll","LICENSE.txt"):
    shutil.copy2(base/name,runtime/name)
for name in base.glob("vcruntime*.dll"):
    # glob returns an absolute Path; append only its basename.
    shutil.copy2(name,runtime/name.name)
shutil.copytree(base/"DLLs",runtime/"DLLs",ignore=shutil.ignore_patterns("__pycache__","*.pdb"))
shutil.copytree(base/"Lib",runtime/"Lib",ignore=shutil.ignore_patterns(
    "site-packages","__pycache__","test","tests","*.pyc"))
shutil.copy2(root/"hybrid/worker.py",target/"worker.py")
shutil.copy2(root/"hybrid/requirements.txt",target/"requirements.txt")
subprocess.run([sys.executable,"-m","pip","install","--disable-pip-version-check",
                "--only-binary=:all:","--no-deps","--no-compile",
                "--target",str(runtime/"Lib/site-packages"),"-r",
                str(root/"hybrid/requirements.txt")],check=True)
# Run from a different directory without a system Python or user site.
env=os.environ.copy()
# CPython normalizes Windows environment keys to uppercase. A regular
# dict copy no longer performs case-insensitive lookup.
windows=Path(os.environ.get("SYSTEMROOT") or os.environ["WINDIR"])
env["SYSTEMROOT"]=str(windows)
env["PATH"]=os.pathsep.join(map(str,(runtime,windows/"System32",windows)))
with tempfile.TemporaryDirectory() as d:
    subprocess.run([str(runtime/"python.exe"),"-I","-B","-c",
                    "import sys, pathlib, numpy, scipy; r=pathlib.Path(sys.argv[1]).resolve(); "
                    "assert pathlib.Path(sys.prefix).resolve()==r; "
                    "assert all(pathlib.Path(m.__file__).resolve().is_relative_to(r) for m in (numpy, scipy))",
                    str(runtime)],cwd=d,env=env,check=True)
    p=Path(d)/"snapshot.bin"
    report=Path(d)/"report.txt"
    p.write_bytes(struct.pack("<8sII",b"HROAUD01",2,2)+bytes(4*17*5))
    subprocess.run([str(runtime/"python.exe"),"-I","-B",str(target/"worker.py"),
                    str(p),str(report)],cwd=d,env=env,check=True)
    assert report.read_bytes().startswith(b"HROAUD01\n")
    p.write_bytes(struct.pack("<8sIII",b"HROBANK1",2,2,4)+bytes([1,0,0,0]))
    subprocess.run([str(runtime/"python.exe"),"-I","-B",str(target/"worker.py"),
                    "--banks",str(p),str(report)],cwd=d,env=env,check=True)
    assert report.read_bytes()==b"HROBANK1"+bytes([0,0,1,0,0,1,1,1,2])
print("Runtime híbrido verificado:",target)
