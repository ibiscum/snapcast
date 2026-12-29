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
import re


SEMVER_REGEX = re.compile(
    r"^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)"
    r"(?:-((?:0|[1-9]\d*|[0-9A-Za-z-][0-9A-Za-z-]*)(?:\.(?:0|[1-9]\d*|[0-9A-Za-z-][0-9A-Za-z-]*))*))?"
    r"(?:\+([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?$"
)


def parse_semantic_version(value: str):
    match = SEMVER_REGEX.match(value.strip())
    if not match:
        return None
    return {
        "major": int(match.group(1)),
        "minor": int(match.group(2)),
        "patch": int(match.group(3)),
        "prerelease": match.group(4) or "",
        "build": match.group(5) or "",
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
