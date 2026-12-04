#!/usr/bin/env python3
"""Format or check the bridge C++ sources."""
import argparse
import os
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tool", default=os.environ.get("CLANG_FORMAT", "clang-format"))
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    sources = sorted(path for part in ("firmware", "tests") for path in (root / part).rglob("*")
                     if path.suffix in (".cpp", ".h", ".ino"))
    mode = ["-i"] if args.write else ["--dry-run", "--Werror"]
    subprocess.run([args.tool, *mode, *(str(path) for path in sources)], check=True)


if __name__ == "__main__":
    main()
