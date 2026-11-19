#!/usr/bin/env python3
"""Build and run only the portable core. This is not a Windows/MSVC build."""
import os
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
build = root / "out" / "portable"
build.mkdir(parents=True, exist_ok=True)
mode = sys.argv[1] if len(sys.argv) > 1 else "sanitized"
if mode not in ("sanitized", "release"):
    raise SystemExit("usage: python3 tests/run_portable.py [sanitized|release]")
sources = ["tests/core_tests.cpp", "Flux_DLL/src/settings/Settings.cpp",
           "Flux_DLL/src/settings/ConfigStore.cpp", "Flux_DLL/src/menu/MenuModel.cpp",
           "Flux_DLL/src/menu/MenuLayout.cpp", "tests/game_tests.cpp",
           "src/game/GameVersion.cpp", "src/game/GameContext.cpp", "src/game/Offsets.cpp",
           "src/game/OffsetManager.cpp", "src/game/OffsetPreflight.cpp", "src/game/SignatureScanner.cpp"]
command = [os.environ.get("CXX", "g++"), "-std=c++20", "-pthread", "-Wall", "-Wextra",
           "-Wpedantic", "-Wconversion", "-Wsign-conversion", "-Werror", "-I", str(root)]
command += ["-isystem", str(root / "third_party/json/single_include")]
command += ["-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"] if mode == "sanitized" else ["-O2", "-DNDEBUG"]
binary = build / ("core_tests_" + mode)
command += [str(root / source) for source in sources] + ["-o", str(binary)]
print("COMMAND:", " ".join(command), flush=True)
subprocess.run(command, check=True, cwd=root)
subprocess.run([str(binary)], check=True, cwd=root)
