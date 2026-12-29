#!/usr/bin/env python3
# -*- coding: utf-8 -*-
#
# This file is part of snapcast
# Copyright (C) 2022-2024  Johannes Pohl
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.

import sys
from typing import Optional


def _is_alnum_hyphen_identifier(identifier: str) -> bool:
    if not identifier:
        return False
    return all(char.isalnum() or char == "-" for char in identifier)


def _is_numeric_identifier(identifier: str) -> bool:
    if not identifier.isdigit():
        return False
    return identifier == "0" or not identifier.startswith("0")


def _is_valid_prerelease_identifier(identifier: str) -> bool:
    if not _is_alnum_hyphen_identifier(identifier):
        return False
    if identifier.isdigit():
        return _is_numeric_identifier(identifier)
    return True


def parse_semantic_version(value: str) -> Optional[dict]:
    text = value.strip()
    if not text:
        return None

    version_parts = text.split("+")
    if len(version_parts) > 2:
        return None
    core_and_prerelease = version_parts[0]
    build = version_parts[1] if len(version_parts) == 2 else ""

    if build:
        build_identifiers = build.split(".")
        if any(not _is_alnum_hyphen_identifier(identifier) for identifier in build_identifiers):
            return None

    core_parts = core_and_prerelease.split("-", 1)
    core = core_parts[0]
    prerelease = core_parts[1] if len(core_parts) == 2 else ""

    core_identifiers = core.split(".")
    if len(core_identifiers) != 3:
        return None
    if any(not _is_numeric_identifier(identifier) for identifier in core_identifiers):
        return None

    if prerelease:
        prerelease_identifiers = prerelease.split(".")
        if any(not _is_valid_prerelease_identifier(identifier) for identifier in prerelease_identifiers):
            return None
    elif len(core_parts) == 2:
        return None

    return {
        "major": int(core_identifiers[0]),
        "minor": int(core_identifiers[1]),
        "patch": int(core_identifiers[2]),
        "prerelease": prerelease,
        "build": build,
    }


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(f"Usage: changelog_current_version.py <changelog.md file>")
        sys.exit(1)

    data = ""
    start_found = False
    current_version = None
    with open(sys.argv[1], 'r') as file:
        for line in file:
            if line.startswith("_"):
                break
            if not start_found:
                if line.startswith("## Version "):
                    start_found = True
                    current_version = line[len("## Version "):].strip()
                if not start_found:
                    continue
            if line.startswith("##"):
                line = line[1:]
            data += line

    if not start_found or current_version is None:
        print("Error: no version section found in changelog")
        sys.exit(2)

    if parse_semantic_version(current_version) is None:
        print(f"Error: '{current_version}' is not a valid semantic version")
        sys.exit(2)

    print(data)
