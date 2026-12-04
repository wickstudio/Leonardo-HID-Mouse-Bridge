#!/usr/bin/env python3
"""Prepare a local firmware release with checksums and corresponding source."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
from zipfile import ZIP_DEFLATED, ZipFile


ROOT = Path(__file__).resolve().parents[1]
SKETCH = "LeonardoHIDMouseBridge"
APPLICATION_LIMIT = 0x7000
SRAM_LIMIT = 2560


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def application_image(contents):
    image = {}
    base = 0
    end = False
    for line in contents.splitlines():
        if not line:
            continue
        if end or not line.startswith(b":"):
            raise ValueError("Invalid Intel HEX record sequence")
        record = bytes.fromhex(line[1:].decode("ascii"))
        if len(record) < 5 or len(record) != record[0] + 5 or sum(record) & 255:
            raise ValueError("Invalid Intel HEX length or checksum")
        address = int.from_bytes(record[1:3], "big")
        kind, payload = record[3], record[4:-1]
        if kind == 0:
            for offset, value in enumerate(payload):
                location = base + address + offset
                if location in image or location >= APPLICATION_LIMIT:
                    raise ValueError("Overlapping Intel HEX records or address outside the application")
                image[location] = value
        elif kind == 1 and not payload and not address:
            end = True
        elif kind in (2, 4) and len(payload) == 2 and not address:
            base = int.from_bytes(payload, "big") << (4 if kind == 2 else 16)
        else:
            raise ValueError("Unsupported Intel HEX record")
    if not end or not image or min(image):
        raise ValueError("Incomplete Leonardo application image")
    data = bytes(image.get(i, 255) for i in range(max(image) + 1))
    if bytes.fromhex("12 01 00 02 ef 02 01 40 41 23 36 80") not in data:
        raise ValueError("Firmware does not advertise the standard Arduino Leonardo VID/PID")
    return image


def project_files():
    status = subprocess.check_output(
        ["git", "status", "--porcelain", "--untracked-files=normal"], cwd=ROOT
    )
    if status:
        raise ValueError("Prepare release artifacts from a clean Git working tree")
    names = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT).split(b"\0")
    for name in names:
        if not name:
            continue
        file = Path(name.decode("utf-8"))
        if file.suffix in (".bin", ".eep", ".elf", ".zip") or (
            file.suffix == ".hex" and file.parts[:2] != ("tests", "fixtures")
        ):
            raise ValueError(f"Unexpected generated or private Git file {file}")
        yield file.as_posix(), ROOT / file


def library_path(state):
    libraries = state / "sketchbook" / "libraries"
    for library in libraries.iterdir():
        metadata = library / "library.properties"
        if metadata.is_file():
            properties = metadata.read_text(encoding="utf-8-sig").splitlines()
            if "name=USB Host Shield Library 2.0" in properties and "version=1.7.0" in properties:
                return library
    raise ValueError("Pinned USB Host Shield Library 2.0 was not found in isolated build state")


def tree_entries(prefix, directory):
    for file in sorted(directory.rglob("*")):
        if file.is_file() and not file.is_symlink() and ".git" not in file.relative_to(directory).parts:
            if file.suffix not in (".bin", ".elf", ".hex", ".eep"):
                yield f"{prefix}/{file.relative_to(directory).as_posix()}", file


def static_sram(state, binary):
    tool_root = state / "data" / "packages" / "arduino" / "tools" / "avr-gcc"
    tools = sorted(tool_root.glob("*/bin/avr-size")) + sorted(tool_root.glob("*/bin/avr-size.exe"))
    if len(tools) != 1:
        raise ValueError("Expected one pinned AVR size tool in the isolated build state")
    sections = subprocess.check_output([str(tools[0]), "-A", str(binary)], text=True)
    sizes = {name: int(size) for name, size in
             re.findall(r"^(\.data|\.bss|\.noinit)\s+(\d+)\b", sections, re.MULTILINE)}
    if not sizes or sum(sizes.values()) >= SRAM_LIMIT:
        raise ValueError("AVR SRAM sections missing or over budget")
    return sum(sizes.values())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--state", type=Path, default=ROOT / "build" / "arduino")
    parser.add_argument("--firmware", type=Path, default=ROOT / "build" / "firmware")
    parser.add_argument("--output", type=Path, default=ROOT / "dist")
    args = parser.parse_args()
    state = args.state.resolve()
    version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    filename = f"leonardo-hid-mouse-bridge-{version}"
    intel_hex = (args.firmware / f"{SKETCH}.ino.hex").read_bytes()
    image = application_image(intel_hex)
    sram = static_sram(state, args.firmware / f"{SKETCH}.ino.elf")
    source_files = list(project_files())
    commit = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    core = state / "data" / "packages" / "arduino" / "hardware" / "avr" / "1.8.8"
    library = library_path(state)

    args.output.mkdir(parents=True, exist_ok=True)
    package = args.output / f"{filename}.zip"
    with ZipFile(package, "w", ZIP_DEFLATED) as archive:
        hashes = {}

        def put(name, data):
            archive.writestr(name, data)
            hashes[name] = sha256(data)

        put(f"firmware/{filename}.hex", intel_hex)
        metadata = {
            "version": version, "git_commit": commit, "fqbn": "arduino:avr:leonardo",
            "arduino_avr_boards": "1.8.8", "usb_host_shield_library": "1.7.0",
            "usb_identity": "2341:8036", "application_bytes": len(image),
            "application_last_address": max(image), "static_sram_bytes": sram,
        }
        put("build.json", (json.dumps(metadata, indent=2) + "\n").encode())
        for name, path in source_files:
            put(f"source/project/{name}", path.read_bytes())
        for name, path in tree_entries("source/dependencies/usb-host-shield-1.7.0", library):
            put(name, path.read_bytes())
        core_prefix = "source/dependencies/arduino-avr-1.8.8"
        for name in ("boards.txt", "platform.txt", "programmers.txt", "README.md"):
            put(f"{core_prefix}/{name}", (core / name).read_bytes())
        for name in ("cores/arduino", "variants/leonardo", "libraries/SPI"):
            for member, path in tree_entries(f"{core_prefix}/{name}", core / name):
                put(member, path.read_bytes())
        manifest = "".join(f"{digest}  {name}\n" for name, digest in sorted(hashes.items()))
        archive.writestr("SHA256SUMS.txt", manifest)

    with ZipFile(package) as archive:
        if archive.testzip() is not None:
            raise ValueError("Release ZIP failed its integrity check")
        for line in archive.read("SHA256SUMS.txt").decode().splitlines():
            digest, name = line.split("  ", 1)
            if sha256(archive.read(name)) != digest:
                raise ValueError(f"Release checksum mismatch for {name}")
    (args.output / "SHA256SUMS.txt").write_text(
        f"{sha256(package.read_bytes())}  {package.name}\n", encoding="ascii"
    )
    print(f"{package}: {len(image)} application Flash bytes, {sram} static SRAM bytes")


if __name__ == "__main__":
    main()
