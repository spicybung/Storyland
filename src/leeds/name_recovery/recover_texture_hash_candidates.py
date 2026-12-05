#!/usr/bin/env python3
"""Record VCS model-hash matches against named texture dictionaries.

A matching texture dictionary is evidence, not proof, of a model's original
name. In particular, models can share dictionaries. Never turn these rows into
model filenames without independent evidence.
"""

import argparse
import collections
import csv
import hashlib
from pathlib import Path
import struct
import zlib


def read_u32(data, offset):
    if offset < 0 or offset + 4 > len(data):
        raise ValueError('Offset is outside GAME.DTZ')
    return struct.unpack_from('<I', data, offset)[0]


def read_u16(data, offset):
    if offset < 0 or offset + 2 > len(data):
        raise ValueError('Offset is outside GAME.DTZ')
    return struct.unpack_from('<H', data, offset)[0]


def read_texture_names(data):
    texture_list = read_u32(data, 0x60)
    if texture_list < 0x80:
        raise ValueError('Missing texture dictionary table')
    rows = read_u32(data, texture_list)
    count = read_u32(data, texture_list + 8)
    if not count or count > 100000 or rows < 0x80 or rows + count * 28 > len(data):
        raise ValueError('Invalid texture dictionary table')
    names = []
    for index in range(count):
        field = data[rows + index * 28 + 8:rows + index * 28 + 28]
        name = field.split(b'\0', 1)[0]
        if name and all(48 <= c <= 57 or 65 <= c <= 90 or 97 <= c <= 122 or c == 95 for c in name):
            names.append(name.decode('ascii'))
        else:
            names.append('')
    return rows, names


def collect_candidates(path, platform):
    compressed = path.read_bytes()
    data = zlib.decompress(compressed)
    table_rows, names = read_texture_names(data)
    model_count = read_u32(data, 0x38)
    model_table = read_u32(data, 0x3c)
    if not model_count or model_count > 100000 or model_table < 0x80 or model_table + model_count * 4 > len(data):
        raise ValueError('Invalid ModelInfo table')
    dictionary_by_hash = collections.defaultdict(list)
    for index, name in enumerate(names):
        if name:
            value = zlib.crc32(name.upper().encode('ascii')) ^ 0xffffffff
            dictionary_by_hash[value].append((index, name))
    model_hash_counts = collections.Counter()
    models = []
    for model_id in range(model_count):
        info = read_u32(data, model_table + model_id * 4)
        if not info:
            continue
        if info < 0x80 or info + 0x20 > len(data):
            raise ValueError('Invalid ModelInfo pointer')
        value = read_u32(data, info + 8)
        model_hash_counts[value] += 1
        models.append((model_id, info, value, read_u16(data, info + 0x1e)))
    digest = hashlib.sha256(compressed).hexdigest()
    rows = []
    for model_id, info, value, model_slot in models:
        for dictionary_slot, name in dictionary_by_hash.get(value, []):
            same_hash_names = {candidate.lower() for _, candidate in dictionary_by_hash[value]}
            linked_name = names[model_slot] if model_slot < len(names) else ''
            rows.append({
                'platform': platform,
                'game_dtz_sha256': digest,
                'model_id': model_id,
                'model_info_offset_hex': f'{info:08X}',
                'model_hash_hex': f'{value:08X}',
                'model_ids_with_hash': model_hash_counts[value],
                'texture_name_candidate': name,
                'texlist_slot': dictionary_slot,
                'texlist_name_offset_hex': f'{table_rows + dictionary_slot * 28 + 8:08X}',
                'model_texture_slot': model_slot,
                'model_texture_name': linked_name,
                'dictionary_is_model_texture_slot': dictionary_slot == model_slot,
                'different_dictionary_names_with_hash': len(same_hash_names),
                'status': 'candidate: texture dictionary name, not a confirmed model filename',
            })
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ps2-dtz', type=Path, required=True)
    parser.add_argument('--psp-dtz', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    rows = collect_candidates(args.ps2_dtz, 'PS2') + collect_candidates(args.psp_dtz, 'PSP')
    fields = ['platform', 'game_dtz_sha256', 'model_id', 'model_info_offset_hex', 'model_hash_hex',
              'model_ids_with_hash', 'texture_name_candidate', 'texlist_slot', 'texlist_name_offset_hex',
              'model_texture_slot', 'model_texture_name', 'dictionary_is_model_texture_slot',
              'different_dictionary_names_with_hash', 'status']
    with args.output.open('w', newline='', encoding='utf-8') as stream:
        writer = csv.DictWriter(stream, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
    for platform in ('PS2', 'PSP'):
        subset = [row for row in rows if row['platform'] == platform]
        print(f'{platform}: {len(subset)} hash-matched dictionary rows; '
              f'{sum(row["dictionary_is_model_texture_slot"] for row in subset)} use that dictionary slot')


if __name__ == '__main__':
    main()
