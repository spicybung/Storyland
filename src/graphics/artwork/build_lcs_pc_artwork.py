"""Build the four-times LCS PC HUD and font TXDs. Requires NumPy and FFmpeg with HQx."""

import argparse
import collections
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

import numpy as np


CHUNK = struct.Struct("<III")
RW_VERSION = 0x1003FFFF
SCALE = 4


def chunks(data):
    offset = 0
    while offset < len(data):
        if len(data) - offset < CHUNK.size:
            raise ValueError("Truncated RenderWare chunk header")
        kind, size, version = CHUNK.unpack_from(data, offset)
        offset += CHUNK.size
        if size > len(data) - offset or version != RW_VERSION:
            raise ValueError("Invalid RenderWare chunk size or unsupported version")
        yield kind, data[offset:offset + size]
        offset += size


def chunk(kind, payload):
    return CHUNK.pack(kind, len(payload), RW_VERSION) + payload


def hq4x(plane, ffmpeg):
    height, width = plane.shape[:2]
    command = [
        ffmpeg, "-loglevel", "error", "-nostdin", "-threads", "1", "-filter_threads", "1",
        "-f", "rawvideo", "-pixel_format", "bgra", "-video_size", f"{width}x{height}", "-i", "pipe:0",
        "-vf", "hqx=n=4", "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "bgra", "pipe:1",
    ]
    scaled = subprocess.run(command, input=plane.tobytes(), stdout=subprocess.PIPE, check=True).stdout
    return np.frombuffer(scaled, dtype=np.uint8).reshape(height * SCALE, width * SCALE, 4)


def upscale_bgra(pixels, ffmpeg):
    height, width, _ = pixels.shape
    alpha = pixels[:, :, 3].astype(np.uint16)
    # HQx classifies RGB edges. Feed it opaque, premultiplied color and an
    # independent coverage mask so RGB stored behind zero alpha cannot add edges.
    color_input = np.empty_like(pixels)
    color_input[:, :, 3] = 255
    color_input[:, :, :3] = (pixels[:, :, :3].astype(np.uint16) * alpha[:, :, None] + 127) // 255
    alpha_input = np.empty_like(pixels)
    alpha_input[:, :, 3] = 255
    alpha_input[:, :, :3] = alpha[:, :, None]
    premultiplied = hq4x(color_input, ffmpeg)[:, :, :3].astype(np.uint32)
    coverage = hq4x(alpha_input, ffmpeg)[:, :, 0].astype(np.uint32)
    output = np.empty((height * SCALE, width * SCALE, 4), dtype=np.uint8)
    divisor = np.maximum(coverage, 1)[:, :, None]
    output[:, :, :3] = np.minimum(255, (255 * premultiplied + divisor // 2) // divisor)
    output[:, :, 3] = coverage

    # Extend straight RGB one texel into transparent regions for bilinear
    # sampling. The neighboring colors are weighted by their true coverage.
    surrounding = np.pad(coverage, 1)
    weighted = np.pad(output[:, :, :3].astype(np.uint32) * coverage[:, :, None], ((1, 1), (1, 1), (0, 0)))
    rows, columns = coverage.shape
    weight = np.zeros_like(coverage)
    total = np.zeros_like(premultiplied)
    for y in range(3):
        for x in range(3):
            weight += surrounding[y:y + rows, x:x + columns]
            total += weighted[y:y + rows, x:x + columns]
    border = (coverage == 0) & (weight != 0)
    divisor = weight[border, None]
    output[:, :, :3][coverage == 0] = 0
    output[:, :, :3][border] = (total[border] + divisor // 2) // divisor
    return output


def upscale_native(payload, ffmpeg):
    output = bytearray()
    raster_name = None
    dimensions = None
    for kind, data in chunks(payload):
        if kind == 1:
            if raster_name is not None or len(data) < 92:
                raise ValueError("Missing or invalid native raster header")
            platform = struct.unpack_from("<I", data)[0]
            raster_format, alpha, width, height, depth, levels, raster_type, compression, size = struct.unpack_from(
                "<IIHH4BI", data, 72
            )
            raster_name = data[8:40].split(b"\0", 1)[0].decode("ascii")
            if (platform, raster_format, alpha, depth, levels, raster_type, compression) != (8, 0x500, 1, 32, 1, 4, 0):
                raise ValueError(f"{raster_name}: expected a single uncompressed D3D8 BGRA raster")
            if not raster_name or not (0 < width <= 1024 and 0 < height <= 1024):
                raise ValueError(f"{raster_name}: invalid dimensions")
            if size != width * height * 4 or len(data) != 92 + size:
                raise ValueError(f"{raster_name}: pixel bytes do not match the declared dimensions")
            pixels = np.frombuffer(data, dtype=np.uint8, offset=92).reshape(height, width, 4)
            scaled = upscale_bgra(pixels, ffmpeg)
            header = bytearray(data[:92])
            dimensions = (width * SCALE, height * SCALE)
            struct.pack_into("<HH", header, 80, *dimensions)
            struct.pack_into("<I", header, 88, scaled.nbytes)
            data = header + scaled.tobytes()
        output.extend(chunk(kind, data))
    if raster_name is None:
        raise ValueError("Texture native chunk has no raster")
    return bytes(output), raster_name, dimensions


def build_dictionary(source, expected, ffmpeg):
    roots = list(chunks(source.read_bytes()))
    if len(roots) != 1 or roots[0][0] != 0x16:
        raise ValueError(f"{source}: expected one texture dictionary")
    result = bytearray()
    textures = {}
    declared = None
    for kind, data in chunks(roots[0][1]):
        if kind == 1:
            if declared is not None or len(data) != 4:
                raise ValueError(f"{source}: invalid dictionary header")
            declared = struct.unpack_from("<H", data)[0]
        if kind == 0x15:
            data, name, size = upscale_native(data, ffmpeg)
            if name in textures:
                raise ValueError(f"{source}: duplicate texture name {name}")
            textures[name] = size
        result.extend(chunk(kind, data))
    if declared != expected or len(textures) != declared:
        raise ValueError(f"{source}: expected {expected} texture natives")
    return chunk(0x16, result), textures


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("models", type=Path, help="directory containing the supplied hud.txd and fonts.txd")
    parser.add_argument("output", type=Path, help="directory for hd_hud.txd and hd_fonts.txd")
    parser.add_argument("--ffmpeg", default="ffmpeg", help="FFmpeg executable with the hqx filter")
    args = parser.parse_args()
    ffmpeg = shutil.which(args.ffmpeg)
    if not ffmpeg:
        parser.error(f"FFmpeg executable not found: {args.ffmpeg}")
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output) as temporary:
        staging = Path(temporary)
        for source, expected in (("hud", 60), ("fonts", 3)):
            package, textures = build_dictionary(args.models / f"{source}.txd", expected, ffmpeg)
            name = f"hd_{source}.txd"
            (staging / name).write_bytes(package)
            sizes = collections.Counter(textures.values())
            summary = ", ".join(f"{count} at {w}x{h}" for (w, h), count in sorted(sizes.items()))
            print(f"{name}: {len(textures)} rasters ({summary})", flush=True)
        for name in ("hd_hud.txd", "hd_fonts.txd"):
            os.replace(staging / name, args.output / name)


if __name__ == "__main__":
    main()
