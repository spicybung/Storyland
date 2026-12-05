#!/usr/bin/env python3
"""Generate the corroborated PSP world-name lookup from the evidence CSV."""

import argparse
import csv
from pathlib import Path
import re


def write_world_name_header(csv_path, output_path):
    names = {}
    with csv_path.open(newline='', encoding='utf-8') as source:
        for row in csv.DictReader(source):
            if not row['nearest_position_distance'] or int(row['psp_area_reference_count']) < 1:
                continue
            if float(row['nearest_position_distance']) > 0.1:
                continue
            model_id = int(row['psp_model_id'])
            model_hash = int(row['name_hash_hex'], 16)
            name = row['model_name']
            if not re.fullmatch(r'[A-Za-z0-9_+]+', name):
                raise ValueError('Invalid model name: ' + name)
            value = (model_hash, name)
            if model_id in names and names[model_id] != value:
                raise ValueError('Ambiguous PSP model ID: ' + str(model_id))
            names[model_id] = value
    lines = [
        '#pragma once', '', '#include <cstdint>', '',
        '// PSP names corroborated by a source IPL, model hash, native placement and AERA row.',
        'inline const char* storylandVcsWorldName(uint32_t id, uint32_t hash, bool psp) {',
        '    if (!psp) return nullptr;', '    switch (id) {'
    ]
    for model_id, (model_hash, name) in sorted(names.items()):
        lines.append(f'    case {model_id}u: return hash == 0x{model_hash:08X}u ? "{name}" : nullptr;')
    lines.extend(['    default: return nullptr;', '    }', '}', ''])
    output_path.write_text('\n'.join(lines), encoding='utf-8')
    return len(names)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('csv', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    print('Wrote', write_world_name_header(args.csv, args.output), 'corroborated PSP model names')


if __name__ == '__main__':
    main()
