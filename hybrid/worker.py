"""Local read-only audit of a generated HRO snapshot (no game resources needed)."""
import argparse
import os
import struct
import time
from pathlib import Path

# These array/morphology kernels do not benefit from nested BLAS pools.
# Avoid oversubscribing the editor while two small jobs may coexist.
for variable in ("OMP_NUM_THREADS","OPENBLAS_NUM_THREADS","MKL_NUM_THREADS"):
    os.environ[variable]="1"

import numpy as np
from scipy import ndimage

MAGIC = b"HROAUD01"
LIMIT = 512
EPSILON = 0.01


def hardware():
    cpu = os.cpu_count() or 1
    if hasattr(os, "sched_getaffinity"):
        cpu = len(os.sched_getaffinity(0))
    ram = 0
    gpu = "no detectada"
    if os.name == "nt":
        import ctypes
        from ctypes import wintypes

        class Memory(ctypes.Structure):
            _fields_ = [("length", wintypes.DWORD), ("load", wintypes.DWORD)] + [
                (k, ctypes.c_ulonglong) for k in (
                    "total", "available", "page", "page_available", "virtual",
                    "virtual_available", "extended_available")]
        mem = Memory()
        mem.length = ctypes.sizeof(mem)
        if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(mem)):
            ram = mem.available
        class Display(ctypes.Structure):
            _fields_ = [("cb", wintypes.DWORD), ("name", wintypes.WCHAR * 32),
                        ("description", wintypes.WCHAR * 128), ("flags", wintypes.DWORD),
                        ("id", wintypes.WCHAR * 128), ("key", wintypes.WCHAR * 128)]
        adapters = []
        for i in range(32):
            d = Display()
            d.cb = ctypes.sizeof(d)
            if not ctypes.windll.user32.EnumDisplayDevicesW(None, i, ctypes.byref(d), 0):
                break
            if d.flags & 1 and d.description not in adapters:
                adapters.append(d.description)
        if adapters:
            gpu = ", ".join(adapters)
    elif hasattr(os, "sysconf"):
        ram = os.sysconf("SC_AVPHYS_PAGES") * os.sysconf("SC_PAGE_SIZE")
        devices = Path("/sys/class/drm")
        if devices.is_dir():
            gpu = ", ".join(p.name for p in devices.glob("card[0-9]") if p.is_dir()) or gpu
    return cpu, ram, gpu


def read_snapshot(path):
    with path.open("rb") as f:
        header = f.read(16)
        if len(header) != 16:
            raise ValueError("cabecera incompleta")
        magic, w, h = struct.unpack("<8sII", header)
        if magic != MAGIC or not (1 <= w <= LIMIT and 1 <= h <= LIMIT):
            raise ValueError("formato o dimensiones invalidos")
        n = w * h
        # GND record: four float32 heights, flags (side=1, front=2).
        gd = np.dtype([("z", "<f4", (4,)), ("faces", "u1")])
        td = np.dtype([("z", "<f4", (4,)), ("type", "u1")])
        expected = 16 + n * 17 * 5
        if os.fstat(f.fileno()).st_size != expected:
            raise ValueError("longitud de snapshot invalida")
        ground = np.frombuffer(f.read(n * 17), gd).reshape(h, w)
        gat = np.frombuffer(f.read(n * 68), td).reshape(h * 2, w * 2)
    return ground, gat


def audit(ground, gat):
    z, faces, gz, types = ground["z"], ground["faces"], gat["z"], gat["type"]
    finite = int((~np.isfinite(z)).sum() + (~np.isfinite(gz)).sum())
    bad_types = int((types > 6).sum())
    walk = np.isin(types, [0, 2, 3, 4, 6])
    walk[-1, :] = False
    walk[:, -1] = False
    labels, regions = ndimage.label(walk)
    counts = np.bincount(labels.ravel())[1:]
    # Match the editor's GND triangles (not bilinear interpolation).
    def sample(u, v):
        if u + v <= 1:
            return z[..., 0] + u * (z[..., 1] - z[..., 0]) + v * (z[..., 2] - z[..., 0])
        return z[..., 3] + (1-u)*(z[..., 2]-z[..., 3]) + (1-v)*(z[..., 1]-z[..., 3])
    different = 0
    for dy in range(2):
        for dx in range(2):
            u, v = dx * .5, dy * .5
            expected = np.stack([sample(u, v), sample(u+.5, v),
                                 sample(u, v+.5), sample(u+.5, v+.5)], axis=-1)
            diff = (np.abs(gz[dy::2, dx::2] - expected) > EPSILON).any(axis=-1)
            different += int((diff & walk[dy::2, dx::2]).sum())
    sx = (np.abs(z[:, :-1, [1,3]] - z[:, 1:, [0,2]]) > EPSILON).any(axis=-1)
    sy = (np.abs(z[:-1, :, [2,3]] - z[1:, :, [0,1]]) > EPSILON).any(axis=-1)
    missing = int((sx & ((faces[:, :-1] & 1)==0)).sum() +
                  (sy & ((faces[:-1, :] & 2)==0)).sum())
    redundant = int((~sx & ((faces[:, :-1] & 1)!=0)).sum() +
                    (~sy & ((faces[:-1, :] & 2)!=0)).sum())
    ex = (np.abs(gz[:, :-1, [1,3]] - gz[:, 1:, [0,2]]) > EPSILON).any(axis=-1)
    ey = (np.abs(gz[:-1, :, [2,3]] - gz[1:, :, [0,1]]) > EPSILON).any(axis=-1)
    gaps = int((ex & walk[:, :-1] & walk[:, 1:]).sum() + (ey & walk[:-1, :] & walk[1:, :]).sum())
    return dict(cells=int(walk.sum()), regions=int(regions), largest=int(counts.max()) if counts.size else 0,
                invalid_types=bad_types, nonfinite=finite, missing_faces=missing,
                redundant_faces=redundant, unsupported_height=different, walk_edge_gaps=gaps)


def spatial_metrics(gat):
    """Independent descriptive metrics, not pass/fail quality judgements."""
    walk = np.isin(gat["type"], [0, 2, 3, 4, 6])
    walk[-1, :] = False
    walk[:, -1] = False
    clearance = ndimage.distance_transform_cdt(np.pad(walk, 1), metric="taxicab")[1:-1, 1:-1][walk]
    z = gat["z"][walk]
    z = z[np.isfinite(z).all(axis=1)].astype(np.float64).mean(axis=1)
    return dict(narrow=float(100*np.mean(clearance<=2)) if clearance.size else 0.,
                open=float(100*np.mean(clearance>=5)) if clearance.size else 0.,
                relief=float(np.percentile(z,90)-np.percentile(z,10)) if z.size else 0.)


def bank_distances(floor, width):
    """Same capped Manhattan distance as hro_rock::build, on shared vertices."""
    h, w = floor.shape
    seeds = np.zeros((h+1,w+1), dtype=bool)
    for dy in (0,1):
        for dx in (0,1):
            seeds[dy:dy+h,dx:dx+w] |= floor
    if not seeds.any():
        return np.full(seeds.shape,width,dtype=np.uint8)
    return np.minimum(ndimage.distance_transform_cdt(~seeds,metric="taxicab"),width).astype(np.uint8)


def bank_file(source, destination):
    with source.open("rb") as f:
        header=f.read(20)
        if len(header)!=20:
            raise ValueError("cabecera invalida")
        magic,w,h,width=struct.unpack("<8sIII",header)
        if magic!=b"HROBANK1" or not(1<=w<=LIMIT and 1<=h<=LIMIT and 1<=width<=12):
            raise ValueError("parametros invalidos")
        if os.fstat(f.fileno()).st_size!=20+w*h:
            raise ValueError("longitud invalida")
        floor=np.frombuffer(f.read(w*h),dtype=np.uint8).reshape(h,w)!=0
    destination.write_bytes(b"HROBANK1"+bank_distances(floor,width).tobytes())


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--banks", action="store_true")
    parser.add_argument("snapshot", type=Path)
    parser.add_argument("report", type=Path)
    args = parser.parse_args()
    if args.banks:
        bank_file(args.snapshot,args.report)
        return
    start = time.perf_counter()
    ground, gat = read_snapshot(args.snapshot)
    result = audit(ground, gat)
    spatial = spatial_metrics(gat)
    cpu, ram, gpu = hardware()
    lines = ["HROAUD01", f"CPU logicas disponibles: {cpu}",
             f"RAM disponible: {ram//(1024**2)} MiB",
             f"Adaptador grafico: {gpu} (sin aceleracion GPU)",
             "Backend: CPU NumPy/SciPy local",
             f"Celdas transitables / regiones / mayor: {result['cells']} / {result['regions']} / {result['largest']}",
             f"Tipos GAT invalidos / alturas no finitas: {result['invalid_types']} / {result['nonfinite']}",
             f"Caras GND ausentes / redundantes: {result['missing_faces']} / {result['redundant_faces']}",
             f"Avisos altura GAT distinta de GND / aristas de marcha: {result['unsupported_height']} / {result['walk_edge_gaps']}",
             f"Espacio estrecho (distancia <=2 GAT) / abierto (>=5): {spatial['narrow']:.1f}% / {spatial['open']:.1f}%",
             f"Desnivel P90-P10 de suelo transitable: {spatial['relief']:.2f}",
             "Las superficies elevadas requieren evidencia del modelo; una diferencia no implica error.",
             f"Calculo y auditoria: {(time.perf_counter()-start)*1000:.1f} ms",
             "No certifica el RSW, el render, los warps ni el cliente real."]
    args.report.write_text("\n".join(lines)+"\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
