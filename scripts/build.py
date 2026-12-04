#!/usr/bin/env python3
"""Compile Leonardo firmware without using the user's Arduino board configuration."""
import argparse
import json
import os
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[1]
CORE = "arduino:avr@1.8.8"
LIBRARY = "USB Host Shield Library 2.0@1.7.0"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", default=os.environ.get("ARDUINO_CLI", "arduino-cli"))
    parser.add_argument("--state", type=Path, default=ROOT / "build" / "arduino")
    parser.add_argument("--output", type=Path, default=ROOT / "build" / "firmware")
    parser.add_argument("--diagnostics", action="store_true")
    args = parser.parse_args()
    state = args.state.resolve()
    output = args.output.resolve()
    state.mkdir(parents=True, exist_ok=True)
    output.mkdir(parents=True, exist_ok=True)
    config = state / "arduino-cli.json"
    config.write_text(json.dumps({"directories": {
        "data": str(state / "data"),
        "downloads": str(state / "downloads"),
        "user": str(state / "sketchbook"),
    }}, indent=2), encoding="utf-8")
    cli = [args.cli, "--config-file", str(config)]
    subprocess.run([args.cli, "version"], check=True)
    if not (state / "data" / "package_index.json").is_file():
        subprocess.run([*cli, "core", "update-index"], check=True)
    subprocess.run([*cli, "core", "install", CORE], check=True)
    subprocess.run([*cli, "lib", "install", LIBRARY], check=True)

    properties = {
        "build.vid": "0x2341",
        "build.pid": "0x8036",
        "build.usb_product": '"Arduino Leonardo"',
        "build.usb_manufacturer": '"Arduino LLC"',
    }
    if args.diagnostics:
        properties["compiler.cpp.extra_flags"] = "-DBRIDGE_DIAGNOSTICS=1"
    flags = [flag for key, value in properties.items()
             for flag in ("--build-property", f"{key}={value}")]
    subprocess.run(
        [*cli, "compile", "--fqbn", "arduino:avr:leonardo", "--warnings", "default",
         "--build-path", str(state / ("diagnostics" if args.diagnostics else "compile")),
         "--output-dir", str(output), *flags, str(ROOT / "firmware" / "LeonardoHIDMouseBridge")],
        check=True,
    )


if __name__ == "__main__":
    main()
