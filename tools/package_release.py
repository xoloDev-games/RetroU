#!/usr/bin/env python3
"""Package committed RetroU sources and the matching Wii U applications."""
from __future__ import annotations

import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import zipfile
from xml.sax.saxutils import escape
from PIL import Image, ImageDraw, ImageFont
from package_msx_cbios import collect_files as collect_cbios_files

ROOT = Path(__file__).resolve().parents[1]
GIT = r"C:\Program Files\Git\cmd\git.exe" if os.name == "nt" else shutil.which("git")
APPS = {"nes": "RetroNESU", "snes": "RetroSNESU", "gba": "RetroGBAU", "n64": "RetroN64U",
        "msx": "RetroMSXU", "fbneo": "RetroFBNeoU", "atari2600": "RetroAtari2600U"}
ROM_DIRECTORIES = ("atari2600", "atari5200", "atari7800", "nes", "snes", "gba", "n64", "msx", "neogeo/aes-mvs", "neogeo/cd",
                   "pocket/mono", "pocket/color", "cps/cps1", "cps/cps2", "cps/cps3")
CORES = {
    "a5200": ("https://github.com/libretro/a5200", "40c6f2f1ad4a3145b328d5baaf010fae6c7e752b"),
    "prosystem": ("https://github.com/libretro/prosystem-libretro", "8a88014287c7a01cd568067e5a557d0a2b2a051f"),
    "stella2014": ("https://github.com/libretro/stella2014-libretro", "7d1361e407e63f29e52892655069e5fb4096e691"),
    "fceumm": ("https://github.com/libretro/libretro-fceumm", "e0f3086a8104f8fbbe49a2615b10401504a9533f"),
    "snes9x": ("https://github.com/libretro/snes9x", "fae2fea08f74180759ef540ee94259213f503480"),
    "mgba": ("https://github.com/libretro/mgba", "7a12d6d4b9acb14c0ae62c9166b6a2f3d08007f6"),
    "bluemsx": ("https://github.com/libretro/blueMSX-libretro", "75de53a3c851e1e951f09add6b59314cdf06b46b"),
    "fbneo": ("https://github.com/libretro/FBNeo", "20acf9f515c7e3f6efa48c10b5dd5b180db709af"),
}
EXCLUDED = {".o", ".a", ".elf", ".rpx", ".wuhb", ".nes", ".sfc", ".smc", ".gba", ".gb", ".gbc", ".z64", ".n64", ".v64", ".nds"}
EXCLUDED.update({".a52", ".a78", ".car", ".a26", ".mvc", ".rom", ".mx1", ".mx2", ".dsk", ".cas", ".bin", ".zip", ".7z", ".chd", ".iso", ".img", ".cue", ".ccd"})


def git(*args: str, cwd: Path = ROOT) -> bytes:
    return subprocess.check_output([GIT, "-C", str(cwd), *args])


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def put(archive: zipfile.ZipFile, name: str, data: bytes) -> None:
    # A fixed timestamp also keeps the archive manifest reproducible.
    entry = zipfile.ZipInfo(name, (2026, 11, 23, 0, 0, 0))
    entry.compress_type = zipfile.ZIP_DEFLATED
    entry.external_attr = (0o100755 if name.endswith(".sh") else 0o100644) << 16
    archive.writestr(entry, data)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", required=True)
    parser.add_argument("--local-build", "--test-build", dest="local_build", action="store_true", help="Package the current source snapshot without publishing or asserting hardware validation")
    parser.add_argument("--stable", action="store_true", help="Package a stable release with the recorded WUHB/Aroma validation; RPX validation remains separate")
    parser.add_argument("--prerelease", action="store_true", help="Package committed sources for a prerelease; hardware limitations remain documented")
    args = parser.parse_args()
    if not re.fullmatch(r"v\d+\.\d+\.\d+(?:-[A-Za-z0-9.]+)?", args.version):
        parser.error("Use a version such as v0.1.0")
    dirty = bool(git("status", "--porcelain", "--untracked-files=no").strip())
    if dirty and not args.local_build:
        raise SystemExit("Commit the source changes before packaging")
    if sum((args.local_build, args.prerelease, args.stable)) != 1:
        parser.error("Choose exactly one of --local-build, --prerelease or --stable")
    output = ROOT / "dist" / "releases" / args.version
    output.mkdir(parents=True, exist_ok=True)
    dependency_dir = ROOT / "native/build/release-dependencies"
    dependency_manifest = json.loads((dependency_dir / "manifest.json").read_text())
    for dependency in dependency_manifest:
        if digest((dependency_dir / dependency["file"]).read_bytes()) != dependency["sha256"]:
            raise SystemExit(f"Dependency checksum mismatch: {dependency['file']}")
    revision = git("rev-parse", "HEAD").decode().strip()
    tested_environment = "Stable release 2026-12-24: NES/SNES netplay v6 validated by the user in Cemu host + Wii U WUHB/Aroma guest (v0.11.0, NET-1..NET-8, UPnP host/diagnostic/stop in Cemu, armed-room cancellation); FBNeo multi-peer online validated by the user in Cemu multi-instance (host + multiple guests, up to 6 slots according to driver, dynamic slot allocation, 3+3 and multiple guests, single spectator, hot-join with raw same-endian savestate, kick with hot SlotRemap without shifting other slots, quick online menu, handshake/fingerprint/password reject returning to library, clean disarm on close/exit, desync detection every 60 frames and fixed 1-frame-per-netstep fix verified with no fbneo_multi_desync after opening/confirming controller order). No physical Wii U<->Wii U FBNeo test was possible (no second console); FBNeo raw savestate sync is same-endian only and Cemu<->Wii U is not asserted for FBNeo. Automatic UPnP/NAT-PMP remains connected to NES/SNES only. RPX not asserted."
    known_issues = ["Netplay in NES/SNES WUHB apps (v6, max 2 players, validated Cemu host + Wii U guest) and FBNeo WUHB (multi-peer up to 6 slots/driver, validated in Cemu multi-instance only)", "FBNeo online not tested on physical Wii U<->Wii U (no second console available); FBNeo raw savestate sync is same-endian only (Cemu<->Cemu or Wii U<->Wii U), Cemu<->Wii U is not supported/asserted for FBNeo", "FBNeo multi-peer has no rollback (fixed 3-frame input delay plus state sync on join) and its automatic UPnP/NAT-PMP port mapping is not connected; NES/SNES keeps UPnP/NAT-PMP with NAT-PMP fallback and external guest via public IP pending production validation", "NAT-PMP fallback not exercised in Cemu because the router used UPnP; manual TCP port forward remains fallback and CGNAT/double NAT is not traversed", "RPX hardware testing remains discarded (REL-4)", "GBA keeps an occasional 25-27 ms frame inside mGBA emulation", "UPDATE-SELF-1 pending final Wii U confirmation from v0.10.1"]
    validation_suite = "docs/netplay-validation.md"
    if args.prerelease or args.local_build:
        tested_environment = "Development/test build 2026-12-26 based on v0.12.0 for Discord testing: NES/SNES/FBNeo retain the v0.12.0 online implementations; N64/RetroU64 online (NET-13) is newly implemented and compiled (host/guest, up to 4 players by local ports, dynamic slots, one spectator, hot-join with in-memory state sync, input delay, handshake/ROM/password validation, kick/close/leave, quick online menu, isolated online saves and desync hash logging). N64 online has NOT been validated on Wii U hardware or Cemu (Cemu cannot execute Not64 dynarec reliably); it is provided as-is assuming behavior for community testing. RPX not asserted."
        known_issues.insert(0, "N64 online is an untested development implementation (NET-13); expect bugs, use same build on both Wii U consoles, same-endian raw state sync only, no rollback, no automatic Cemu validation")
        validation_suite = "docs/n64-netplay-validation.md"
    manifest = {"version": args.version, "project_revision": revision, "publisher": "xoloDev",
                "local_build": args.local_build, "prerelease": args.prerelease, "source_dirty": dirty,
                "tested_environment": tested_environment,
                "tiramisu": "RPX generated; hardware testing discarded by user (REL-4), not asserted validated",
                "validation_suite": validation_suite,
                "known_issues": known_issues,
                "license_review": "Notices and corresponding sources included; no repository fundraising; docs/expansion-licenses.md",
                "cores": {}, "artifacts": {}, "source_dependencies": dependency_manifest, "packages": {}}
    engine_dir = ROOT / "native/cores/retrou64"
    engine_revision = (engine_dir / "REVISION").read_text(encoding="ascii").strip()
    if not re.fullmatch(r"[0-9a-f]{40}", engine_revision):
        raise SystemExit("Invalid vendored RetroU64 revision")
    manifest["cores"]["retrou64"] = {
        "source_project": "RetroU64",
        "revision": engine_revision,
        "source_path": engine_dir.relative_to(ROOT).as_posix(),
    }
    cafeglsl = engine_dir / "third_party/cafeglsl"
    manifest["cafeglsl_sdk"] = {"upstream": "https://github.com/Exzap/CafeGLSL",
        "archive_sha256": digest((cafeglsl / "lib/libcafeglsl.a").read_bytes()),
        "note": "Exact prebuilt MIT/Mesa SDK supplied with the source package; upstream notices preserved"}
    package_root = Path(os.environ.get("DEVKITPRO", "C:/devkitPro" if os.name == "nt" else "/opt/devkitpro"))
    if os.name == "nt" and not package_root.exists():
        package_root = Path("C:/devkitPro")
    for desc in sorted((package_root / "msys2/var/lib/pacman/local").glob("*/desc")):
        fields = desc.read_text(errors="replace").split("\n\n")
        values = {section.splitlines()[0]: section.splitlines()[1:] for section in fields if section.strip()}
        name = values.get("%NAME%", [""])[0]
        if name.startswith(("wiiu-", "ppc-", "wut", "devkitppc-", "devkitPPC")):
            manifest["packages"][name] = values.get("%VERSION%", [""])[0]
    for core, (url, expected) in CORES.items():
        core_dir = ROOT / ".cores" / core
        allowed = ["src/third-party/zlib/contrib/minizip/ioapi.c"] if core == "mgba" else []
        if (core_dir / ".retrou-source-revision").is_file() and not (core_dir / ".git").exists():
            # .cores restaurado desde el ZIP de fuentes (sin .git): la revision
            # queda fijada por el marcador y los cambios esperados son los
            # parches documentados que aplica build-static-cores.sh.
            actual = (core_dir / ".retrou-source-revision").read_text(encoding="ascii").strip()
            changed = [name for name in allowed if (core_dir / name).is_file()]
        else:
            actual = git("rev-parse", "HEAD", cwd=core_dir).decode().strip()
            changed = git("diff", "--name-only", cwd=core_dir).decode().splitlines()
        if actual != expected:
            raise SystemExit(f"Unexpected {core} revision: {actual}")
        if changed != allowed:
            raise SystemExit(f"Unexpected {core} modifications: {changed}")
        manifest["cores"][core] = {"upstream": url, "revision": actual, "modified_files": changed}
    binary_zip = output / f"RetroU-{args.version}.zip"
    source_zip = output / f"RetroU-{args.version}-sources.zip"
    cbios_files = collect_cbios_files()
    manifest["included_firmware"] = {
        "name": "C-BIOS", "version": "0.23", "scope": "MSX/MSX2/MSX2+ cartridges",
        "upstream": "https://cbios.sourceforge.net/", "source_revision": CORES["bluemsx"][1],
        "files": {name: digest(data) for name, data in cbios_files.items()}}
    with zipfile.ZipFile(binary_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as package:
        for system, app in APPS.items():
            for extension, magic in (("wuhb", b"WUHB"), ("rpx", b"\x7fELF")):
                path = ROOT / f"native/build/retrou_{system}_gx2.{extension}"
                data = path.read_bytes()
                if data[:4] != magic:
                    raise SystemExit(f"Invalid {extension} header: {path}")
                if data != (ROOT / f"dist/wiiu/apps/{app}/{app}.{extension}").read_bytes():
                    raise SystemExit(f"Staged {extension} differs: {app}")
                entry = f"wiiu/apps/{app}/{app}.{extension}"
                put(package, entry, data)
                manifest["artifacts"][entry] = {"sha256": digest(data), "bytes": len(data)}
            asset_root = ROOT / ("native/build/generated-assets" if system in ("msx", "fbneo", "atari2600") else "assets/console")
            icon = Image.open(asset_root / system / "icon.png").convert("RGBA")
            icon.thumbnail((48, 48), Image.Resampling.LANCZOS)
            launcher_icon = Image.new("RGBA", (128, 48), (18, 25, 36, 255))
            launcher_icon.alpha_composite(icon, (0, 0))
            draw = ImageDraw.Draw(launcher_icon)
            font = ImageFont.truetype(str(ROOT / "native/content/ui.ttf"), 15)
            draw.text((52, 3), "RetroU", font=font, fill="white")
            draw.text((52, 25), "Atari" if system == "atari2600" else system.upper(), font=font, fill=(130, 190, 245))
            icon_data = io.BytesIO()
            launcher_icon.save(icon_data, format="PNG")
            put(package, f"wiiu/apps/{app}/icon.png", icon_data.getvalue())
            meta = (f'<?xml version="1.0" encoding="UTF-8"?>\n<app version="1"><name>{"RetroU64" if system == "n64" else "RetroU " + ("Atari" if system == "atari2600" else system.upper())}</name>'
                    f'<coder>xoloDev</coder><version>{escape(args.version)}</version><release_date>20261224000000</release_date>'
                    f'<short_description>{"RetroU64" if system == "n64" else "RetroU " + ("Atari" if system == "atari2600" else system.upper())}</short_description>'
                    '<long_description>Frontend RetroU con motor integrado. Hecho con asistencia de IA. '
                    'ROMs: sd:/retrou/roms/' + ("neogeo/, pocket/, cps/" if system == "fbneo" else "atari2600/, atari5200/, atari7800/" if system == "atari2600" else system + "/") + '. Consulte CREDITS.md y LICENSES.md. '
                    'Incluye C-BIOS libre para MSX. '
                    + 'RetroU64 integrado. Migración N64 con respaldo en retrou/trash.'
                    + '</long_description></app>\n')
            put(package, f"wiiu/apps/{app}/meta.xml", meta.encode())
        for name, data in cbios_files.items():
            put(package, name, data)
        for folder in ROM_DIRECTORIES:
            directory = zipfile.ZipInfo("retrou/roms/" + folder + "/", (2026, 12, 1, 0, 0, 0))
            directory.external_attr = (0o40755 << 16) | 0x10
            package.writestr(directory, b"")
        for name in ("LICENSE", "LICENSES.md", "CREDITS.md"):
            put(package, name, (ROOT / name).read_bytes())
        put(package, "LEEME.md", (ROOT / "docs/release.md").read_bytes())
        notes = ROOT / "docs" / f"release-notes-{args.version}.md"
        if notes.is_file():
            put(package, f"docs/{notes.name}", notes.read_bytes())
        put(package, "docs/n64-data-migration-plan.md", (ROOT / "docs/n64-data-migration-plan.md").read_bytes())
        put(package, "docs/retrou64-cleanup-validation.md", (ROOT / "docs/retrou64-cleanup-validation.md").read_bytes())
        put(package, "docs/retrou64-integration.md", (ROOT / "docs/retrou64-integration.md").read_bytes())
        put(package, "docs/rom-name-normalization.md", (ROOT / "docs/rom-name-normalization.md").read_bytes())
        if args.prerelease or args.local_build:
            put(package, "LEEME-PRUEBAS.md", (ROOT / "docs/n64-data-migration-plan.md").read_bytes())
        for name in ("netplay-validation.md", "n64-netplay-validation.md", "hardware-release-v0.12.0.md", "hardware-release-v0.11.0.md", "updater.md", "gba-gb.md", "v0.8.x-validation.md", "hardware-release-v0.10.1.md", "hardware-release-v0.10.0.md", "hardware-release-v0.9.0.md", "video-filters.md", "n64-graphics-video-cheats.md", "hardware-release-v0.5.2.md", "release-notes-v0.5.2.md", "pocket-raw-validation.md", "hardware-release-v0.5.1.md", "release-notes-v0.5.1.md", "hardware-release-v0.5.0.md", "release-notes-v0.5.0.md", "fbneo-arcade-validation.md", "n64-video-validation.md", "hardware-release-v0.4.0.md", "release-notes-v0.4.0.md", "atari-multicore-usage.md", "atari-multicore-validation.md", "hardware-release-v0.3.0.md", "release-notes-v0.3.0.md", "n64-menu-validation.md", "atari2600-usage.md", "atari2600-validation.md", "netplay-kaillera-review.md", "hardware-release-v0.2.2.md", "release-notes-v0.2.2.md", "hardware-validation.md", "hardware-suite-v0.2.1.md", "hardware-suite-v0.2.2.md", "hardware-suite-v0.2.2-fixes.2.md", "hardware-suite-v0.2.2-fixes.3.md", "expansion-licenses.md", "expansion-20261201-contract.md", "expansion-usage.md", "fbneo-romsets.md"):
            put(package, "docs/" + name, (ROOT / "docs" / name).read_bytes())
        for path in sorted((ROOT / "licenses").rglob("*")):
            if path.is_file():
                name = path.relative_to(ROOT).as_posix()
                # Windows paths are case-insensitive; do not duplicate upstream
                # blueMSX notices under a different case when extracting to SD.
                if name.casefold() not in {n.casefold() for n in cbios_files}:
                    put(package, name, path.read_bytes())
        manifest_data = (json.dumps(manifest, indent=2, ensure_ascii=False) + "\n").encode()
        put(package, "build-manifest.json", manifest_data)
    with zipfile.ZipFile(source_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as package:
        names = set(git("ls-files", "-z").decode().split("\0"))
        if args.local_build:
            names.update(git("ls-files", "--others", "--exclude-standard", "-z", "native/src", "native/tests", "docs", "licenses", "assets/generated", "tools/generate_fbneo_catalog.py", "tools/generate_fbneo_registry.py", "tools/package_msx_cbios.py").decode().split("\0"))
        source_hashes = {}
        for name in sorted(names):
            path = ROOT / name
            if not name or not path.is_file():
                continue
            data = path.read_bytes(); source_hashes[name] = digest(data)
            put(package, "RetroU/" + name, data)
        put(package, "RetroU/source-snapshot-sha256.json", (json.dumps(source_hashes, indent=2) + "\n").encode())
        for core in CORES:
            core_dir = ROOT / ".cores" / core
            if (core_dir / ".git").exists():
                with zipfile.ZipFile(io.BytesIO(git("archive", "--format=zip", "HEAD", cwd=core_dir))) as sources:
                    for entry in sources.infolist():
                        if entry.is_dir() or Path(entry.filename).suffix.lower() in EXCLUDED:
                            continue
                        data = sources.read(entry)
                        if entry.filename in manifest["cores"][core]["modified_files"]:
                            data = (core_dir / entry.filename).read_bytes().replace(b"\r\n", b"\n")
                        put(package, f"RetroU/.cores/{core}/{entry.filename}", data)
            else:
                # .cores restaurado desde un ZIP de fuentes (sin .git): se
                # empaquetan los archivos con el mismo filtro de extensiones.
                for path in sorted(core_dir.rglob("*")):
                    if not path.is_file():
                        continue
                    rel = path.relative_to(core_dir).as_posix()
                    if rel.split("/")[0] == "build" or path.suffix.lower() in EXCLUDED:
                        continue
                    put(package, f"RetroU/.cores/{core}/{rel}", path.read_bytes().replace(b"\r\n", b"\n"))
            put(package, f"RetroU/.cores/{core}/.retrou-source-revision", (CORES[core][1] + "\n").encode())
        # Only the freely redistributable C-BIOS ROMs bypass the source archive's
        # firmware exclusion. Other upstream Machines remain excluded.
        prefix = "retrou/config/msx/system/"
        for name, data in cbios_files.items():
            if name.startswith(prefix) and name.endswith(".rom"):
                put(package, "RetroU/.cores/bluemsx/system/bluemsx/" + name[len(prefix):], data)
        for dependency in dependency_manifest:
            name = dependency["file"]
            put(package, "RetroU/native/build/release-dependencies/" + name, (dependency_dir / name).read_bytes())
        put(package, "RetroU/native/build/release-dependencies/manifest.json", (dependency_dir / "manifest.json").read_bytes())
        put(package, "RetroU/build-manifest.json", manifest_data)
    checksums = []
    for path in (binary_zip, source_zip):
        with zipfile.ZipFile(path) as archive:
            if archive.testzip():
                raise SystemExit(f"ZIP checksum validation failed: {path}")
        checksums.append(f"{digest(path.read_bytes())}  {path.name}\n")
        print(f"{path.name}: {path.stat().st_size} bytes")
    # Actualizador archivo por archivo: cada WUHB/RPX se publica tambien como
    # asset individual del release, con el mismo nombre que en wiiu/apps.
    asset_files = []
    for system, app in APPS.items():
        for extension in ("wuhb", "rpx"):
            data = (ROOT / f"dist/wiiu/apps/{app}/{app}.{extension}").read_bytes()
            target = output / f"{app}.{extension}"
            target.write_bytes(data)
            asset_files.append(target)
            checksums.append(f"{digest(data)}  {target.name}\n")
            print(f"{target.name}: {len(data)} bytes")
    (output / "SHA256SUMS.txt").write_text("".join(checksums), encoding="utf-8")
    (output / "build-manifest.json").write_bytes(manifest_data)
    print(f"Source commit: {revision}")


if __name__ == "__main__":
    main()
