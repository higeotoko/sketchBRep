// Lane smoke2 (docs/lanes/smoke2.md): 排煙上の無窓居室 (令第116条の2第1項第二号・令和7年国交告第992号), the 排煙設備 it
// calls for (令第126条の2) with 平成12年建設省告示第1436号 第三号イ, and 令第128条の3の2 (内装). See SmokeWindowless.h.
#include "sbr/doc/SmokeWindowless.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/OpeningTop.h"  // docs/lanes/slopewin1.md
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
namespace {

std::string m2(double mm2) {
  char text[48];
  std::snprintf(text, sizeof text, "%.2f m²", mm2 / 1e6);
  return text;
}
std::string mm(double v) {
  const long long n = std::llround(v);
  std::string digits = std::to_string(n < 0 ? -n : n);
  for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<std::size_t>(i), ",");
  return (n < 0 ? "-" : "") + digits;
}
std::string ratioText(double r) {
  char text[32];
  std::snprintf(text, sizeof text, "%.2f", r);
  return text;
}

// 令和7年国交告第992号 (MLIT 001967177.pdf, 2026-12-21): 「一　二・六メートル以下の場合　天井から下方八十センチメートル以内の
// 距離にある部分　二　二・六メートルを超える場合　床面からの高さが一・八メートル以上の部分」 (天井のない場合は屋根).
constexpr double kBandCeiling = 2600.0, kBandDepth = 800.0, kBandFloor = 1800.0;
constexpr const char* kSourceRei = "施行令は e-Gov 法令検索（法令 API、令和8年政令第355号まで・2026-11-24 施行版）で 2026-12-21 に確認";
constexpr const char* kSource992 = "令和7年国土交通省告示第992号（令和7年10月31日、令和7年11月1日施行。MLIT の告示の写し）で 2026-12-21 に確認";
constexpr const char* kSource1436 =
    "平成12年建設省告示第1436号（MLIT の告示の写し・平成27年改正まで）に、令和6年国交告第221号 第十条（イは改めていない）と令和7年国交告第998号 "
    "第二条（旧第三号を削り、旧第四号を第三号に繰り上げた）を当てて 2026-12-21 に確認";

// Lane lawsafe1: the band of one room, mm from its own floor; `known` false when its ceiling does not tell it.
struct Band {
  bool known = false;
  double low = 0, high = 0;
};
Band bandOf(const RoomRow& r) {
  if (r.ceilingHeight <= 0 || (r.noCeiling && !r.ceilingSloped) || (r.ceilingSloped && r.ceilingLowest <= kBandCeiling + 1e-6)) return {};
  if (!r.ceilingSloped && r.ceilingHeight <= kBandCeiling + 1e-6) return {true, r.ceilingHeight - kBandDepth, r.ceilingHeight};
  return {true, kBandFloor, r.ceilingSloped ? r.ceilingHighest : r.ceilingHeight};
}

// The part of an opening that opens, from what is kept on it; below 0 with `input` when it cannot be told.
void readOpenable(const OpeningRow& o, SmokeOpening& s) {
  // Lane lawsafe1: a FIX product opens nowhere, whatever ratio was given for the window before it.
  if (o.smokeRatio >= 0 && o.sashWay.rfind("FIX", 0) != 0) {
    s.ratio = o.smokeRatio;
    s.how = "入れた割合 " + ratioText(o.smokeRatio) + "（根拠：" + o.smokeBasis + "）";
    return;
  }
  const std::string& t = o.fittingType;
  const std::string tool = "（AI では set_opening_smoke で割合と根拠）";
  if (o.kind == "opening") {
    if (o.noFitting) {
      s.ratio = 1.0;
      s.how = "建具の無い開口（建具なしと決めた）：全部が開放できる";
    } else {
      s.input = "建具（set_opening_fittings）か、建具の無い開口と決めること（set_opening_no_fitting）";
      s.how = "建具が決まっていない";
    }
  } else if (t == "swing_single" || t == "swing_double" || t == "swing_unequal") {
    s.ratio = 1.0;
    s.how = "開き戸・開き窓：戸が開いて全部が開放できる";
  } else if (t == "sliding_single" || t == "sliding_double") {
    s.ratio = 0.5;
    s.how = std::string(t == "sliding_double" ? "引違い" : "片引き") + "：戸が重なって開くのは幅の半分";
  } else if (t == "sliding_bi") {
    s.input = "両引きの開く幅（製品で変わる）の割合" + tool;
    s.how = "両引き：開く幅が製品で変わる";
  } else if (t == "folding") {
    s.input = "折れ戸のたたんだ戸の残りを引いた割合" + tool;
    s.how = "折れ戸：たたんだ戸が残る幅が製品で変わる";
  } else if (t == "shutter" || t == "sliding_pocket" || t == "sliding_triple" || t == "hatch") {  // lane fittings1
    const std::string name = t == "shutter" ? "シャッター" : t == "hatch" ? "点検口" : t == "sliding_pocket" ? "引込み戸" : "3枚引き戸";
    s.input = name + "の開く部分の割合" + tool;
    s.how = name + "：数え方が条文に無い（令第116条の2は「開放できる部分」とだけ書く）";
  } else if (t == "projected") {
    s.input = "メーカーの開き角度と、それで数える割合" + tool;
    s.how = "すべり出し窓：開く角度で開放できる部分が変わる";
  } else if (o.sashWay.rfind("FIX", 0) == 0) {
    s.ratio = 0.0;
    s.how = o.sashWay + "：開放できる部分は無い";
  } else if (o.sashWay.rfind("上げ下げ", 0) == 0) {
    s.input = "上げ下げ窓の開く障子の位置と割合" + tool;
    s.how = o.sashWay + "：開く障子が帯の中か製品で変わる";
  } else if (!o.sashWay.empty()) {
    s.input = "開き方（" + o.sashWay + "）の割合" + tool;
    s.how = o.sashWay;
  } else {
    s.input = "窓の開き方（FIX・上げ下げ・すべり出しなど。製品を選ぶ set_opening_sash か建具 set_opening_fittings）、または割合" + tool;
    s.how = "「窓」：開き方が決まっていない";
  }
}

SmokeReview reviewMade(const Document& document) {
  SmokeReview out;
  const RoomOpeningInputs inputs = roomOpeningInputs(document);
  const auto habitable = [](const RoomRow& r) { return r.daylightKind == "dwelling" || r.daylightKind == "other"; };
  // 告示1436号 第三号イ: 「階数が二以下で、延べ面積が二百平方メートル以下の住宅又は床面積の合計が二百平方メートル以下の長屋の
  // 住戸の居室で、当該居室の床面積の二十分の一以上の換気上有効な窓その他の開口部を有するもの」.
  const auto outline = projectOutline(document);
  const auto useIt = outline.find("main_use");
  const std::string use = useIt == outline.end() ? std::string() : useIt->second;
  const bool house = use.find("住宅") != std::string::npos && use.find("長屋") == std::string::npos &&
                     use.find("共同") == std::string::npos;
  const std::size_t storeys = buildingStoreys(document).size();  // lane lawaudit1
  const AreaTable areas = areaTable(document);
  const double total = areas.legalTotal;
  std::map<ObjectId, const RoomOpeningInput*> byId;
  for (const RoomOpeningInput& e : inputs.rooms) byId[e.room.id] = &e;

  for (const RoomOpeningInput& entry : inputs.rooms) {
    const RoomRow& r = entry.room;
    if (!habitable(r)) continue;
    SmokeRoom room;
    room.id = r.id;
    room.name = r.name;
    room.level = r.level;
    // 令116条の2第2項: 「ふすま、障子その他随時開放することができるもので仕切られた二室は、前項の規定の適用については、一室とみなす。」
    // The rooms joined for 法28条4項 (set_room_ventilation joined_with) are taken as such two rooms.
    std::vector<const RoomOpeningInput*> parts{&entry};
    if (!r.joinedWith.empty())
      if (const auto it = byId.find(r.joinedWith); it != byId.end() && it->second->room.joinedWith == r.id) {  // lane lawsafe1
        parts.push_back(it->second);
        room.joined.push_back(it->second->room.name);
      }
    // Lane refbuild2: the rooms no wall parts from it (a room_line only) are the same room.
    bool counted = true;
    for (const RoomInfo& info : Modeler::roomsIn(document)) {
      if (info.id != r.id) continue;
      if (info.openUnnamed) counted = false;
      for (const auto& to : info.openTo)
        if (const auto it = byId.find(to.id); it != byId.end() && std::find(parts.begin(), parts.end(), it->second) == parts.end()) {
          parts.push_back(it->second);
          room.joined.push_back(it->second->room.name);
        }
    }
    for (const RoomOpeningInput* p : parts) {
      room.floor += p->room.centreArea;
      counted &= p->room.counted;
    }
    room.required = room.floor / 50.0;
    room.ceiling = r.ceilingHeight;
    std::vector<std::string> unknownWhy;
    // The band (告示992号) from the room's ceiling height above its floor.
    bool bandKnown = false;
    if (r.ceilingHeight <= 0) {
      unknownWhy.push_back("天井高が入っていない（帯を決められない）");
    } else if (r.noCeiling && !r.ceilingSloped) {
      unknownWhy.push_back("天井が無い（屋根までの高さで帯を決める。屋根の下の高さが求まっていない）");
    } else if (r.ceilingSloped && r.ceilingLowest <= kBandCeiling + 1e-6) {
      unknownWhy.push_back("勾配天井で、低い所が 2.6 m 以下（壁の所ごとの天井の高さで帯が変わる。平均 " + mm(r.ceilingHeight) +
                           " mm・" + mm(r.ceilingLowest) + "〜" + mm(r.ceilingHighest) + " mm）");
    } else {
      bandKnown = true;
      const double h = r.ceilingSloped ? r.ceilingLowest : r.ceilingHeight;
      if (!r.ceilingSloped && h <= kBandCeiling + 1e-6) {
        room.bandLow = h - kBandDepth;
        room.bandHigh = h;
        room.band = "天井高 " + mm(h) + " mm（2.6 m 以下）：天井から下方 80 cm 以内（床から " + mm(room.bandLow) + "〜" + mm(room.bandHigh) + " mm）";
      } else {
        room.bandLow = kBandFloor;
        room.bandHigh = r.ceilingSloped ? r.ceilingHighest : h;
        room.band = std::string(r.ceilingSloped ? "勾配天井（低い所 " + mm(r.ceilingLowest) + " mm も 2.6 m 超）" : "天井高 " + mm(h) + " mm（2.6 m 超）") +
                    "：床面から 1.8 m 以上（床から " + mm(room.bandLow) + " mm〜）";
      }
    }
    std::vector<std::string> missing;
    std::string offsets;
    for (const RoomOpeningInput* p : parts) {
      // Lane lawsafe1: from the room's own floor, and by its own ceiling (the band of the room joined to it may be another).
      const double floorZ = p->room.at.Z() + p->room.floorOffset.value_or(0.0);
      if (std::abs(p->room.floorOffset.value_or(0.0)) > 0.5)
        offsets += (offsets.empty() ? "" : "、") + p->room.name + " " + (*p->room.floorOffset > 0 ? "+" : "") + mm(*p->room.floorOffset) + " mm";
      const Band band = p == &entry ? Band{bandKnown, room.bandLow, room.bandHigh} : bandOf(p->room);
      if (bandKnown && !band.known && !p->openingIndices.empty())
        missing.push_back(p->room.name + "（一続きの室）：天井高（帯を決められない）");
      for (const std::size_t i : p->openingIndices) {
        if (i >= inputs.openings.size()) continue;
        const OpeningRow& o = inputs.openings[i];
        SmokeOpening s;
        s.mark = o.mark.empty() ? o.openingId : o.mark;
        s.openingId = o.openingId;
        s.host = o.host;
        s.hostName = o.hostName;
        s.index = o.index;
        s.fitting = o.fitting;
        const OpeningShape clear = o.clearShape();  // docs/lanes/codereview18.md: inside the sash's frame
        s.width = clear.width;
        s.bottom = o.bottom + o.frameFoot - floorZ;
        s.top = s.bottom + clear.height;
        // Lane slopewin1: of an opening whose top is not level, its area in the band over its width (a rectangle's: the height).
        if (band.known)
          s.inBand = clear.raked() ? clear.areaBetween(band.low - s.bottom, band.high - s.bottom) / std::max(clear.width, 1.0)
                                       : std::max(0.0, std::min(s.top, band.high) - std::max(s.bottom, band.low));
        if (band.known && s.inBand <= 1e-6) {
          s.ratio = 0.0;
          s.how = "帯の外（床から " + mm(s.bottom) + "〜" + mm(s.top) + " mm）";
        } else {
          readOpenable(o, s);
          if (s.ratio < 0 && band.known) missing.push_back(s.mark + "：" + s.input);
        }
        if (s.ratio >= 0) s.area = s.width * s.inBand * s.ratio;
        // Lane slopewin1: the halves of a sliding pair differ under a top edge that is not level: the smaller one.
        if (s.ratio > 0 && clear.raked() && o.fitting.rfind("引違い", 0) == 0) {
          s.area = std::min(s.area, smallerHalfBetween(clear, band.low - s.bottom, band.high - s.bottom));
          s.how += (s.how.empty() ? "" : "。") + std::string("上の辺が傾くので、小さい側の障子の分で数えた（この形で開くかは製品で確かめる）");
        }
        room.area += s.area;
        room.openings.push_back(std::move(s));
      }
    }
    // 令116条の2第1項第二号: 「…の面積の合計が、当該居室の床面積の五十分の一…以上のもの」 has windows; a room without is 無窓.
    const std::string counts = "帯の中の開放できる部分 " + m2(room.area) + "／床面積の 1/50 " + m2(room.required);
    if (!counted || room.floor <= 0) {
      room.state = "未判定";
      room.reason = "室の範囲が閉じていない（床面積を出せない）";
    } else if (!bandKnown) {
      room.state = "未判定";
      std::string why;
      for (const auto& w : unknownWhy) why += (why.empty() ? "" : "、") + w;
      room.reason = why;
    } else if (room.area >= room.required - 1e-6) {
      room.state = "無窓でない";
      room.reason = counts + "（1/50 以上）";
    } else if (!missing.empty()) {
      room.state = "未判定";
      std::string why;
      for (const auto& w : missing) why += (why.empty() ? "" : "／") + w;
      room.reason = counts + "。分からない開口：" + why;
    } else {
      room.state = "無窓";
      room.reason = counts + "（1/50 未満）";
    }
    if (!offsets.empty())
      room.reason += "。床の高さが階と違う室（" + offsets + "）は、天井高を室の床からの高さとして帯を決めた（要確認）";
    // 令第126条の2 (排煙設備) for a room that is (or may be) 無窓.
    if (room.state != "無窓でない") {
      std::vector<std::string> fails, unknown;
      if (!house) (use.empty() ? unknown : fails).push_back(use.empty() ? "主要用途が入っていない" : "主要用途が「" + use + "」（一戸建ての住宅でない。長屋は住戸の床面積で人が確かめる）");
      if (storeys == 0) unknown.push_back("階（1FL・2FL…）が無い");
      else if (storeys > 2) fails.push_back("階数 " + std::to_string(storeys));
      if (total > 200e6 + 1e-6) fails.push_back("延べ面積 " + m2(total) + "（200 m² 超）");
      else if (total <= 0) unknown.push_back("延べ面積が出ない");
      else if (!legalFloorKnown(areas)) unknown.push_back("床面積の出ない階があり、延べ面積が出ない");  // lane lawsafe1
      double vent = 0;
      int ventMissing = 0;
      for (const RoomOpeningInput* p : parts) {
        vent += p->ventilationArea;
        ventMissing += p->ventilationMissing;
      }
      const std::string ventText = "換気上有効な開口 " + m2(vent) + "／床面積の 1/20 " + m2(room.floor / 20.0);
      if (r.ventilation == "equipment" && vent < room.floor / 20.0 - 1e-6)
        fails.push_back("換気上有効な窓が無く換気設備の室（" + ventText + "）");
      else if (ventMissing > 0 && vent < room.floor / 20.0 - 1e-6)
        unknown.push_back("換気に有効な面積が入っていない開口がある（" + ventText + "。set_opening_daylight ventilation_m2）");
      else if (vent < room.floor / 20.0 - 1e-6)
        fails.push_back(ventText + "（1/20 未満）");
      const std::string conditions = "（告示1436号 第三号イ：階数 2 以下・延べ面積 200 m² 以下の住宅の居室で、床面積の 1/20 以上の換気上有効な窓その他の開口部を有するもの）";
      const std::string& decided = r.smokeExemption;
      const std::string decidedText = decided == "notice1436_3i" ? "人が告示1436号 第三号イを確かめた"
                                      : decided == "equipment"   ? "人が排煙設備を設けると決めた（令第126条の3。SketchBRep はその構造を照らさない）"
                                      : decided == "other"       ? "人が別の除外に当たると決めた"
                                                                 : "";
      const std::string sourceText = decidedText.empty() ? std::string() : decidedText + "（出どころ：" + r.smokeSource + "）";
      std::string list;
      for (const auto& f : fails) list += (list.empty() ? "" : "、") + f;
      std::string open;
      for (const auto& u : unknown) open += (open.empty() ? "" : "、") + u;
      room.decision = decided;
      room.decisionSource = r.smokeSource;
      if (decided == "equipment") {
        room.smokeEquipment = "排煙設備を設ける（人の決め）";
        room.smokeEquipmentText = sourceText;
      } else if (fails.empty() && unknown.empty() && decided != "other") {
        // Lane energyfix: that the model meets the conditions does not choose the exemption: the designer does (set_room_smoke).
        const std::string met = "モデルで条件を照らした：住宅・階数 " + std::to_string(storeys) + "・延べ面積 " + m2(total) + "・" + ventText + conditions;
        if (decided.empty()) {
          room.smokeEquipment = "未入力";
          room.smokeEquipmentText = "排煙設備を設けるか、どの除外によるかの入力がありません。参考：告示1436号 第三号イの条件にはモデルでは合う。" + met +
                                    "。よるかどうかは設計者が決めて、室のプロパティの「排煙（無窓の扱い）」に出どころと入れる（AI は set_room_smoke）";
        } else {
          room.smokeEquipment = "告示1436号 第三号イで要しない";
          room.smokeEquipmentText = sourceText + "。" + met;
        }
      } else if (!fails.empty() && decided == "notice1436_3i") {
        room.smokeEquipment = "要確認";
        room.smokeEquipmentText = sourceText + "。ただしモデルでは条件に合わない：" + list + conditions;
      } else if (!fails.empty() && decided != "other") {
        room.smokeEquipment = "排煙設備が要る";
        room.smokeEquipmentText = "告示1436号 第三号イに当たらない：" + list + conditions + "。排煙設備（令第126条の3）を設けるか、開口を見直す。ほかの除外に当たる時は人が決める（set_room_smoke）";
      } else if (!decided.empty()) {
        room.smokeEquipment = decided == "notice1436_3i" ? "告示1436号 第三号イで要しない（人の確認）" : "除外に当たる（人の確認）";
        room.smokeEquipmentText = sourceText + (open.empty() ? std::string() : "。モデルで分からない条件：" + open) + conditions;
      } else {
        room.smokeEquipment = "人の確認";
        room.smokeEquipmentText = "モデルで分からない条件：" + open + (list.empty() ? std::string() : "。合わない条件：" + list) + conditions +
                                  "。確かめたら set_room_smoke（exemption notice1436_3i と出どころ）";
      }
    }
    // 令第128条の3の2第一号: 「床面積が五十平方メートルを超える居室で…未満のもの」 (天井の高さが六メートルを超えるものを除く).
    room.interiorRestricted = room.state == "無窓" && room.floor > 50e6 + 1e-6 && !(room.ceiling > 6000.0 + 1e-6);
    out.rooms.push_back(std::move(room));
  }
  out.notes = {
      "排煙上の無窓居室（施行令 第116条の2第1項第二号）：開放できる部分（天井又は壁の、床面から天井までの垂直距離に応じて大臣が定める部分にある物）の"
      "面積の合計を、床面積の 1/50 と比べる。1/50 以上なら無窓でない。",
      "帯（令和7年国交告第992号）：床面から天井（天井の無い時は屋根）まで 2.6 m 以下の室は天井から下方 80 cm 以内、2.6 m を超える室は床面から 1.8 m 以上。",
      "開放できる部分：引違い・片引きは幅の半分、開き戸・開き窓は全部、建具なしの開口は全部、FIX は 0。すべり出し・上げ下げ・両引き・折れ戸・開き方の"
      "決まっていない窓は、人が入れた割合と根拠（メーカーの角度など）がある時だけ数え、無ければ未判定。",
      "床面積は室の壁芯の面積。ふすま・障子などで一続きにした二室は一室として照らす（同条第2項）。勾配天井で低い所が 2.6 m 以下の室・天井高の無い室は未判定。",
      "数えない物：天窓（屋根の開口）、出窓の側面、給気口・排気口による緩和（同号かっこ書き・令和7年国交告第993号）。",
      "無窓の居室は排煙設備（令第126条の2）。告示1436号 第三号イ（階数 2 以下・延べ面積 200 m² 以下の住宅の居室で、1/20 以上の換気上有効な開口）は、"
      "モデルで条件が全部見える時だけ当てる。見えない時は人の確認（出どころ付き）。",
      std::string(kSourceRei) + "。" + kSource992 + "。" + kSource1436 + "。国住指第322号（令和7年10月31日）も読んだ。",
      "照合は参考で、合否の判定ではない。",
  };
  out.notDone = {
      "内装の制限（令第128条の3の2第一号・第128条の5第5項）：無窓で床面積 50 m² を超える居室とそこから地上への通路の壁・天井の仕上げ。SketchBRep は照らさない（室を挙げるだけ）。",
      "排煙設備の構造（令第126条の3）：設ける時の排煙口・防煙区画などは照らさない。",
      "給気口・排気口による割合の緩和（令第116条の2第1項第二号かっこ書き、令和7年国交告第993号）。",
      "告示1436号のほかの号（第一号・第二号・第三号ロ〜ト）と、施行令 第126条の2第1項ただし書の各号。",
  };
  return out;
}

}  // namespace

SmokeReview smokeWindowlessReview(const Document& document) {
  return document.keptButDevices<SmokeReview>("smoke_windowless_review", [&] { return reviewMade(document); });
}

std::string smokeHandlingText(const SmokeRoom& r) {
  if (r.state == "無窓でない") return {};
  if (r.decision.empty()) return "未入力";
  const std::string what = r.decision == "notice1436_3i" ? "排煙設備を設けない（平成12年建設省告示第1436号 第三号イ）"
                           : r.decision == "equipment"   ? "排煙設備を設ける（令第126条の3）"
                                                         : "排煙設備を設けない（ほかの除外）";
  return what + "。出どころ：" + r.decisionSource + (r.smokeEquipment == "要確認" ? "。モデルの条件と合わない（要確認）" : "");
}

std::string smokeWindowlessJson(const Document& document) {
  const SmokeReview review = smokeWindowlessReview(document);
  nlohmann::json rooms = nlohmann::json::array();
  for (const SmokeRoom& r : review.rooms) {
    nlohmann::json openings = nlohmann::json::array();
    for (const SmokeOpening& o : r.openings)
      openings.push_back({{"mark", o.mark}, {"opening", o.openingId}, {"host", o.host}, {"index", o.index}, {"fitting", o.fitting},
                          {"width_mm", o.width}, {"bottom_mm", o.bottom}, {"top_mm", o.top}, {"in_band_mm", o.inBand},
                          {"ratio", o.ratio >= 0 ? nlohmann::json(o.ratio) : nlohmann::json(nullptr)}, {"how", o.how},
                          {"input", o.input}, {"area_m2", o.area / 1e6}});
    rooms.push_back({{"id", r.id}, {"name", r.name}, {"level", r.level}, {"joined", r.joined}, {"floor_m2", r.floor / 1e6},
                     {"ceiling_mm", r.ceiling}, {"band", r.band}, {"band_low_mm", r.bandLow}, {"band_high_mm", r.bandHigh},
                     {"openings", openings}, {"area_m2", r.area / 1e6}, {"required_m2", r.required / 1e6}, {"state", r.state},
                     {"reason", r.reason}, {"smoke_equipment", r.smokeEquipment}, {"smoke_equipment_text", r.smokeEquipmentText},
                     {"handling", smokeHandlingText(r)}, {"handling_given", !r.decision.empty()},
                     {"interior_restricted", r.interiorRestricted}});
  }
  return nlohmann::json{{"rooms", rooms}, {"notes", review.notes}, {"not_done", review.notDone}}.dump();
}

std::vector<PermitCheck> smokeWindowlessChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const SmokeReview review = smokeWindowlessReview(document);
  if (review.rooms.empty()) return out;
  std::string windowless, unknown, fine, lines;
  std::vector<ObjectId> targets;
  for (const SmokeRoom& r : review.rooms) {
    const std::string name = r.name + (r.level.empty() ? std::string() : "（" + r.level + "）");
    std::string& list = r.state == "無窓" ? windowless : r.state == "未判定" ? unknown : fine;
    list += (list.empty() ? "" : "、") + name;
    if (r.state != "無窓でない") targets.push_back(r.id);
    lines += "\n" + name + "：" + r.state + "　" + r.reason + (r.band.empty() ? std::string() : "。帯：" + r.band);
  }
  // The usual words of the rows: a 無窓 room is looked at (the 排煙設備 row says what follows), one not told is 未評価.
  const std::string state = !windowless.empty() ? "要確認" : !unknown.empty() ? "未評価" : "参考値内";
  std::string head = "居室 " + std::to_string(review.rooms.size()) + " 室を、帯の中の開放できる部分と床面積の 1/50 で照らしました（施行令 第116条の2第1項第二号・令和7年国交告第992号）。";
  if (!windowless.empty()) head += "\n無窓：" + windowless;
  if (!unknown.empty()) head += "\n未判定：" + unknown;
  if (windowless.empty() && unknown.empty()) head += "\nどの居室も無窓でない：" + fine;
  out.push_back({"排煙上の無窓居室（令第116条の2第1項第二号）", state, head + lines + "\n" + review.notes[2], targets, state != "参考値内"});
  // 令第126条の2 for the rooms that are (or may be) 無窓.
  std::string equipment;
  std::vector<ObjectId> equipmentTargets;
  bool needs = false, open = false, missing = false;
  for (const SmokeRoom& r : review.rooms) {
    if (r.smokeEquipment.empty()) continue;
    equipment += "\n" + r.name + (r.state == "未判定" ? "（無窓かは未判定。無窓だとすると）" : "") + "：" + r.smokeEquipment + "　" + r.smokeEquipmentText;
    needs |= r.smokeEquipment == "排煙設備が要る";
    open |= r.smokeEquipment == "人の確認" || r.smokeEquipment == "要確認";
    missing |= r.smokeEquipment == "未入力";
    if (r.smokeEquipment != "告示1436号 第三号イで要しない") equipmentTargets.push_back(r.id);
  }
  if (!equipment.empty())
    out.push_back({"排煙設備（令第126条の2）", needs ? "規定外" : open ? "要確認" : missing ? "未入力" : "参考値内",
                   "無窓（又は未判定）の居室の排煙設備と、告示1436号 第三号イ（令第126条の2第1項第五号の大臣の定め）：" + equipment,
                   equipmentTargets, needs || open || missing});
  std::string restricted;
  std::vector<ObjectId> restrictedTargets;
  for (const SmokeRoom& r : review.rooms)
    if (r.interiorRestricted) {
      restricted += (restricted.empty() ? "" : "、") + r.name + "（" + m2(r.floor) + "）";
      restrictedTargets.push_back(r.id);
    }
  if (!restricted.empty())
    out.push_back({"無窓居室の内装の制限（令第128条の3の2）", "要確認",
                   "床面積 50 m² を超える無窓の居室：" + restricted +
                       "。法第35条の2の内装の制限が当たり、室とそこから地上に通じる主な廊下・階段などの壁・天井の仕上げを令第128条の5第5項のとおりにします。"
                       "SketchBRep はこの仕上げを照らしません。",
                   restrictedTargets, true});
  return out;
}

}  // namespace sbr::doc
