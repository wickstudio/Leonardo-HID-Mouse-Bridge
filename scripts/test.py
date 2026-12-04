#!/usr/bin/env python3
"""Build and run the hardware-independent bridge tests."""
import argparse
import os
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default=os.environ.get("CXX", "c++"))
    parser.add_argument("--driver-arg", action="append", default=[])
    parser.add_argument("--sanitize", action="store_true")
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build" / "native")
    args = parser.parse_args()
    args.build_dir.mkdir(parents=True, exist_ok=True)
    binary = args.build_dir.resolve() / ("bridge-tests.exe" if os.name == "nt" else "bridge-tests")
    source = ROOT / "firmware" / "LeonardoHIDMouseBridge"
    flags = ["-std=c++11", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-O2"]
    if args.sanitize:
        flags += ["-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
    subprocess.run(
        [args.compiler, *args.driver_arg, *flags, "-I", str(source),
         str(ROOT / "tests" / "unit" / "bridge_tests.cpp"),
         *(str(source / f"{name}.cpp") for name in ("HidReports", "UsbConfiguration", "MouseQueue")),
         "-o", str(binary)],
        check=True,
    )
    subprocess.run([str(binary), str(ROOT / "tests" / "fixtures" / "gm08-windows-report.hex")], check=True)


if __name__ == "__main__":
    main()
