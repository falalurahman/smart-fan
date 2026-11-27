# PlatformIO pre-build script (see extra_scripts in platformio.ini).
#
# All targets share one managed_components/ folder, but each chip has its own
# lockfile (dependencies.lock.<chip>). When you build another chip, the ESP-IDF
# component manager rewrites managed_components/ for that chip: it removes
# components the chip doesn't use (e.g. the lan867x Ethernet driver exists only
# for the classic ESP32) and swaps in other versions where the lockfiles differ
# (e.g. esp-dsp 1.7.0 vs 1.8.2). The next incremental build of the first chip
# then fails with
#   "Source `managed_components/<component>/...' not found".
#
# Before each build, check every component in this chip's lockfile: it must be
# present and its .component_hash must match the lockfile. If any doesn't,
# delete the CMake cache so the build reconfigures and the component manager
# restores the right version. Compiled objects are kept, so this costs a
# reconfigure (plus recompiling the swapped components), not a full rebuild.

Import("env")  # noqa: F821  (provided by PlatformIO/SCons)

import re
from pathlib import Path

project_dir = Path(env.subst("$PROJECT_DIR"))      # noqa: F821
build_dir = Path(env.subst("$BUILD_DIR"))          # noqa: F821
mcu = env.BoardConfig().get("build.mcu", "")       # noqa: F821

lock_file = project_dir / f"dependencies.lock.{mcu}"
cmake_cache = build_dir / "CMakeCache.txt"


def locked_components(text):
    """Yield (folder_name, component_hash or None) for each top-level lock entry."""
    name, digest = None, None
    for line in text.splitlines():
        top = re.match(r"^  ([\w.-]+)/([\w.-]+):\s*$", line)
        if top or re.match(r"^\S", line):
            if name:
                yield name, digest
            name = f"{top.group(1)}__{top.group(2)}" if top else None
            digest = None
            continue
        found = re.match(r"^    component_hash:\s*(\S+)", line)
        if name and found:
            digest = found.group(1)
    if name:
        yield name, digest


if lock_file.is_file() and cmake_cache.is_file():
    managed = project_dir / "managed_components"
    stale = []
    for folder, digest in locked_components(lock_file.read_text()):
        path = managed / folder
        if not path.is_dir():
            stale.append(f"{folder} (missing)")
            continue
        hash_file = path / ".component_hash"
        if digest and hash_file.is_file() and hash_file.read_text().strip() != digest:
            stale.append(f"{folder} (other version)")
    if stale:
        shown = ", ".join(stale[:3]) + (" ..." if len(stale) > 3 else "")
        print(f"[ensure_managed_components] {mcu}: {shown}; forcing CMake reconfigure")
        cmake_cache.unlink()
