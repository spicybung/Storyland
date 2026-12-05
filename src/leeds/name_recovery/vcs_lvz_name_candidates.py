#!/usr/bin/env python3
"""Find possible VCS model names in name-like LVZ texture records."""

import argparse
import csv
import hashlib
from pathlib import Path
import re
import struct
import zlib


def read_u32(data, offset):
    if offset < 0 or offset + 4 > len(data):
        raise ValueError("A game data pointer is outside its file")
    return struct.unpack_from("<I", data, offset)[0]


def model_hashes(data):
    count = read_u32(data, 0x38)
    table = read_u32(data, 0x3c)
    if not count or count > 100000 or table < 0x40 or table + count * 4 > len(data):
        raise ValueError("GAME.DTZ has no valid VCS model-info table")
    result = {}
    for model_id in range(count):
        pointer = read_u32(data, table + model_id * 4)
        if not pointer:
            continue
        if pointer < 0x40 or pointer + 12 > len(data):
            raise ValueError("GAME.DTZ has an invalid model-info pointer")
        hash_value = read_u32(data, pointer + 8)
        result.setdefault(hash_value, []).append(model_id)
    if not result:
        raise ValueError("GAME.DTZ has no populated model-info entries")
    return result


def texture_label_candidates(data, hashes):
    if len(data) < 16 or read_u32(data, 0) != 0x57524c44:
        raise ValueError("LVZ data is not a recognized WRLD archive")
    matches = []
    marker = b"\x01\x01\xff\xff"
    offset = 0
    while True:
        marker_offset = data.find(marker, offset)
        if marker_offset < 0:
            break
        offset = marker_offset + 1
        field_offset = marker_offset - 24
        if field_offset < 0 or field_offset % 4:
            continue
        field = data[field_offset:field_offset + 20]
        end = field.find(b"\x00")
        if end < 3:
            continue
        label = field[:end]
        if not re.fullmatch(rb"[A-Za-z][A-Za-z0-9_]{2,19}", label):
            continue
        name = label.decode("ascii")
        hash_value = zlib.crc32(label.upper()) ^ 0xffffffff
        for model_id in hashes.get(hash_value, []):
            matches.append((field_offset, name, hash_value, model_id, len(hashes[hash_value])))
    return matches


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-dtz", required=True, type=Path)
    parser.add_argument("--lvz", required=True, type=Path, nargs="+")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    game_raw = args.game_dtz.read_bytes()
    hashes = model_hashes(zlib.decompress(game_raw))
    fields = ["archive", "archive_sha256", "game_dtz_sha256", "lvz_inflated_field_offset_hex",
              "texture_label", "model_id", "model_hash_hex", "ids_with_same_hash", "status"]
    rows = []
    game_digest = hashlib.sha256(game_raw).hexdigest()
    for path in args.lvz:
        raw = path.read_bytes()
        digest = hashlib.sha256(raw).hexdigest()
        for offset, name, hash_value, model_id, count in texture_label_candidates(zlib.decompress(raw), hashes):
            rows.append({"archive": path.name, "archive_sha256": digest, "game_dtz_sha256": game_digest,
                "lvz_inflated_field_offset_hex": f"0x{offset:08X}", "texture_label": name,
                "model_id": model_id, "model_hash_hex": f"0x{hash_value:08X}",
                "ids_with_same_hash": count, "status": "candidate: texture label only"})
    rows.sort(key=lambda row: (row["archive"].lower(), row["lvz_inflated_field_offset_hex"], row["model_id"]))
    with args.output.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
    print(f"Wrote {len(rows)} hash-matched texture-label candidates to {args.output}")


if __name__ == "__main__":
    main()
