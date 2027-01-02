#!/usr/bin/env python3
"""Finds, without a build, C++ that one of our two compilers refuses (docs/lanes/winlint1.md).

    python3 tools/lint/portable_cpp.py                      # everything under src, tests, tools (seconds)
    python3 tools/lint/portable_cpp.py --changed            # only the files changed since the work branch (CLAUDE.md)
    python3 tools/lint/portable_cpp.py --changed origin/lane/base479
    python3 tools/lint/portable_cpp.py src/app/Tools.cpp    # only these files

The build is MSVC with OCCT 8 on Windows and GCC with OCCT 7.6 on Linux, both C++17: what passes on one can stop on the
other. Rules (the name in [] is printed with each finding):

  win-macro      near, far, small, interface ... as names where windows.h arrives (min, max too if NOMINMAX is dropped)
  raw-in-macro   a raw string with a backslash or an odd number of " inside a macro that turns its argument into text
                 (EXPECT_*, QVERIFY ...). Any other raw string with a " there is a note: seen to pass, but not our habit
  macro-in-expression  told = true, EXPECT_EQ(...): the macro is a statement (both compilers refuse it)
  cpp20-lib      the standard library of C++20 and later
  cpp20-lang     C++20 syntax that GCC takes with a warning only, and GNU extensions
  missing-include  a type whose header does not arrive (OCCT, nlohmann), or arrives by luck (<algorithm> ...)
  json-reach     nlohmann reachable from Modeler.h; a CMake target that uses nlohmann without linking it
  result-ternary   c ? f() : std::nullopt where f() gives a Result<T> or a pointer
  json-brace     json a = {x} with one json inside: an array for GCC, x itself for MSVC
  json-temporary   for (... : j.value("k", ...).items()), for (... : ok("command").at("rows")) where ok gives a json by value:
                 the json is gone before the loop starts
  long-literal   one string literal over MSVC's 16380 bytes (C2026)
  occt8-api      a failure's DynamicType(): gone in OCCT 8
  posix-only     unistd.h, ssize_t ... in code that Windows compiles too

It reads text, not types: where it cannot tell it says nothing. A line it is wrong about: end it with
// portable-ok: <why>. Exit code 1 when something was found. Python 3.8+, nothing to install.
"""
import argparse
import bisect
import gzip
import json
import os
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FOLDERS = ("src", "tests", "tools")
SUFFIXES = (".cpp", ".h", ".inc")  # an .inc is read with the #includes of the file that takes it in, so missing_include leaves it alone
WORK_BRANCH = "origin/claude/sketchbrep-modeler-spec-4wnp0b"

# ---------------------------------------------------------------- reading a file

TOKENS = re.compile(
    r'(?P<raw>(?:u8|[uUL])?R"(?P<tag>[^()\s\\"]{0,16})\((?P<body>.*?)\)(?P=tag)")'
    r'|(?P<str>"(?:\\.|[^"\\\n])*")'
    r"|(?P<chr>(?<![0-9A-Fa-f])'(?:\\.|[^'\\\n])+')"
    r"|(?P<com>//(?:\\\n|[^\n])*|/\*.*?\*/)", re.S)
NOT_NEWLINE = re.compile(r"[^\n]")
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*([<"])([^>"\n]+)[>"]', re.M)
DIRECTIVE = re.compile(r"^[ \t]*#[ \t]*(ifdef|ifndef|if|elif|else|endif)\b([^\n]*)", re.M)
OK_MARK = re.compile(r"//[^\n]*portable-ok:")


class Source:
    """One file: its text, and the same text with comments blanked and strings emptied (every place kept)."""

    def __init__(self, path: str, text: str):
        self.path, self.text = path, text
        self.raws = []      # (start, end, body) of raw strings
        self.literals = []  # (start, bytes) of long strings
        self.code = TOKENS.sub(self._blank, text)
        self.lines = [0] + [m.end() for m in re.finditer("\n", text)]
        self.quoted, self.angled = [], []  # (offset, name)
        for m in INCLUDE.finditer(text):
            if self.code[m.start(0):m.start(1)].strip().startswith("#"):
                (self.quoted if m.group(1) == '"' else self.angled).append((m.start(1), m.group(2)))
        self._windows = None

    def _blank(self, m):
        whole = m.group()
        if m.lastgroup == "com" or m.group("com") is not None:
            return NOT_NEWLINE.sub(" ", whole)
        if m.group("raw") is not None:
            self.raws.append((m.start(), m.end(), m.group("body")))
        if len(whole) > 5000:
            self.literals.append((m.start(), len((m.group("body") or whole[1:-1]).encode())))
        if m.group("chr") is not None:
            return "' " + " " * (len(whole) - 3) + "'" if len(whole) > 2 else whole
        return '"' + NOT_NEWLINE.sub(" ", whole[1:-1]) + '"'

    def line(self, offset: int) -> int:
        return bisect.bisect_right(self.lines, offset)

    def line_text(self, number: int) -> str:
        end = self.lines[number] if number < len(self.lines) else len(self.text)
        return self.text[self.lines[number - 1]:end].rstrip("\n")

    def on_windows(self, offset: int) -> bool:
        """False inside #ifndef _WIN32, or the #else of #ifdef _WIN32."""
        if self._windows is None:
            self._windows, stack = [(0, True)], []
            for m in DIRECTIVE.finditer(self.code):
                word, rest = m.group(1), m.group(2)
                win = re.search(r"\b(_WIN32|_MSC_VER|WIN32|Q_OS_WIN)\b", rest)
                if word in ("if", "ifdef", "ifndef"):
                    negative = word == "ifndef" or re.search(r"!\s*(defined)?\s*\(?\s*(_WIN32|_MSC_VER|WIN32|Q_OS_WIN)", rest)
                    simple = win and not re.search(r"&&|\|\|", rest)
                    unix = re.search(r"\b(__unix__|__linux__|__APPLE__|__GNUC__|Q_OS_UNIX|Q_OS_LINUX)\b", rest) and word != "ifndef"
                    stack.append([False if unix else not negative, True if unix else bool(negative)] if simple or unix
                                 else [True, True])
                    here = 0
                elif word in ("else", "elif") and stack:
                    here = 1
                elif word == "endif" and stack:
                    stack.pop()
                    here = 0
                else:
                    continue
                if word != "endif" and stack:
                    stack[-1].append(stack[-1][here])
                self._windows.append((m.start(), all(s[-1] for s in stack)))
        return self._windows[bisect.bisect_right(self._windows, (offset, True)) - 1][1]


def closing(code: str, start: int) -> int:
    """The place of the bracket that closes the one at start (-1: none)."""
    depth = 0
    for m in re.compile(r"[()\[\]{}]").finditer(code, start):
        depth += 1 if m.group() in "([{" else -1
        if depth == 0:
            return m.start()
    return -1


# ---------------------------------------------------------------- the repository

class Repo:
    def __init__(self, root: Path):
        self.root = root
        self.sources = {}
        for folder in FOLDERS:
            for where, folders, files in os.walk(root / folder):
                folders[:] = [f for f in folders if f not in ("__pycache__", "node_modules", "build")]
                for f in files:
                    if f.endswith(SUFFIXES):
                        path = Path(where, f)
                        name = path.relative_to(root).as_posix()
                        self.sources[name] = Source(name, path.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n"))
        self.includes = {}  # file -> repo files; what is not ours stays in .outside
        self.outside = {}
        for name, s in self.sources.items():
            ours, others = [], [x for _, x in s.angled]
            for _, x in s.quoted:
                found = self._find(name, x)
                if found:
                    ours.append(found)
                elif not x.endswith(".moc"):
                    others.append(x)
            for x in list(others):
                found = self._find(name, x)
                if found:
                    ours.append(found)
                    others.remove(x)
            self.includes[name], self.outside[name] = ours, others
        self._closures = {}
        self.included_by = {}
        for name in self.sources:
            for x in self.closure(name)[0]:
                self.included_by.setdefault(x, set()).add(name)
        self.nominmax = "NOMINMAX" in self.read("CMakeLists.txt")
        self._load_occt()
        self._functions()

    def read(self, name: str) -> str:
        path = self.root / name
        return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""

    def _find(self, name: str, include: str):
        for base in (os.path.dirname(name), "src/core/include", "src/core/src", "src/app", "tests"):
            path = os.path.normpath(os.path.join(base, include)).replace("\\", "/")
            if path in self.sources:
                return path
        return None

    def closure(self, name: str):
        """(our files, headers from outside) that arrive in name, itself included."""
        if name not in self._closures:
            seen, outside, todo = set(), set(), [name]
            while todo:
                x = todo.pop()
                if x not in seen:
                    seen.add(x)
                    outside.update(self.outside[x])
                    todo += self.includes[x]
            self._closures[name] = seen, outside
        return self._closures[name]

    def _load_occt(self):
        path = HERE / "occt_headers.json.gz"
        data = json.loads(gzip.decompress(path.read_bytes()))
        self.occt_names = data["names"]
        self.occt_index = {n: i for i, n in enumerate(self.occt_names)}
        self.occt_graphs = data["graphs"]
        self.occt_windows = {self.occt_names[i] for i in data["windows"]}
        self._occt_reach = {}

    def occt_reach(self, headers: frozenset):
        """For each OCCT version, the headers that arrive with these (numbers of occt_names)."""
        if headers not in self._occt_reach:
            both = []
            for graph in self.occt_graphs:
                seen, todo = set(), [self.occt_index[h] for h in headers if h in self.occt_index]
                while todo:
                    x = todo.pop()
                    if x not in seen:
                        seen.add(x)
                        todo += graph[x] or ()
                both.append(seen)
            self._occt_reach[headers] = both
        return self._occt_reach[headers]

    def _functions(self):
        """Names of functions whose every declaration gives a Result<T> or a pointer (never an optional)."""
        kinds = {}
        pattern = re.compile(r"(?:^|[;{}:])[ \t]*(?:static |inline |virtual |constexpr |\[\[nodiscard\]\] )*"
                             r"((?:const )?[A-Za-z_][\w:]*(?:<[^;(){}]*>)?[ \t]*[*&]*)[ \t]+[*&]?([A-Za-z_][\w:]*)\(", re.M)
        for s in self.sources.values():
            for m in pattern.finditer(s.code):
                kind = m.group(1).replace("const ", "").strip()
                name = m.group(2).split("::")[-1]
                if kind in ("return", "else", "new", "throw", "case", "using", "typename", "co_return", "goto"):
                    continue
                if s.code[m.end(1):m.start(2)].strip():
                    kind += "*"
                kinds.setdefault(name, set()).add(kind)
        refused = re.compile(r"(?:sbr::)?(?:Result<|Status$)|.*\*$")
        self.not_optional = {n for n, k in kinds.items() if all(refused.match(x) for x in k)}


# ---------------------------------------------------------------- the rules

LEAN_NAMES = ("near", "far")                        # minwindef.h: in every windows.h
FULL_NAMES = ("small", "hyper", "interface")        # rpcndr.h, combaseapi.h: not with WIN32_LEAN_AND_MEAN
ENUM_NAMES = ("DELETE", "ERROR", "IN", "OUT", "OPTIONAL", "NEAR", "FAR", "STRICT", "NO_ERROR")
FULL_HEADERS = ("windows.h", "qt_windows.h", "Windows.h")
WINDOWS_NAMES = {}


def names_pattern(names):
    return re.compile(r"(?<![\w])(?:" + "|".join(names) + r")(?!\w)")


LEAN = names_pattern(LEAN_NAMES)
FULL = names_pattern(LEAN_NAMES + FULL_NAMES)
MINMAX = re.compile(r"(?<!\w)(?:min|max)\s*\(")
QUALIFIED = re.compile(r"::\s*(" + "|".join(ENUM_NAMES) + r")(?!\w)")


def windows_reach(repo, name):
    """0: windows.h does not arrive; 1: the lean one; 2: all of it."""
    level = 0
    # A header is read with whatever the files that include it read.
    for user in {name} | (repo.included_by.get(name, set()) if name.endswith(".h") else set()):
        if user not in WINDOWS_NAMES:
            outside = repo.closure(user)[1]
            at = 2 if any(x in FULL_HEADERS for x in outside) else 1 if outside & repo.occt_windows else 0
            if at == 2:  # its own WIN32_LEAN_AND_MEAN
                at = 1 if any("WIN32_LEAN_AND_MEAN" in repo.sources[x].code for x in repo.closure(user)[0]) else 2
            WINDOWS_NAMES[user] = at
        level = max(level, WINDOWS_NAMES[user])
    return level


def win_macro(repo, name, s, say):
    level = windows_reach(repo, name)
    if not level:
        return
    for m in (FULL if level == 2 else LEAN).finditer(s.code):
        if s.on_windows(m.start()) and not s.code[s.code.rfind("\n", 0, m.start()) + 1:m.start()].lstrip().startswith("#"):
            say(m.start(), "win-macro", f"'{m.group()}' is a macro where windows.h arrives (it does here): use another name")
    for m in QUALIFIED.finditer(s.code):
        say(m.start(1), "win-macro", f"'{m.group(1)}' is a macro in windows.h: use another name")
    if not repo.nominmax:
        for m in MINMAX.finditer(s.code):
            say(m.start(), "win-macro", "min( / max( are macros in windows.h unless NOMINMAX is defined (CMakeLists.txt lost it)")


TEXT_MACRO = re.compile(r"\b((?:EXPECT|ASSERT|QTRY|QCOMPARE|QVERIFY|QEXPECT|QBENCHMARK|GTEST|Q_ASSERT|SCOPED_TRACE)\w*|assert|Standard_ASSERT\w*)\s*\(")
DEFINE = re.compile(r"^[ \t]*#[ \t]*define[ \t]+(\w+)\(([^)]*)\)((?:\\\n|[^\n])*)", re.M)


def raw_in_macro(repo, name, s, say):
    bad = [r for r in s.raws if '"' in r[2]]
    if not bad:
        return
    own = set()
    for x in repo.closure(name)[0]:
        for m in DEFINE.finditer(repo.sources[x].code):
            if re.search(r"(?<!#)#\s*(?:" + "|".join(re.escape(p.strip().replace("...", "__VA_ARGS__")) or "$^" for p in m.group(2).split(",")) + r")\b", m.group(3)):
                own.add(m.group(1))
    starts = [r[0] for r in bad]
    pattern = TEXT_MACRO if not own else re.compile(TEXT_MACRO.pattern + r"|\b(" + "|".join(sorted(own)) + r")\s*\(")
    for m in pattern.finditer(s.code):
        if m.group().rstrip("( ") in ("SCHEMA",):  # made of raw text on purpose, has none inside
            continue
        i = bisect.bisect_left(starts, m.end())
        if i == len(starts):
            break
        end = closing(s.code, m.end() - 1)
        while i < len(starts) and starts[i] < end:
            body, macro = bad[i][2], m.group().rstrip("( ")
            # MSVC looks for the ends of ordinary strings in it: a \ or a " without its pair, and the rest of the line is lost.
            if "\\" in body or body.count('"') % 2:
                say(starts[i], "raw-in-macro", f"a raw string with a \\ or an unpaired \" inside {macro}(): MSVC misreads it; put it in a variable before")
            else:
                say(starts[i], "raw-in-macro", f"a raw string with a \" inside {macro}(): better in a variable before", note=True)
            i += 1


STATEMENT_MACRO = re.compile(r"(?:,|&&|\|\||\?)\s*((?:EXPECT|ASSERT)_[A-Z_]+|QVERIFY2?|QCOMPARE\w*)\s*\(")


def macro_in_expression(repo, name, s, say):
    for m in STATEMENT_MACRO.finditer(s.code):
        start = max(s.code.rfind(x, 0, m.start()) for x in ";{}")
        before = s.code[start + 1:m.start()]
        if before.count("(") <= before.count(")"):  # not an argument of something
            say(m.start(1), "macro-in-expression", f"{m.group(1)}() is a statement, not a part of an expression: braces and a line of its own")


STD20 = ("erase_if erase ranges views span format format_to format_to_n vformat bit_cast popcount has_single_bit bit_ceil bit_floor "
         "bit_width countl_zero countl_one countr_zero countr_one rotl rotr endian numbers ssize source_location jthread stop_token "
         "stop_source stop_callback to_array midpoint lerp remove_cvref remove_cvref_t type_identity type_identity_t "
         "is_constant_evaluated identity to_address shift_left shift_right strong_ordering weak_ordering partial_ordering "
         "compare_three_way atomic_ref counting_semaphore binary_semaphore latch barrier osyncstream syncbuf cmp_less cmp_greater "
         "cmp_equal cmp_not_equal cmp_less_equal cmp_greater_equal in_range make_shared_for_overwrite make_unique_for_overwrite "
         "bind_front u8string same_as derived_from convertible_to integral floating_point invocable predicate regular semiregular "
         "common_reference_with unwrap_reference is_bounded_array is_unbounded_array assume_aligned construct_at pmr::polymorphic_allocator<> "
         "expected unexpected unreachable to_underlying byteswap print println move_only_function mdspan flat_map flat_set "
         "generator stacktrace start_lifetime_as forward_like is_scoped_enum")
CPP20_STD = re.compile(r"\bstd\s*::\s*(" + "|".join(re.escape(x) for x in STD20.split()) + r")(?!\w)")
CPP20_CHRONO = re.compile(r"\bchrono\s*::\s*(days|weeks|months|years|year_month_day|sys_days|local_days|zoned_time|current_zone|year|month|day|"
                          r"weekday|utc_clock|hh_mm_ss|parse|floor<days>)(?!\w)")
CPP20_HEADERS = {"ranges", "span", "format", "concepts", "bit", "numbers", "source_location", "compare", "barrier", "latch", "semaphore",
                 "stop_token", "syncstream", "coroutine", "version", "expected", "print", "mdspan", "flat_map", "flat_set", "generator",
                 "stacktrace", "spanstream"}
STARTS = re.compile(r"(?:\.|->)\s*(starts_with|ends_with)\s*\(")  # (Qt: startsWith; nlohmann has none)
CONTAINS = re.compile(r"(?<![\w.>)\]])(\w+)\s*(?:\.|->)\s*contains\s*\(")
STD_HOLDER = re.compile(r"std::(?:(?:unordered_)?(?:multi)?(?:map|set)\s*<|string(?:_view)?$)")
DECLARED = re.compile(r"(?<![\w:.>])([A-Za-z_][\w:]*(?:\s*<[^;(){}]*>)?)(?:\s+const)?(?:\s*[&*]+\s*|\s+)(\w+)\s*(?=[;={(,)\[]|:(?!:))")
NOT_TYPES = {"return", "else", "case", "throw", "new", "delete", "in", "const", "and", "or", "not", "goto"}


def cpp20_lib(repo, name, s, say):
    for m in CPP20_STD.finditer(s.code):
        say(m.start(), "cpp20-lib", f"std::{m.group(1)} is newer than C++17")
    for m in CPP20_CHRONO.finditer(s.code):
        say(m.start(), "cpp20-lib", f"chrono::{m.group(1)} is newer than C++17")
    for at, x in s.angled:
        if x in CPP20_HEADERS:
            say(at, "cpp20-lib", f"<{x}> is newer than C++17")
    for m in STARTS.finditer(s.code):
        say(m.start(1), "cpp20-lib", f"{m.group(1)}() of std::string is C++20: rfind(x, 0) == 0, or compare()")
    # contains() is also nlohmann::json's, Qt's and our own: only where every declaration of the name is a std one.
    receivers = {}
    for m in CONTAINS.finditer(s.code):
        receivers.setdefault(m.group(1), []).append(m.start(1))
    declared = {}
    if receivers:
        for m in DECLARED.finditer(s.code):
            if m.group(2) in receivers and m.group(1) not in NOT_TYPES:
                declared.setdefault(m.group(2), set()).add(bool(STD_HOLDER.match(m.group(1))))
        for m in re.finditer(r"\bauto\s*(?:const\s*)?&*\s*(?:\[([^\]\n]*)\]|(\w+))", s.code):
            for x in re.findall(r"\w+", m.group(1) or m.group(2)):
                declared.setdefault(x, set()).add(False)
        for m in re.finditer(r",\s*(\w+)\s*(?:=(?!=)|;)", s.code):  # json a = 1, b = 2;
            declared.setdefault(m.group(1), set()).add(False)
    for x, places in receivers.items():
        if declared.get(x) == {True}:
            for at in places:
                say(at, "cpp20-lib", f"{x}.contains(): a std container has it from C++20: count() or find()")


LANGUAGE = [
    (re.compile(r"[{,(]\s*(\.[A-Za-z_]\w*)\s*(?:=(?!=)|\{)"), "designated initialisers ({.x = 1}) are C++20: MSVC refuses them"),
    (re.compile(r"\[\s*=\s*,\s*this\b"), "[=, this] is C++20: write [=]"),
    (re.compile(r"\]\s*<\s*(?:typename|class)\b"), "a lambda with <typename T> is C++20: use auto"),
    (re.compile(r"\b(?:consteval|constinit|co_await|co_yield|co_return|char8_t)\b"), "a C++20 word"),
    (re.compile(r"\busing\s+enum\b"), "using enum is C++20"),
    (re.compile(r"<=>"), "<=> is C++20"),
    (re.compile(r"\[\[\s*(?:likely|unlikely|no_unique_address)\s*\]\]"), "a C++20 attribute"),
    (re.compile(r"\brequires\s*[({]|\btemplate\s*<[^;{}()]*>\s*requires\b"), "requires is C++20"),
    (re.compile(r"\?\s*:(?!:)"), "a ?: b is a GNU extension: MSVC refuses it"),
    (re.compile(r"\bcase\b[^:;\n]*\.\.\."), "case a ... b is a GNU extension"),
]


def cpp20_lang(repo, name, s, say):
    for pattern, message in LANGUAGE:
        for m in pattern.finditer(s.code):
            if s.on_windows(m.start()):
                say(m.start(1) if m.groups() else m.start(), "cpp20-lang", message)
    for m in re.finditer(r"\bfor\s*\(", s.code):
        end = closing(s.code, m.end() - 1)
        head = s.code[m.end():end]
        if ";" not in head:
            continue
        while re.search(r"\([^()]*\)|\{[^{}]*\}|\[[^\[\]]*\]", head):
            head = re.sub(r"\([^()]*\)|\{[^{}]*\}|\[[^\[\]]*\]", "", head)
        if head.count(";") == 1 and re.search(r"(?<!:):(?!:)", head.split(";")[1]):
            say(m.start(), "cpp20-lang", "for (init; x : y) is C++20: put the first part on the line before")


STD_NAMES = {
    "algorithm": "sort stable_sort partial_sort nth_element find_if find_if_not any_of all_of none_of count_if remove_if unique "
                 "reverse rotate max_element min_element minmax_element minmax lower_bound upper_bound equal_range binary_search "
                 "transform copy_if replace_if set_intersection set_union set_difference next_permutation is_sorted clamp generate "
                 "adjacent_find for_each stable_partition is_permutation",
    "numeric": "accumulate iota inner_product partial_sum gcd lcm",
    "functional": "function",
    "map": "map multimap", "set": "set multiset", "unordered_map": "unordered_map unordered_multimap",
    "unordered_set": "unordered_set", "vector": "vector", "array": "array", "string": "string", "deque": "deque", "list": "list",
    "queue": "queue priority_queue", "optional": "optional", "variant": "variant", "memory": "unique_ptr shared_ptr make_unique make_shared",
    "sstream": "ostringstream istringstream stringstream", "fstream": "ifstream ofstream", "limits": "numeric_limits",
    "chrono": "chrono", "filesystem": "filesystem", "mutex": "mutex lock_guard unique_lock scoped_lock call_once",
    "thread": "thread this_thread", "atomic": "atomic", "future": "future async promise", "iomanip": "setprecision setw setfill put_time",
    "regex": "regex regex_match regex_search", "charconv": "from_chars to_chars", "random": "mt19937",
    "iterator": "back_inserter inserter istreambuf_iterator make_move_iterator", "condition_variable": "condition_variable",
    "bitset": "bitset",
}
STD_HEADER = {n: h for h, names in STD_NAMES.items() for n in names.split()}
STD_USE = re.compile(r"\bstd\s*::\s*(\w+)\b")
# (cmath, cstdio, cstring, cctype, utility, tuple, stdexcept, iostream: every one of our files gets them on both sides; not asked.)
ALSO = {"string": {"sstream", "fstream", "string_view", "filesystem", "iostream", "regex"}, "optional": set(),
        "iterator": {"iterator"}}
OCCT_USE = re.compile(r"(?<![\w.>:])([A-Za-z]\w*_\w+|[A-Za-z]\w+(?=\s*::))(?!\w)")  # a class; a package: gp::, TopoDS::, BRepBndLib::
OCCT_BASIC = re.compile(r"Standard_(?:Size|Byte|Real|ShortReal|Integer|Boolean|CString|Character|Address|ExtCharacter|PCharacter|Time|Utf\w+|True|False)$")


def missing_include(repo, name, s, say):
    if name.endswith(".inc"):
        return
    ours, outside = repo.closure(name)
    # nlohmann: used with no header that brings it.
    if not any(x.startswith("nlohmann/") for x in outside):
        m = re.search(r"\bnlohmann\s*::", s.code)
        if m and not re.search(r"\bnamespace\s+nlohmann\b", "".join(repo.sources[x].code for x in ours)):
            say(m.start(), "missing-include", "nlohmann:: without #include <nlohmann/json.hpp> (or json_fwd.hpp in a header)")
    # The standard library: our own files must ask for it; through Qt, OCCT or gtest it comes by luck.
    asked = {}
    for m in STD_USE.finditer(s.code):
        header = STD_HEADER.get(m.group(1))
        if header and header not in outside and header not in asked and not ALSO.get(header, set()) & outside:
            asked[header] = m
    for header, m in asked.items():
        say(m.start(), "missing-include", f"std::{m.group(1)} without #include <{header}>")
    # OCCT: the header of a class that is used must arrive with OCCT 7.6 and with OCCT 8.
    headers = frozenset(x for x in outside if x.endswith(".hxx"))
    if not headers or any(h not in repo.occt_index for h in headers):
        return
    done = set()
    for m in OCCT_USE.finditer(s.code):
        kind = m.group(1)
        header = kind + ".hxx"
        if kind in done or header in headers or header not in repo.occt_index or OCCT_BASIC.match(kind):
            continue
        done.add(kind)
        number = repo.occt_index[header]
        gone = [v for v, reach, graph in zip(("OCCT 7.6 (Linux)", "OCCT 8 (Windows)"), repo.occt_reach(headers), repo.occt_graphs)
                if number not in reach or graph[number] is None]
        if not gone:
            continue
        if re.search(r"\bclass\s+" + kind + r"\s*;", "".join(repo.sources[x].code for x in ours)):
            # declared by us: enough where only a reference, a pointer or a Handle is named
            uses = re.sub(r"\bclass\s+" + kind + r"\s*;", "", s.code)
            if not re.search(r"(?<!\w)" + kind + r"\b(?!\s*[&*>])", uses):
                continue
        say(m.start(), "missing-include", f"{kind} without #include <{header}>: it does not arrive with {' nor '.join(gone)}")


def json_reach(repo, name, s, say):
    if not name.endswith("sbr/doc/Modeler.h"):
        return
    for (at, _), x in zip(s.quoted, repo.includes[name]):
        for y in repo.closure(x)[0]:
            if any(h.startswith("nlohmann/") and h != "nlohmann/json_fwd.hpp" for h in repo.outside[y]):
                say(at, "json-reach", f"brings nlohmann ({y}) to all that include Modeler.h, and the app does not link it: "
                                      "keep json out of these headers (a ...Json.h beside, as RoofPartsJson.h)")
                break


TERNARY = re.compile(r"\?\s*(?:[\w:]+(?:\.|->|::))*(\w+)\s*\(")
TERNARY_LEFT = re.compile(r"\?\s*std::nullopt\s*:\s*(?:[\w:]+(?:\.|->|::))*(\w+)\s*\(")


def result_ternary(repo, name, s, say):
    if "nullopt" not in s.code:
        return
    text = "%s() gives a Result<T> or a pointer: with std::nullopt it has no common type"
    for m in TERNARY.finditer(s.code):
        if m.group(1) in repo.not_optional:
            end = closing(s.code, m.end() - 1)
            if end > 0 and re.match(r"\)\s*:\s*std::nullopt\b", s.code[end:end + 200]):
                say(m.start(1), "result-ternary", text % m.group(1))
    for m in TERNARY_LEFT.finditer(s.code):
        if m.group(1) in repo.not_optional:
            end = closing(s.code, m.end() - 1)
            if end > 0 and re.match(r"\)\s*[;,)]", s.code[end:end + 20]):
                say(m.start(1), "result-ternary", text % m.group(1))


JSON_TYPE = r"(?:nlohmann::)?(?:ordered_)?json"
JSON_NAME = re.compile(r"\b" + JSON_TYPE + r"\s*&?\s+(\w+)\s*(?=[=;({,)])")
JSON_LAMBDA = re.compile(r"\bauto\s+(\w+)\s*=\s*\[[^\]]*\]\s*\([^{};]*\)\s*->\s*" + JSON_TYPE + r"\s*\{")
JSON_VALUE = re.compile(r"\b" + JSON_TYPE + r"\s+\w+\s*=\s*\{\s*(\w+)\s*(?=[(}])")


def json_brace(repo, name, s, say):
    if "json" not in s.code:
        return
    known = set(JSON_NAME.findall(s.code)) | set(JSON_LAMBDA.findall(s.code))
    # ({"key", {x}} inside a longer list passes on both: tests/test_transactions.cpp has had it since the first Windows build.)
    for m in JSON_VALUE.finditer(s.code):
        end = m.end()
        if s.code[end] == "(":
            end = closing(s.code, end) + 1
        if m.group(1) in known and end > 0 and s.code[end:end + 200].lstrip().startswith("}"):
            say(m.start(1), "json-brace", f"{{{m.group(1)}...}}: one json in braces is an array for GCC and the json itself for MSVC: json::array({{...}})")


RANGE_FOR = re.compile(r"\bfor\s*\(")
BY_VALUE = r"\.value\s*\(|\bjson::parse\s*\("
# Lane winci1: a helper of this file that gives a json back by value (json ok(...) {), not one that gives a reference.
JSON_HELPER = re.compile(r"\b" + JSON_TYPE + r"\s*(&?)\s*(\w+)\s*\(")
# What is left of the line gives a part of the json, not a json of its own (.value(...), .get<T>() do).
JSON_PART = re.compile(r"(?:\s*(?:\.\s*(?:at|items|front|back)\s*\((?:[^()]|\([^()]*\))*\)|\[[^\]]*\]))+$")


def json_temporary(repo, name, s, say):
    if "json" not in s.code and ".value" not in s.code:
        return
    made = {(ref, word) for ref, word in JSON_HELPER.findall(s.code)}
    helpers = ({word for ref, word in made if not ref} | set(JSON_LAMBDA.findall(s.code))) - {word for ref, word in made if ref}
    by_value = re.compile(BY_VALUE + "".join(r"|\b" + word + r"\s*\(" for word in sorted(helpers)))
    for m in RANGE_FOR.finditer(s.code):
        end = closing(s.code, m.end() - 1)
        head = s.code[m.end():end]
        if ";" in head:
            continue
        colon = re.search(r"(?<!:):(?!:)", head)
        if not colon:
            continue
        what = head[colon.end():].strip()
        for v in by_value.finditer(what):
            after = closing(what, v.end() - 1) + 1
            rest = what[after:].strip()
            if after and JSON_PART.match(rest):
                say(m.end() + colon.end(), "json-temporary", "the json this loop goes over is a temporary, gone before the first turn: name it on the line before")
                break


def long_literal(repo, name, s, say):
    for at, size in s.literals:
        if size > 16380:
            say(at, "long-literal", f"a string literal of {size} bytes: MSVC stops at 16380 (C2026); cut it in pieces side by side")


POSIX_HEADERS = {"unistd.h", "sys/wait.h", "sys/resource.h", "sys/time.h", "sys/mman.h", "sys/socket.h", "pwd.h", "spawn.h", "dlfcn.h",
                 "pthread.h", "strings.h", "dirent.h", "iconv.h", "poll.h", "bits/stdc++.h", "cxxabi.h", "execinfo.h", "libgen.h", "glob.h"}
POSIX_NAMES = re.compile(r"(?<![\w.>:])(ssize_t|strcasecmp|strncasecmp|__attribute__|__builtin_\w+|__PRETTY_FUNCTION__|typeof|localtime_r|gmtime_r|timegm|setenv|unsetenv|mkstemp|mkdtemp)\b")


def posix_only(repo, name, s, say):
    for at, x in s.angled:
        if x in POSIX_HEADERS and s.on_windows(at):
            say(at, "posix-only", f"<{x}> is not on Windows: inside #ifndef _WIN32")
    for m in POSIX_NAMES.finditer(s.code):
        if s.on_windows(m.start()):
            say(m.start(), "posix-only", f"{m.group(1)} is not in MSVC: inside #ifndef _WIN32")


FAILURE = re.compile(r"\b(?:Standard_\w*(?:Failure|Error|Range|Object|Mismatch)|StdFail_\w+)\s*&\s*(\w+)")


def occt8_api(repo, name, s, say):
    names = set(FAILURE.findall(s.code))
    if names:
        for m in re.finditer(r"(?<![\w.>])(" + "|".join(names) + r")\s*\.\s*DynamicType\s*\(", s.code):
            say(m.start(), "occt8-api", f"{m.group(1)}.DynamicType(): OCCT 8's failures have none: typeid({m.group(1)}).name() (KernelError.h)")


RULES = (win_macro, raw_in_macro, macro_in_expression, cpp20_lib, cpp20_lang, missing_include, json_reach, result_ternary, json_brace, json_temporary,
         long_literal, occt8_api, posix_only)


def cmake_links(repo, wanted):
    """json-reach, the CMake half: a target whose files read nlohmann/json.hpp must link nlohmann_json (on Linux it is found anyway)."""
    links, sources, where = {}, {}, {}
    for path in [repo.root / "CMakeLists.txt"] + sorted(p for f in FOLDERS for p in (repo.root / f).rglob("CMakeLists.txt")):
        if not path.is_file():
            continue
        name = path.relative_to(repo.root).as_posix()
        text = re.sub(r"#[^\n]*", lambda m: " " * len(m.group()), path.read_text(encoding="utf-8", errors="replace"))
        for m in re.finditer(r"\b(add_executable|add_library|target_sources|target_link_libraries)\s*\(([^()]*)\)", text, re.I):
            words = m.group(2).split()
            if not words or "$" in words[0]:
                continue
            target, scope = words[0], "PUBLIC"
            where.setdefault(target, (name, text.count("\n", 0, m.start()) + 1))
            if m.group(1).lower() == "target_link_libraries":
                for w in words[1:]:
                    if w in ("PUBLIC", "PRIVATE", "INTERFACE"):
                        scope = w
                    else:
                        links.setdefault(target, set()).add((w, scope))
            else:
                for w in words[1:]:
                    full = os.path.normpath(os.path.join(os.path.dirname(name), w)).replace("\\", "/")
                    if full in repo.sources:
                        sources.setdefault(target, []).append(full)

    def has(target, inside, seen):
        for lib, scope in links.get(target, ()):
            if (inside or scope != "PRIVATE") and lib not in seen:
                seen.add(lib)
                if "nlohmann_json" in lib or has(lib, False, seen):
                    return True
        return False

    found = []
    for target, files in sources.items():
        readers = [f for f in files if any(x == "nlohmann/json.hpp" for x in repo.closure(f)[1])]
        if readers and not has(target, True, set()) and (wanted is None or wanted & set(readers) or where[target][0] in wanted):
            found.append((where[target][0], where[target][1], "json-reach",
                          f"{target}: {readers[0]} reads nlohmann/json.hpp but the target does not link nlohmann_json::nlohmann_json "
                          "(Linux finds it in /usr/include, Windows does not)"))
    return found


# ---------------------------------------------------------------- running it

def changed_files(root: Path, base: str) -> set:
    def git(*a):
        return subprocess.run(["git", "-C", str(root), "-c", "core.quotepath=off", *a], capture_output=True, text=True, encoding="utf-8")
    fork = git("merge-base", "HEAD", base)
    if fork.returncode:
        sys.exit(f"portable_cpp: no common commit with '{base}': {fork.stderr.strip()} (git fetch origin <branch>, or name another)")
    names = git("diff", "--name-only", "--diff-filter=d", fork.stdout.strip()).stdout.split("\n")
    names += git("ls-files", "--others", "--exclude-standard").stdout.split("\n")
    return {n for n in names if n}


def added_lines(root: Path, base: str) -> set:
    """(file, line) of the lines written since the fork from base; a new file not yet in git counts whole as (file, 0)."""
    def git(*a):
        return subprocess.run(["git", "-C", str(root), "-c", "core.quotepath=off", *a], capture_output=True, text=True,
                              encoding="utf-8", errors="replace").stdout
    lines, name = set(), ""
    for text in git("diff", "-U0", "--diff-filter=d", git("merge-base", "HEAD", base).strip()).split("\n"):
        if text.startswith("+++ b/"):
            name = text[6:]
        m = re.match(r"@@ -\S+ \+(\d+)(?:,(\d+))? @@", text)
        if m:
            lines.update((name, int(m.group(1)) + i) for i in range(int(m.group(2) or 1)))
    return lines | {(n, 0) for n in git("ls-files", "--others", "--exclude-standard").split("\n") if n}


def check(root: Path, wanted=None):
    """(findings, notes): each (file, line, rule, message)."""
    WINDOWS_NAMES.clear()
    repo = Repo(root)
    found, notes = [], []
    for name, s in sorted(repo.sources.items()):
        if wanted is not None and name not in wanted:
            continue

        def say(offset, rule, message, note=False):
            line = s.line(offset)
            if not OK_MARK.search(s.line_text(line)):
                (notes if note else found).append((name, line, rule, message))

        for rule in RULES:
            rule(repo, name, s, say)
    found += cmake_links(repo, wanted)
    return sorted(set(found)), sorted(set(notes))


def main() -> int:
    parser = argparse.ArgumentParser(description="C++ that MSVC or GCC refuses, found without a build (docs/lanes/winlint1.md)")
    parser.add_argument("files", nargs="*", help="only these files (default: all)")
    parser.add_argument("--changed", nargs="?", const=WORK_BRANCH, metavar="BASE", help=f"only the files changed since BASE (default {WORK_BRANCH})")
    parser.add_argument("--notes", action="store_true", help="also the notes, which never fail (shown anyway with files, and with --changed those on new lines)")
    parser.add_argument("--root", default=str(HERE.parent.parent), help="the checkout to read")
    options = parser.parse_args()
    root = Path(options.root).resolve()
    wanted = None
    if options.changed:
        wanted = changed_files(root, options.changed)
    if options.files:
        asked = {Path(f).resolve().relative_to(root).as_posix() for f in options.files}
        unread = sorted(f for f in asked if not (root / f).is_file() or not f.endswith(SUFFIXES + ("CMakeLists.txt",)) or f.split("/")[0] not in FOLDERS + ("CMakeLists.txt",))
        if unread:  # lane codereview4: "0 findings" of a file that was not read
            print("portable_cpp: not read (no such file, or not C++ of src, tests, tools): " + ", ".join(unread), file=sys.stderr)
            return 2
        wanted = (wanted or set()) | asked
    if not any((root / folder).is_dir() for folder in FOLDERS):
        print(f"portable_cpp: nothing to read in {root}", file=sys.stderr)
        return 2
    found, notes = check(root, wanted)
    if options.changed and not options.files and not options.notes:
        new = added_lines(root, options.changed)
        notes = [x for x in notes if x[:2] in new or (x[0], 0) in new]
    sys.stdout.reconfigure(encoding="utf-8")
    for name, line, rule, message in found:
        print(f"{name}:{line}: [{rule}] {message}")
        if os.environ.get("GITHUB_ACTIONS"):
            print(f"::error file={name},line={line}::[{rule}] " + message.replace("%", "%25"))
    if options.notes or wanted is not None:
        for name, line, rule, message in notes:
            print(f"{name}:{line}: note [{rule}] {message}")
    print(f"portable_cpp: {len(found)} finding(s)" + ("" if wanted is None else f" in {len(wanted)} file(s) asked"))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
