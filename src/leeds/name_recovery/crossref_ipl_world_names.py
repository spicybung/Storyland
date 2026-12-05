#!/usr/bin/env python3
"""Cross-reference map placement names with VCS native model hashes and areas."""

import argparse
from collections import defaultdict
import csv
import hashlib
import math
from pathlib import Path
import struct
import zlib


def read_u32(data, offset):
    if offset < 0 or offset + 4 > len(data):
        raise ValueError("A word is outside its source file")
    return struct.unpack_from("<I", data, offset)[0]


def model_hashes(data):
    count = read_u32(data, 0x38)
    table = read_u32(data, 0x3c)
    if not count or count > 100000 or table < 0x40 or table + count * 4 > len(data):
        raise ValueError("Invalid VCS model-info table")
    hashes = defaultdict(list)
    for model_id in range(count):
        pointer = read_u32(data, table + model_id * 4)
        if pointer:
            if pointer < 0x40 or pointer + 12 > len(data):
                raise ValueError("Invalid VCS model-info pointer")
            hashes[read_u32(data, pointer + 8)].append(model_id)
    return dict(hashes)


def instance_positions(data):
    positions = defaultdict(list)
    model_count = read_u32(data, 0x38)
    for field in (0x24, 0x28, 0x2c):
        pool = read_u32(data, field)
        if not pool:
            continue
        if pool + 16 > len(data):
            raise ValueError("VCS instance pool header is outside DTZ")
        items, flags, count = struct.unpack_from("<III", data, pool)
        if not count:
            continue
        if count > 200000 or not items or not flags or items + count * 96 > len(data) or flags + count > len(data):
            raise ValueError("VCS instance pool is outside DTZ")
        for index in range(count):
            if data[flags + index] & 128:
                continue
            row = items + index * 96
            model_id = struct.unpack_from("<H", data, row + 0x56)[0]
            position = struct.unpack_from("<fff", data, row + 48)
            if model_id < model_count and all(math.isfinite(value) and abs(value) < 1000000 for value in position):
                positions[model_id].append((position, field, index, row))
    return dict(positions)


def map_placements(paths):
    rows = defaultdict(list)
    spellings = defaultdict(set)
    for path in sorted(paths, key=lambda value: str(value).lower()):
        raw = path.read_bytes()
        digest = hashlib.sha256(raw).hexdigest()
        for line_number, line in enumerate(raw.decode("utf-8", errors="replace").splitlines(), 1):
            parts = [part.strip() for part in line.split(",")]
            if len(parts) < 6 or not parts[0].lstrip("-").isdigit():
                continue
            name = parts[1]
            try:
                name_bytes = name.encode("ascii")
                position = tuple(float(value) for value in parts[3:6])
            except (UnicodeEncodeError, ValueError):
                continue
            if not name_bytes or len(name_bytes) > 24 or not all(32 < value < 127 for value in name_bytes):
                continue
            if not all(math.isfinite(value) and abs(value) < 1000000 for value in position):
                continue
            hash_value = zlib.crc32(name_bytes.upper()) ^ 0xffffffff
            spellings[hash_value].add(name.upper())
            rows[hash_value].append((name, path.name, line_number, digest, position, parts[0]))
    return dict(rows), dict(spellings)


def area_references(lvz_path, img_path, model_count):
    lvz = zlib.decompress(lvz_path.read_bytes())
    img_size = img_path.stat().st_size
    count, table = read_u32(lvz, 0x2f0), read_u32(lvz, 0x2f4)
    if not 0 < count <= 1024 or table < 0x20 or table + count * 16 > len(lvz):
        raise ValueError("Invalid VCS area directory")
    references = defaultdict(list)
    with img_path.open("rb") as img:
        for area_index in range(count):
            cell_x, cell_y, base, size, declared = struct.unpack_from("<hhIII", lvz, table + area_index * 16)
            if size < 0x28 or base + size > img_size:
                raise ValueError("Area is outside its IMG")
            img.seek(base)
            header = img.read(0x28)
            if header[:4] not in (b"AERA", b"AREA"):
                raise ValueError("LVZ area points at an unexpected IMG signature")
            entry_count, pointer = struct.unpack_from("<iI", header, 0x20)
            if entry_count < 0 or entry_count > 4096 or pointer < 0x20 or pointer + entry_count * 8 > size:
                raise ValueError("Invalid IMG area resource table")
            img.seek(base + pointer)
            data = img.read(entry_count * 8)
            for row in range(entry_count):
                resource_id, model_id, payload = struct.unpack_from("<hhI", data, row * 8)
                if resource_id >= 0 and 0 <= model_id < model_count and 0x20 <= payload < size:
                    references[model_id].append((lvz_path.name, area_index, cell_x, cell_y,
                                                 row, resource_id, base + pointer + row * 8))
    return dict(references)


def nearest_placement(placements, positions):
    best = None
    for candidate in placements:
        for native in positions:
            distance = math.dist(candidate[4], native[0])
            if best is None or distance < best[0]:
                best = (distance, candidate, native)
    return best


def unambiguous_matches(placements, spellings, hashes):
    result = []
    for hash_value, source_rows in placements.items():
        ids = hashes.get(hash_value, [])
        if len(spellings.get(hash_value, set())) == 1 and len(ids) == 1:
            result.append((hash_value, source_rows, ids[0]))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--psp-dtz", required=True, type=Path)
    parser.add_argument("--ps2-dtz", type=Path)
    parser.add_argument("--ipl", required=True, nargs="+", type=Path)
    parser.add_argument("--area", nargs=2, action="append", metavar=("LVZ", "IMG"), default=[])
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    psp_raw = args.psp_dtz.read_bytes()
    psp = zlib.decompress(psp_raw)
    psp_hashes = model_hashes(psp)
    ps2_hashes = model_hashes(zlib.decompress(args.ps2_dtz.read_bytes())) if args.ps2_dtz else {}
    placements, spellings = map_placements(args.ipl)
    positions = instance_positions(psp)
    references = defaultdict(list)
    for lvz, img in args.area:
        for model_id, entries in area_references(Path(lvz), Path(img), read_u32(psp, 0x38)).items():
            references[model_id].extend(entries)
    fields = ["model_name", "name_hash_hex", "psp_model_id", "ps2_model_ids", "source_ipl",
              "source_ipl_sha256", "source_line", "source_map_model_id", "map_position_xyz",
              "native_position_xyz", "nearest_position_distance", "native_pool_field_hex",
              "native_pool_index", "native_row_offset_hex", "psp_area_reference_count",
              "psp_area_references", "match_status"]
    output = []
    for hash_value, source_rows, model_id in unambiguous_matches(placements, spellings, psp_hashes):
        nearest = nearest_placement(source_rows, positions.get(model_id, []))
        if nearest:
            distance, candidate, native = nearest
            status = "hash and placement corroborated" if distance < 0.1 else "hash match; placement not corroborated"
        else:
            distance, candidate, native = None, source_rows[0], None
            status = "hash match; no valid native placement"
        area_rows = references.get(model_id, [])
        output.append({
            "model_name": candidate[0], "name_hash_hex": f"0x{hash_value:08X}", "psp_model_id": model_id,
            "ps2_model_ids": ";".join(str(value) for value in ps2_hashes.get(hash_value, [])),
            "source_ipl": candidate[1], "source_ipl_sha256": candidate[3], "source_line": candidate[2],
            "source_map_model_id": candidate[5], "map_position_xyz": ";".join(str(v) for v in candidate[4]),
            "native_position_xyz": ";".join(str(v) for v in native[0]) if native else "",
            "nearest_position_distance": f"{distance:.8f}" if distance is not None else "",
            "native_pool_field_hex": f"0x{native[1]:X}" if native else "",
            "native_pool_index": native[2] if native else "",
            "native_row_offset_hex": f"0x{native[3]:X}" if native else "",
            "psp_area_reference_count": len(area_rows),
            "psp_area_references": ";".join(f"{v[0]}:area{v[1]}:cell{v[2]},{v[3]}:row{v[4]}:res{v[5]}:offset0x{v[6]:X}" for v in area_rows),
            "match_status": status,
        })
    output.sort(key=lambda row: row["psp_model_id"])
    with args.output.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=fields)
        writer.writeheader()
        writer.writerows(output)
    print(f"Wrote {len(output)} unique PSP model-hash matches; "
          f"{sum(bool(row['psp_area_reference_count']) for row in output)} have IMG area references; "
          f"{sum(bool(row['psp_area_reference_count']) and row['match_status'] == 'hash and placement corroborated' for row in output)} also have corroborated placements.")


if __name__ == "__main__":
    main()
