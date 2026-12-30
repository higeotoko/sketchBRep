"""The screen's entrances, read from the source: menus, tools, the windows' fields and buttons, right-click rows.

Every entrance is one line "file<TAB>kind<TAB>words". What the words are when the code builds them
(a list of kinds, a value of the model) is the code itself, in 〔 〕, so that a new such place is seen too
(a field or a table's heads whose words the code builds is left out: a row of a list the core has, told by its
command). Menus, tabs and groups are only where the entrances are: not
listed, nor is an input put in with a bare label (addWidget): only what the calls below make. The drawing tools are the rows of kind "tool": MainWindow::ToolId.

    python3 tools/survey/screen_entries.py [repo]        lists them

tests/check_screen_commands.py holds them against tests/data/screen_commands.tsv (docs/lanes/mcpgap1.md).
"""
import pathlib
import re
import sys

# What makes an entrance: the call (up to its opening parenthesis) -> (kind, which argument holds the words).
CALLS = [
    (r"(?:->|\.)addAction\(", "action", 0),
    (r"(?:->|\.)addRow\(", "field", 0),
    (r"new QAction\(", "action", 0),
    (r"new Q(?:Push|Tool)Button\(", "button", 0),
    (r"new Q(?:CheckBox|RadioButton)\(", "check", 0),
    (r"(?:->|\.)addButton\(", "button", 0),
    (r"(?:->|\.)setHorizontalHeaderLabels\(", "columns", 0),
]

CODE_LEFT_OUT = ("field", "columns")


def strip_comments(text):
    """Comments blanked (their length kept), strings left alone."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif c == '"' and text[i - 1:i] == "R":
            tag = text[i + 1:text.index("(", i)]
            j = text.index(")" + tag + '"', i) + len(tag) + 2
            out.append(text[i:j])
            i = j
        elif c == '"' or (c == "'" and not (i and text[i - 1].isalnum())):
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == "\\" else 1
            out.append(text[i:j + 1])
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def arguments(text, start):
    """The arguments of the call whose "(" is just before `start`."""
    args, depth, i, begin = [], 0, start, start
    while i < len(text):
        c = text[i]
        if c == '"':
            i += 1
            while text[i] != '"':
                i += 2 if text[i] == "\\" else 1
        elif c in "([{":
            depth += 1
        elif c in ")]}":
            if depth == 0:
                args.append(text[begin:i])
                return args
            depth -= 1
        elif c == "," and depth == 0:
            args.append(text[begin:i])
            begin = i + 1
        i += 1
    return args


STRING = re.compile(r'"((?:[^"\\]|\\.)*)"')


def words(argument):
    # "ab" "cd" over two lines is one string; a ?: gives both of its words.
    joined = re.sub(r'"\s*\n?\s*"', "", argument)
    found = [s.replace("\\n", " ").replace("\\u3000", " ").strip() for s in STRING.findall(joined)]
    found = [s for s in found if s]
    if found:
        return " | ".join(found)
    code = re.sub(r"\s+", " ", argument).strip()
    return "〔" + code[:90] + "〕" if code else ""


def entries(repo):
    """{(file, kind, words): line of the first}"""
    found = {}
    for path in sorted(pathlib.Path(repo, "src/app").glob("*.cpp")):
        text = strip_comments(path.read_text(encoding="utf-8"))
        for pattern, kind, index in CALLS:
            for match in re.finditer(pattern, text):
                args = arguments(text, match.end())
                if index >= len(args):
                    continue
                at = index + (len(args) > index + 1 and bool(re.match(r"\s*(toolIcon|presetIcon|QIcon)\(", args[index])))
                said = words(args[at])  # (an icon first: the words are after it)
                if not said or (said.startswith("〔") and (kind in CODE_LEFT_OUT or re.fullmatch(r"〔[&\w()]*〕", said))):
                    continue  # (a button or an action made before: setText or its own line says what it is)
                found.setdefault((path.name, kind, said), text.count("\n", 0, match.start()) + 1)
    header = pathlib.Path(repo, "src/app/MainWindow.h").read_text(encoding="utf-8")
    tools = re.search(r"enum class ToolId \{([^}]*)\}", header)
    for tool in re.findall(r"\w+", tools.group(1)):
        if tool != "Count":
            found[("MainWindow.h", "tool", tool)] = header.count("\n", 0, tools.start()) + 1
    return found


if __name__ == "__main__":
    for (name, kind, said), line in entries(sys.argv[1] if len(sys.argv) > 1 else ".").items():
        print(name, kind, said, line, sep="\t")
