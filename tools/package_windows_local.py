"""Package an already-built Windows app with a verified portable runtime.

Run the build first in an MSVC developer environment. The runtime is an
existing approved portable folder with RUNTIME_MANIFEST.json and licenses/.
This checks packaging; it does not certify a CI run or a clean Windows install.
CI makes its ZIP with the same script (--ci-run), from a runtime of its own (tools/ci/windows_runtime.py).
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import zipfile


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def say_no_sketchup(stage):
    """A ZIP without the SketchUp SDK's DLLs says so where the user looks first, and names no licence of theirs."""
    start = stage / "00_START_HERE.md"
    text = start.read_text(encoding="utf-8")
    mark = "## 早期アクセス版について"
    if mark not in text:
        raise ValueError(f"{start.name}: no place for the word on SketchUp files ({mark})")
    start.write_text(text.replace(mark, (
        "## この版は SketchUp（.skp）を読み書きしません\n\n"
        "SketchUp の部品（Trimble 社の SketchUp SDK）を入れていない版です。読み込み・書き出しの種類の一覧に `.skp` は出ません。"
        "ほかの機能は変わりません。SketchUp とのやり取りには Collada（`.dae`）が使えます。\n\n") + mark, 1), encoding="utf-8")
    notices = stage / "THIRD_PARTY_NOTICES.md"
    lines = notices.read_text(encoding="utf-8").splitlines(keepends=True)
    notices.write_text("".join(line for line in lines if not line.startswith("| SketchUp SDK")), encoding="utf-8")


def package(args):
    repo = Path(__file__).resolve().parents[1]
    runtime, stage, output = args.runtime.resolve(), args.stage.resolve(), args.output.resolve()
    if stage.exists() or output.exists():
        raise ValueError("Use a new stage directory and ZIP name; existing deliveries are preserved")
    commit = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=repo, text=True).strip()
    manifest = json.loads((runtime / "RUNTIME_MANIFEST.json").read_text(encoding="utf-8"))
    for row in manifest:
        if sha256(runtime / row["file"]) != row["sha256"]:
            raise ValueError(f"Runtime hash mismatch: {row['file']}")
    listed = {row["file"].replace("\\", "/").lower() for row in manifest}
    unlisted = [f.relative_to(runtime).as_posix() for f in runtime.rglob("*")
                if f.suffix.lower() == ".dll" and f.relative_to(runtime).as_posix().lower() not in listed]
    if unlisted:
        raise ValueError(f"Runtime DLLs absent from manifest: {unlisted}")
    for name in ["occt", "qt6-main", "opennurbs"]:
        if not any((runtime / "licenses" / name).rglob("*")):
            raise ValueError(f"Missing library license: {name}")
    shutil.copytree(runtime, stage)
    # docs/182: the SketchUp SDK's DLLs next to the programs (the owner's decision, 2026-11-18;
    # never in Git), and the VC runtime piece they need when the runtime lacks it.
    sketchup = []
    if args.sketchup_sdk:
        folder = args.sketchup_sdk / "binaries" / "sketchup" / "x64"
        for name in ["SketchUpAPI.dll", "SketchUpCommonPreferences.dll"]:
            if not (folder / name).is_file():
                raise ValueError(f"SketchUp SDK DLL missing: {folder / name}")
            shutil.copy2(folder / name, stage / name)
            sketchup.append({"file": name, "sha256": sha256(stage / name)})
        for name in args.vc_extra or []:
            source = Path(name)
            if not (stage / source.name).is_file():
                shutil.copy2(source, stage / source.name)
                sketchup.append({"file": source.name, "sha256": sha256(stage / source.name)})
        # docs/185: the LayOut part (about 150 MB) is not carried (the owner's decision, 2026-11-18):
        # LayOut export works where the SDK is (SBR_SKETCHUP_SDK or the build's SDK folder).
        notice = stage / "licenses" / "sketchup-sdk"
        notice.mkdir(parents=True, exist_ok=True)
        (notice / "README.md").write_text(
            "# SketchUp SDK\n\n"
            "SketchUpAPI.dll and SketchUpCommonPreferences.dll are parts of the SketchUp SDK by Trimble Inc.,\n"
            "used here to read and write SketchUp (.skp) files. They are subject to the Trimble Developer Terms:\n"
            "https://www.trimble.com/legal/developer-terms\n\n"
            "SketchUp is a trademark of Trimble Inc. SketchBRep is not made or endorsed by Trimble.\n",
            encoding="utf-8")
    # docs/233: the Qt TLS plugin (Windows Schannel; no OpenSSL) so the app can fetch 国土地理院's map
    # tiles over HTTPS. Part of Qt (its license is shipped with the runtime).
    qt_plugins = []
    for name in args.qt_plugin or []:
        source = Path(name)
        if not source.is_file():
            raise ValueError(f"Qt plugin missing: {source}")
        target = stage / source.parent.name / source.name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, target)
        qt_plugins.append({"file": f"{source.parent.name}/{source.name}", "sha256": sha256(target)})
    binaries = {}
    for name, folder in {"SketchBRep.exe": "src/app", "sbr_cli.exe": "tools/cli",
                         "sbr_mcp.exe": "tools/mcp", "sbr_phase0.exe": "tools/phase0"}.items():
        source = args.build / folder / name
        shutil.copy2(source, stage / name)
        binaries[name] = sha256(stage / name)
        if binaries[name] != sha256(source):
            raise ValueError(f"Binary copy mismatch: {name}")
    # docs/lanes/sash.md: the sash catalog (values read from LIXIL's public sheets by the wood-sash-library) is a data
    # folder beside the program, not built in: for the owner's own use; left out (delete sash\) when giving it to others.
    sash = []
    for source in sorted((repo / "assets" / "sash").glob("*.json")):
        target = stage / "sash" / source.name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, target)
        sash.append({"file": f"sash/{source.name}", "sha256": sha256(target)})
    if sash:
        (stage / "sash" / "README.md").write_text(
            "# サッシのカタログ（sash）\n\n"
            "LIXIL の木造用サッシの値（カタログ・性能の資料 RWG・防火設備の大臣認定の一覧から wood-sash-library が読み取った値と出典）。\n"
            "SketchBRep はこのフォルダを読み、開口に製品を入れます（サッシ製品・サッシを選ぶ）。\n"
            "オーナー自身が使うための物です。人に配る時は、このフォルダ（sash）を消してから渡してください\n"
            "（無くても SketchBRep は動き、サッシの製品が選べないだけです）。\n", encoding="utf-8")
    # docs/lanes/fixtures.md: the sanitary fixtures' catalog (values read from LIXIL's public catalogs), the same way:
    # a data folder fixtures beside the program, deleted when giving it to others.
    fixtures = []
    for source in sorted((repo / "assets" / "fixtures").glob("*.json")):
        target = stage / "fixtures" / source.name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, target)
        fixtures.append({"file": f"fixtures/{source.name}", "sha256": sha256(target)})
    if fixtures:
        (stage / "fixtures" / "README.md").write_text(
            "# 衛生器具のカタログ（fixtures）\n\n"
            "LIXIL のユニットバス・便器・洗面化粧台・キッチン・洗濯機パンの寸法（公開のカタログから読み取った値と出典）。\n"
            "SketchBRep はこのフォルダを読み、水回りの器具をサイズで選んで置きます（ツールバーの「水回り」）。\n"
            "オーナー自身が使うための物です。人に配る時は、このフォルダ（fixtures）を消してから渡してください\n"
            "（無くても SketchBRep は動き、水回りの器具が選べないだけです）。\n", encoding="utf-8")
    (stage / "manual").mkdir(exist_ok=True)
    for doc in sorted((repo / "docs").glob("*.md")):
        shutil.copy2(doc, stage / "manual" / doc.name)
    shutil.copytree(repo / "docs" / "validation", stage / "manual" / "validation", dirs_exist_ok=True)
    # docs/lanes/guide2.md: the guide with its pictures, and the house its first 15 minutes open (00_START_HERE.md names both).
    shutil.copytree(repo / "docs" / "guide", stage / "manual" / "guide", dirs_exist_ok=True)
    (stage / "examples").mkdir(exist_ok=True)
    shutil.copy2(repo / "examples" / "example_h.sbr", stage / "examples" / "練習用_例題H.sbr")
    for doc in ["00_START_HERE.md", "EULA.md", "THIRD_PARTY_NOTICES.md"]:
        shutil.copy2(repo / "packaging" / doc, stage / doc)
    if not (stage / "SketchUpAPI.dll").is_file():
        say_no_sketchup(stage)
    # Use the shipped plugins even on a developer PC with Qt installed.
    (stage / "qt.conf").write_text("[Paths]\nPrefix=.\nPlugins=.\n", encoding="ascii")
    if args.ci_run:
        (stage / "CI_BUILD.md").write_text(
            f"# Windows 自動組み立て版\n\n実装コミット: {commit}\n組み立ての実行: {args.ci_run}\n\n"
            "ZIPをすべて展開し、SketchBRep.exeを起動してください。\n"
            "GitHub の機械が組み立てた版です。試験の結果は、上の実行のページにあります（ZIP は試験が落ちても残ります）。\n"
            "人による実機操作の確認を示すものではありません。\n", encoding="utf-8")
    else:
        (stage / "LOCAL_BUILD.md").write_text(
            f"# Windows ローカル更新版\n\n実装コミット: {commit}\n\n"
            "ZIPをすべて展開し、SketchBRep.exeを起動してください。\n"
            "変更と操作方法は manual/ の更新記録、検証は manual/validation を参照してください。\n"
            "ローカル検証版です。CI・人による実機操作の確認を示すものではありません。\n"
            "インストーラーは含みません。\n", encoding="utf-8")
    checked = 0
    for binary in sorted(stage.rglob("*")):
        if binary.suffix.lower() not in {".exe", ".dll"}:
            continue
        dump = subprocess.check_output([str(args.dumpbin), "/nologo", "/dependents", str(binary)],
                                       text=True, encoding="utf-8", errors="replace")
        checked += 1
        for line in dump.splitlines():
            match = re.fullmatch(r"\s+(\S+\.dll)\s*", line, re.IGNORECASE)
            if not match:
                continue
            dep = match[1]
            if dep.lower().startswith(("api-ms-win-", "ext-ms-")):
                continue
            bundled = (stage / dep).is_file() or (binary.parent / dep).is_file()
            runtime_dll = dep.lower().startswith(("msvcp", "vcruntime", "concrt", "vcomp"))
            system = (Path(os.environ["WINDIR"]) / "System32" / dep).is_file()
            if not bundled and (runtime_dll or not system):
                raise ValueError(f"Unresolved dependency: {binary.name} -> {dep}")
    record = {"code_commit": commit, "kind": "ci-windows-portable" if args.ci_run else "local-windows-portable",
              "ci_run": args.ci_run,
              "runtime_dlls_verified": len(manifest), "binary_dependencies_checked": checked, "sketchup_sdk": sketchup, "qt_plugins": qt_plugins,
              "executables_sha256": binaries, "sash_catalog": sash, "fixture_catalog": fixtures, "ci_verified": False, "human_windows_verified": False}
    (stage / "BUILD_INFO.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for file in sorted(stage.rglob("*")):
            if file.is_file():
                archive.write(file, "SketchBRep/" + file.relative_to(stage).as_posix())
    with zipfile.ZipFile(output) as archive:
        if archive.testzip() is not None:
            raise ValueError("ZIP integrity check failed")
    digest = sha256(output)
    output.with_suffix(".zip.sha256").write_text(f"{digest}  {output.name}\n", encoding="ascii")
    print(json.dumps({**record, "zip": output.name, "bytes": output.stat().st_size, "sha256": digest}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runtime", type=Path, required=True)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--stage", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--dumpbin", type=Path, required=True)
    parser.add_argument("--sketchup-sdk", type=Path, help="SketchUp SDK folder: its DLLs go into the ZIP (docs/182)")
    parser.add_argument("--vc-extra", nargs="*", help="VC runtime DLLs the SDK's DLLs need, when the runtime lacks them")
    parser.add_argument("--qt-plugin", nargs="*", help="Qt plugin DLLs to add in their folder (docs/233: tls/qschannelbackend.dll)")
    parser.add_argument("--ci-run", help="CI only: the address of the run that made this ZIP")
    package(parser.parse_args())
