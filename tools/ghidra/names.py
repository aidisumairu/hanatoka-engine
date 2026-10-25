"""Hanatoka's names for Ghidra: the address rows of a docs/re/<title>.md file as a tab-separated list (address, name,
description) for HanatokaNames.java.

    python names.py docs/re/airstrike-3d-ii.md > airstrike-3d-ii.names
    python names.py docs/re/airstrike-3d.md October > airstrike-3d-october.names

A build name as the second argument skips the rows tagged with another build (`0x42a160 (January)`).

A row's first cell holds one or more addresses (`0x40b940 / 0x40b990`), its second as many names in backticks; rows
without both are skipped (headers, tables of other kinds).
"""
import re
import sys


def rows(path, build=None):
    for line in open(path, encoding="utf-8"):
        if not line.startswith("| 0x"):
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if len(cells) < 2:
            continue
        tag = re.search(r"\((\w+)\)", cells[0])
        if build and tag and tag.group(1) != build:
            continue
        addresses = re.findall(r"0x[0-9a-fA-F]+", cells[0])
        names = [re.sub(r"\W", "_", name) for name in re.findall(r"`([^`]+)`", cells[1])]
        description = re.sub(r"[`*]", "", cells[2]) if len(cells) > 2 else ""
        if not names:
            continue
        if len(names) != len(addresses):
            names = names[:1] * len(addresses) if len(names) == 1 else names[:len(addresses)]
        for address, name in zip(addresses, names):
            yield address, name, description


sys.stdout.reconfigure(encoding="utf-8")
for address, name, description in rows(*sys.argv[1:3]):
    print("%s\t%s\t%s" % (address, name, description))
