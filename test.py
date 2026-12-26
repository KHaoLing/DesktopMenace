"""Build and run the native regression tests on Linux. No external Python packages."""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", nargs="+", default=["clang++"], help="C++17 compiler(s)")
    parser.add_argument("--sanitize", action="store_true", help="enable ASan and UBSan")
    options = parser.parse_args()
    root = Path(__file__).resolve().parent
    sources = sorted(root.glob("test_*.cpp"))
    flags = ["-std=c++17", "-Wall", "-Wextra", "-Werror", "-pedantic-errors"]
    if options.sanitize:
        flags += ["-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                  "-fno-omit-frame-pointer"]
    else:
        flags += ["-O2"]
    with tempfile.TemporaryDirectory(prefix="desktop-menace-") as directory:
        for cxx in options.cxx:
            for source in sources:
                out = Path(directory) / source.stem
                extra = []
                if source.name in {"test_rest.cpp", "test_icons.cpp"}:
                    # Only link the exercised parts of main.cpp and their simulated Win32 APIs.
                    extra = ["-ffunction-sections", "-fdata-sections", "-fshort-wchar",
                             "-Wl,--gc-sections"]
                print(f"[{cxx}] {source.stem}", flush=True)
                subprocess.run([cxx, *flags, *extra, str(source), "-o", str(out)], check=True)
                subprocess.run([str(out)], check=True)
            print(f"{cxx} passed {len(sources)} tests.", flush=True)
        if os.environ.get("GITHUB_ACTIONS") == "true":
            subprocess.run(["python3", str(root / "tools" / "hiss_review.py"), "--cxx", options.cxx[0], "--out", str(root / "build-output")], check=True)
            subprocess.run(["python3", str(root / "tools" / "hiss_ab.py"), "--cxx", options.cxx[0], "--out", str(root / "build-output")], check=True)


if __name__ == "__main__":
    main()
