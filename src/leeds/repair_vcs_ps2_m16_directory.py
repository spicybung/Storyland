#!/usr/bin/env python3
"""Repair the identified stale VCS PS2 directory without changing the originals."""

import argparse
import hashlib
from pathlib import Path
import struct
import zlib


SECTOR_SIZE = 2048
EXPECTED_DTZ = "570a7504048e8a0187b04b20fec63fc57c404c74b84e7d3ee19df8daab1a365b"
EXPECTED_DIR = "b0d3b77a89fea59abab956a3d76077b8b6144acd7e2b33617b770f88ec80bf3e"
EXPECTED_IMG = "a4de99ed3e96c4751b5573ab1d5b9680fba587b52b918bd98f993105dd9eb39e"
EXPECTED_ALTERNATE_IMG = "7a85f45807c8e41cbc7c618adafc1947e4ccdb6c8731a56138705d8180380d35"
SIGNATURES = {".mdl": b"ldm\x00", ".xtx": b"xet\x00", ".col2": b"2loc", ".anim": b"mina"}


def digest_file(path):
    result = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            result.update(block)
    return result.hexdigest()


def require_digest(path, expected, label):
    actual = digest_file(path)
    if actual != expected:
        raise ValueError(f"{label} does not match the examined file (SHA-256 {actual}).")


def word(data, offset):
    if offset < 0 or offset + 4 > len(data):
        raise ValueError("The GAME.DTZ streaming table is truncated.")
    return struct.unpack_from("<I", data, offset)[0]


def resource_header(image, start, sectors, signature):
    if not sectors or start < 0 or (start + sectors) * SECTOR_SIZE > len(image):
        raise ValueError(f"Invalid allocation at sector {start}, count {sectors}.")
    position = start * SECTOR_SIZE
    header = image[position:position + 24]
    if header[:4] != signature:
        raise ValueError(f"Unexpected resource type at IMG sector {start}.")
    length, relocation, count = struct.unpack_from("<I4xII", header, 8)
    if length < 32 or length > sectors * SECTOR_SIZE or relocation < 24 or \
            relocation > length or relocation + count * 4 > length:
        raise ValueError(f"Invalid resource header at IMG sector {start}.")
    if (length + SECTOR_SIZE - 1) // SECTOR_SIZE != sectors:
        raise ValueError(f"Resource at IMG sector {start} does not occupy {sectors} sectors.")
    return length


def repair_directory(dtz_file, img_file, dir_file):
    require_digest(dtz_file, EXPECTED_DTZ, "GAME.DTZ")
    image_hash = digest_file(img_file)
    if image_hash not in (EXPECTED_IMG, EXPECTED_ALTERNATE_IMG):
        raise ValueError(f"IMG does not match either examined file (SHA-256 {image_hash}).")
    alternate = image_hash == EXPECTED_ALTERNATE_IMG
    require_digest(dir_file, EXPECTED_DIR, "DIR")
    image = img_file.read_bytes()
    directory = bytearray(dir_file.read_bytes())
    expected_sectors = 26383 if alternate else 26382
    if len(directory) != 1683 * 32 or len(image) != expected_sectors * SECTOR_SIZE:
        raise ValueError("Unexpected directory or IMG size.")
    try:
        dtz = zlib.decompress(dtz_file.read_bytes())
    except zlib.error as error:
        raise ValueError(f"Could not decompress GAME.DTZ: {error}") from error
    if dtz[:4] != b"GATG":
        raise ValueError("GAME.DTZ does not have the expected VCS header.")
    manager = word(dtz, 0x7c)
    textures, collisions, animations, streams = (word(dtz, manager + value) for value in (8, 12, 16, 20))
    if (textures, collisions, animations, streams) != (7534, 8365, 8392, 8482):
        raise ValueError("GAME.DTZ streaming boundaries differ from the examined version.")
    marker = bytes.fromhex("aa aa aa aa 00 00 00 00 00 00 00 00 00 00 aa aa")
    candidates = []
    at = 0
    while True:
        at = dtz.find(marker, at)
        if at < 0:
            break
        rows = 0
        while dtz[at + rows * 24:at + rows * 24 + 16] == marker:
            rows += 1
        if rows == streams:
            candidates.append(at)
        at += max(4, rows * 24)
    if len(candidates) != 1:
        raise ValueError("Could not uniquely verify the PS2 streaming table.")
    table = candidates[0]
    stream_count = 0
    for index in range(streams):
        row = table + index * 24
        start, count = word(dtz, row + 16), word(dtz, row + 20)
        if count == 0 and start in (0, 0xffffffff):
            continue
        signature = b"ldm\x00" if index < textures else b"xet\x00" if index < collisions else \
            b"2loc" if index < animations else b"mina"
        image_start = start + (1 if alternate and start > 11656 else 0)
        image_count = 2 if alternate and index == 336 else count
        resource_header(image, image_start, image_count, signature)
        stream_count += 1
    if stream_count != 1580:
        raise ValueError("The number of populated GAME.DTZ streaming records changed.")
    if struct.unpack_from("<II", directory, 610 * 32) != (11777, 5) or \
            directory[610 * 32 + 8:610 * 32 + 32].split(b"\0", 1)[0].lower() != b"m16.mdl":
        raise ValueError("The expected five-sector M16 directory record is absent.")
    if resource_header(image, 11778 if alternate else 11777, 3, b"ldm\x00") != 5233:
        raise ValueError("The M16 model is not the expected three-sector resource.")
    if (word(dtz, table + 352 * 24 + 16), word(dtz, table + 352 * 24 + 20)) != (11777, 3):
        raise ValueError("The M16 GAME.DTZ streaming allocation differs.")
    struct.pack_into("<I", directory, 610 * 32 + 4, 3)
    if alternate:
        bat_row = 571 * 32
        if struct.unpack_from("<II", directory, bat_row) != (11656, 1) or \
                directory[bat_row + 8:bat_row + 32].split(b"\0", 1)[0].lower() != b"bat.mdl" or \
                resource_header(image, 11656, 2, b"ldm\x00") != 2264 or \
                (word(dtz, table + 336 * 24 + 16), word(dtz, table + 336 * 24 + 20)) != (11656, 1):
            raise ValueError("The expected alternate IMG bat allocation is absent.")
        struct.pack_into("<I", directory, bat_row + 4, 2)
    for index in range(572 if alternate else 611, 1683):
        position = index * 32
        original = struct.unpack_from("<I", directory, position)[0]
        shift = (1 if index <= 610 else -1) if alternate else -2
        if original + shift < 0 or original + shift > 0xffffffff:
            raise ValueError("Directory sector cannot be shifted safely.")
        struct.pack_into("<I", directory, position, original + shift)
    previous_end = 0
    for index in range(1683):
        position = index * 32
        start, count = struct.unpack_from("<II", directory, position)
        raw_name = bytes(directory[position + 8:position + 32]).split(b"\0", 1)[0]
        try:
            extension = Path(raw_name.decode("ascii")).suffix.lower()
        except UnicodeDecodeError as error:
            raise ValueError(f"Invalid name in directory row {index}.") from error
        if start != previous_end or extension not in SIGNATURES:
            raise ValueError(f"Unexpected allocation or extension in row {index}.")
        resource_header(image, start, count, SIGNATURES[extension])
        previous_end = start + count
    if previous_end * SECTOR_SIZE != len(image):
        raise ValueError("Corrected allocations do not end at the end of the IMG.")
    return bytes(directory), stream_count, alternate


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dtz", type=Path, help="examined GAME.DTZ")
    parser.add_argument("img", type=Path, help="matching gta3PS2.img")
    parser.add_argument("directory", type=Path, help="original stale gta3PS2.dir")
    parser.add_argument("output", type=Path, help="new directory file (must not exist)")
    args = parser.parse_args()
    try:
        if args.output.resolve() in {args.dtz.resolve(), args.img.resolve(), args.directory.resolve()}:
            raise ValueError("Choose an output path separate from the inputs.")
        repaired, streams, alternate = repair_directory(args.dtz, args.img, args.directory)
        with args.output.open("xb") as output:
            output.write(repaired)
        print(f"Wrote {args.output}; original input files were not modified.")
        if alternate:
            print(f"Verified {streams} translated reference DTZ streams and 1683 corrected DIR rows.")
            print("BAT: 11656/1 -> 11656/2; M16: 11777/5 -> 11778/3.")
            print("WARNING: The supplied GAME.DTZ does not match this alternate IMG's stored offsets.")
            print("This repaired DIR alone does not make the alternate IMG ready for the game.")
        else:
            print(f"Verified {streams} DTZ streaming resources and 1683 corrected directory rows.")
            print("M16: 11777/5 -> 11777/3; 1072 following start sectors shifted back by 2.")
        print(f"Output SHA-256: {hashlib.sha256(repaired).hexdigest()}")
        print("In-game compatibility has not been tested.")
    except (OSError, ValueError) as error:
        parser.exit(1, f"Repair failed: {error}. The original inputs were not modified. "
                       "If an output file was created, check it before using it.\n")


if __name__ == "__main__":
    main()
