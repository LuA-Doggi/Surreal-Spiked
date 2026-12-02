#!/usr/bin/env python3

import argparse
import os
import re
import shutil
import struct
from pathlib import Path


PACKAGE_FOLDERS = {
    ".u": "System",
    ".utx": "Textures",
    ".uax": "Sounds",
    ".umx": "Music",
}
UI_PACKAGE_ROOTS = {"UTMenu", "RelicsBindings"}
PACKAGE_NAME_REFERENCES = re.compile(rb"([A-Za-z0-9_]{2,})\.([A-Za-z0-9_]{2,})")


def link_or_copy(source, destination):
    destination.parent.mkdir(parents=True, exist_ok=True)
    try:
        os.link(source, destination)
    except OSError:
        shutil.copy2(source, destination)


def read_index(data, offset):
    if offset >= len(data):
        raise ValueError("package index extends past end of file")

    value = data[offset]
    offset += 1
    negative = value & 0x80
    more = value & 0x40
    result = value & 0x3F
    shift = 6

    while more:
        if offset >= len(data) or shift >= 32:
            raise ValueError("invalid compressed package index")
        value = data[offset]
        offset += 1
        result |= (value & 0x7F) << shift
        shift += 7
        more = value & 0x80

    return (-result if negative else result), offset


def read_package_import_roots(path):
    data = path.read_bytes()
    if len(data) < 36 or struct.unpack_from("<I", data)[0] != 0x9E2A83C1:
        raise ValueError(f"{path} is not an Unreal package")

    version = struct.unpack_from("<H", data, 4)[0]
    if not 60 <= version < 100:
        raise ValueError(f"unsupported Unreal package version {version}: {path}")

    name_count, name_offset, import_count, import_offset = (
        struct.unpack_from("<I", data, offset)[0]
        for offset in (12, 16, 28, 32)
    )
    names = []
    offset = name_offset
    for _ in range(name_count):
        if version >= 64:
            length, offset = read_index(data, offset)
            if length <= 0 or offset + length + 4 > len(data):
                raise ValueError(f"invalid package name table: {path}")
            names.append(data[offset : offset + length - 1].decode("latin1"))
            offset += length + 4
        else:
            end = data.index(0, offset)
            names.append(data[offset:end].decode("latin1"))
            offset = end + 5

    roots = set()
    offset = import_offset
    for _ in range(import_count):
        _, offset = read_index(data, offset)
        _, offset = read_index(data, offset)
        if offset + 4 > len(data):
            raise ValueError(f"invalid package import table: {path}")
        parent = struct.unpack_from("<i", data, offset)[0]
        offset += 4
        object_name, offset = read_index(data, offset)
        if not 0 <= object_name < len(names):
            raise ValueError(f"invalid imported object name: {path}")
        if parent == 0:
            roots.add(names[object_name])

    return roots


def main():
    parser = argparse.ArgumentParser(
        description="Stage only the packages needed to test one UT map in SurrealEngine"
    )
    parser.add_argument(
        "--source",
        type=Path,
        default=Path(__file__).resolve().parent / "UnrealTournament",
        help="Extracted UnrealTournament directory",
    )
    parser.add_argument(
        "--map",
        default="DM-Tempest",
        help="Startup map name (default: DM-Tempest)",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=Path(__file__).resolve().parent / "UnrealTournament-test",
        help="Staged output directory",
    )
    parser.add_argument(
        "--replace",
        action="store_true",
        help="Replace the output directory if it already exists",
    )
    args = parser.parse_args()

    source = args.source.resolve()
    output = args.output.resolve()
    if source == output or source in output.parents or output in source.parents:
        parser.error("source and output must be separate, non-nested directories")
    if not (source / "System" / "Default.ini").is_file():
        parser.error(f"{source} is not an extracted Unreal Tournament install")
    if output.exists():
        if not args.replace:
            parser.error(f"{output} already exists; pass --replace to regenerate it")
        if not output.is_dir() or output.is_symlink():
            parser.error(f"refusing to replace non-directory output: {output}")

    if Path(args.map).name != args.map or args.map in {".", ".."}:
        parser.error("--map must be a map name, not a path")

    selected_map = source / "Maps" / f"{args.map}.unr"
    if not selected_map.is_file():
        parser.error(f"startup map not found: {selected_map}")

    package_files = {}
    for extension, folder in PACKAGE_FOLDERS.items():
        for path in (source / folder).iterdir():
            if path.is_file() and path.suffix.lower() == extension:
                package_files.setdefault(path.stem.casefold(), []).append(path)

    selected_files = {selected_map}
    pending = set(read_package_import_roots(selected_map))
    pending.update(UI_PACKAGE_ROOTS)
    while pending:
        package_name = pending.pop()
        matches = package_files.get(package_name.casefold(), [])
        if not matches:
            raise ValueError(
                f"package {package_name!r}, imported by {args.map}, "
                "was not found in the install"
            )
        for package in matches:
            if package in selected_files:
                continue
            selected_files.add(package)
            if package.suffix.lower() == ".u":
                pending.update(read_package_import_roots(package))
                package_data = package.read_bytes()
                for match in PACKAGE_NAME_REFERENCES.finditer(package_data):
                    dynamic_package = match.group(1).decode("ascii")
                    if dynamic_package.casefold() in package_files:
                        pending.add(dynamic_package)

    selected_files.update(
        path
        for path in (source / "System").iterdir()
        if path.is_file() and path.suffix.lower() in {".ini", ".int"}
    )
    selected_files.update(
        path
        for path in (source / "Textures").iterdir()
        if path.is_file() and path.suffix.lower() == ".utx" and "skin" in path.stem.casefold()
    )

    if output.exists():
        shutil.rmtree(output)
    output.mkdir(parents=True)
    total_bytes = 0
    for path in sorted(selected_files):
        relative = path.relative_to(source)
        link_or_copy(path, output / relative)
        total_bytes += path.stat().st_size

    print(
        f"Staged {len(selected_files)} files ({total_bytes / 1024 / 1024:.1f} MiB) "
        f"from the {args.map} package dependency closure in {output}"
    )


if __name__ == "__main__":
    main()
