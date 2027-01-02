"""家 E・F（レーン houses7）の台本の書き出し：<家>_calls.json をこのフォルダ（か、書いた先）へ。"""
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "houses6"))
from common import call  # noqa: E402


def write(name, calls):
    calls = calls + [call("save", {"path": "{" + name + "}", "replace": True})]
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).with_name(name + "_calls.json")
    out.write_text(json.dumps(calls, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(out, len(calls))


WHO = {"name": "架空 花子", "grade": "second", "authority": "架空県知事", "number": "架空-0001", "office": "架空設計事務所", "office_grade": "second",
       "office_prefecture": "架空県", "office_number": "架空-0002", "postcode": "000-0000", "address": "架空県架空市架空町1-1", "phone": "000-0000-0000"}
# 申請書の欄（どちらの家も同じ架空の値。houses6/house_c.py と同じ考え）
FORM = {**{f"form_{who}_{k}": v for who in ("designer", "supervisor") for k, v in WHO.items()},
        "form_designer_documents": "設計図書一式", "form_supervisor_documents": "設計図書一式", "form_client_kana": "カクウ タロウ",
        "form_client_postcode": "000-0000", "form_client_address": "架空県架空市架空町2-2", "form_client_phone": "000-0000-0000",
        "form_application_to": "架空確認検査機関", "form_building_article6_4": "no", "form_periodic_survey": "not_required",
        "form_periodic_fire_equipment": "no", "form_building_toilet": "flush", "form_building_special_ceiling": "no", "form_slant_exception": "no"}
