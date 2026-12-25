"""Rerender the captured R6 GPU inputs with the delivered R9 RTL in an isolated directory."""
import sys
# Keep scripts/concurrent.py from shadowing the standard library.
if __name__ == "__main__" and sys.path and sys.path[0].endswith("/scripts"):
    sys.path.pop(0)
import argparse
import concurrent.futures
import csv
import hashlib
import json
import os
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CSV = "6edda5f173cba8f6d39ab1f99e8e652e085ee9cd9e2fa2bcd01dd23f1ddbe91a"
INPUT = "9c0de6d666cfca4998828b8ed481308928c251e0a29cb0e9f3d9e24ce8d2757c"
META = "d573030e492f5bc3352b16e4946cfb92825b1d801720874d36f8342c97f9b35f"


def check(ok, detail):
    if not ok:
        raise ValueError(detail)


def update(digest, name, data):
    digest.update(name.encode("ascii") + b"\0")
    digest.update(len(data).to_bytes(8, "little"))
    digest.update(data)


def stage(work):
    raw = (ROOT / "outputs/identical9.csv").read_bytes()
    check(hashlib.sha256(raw).hexdigest() == CSV, "R6 CSV checksum")
    rows = list(csv.DictReader(raw.decode("ascii").splitlines()))
    check(len(rows) == len({r["name"] for r in rows}) == 2404, "R6 manifest")
    digest = hashlib.sha256()
    for row in rows:
        name = row["name"]
        check(re.fullmatch(r"[a-z0-9_]+\.gpu", name), name)
        source = (ROOT / "out/r6oracle" / name).read_bytes()
        update(digest, name, source)
        (work / name).write_bytes(source)
    check(digest.hexdigest() == INPUT, "R6 command bytes")
    print("PASS R6 CSV and 2404 input streams", flush=True)
    return rows


def build(work, jobs):
    env = os.environ.copy()
    dep = Path("/tmp/rr2dep/usr")
    if not shutil.which("verilator") and (dep / "bin/verilator").is_file():
        env.update(PATH=str(dep / "bin") + ":" + env["PATH"],
                   VERILATOR_ROOT=str(dep / "share/verilator"))
    files = ["sim/native.cpp", "generated/atlas.bin"]
    files += ["rtl/" + m + ".sv" for m in ("native", "fine", "wetland")]
    files += ["rtl/" + m + ".hex" for m in
              ("palette", "field_font", "ramp", "glow", "az", "el", "ridges", "clouds")]
    for filename in files:
        dest = work / filename
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / filename, dest)
    subprocess.run(["verilator", "-cc", "--top-module", "native_gpu", "-Wno-WIDTH",
                    "-Mdir", "obj", "rtl/native.sv", "rtl/fine.sv", "rtl/wetland.sv",
                    "--exe", str(work / "sim/native.cpp")], cwd=work, env=env, check=True)
    subprocess.run(["make", "-s", "-C", "obj", "-f", "Vnative_gpu.mk",
                    "-j" + str(jobs), "OPT_FAST=-O3"], cwd=work, env=env, check=True)


def render(work, row):
    name = row["name"]
    summary = subprocess.check_output(["obj/Vnative_gpu", name], cwd=work, timeout=90)
    expected = [name, row["ops"], row["after_bytes"], "960000", row["after_ticks"]]
    check(summary.decode("ascii").strip().split(",") == expected, (name, summary, expected))
    pixels = (work / (name + ".raw")).read_bytes()
    check(len(pixels) == 960000 and hashlib.sha256(pixels).hexdigest() == row["sha256"],
          name + " RGB444")
    meta = (work / (name + ".meta")).read_bytes()
    check(len(meta) == max(4, int(row["ops"]) * 16), name + " command count")
    check((work / (name + ".aux")).stat().st_size == 8720, name + " sideband")
    for suffix in (".raw", ".meta", ".aux"):
        (work / (name + suffix)).unlink()
    return name, meta


def replay(jobs):
    with tempfile.TemporaryDirectory(prefix="r9-replay-", dir="/tmp") as tmp:
        work = Path(tmp)
        rows = stage(work)
        build(work, jobs)
        digest = hashlib.sha256()
        with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
            for i, (name, meta) in enumerate(pool.map(lambda row: render(work, row), rows), 1):
                update(digest, name, meta)
                if i % 200 == 0:
                    print(i, "of", len(rows), flush=True)
        check(digest.hexdigest() == META, "R6 command metadata")
        totals = dict(frames=len(rows), identical_pixels=len(rows)*480000)
        for column, key in [("before_bytes","texture_R6"), ("after_bytes","texture_R9"),
                            ("before_ticks","ticks_R6"), ("after_ticks","ticks_R9")]:
            totals[key] = sum(int(row[column]) for row in rows)
        check(totals == json.loads((ROOT / "outputs/compare9.json").read_bytes()), totals)
        print("PASS RGB444, operations, metadata, texture bytes, ticks", json.dumps(totals))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--jobs", type=int, choices=[1, 2], default=2)
    replay(parser.parse_args().jobs)
