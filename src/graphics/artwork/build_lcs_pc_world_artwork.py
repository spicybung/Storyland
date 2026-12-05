"""Rebuild the PC Edition world-sign dictionary from the supplied LCS PC models directory."""

import argparse
from pathlib import Path
import struct

import numpy as np
try:
    from .build_lcs_pc_artwork import chunk, chunks, upscale_bgra
except ImportError:
    from build_lcs_pc_artwork import chunk, chunks, upscale_bgra


SIGNS = {
    "8balls": ("8ballsign",),
    "airgrndb": ("airsign2_64",),
    "airporterminal": ("roadsign01_128", "airsign1_64"),
    "area5b": ("coffeebarsign256128", "nb_joepizza"),
    "china2big": ("chinasign3",),
    "dyn_lmppsts": ("phonesign_128",),
    "indchinabuild_b": ("samosign_64h", "chinasign1", "chinasign2"),
    "indradio": ("headsign_128",),
    "indredlitblk1b": ("dr_cafe_sign",),
    "indredlitgrey": ("spraysign2_128",),
    "philgunshop": ("phil_cassidys_shopsign",),
    "rp_bridge": ("stopsignred",),
    "sjl_tunnel": ("jm_tunnelsigns_3",),
    "compolice": ("policeparking_64",),
}


def half_size(pixels):
    height, width, _ = pixels.shape
    blocks = pixels.astype(np.uint32).reshape(height // 2, 2, width // 2, 2, 4)
    alpha = blocks[:, :, :, :, 3]
    total_alpha = alpha.sum(axis=(1, 3))
    weighted_color = (blocks[:, :, :, :, :3] * alpha[:, :, :, :, None]).sum(axis=(1, 3))
    result = np.zeros((height // 2, width // 2, 4), dtype=np.uint8)
    result[:, :, :3] = (weighted_color + total_alpha[:, :, None] // 2) // np.maximum(total_alpha[:, :, None], 1)
    result[:, :, 3] = (total_alpha + 2) // 4
    return result


def make_sign(data, ffmpeg):
    raster_format, has_alpha, width, height, depth, levels, raster_type, compression, size = struct.unpack_from(
        "<IIHH4BI", data, 72
    )
    if (raster_format, has_alpha) not in ((0x500, 1), (0x600, 0)) or (
        depth, levels, raster_type, compression
    ) != (32, 1, 4, 0) or width * height * 4 != size or len(data) != 92 + size:
        raise ValueError("Unexpected D3D8 sign raster format")
    pixels = np.frombuffer(data, dtype=np.uint8, offset=92).copy().reshape(height, width, 4)
    if not has_alpha:
        pixels[:, :, 3] = 255
    high = upscale_bgra(pixels, ffmpeg)
    header = bytearray(data[:88])
    struct.pack_into("<I", header, 72, raster_format | 0x8000)
    struct.pack_into("<HH", header, 80, width * 4, height * 4)
    header[85] = 3
    output = bytearray(header)
    for level in (high, half_size(high), pixels):
        output.extend(struct.pack("<I", level.nbytes))
        output.extend(level.tobytes())
    return chunk(0x15, chunk(1, output) + chunk(3, b""))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("models", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    args = parser.parse_args()
    built = {}
    with (args.models / "gta3.img").open("rb") as image:
        for sector, sectors, raw in struct.iter_unpack("<II24s", (args.models / "gta3.dir").read_bytes()):
            name = raw.split(b"\0", 1)[0].decode("ascii").lower()
            dictionary = Path(name).stem
            if not name.endswith(".txd") or dictionary not in SIGNS:
                continue
            image.seek(sector * 2048)
            data = image.read(sectors * 2048)
            root, size, version = struct.unpack_from("<III", data)
            if root != 0x16 or size + 12 > len(data):
                raise ValueError(f"Invalid dictionary at {dictionary}")
            for kind, native in chunks(data[12:12 + size]):
                if kind != 0x15:
                    continue
                for field, raster in chunks(native):
                    if field != 1:
                        continue
                    label = raster[8:40].split(b"\0", 1)[0].decode("ascii").lower()
                    if label in SIGNS[dictionary]:
                        if label in built:
                            raise ValueError(f"Duplicate sign raster {label}")
                        built[label] = make_sign(raster, args.ffmpeg)
    expected = {name for names in SIGNS.values() for name in names}
    if built.keys() != expected:
        raise ValueError("Missing requested sign rasters: " + ", ".join(sorted(expected - built.keys())))
    output = chunk(1, struct.pack("<HH", len(built), 0)) + b"".join(built.values()) + chunk(3, b"")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(chunk(0x16, output))


if __name__ == "__main__":
    main()
