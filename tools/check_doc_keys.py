#!/usr/bin/env python3
"""Check player and server settings docs against the shipped config templates."""

import argparse
from dataclasses import dataclass
from decimal import Decimal, InvalidOperation
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
MODULE_CONF = Path('forever/conf/tortoisebots.conf.dist')
ENGINE_CONF = Path('forever/conf/aiplayerbot.conf.dist')
EXCEPTIONS = Path('forever/data/doc-keys-without-effect.tsv')
GENERATED = Path('docs/server/config-keys.md')
INSTALL = Path('docs/server/install.md')
CONFIGURATION = Path('docs/server/configuration.md')
NAMESPACE = r'(?:AiPlayerbot|TortoiseBots)'
SUFFIX = r'(?:\.[A-Za-z0-9_]+)+'
KEY = re.compile(NAMESPACE + SUFFIX)
NAME = rf'[A-Za-z_][A-Za-z0-9_]*(?:{SUFFIX})?'
REFERENCE = re.compile(rf'(?<![\w.])({NAME})(\.?\*)?')
# Template descriptions indent their text farther than commented assignments.
ASSIGNMENT = re.compile(rf'^\s*(?:([#;])\s{{0,4}})?({NAME})\s*=\s*(.*)$')
FENCE = re.compile(r'^\s*(`{3,}|~{3,})(.*)$')
LINK = re.compile(r'\[([^\[\]]+)\]\([^)]*\)')
TABLE_RULE = re.compile(r'\s*\|?\s*:?-+:?\s*(?:\|\s*:?-+:?\s*)+\|?\s*')
UNSET = re.compile(r'\(?unset\)?(?: \(.*\))?', re.IGNORECASE)
VERSION = re.compile(r'\d+\.\d+(?:\.\d+)?')


@dataclass(frozen=True)
class Setting:
    path: Path
    line: int
    value: str
    commented: bool


def read_settings(root):
    settings = {}
    module_keys = set()
    for path in (MODULE_CONF, ENGINE_CONF):
        for number, line in enumerate((root / path).read_text(encoding='utf-8').splitlines(), 1):
            match = ASSIGNMENT.fullmatch(line)
            if match:
                comment, key, value = match.groups()
                if path == MODULE_CONF:
                    module_keys.add(key)
                    value = value.partition('#')[0]
                if key not in settings or not comment:
                    settings[key] = Setting(path, number, value.strip(), bool(comment))
    return settings, module_keys


def has_shipped_prefix(key, prefixes):
    namespace, dot, _ = key.partition('.')
    return bool(dot and namespace in prefixes and re.fullmatch(NAME, key))


def read_exceptions(root, settings, prefixes, faults):
    exceptions = set()
    for number, line in enumerate((root / EXCEPTIONS).read_text(encoding='utf-8').splitlines(), 1):
        if not line.strip() or line.startswith('#'):
            continue
        key, _, reason = line.partition('\t')
        if not (KEY.fullmatch(key) or has_shipped_prefix(key, prefixes)) or not reason.strip():
            faults.append((EXCEPTIONS, number, 'Each entry needs a full key and a reason.'))
        elif key in settings:
            faults.append((EXCEPTIONS, number, f'{key} ships again.'))
        else:
            exceptions.add(key)
    return exceptions


def cells(line):
    return [cell.replace(r'\|', '|').strip() for cell in re.split(r'(?<!\\)\|', line.strip().strip('|'))]


def row_keys(label, prefix, settings, prefixes, exceptions):
    keys = []
    unknown = []
    parts = re.split(r'\s*/\s*', LINK.sub(r'\1', label))
    for raw_part in parts:
        part = raw_part.replace('`', '')
        if (part in settings or KEY.fullmatch(part)
                or (raw_part == f'`{part}`' and has_shipped_prefix(part, prefixes))):
            keys.append(part)
        elif re.fullmatch(r'\.?[A-Za-z0-9_]+(?:\.[A-Za-z0-9_]+)*', part):
            if keys and part.isdecimal():
                keys.append(re.sub(r'\d+$', part, keys[0]))
            else:
                namespace = keys[0].rpartition('.')[0] if keys else ''
                candidate = (namespace + '.' if namespace else prefix) + part.lstrip('.')
                if candidate in settings or candidate in exceptions or (prefix and len(parts) == 1):
                    keys.append(candidate)
                elif re.search(r'[.A-Z]', part):
                    unknown.append(part)
    return keys, unknown if keys and len(parts) > 1 else []


def unquote(value):
    if len(value) > 1 and value[0] == value[-1] == '"':
        return value[1:-1]
    return value


def same_value(value, shipped):
    value, shipped = unquote(value), unquote(shipped)
    if value == shipped:
        return True
    try:
        return Decimal(value) == Decimal(shipped)
    except InvalidOperation:
        return False


def references_in(line, settings):
    keys = set()
    for match in REFERENCE.finditer(line):
        key, wildcard = match.groups()
        # A closing Markdown emphasis marker after a bare name can look like a wildcard.
        if wildcard and not (wildcard == '*' and line[match.start() - 1:match.start()] == '*'):
            continue
        if key in settings or KEY.fullmatch(key):
            keys.add(key)
    return keys


def check_rows(path, number, keys, default, historical, settings, rows, faults):
    defaults = re.split(r'\s*/\s*', default) if len(keys) > 1 else [default]
    if len(defaults) == 1:
        defaults *= len(keys)
    elif len(defaults) != len(keys):
        faults.append((path, number, 'Give a default for each setting in this row.'))

    for key in keys:
        if key in rows:
            faults.append((path, number, f'{key} already has a table row on line {rows[key]}.'))
        else:
            rows[key] = number
    for key, cell in zip(keys, defaults):
        if not cell or key not in settings:
            continue
        shipped = settings[key]
        value = cell.strip('*').replace('`', '').strip()
        if historical and shipped.commented:
            continue
        if shipped.commented and not shipped.value and UNSET.fullmatch(value):
            continue
        if value.lower() in ('empty', '(empty)'):
            value = '""'
        if (shipped.commented and not shipped.value) or not same_value(value, shipped.value):
            expected = 'unset' if shipped.commented and not shipped.value else repr(unquote(shipped.value))
            faults.append((path, number, f'{key} has default {unquote(value)!r} but ships as {expected}.'))


def check_page(path, lines, settings, prefixes, exceptions, described, faults, skipped):
    rows = {}
    headers = []
    fence = ''
    front_matter = False
    declared_prefix = ''
    section_keys = set()
    server_page = path.parts[:2] == ('docs', 'server')
    for number, line in enumerate(lines, 1):
        stripped = line.strip()
        if number == 1 and stripped == '---':
            front_matter = True
        elif front_matter and stripped == '---':
            front_matter = False

        fence_match = FENCE.match(line)
        if fence_match:
            marker, info = fence_match.groups()
            if not fence:
                fence = marker
            elif marker.startswith(fence) and not info.strip():
                fence = ''

        content = cells(line)
        is_row = not fence and not front_matter and len(content) > 1
        next_line = lines[number] if number < len(lines) else ''
        if is_row and TABLE_RULE.fullmatch(next_line):
            headers = content
            content = []
        elif not is_row:
            headers = []

        declaration = re.match(rf'Every key is `({NAMESPACE}\.)\*`', stripped)
        if declaration:
            declared_prefix = declaration[1]
        prefix = re.search(rf'`({NAMESPACE}(?:{SUFFIX})?\.)`', headers[0]) if headers else None
        keys, unknown = (row_keys(content[0], prefix[1] if prefix else declared_prefix, settings, prefixes, exceptions)
                         if headers and content else ([], []))
        for part in unknown:
            faults.append((path, number, f'unknown setting {part} in a grouped row'))
        history = path == INSTALL and len(headers) > 2 and headers[0] == 'Setting' and all(
            VERSION.fullmatch(cell) for cell in headers[1:3])
        default_column = next((i for i, cell in enumerate(headers) if cell.lower() in
                               ('default', 'shipped default', 'shipped value')), None)
        if history:
            default_column = 2
        default = content[default_column] if default_column is not None and default_column < len(content) else ''
        historical = history and default == 'no line'

        references = references_in(line, settings)
        for key in (references | set(keys)) - (set(keys) if historical else set()):
            if key not in settings and key not in prefixes and key not in exceptions:
                faults.append((path, number, f'{key} is missing from the shipped templates.'))

        if keys:
            if not default:
                skipped.append((path, number))
            check_rows(path, number, keys, default, historical, settings, rows, faults)
        if server_page and not fence_match and not fence and not front_matter:
            if not historical:
                described.update(keys)
            if stripped.startswith('#'):
                section_keys = references
            elif not headers and not ASSIGNMENT.fullmatch(stripped.strip('`')):
                prose = LINK.sub(r'\1', stripped)
                for key in references:
                    prose = prose.replace(key, '')
                if re.search(r'\b[A-Za-z]{2,}\b', prose):
                    described.update(references | section_keys)
                    section_keys = set()
    return set(rows)


def main(root=ROOT, *, list_rows=False):
    settings, module_keys = read_settings(root)
    faults = []
    skipped = []
    prefixes = {key[:dot.start()] for key in settings for dot in re.finditer(r'\.', key)}
    exceptions = read_exceptions(root, settings, prefixes, faults)
    described = set()
    configuration_rows = None
    for page in (root / 'docs').rglob('*.md'):
        path = page.relative_to(root)
        if path != GENERATED:
            rows = check_page(path, page.read_text(encoding='utf-8').splitlines(), settings, prefixes,
                              exceptions, described, faults, skipped)
            if path == CONFIGURATION:
                configuration_rows = rows
    if configuration_rows is not None:
        for key in module_keys - configuration_rows:
            if key.startswith('TortoiseBots.Run.'):
                setting = settings[key]
                faults.append((setting.path, setting.line, f'{key} needs a table row in {CONFIGURATION}.'))
    for key in module_keys - described:
        setting = settings[key]
        faults.append((setting.path, setting.line, f'{key} needs a description in docs/server.'))
    for path, number, message in sorted(faults):
        print(f'{path}:{number}: {message}')
    if list_rows:
        for path, number in sorted(skipped):
            print(f'{path}:{number}: no default to compare')
    print(f'{len(skipped)} setting rows had no default to compare')
    return int(bool(faults))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--list', action='store_true', help='list setting rows with no default to compare')
    raise SystemExit(main(list_rows=parser.parse_args().list))
