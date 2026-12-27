"""Converts the engine's older Properties text files to YAML.

The engine used to read game.config, .theme, .form, .material, .scene, .physics, .particle,
.audio, .terrain and .animation files in gameplay3d's own format. Properties::create now reads
YAML when a file name ends in .yaml, into the same Properties tree, so every loader keeps
working. This script writes `<file>.yaml` next to each old file, following the mapping in
Properties.cpp (readYaml):

    key = value                 key: value
    size = 600, 600             size: [600, 600]
    name { ... }                name: { ... }            (a mapping is a namespace)
    name someId : parent { }    name: {id: someId, extends: parent}
    several `name` blocks       name: [ {...}, {...} ]   (a list of mappings)
    mixed names in an order     children: [ {label: {...}}, {button: {...}} ]
    // comment                  # comment

Usage:
    python tools/convert_to_yaml.py FILE...          write FILE.yaml next to each FILE
    python tools/convert_to_yaml.py --all            convert every data file under samples/
                                                     and OnePlayLib/res/ that git tracks
    --rename-references   also rewrite references to converted files (data files, C++ and
                          CMake), so `racer.material#car` becomes `racer.material.yaml#car`
    --delete              `git rm` each old file after writing its YAML

Run properties-check (tools/properties-check) on the old and new file before deleting.
"""

import argparse
import re
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
EXTENSIONS = ("config", "theme", "form", "material", "scene", "physics", "particle", "audio",
              "terrain", "animation")
RESERVED_KEYS = ("id", "extends", "children")
FLOW_MAX_ENTRIES = 4
FLOW_MAX_WIDTH = 100
INDENT = "  "

NUMBER = re.compile(r"[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?")


# ---------------------------------------------------------------------------
# Tree
# ---------------------------------------------------------------------------

@dataclass
class Property:
    name: str
    value: str
    comments: list = field(default_factory=list)


@dataclass
class Namespace:
    name: str = ""
    id: str = ""
    parent: str = ""
    items: list = field(default_factory=list)  # Property and Namespace, in file order
    comments: list = field(default_factory=list)
    trailing_comments: list = field(default_factory=list)

    def properties(self):
        return [i for i in self.items if isinstance(i, Property)]

    def namespaces(self):
        return [i for i in self.items if isinstance(i, Namespace)]


# ---------------------------------------------------------------------------
# Reading the old format. This follows PropertiesParser in Properties.cpp line by line, including
# its quirks, so the YAML gives the same tree.
# ---------------------------------------------------------------------------

class OldFormatReader:
    def __init__(self, text, path):
        self.text = text.replace("\r\n", "\n")
        self.path = path
        self.position = 0
        self.in_comment = False
        self.pending_comments = []
        self.warnings = []

    def read(self):
        root = Namespace()
        self.parse(root, depth=0)
        root.trailing_comments = self.pending_comments
        return root

    def parse(self, target, depth):
        while self.position < len(self.text):
            self.skip_whitespace()
            if self.position >= len(self.text):
                break
            line = self.read_line()
            if depth > 0 and line.strip() == "}":
                target.trailing_comments += self.pending_comments
                self.pending_comments = []
                return
            self.process_line(target, line, depth)

    def process_line(self, target, line, depth):
        trimmed = line.strip()
        if self.in_comment:
            if line.startswith("*/") or trimmed.endswith("*/"):
                self.in_comment = False
            return
        if line.startswith("/*"):
            self.in_comment = True
            return
        if line.startswith("//"):
            self.pending_comments.append(line[2:].strip())
            return

        if "=" in line:
            name, value = line.split("=", 1)
            self.add_property(target, name.strip(), value.strip())
            return

        name, ns_id, parent, has_open, has_close = self.parse_header(line)
        if name.startswith("}"):
            return
        if has_open and has_close:
            if line[line.index("{") + 1:line.rindex("}")].strip():
                self.warnings.append(f"text between {{ and }} on one line is ignored: {trimmed}")
            self.add_namespace(target, name, ns_id, parent, depth, parse_body=False)
        elif has_open:
            self.add_namespace(target, name, ns_id, parent, depth, parse_body=True)
        else:
            self.skip_whitespace()
            if self.position < len(self.text) and self.text[self.position] == "{":
                self.position += 1
                self.add_namespace(target, name, ns_id, parent, depth, parse_body=True)
            else:
                self.add_property(target, name, ns_id)

    @staticmethod
    def parse_header(line):
        has_open = "{" in line
        has_close = "}" in line
        rest = line
        name, rest = next_token(rest, " \t\n{")
        ns_id, rest = next_token(rest, ":{")
        parent = ""
        if ":" in line:
            token, rest = next_token(rest, "{")
            if token:
                parent = token[token.find(":") + 1:].strip()
        return name.strip(), ns_id.strip(), parent, has_open, has_close

    def add_property(self, target, name, value):
        if "//" in value:
            self.warnings.append(f"'{name}' has // in its value, which the old reader kept: {value}")
        target.items.append(Property(name, value, self.pending_comments))
        self.pending_comments = []

    def add_namespace(self, target, name, ns_id, parent, depth, parse_body):
        namespace = Namespace(name, ns_id, parent, comments=self.pending_comments)
        self.pending_comments = []
        if parse_body:
            self.parse(namespace, depth + 1)
        target.items.append(namespace)

    def skip_whitespace(self):
        while self.position < len(self.text) and self.text[self.position].isspace():
            self.position += 1

    def read_line(self):
        end = self.text.find("\n", self.position)
        if end == -1:
            end = len(self.text)
        line = self.text[self.position:end]
        self.position = end + 1
        return line


def next_token(text, delimiters):
    start = 0
    while start < len(text) and text[start] in delimiters:
        start += 1
    if start >= len(text):
        return "", ""
    end = start
    while end < len(text) and text[end] not in delimiters:
        end += 1
    return text[start:end], text[end:]


# ---------------------------------------------------------------------------
# Writing YAML
# ---------------------------------------------------------------------------

class ConversionError(Exception):
    pass


def is_number_list(value):
    parts = [p.strip() for p in value.split(",")]
    return len(parts) >= 2 and all(NUMBER.fullmatch(p) for p in parts)


def needs_quotes(text, in_flow):
    if text == "" or text != text.strip() or "\t" in text:
        return True
    if text[0] in "-?:,[]{}#&*!|>'\"%@`" and not (text[0] == "-" and len(text) > 1
                                                    and text[1] not in " "):
        return True
    if ": " in text or " #" in text or text.endswith(":"):
        return True
    return in_flow and any(c in text for c in ",[]{}:#")


def quote(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def scalar(text, in_flow=False):
    return quote(text) if needs_quotes(text, in_flow) else text


def value_text(value, in_flow=False):
    if is_number_list(value):
        return "[" + ", ".join(p.strip() for p in value.split(",")) + "]"
    return scalar(value, in_flow)


def check_key(name, where):
    if name in RESERVED_KEYS:
        raise ConversionError(f"{where}: '{name}' is a reserved YAML key; rename it first")


def uses_children(namespace):
    """Tells whether child namespaces must go in a `children` list: grouping them by name would
    change their order, or a name clashes with a property or a reserved key."""
    names = [n.name for n in namespace.namespaces()]
    seen = []
    for name in names:
        if seen and seen[-1] == name:
            continue
        if name in seen:
            return True
        seen.append(name)
    property_names = {p.name for p in namespace.properties()}
    return any(name in property_names or name in RESERVED_KEYS for name in seen)


def can_use_flow(namespace):
    if namespace.namespaces() or namespace.comments or namespace.trailing_comments:
        return False
    if any(p.comments for p in namespace.properties()):
        return False
    return len(header_entries(namespace)) + len(namespace.properties()) <= FLOW_MAX_ENTRIES


def header_entries(namespace):
    entries = []
    if namespace.id:
        entries.append(("id", namespace.id))
    if namespace.parent:
        entries.append(("extends", namespace.parent))
    return entries


def flow_mapping(namespace):
    parts = [f"{scalar(k, True)}: {value_text(v, True)}" for k, v in header_entries(namespace)]
    parts += [f"{scalar(p.name, True)}: {value_text(p.value, True)}"
              for p in namespace.properties()]
    return "{" + ", ".join(parts) + "}"


def flow_line(prefix, namespace):
    """Returns prefix + {...} when the namespace is small enough to fit one line, else None."""
    if not can_use_flow(namespace):
        return None
    line = prefix + flow_mapping(namespace)
    return line if len(line) <= FLOW_MAX_WIDTH else None


class YamlWriter:
    def __init__(self, path):
        self.path = path
        self.lines = []

    def comments(self, comments, indent):
        for comment in comments:
            # Banners such as "//////" and "Title    //" lose their slashes.
            text = comment.strip().strip("/").strip()
            if text:
                self.lines.append(f"{indent}# {text}")

    def separate(self, indent):
        """Adds a blank line before a multi-line block near the top of the file, unless it is the
        first entry under its key."""
        if len(indent) > 2 * len(INDENT) or not self.lines or not self.lines[-1].strip():
            return
        previous = self.lines[-1]
        if len(previous) - len(previous.lstrip()) >= len(indent):
            self.lines.append("")

    def body(self, namespace, indent):
        """Writes the entries of a namespace as block mapping lines at this indentation."""
        for key, value in header_entries(namespace):
            self.lines.append(f"{indent}{key}: {scalar(value)}")

        property_names = [p.name for p in namespace.properties()]
        duplicates = {n for n in property_names if property_names.count(n) > 1}
        if duplicates:
            raise ConversionError(f"{self.path}: '{namespace.name}' sets {sorted(duplicates)} "
                                  "more than once; YAML keys must be unique")

        children_mode = uses_children(namespace)
        written_groups = set()
        for item in namespace.items:
            if isinstance(item, Property):
                check_key(item.name, self.path)
                self.comments(item.comments, indent)
                self.lines.append(f"{indent}{scalar(item.name)}: {value_text(item.value)}")
            elif not children_mode and item.name not in written_groups:
                written_groups.add(item.name)
                group = [n for n in namespace.namespaces() if n.name == item.name]
                self.group(item.name, group, indent)

        if children_mode:
            self.separate(indent)
            self.lines.append(f"{indent}children:")
            for child in namespace.namespaces():
                self.list_item(child, indent + INDENT, key=child.name)
        self.comments(namespace.trailing_comments, indent)

    def group(self, name, group, indent):
        key = scalar(name)
        if len(group) == 1:
            self.namespace_entry(key, group[0], indent)
            return
        self.separate(indent)
        self.comments(group[0].comments, indent)
        self.lines.append(f"{indent}{key}:")
        for i, child in enumerate(group):
            self.list_item(child, indent + INDENT, skip_comments=(i == 0))

    def namespace_entry(self, key, namespace, indent):
        line = flow_line(f"{indent}{key}: ", namespace)
        if line:
            self.comments(namespace.comments, indent)
            self.lines.append(line)
            return
        self.separate(indent)
        self.comments(namespace.comments, indent)
        self.lines.append(f"{indent}{key}:")
        self.body(namespace, indent + INDENT)

    def list_item(self, namespace, indent, key=None, skip_comments=False):
        """Writes `- {...}` or `- key: {...}` and the block body under it."""
        dash = f"{indent}- "
        if key is not None:
            dash += f"{scalar(key)}: "
        line = flow_line(dash, namespace)
        if not line:
            self.separate(indent)
        if not skip_comments:
            self.comments(namespace.comments, indent)
        if line:
            self.lines.append(line)
            return
        if key is not None:
            self.lines.append(dash.rstrip())
            self.body(namespace, indent + INDENT * 2)
            return

        start = len(self.lines)
        self.body(namespace, indent + INDENT)
        if start == len(self.lines):
            self.lines.append(dash + "{}")
        elif self.lines[start].lstrip().startswith("#"):
            # A comment cannot share the dash's line, so the dash stands alone above the body.
            self.lines.insert(start, dash.rstrip())
        else:
            # "- id: x": the first entry moves onto the dash's line; INDENT is as wide as "- ".
            self.lines[start] = dash + self.lines[start][len(indent) + len(INDENT):]


def to_yaml(root, path):
    writer = YamlWriter(path)
    if root.id or root.parent:
        raise ConversionError(f"{path}: the top level cannot have an id")
    writer.body(root, "")
    return "\n".join(writer.lines) + "\n"


# ---------------------------------------------------------------------------
# Files and references
# ---------------------------------------------------------------------------

def tracked_data_files():
    output = subprocess.run(["git", "ls-files", "samples", "OnePlayLib/res"], cwd=REPO,
                            capture_output=True, text=True, check=True).stdout
    pattern = re.compile(r"\.(" + "|".join(EXTENSIONS) + r")$")
    return [REPO / line for line in output.splitlines() if pattern.search(line)]


def convert(path):
    reader = OldFormatReader(path.read_text(encoding="utf-8", errors="replace"), path)
    root = reader.read()
    for warning in reader.warnings:
        print(f"warning: {path}: {warning}", file=sys.stderr)
    target = path.with_name(path.name + ".yaml")
    target.write_text(to_yaml(root, path), encoding="utf-8", newline="\n")
    return target


def rename_references(converted_names):
    """Adds .yaml to every reference of a converted file name, in tracked text files."""
    names = sorted(set(converted_names), key=len, reverse=True)
    reference = re.compile(r"(?<![\w.-])((?:[\w@./-]*/)?(?:" + "|".join(re.escape(n) for n in names)
                           + r"))(?![\w.])")
    output = subprocess.run(["git", "ls-files"], cwd=REPO, capture_output=True, text=True,
                            check=True).stdout
    candidates = [REPO / f for f in output.splitlines()
                  if re.search(r"\.(cpp|h|txt|cmake|yaml|" + "|".join(EXTENSIONS) + r")$", f)]
    candidates += list(REPO.glob("samples/**/*.yaml")) + list(REPO.glob("OnePlayLib/res/**/*.yaml"))
    changed = []
    for path in sorted(set(candidates)):
        if not path.exists():
            continue
        # newline="" on both sides keeps each file's own line endings.
        with open(path, encoding="utf-8", errors="replace", newline="") as file:
            text = file.read()
        new_text = reference.sub(lambda m: m.group(1) + ".yaml", text)
        if new_text != text:
            with open(path, "w", encoding="utf-8", newline="") as file:
                file.write(new_text)
            changed.append(path)
    return changed


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("files", nargs="*", type=Path)
    parser.add_argument("--all", action="store_true", help="convert every tracked data file")
    parser.add_argument("--rename-references", action="store_true")
    parser.add_argument("--delete", action="store_true", help="git rm the old files")
    args = parser.parse_args()

    files = tracked_data_files() if args.all else [p.resolve() for p in args.files]
    if not files:
        parser.error("name files to convert, or use --all")

    failed = False
    for path in files:
        try:
            target = convert(path)
            print(f"wrote {target.relative_to(REPO)}")
        except ConversionError as error:
            print(f"error: {error}", file=sys.stderr)
            failed = True
    if failed:
        sys.exit(1)

    if args.rename_references:
        for path in rename_references(p.name for p in files):
            print(f"updated references in {path.relative_to(REPO)}")
    if args.delete:
        subprocess.run(["git", "rm", "-q", "--"] + [str(p) for p in files], cwd=REPO, check=True)


if __name__ == "__main__":
    main()
