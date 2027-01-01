"""The names of the undo steps (docs/lanes/decided1.md): every name the core and the screen give a step is said in Japanese on the
編集 menu (src/app/StepNames.cpp). A name that would be shown in English is an error. Usage: check_step_names.py <project folder>."""
import glob
import os
import re
import sys

root = sys.argv[1]


def read(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.read()


tables = {}
parts = re.split(r"const std::map[^\n]*>& (\w+)\(\)", read(os.path.join(root, "src/app/StepNames.cpp")))
for i in range(1, len(parts), 2):
    tables[parts[i]] = dict(re.findall(r'\{"([^"]+)",\s*QStringLiteral\("([^"]*)"\)', parts[i + 1]))
whole, verbs, things = tables["wholeNames"], tables["verbs"], tables["things"]


def said(name):  # as stepName
    if name in whole:
        return whole[name]
    if name in things:
        return things[name]
    if " " in name:
        verb, rest = name.split(" ", 1)
        if verb in verbs:
            return things.get(rest, rest) + "の" + verbs[verb]
        if verb in things and rest in things:
            return things[verb] + "の" + things[rest]
    return verbs.get(name, name)


given = re.compile(
    r'(?:commitModified\([^;"]*?,\s*|\.build\(\s*|beginGroup\(\s*|followed<[^>]*>\([^,]*,\s*|asOneOpeningEdit\([^,]*,\s*'
    r'|editSettings\([^;"]*?,\s*|execute\([^;"]*?,\s*)"([^"\n]+)"', re.S)
names = {}
for path in glob.glob(os.path.join(root, "src/core/src/*.cpp")) + glob.glob(os.path.join(root, "src/app/*.cpp")):
    for m in given.finditer(read(path)):
        if not m.group(1).endswith(" "):  # the first half of a name made there
            names.setdefault(m.group(1), set()).add(os.path.basename(path))
wrong = {n: f for n, f in names.items() if re.search("[A-Za-z]{2}", re.sub("SketchUp|AI|IFC", "", said(n)))}
for n in sorted(wrong):
    print("英語のまま：" + n + "（" + "、".join(sorted(wrong[n])) + "）→ src/app/StepNames.cpp")
print("取り消しの名前 %d、英語のまま %d" % (len(names), len(wrong)))
sys.exit(1 if wrong or len(names) < 200 else 0)
