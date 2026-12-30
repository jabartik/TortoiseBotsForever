#!/usr/bin/env python3
"""Check the kinds printed by .tb run events against docs/server/run-events.md.

The check compares kind names only. Review the documented meaning when behavior changes.
When adding a writer, register it in WRITERS or event_arguments and include its source in read_sources.

Ring writers: AddEvent, Note, NoteWithUnit, NoteStepEvent and NoteTaskEvent.
NoteRunBotMoved forwards movement notices through BotRunNoteMoved to NoteTaskEvent.
The policy queues Run::EventNote records in runEvents, directly or through
DeferredOpenEvent, PatrolGateEvent and PushBodyLapEvent. TakeRunEvents feeds Note.

Indirect names: the forwarding expressions below lead to those writers. In
TbRunTasks.cpp, CancelMatching's event uses VerbName in TbRunTasksPure.h for queued
task verbs. In TbRunOrders.cpp, NoteRescueMove uses the RunMoveEvent kinds chosen
by NoteRunMove in DungeonRunPolicy.h.
"""
from bisect import bisect_left
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[2]
PAGE_PATH = "docs/server/run-events.md"
PAGE = ROOT / PAGE_PATH
HOST = "forever/src/host"
RUN = f"{HOST}/run"
POLICY = "runtime/DungeonRunPolicy.h"
TASK_VERBS = f"{RUN}/TbRunTasksPure.h"

# Zero-based position of the kind argument.
WRITERS = dict.fromkeys(("AddEvent", "Note", "NoteWithUnit", "NoteStepEvent", "NoteTaskEvent"), 2)
WRITERS.update(dict.fromkeys(("NoteRunBotMoved", "BotRunNoteMoved", "DeferredOpenEvent", "PatrolGateEvent",
                             "PushBodyLapEvent"), 1))
FORWARDED = {
    (f"{RUN}/TbRun.cpp", "AddEvent", "kind"),
    (f"{RUN}/TbRun.cpp", "NoteWithUnit", "kind"),
    (f"{RUN}/TbRun.cpp", "NoteTaskEvent", "kind"),
    (f"{RUN}/TbRun.cpp", "Note", "event.name.c_str()"),
    (f"{RUN}/TbRunOrders.cpp", "NoteTaskEvent", "move.kind"),
    (f"{HOST}/TbHostOwnership.cpp", "BotRunNoteMoved", "kind"),
    (POLICY, "EventNote", "name"),
}

KIND = r"[a-z][a-z0-9-]*"
ROW = re.compile(rf"^\s*\|\s*`({KIND})`\s*\|")
CONSTANT = re.compile(rf'\b(?:constexpr char|char const|const char) (?:\* (?:const )?)?(\w+) (?:\[ \] )?= "({KIND})" ;')
TOKEN = re.compile(
    r'//[^\n]*|/\*.*?\*/|R"(?P<raw>[^\s()\\]{0,16})\(.*?\)(?P=raw)"|'
    r'''"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|[0-9][a-zA-Z0-9_']*|[a-zA-Z_]\w*|::|->|[^\s]''', re.S,
)
OPEN = {"(": ")", "{": "}", "[": "]"}


def read_sources(root):
    paths = [root / POLICY, root / HOST / "TbHostOwnership.cpp",
             root / "ai/playerbot/PlayerbotAI.cpp", root / "ai/playerbot/strategy/actions/MovementActions.cpp"]
    for directory in (RUN, f"{HOST}/cmd"):
        paths.extend(path for path in (root / directory).rglob("*") if path.suffix in {".cpp", ".h", ".hpp"})
    return {path.relative_to(root).as_posix(): path.read_text(encoding="utf-8") for path in sorted(paths)}


def tokenize(source):
    return [match for match in TOKEN.finditer(source) if not match[0].startswith(("//", "/*"))]


def end_of_expression(words, start, ends):
    nesting = []
    ternaries = 0
    for index in range(start, len(words)):
        word = words[index]
        if not nesting and word in ends:
            if word != ":" or not ternaries:
                return index
            ternaries -= 1
        if not nesting and word == "?":
            ternaries += 1
        if word in OPEN:
            nesting.append(OPEN[word])
        elif nesting and word == nesting[-1]:
            nesting.pop()
    return len(words)


def branches(words, start, end):
    if words[start:start + 1] == ["("] and end_of_expression(words, start + 1, {")"}) == end - 1:
        yield from branches(words, start + 1, end - 1)
        return
    question = end_of_expression(words, start, {"?", ";", ",", ")", "}"})
    if question < end and words[question] == "?":
        colon = end_of_expression(words, question + 1, {":"})
        yield from branches(words, question + 1, colon)
        yield from branches(words, colon + 1, end)
        return
    yield start, "".join(words[start:end])


def event_arguments(words):
    """Yield the start and end of each kind expression and its writer."""
    notes = {}
    move = False
    skip_until = 0
    for index, word in enumerate(words):
        if index < skip_until:
            continue
        following = words[index + 1:index + 4]
        previous = words[index - 1] if index else ""
        if word == "SelfTestRecords" and previous == "void" and following[:1] == ["("]:
            # Grammar samples use a separate record and can survive removal of the real writer.
            body = end_of_expression(words, index + 1, {"{", ";"})
            if words[body:body + 1] == ["{"]:
                skip_until = end_of_expression(words, body + 1, {"}"}) + 1
            continue
        if word == "Note" and (previous == "bool" or words[index - 2:index] == ["NoPathBack", "::"]):
            continue
        if word in WRITERS and following[:1] == ["("] and previous not in {".", "->", "void", "uint32"}:
            start = index + 2
            for _ in range(WRITERS[word]):
                end = end_of_expression(words, start, {",", ")"})
                if words[end:end + 1] != [","]:
                    break
                start = end + 1
            else:
                yield start, end_of_expression(words, start, {",", ")"}), word
        elif word == "EventNote" and following[1:2] == [";"]:
            notes[following[0]] = []
        elif word in notes and following == [".", "name", "="]:
            notes[word].append((index + 4, end_of_expression(words, index + 4, {";"}), "EventNote"))
        elif word == "runEvents" and following in ([".", "push_back", "("], [".", "emplace_back", "("]):
            start = index + 4
            if words[start:start + 4] == ["Run", "::", "EventNote", "{"]:
                start += 4
                yield start, end_of_expression(words, start, {",", "}"}), "EventNote"
                continue
            if words[start:start + 1] == ["{"]:  # the same record written as a bare brace list
                yield start + 1, end_of_expression(words, start + 1, {",", "}"}), "EventNote"
                continue
            if words[start:start + 4] == ["std", "::", "move", "("]:
                start += 4
            yield from notes.pop(words[start], ())
        elif word == "RunMoveEvent" and following[:2] == ["out", ";"]:
            move = True
        elif move and word == "out" and following == [".", "kind", "="]:
            yield index + 4, end_of_expression(words, index + 4, {";"}), "NoteRunMove"
        elif move and word == "return" and following[:2] == ["out", ";"]:
            move = False


def task_kinds(source):
    # LootMethod runs synchronously, so there is no queued task of that verb to cancel.
    words = " ".join(match[0] for match in tokenize(source))
    verbs = r"Open|Loot|Use|Gossip|Buy|Quest"
    return re.findall(rf'case Verb :: (?:{verbs}) : return "({KIND})" ;', words)


def check(sources, page):
    written = {}
    errors = []
    for path, source in sorted(sources.items()):
        tokens = tokenize(source)
        words = [match[0] for match in tokens]
        newlines = [match.start() for match in re.finditer("\n", source)]
        constants = dict(CONSTANT.findall(" ".join(words)))
        for start, end, writer in event_arguments(words):
            for index, value in branches(words, start, end):
                location = f"{path}:{bisect_left(newlines, tokens[index].start()) + 1}"
                if re.fullmatch(rf'"{KIND}"', value):
                    names = [value[1:-1]]
                elif value in constants:
                    names = [constants[value]]
                elif (path, writer, value) in FORWARDED:
                    continue
                elif path == f"{RUN}/TbRunTasks.cpp" and writer == "NoteTaskEvent" and value == "VerbName(task.verb)":
                    names = task_kinds(sources.get(TASK_VERBS, ""))
                    if not names:
                        errors.append(f"{location}: no queued task event kinds found in {TASK_VERBS}")
                else:
                    errors.append(f"{location}: cannot read run event kind from {value}")
                    continue
                for name in names:
                    written.setdefault(name, location)

    documented = {}
    for line, text in enumerate(page.splitlines(), 1):
        match = ROW.match(text)
        if match:
            documented[match[1]] = line
    errors.extend(f"{written[kind]}: undocumented run event `{kind}`" for kind in written if kind not in documented)
    errors.extend(f"{PAGE_PATH}:{line}: no writer for `{kind}`" for kind, line in documented.items() if kind not in written)
    return errors


def main():
    errors = check(read_sources(ROOT), PAGE.read_text(encoding="utf-8"))
    for error in errors:
        print(error)
    if not errors:
        print("Run event kinds match the reference.")
    return bool(errors)


if __name__ == "__main__":
    raise SystemExit(main())
