"""Walk key/value GON, keeping duplicates, array positions and source spans."""

from dataclasses import dataclass
import re

TOKEN = re.compile(
    r'\s+|//[^\r\n]*|\#[ \t][^\r\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|[{}\[\],]|(?:(?!//|/\*)[^\s{}\[\],"])+',
    re.S,
)
NUMBER = re.compile(r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?")


@dataclass
class Field:
    path: tuple
    value: str
    start: int
    end: int
    line: int
    unique: bool = True


def parse(text):
    def tokens():
        line = 1
        pos = 0
        for m in TOKEN.finditer(text):
            word = m.group()
            if pos != m.start() or (
                text.startswith("/*", pos) and not word.endswith("*/")
            ):
                raise ValueError(f"bad token on line {line}")
            pos = m.end()
            if (
                not word.isspace()
                and not word.startswith(("//", "/*", "# ", "#\t"))
                and word != ","
            ):
                yield (word, m.start(), pos, line)
            line += word.count("\n")
        if pos != len(text):
            raise ValueError(f"bad token on line {line}")
        yield None, pos, pos, line

    stream = tokens()
    fields = []
    duplicates = set()

    def walk(path, end):
        keys = set()
        index = 0
        while True:
            word, start, stop, line = next(stream)
            if word == end:
                return
            if word in (None, "}", "]"):
                raise ValueError(f"unexpected {word!r} line {line} in {path}")
            if end == "]":
                child = path + (index,)
                index += 1
            else:
                if word in ("{", "["):
                    raise ValueError(f"missing key line {line} in {path}")
                child = path + (word,)
                if word in keys:
                    duplicates.add(child)
                keys.add(word)
                word, start, stop, line = next(stream)
                if word in (None, "}", "]"):
                    raise ValueError(f"missing value line {line} in {child}")
            if word in ("{", "["):
                walk(child, "}" if word == "{" else "]")
            else:
                fields.append(Field(child, word, start, stop, line))

    walk((), None)
    if duplicates:
        for field in fields:
            field.unique = not any(
                field.path[:i] in duplicates for i in range(1, len(field.path) + 1)
            )
    return fields
