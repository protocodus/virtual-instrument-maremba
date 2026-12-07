"""Freeze one independently buildable DSP tree for each listening-review stage."""
import hashlib
from pathlib import Path
import shutil


MINIMUM = Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Dynamics/SlidingMinimum.h")
SIMD_HEADERS = (
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Math/Simd.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Math/Builtins.h"),
)


def dsp_files(directory):
    paths = sorted(p for p in directory.iterdir() if p.is_file() and p.suffix in (".cpp", ".h"))
    headroom = directory / "OutputHeadroom.h"
    if headroom.is_file():
        text = headroom.read_text()
        if MINIMUM.as_posix() in text or "ProtocodusDSP/Dynamics/SlidingMinimum.h" in text:
            paths.append(directory / MINIMUM)
    simd = directory / "SimdLanes.h"
    if simd.is_file() and "ProtocodusDSP/Math/Simd.h" in simd.read_text():
        paths.extend(directory / header for header in SIMD_HEADERS)
    return paths


def source_hashes(directory):
    return {p.relative_to(directory).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in dsp_files(directory)}


def saved_baseline(output):
    stage = output / "sources/before"
    for path in (stage / "Source/DSP", stage / "DSP"):
        if path.is_dir():
            return path
    return Path("/tmp/maremba-realism-baseline/DSP")


def freeze_dsp(source, output, stage):
    hashes = source_hashes(source)
    if "MarembaEngine.cpp" not in hashes:
        raise RuntimeError(f"No DSP engine at {source}")
    frozen = output / "sources" / stage / "Source/DSP"
    frozen.mkdir(parents=True, exist_ok=True)
    if source.resolve() != frozen.resolve():
        for old in frozen.iterdir():
            if old.is_file() and old.suffix in (".h", ".cpp") and old.name not in hashes:
                old.unlink()
        for name in hashes:
            destination = frozen / name
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source / name, destination)
    if source_hashes(source) != hashes or source_hashes(frozen) != hashes:
        raise RuntimeError(f"DSP source changed while freezing {stage}")
    return frozen, hashes
