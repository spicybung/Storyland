#!/usr/bin/env python3
"""Recover VCS PSP names when a verified PS2 model uses a different ID."""

import argparse
import csv
from pathlib import Path
import zlib

from recover_verified_models import has_model, model_hash, model_table, recover, stream_layout, word


def recover_psp_cross_ids(ps2_dtz, ps2_img, ps2_dir, psp_dtz, psp_img):
    verified_ps2 = recover(ps2_dtz, ps2_img, ps2_dir, psp_dtz, psp_img)
    psp_data = zlib.decompress(psp_dtz.read_bytes())
    count, table = model_table(psp_data)
    stream, stride, field, textures = stream_layout(psp_data, True)
    by_hash = {}
    for model_id in range(min(count, textures)):
        hash_value = model_hash(psp_data, table, count, model_id)
        if hash_value is not None:
            by_hash.setdefault(hash_value, []).append(model_id)
    rows = []
    for ps2_id, name, hash_value, ps2_start, ps2_count, _, _, dir_start, dir_count, relation, psp_verified in verified_ps2:
        if psp_verified:
            continue
        matches = by_hash.get(hash_value, [])
        if len(matches) != 1:
            continue
        psp_id = matches[0]
        if psp_id == ps2_id:
            continue
        psp_start = word(psp_data, stream + psp_id * stride + field)
        psp_count = word(psp_data, stream + psp_id * stride + field + 4)
        if not has_model(psp_img, psp_start, psp_count):
            continue
        rows.append({
            'name': name,
            'native_hash': f'{hash_value:08X}',
            'ps2_model_id': ps2_id,
            'psp_model_id': psp_id,
            'ps2_start_sector': ps2_start,
            'ps2_sector_count': ps2_count,
            'psp_start_sector': psp_start,
            'psp_sector_count': psp_count,
            'ps2_dir_start_sector': dir_start,
            'ps2_dir_sector_count': dir_count,
            'ps2_dir_relation': relation,
            'evidence': 'named PS2 DIR and verified PS2 MDL; unique matching PSP model hash and bounded PSP MDL'
        })
    return sorted(rows, key=lambda row: row['psp_model_id'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ps2-dtz', required=True, type=Path)
    parser.add_argument('--ps2-img', required=True, type=Path)
    parser.add_argument('--ps2-dir', required=True, type=Path)
    parser.add_argument('--psp-dtz', required=True, type=Path)
    parser.add_argument('--psp-img', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    rows = recover_psp_cross_ids(args.ps2_dtz, args.ps2_img, args.ps2_dir, args.psp_dtz, args.psp_img)
    fields = ['name', 'native_hash', 'ps2_model_id', 'psp_model_id', 'ps2_start_sector',
              'ps2_sector_count', 'psp_start_sector', 'psp_sector_count', 'ps2_dir_start_sector',
              'ps2_dir_sector_count', 'ps2_dir_relation', 'evidence']
    with args.output.open('w', encoding='utf-8', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
    print(f'Recovered {len(rows)} PSP names with independently verified different model IDs')


if __name__ == '__main__':
    main()
