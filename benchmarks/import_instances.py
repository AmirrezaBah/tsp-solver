#!/usr/bin/env python3
"""Import the exact benchmark instances from an authorized ZIP or directory."""
import argparse
import hashlib
from pathlib import Path, PurePosixPath
import re
import zipfile

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = dict(re.findall(
    r"^\d+ (\S+\.tsp) ([0-9a-f]{64})$",
    (ROOT / "run_tsp_campaign.sh").read_text(), re.M))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="ZIP archive or directory containing original .tsp files")
    args = parser.parse_args()
    if len(MANIFEST) != 21:
        parser.error("Expected 21 manifest entries")
    if args.source.is_dir():
        candidates = [(p.name, p.read_bytes()) for p in args.source.rglob("*.tsp") if p.name in MANIFEST]
    elif zipfile.is_zipfile(args.source):
        with zipfile.ZipFile(args.source) as archive:
            candidates = [(PurePosixPath(info.filename).name, archive.read(info))
                          for info in archive.infolist()
                          if PurePosixPath(info.filename).name in MANIFEST]
    else:
        parser.error("Provide an existing directory or ZIP archive")
    verified = {}
    for name, data in candidates:
        # Some archives differ only in newline encoding. Accept only the exact expected bytes.
        lf = data.replace(b"\r\n", b"\n")
        for version in (data, lf, lf.replace(b"\n", b"\r\n")):
            if hashlib.sha256(version).hexdigest() == MANIFEST[name]:
                verified[name] = version
                break
    missing = sorted(MANIFEST.keys() - verified.keys())
    if missing:
        parser.error("Missing or checksum-mismatched instances: " + ", ".join(missing))
    target = ROOT / "instances"
    target.mkdir(exist_ok=True)
    extra = sorted(p.name for p in target.glob("*.tsp") if p.name not in MANIFEST)
    if extra:
        parser.error("Remove unexpected instance files first: " + ", ".join(extra))
    for name, data in verified.items():
        (target / name).write_bytes(data)
    print(f"Imported and verified {len(verified)} instances into {target}")

if __name__ == "__main__":
    main()
