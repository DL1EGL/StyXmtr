"""Format the C++ sources with clang-format (.clang-format in the root).

    python tools/format.py            format src, tests and tools in place
    python tools/format.py --check    only list the files that would change

clang-format comes from CLANG_FORMAT, the PATH or Visual Studio's LLVM
folder. Other major versions may format some lines differently; the
sources were formatted with clang-format 22.
"""

import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PATTERNS = ["src/*.cpp", "src/*.h", "tests/*.cpp", "tests/*.h", "tools/*.cpp", "tools/*.h"]


def find_clang_format():
    exe = os.environ.get("CLANG_FORMAT") or shutil.which("clang-format")
    if exe:
        return exe
    vs = glob.glob(r"C:\Program Files\Microsoft Visual Studio\*\*\VC\Tools\Llvm\x64\bin\clang-format.exe")
    if vs:
        return sorted(vs)[-1]
    sys.exit("clang-format not found; set CLANG_FORMAT.")


def main():
    check = "--check" in sys.argv[1:]
    exe = find_clang_format()
    files = subprocess.run(["git", "ls-files", *PATTERNS], cwd=ROOT, capture_output=True, text=True,
                           check=True).stdout.split()
    changed = []
    for name in files:
        path = os.path.join(ROOT, name)
        with open(path, "rb") as f:
            before = f.read()
        after = subprocess.run([exe, "--style=file", "--assume-filename=" + path], input=before,
                               capture_output=True, check=True).stdout
        # Compare without line endings: git checks out CRLF on Windows.
        if before.replace(b"\r\n", b"\n") == after.replace(b"\r\n", b"\n"):
            continue
        changed.append(name)
        if not check:
            with open(path, "wb") as f:
                f.write(after)
    for name in changed:
        print(name)
    if check and changed:
        print(f"{len(changed)} file(s) not formatted", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
