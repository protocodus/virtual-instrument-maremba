"""Freeze one independently buildable DSP tree for each listening-review stage."""
import hashlib
from pathlib import Path
import shutil


SHARED_DSP_HEADERS = (
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Dynamics/SlidingMinimum.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Dynamics/OutputStage.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Control/Smoother.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Filters/Biquad.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Filters/OnePole.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Filters/Thiran.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Math/Builtins.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Math/Complex.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Math/FastMath.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Math/Simd.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Modal/ModalBank.h"),
    Path("../../External/ProtocodusDSP/Source/ProtocodusDSP/Spectral/Fft.h"),
)


def dsp_files(directory):
    paths = sorted(p for p in directory.iterdir() if p.is_file() and p.suffix in (".cpp", ".h"))
    for header in SHARED_DSP_HEADERS:
        candidate = directory / header
        if candidate.is_file():
            paths.append(candidate)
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
