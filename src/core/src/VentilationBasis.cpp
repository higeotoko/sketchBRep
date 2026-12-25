#include "sbr/doc/VentilationBasis.h"
#include "sbr/doc/VentilationCalc.h"
#include "sbr/doc/VentOutlets.h"  // lane drawpolish1

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

namespace sbr::doc {

bool validHchoRoute(const std::string& v) {
  return v.empty() || v == "n1" || v == "n2_1" || v == "n2_2" || v == "n2_3" || v == "n2_4";
}
bool validHchoShinkabe(const std::string& v) { return v.empty() || v == "no_boards" || v == "wood_frames"; }
bool validFireRoom(const std::string& v) { return v.empty() || v == "kitchen" || v == "other"; }

std::string hchoRouteLabel(const std::string& v) {
  if (v == "n1") return "告示273号 第1（天井高 2.7m 以上・Vr = nAh）";
  if (v == "n2_1") return "告示273号 第2一（天井高 2.9m 以上・Vr = nAh）";
  if (v == "n2_2") return "告示273号 第2二（外気に常時開放された開口部等 15/10000 以上）";
  if (v == "n2_3") return "告示273号 第2三（使用時に外気に開放される開口部等 15/10000 以上）";
  if (v == "n2_4") return "告示273号 第2四（真壁造）";
  return "";
}

std::optional<double> notice273N(const std::string& route, double ceilingMm) {
  const double h = ceilingMm / 1000.0;
  if (route == "n1") {
    if (!(ceilingMm >= 2700.0 - 1e-6)) return std::nullopt;
    return h < 3.3 ? 0.6 : h < 4.1 ? 0.5 : h < 5.4 ? 0.4 : h < 8.1 ? 0.3 : h < 16.1 ? 0.2 : 0.1;
  }
  if (route == "n2_1") {
    if (!(ceilingMm >= 2900.0 - 1e-6)) return std::nullopt;
    return h < 3.9 ? 0.4 : h < 5.8 ? 0.3 : h < 11.5 ? 0.2 : 0.1;
  }
  return std::nullopt;
}

namespace {

std::string fixed(double v, int digits) {
  char buffer[64];
  std::snprintf(buffer, sizeof buffer, "%.*f", digits, v);
  return buffer;
}

}  // namespace

HchoRouteResult hchoRouteResult(const RoomRow& room) {
  HchoRouteResult r;
  const std::string& v = room.hchoRoute;
  if (v.empty() || !validHchoRoute(v)) return r;
  const bool dwelling = room.daylightKind == "dwelling";
  const std::string part = dwelling ? "第3" : "第4";  // 住宅等の居室 / それ以外
  if (v == "n1" || v == "n2_1") {
    const std::string which = v == "n1" ? "第1" : "第2一";
    const std::string least = v == "n1" ? "2.7" : "2.9";
    r.n = notice273N(v, room.ceilingHeight);
    if (room.ceilingHeight <= 0) {
      r.state = "要確認";
      r.text = "告示273号 " + which + " は天井高 " + least + "m 以上の居室の物：天井高が無いので照らせません。室の天井高を入れます。";
    } else if (!r.n) {
      r.state = "要確認";
      r.text = "天井高 " + fixed(room.ceilingHeight / 1000.0, 2) + "m は " + least + "m 未満で、告示273号 " + which +
               " に当たりません（令第20条の8 の回数で比べます）。";
    } else {
      r.text = "告示273号 " + which + "（" + part + " " + (v == "n1" ? "一" : "二") + "、令第20条の8第2項）：天井高 " +
               fixed(room.ceilingHeight / 1000.0, 2) + "m → n = " + fixed(*r.n, 1);
    }
    return r;
  }
  r.mechanical = false;
  if (v == "n2_2" || v == "n2_3") {
    const std::string which = v == "n2_2" ? "第2二（外気に常時開放された開口部等）" : "第2三（使用時に外気に開放される開口部等）";
    if (v == "n2_3" && dwelling) {
      r.mechanical = true;
      r.state = "要確認";
      r.text = "告示273号 第2三 は、住宅等の居室では 第3 二 の読み替えで「家具その他これに類する物品の販売業を営む店舗の売場」"
               "だけです。ここでは機械換気が要るとして比べます。";
      return r;
    }
    if (!room.counted) {
      r.state = "未評価";
      r.text = "告示273号 " + which + "：室の範囲（床面積）を読めません。";
      return r;
    }
    const double floor = room.centreArea / 1e6, need = floor * 15.0 / 10000.0;
    const std::string needText = "床面積 " + fixed(writtenRoomArea(room), 2) + "㎡ × 15/10000 = " + fixed(need * 1e4, 1) + "㎠";
    if (room.hchoOpenM2 < 0) {
      r.state = "未入力";
      r.text = "告示273号 " + which + "：開口部等の換気上有効な面積の合計を入れます（" + needText + " 以上、" + part + " 二）。";
      return r;
    }
    r.state = room.hchoOpenM2 + 1e-12 >= need ? "対象外" : "参考値を外れる";
    r.text = "告示273号 " + which + "（" + part + " 二、令第20条の8第2項）：換気上有効な面積 " + fixed(room.hchoOpenM2 * 1e4, 1) +
             "㎠／" + needText + (r.state == "対象外" ? "。機械換気設備は要りません（開口部等の位置・常時開放の構造は図で確かめます）。"
                                                     : "。足りないので機械換気設備が要ります。");
    if (r.state != "対象外") r.mechanical = true;
    return r;
  }
  // n2_4: 真壁造.
  if (room.hchoShinkabe.empty()) {
    r.state = "要確認";
    r.text = "告示273号 第2四（真壁造）：天井・床に板状の材料を用いないか、外壁の建具に木製枠を用いるかを選びます。";
    r.mechanical = true;
    return r;
  }
  r.state = "対象外";
  r.text = "告示273号 第2四（" + part + " 二、令第20条の8第2項）：真壁造の建築物（外壁に合板その他の板状に成型した建築材料を用いない）"
           "の居室で、" + std::string(room.hchoShinkabe == "no_boards" ? "天井・床に板状の材料を用いない"
                                                                     : "外壁の開口部の建具（通気が確保できる空隙のある物）に木製枠を用いる") +
           "。機械換気設備は要りません（条件は矩計図・仕様書で確かめます）。";
  return r;
}

std::optional<double> notice273Band(const RoomRow& room, bool airflowOk) {
  const HchoRouteResult r = hchoRouteResult(room);
  if (room.hchoRoute == "n1" && r.n && airflowOk) return 0.7;
  if (room.daylightKind == "dwelling") return std::nullopt;  // 住宅等の居室: the table has 0.7 or その他 only
  if (room.hchoRoute == "n2_1" && r.n && airflowOk) return 0.5;
  if (!r.mechanical && r.state == "対象外") return 0.5;
  return std::nullopt;
}

bool isKitchenRoom(const RoomRow& room) {
  if (room.fireRoom == "kitchen") return true;
  if (room.fireRoom == "other") return false;
  const std::string& n = room.name;
  for (const char* word : {"台所", "キッチン", "調理", "厨房"})
    if (n.find(word) != std::string::npos) return true;
  const auto endsWith = [&n](const std::string& tail) {
    return n.size() >= tail.size() && n.compare(n.size() - tail.size(), tail.size(), tail) == 0;
  };
  return endsWith("K") || endsWith("k") || endsWith("\xEF\xBC\xAB");  // K, k, Ｋ (DK, LDK)
}

FireRoomFindings fireRoomFindings(const Document& document, const ObjectId& roomId,
                                  const std::vector<const Modeler::DeviceInfo*>& devices, double heatKw, bool heatKnown) {
  FireRoomFindings f;
  const RoomOpeningInputs inputs = roomOpeningInputs(document);
  const RoomOpeningInput* in = nullptr;
  for (const RoomOpeningInput& r : inputs.rooms)
    if (!roomId.empty() && r.room.id == roomId) in = &r;
  const std::string heat = "発熱量の合計 " + fixed(heatKw, 2) + " kW";
  // 令第20条の3 第1項第二号・第三号: rooms needing no ventilation equipment.
  if (!heatKnown) {
    f.lines.push_back("燃料・発熱量が未入力の器具があるので、令第20条の3 第1項第二号・第三号（換気設備が要らない室）は見ていません");
  } else if (!in) {
    f.lines.push_back("閉じた室の外なので、令第20条の3 第1項第二号・第三号（換気設備が要らない室）は見ていません");
  } else if (!in->room.counted) {
    f.lines.push_back("室の範囲（床面積）を読めないので、令第20条の3 第1項第二号・第三号は見ていません");
  } else {
    const RoomRow& room = in->room;
    // Lane lawsafe1: a room with a こんろ (only such come here) is a 調理室 until the person says 「調理室以外」, whatever its name.
    const bool kitchen = room.fireRoom != "other";
    const std::string assumed = room.fireRoom.empty()
        ? std::string(isKitchenRoom(room) ? "（室名から" : "（こんろがあるので") + "調理室とみなしました。室のプロパティの「火を使用する室」で選べます）"
        : std::string();
    // Lane refbuild2: with the rooms only a room_line parts from it: one room.
    const double floor = (room.centreArea + in->openFloor) / 1e6, open = (in->ventilationArea + in->openVentilation) / 1e6;
    std::string openText = "窓などの換気の面積 " + fixed(open, 2) + "㎡";
    const std::string written = in->openNames.empty() ? fixed(writtenRoomArea(room), 2) : fixed(floor, 2);
    if (!in->openNames.empty()) {
      std::string names;
      for (const auto& n : in->openNames) names += (names.empty() ? "" : "・") + n;
      openText += "（壁の無い線で分けた " + names + " と一つの室として、床面積 " + fixed(floor, 2) + "㎡）";
    }
    if (const int without = in->ventilationMissing + in->openVentilationMissing; without > 0)
      openText += "（換気の面積が未入力の開口 " + std::to_string(without) + " か所は数えていません）";
    if (kitchen) {
      const double need = std::max(floor / 10.0, 0.8);
      const auto outline = projectOutline(document);
      const auto use = outline.find("main_use");
      const std::string mainUse = use == outline.end() ? std::string() : use->second;
      const AreaTable areas = areaTable(document);
      const double total = areas.legalTotal / 1e6;
      std::vector<std::string> fails;
      if (mainUse.find("一戸建") == std::string::npos) {
        if (mainUse.find("住宅") != std::string::npos)
          fails.push_back("主要用途「" + mainUse + "」の住戸の床面積の合計は見ていません");
        else
          fails.push_back(mainUse.empty() ? std::string("計画概要の主要用途が空です（一戸建ての住宅なら延べ面積で見ます）")
                                          : "主要用途「" + mainUse + "」は住宅ではありません");
      } else if (total > 100.0 + 1e-9) {
        fails.push_back("延べ面積 " + fixed(total, 2) + "㎡ が 100㎡ を超えます");
      } else if (!legalFloorKnown(areas) || !(total > 0)) {  // lane lawsafe1: a storey that cannot be read is not 0 m²
        fails.push_back("延べ面積を出せません（床面積の無い階があります。面積の表で確かめます）");
      }
      if (heatKw > 12.0 + 1e-9) fails.push_back(heat + " が 12kW を超えます");
      if (open + 1e-12 < need) fails.push_back(openText + " が 床面積 " + written + "㎡ の 1/10（0.8㎡ 未満なら 0.8㎡）= " + fixed(need, 2) + "㎡ に足りません");
      if (fails.empty()) {
        f.exempt = true;
        f.exemptText = "令第20条の3 第1項第二号：延べ面積 " + fixed(total, 2) + "㎡（100㎡ 以内）の一戸建ての住宅の調理室" + assumed + "で、" + heat +
                       "（12kW 以下）、" + openText + " ≧ " + fixed(need, 2) + "㎡（床面積 " + written +
                       "㎡ の 1/10、0.8㎡ 以上）。換気設備は要りません（開口が換気上有効な位置かは図で確かめます）";
      } else {
        std::string line = "令第20条の3 第1項第二号（小さい住宅の調理室）に当たりません" + assumed + "：";
        for (std::size_t i = 0; i < fails.size(); ++i) line += (i ? "、" : "") + fails[i];
        f.lines.push_back(line);
      }
    } else {
      std::vector<std::string> fails;
      if (heatKw > 6.0 + 1e-9) fails.push_back(heat + " が 6kW を超えます");
      if (!(open > 0)) fails.push_back("換気上有効な開口部（開口の換気の面積）がありません");
      if (fails.empty()) {
        f.exempt = true;
        f.exemptText = "令第20条の3 第1項第三号：調理室以外の室" + assumed + "で、" + heat + "（6kW 以下）、" + openText +
                       "（換気上有効な開口部）。換気設備は要りません（開口が換気上有効な位置かは図で確かめます）";
      } else {
        std::string line = "令第20条の3 第1項第三号（調理室以外で 6kW 以下）に当たりません" + assumed + "：";
        for (std::size_t i = 0; i < fails.size(); ++i) line += (i ? "、" : "") + fails[i];
        f.lines.push_back(line);
      }
    }
  }
  if (f.exempt) return f;
  // 第2項第一号イ: the places of the supply vents and exhausts, from the devices placed.
  std::vector<const Modeler::DeviceInfo*> fans, hoods, supplies;
  for (const auto* d : devices) {
    if (d->kind == "exhaust_fan") fans.push_back(d);
    else if (d->kind == "range_hood") hoods.push_back(d);
    else if (d->kind == "supply_vent") supplies.push_back(d);
  }
  const bool ceilingKnown = in && in->room.ceilingHeight > 0;
  const double floorZ = in ? in->room.at.Z() + in->room.floorOffset.value_or(0.0) : 0.0;
  const double ceilingZ = ceilingKnown ? floorZ + in->room.ceilingHeight : 0.0;
  for (const auto* d : fans) {
    if (!ceilingKnown) {
      f.lines.push_back("換気扇（排気口）の位置：天井高が無いので、天井から下方 80cm 以内か照らせません（室の天井高を入れます。令第20条の3 第2項第一号イ(2)）");
      f.attention = true;
      continue;
    }
    const double below = ceilingZ - d->position.Z();
    if (below >= -1.0 && below <= 800.0 + 1e-6) {
      f.lines.push_back("換気扇（排気口）：天井から " + fixed(below, 0) + " mm 下（80cm 以内、令第20条の3 第2項第一号イ(2)）");
    } else {
      f.lines.push_back("換気扇（排気口）：天井から " + fixed(below, 0) + " mm 下で、天井から下方 80cm 以内にありません（令第20条の3 第2項第一号イ(2)。"
                        "器具の高さは機器の中心）");
      f.attention = true;
    }
  }
  if (!hoods.empty())
    f.lines.push_back("レンジフード（排気フードを有する排気筒）：排気口は適当な位置でよい（イ(2) 括弧書き）。排気フードは不燃材料で造る（第2項第四号）");
  const bool fansPresent = !fans.empty() || !hoods.empty();
  if (supplies.empty()) {
    f.lines.push_back("給気口が室にありません（平面の「機器」› 給気口 で、外壁から室の中へ向けて置きます）。給気口は燃焼を妨げないように設けます（第2項第二号）。"
                      "窓・アンダーカットから給気するなら図に示します");
    // Not 要確認 by itself: with fans the supply's place and area are 適当な (イ(1)・(3)), and a window or the next room's
    // vents often serve; the line says what to show.
  }
  for (const auto* d : supplies) {
    std::string line = "給気口：";
    if (!ceilingKnown) {
      line += "天井高が無いので、高さを照らせません";
      if (!fansPresent) f.attention = true;
    } else {
      const double up = d->position.Z() - floorZ, half = in->room.ceilingHeight / 2.0;
      line += "床から " + fixed(up, 0) + " mm（天井高の 1/2 = " + fixed(half, 0) + " mm）";
      if (fansPresent)
        line += "。換気扇等があるので、位置は適当な位置、有効開口面積は適当な数値でよい（令第20条の3 第2項第一号イ(1)・(3)、告示1826号 第三 一 括弧書き）";
      else if (up > half + 1e-6) {
        line += "：天井高の 1/2 を超えます（イ(1)）";
        f.attention = true;
      }
    }
    f.lines.push_back(line);
  }
  // イ(5): more than 12 kW (or a bath boiler) needs a chimney, or a hood exhaust when that is very hard.
  if (heatKw > 12.0 + 1e-9) {
    if (hoods.empty()) {
      f.lines.push_back(heat + " が 12kW を超えます：器具に接続して煙突を設けるか、著しく困難な時は排気フードを有する排気筒を設けます"
                        "（第2項第一号イ(5)）。煙突は入れていないので図で確かめます");
      f.attention = true;
    } else {
      f.lines.push_back(heat + " が 12kW を超えます：煙突を設けるのが本則で、排気フードを有する排気筒は煙突が著しく困難な時です（イ(5)）。理由を図・仕様書に書きます");
    }
  }
  return f;
}

std::vector<PermitCheck> mechanicalVentilationStructureChecks(const Document& document) {
  bool any = false;
  for (const RoomRow& r : roomSchedule(document).rows)
    if ((r.daylightKind == "dwelling" || r.daylightKind == "other") && hchoRouteResult(r).mechanical) any = true;
  if (!any) return {};
  // Lane drawpolish1: 第三号 as given, a line per kind and equipment.
  std::string guards;
  for (const auto& row : ventOutletRows(document)) guards += "　" + row[1] + "（" + row[3] + "、" + row[5] + " か所）\n";
  if (!guards.empty())
    guards = "　入力（機器の「外の口」。AI は change_device の outside_guard。機器表に出ます。書いた物が足りるかは見ていません）：\n" + guards;
  return {{"機械換気設備の構造（令第129条の2の5第2項）", "参考",
           "図・仕様書で確かめる事（令第129条の2の5第2項、e-Gov 2026-12-01 確認）：\n"
           "・第二号：給気口・排気口の位置と構造は、居室内の人が通常活動する空間の空気の分布を均等にし、著しく局部的な空気の流れを生じないようにする。\n"
           "・第三号：給気機の外気取入口、直接外気に開放された給気口・排気口に、雨水の浸入又はねずみ・虫・ほこりなどの侵入を防ぐ設備を設ける。\n" +
               guards +
           "・第四号：直接外気に開放された給気口・排気口に換気扇を設ける時は、外気の流れで著しく換気能力が低下しない構造にする。\n"
           "・第五号：風道は空気を汚染するおそれのない材料で造る。\n"
           "どれも照合はしていません。第一号（給気機・排気機の組合せ）は「機械換気の方式」の行です。",
           {}, false}};
}

bool validVentMethod(const std::string& v) { return v.empty() || v == "type1" || v == "type2" || v == "type3"; }
bool validVentPressure(const std::string& v) { return v.empty() || v == "positive" || v == "airtight" || v == "f3star"; }
bool validVentCapacity(const std::string& v) { return v.empty() || v == "calculated" || v == "obvious"; }

std::string ventMethodLabel(const std::string& v) {
  if (v == "type1") return "第一種（給気機＋排気機）";
  if (v == "type2") return "第二種（給気機＋排気口）";
  if (v == "type3") return "第三種（給気口＋排気機）";
  return "";
}
std::string ventPressureLabel(const std::string& v) {
  if (v == "positive") return "本文：居室の空気圧を天井裏等以上にする";
  if (v == "airtight") return "イ：気密層・通気止めで区画";
  if (v == "f3star") return "ロ：下地材等を F☆☆☆ 以上";
  return "";
}
std::string ventCapacityLabel(const std::string& v) {
  if (v == "calculated") return "全圧力損失を考慮した計算";
  if (v == "obvious") return "明らかな場合（ただし書き）";
  return "";
}

namespace {

bool habitable(const RoomRow& r) { return r.daylightKind == "dwelling" || r.daylightKind == "other"; }

std::string place(const RoomRow& r) { return (r.level.empty() ? "" : r.level + " ") + r.name; }

// Up to `limit` lines, then 「ほか n」.
void addLines(std::string& to, const std::vector<std::string>& lines, std::size_t limit = 6) {
  for (std::size_t i = 0; i < lines.size() && i < limit; ++i) to += "\n・" + lines[i];
  if (lines.size() > limit) to += "\n・ほか " + std::to_string(lines.size() - limit);
}

}  // namespace

std::string AtticMeasure::label() const {
  return unit.empty() ? (rooms.empty() ? std::string("この室") : rooms.front()) + " の換気設備" : "換気設備「" + unit + "」";
}

std::vector<AtticMeasure> atticMeasures(const Document& document) {
  std::vector<AtticMeasure> out;
  for (const RoomRow& r : roomSchedule(document).rows) {
    if (!habitable(r)) continue;
    if (!r.hchoRoute.empty())
      if (const HchoRouteResult route = hchoRouteResult(r); !route.mechanical && route.state == "対象外") continue;  // no fan asked for
    const auto same = std::find_if(out.begin(), out.end(), [&](const AtticMeasure& m) {
      return !r.fanUnit.empty() && m.unit == r.fanUnit && m.method == r.ventMethod && m.pressure == r.ventPressure;
    });
    if (same != out.end()) {
      same->rooms.push_back(r.name);
      continue;
    }
    AtticMeasure m{r.fanUnit, r.ventMethod, r.ventPressure, {r.name}, {}};
    m.state = m.pressure.empty() ? "未入力" : m.pressure == "positive" && m.method == "type3" ? "要確認" : "入力済み";
    out.push_back(std::move(m));
  }
  return out;
}

std::string atticMeasureText(const AtticMeasure& m) {
  if (m.pressure == "airtight") return "イ：気密性を有する材料の連続した気密層又は通気止めで、天井裏等を居室と区画する";
  if (m.pressure == "f3star")
    return "ロ：天井裏等の下地材・断熱材などの面材に、第一種・第二種ホルムアルデヒド発散建築材料と大臣認定の材料を使わない（F☆☆☆ 以上）";
  if (m.pressure == "positive")
    return m.state == "要確認" ? "要確認：居室の空気圧を天井裏等以上とする入力だが、第三種換気は居室が負圧になりやすい"
                              : "本文：居室の空気圧を、天井裏等の空気圧以上にする";
  return "未入力";
}

std::vector<PermitCheck> ventilationBasisChecks(const Document& document) {
  std::vector<const RoomRow*> rooms;
  const RoomSchedule schedule = roomSchedule(document);
  // docs/lanes/vent2.md: a 居室 taken out of 令第20条の8第1項 by 告示273号 第2 二〜四 needs no mechanical ventilation:
  // it is not asked for the kind, the air pressure or the capacity, and the fourth row says why.
  std::vector<std::string> routes, exempt;
  std::vector<ObjectId> routeTargets;
  bool routeOpen = false;
  for (const RoomRow& r : schedule.rows) {
    if (!habitable(r)) continue;
    if (!r.hchoRoute.empty()) {
      const HchoRouteResult result = hchoRouteResult(r);
      const bool open = !result.state.empty() && result.state != "対象外";
      routeOpen = routeOpen || open;
      if (open) routeTargets.push_back(r.id);
      routes.push_back(place(r) + "：" + (result.state.empty() ? std::string() : result.state + "　") + result.text);
      if (!result.mechanical && result.state == "対象外") {
        exempt.push_back(place(r));
        continue;
      }
    }
    rooms.push_back(&r);
  }
  if (rooms.empty() && routes.empty()) return {};
  std::vector<PermitCheck> out;
  if (!routes.empty()) {
    std::string details = "告示273号（平成18年告示第1169号までの改正を入れた国交省の全文で 2026-12-01 確認。それより後の改正は未確認）で照らす居室：";
    addLines(details, routes, 12);
    details += "\n第1（天井高 2.7m 以上で n 0.6〜0.1）を満たす居室は、令第20条の7 の表で「0.7 回以上に相当」の区分になります"
               "（ホルムアルデヒド発散建築材料の使用面積の表）。第2 二〜四 で換気設備が要らない居室は、下の機械換気の行から外しています。";
    out.push_back({"告示273号の扱い", routeOpen ? "要確認" : "入力済み", details, routeTargets, routeOpen});
  }
  if (rooms.empty()) return out;

  // 1. The kind (令第129条の2の5第2項第一号).
  {
    std::vector<std::string> missing, given;
    std::vector<ObjectId> targets;
    std::map<std::string, std::set<std::string>> unitKinds;  // a unit given different kinds on its rooms
    for (const RoomRow* r : rooms) {
      if (r->ventMethod.empty()) {
        missing.push_back(place(*r));
        targets.push_back(r->id);
      } else {
        given.push_back(place(*r) + "：" + ventMethodLabel(r->ventMethod) + (r->fanUnit.empty() ? "" : "（" + r->fanUnit + "）"));
      }
      if (!r->fanUnit.empty() && !r->ventMethod.empty()) unitKinds[r->fanUnit].insert(r->ventMethod);
    }
    std::vector<std::string> mixed;
    for (const auto& [unit, kinds] : unitKinds)
      if (kinds.size() > 1) mixed.push_back("換気設備「" + unit + "」の室で方式が違います");
    std::string details;
    if (missing.empty() && mixed.empty()) {
      details = "どの居室にも機械換気の方式があります（令第129条の2の5第2項第一号：給気機と排気機・給気機と排気口・給気口と排気機）。";
    } else {
      details = "方式を確かめる居室 " + std::to_string(missing.size() + mixed.size()) +
                "：室のプロパティの「換気の方式」（AI では set_room_ventilation の method）で入れます。";
      addLines(details, missing);
      addLines(details, mixed);
    }
    addLines(details, given);
    if (!exempt.empty()) {
      details += "\n告示273号 第2 二〜四 で換気設備が要らない居室（ここでは外す）：";
      addLines(details, exempt);
    }
    details += "\n告示273号 第3（住宅等の居室）・第4（それ以外）に当たる居室は、室のプロパティの「告示273号」（AI では set_room_ventilation の "
               "hcho_route）で選びます。";
    out.push_back({"機械換気の方式", missing.empty() && mixed.empty() ? "入力済み" : "要確認", details, targets,
                   !missing.empty() || !mixed.empty()});
  }

  // 2. 告示274号 第1 三: the room's air pressure against the 天井裏・小屋裏・床裏 and the like.
  {
    std::vector<std::string> missing, doubtful, given;
    std::vector<ObjectId> targets;
    for (const RoomRow* r : rooms) {
      if (r->ventPressure.empty()) {
        missing.push_back(place(*r));
        targets.push_back(r->id);
      } else if (r->ventPressure == "positive" && r->ventMethod == "type3") {
        doubtful.push_back(place(*r) + "：第三種換気（給気口＋排気機）では居室が負圧になりやすく、本文（天井裏等以上の空気圧）"
                                       "では満たしにくいので、イかロで確かめます");
        targets.push_back(r->id);
      } else {
        given.push_back(place(*r) + "：" + ventPressureLabel(r->ventPressure));
      }
    }
    std::string details;
    if (missing.empty() && doubtful.empty())
      details = "どの居室にも、天井裏・小屋裏・床裏などとの空気圧をどう満たすかがあります（平成15年国土交通省告示第274号 第1 三）。";
    else
      details = "確かめる居室 " + std::to_string(missing.size() + doubtful.size()) +
                "：室のプロパティの「天井裏等との空気圧」（AI では set_room_ventilation の air_pressure）で入れます。";
    addLines(details, missing);
    addLines(details, doubtful);
    addLines(details, given);
    // docs/research/notices_round2.md §3・§4 (read 2026-12-03).
    details += "\nイ：平成11年建設省告示第998号 3(3)イ(イ) の材料（厚さ0.1mm以上の住宅用プラスチック系防湿フィルム（JIS A6930）、"
               "透湿防水シート（JIS A6111）、合板、吹付け硬質ウレタンフォーム断熱材（JIS A9526）、乾燥木材等（含水率20%以下）、鋼製部材、"
               "コンクリート部材）か、同等以上の気密性の材料で、連続した気密層又は通気止めを設けて区画。石膏ボードはこの列挙にありません"
               "（998号は平成13年告示第1291号の改正後の写し（環境省の掲載）で確認。官報・国交省の物と、今も効力を持つかは未確認）。"
               "ロ：下地材・断熱材などの面材に第一種・第二種ホルムアルデヒド発散建築材料と大臣認定の物を使わない（F☆☆☆ 以上）。"
               "どちらも矩計図・仕様書に書きます。告示274号は平成18年告示第1169号までの改正を入れた国交省の全文で確認（その後の改正は無い。"
               "国立国会図書館 日本法令索引の沿革、2026-12-03）。";
    out.push_back({"居室の空気圧（天井裏等）", missing.empty() && doubtful.empty() ? "入力済み" : "要確認", details, targets,
                   !missing.empty() || !doubtful.empty()});
  }

  // 3. 告示274号 第1 一: the fans' capacity, worked out with the whole pressure loss, or plainly enough.
  {
    std::vector<std::string> missing, given;
    std::vector<ObjectId> targets;
    for (const RoomRow* r : rooms) {
      // A2-6 (docs/lanes/vent3.md): the calculation given on the room is its basis.
      if (r->ventCapacity == "calculated" && r->ventCapacityBasis.empty() && ventilationCalcOf(document, r->id)) {
        given.push_back(place(*r) + "：" + ventCapacityLabel(r->ventCapacity) + "（換気能力の計算書）");
        continue;
      }
      if (r->ventCapacity.empty() || r->ventCapacityBasis.empty()) {
        missing.push_back(place(*r) + (r->ventCapacity.empty() ? "" : "：" + ventCapacityLabel(r->ventCapacity) + "の根拠がありません"));
        targets.push_back(r->id);
      } else {
        given.push_back(place(*r) + "：" + ventCapacityLabel(r->ventCapacity) + "「" + r->ventCapacityBasis + "」");
      }
    }
    std::string details;
    if (missing.empty())
      details = "どの居室にも、給気機・排気機の能力の確かめ方と根拠があります（告示274号 第1 一）。";
    else
      details = "確かめる居室 " + std::to_string(missing.size()) +
                "：室のプロパティの「能力の確かめ方」と「根拠」（AI では set_room_ventilation の capacity・capacity_basis）で入れます。";
    addLines(details, missing);
    addLines(details, given);
    details += "\n計算は換気経路の全圧力損失（直管部損失・局部損失・諸機器その他の合計）を考えた物。計算の式・係数は法令に無いので、"
               "使った資料（機器の静圧－風量、解説書など）を根拠に書きます。「明らかな場合」（ダクトがほぼ無い壁付けの換気扇など）の扱いは審査機関に確かめます。"
               "計算は室のプロパティの「能力の計算…」（AI では set_ventilation_calc）で入れ、「給気・排気能力の計算書」の行と"
               "換気能力の計算書（表の窓・図面一式）に出ます。";
    out.push_back({"給気・排気能力の確かめ方", missing.empty() ? "入力済み" : "要確認", details, targets, !missing.empty()});
  }
  return out;
}

}  // namespace sbr::doc
