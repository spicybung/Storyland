#!/usr/bin/env python3
"""Compile Storyland's DirectX 9 HLSL using vkd3d-compiler 1.19 or newer."""

import argparse
import os
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path


def validate_bytecode(path, expected_version):
    data = path.read_bytes()
    if len(data) < 8 or len(data) % 4:
        raise ValueError(f"Invalid bytecode length: {path.name}")
    if struct.unpack_from("<I", data)[0] != expected_version:
        raise ValueError(f"Incorrect shader profile: {path.name}")
    if struct.unpack_from("<I", data, len(data) - 4)[0] != 0x0000FFFF:
        raise ValueError(f"Missing shader end token: {path.name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="vkd3d-compiler")
    parser.add_argument("--directory", type=Path,
                        default=Path(__file__).resolve().parents[2] / "src" / "shaders" / "directx9")
    args = parser.parse_args()
    compiler = shutil.which(args.compiler)
    if not compiler:
        parser.error(f"Compiler not found: {args.compiler}")
    directory = args.directory.resolve()
    sources = sorted(directory.glob("*.hlsl"))
    if not sources:
        parser.error(f"No HLSL files found in {directory}")
    with tempfile.TemporaryDirectory(prefix="storyland-shaders-") as temporary:
        staging = Path(temporary)
        outputs = []
        for source in sources:
            for stage, entry, version in (("vs", "VSMain", 0xFFFE0300), ("ps", "PSMain", 0xFFFF0300)):
                name = f"{source.stem}.{stage}_3_0.cso"
                target = staging / name
                subprocess.run([compiler, "-x", "hlsl", "-b", "d3dbc", "-p", f"{stage}_3_0",
                                "-e", entry, "-o", str(target), str(source)], check=True)
                validate_bytecode(target, version)
                outputs.append((target, directory / name))
        for source, target in outputs:
            with tempfile.NamedTemporaryFile(dir=directory, prefix=".storyland-shader-", delete=False) as file:
                temporary_output = Path(file.name)
                file.write(source.read_bytes())
            try:
                os.replace(temporary_output, target)
            finally:
                temporary_output.unlink(missing_ok=True)
    print(f"Compiled and validated {len(outputs)} DirectX 9 shader files in {directory}")


if __name__ == "__main__":
    main()
