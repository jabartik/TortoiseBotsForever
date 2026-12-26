#!/usr/bin/env python3
"""Compare an installed config with shipped templates without changing any files."""
import argparse
from decimal import Decimal, InvalidOperation
from html import escape
from pathlib import Path
import re
import sys
from typing import NamedTuple, Optional


COMMENTED_KEY = re.compile(r"[A-Za-z0-9_.-]+\.[A-Za-z0-9_.-]+")
PRIVATE_KEY = re.compile(r"account|login|password|database|host|token", re.IGNORECASE)
HIDDEN_KEY = re.compile(r"pass|secret|info", re.IGNORECASE)
PUBLIC_NUMERIC_KEYS = {
    "aiplayerbot.hireminaccountsecurity",
    "tortoisebots.pool.loginsperminute",
    "tortoisebots.loginsperpass",
}
SHORT_INTEGER = re.compile(r"[0-9]{1,6}")
PRIVATE_VALUE = "(value not shown)"


class Setting(NamedTuple):
    name: str
    value: Optional[str]
    line: int


def parse_config(text, legacy):
    settings = {}
    duplicates = set()
    for number, line in enumerate(text.splitlines(), 1):
        line = line.partition("\0")[0].strip()
        if not line or line.startswith("["):
            continue
        commented = line.startswith(("#", ";"))
        if commented:
            line = line[1:].lstrip()
        elif not legacy:
            line = line.partition("#")[0]
        name, equals, value = line.partition("=")
        name = name.strip()
        if not equals or not name or (commented and not COMMENTED_KEY.fullmatch(name)):
            continue
        key = name.lower() if legacy else name
        if commented:
            settings.setdefault(key, Setting(name, None, number))
            continue
        value = value.strip()
        if legacy:
            # TbIniConfig keeps inline comment characters and strips only enclosing double quotes.
            if value.startswith('"') and value.endswith('"'):
                value = value[1:-1]
        else:
            value = value.replace('"', "")
        if key in settings and settings[key].value is not None:
            duplicates.add(key)
        settings[key] = Setting(name, value, number)
    return settings, duplicates


def same_value(left, right):
    if left == right:
        return True
    if left is None or right is None:
        return False
    try:
        return Decimal(left) == Decimal(right)
    except InvalidOperation:
        return False


def show_value(name, value):
    if PRIVATE_KEY.search(name):
        return PRIVATE_VALUE
    if value is None:
        return "no line"
    if HIDDEN_KEY.search(name):
        return "(hidden)"
    return value if value else '""'


def show_setting(name, value, detail=""):
    if PRIVATE_KEY.search(name):
        return f"{name}{detail} {PRIVATE_VALUE}"
    return f"{name}{detail} = {show_value(name, value)}"


def show_comparison(name, before, after):
    if not PRIVATE_KEY.search(name):
        return show_value(name, before), show_value(name, after)
    if before is None or after is None:
        return None, PRIVATE_VALUE
    if name.lower() in PUBLIC_NUMERIC_KEYS and SHORT_INTEGER.fullmatch(before) and SHORT_INTEGER.fullmatch(after):
        return before, after
    return None, "changed"


def print_list(heading, rows):
    print(heading)
    for row in rows or ["None."]:
        print(f"  {row}")


def print_owner_report(mine, new, old, duplicates):
    mine = {key: setting for key, setting in mine.items() if setting.value is not None}
    old_defaults, changed, missing, removed, repeated = [], [], [], [], []
    for key, (name, value, line) in sorted(mine.items()):
        if key in duplicates:
            repeated.append(show_setting(name, value, f" uses line {line}"))
        if key not in new:
            removed.append(show_setting(name, value))
        elif not same_value(value, new[key].value):
            before, after = show_comparison(name, value, new[key].value)
            row = f"{name} = {after}" if before is None else f"{name} = {before} (new default: {after})"
            if old is not None and key in old and same_value(value, old[key].value):
                old_defaults.append(row)
            else:
                changed.append(row)

    for key, (name, value, _) in sorted(new.items()):
        previous = old.get(key) if old is not None else None
        if key not in mine and not same_value(value, previous.value if previous is not None else None):
            missing.append(show_setting(name, value))

    if old is not None:
        print_list("old default, probably never chosen by you", old_defaults)
    print_list("Your other values that differ from the new template" if old is not None
               else "Your values that differ from the new template", changed)
    print_list("Missing settings with new defaults" if old is not None else "Settings missing from your file", missing)
    print_list("Settings absent from the new template", removed)
    print_list("Repeated settings (last line used)", repeated)


def print_markdown(old, new):
    print("| Key | Old | New |")
    print("| --- | --- | --- |")
    for key in sorted(old.keys() | new.keys()):
        name = (new.get(key) or old[key]).name
        before = old[key].value if key in old else None
        after = new[key].value if key in new else None
        if not same_value(before, after):
            before_cell, after_cell = show_comparison(name, before, after)
            cells = (name, before_cell or "", after_cell)
            escaped = [escape(cell, quote=False).replace("|", "&#124;") for cell in cells]
            print("| " + " | ".join(escaped) + " |")


def read_config(path):
    return path.read_text(encoding="utf-8-sig", errors="replace")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--mine", type=Path, metavar="FILE", help="your installed config")
    mode.add_argument("--markdown", action="store_true", help="print a table of changed defaults")
    parser.add_argument("--new", required=True, type=Path, metavar="FILE.dist")
    parser.add_argument("--old", type=Path, metavar="FILE.dist", help="previous template, required for --markdown")
    args = parser.parse_args(argv)
    if args.markdown and args.old is None:
        parser.error("--markdown requires --old")

    try:
        new_text = read_config(args.new)
        old_text = read_config(args.old) if args.old is not None else None
        mine_text = read_config(args.mine) if args.mine is not None else None
    except OSError as error:
        print(f"Cannot read {error.filename}: {error.strerror}", file=sys.stderr)
        return 2

    legacy = any(line.lstrip().lower().startswith("[aiplayerbotconf]") for line in new_text.splitlines())
    new, _ = parse_config(new_text, legacy)
    old = parse_config(old_text, legacy)[0] if old_text is not None else None
    mine, duplicates = parse_config(mine_text, legacy) if mine_text is not None else (None, None)
    mine_has_settings = mine is not None and any(setting.value is not None for setting in mine.values())
    for path, has_settings in ((args.new, bool(new)), (args.old, bool(old)), (args.mine, mine_has_settings)):
        if path is not None and not has_settings:
            print(f"no settings found in {path}. The file must be plain text (UTF-8).", file=sys.stderr)
            return 2
    if args.markdown:
        print_markdown(old, new)
    else:
        print_owner_report(mine, new, old, duplicates)
    return 0


if __name__ == "__main__":
    sys.exit(main())
