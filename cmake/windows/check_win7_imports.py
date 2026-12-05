#!/usr/bin/env python3
"""Inspect Windows PE dependencies and a limited set of post-Windows-7 APIs."""

import argparse
from pathlib import Path
import struct
import sys


POST_WIN7_APIS = {
    "GetSystemTimePreciseAsFileTime", "WaitOnAddress", "WakeByAddressSingle",
    "WakeByAddressAll", "CreateFile2", "GetDpiForWindow", "GetDpiForSystem",
    "GetSystemMetricsForDpi", "AdjustWindowRectExForDpi", "SetThreadDescription",
    "GetThreadDescription", "IsWow64Process2", "GetTempPath2W", "GetTempPath2A",
    "SetProcessDpiAwarenessContext", "SetThreadDpiAwarenessContext",
    "GetOverlappedResultEx", "GetCurrentPackageId", "GetCurrentPackageInfo",
    "GetCurrentPackagePath", "GetCurrentPackageFullName", "GetCurrentPackageFamilyName",
    "GetPackageId", "GetPackageFamilyName", "GetPackageFullName",
    "CreateDXGIFactory2",
}


# Names supplied as system libraries by Windows versions newer than 7.
# XAudio2_9redist.dll is deliberately absent: that redistributable is
# designed for deployment on Windows 7 SP1. Inspect shipped copies too.
POST_WIN7_SYSTEM_DLLS = {
    "combase.dll", "d3d12.dll", "dcomp.dll", "dxcore.dll", "shcore.dll",
    "xaudio2_8.dll", "xaudio2_9.dll", "xinput1_4.dll",
}


def local_library(dll, directories):
    for directory in directories:
        try:
            found = next((entry for entry in directory.iterdir()
                if entry.is_file() and entry.name.lower() == dll.lower()), None)
        except OSError:
            continue
        if found is not None:
            return found
    return None


class PortableExecutable:
    def __init__(self, data):
        self.data = data
        if self.read(0, 2) != b"MZ":
            raise ValueError("missing DOS signature")
        pe = self.integer(0x3c, 4)
        if self.read(pe, 4) != b"PE\0\0":
            raise ValueError("missing PE signature")
        self.machine = self.integer(pe + 4, 2)
        sections = self.integer(pe + 6, 2)
        optional_size = self.integer(pe + 20, 2)
        optional = pe + 24
        self.read(optional, optional_size)
        magic = self.integer(optional, 2)
        if magic == 0x20b:
            self.pointer_size = 8
            self.image_base = self.integer(optional + 24, 8)
            directory_count_offset, directory_offset = 108, 112
        elif magic == 0x10b:
            self.pointer_size = 4
            self.image_base = self.integer(optional + 28, 4)
            directory_count_offset, directory_offset = 92, 96
        else:
            raise ValueError("unsupported PE optional header")
        if optional_size < directory_offset:
            raise ValueError("truncated optional header")
        self.subsystem = (self.integer(optional + 48, 2), self.integer(optional + 50, 2))
        count = self.integer(optional + directory_count_offset, 4)
        count = min(count, (optional_size - directory_offset) // 8)
        self.directories = [struct.unpack_from("<II", data, optional + directory_offset + index * 8)
                            for index in range(count)]
        self.sections = []
        for index in range(sections):
            start = optional + optional_size + index * 40
            self.read(start, 40)
            virtual_size, address, raw_size, raw = struct.unpack_from("<IIII", data, start + 8)
            self.sections.append((address, max(virtual_size, raw_size), raw, raw_size))

    def read(self, offset, size):
        if offset < 0 or size < 0 or offset + size > len(self.data):
            raise ValueError("truncated PE structure")
        return self.data[offset:offset + size]

    def integer(self, offset, size):
        return int.from_bytes(self.read(offset, size), "little")

    def resolve(self, rva, size=1):
        for address, virtual_size, raw, raw_size in self.sections:
            relative = rva - address
            if 0 <= relative and relative + size <= virtual_size and relative + size <= raw_size:
                self.read(raw + relative, size)
                return raw + relative
        raise ValueError(f"RVA 0x{rva:x} is not backed by a section")

    def string(self, rva):
        start = self.resolve(rva)
        for length in range(4096):
            position = self.resolve(rva + length)
            if self.data[position] == 0:
                return self.read(start, length).decode("ascii", errors="replace")
        raise ValueError("unterminated PE string")

    def imports_at(self, table):
        values = []
        ordinal_mask = 1 << (8 * self.pointer_size - 1)
        for index in range(65536):
            address = self.resolve(table + index * self.pointer_size, self.pointer_size)
            entry = self.integer(address, self.pointer_size)
            if not entry:
                return values
            values.append(f"ordinal {entry & 0xffff}" if entry & ordinal_mask else self.string(entry + 2))
        raise ValueError("unterminated import thunk table")

    def directory(self, index):
        return self.directories[index] if index < len(self.directories) else (0, 0)

    def imports(self):
        result = []
        rva, size = self.directory(1)
        if rva and size:
            for index in range(size // 20):
                offset = self.resolve(rva + index * 20, 20)
                original, stamp, forward, name, first = struct.unpack_from("<IIIII", self.data, offset)
                if not (original or stamp or forward or name or first):
                    break
                result.append(("import", self.string(name), self.imports_at(original or first)))
            else:
                raise ValueError("unterminated import directory")
        rva, size = self.directory(13)
        if rva and size:
            for index in range(size // 32):
                offset = self.resolve(rva + index * 32, 32)
                fields = struct.unpack_from("<IIIIIIII", self.data, offset)
                if not any(fields):
                    break
                attributes, name, _, _, table, _, _, _ = fields
                if not attributes & 1:
                    name -= self.image_base
                    table -= self.image_base
                result.append(("delay", self.string(name), self.imports_at(table)))
            else:
                raise ValueError("unterminated delay-import directory")
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="+", type=Path, help="executable or DLL files to inspect")
    parser.add_argument("--strict", action="store_true", help="fail if a listed API or subsystem requires review")
    parser.add_argument("--follow-local", action="store_true",
        help="also inspect imported DLLs found beside each file or in --search-dir")
    parser.add_argument("--search-dir", action="append", type=Path, default=[],
        help="additional DLL directory to search with --follow-local; may be repeated")
    args = parser.parse_args()
    has_risk = False
    pending = list(args.files)
    visited = set()
    while pending:
        path = pending.pop(0)
        identity = path.resolve()
        if identity in visited:
            continue
        visited.add(identity)
        try:
            image = PortableExecutable(path.read_bytes())
            imports = image.imports()
        except (OSError, ValueError, struct.error) as error:
            print(f"{path}: cannot inspect: {error}", file=sys.stderr)
            return 2
        print(f"{path}: PE subsystem {image.subsystem[0]}.{image.subsystem[1]:02d}")
        if image.machine not in (0x014c, 0x8664):
            print(f"  REVIEW: machine type 0x{image.machine:04x} is not x86 or x64")
            has_risk = True
        elif (image.machine == 0x014c and image.pointer_size != 4) or \
                (image.machine == 0x8664 and image.pointer_size != 8):
            print("  REVIEW: machine type and PE optional-header architecture disagree")
            has_risk = True
        if image.subsystem > (6, 1):
            print("  REVIEW: subsystem version is newer than Windows 7")
            has_risk = True
        for kind, dll, symbols in imports:
            print(f"  {kind}: {dll}")
            if dll.lower() in POST_WIN7_SYSTEM_DLLS:
                local = local_library(dll, [path.parent] + args.search_dir)
                if kind == "delay":
                    print(f"    REVIEW: {dll} is a newer Windows system DLL; this delay import may fail when used on Windows 7")
                else:
                    print(f"    REVIEW: {dll} is a newer Windows system DLL; this normal import may prevent startup on Windows 7")
                if local is not None:
                    print(f"    NOTE: a local file exists at {local}; verify its Windows 7 compatibility")
                has_risk = True
            if dll.lower().startswith(("api-ms-win-crt-", "vcruntime", "msvcp140")):
                print("    NOTE: requires a Windows 7-compatible Visual C++/Universal CRT runtime")
            for symbol in symbols:
                if symbol in POST_WIN7_APIS:
                    print(f"    REVIEW: {symbol} is newer than Windows 7")
                    has_risk = True
                elif symbol.startswith("ordinal "):
                    print(f"    REVIEW: {symbol} requires manual identification")
                    has_risk = True
            if args.follow_local:
                found = None
                for directory in [path.parent] + args.search_dir:
                    try:
                        found = next((entry for entry in directory.iterdir()
                            if entry.is_file() and entry.name.lower() == dll.lower()), None)
                    except OSError as error:
                        print(f"    NOTE: cannot inspect {directory}: {error}")
                    if found is not None:
                        break
                if found is not None:
                    pending.append(found)
                else:
                    print("    NOTE: not found locally; check the target system or deployed dependencies")
    print("This checks only listed imports; verify dependencies and runtime-loaded APIs on Windows 7 SP1.")
    return 1 if args.strict and has_risk else 0


if __name__ == "__main__":
    sys.exit(main())
