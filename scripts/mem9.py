"""Run the standalone RTL memory and arbitration checks under Vivado Xsim."""
from pathlib import Path
import hashlib
import os
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "out" / "mem9"
REPORT = ROOT / "outputs" / "mem9.log"
VIVADO = Path(os.environ["XILINX_VIVADO"])
FILES = ["h13/rtl/cache.sv", "h12/rtl/fabric.sv", "sim/mem9_cache.sv", "sim/mem9_bus.sv"]


def run(name, *args):
    log = OUT / (name + ".stdout")
    exe = VIVADO / "bin" / (name + ".bat")
    with log.open("wb") as target:
        result = subprocess.run([str(exe), *args], cwd=OUT, stdout=target,
                                stderr=subprocess.STDOUT, timeout=300)
    text = log.read_text(errors="replace")
    if result.returncode or any(msg in text for msg in ("ERROR:", "Fatal:", "Error:")):
        raise RuntimeError(text[-2400:])
    return text


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    REPORT.parent.mkdir(parents=True, exist_ok=True)
    manifest = [hashlib.sha256((ROOT / path).read_bytes()).hexdigest() + "  " + path
                for path in FILES + ["generated/h1_map.vh", "scripts/mem9.py"]]
    REPORT.write_text("MEM9 started. No pass result yet.\n", encoding="utf-8")
    run("xvlog", "--sv", "-i", "../../generated", *("../../" + p for p in FILES))
    run("xelab", "mem9_tb", "-s", "mem9")
    transcript = run("xsim", "mem9", "-runall")
    evidence = [s for s in transcript.splitlines() if s.startswith(("CACHE ", "BUS ", "PASS MEM9"))]
    if len(evidence) != 9 or not evidence[-1].startswith("PASS MEM9"):
        raise RuntimeError(transcript[-1800:])
    report = "\n".join(["Xsim MEM9", *manifest, *evidence, ""])
    REPORT.write_bytes(report.encode("utf-8"))
    print(report, end="")


if __name__ == "__main__":
    main()
