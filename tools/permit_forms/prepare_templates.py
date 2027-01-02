"""Prepare the exact Yokohama Word forms supported by SketchBRep (standard library only)."""

import argparse
import hashlib
import io
from pathlib import Path
from difflib import SequenceMatcher
import re
import struct
import xml.etree.ElementTree as ET
from xml.sax.saxutils import escape, unescape
import zipfile


SECOND = "3f19f0666d8234d41f4cf7740c207d8a567316a019000340298ff95b8a40c7c5"
THIRD = "6cd92ac9e8236af3e3ac13c8d89ef88cc6e1691232724df56e8a2d5a5f6f1b00"
# 横浜市 建築協定等手続状況届出書 第１号様式, 令和7年4月1日から (0025_20250327.docx, taken 2026-12-08 from
# https://www.city.yokohama.lg.jp/business/bunyabetsu/kenchiku/tetsuduki/jorei/422todokede.files/0025_20250327.docx ;
# page 422todokede.html, 最終更新日 2025年4月1日). The first face is the same as 0766_20240329.docx (2024); the second
# face drops the 建築物省エネ法第19条 row (docs/lanes/smallfix7.md).
AGREEMENT = "c559e894f708f9b26f35d307565848b54845307637376f2759df4babf4d13c26"
W = "{http://schemas.openxmlformats.org/wordprocessingml/2006/main}"


def mark(key):
    return "@@SBR_" + key + "@@"


def patch_document(xml, third):
    # Keep the source XML outside the targeted runs byte-for-byte, including compatibility
    # namespaces. The known templates do not nest paragraphs before the last targeted index.
    spans = list(re.finditer(r"<w:p(?:\s[^>]*)?>(?:(?!<w:p(?:\s|>)).)*?</w:p>", xml, re.S))
    edits = {}

    def edit(index, transform):
        edits.setdefault(index, []).append(transform)

    def after(index, label, key):
        def add(text):
            start = text.index(label) + len(label)
            return text[:start] + mark(key) + text[start:]
        edit(index, add)

    def boxes(index, keys):
        def select(text):
            keys_iter = iter(keys)
            result, count = re.subn("□", lambda _: mark("check_" + next(keys_iter)), text)
            assert count == len(keys)
            return result
        edit(index, select)

    def slots(index, keys):
        def insert(text):
            positions = list(re.finditer(r"\( +\)", text))
            for position, key in reversed(list(zip(positions, keys, strict=False))):
                if key:
                    start, end = position.start() + 1, position.end() - 1
                    text = text[:start] + mark(f"slot_{key}__{end - start}") + text[end:]
            assert len(positions) >= len(keys)
            return text
        edit(index, insert)

    def date(index, key):
        edit(index, lambda text: re.sub(r"([ 　]+年[ 　]+月[ 　]+日)$",
                                      lambda m: mark("date_" + key), text, count=1))

    def registration(index, keys):
        def insert(text):
            spaces = list(re.finditer(r"(?<=[（(])[ 　]+(?=[）)])|(?<=登録第)[ 　]+(?=号)", text))
            assert len(spaces) == len(keys), (index, text)
            for region, key in reversed(list(zip(spaces, keys, strict=True))):
                width = sum(2 if char == "　" else 1 for char in region[0])
                text = text[:region.start()] + mark(f"slot_{key}__{width}") + text[region.end():]
            return text
        edit(index, insert)

    contacts = {}
    client_start = 4 if third else 57
    for delta, label, key in [(0, "】", "kana"), (2, "郵便番号】", "postcode"), (3, "住所】", "address")]:
        after(client_start + delta, label, "client_" + key)
    if not third:
        after(61, "電話番号】", "client_phone")
        after(22, "設計者氏名　", "designer_name")
        contacts[214] = "project_name"
    for role, index in zip(("agent", "designer", "supervisor"), (10, 19, 110) if third else (63, 72, 163)):
        registration(index, [role + "_grade", role + "_authority", role + "_number"])
        after(index + 1, "氏名】", role + "_name")
        registration(index + 2, [role + "_office_grade", role + "_office_prefecture", role + "_office_number"])
        contacts[index + 3] = role + "_office"
        for delta, label, key in [(4, "郵便番号】", "postcode"), (5, "所在地】", "address"), (6, "電話番号】", "phone")]:
            after(index + delta, label, role + "_" + key)
    contractor = 146 if third else 199
    after(contractor, "氏名】", "contractor_name")
    contacts[contractor + 2] = "contractor_office"
    for delta, label, key in [(3, "郵便番号】", "postcode"), (4, "所在地】", "address"), (5, "電話番号】", "phone")]:
        after(contractor + delta, label, "contractor_" + key)

    if third:
        after(5, "氏名】", "client")
    else:
        after(18, "申請者氏名　", "client")
        after(58, "氏名】", "client")
        for index, key in zip(range(206, 213), (
                "struct_submitted", "struct_not_yet", "struct_not_required", None,
                "energy_submitted", "energy_not_yet", "energy_not_required")):
            if key:
                boxes(index, [key])

    offset = 60 if third else 0
    for index, label, key in (
        (217, "地名地番】", "address"), (218, "住居表示】", "residence"),
        (223, "地区又は街区】", "other_zones"),
        (225, "幅員】", "road_width"), (226, "部分の長さ】", "frontage"),
        (235, "(1)", "site_area"),
    ):
        after(index - offset, label, key)

    boxes(220 - offset, ["city_inside", "city_urbanization", "city_control", "city_non_divided"])
    boxes(221 - offset, ["city_quasi", "city_outside"])
    boxes(222 - offset, ["fire_fire", "fire_quasi_fire", "fire_none"])
    slots(228 - offset, ["site_area"])
    slots(230 - offset, ["zone", "zone_reserve", "zone_reserve"])
    after(240 - offset, "(区分", "use_code")
    after(240 - offset, ")", "main_use")
    boxes(242 - offset, ["work_" + kind for kind in (
        "new", "extension", "rebuild", "relocation", "use_change", "major_repair", "major_remodel")])
    slots(244 - offset, ["building_area", None, "building_area"])
    slots(246 - offset, ["coverage_area", None, "coverage_area"])
    after(247 - offset, "率】", "coverage_percent")
    slots(249 - offset, ["floor_area", None, "floor_area"])
    ratio_offset = 61 if third else 0
    after(270 - ratio_offset, "面積】", "ratio_floor_area")
    after(271 - ratio_offset, "率】", "floor_percent")
    edit(279 - (61 if third else 0), lambda text: re.sub(r" +造", mark("structure") + "造", text, count=1))
    date(286 - (61 if third else 0), "start_date")
    date(287 - (61 if third else 0), "finish_date")

    for index, label, key in [
        (273, "建築物の数】", "building_count"), (274, "建築物の数】", "building_other"),
    ]:
        after(index - (61 if third else 0), label, key)
    for index, key in [(276, "building_height"), (277, "building_above"), (278, "building_below")]:
        slots(index - (61 if third else 0), [key])

    if not third:
        for index in range(6):
            key = f"detail_floor_{index}"
            edit(358 + index, lambda text, name=key: text.replace("(    階)", "(" + mark("slot_" + name + "_number__4") + "階)", 1))
            slots(358 + index, [key, None, key])
        slots(364, ["detail_floor_total", None, "detail_floor_total"])
        after(299, "番号】", "building_count")
        # docs/294: the fifth face (建築物の階別概要), one per storey: the app repeats the block between the
        # SBR_FIFTH comments for each storey and fills the fifth_* keys of each copy.
        for index, label, key in [(378, "番号】", "fifth_number"), (380, "階】", "fifth_floor"),
                                  (382, "小径】", "fifth_column"), (384, "垂直距離】", "fifth_clear"),
                                  (386, "高さ】", "fifth_storey_height"), (389, "天井の高さ】", "fifth_ceiling")]:
            after(index, label, key)

        def use_slots(row):
            # docs/324: the six rows of 7.用途別床面積 (ｲ..ﾍ); row ｲ keeps the keys it had (docs/294).
            suffix = "" if row == 0 else f"_{row}"
            def transform(text):
                keys = iter([f"fifth_use_code{suffix}", f"fifth_use_name{suffix}", f"fifth_use_area{suffix}"])
                def slot(m):
                    width = 2 * len(m.group(1))
                    return "（" + mark(f"slot_{next(keys)}__{width}") + "）"
                return re.sub("（(\u3000+)）", slot, text, count=3)
            return transform
        for row in range(6):
            edit(394 + row, use_slots(row))
        after(300, "(区分", "detail_use_code")
        after(300, ")", "detail_main_use")
        boxes(306, ["detail_work_" + kind for kind in (
            "new", "extension", "rebuild", "relocation", "use_change", "major_repair", "major_remodel")])
        edit(307, lambda text: re.sub(r" +造", mark("detail_structure") + "造", text, count=1))
        for index, label, key in [
            (331, "階数】", "building_above"), (332, "階数】", "building_below"),
            (336, "高さ】", "building_height"), (337, "高さ】", "building_eaves"),
        ]:
            after(index, label, key)

    insertions = {
        index: '<w:r><w:t xml:space="preserve">' + mark(key) + '</w:t></w:r>'
        for index, key in {
            **contacts, (223 if third else 284): "permissions", (236 if third else 293): "other_matters",
        }.items()
    }
    if third:
        insertions.update({242: "<!--SBR_IMAGE_MAP-->", 261: "<!--SBR_IMAGE_SITE-->"})

    return apply_edits(xml, spans, edits, insertions)


def apply_edits(xml, spans, edits, insertions):
    paragraphs = list(ET.fromstring(xml).iter(W + "p"))
    for index in sorted(edits.keys() | insertions.keys(), reverse=True):
        span = spans[index]
        fragment = span.group()
        runs = list(re.finditer(r"(<w:t(?:\s[^>]*)?>)([^<]*)</w:t>", fragment))
        pieces = [unescape(run[2]) for run in runs]
        original = "".join(pieces)
        assert original == "".join(t.text or "" for t in paragraphs[index].iter(W + "t")), index
        changed = original
        for transform in edits.get(index, []):
            changed = transform(changed)
        if index in edits:
            assert changed != original, index
        # Keep typography of unaffected text by moving only changed characters between runs.
        starts = [0]
        for piece in pieces:
            starts.append(starts[-1] + len(piece))
        for op, a, b, c, d in reversed(SequenceMatcher(None, original, changed, autojunk=False).get_opcodes()):
            if op == "equal":
                continue
            for j in reversed(range(len(pieces))):
                lo, hi = starts[j:j+2]
                if a < hi and lo < b:
                    pieces[j] = pieces[j][:max(0, a - lo)] + pieces[j][min(hi, b) - lo:]
            if c < d:
                j = next(j for j in range(len(pieces)) if a <= starts[j+1])
                pos = a - starts[j]
                pieces[j] = pieces[j][:pos] + changed[c:d] + pieces[j][pos:]
        # Markers must be wholly in one run for replacement in the app.
        assert "".join(pieces) == changed, index
        assert sum(len(re.findall(r"@@SBR_\w+@@", p)) for p in pieces) == changed.count("@@SBR_"), index
        for run, piece in reversed(list(zip(runs, pieces, strict=True))):
            start, end = run.span(2)
            fragment = fragment[:start] + escape(piece) + fragment[end:]
        if index in insertions:
            fragment = fragment[:-6] + insertions[index] + fragment[-6:]
        xml = xml[:span.start()] + fragment + xml[span.end():]
    ET.fromstring(xml)
    return xml


def nested_spans(xml):
    """Paragraph spans in document order (as ElementTree's iter), paragraphs in text boxes included."""
    found, stack, order = {}, [], 0
    for m in re.finditer(r"<w:p(?=[\s>/])[^>]*?(/?)>|</w:p>", xml):
        if m.group(0).startswith("</"):
            start, index = stack.pop()
            found[index] = (start, m.end())
        elif m.group(1) == "/":
            found[order] = (m.start(), m.end())
            order += 1
        else:
            stack.append((m.start(), order))
            order += 1
    return [_Span(xml, *found[i]) for i in range(order)]


class _Span:
    def __init__(self, xml, start, end):
        self._text, self._start, self._end = xml[start:end], start, end

    def group(self):
        return self._text

    def start(self):
        return self._start

    def end(self):
        return self._end


def patch_agreement(xml):
    # 第１号様式 建築協定等手続状況届出書, first face: the site and building items. The applicant
    # and agent blocks (text boxes laid out with spaces) and the second face stay for the person.
    spans = nested_spans(xml)
    edits = {}

    def edit(index, transform):
        edits.setdefault(index, []).append(transform)

    def width(text):
        return sum(2 if char == "　" else 1 for char in text)

    def slot_spaces(index, keys):
        def insert(text):
            regions = list(re.finditer(r"　+", text))
            for region, key in reversed(list(zip(regions, keys, strict=False))):
                if key:
                    text = text[:region.start()] + mark(f"slot_{key}__{width(region[0])}") + text[region.end():]
            return text
        edit(index, insert)

    def boxes(index, keys):
        def select(text):
            keys_iter = iter(keys)
            result, count = re.subn("□", lambda _: mark("check_" + next(keys_iter)), text)
            assert count == len(keys)
            return result
        edit(index, select)

    def before(index, label, key):
        edit(index, lambda text: text.replace(label, mark(key) + label, 1))

    slot_spaces(15, ["agreement_ward"])
    edit(15, lambda text: text + mark("agreement_address_rest"))
    for index, key in [(20, "low"), (21, "residential"), (25, "mid")]:
        boxes(index, ["agreement_zone_" + key])
        slot_spaces(index, ["agreement_zone_" + key + "_number"])
    for index, key in [(22, "neighborhood_commercial"), (23, "quasi_industrial"), (24, "exclusive_industrial"),
                       (26, "quasi_residential"), (27, "commercial"), (28, "industrial")]:
        boxes(index, ["agreement_zone_" + key])
    boxes(32, ["city_control"])
    before(35, "平方メートル", "agreement_site_area")
    boxes(40, ["work_new", "work_extension", "work_rebuild", "work_relocation", "work_use_change"])
    boxes(41, ["work_major_repair", "work_major_remodel"])
    before(44, "平方メートル", "agreement_floor_area")
    before(46, "平方メートル", "agreement_building_area")
    before(49, "メートル", "agreement_height")
    slot_spaces(51, ["building_above", "building_below"])
    boxes(54, ["agreement_yokohama"])
    insertions = {
        37: '<w:r><w:t xml:space="preserve">' + mark("agreement_main_use") + '</w:t></w:r>',
    }
    return apply_edits(xml, spans, edits, insertions)


def patch_agreement_side2(xml):
    """Lane district2: the second face's two rows the 地区計画 input answers (建築協定に関する協議, 都市計画法第58条の２の届出).

    The runs are found by their words (each once in the form), so this works on the original and on a template made
    before it. The other rows of the second face stay for the person."""
    def once(old, new):
        nonlocal xml
        assert xml.count(old) == 1, old
        xml = xml.replace(old, new)

    def nth(old, new, n):
        nonlocal xml
        parts = xml.split(old)
        assert len(parts) > n + 1, old
        xml = old.join(parts[:n + 1]) + new + old.join(parts[n + 1:])

    if mark("check_agreement_consulted_done") in xml:
        return xml
    anchor = "地区計画区域内における行為の届出</w:t>"
    head, tail = xml.split("建築協定に関する協議</w:t>", 1)
    agreement, district = tail.split(anchor, 1)
    # 建築協定に関する協議: 要［□協議済・□協議中］［協定名：］／□不要 (the first 不要 after the heading)
    agreement = agreement.replace("<w:t>要［□協議済</w:t>", "<w:t>要［" + mark("check_agreement_consulted_done") + "協議済</w:t>", 1)
    agreement = agreement.replace("<w:t>□協議中］</w:t>", "<w:t>" + mark("check_agreement_consulted_in_progress") + "協議中］</w:t>", 1)
    agreement = agreement.replace('<w:t xml:space="preserve">[協定名：　</w:t>',
                                  '<w:t xml:space="preserve">[協定名：' + mark("agreement_name") + '</w:t>', 1)
    agreement = agreement.replace("<w:t>□不要</w:t>", "<w:t>" + mark("check_agreement_not_required") + "不要</w:t>", 1)
    # 地区計画区域内における行為の届出: 要［□届出済・□　年　月 届出予定］［地区名：］／□不要
    first, rest = district.split("緑の環境", 1)
    first = first.replace("<w:t>要［□届出済</w:t>", "<w:t>要［" + mark("check_district_notified") + "届出済</w:t>", 1)
    first = first.replace('<w:t xml:space="preserve">　・　□　年　月 届出予定</w:t>',
                          '<w:t xml:space="preserve">　・　' + mark("check_district_planned") + mark("district_planned_month") + ' 届出予定</w:t>', 1)
    first = first.replace('<w:t xml:space="preserve">[地区名：　　　　</w:t>',
                          '<w:t xml:space="preserve">[地区名：' + mark("district_area_name") + '</w:t>', 1)
    first = first.replace("<w:t>□不要</w:t>", "<w:t>" + mark("check_district_not_required") + "不要</w:t>", 1)
    xml = head + "建築協定に関する協議</w:t>" + agreement + anchor + first + "緑の環境" + rest
    for key in ["check_agreement_consulted_done", "check_agreement_consulted_in_progress", "agreement_name",
                "check_agreement_not_required", "check_district_notified", "check_district_planned",
                "district_planned_month", "district_area_name", "check_district_not_required"]:
        assert xml.count(mark(key)) == 1, key
    ET.fromstring(xml)
    return xml


PEOPLE = ["grade", "authority", "number"], ["office_grade", "office_prefecture", "office_number"]
CONSULTED = ["name", "office", "postcode", "address", "phone", "number", "documents"]


def patch_formcheck1(xml, third):
    """Lane formcheck1 (docs/lanes/formcheck1.md): the items that had no mark. On a document patch_document has done (or a
    template made before this lane): paragraphs by their number in document order, each checked by its words."""
    if mark("designer2_name") in xml:
        return xml
    edits = {}
    spans = nested_spans(xml)

    def edit(index, words, transform):
        def checked(text):
            assert words in text, (index, words, text)
            return transform(text)
        edits.setdefault(index, []).append(checked)

    def after(index, words, key):
        edit(index, words, lambda t: t[:t.rindex(words) + len(words)] + mark(key) + t[t.rindex(words) + len(words):])

    def boxes(index, words, keys):
        def select(text):
            assert text.count("□") == len(keys), (index, text)
            rest = iter(keys)
            return re.sub("□", lambda _: mark("check_" + next(rest)), text)
        edit(index, words, select)

    def blanks(index, words, keys, pattern=r"(?<=[（(])[ 　]+(?=[）)])"):
        """The blanks of a line in order, each a slot of its width (None: left blank)."""
        def insert(text):
            found = list(re.finditer(pattern, text))
            assert len(found) == len(keys), (index, len(found), text)
            for m, key in reversed(list(zip(found, keys, strict=True))):
                if key:
                    width = sum(2 if c == "　" else 1 for c in m[0])
                    text = text[:m.start()] + mark(f"slot_{key}__{width}") + text[m.end():]
            return text
        edit(index, words, insert)

    registered = r"(?<=[（(])[ 　]+(?=[）)])|(?<=第)[ 　]+(?=号)"

    def person(start, role, gap):
        """A block of 「その他の設計者・工事監理者」: イ, ロ, ハ, (blank), ニ, ホ, ヘ, ト."""
        blanks(start, "資格】", [f"{role}_{k}" for k in PEOPLE[0]], registered)
        after(start + 1, "氏名】", role + "_name")
        blanks(start + 2, "建築士事務所名】", [f"{role}_{k}" for k in PEOPLE[1]], registered)
        after(start + 2, "号", role + "_office")
        for n, (words, key) in enumerate([("郵便番号】", "postcode"), ("所在地】", "address"), ("電話番号】", "phone"), ("設計図書】", "documents")]):
            after(start + 3 + gap + n, words, f"{role}_{key}")

    def consulted(start, role):
        for n, (words, key) in enumerate(zip(["氏名】", "勤務先】", "郵便番号】", "所在地】", "電話番号】", "登録番号】", "設計図書】"], CONSULTED)):
            after(start + n, words, f"{role}_{key}")

    # 第二面 (the 概要書's 第一面)
    at = ({"designer": 26, "designers": [29, 38, 46], "consulted": [79, 87, 94, 101], "supervisor": 117, "supervisors": [119, 127, 136],
           "license": 147} if third else
          {"designer": 79, "designers": [81, 89, 97], "consulted": [131, 139, 147, 154], "supervisor": 170, "supervisors": [173, 181, 190],
           "license": 200})
    after(at["designer"], "設計図書】", "designer_documents")
    after(at["supervisor"], "設計図書】", "supervisor_documents")
    for n, start in enumerate(at["designers"]):
        person(start, f"designer{n + 2}", 1)
    for n, start in enumerate(at["supervisors"]):
        person(start, f"supervisor{n + 2}", 1)
    for n, start in enumerate(at["consulted"]):
        consulted(start, "consulted" + (str(n + 1) if n else ""))
    blanks(at["license"], "建設業の許可", ["contractor_license_authority", "contractor_license_number"], registered)
    # 第三面 (the 概要書's 第二面): the same lines, 60・61 paragraphs before
    d = 0 if not third else -60
    blanks(232 + d, "(", ["far_limit", None, None, None])
    blanks(234 + d, "(", ["coverage_limit", None, None, None])
    after(237 + d, "数値】", "far_special")
    after(238 + d, "数値】", "coverage_special")
    after(239 + d, "備考】", "site_remarks")

    def three(index, key, other):
        """申請部分 (marked), 申請以外の部分, 合計 (marked with the same figure: now the total of the site)."""
        def change(text):
            text = re.sub(r"\( {15}\)", "(" + mark(f"slot_{other}__15") + ")", text, count=1)
            head, last, tail = text.rpartition(f"@@SBR_slot_{key}__15@@")
            assert last, (index, text)
            return head + mark(f"slot_{key}_all__15") + tail
        edit(index, f"slot_{key}__", change)
    three(244 + d, "building_area", "other_building_area")
    three(249 + d, "floor_area", "other_floor_area")
    parts = {251: "basement_dwelling", 253: "elevator", 255: "common_hall", 257: "garage", 258: "stockpile", 259: "battery",
             261: "generator", 262: "water_tank", 265: "delivery_box", 267: "dwelling", 269: "care"}
    for index, key in parts.items():
        blanks((208 if index == 269 else index - 60) if third else index, "(", ["part_" + key, None, f"part_{key}_all"])
    e = 0 if not third else -61
    blanks(276 + e, "最高の高さ】", ["other_height"])
    blanks(277 + e, "地上", ["other_above"])
    blanks(278 + e, "地下", ["other_below"])
    part = r"(?<=一部)[ 　]+(?=造)"
    blanks(279 + e, "構造】", ["structure_part"], part)
    boxes(280 + e, "特例の適用の有無】", ["slant_special_yes", "slant_special_no"])
    boxes(282 + e, "道路高さ制限不適用", ["slant_kind_road", "slant_kind_neighbor", "slant_kind_north"])
    for n in range(3):
        key = f"process_{n + 1}"
        index = 289 + e + n
        blanks(index, "回）", [key + "_no"], r"(?<=第)[ 　]+(?=回)")
        edit(index, "日", lambda t, key=key: re.sub(r"(?<=回）)[ 　]+年[ 　]+月[ 　]+日", mark("date_" + key), t, count=1))
        blanks(index, "（", [key + "_name"])
    if third:
        boxes(232, "要", ["survey_required", "survey_not_required"])
        boxes(234, "有", ["fire_equipment_yes", "fire_equipment_no"])
        return apply_edits(xml, spans, edits, {})
    # 第一面, 第二面 7・8
    after(13, "指定確認検査機関", "application_to")
    edit(16, "年", lambda t: re.sub(r"[ 　]+年[ 　]+月[ 　]+日", mark("date_application"), t, count=1))
    blanks(206, "申請済", ["struct_submitted_to"])
    blanks(207, "未申請", ["struct_not_yet_to"])
    blanks(210, "提出済", ["energy_submitted_detail"])
    blanks(211, "未提出", ["energy_not_yet_detail"])
    blanks(212, "提出不要", ["energy_not_required_detail"])
    # 第四面
    blanks(307, "構造】", ["detail_structure_part"], part)
    for index, words, key in [
            (309, "有しない場合", "main_structure_fireproof"), (310, "有する場合", "main_structure_fireproof_part"), (311, "第108条の４", "main_structure_r108_4"),
            (312, "準耐火構造", "main_structure_quasi"), (313, "（ロ－１）", "main_structure_ro1"), (314, "（ロ－２）", "main_structure_ro2"),
            (315, "その他", "main_structure_other"), (317, "第109条の5", "article21_27_r109_5"), (318, "ただし書", "article21_27_proviso21"),
            (319, "第109条の７", "article21_27_r109_7"), (320, "第110条", "article21_27_r110"), (321, "その他", "article21_27_other"),
            (322, "適用を受けない", "article21_27_not_applicable"), (324, "耐火建築物", "article61_fireproof"),
            (325, "延焼防止建築物", "article61_fire_prevention"), (326, "準耐火建築物", "article61_quasi_fireproof"),
            (327, "準延焼防止建築物", "article61_quasi_fire_prevention"), (328, "その他", "article61_other"),
            (329, "適用を受けない", "article61_not_applicable"), (352, "イ", "type_rules_i"), (353, "ロ", "type_rules_ro"), (354, "ハ", "type_rules_ha"),
            (420, "特定構造計算基準", "calc_standard_special"), (421, "特定増改築", "calc_standard_special_extension"), (424, "第1項各号", "calc_r81_1"),
            (425, "第1号イ", "calc_r81_2_1_i"), (426, "第1号ロ", "calc_r81_2_1_ro"), (427, "第2号イ", "calc_r81_2_2_i"), (428, "第3項", "calc_r81_3"),
            (433, "認定を受けたプログラム", "calc_program_certified"), (435, "その他のプログラム", "calc_program_other")]:
        boxes(index, words, [key])
    for index, words, key in [
            (333, "階の数】", "rooftop_storeys"), (334, "階の数】", "cellar_storeys"), (338, "種類】", "services"), (355, "認証番号】", "certified_parts"),
            (365, "屋根】", "roof_spec"), (366, "外壁】", "wall_spec"), (367, "軒裏】", "eave_spec"), (368, "高さ】", "floor_height"),
            (369, "種類】", "toilet_kind"), (370, "事項】", "building_matters"), (371, "備考】", "building_remarks"),
            (401, "事項】", "storey_matters"), (409, "番号】", "building_count"), (431, "名称】", "calc_program")]:
        after(index, words, key)
    boxes(340, "審査の特例", ["exception_yes", "exception_no"])
    boxes(347, "確認の特例", ["article6_4_yes", "article6_4_no"])
    blanks(349, "号", ["article6_4_item"], r"(?<=第)[ 　]+(?=号)")
    blanks(350, "号", ["type_approval"], r"(?<=第)[ 　]+(?=号)")
    boxes(390, "特定天井】", ["special_ceiling_yes", "special_ceiling_no"])
    blanks(434, "大臣認定番号", ["calc_program_number"], r"(?<=番号)[ 　]+(?=）)")
    return apply_edits(xml, spans, edits, {})


def add_side2(path):
    """Lane district2: the second face's marks added to an agreement template made before them (in place)."""
    repack(path, patch_agreement_side2)


def add_formcheck1(folder):
    """Lane formcheck1: the marks added to the second/third templates made before the lane (in place)."""
    repack(folder / "second.sbrform", lambda xml: patch_formcheck1(xml, False))
    repack(folder / "third.sbrform", lambda xml: patch_formcheck1(xml, True))


def repack(path, patch):
    data = path.read_bytes()
    count = struct.unpack_from("<I", data, 0)[0]
    offset, entries = 4, []
    for _ in range(count):
        name_size, data_size = struct.unpack_from("<HI", data, offset)
        offset += 6
        name = data[offset:offset + name_size]
        offset += name_size
        body = data[offset:offset + data_size]
        offset += data_size
        if name == b"word/document.xml":
            body = patch(body.decode("utf-8")).encode("utf-8")
        entries.append((name, body))
    assert offset == len(data)
    with path.open("wb") as out:
        out.write(struct.pack("<I", len(entries)))
        for name, body in entries:
            out.write(struct.pack("<HI", len(name), len(body)))
            out.write(name)
            out.write(body)


def wrap_fifth(xml):
    """Comments around the fifth face (from its page break to before the sixth face)."""
    spans = nested_spans(xml)
    def text(span):
        return "".join(unescape(t) for t in re.findall(r"<w:t(?:\s[^>]*)?>([^<]*)</w:t>", span.group()))
    start = next(s for s in spans if text(s) == "（第五面）")
    end = next(s for s in spans if text(s) == "（第六面）")
    return (xml[:start.start()] + "<!--SBR_FIFTH_BEGIN-->" + xml[start.start():end.start()] +
            "<!--SBR_FIFTH_END-->" + xml[end.start():])


def prepare(source, target, third, agreement=False):
    original = source.read_bytes()
    assert hashlib.sha256(original).hexdigest() == (AGREEMENT if agreement else THIRD if third else SECOND), source
    with zipfile.ZipFile(io.BytesIO(original)) as archive:
        entries = {}
        for name in archive.namelist():
            data = archive.read(name)
            if name == "word/document.xml":
                xml = data.decode("utf-8")
                xml = patch_agreement_side2(patch_agreement(xml)) if agreement else patch_document(xml, third)
                if not agreement:
                    xml = patch_formcheck1(xml, third)
                if not agreement and not third:
                    xml = wrap_fifth(xml)
                data = xml.encode("utf-8")
            if third and name == "word/_rels/document.xml.rels":
                data = data.replace(b"</Relationships>", b"<!--SBR_RELS--></Relationships>")
            if third and name == "[Content_Types].xml":
                data = data.replace(b"</Types>", b'<Default Extension="png" ContentType="image/png"/></Types>')
            entries[name.encode("ascii")] = data
    # Simple embedded container: entry count, then lengths, name and original contents.
    with target.open("wb") as out:
        out.write(struct.pack("<I", len(entries)))
        for name, data in entries.items():
            out.write(struct.pack("<HI", len(name), len(data)))
            out.write(name)
            out.write(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("second", type=Path, nargs="?")
    parser.add_argument("third", type=Path, nargs="?")
    parser.add_argument("output", type=Path, nargs="?")
    parser.add_argument("--agreement", type=Path, help="0025_20250327.docx (建築協定等手続状況届出書、令和7年4月1日からの様式)")
    parser.add_argument("--add-side2", type=Path, help="an agreement.sbrform made before the second face's marks (lane district2)")
    parser.add_argument("--add-formcheck1", type=Path, help="the folder of second/third.sbrform made before lane formcheck1")
    args = parser.parse_args()
    if args.add_formcheck1:
        add_formcheck1(args.add_formcheck1)
        return
    if args.add_side2:
        add_side2(args.add_side2)
        return
    args.output.mkdir(parents=True, exist_ok=True)
    prepare(args.second, args.output / "second.sbrform", False)
    prepare(args.third, args.output / "third.sbrform", True)
    if args.agreement:
        prepare(args.agreement, args.output / "agreement.sbrform", False, agreement=True)


if __name__ == "__main__":
    main()
