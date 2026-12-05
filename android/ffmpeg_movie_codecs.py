import argparse
from pathlib import Path
import subprocess


def missing_movie_components(prefix, nm):
    required = {
        "avcodec": {
            "allcodecs.o": {"ff_h264_decoder", "ff_atrac3_decoder", "ff_atrac3p_decoder"},
            "parsers.o": {"ff_h264_parser"},
        },
        "avformat": {"allformats.o": {"ff_mpegps_demuxer"}},
    }
    missing = []
    for library in ("avcodec", "avformat", "avutil", "swscale"):
        archive = prefix / "lib" / ("lib" + library + ".a")
        if not archive.is_file():
            missing.append(archive.name)
            continue
        if library not in required:
            continue
        result = subprocess.run([str(nm), "-A", "-u", str(archive)],
                                capture_output=True, text=True, errors="replace")
        if result.returncode:
            missing.append(archive.name + " (unreadable)")
            continue
        for member, symbols in required[library].items():
            # GNU nm prints archive:member:, LLVM nm prints archive(member):.
            registered = set()
            for line in result.stdout.splitlines():
                if ":" + member + ":" in line or "(" + member + "):" in line:
                    fields = line.split()
                    if len(fields) >= 2 and fields[-2] == "U":
                        registered.add(fields[-1])
            missing.extend(sorted(symbols - registered))
    return missing


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Check FFmpeg's registered Android PSP movie codecs.")
    parser.add_argument("prefix", type=Path)
    parser.add_argument("nm", type=Path)
    args = parser.parse_args()
    missing = missing_movie_components(args.prefix, args.nm)
    if missing:
        parser.exit(1, "Missing Android FFmpeg movie components: " + ", ".join(missing) + "\n")
