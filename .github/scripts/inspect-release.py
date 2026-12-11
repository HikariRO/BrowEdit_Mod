"""Verify published ZIPs and extract safely for antivirus inspection. Never execute files."""
import hashlib
import pathlib
import re
import stat
import sys
import zipfile

def digest(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()

def inspect(source, reports, extracted):
    archives = sorted(source.glob("*.zip"))
    if len(archives) != 2 or sum(p.name.endswith("-update.zip") for p in archives) != 1:
        raise ValueError("Expected complete and update ZIPs")
    manifest = []
    members = []
    for archive in archives:
        actual = digest(archive)
        sidecar = archive.with_name(archive.name + ".sha256")
        fields = sidecar.read_text(encoding="ascii").strip().split()
        if len(fields) != 2 or not re.fullmatch(r"[a-fA-F0-9]{64}", fields[0]) or fields[0].lower() != actual or fields[1] != archive.name:
            raise ValueError(f"Checksum mismatch: {archive.name}")
        manifest.append(f"{actual}  {archive.name}")
        destination = extracted / archive.stem
        destination.mkdir(parents=True, exist_ok=False)
        with zipfile.ZipFile(archive) as z:
            seen = set()
            total = 0
            for info in z.infolist():
                name = info.filename.replace("\\", "/")
                parts = name.rstrip("/").split("/")
                key = name.rstrip("/").casefold()
                if parts[0] != "HRO_BrowEdit" or any(p in ("", ".", "..") or ":" in p for p in parts) or key in seen:
                    raise ValueError(f"Unsafe or duplicate ZIP path: {name}")
                seen.add(key)
                if info.flag_bits & 1 or stat.S_ISLNK(info.external_attr >> 16):
                    raise ValueError(f"Encrypted or linked entry: {name}")
                if name.endswith("/"):
                    continue
                total += info.file_size
                if total > 512 * 1024**2 or info.file_size > 128 * 1024**2:
                    raise ValueError("Archive exceeds inspection limits")
                out = destination.joinpath(*parts)
                out.parent.mkdir(parents=True, exist_ok=True)
                with z.open(info) as inp, out.open("xb") as f:
                    while chunk := inp.read(1024 * 1024):
                        f.write(chunk)
                members.append(f"{digest(out)}  {archive.name}/{name}")
            exe = destination / "HRO_BrowEdit/HRO_BrowEdit.exe"
            if not exe.is_file() or exe.stat().st_size == 0:
                raise ValueError("Missing executable")
    (reports / "VERIFIED-SHA256.txt").write_text("\n".join(manifest) + "\n", encoding="ascii")
    (reports / "FILES-SHA256.txt").write_text("\n".join(members) + "\n", encoding="utf-8")

if __name__ == "__main__":
    inspect(*(pathlib.Path(x) for x in sys.argv[1:]))
