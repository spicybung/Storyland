#!/usr/bin/env python3
"""Generate a compact IV handling table from a user-provided handling.dat."""

import argparse
from collections import Counter
from pathlib import Path
import re
import math
import zlib


def model_hash(name):
    return zlib.crc32(name.upper().encode('ascii')) ^ 0xffffffff


def generate(source, destination):
    rows = []
    for line_number, line in enumerate(source.read_text(encoding='utf-8-sig').splitlines(), 1):
        columns = line.partition(';')[0].split()
        if not columns or not re.fullmatch(r'[A-Za-z0-9_]+', columns[0]):
            continue
        if len(columns) != 37:
            continue
        name = columns[0]
        try:
            values = tuple(float(columns[index]) for index in (1, 4, 5, 6, 11, 15, 2, 7, 9, 10, 12, 13, 16, 17, 20, 21, 22, 23, 27, 28))
        except ValueError as error:
            raise ValueError(f'invalid handling row {line_number}: {name}') from error
        if not all(math.isfinite(value) for value in values):
            raise ValueError(f'non-finite handling value on row {line_number}: {name}')
        rows.append((model_hash(name), name, values))
    if not rows:
        raise ValueError('no base vehicle handling records found')
    collisions = Counter(row[0] for row in rows)
    if any(count > 1 for count in collisions.values()):
        raise ValueError('duplicate model-name hashes in handling records')
    rows.sort()
    output = ['#pragma once', '', '#include <cstdint>', '#include <cstddef>', '',
        '// Generated from the user-supplied GTA IV handling.dat.',
        'struct StorylandIvHandlingRecord {',
        '    uint32_t nameHash;', '    const char* name;',
        '    float mass, centerX, centerY, centerZ, maximumKmh, steeringDegrees;',
        '    float drag, driveBias, driveForce, driveInertia, brakeForce, brakeBias;',
        '    float tractionMax, tractionMin, tractionBias, suspensionForce;',
        '    float suspensionCompression, suspensionRebound, suspensionBias, collisionDamage;', '};', '',
        'inline const StorylandIvHandlingRecord* storylandIvHandlingRecord(uint32_t hash) {',
        '    static constexpr StorylandIvHandlingRecord rows[] = {']
    for value, name, fields in rows:
        numbers = [f'{value:.9g}' for value in fields]
        floats = ', '.join((value if '.' in value or 'e' in value else value + '.0') + 'f' for value in numbers)
        output.append(f'        {{0x{value:08X}u, "{name}", {floats}}},')
    output.extend(['    };', '    // Stories calls the same motorcycle model PCJ600.',
        f'    if(hash==0x{model_hash("PCJ600"):08X}u)hash=0x{model_hash("PCJ"):08X}u;',
        '    size_t first=0,last=sizeof(rows)/sizeof(rows[0]);',
        '    while(first<last) {', '        const size_t middle=first+(last-first)/2;',
        '        if(rows[middle].nameHash<hash)first=middle+1;else last=middle;', '    }',
        '    return first<sizeof(rows)/sizeof(rows[0])&&rows[first].nameHash==hash?&rows[first]:nullptr;',
        '}', ''])
    destination.write_text('\n'.join(output), encoding='utf-8')
    return len(rows)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path)
    parser.add_argument('destination',type=Path)
    args=parser.parse_args()
    print('Generated',generate(args.source,args.destination),'vehicle records')


if __name__=='__main__':
    main()
