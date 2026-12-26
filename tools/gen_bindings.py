#!/usr/bin/env python3
"""Write src/eacp/*.flow from native/include/eacp_flow.h.

The header is the one description of the C ABI. Generating the Flow side from
it means an extern cannot disagree with the function it calls.

  tools/gen_bindings.py           write the modules
  tools/gen_bindings.py --check   exit 1 if they are out of date
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "native/include/eacp_flow.h"
OUT = ROOT / "src/eacp"

SCALARS = {
    "void": "void",
    "bool": "bool",
    "int32_t": "i32",
    "int64_t": "i64",
    "uint32_t": "u32",
    "float": "f32",
    "double": "f64",
    "const char*": "string",
    "void*": "ptr<void>",
    "const void*": "ptr<void>",
}

CALLBACK = re.compile(
    r"typedef struct (\w+) \{ (.+?) \(\*fn\)\(void\* env(?:, )?(.*?)\); void\* env; \} \1;"
)


class HeaderError(Exception):
    pass


class Module:
    def __init__(self, name):
        self.name = name
        self.items = []


class Parser:
    def __init__(self, text):
        self.lines = text.splitlines()
        self.at = 0
        self.docs = []
        self.modules = []
        self.callbacks = {}
        self.structs = {}

    def fail(self, message):
        raise HeaderError(f"{HEADER.name}:{self.at}: {message}")

    def type_of(self, c_type):
        c_type = c_type.strip()
        if c_type in SCALARS:
            return SCALARS[c_type]
        if c_type in self.callbacks:
            return self.callbacks[c_type]
        if c_type in self.structs:
            return c_type
        if c_type.endswith("*") and c_type[:-1] in self.structs:
            return f"ptr<{c_type[:-1]}>"
        self.fail(f"no Flow type for '{c_type}'")

    def field(self, text):
        found = re.fullmatch(r"(.+?[\s*])(\w+)", text.strip())
        if not found:
            self.fail(f"cannot read '{text}'")
        return found.group(2), self.type_of(found.group(1))

    def fields(self, text):
        text = text.strip()
        if text in ("", "void"):
            return []
        return [self.field(part) for part in text.split(",")]

    def add(self, item):
        if not self.modules:
            self.fail("declaration before the first @module")
        self.modules[-1].items.append((item, self.docs))
        self.docs = []

    def block(self):
        """The lines between the braces that open on the next line."""
        body = []
        self.at += 1
        while not self.lines[self.at].startswith("}"):
            body.append(self.lines[self.at].strip())
            self.at += 1
        self.at += 1
        return body

    def parse(self):
        while self.at < len(self.lines):
            line = self.lines[self.at]
            self.at += 1
            self.statement(line)
        return self.modules

    def statement(self, line):
        if line.startswith("// @module "):
            self.modules.append(Module(line.split()[2]))
            self.docs = []
        elif line.startswith("//"):
            self.docs.append(line[2:].strip())
        elif not line.strip():
            # A comment set apart by a blank line heads what follows it.
            if self.docs and self.modules:
                self.add(("note",))
            self.docs = []
        elif line.startswith("#"):
            return
        elif line == "enum":
            self.enum()
        elif line.startswith("typedef struct"):
            self.typedef(line)
        elif line.startswith("EACP_API"):
            self.function(line)
        elif line not in ('extern "C" {', "}"):
            self.fail(f"not in the dialect: '{line}'")

    def enum(self):
        values = []
        for entry in self.block():
            found = re.fullmatch(r"(EACP_\w+) = (\w+),?", entry)
            if not found:
                self.fail(f"cannot read enumerator '{entry}'")
            values.append((found.group(1), int(found.group(2), 0)))
        self.add(("enum", values))

    def typedef(self, line):
        callback = CALLBACK.fullmatch(line)
        if callback:
            name, result, params = callback.groups()
            types = ", ".join(kind for _, kind in self.fields(params))
            self.callbacks[name] = f"({types}) -> {self.type_of(result)}"
            self.docs = []
            return
        handle = re.fullmatch(r"typedef struct (\w+) \1;", line)
        if handle:
            name = handle.group(1)
            self.structs[name] = self.modules[-1].name
            self.add(("struct", name, [("opaque", "i32")]))
            return
        name = re.fullmatch(r"typedef struct (\w+)", line)
        if not name:
            self.fail(f"cannot read '{line}'")
        fields = [self.field(entry.rstrip(";")) for entry in self.block()]
        self.structs[name.group(1)] = self.modules[-1].name
        self.add(("struct", name.group(1), fields))

    def function(self, line):
        found = re.fullmatch(r"EACP_API (.+?[\s*])(eacp_\w+)\((.*)\);", line)
        if not found:
            self.fail(f"cannot read '{line}'")
        result, name, params = found.groups()
        self.add(("function", name, self.fields(params), self.type_of(result)))


def flow_name(c_name):
    return c_name[len("eacp_"):]


def signature(name, params, result):
    inside = ", ".join(f"{param}: {kind}" for param, kind in params)
    return f"function {name}({inside}) -> {result}"


def foreign_types(module, home):
    used = set()
    for item, _ in module.items:
        if item[0] == "function":
            kinds = [kind for _, kind in item[2]] + [item[3]]
        elif item[0] == "struct":
            kinds = [kind for _, kind in item[2]]
        else:
            continue
        for kind in kinds:
            used.update(re.findall(r"Eacp\w+", kind))
    return sorted(name for name in used if home[name] != module.name)


def render(module, home):
    out = [
        f"# @module eacp.{module.name}",
        "# Generated by tools/gen_bindings.py from native/include/eacp_flow.h.",
        "# Edit the header and run the generator again.",
        "",
    ]
    by_home = {}
    for name in foreign_types(module, home):
        by_home.setdefault(home[name], []).append(name)
    for source, names in sorted(by_home.items()):
        out += [f"import eacp.{source} {{ {', '.join(names)} }}", ""]

    functions = [item for item, _ in module.items if item[0] == "function"]
    if functions:
        out.append("extern {")
        out += [f"    {signature(*item[1:])}" for item in functions]
        out += ["}", ""]

    for item, docs in module.items:
        out += [f"# {doc}".rstrip() for doc in docs]
        if item[0] == "enum":
            out += [f"export const {name}: i32 = {value}" for name, value in item[1]]
        elif item[0] == "struct":
            out.append(f"export struct {item[1]} {{")
            out.append(",\n".join(f"    {name}: {kind}" for name, kind in item[2]))
            out.append("}")
        elif item[0] == "function":
            _, name, params, result = item
            call = f"{name}({', '.join(param for param, _ in params)})"
            out.append(f"export {signature(flow_name(name), params, result)} {{")
            out.append(f"    {call}" if result == "void" else f"    return {call}")
            out.append("}")
        out.append("")
    return "\n".join(out).rstrip("\n") + "\n"


def main():
    parser = Parser(HEADER.read_text())
    modules = parser.parse()
    stale = []
    for module in modules:
        path = OUT / f"{module.name}.flow"
        text = render(module, parser.structs)
        if path.exists() and path.read_text() == text:
            continue
        stale.append(path.name)
        if "--check" not in sys.argv:
            path.write_text(text)
    if "--check" in sys.argv and stale:
        print("out of date: " + ", ".join(stale))
        return 1
    count = sum(item[0] == "function" for m in modules for item, _ in m.items)
    print(f"{count} functions in {len(modules)} modules")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except HeaderError as error:
        sys.exit(str(error))
