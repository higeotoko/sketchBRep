#!/usr/bin/env python3
"""portable_cpp.py on small made-up trees: each rule finds its case and leaves the allowed ways alone.

    python3 tools/lint/test_portable_cpp.py      # a second or two
"""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import portable_cpp  # noqa: E402

CMAKE = "add_compile_definitions(NOMINMAX)\n"


def look(files, notes=False):
    """The rules that speak, as "file:line rule"."""
    with tempfile.TemporaryDirectory() as folder:
        for name, text in {"CMakeLists.txt": CMAKE, **files}.items():
            path = Path(folder, name)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
        found, noted = portable_cpp.check(Path(folder))
    return [f"{f}:{line} {rule}" for f, line, rule, _ in (noted if notes else found)]


def one(text, notes=False):
    return [x.split(":", 1)[1] for x in look({"tests/a.cpp": text}, notes)]


class Rules(unittest.TestCase):
    def test_macros_of_windows_h(self):
        self.assertEqual(one("#include <windows.h>\ndouble near = 1;\n"), ["2 win-macro"])
        self.assertEqual(one("#include <windows.h>\nint small = 1;\n"), ["2 win-macro"])
        self.assertEqual(one("#include <AIS_InteractiveContext.hxx>\ndouble far = 1;\n"), ["2 win-macro"])  # through OCCT 8
        self.assertEqual(one("#include <AIS_InteractiveContext.hxx>\nint small = 1;\n"), [])  # the lean windows.h only
        self.assertEqual(one("#include <gp_Pnt.hxx>\ndouble near = 1;\n"), [])  # does not arrive
        self.assertEqual(one("#include <windows.h>\n// near\nconst char* s = \"far\";\ndouble nearest = 1;\n"), [])
        self.assertEqual(one("#include <windows.h>\ndouble near = 1;  // portable-ok: a test\n"), [])

    def test_a_header_is_read_with_its_users(self):
        files = {"src/app/a.h": "struct A { double near; };\n", "src/app/a.cpp": '#include <windows.h>\n#include "a.h"\n'}
        self.assertEqual(look(files), ["src/app/a.h:1 win-macro"])

    def test_min_and_max_only_without_nominmax(self):
        text = "#include <windows.h>\n#include <algorithm>\nint a = std::max(1, 2);\n"
        self.assertEqual(one(text), [])
        self.assertEqual(look({"CMakeLists.txt": "", "tests/a.cpp": text}), ["tests/a.cpp:3 win-macro"])

    def test_raw_strings_in_macros(self):
        self.assertEqual(one('void f() { EXPECT_TRUE(g(R"({"a": "\\"["})", 1)); }\n'), ["1 raw-in-macro"])
        self.assertEqual(one('void f() { QVERIFY(g(R"({"a)" "x")); }\n'), ["1 raw-in-macro"])
        self.assertEqual(one('#define SAY(x) say(#x)\nvoid f() { SAY(R"(")"); }\n'), ["2 raw-in-macro"])
        self.assertEqual(one('void f() { EXPECT_TRUE(g(R"({"a": 1})")); }\n'), [])
        self.assertEqual(one('void f() { EXPECT_TRUE(g(R"({"a": 1})")); }\n', notes=True), ["1 raw-in-macro"])
        self.assertEqual(one('void f() { const auto s = R"(")"; EXPECT_TRUE(g(s)); }\n', notes=True), [])

    def test_a_macro_that_is_a_statement(self):
        self.assertEqual(one("void f() {\n  if (a) told = true, EXPECT_EQ(1, 1);\n}\n"), ["2 macro-in-expression"])
        self.assertEqual(one("void f() {\n  if (a) EXPECT_EQ(1, 1);\n  EXPECT_NO_THROW(g(), EXPECT_EQ(1, 1));\n}\n"), [])

    def test_library_after_17(self):
        self.assertEqual(one("void f() { std::erase_if(v, g); }\n"), ["1 cpp20-lib"])
        self.assertEqual(one("#include <span>\n"), ["1 cpp20-lib"])
        self.assertEqual(one("bool b = s.starts_with(\"a\");\n"), ["1 cpp20-lib"])
        self.assertEqual(one("#include <set>\nbool f(const std::set<int>& s) { return s.contains(1); }\n"), ["2 cpp20-lib"])
        # Qt's, nlohmann's and our own members of the same name
        self.assertEqual(one("bool f(const QSet<int>& s) { return s.contains(1); }\n"), [])
        self.assertEqual(one("#include <nlohmann/json.hpp>\nusing nlohmann::json;\nbool f(const json& s) { return s.contains(\"a\"); }\n"), [])
        self.assertEqual(one("#include <set>\nbool f(const std::set<int>& s);\nbool g(const Region& s) { return s.contains(1); }\n"), [])
        self.assertEqual(one("bool b = text.startsWith(\"a\");\nbool c = format(1);\n"), [])

    def test_language_after_17(self):
        self.assertEqual(one("A a{.x = 1};\n"), ["1 cpp20-lang"])
        self.assertEqual(one("auto f = [=, this] { return 1; };\n"), ["1 cpp20-lang"])
        self.assertEqual(one("void f() { for (int i = 0; int x : v) g(x); }\n"), ["1 cpp20-lang"])
        self.assertEqual(one("void f() { for (int i = a ? 1 : 2; i < 3; ++i) g(i); for (int x : v) g(x); }\n"), [])
        self.assertEqual(one("double a = .5, b = f(.5);\nauto g = [this, a] { return a; };\n"), [])

    def test_includes(self):
        self.assertEqual(one("#include <vector>\nvoid f(std::vector<int>& v) { std::sort(v.begin(), v.end()); }\n"), ["2 missing-include"])
        self.assertEqual(one("#include <gp_Pnt.hxx>\nTopoDS_Vertex v;\n"), ["2 missing-include"])
        self.assertEqual(one("#include <gp_Pnt.hxx>\nclass Bnd_Box;\nvoid f(Bnd_Box& b);\n"), [])
        self.assertEqual(one("#include <TopoDS.hxx>\nTopoDS_Shape s;\n"), [])  # arrives with both OCCT
        self.assertEqual(one("nlohmann::json a;\n"), ["1 missing-include"])
        files = {"src/app/a.h": "#include <algorithm>\n", "src/app/a.cpp": '#include "a.h"\nint a = std::clamp(1, 2, 3);\n'}
        self.assertEqual(look(files), [])  # our own header asks for it

    def test_nlohmann_reach(self):
        files = {"src/core/include/sbr/doc/Modeler.h": '#include "sbr/doc/New.h"\n',
                 "src/core/include/sbr/doc/New.h": "#include <nlohmann/json.hpp>\n"}
        self.assertEqual(look(files), ["src/core/include/sbr/doc/Modeler.h:1 json-reach"])
        test = {"tests/a.cpp": "#include <nlohmann/json.hpp>\n"}
        core = "add_library(core b.cpp)\ntarget_link_libraries(core PRIVATE nlohmann_json::nlohmann_json)\n"
        build = "add_executable(t a.cpp)\ntarget_link_libraries(t PRIVATE core%s)\n"
        self.assertEqual(look({**test, "tests/CMakeLists.txt": core + build % ""}), ["tests/CMakeLists.txt:3 json-reach"])
        self.assertEqual(look({**test, "tests/CMakeLists.txt": core + build % " nlohmann_json::nlohmann_json"}), [])

    def test_ternary_with_nullopt(self):
        text = "#include <optional>\n%s wallType(int a);\nvoid f(bool b) {\n  const auto p = b ? wallType(1) : std::nullopt;\n}\n"
        self.assertEqual(one(text % "Result<Wall>"), ["4 result-ternary"])
        self.assertEqual(one(text % "std::optional<Wall>"), [])

    def test_json(self):
        head = "#include <nlohmann/json.hpp>\nusing nlohmann::json;\njson step(int a);\n"
        self.assertEqual(one(head + "const json a = {step(1)};\n"), ["4 json-brace"])
        self.assertEqual(one(head + "const json a = {step(1), step(2)};\nconst json b = json::array({step(1)});\n"), [])
        self.assertEqual(one(head + 'void f(json j) { for (auto& [k, v] : j.value("a", json::object()).items()) g(k); }\n'), ["4 json-temporary"])
        self.assertEqual(one(head + 'void f(json j) { for (auto& v : j.value("a", json::array())) g(v); }\n'), [])
        # lane winci1: the same with a helper that gives its json back by value (a crash on Windows, passed by luck on Linux)
        ok = "struct H { json ok(const char* c, const json& a = json::object()) { return step(1); } };\n"
        self.assertEqual(one(head + ok + 'void f(H h) { for (const auto& r : h.ok("check").at("results")) g(r); }\n'), ["5 json-temporary"])
        self.assertEqual(one(head + 'void f() { for (const auto& r : step(1)["a"].at("b")) g(r); }\n'), ["4 json-temporary"])
        self.assertEqual(one(head + ok + 'void f(H h) { const json a = h.ok("check"); for (const auto& r : a.at("results")) g(r); }\n'), [])
        self.assertEqual(one(head + ok + 'void f(H h) { for (const auto& r : h.ok("check")) g(r); for (auto& r : h.ok("c").value("a", json::array())) g(r); }\n'), [])
        self.assertEqual(one(head + 'const json& data() { static const json d = step(1); return d; }\nvoid f() { for (auto& r : data().at("a")) g(r); }\n'), [])

    def test_the_rest(self):
        self.assertEqual(one('const char* a = R"(' + "x" * 16381 + ')";\n'), ["1 long-literal"])
        self.assertEqual(one("void f() { try { g(); } catch (const Standard_Failure& e) { h(e.DynamicType()); } }\n"), ["1 occt8-api"])
        self.assertEqual(one("#include <unistd.h>\n"), ["1 posix-only"])
        self.assertEqual(one("#ifndef _WIN32\n#include <unistd.h>\n#endif\n#ifdef _WIN32\nint a;\n#else\nssize_t b;\n#endif\n"), [])

    def test_an_inc_is_read_and_a_file_not_read_is_not_clean(self):  # lane codereview4
        self.assertEqual(look({"src/core/src/a.inc": "#include <unistd.h>\nstd::vector<int> v;\n"}), ["src/core/src/a.inc:1 posix-only"])
        with tempfile.TemporaryDirectory() as folder:
            tool = [sys.executable, "-B", portable_cpp.__file__, "--root", folder]
            self.assertEqual(subprocess.run(tool, capture_output=True).returncode, 2)  # no src, tests, tools
            Path(folder, "src").mkdir()
            Path(folder, "src", "a.cpp").write_text("int a;\n", encoding="utf-8")
            Path(folder, "CMakeLists.txt").write_text(CMAKE, encoding="utf-8")
            self.assertEqual(subprocess.run([*tool, str(Path(folder, "src", "a.cpp"))], capture_output=True).returncode, 0)
            self.assertEqual(subprocess.run([*tool, str(Path(folder, "src", "none.cpp"))], capture_output=True).returncode, 2)


if __name__ == "__main__":
    unittest.main()
