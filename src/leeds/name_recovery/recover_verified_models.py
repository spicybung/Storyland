"""Recover model names only when game hashes, allocations and IMG headers agree."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import struct
import zlib


def word(data, offset):
    if offset < 0 or offset + 4 > len(data):
        raise ValueError("Offset is outside GAME.DTZ")
    return struct.unpack_from("<I", data, offset)[0]


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            result.update(block)
    return result.hexdigest()


def model_table(data):
    count, table = word(data, 0x38), word(data, 0x3c)
    if count < 256 or count > 100000 or table < 32 or table + 4 * count > len(data):
        raise ValueError("Invalid VCS model table")
    return count, table


def stream_layout(data, psp):
    manager = word(data, 0x7c)
    textures, collisions, animations, count = (word(data, manager + x) for x in (8, 12, 16, 20))
    if not (0 < textures <= collisions <= animations <= count <= 100000):
        raise ValueError("Invalid VCS streaming descriptor")
    if psp:
        table, stride, start = word(data, manager + 0x98), 20, 12
        if table < 32 or table + count * stride > len(data):
            raise ValueError("Invalid PSP streaming table")
        if sum(word(data, table + i * stride) == 0 for i in range(count)) != count:
            raise ValueError("Unexpected PSP streaming rows")
    else:
        sentinel = b"\xaa\xaa\xaa\xaa" + bytes(8) + b"\x00\x00\xaa\xaa"
        found = []
        position = 0
        while True:
            position = data.find(sentinel, position)
            if position < 0:
                break
            if position % 4 == 0 and position + count * 24 <= len(data):
                if all(data[position + i * 24:position + i * 24 + 16] == sentinel
                       for i in range(count)):
                    found.append(position)
            position += 4
        if len(found) != 1:
            raise ValueError("PS2 streaming table was absent or ambiguous")
        table, stride, start = found[0], 24, 16
    return table, stride, start, textures


def model_hash(data, table, count, model):
    if model >= count:
        return None
    record = word(data, table + model * 4)
    if record < 32 or record + 12 > len(data):
        return None
    return word(data, record + 8)


def has_model(img, start, sectors):
    if sectors == 0 or start >= 0x400000 or (start + sectors) * 2048 > img.stat().st_size:
        return False
    with img.open("rb") as source:
        source.seek(start * 2048)
        header = source.read(24)
    if len(header) != 24 or header[:4] != b"ldm\0":
        return False
    length, relocations, relocation_count = struct.unpack_from("<I4xII", header, 8)
    return (32 <= length <= sectors * 2048 and 24 <= relocations <= length and
            relocations + relocation_count * 4 <= length)


def recover(ps2_dtz, ps2_img, directory, psp_dtz, psp_img):
    ps2 = zlib.decompress(ps2_dtz.read_bytes())
    psp = zlib.decompress(psp_dtz.read_bytes())
    count2, models2 = model_table(ps2)
    countp, modelsp = model_table(psp)
    stream2, stride2, field2, texture2 = stream_layout(ps2, False)
    streamp, stridep, fieldp, texturep = stream_layout(psp, True)
    raw = directory.read_bytes()
    if len(raw) % 32:
        raise ValueError("The supplied IMG directory has a partial record")
    ranges = {}
    m16_rows = []
    for offset in range(0, len(raw), 32):
        start, sectors, raw_name = struct.unpack_from("<II24s", raw, offset)
        try:
            name = raw_name.split(b"\0", 1)[0].decode("ascii")
        except UnicodeDecodeError:
            continue
        if not name.lower().endswith(".mdl"):
            continue
        stem = name[:-4]
        if not stem or any(not (character.isascii() and (character.isalnum() or character == "_")) for character in stem):
            continue
        ranges.setdefault((start, sectors), []).append(stem)
        if stem.upper() == "M16":
            m16_rows.append((start, sectors))
    # A stale five-sector M16 allocation in this companion DIR places every
    # later directory allocation two sectors beyond the validated IMG/DTZ.
    # Only accept that correction when the native hash, start, actual MDL size,
    # and following texture header all independently establish the difference.
    shift = 0
    shift_after = 0
    m16_native = None
    if len(m16_rows) == 1:
        candidates = []
        m16_hash = zlib.crc32(b"M16") ^ 0xffffffff
        for model in range(min(count2, texture2, countp, texturep)):
            if model_hash(ps2, models2, count2, model) != m16_hash:
                continue
            if model_hash(psp, modelsp, countp, model) != m16_hash:
                continue
            start = word(ps2, stream2 + model * stride2 + field2)
            sectors = word(ps2, stream2 + model * stride2 + field2 + 4)
            if m16_rows[0][0] != start or not has_model(ps2_img, start, sectors):
                continue
            with ps2_img.open("rb") as source:
                source.seek(start * 2048 + 8)
                declared_length = int.from_bytes(source.read(4), "little")
                source.seek((start + sectors) * 2048)
                following = source.read(4)
            difference = m16_rows[0][1] - sectors
            if difference == 2 and (declared_length + 2047) // 2048 == sectors and following == b"xet\0":
                candidates.append((model, start, sectors))
        if len(candidates) == 1:
            m16_native = candidates[0]
            shift = 2
            shift_after = m16_native[1] + m16_native[2]
    rows = []
    for model in range(min(count2, texture2)):
        hash2 = model_hash(ps2, models2, count2, model)
        if hash2 is None:
            continue
        start2 = word(ps2, stream2 + model * stride2 + field2)
        sectors2 = word(ps2, stream2 + model * stride2 + field2 + 4)
        startp = word(psp, streamp + model * stridep + fieldp) if model < texturep else 0
        sectorsp = word(psp, streamp + model * stridep + fieldp + 4) if model < texturep else 0
        matches = [(name, start2, sectors2, "exact") for name in ranges.get((start2, sectors2), [])]
        if shift and start2 >= shift_after:
            matches += [(name, start2 + shift, sectors2, "shifted_2_sectors")
                        for name in ranges.get((start2 + shift, sectors2), [])]
        if m16_native and model == m16_native[0]:
            matches += [(name, start2, sectors2 + shift, "m16_size_mismatch")
                        for name in ranges.get((start2, sectors2 + shift), [])]
        matches = [entry for entry in matches
                   if (zlib.crc32(entry[0].upper().encode("ascii")) ^ 0xffffffff) == hash2]
        # An allocation or hash collision with different spellings is not enough
        # to decide the original name.
        if len({entry[0].upper() for entry in matches}) != 1:
            continue
        if not has_model(ps2_img, start2, sectors2):
            continue
        psp_verified = model_hash(psp, modelsp, countp, model) == hash2 and has_model(psp_img, startp, sectorsp)
        name, dir_start, dir_sectors, relation = min(matches, key=lambda item: (item[0].lower(), item[0]))
        rows.append((model, name, hash2, start2, sectors2, startp, sectorsp, dir_start, dir_sectors, relation, psp_verified))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ps2-dtz", required=True, type=Path)
    parser.add_argument("--ps2-img", required=True, type=Path)
    parser.add_argument("--ps2-dir", required=True, type=Path)
    parser.add_argument("--psp-dtz", required=True, type=Path)
    parser.add_argument("--psp-img", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--header", type=Path)
    args = parser.parse_args()
    rows = recover(args.ps2_dtz, args.ps2_img, args.ps2_dir, args.psp_dtz, args.psp_img)
    args.output.mkdir(parents=True, exist_ok=True)
    with (args.output / "vcs_verified_models.csv").open("w", newline="", encoding="utf-8") as output:
        writer = csv.writer(output)
        writer.writerow(["model_id", "name", "native_hash", "ps2_start_sector", "ps2_sector_count",
                         "psp_start_sector", "psp_sector_count", "dir_start_sector", "dir_sector_count",
                         "dir_relation", "psp_verified", "evidence"])
        for model, name, hash_value, start2, sectors2, startp, sectorsp, dir_start, dir_sectors, relation, psp_verified in rows:
            writer.writerow([model, name, f"{hash_value:08X}", start2, sectors2, startp, sectorsp,
                dir_start, dir_sectors, relation, psp_verified,
                "PS2 DIR + native ID/hash + PS2 MDL allocation" + (" + matching PSP ID/hash/MDL allocation" if psp_verified else "")])
    sources = [args.ps2_dtz, args.ps2_img, args.ps2_dir, args.psp_dtz, args.psp_img]
    (args.output / "vcs_verified_models.json").write_text(json.dumps({
        "version": 2, "model_count": len(rows),
        "psp_verified_count": sum(row[-1] for row in rows),
        "ps2_only_count": sum(not row[-1] for row in rows),
        "directory_relationships": {relation: sum(row[-2] == relation for row in rows)
                                    for relation in ("exact", "shifted_2_sectors", "m16_size_mismatch")},
        "source_files": [{"name": path.name, "size_bytes": path.stat().st_size,
                          "sha256": digest(path)} for path in sources],
        "method": "PS2 directory name, exact or independently validated two-sector shifted allocation, uppercase CRC32 model hash and bounded PS2 MDL wrapper. PSP eligibility additionally requires the matching PSP model ID/hash and bounded PSP MDL wrapper. M16's original directory allocation is two sectors longer than the native allocation."
    }, indent=2) + "\n", encoding="utf-8")
    if args.header:
        lines = ["#pragma once", "", "#include <cstdint>", "#include <cstddef>", "",
                 "struct StorylandVcsVerifiedModelName { uint32_t id; uint32_t hash; const char* name; bool psp; };", "",
                 "// Verified against PS2 directory/stream allocations and both platforms' native model hashes.",
                 "inline const char* storylandVcsVerifiedModelName(uint32_t id, uint32_t hash, bool psp) {",
                 "    static constexpr StorylandVcsVerifiedModelName names[] = {"]
        lines.extend(f'        {{{model}u, 0x{hash_value:08X}u, "{name}", {str(psp_verified).lower()}}},'
                     for model, name, hash_value, _, _, _, _, _, _, _, psp_verified in rows)
        lines.extend(["    };", "    size_t first=0, last=sizeof(names)/sizeof(names[0]);",
                      "    while(first<last) {", "        const size_t middle=first+(last-first)/2;",
                      "        if(names[middle].id<id) first=middle+1; else last=middle;", "    }",
                      "    return first<sizeof(names)/sizeof(names[0])&&names[first].id==id&&",
                      "        names[first].hash==hash&&(!psp||names[first].psp)?names[first].name:nullptr;", "}", ""])
        args.header.write_text("\n".join(lines), encoding="utf-8")
    print(f"Recovered {len(rows)} PS2 model names; {sum(row[-1] for row in rows)} also verified for PSP")


if __name__ == "__main__":
    main()
