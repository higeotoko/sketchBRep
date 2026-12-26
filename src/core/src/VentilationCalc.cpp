// A2-6 (docs/lanes/vent3.md): 換気能力の計算書. See VentilationCalc.h for the law and the method's source.
#include "sbr/doc/VentilationCalc.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/doc/VentilationBasis.h"
#include "sbr/doc/VentilationUnits.h"  // lane auditfix2

namespace sbr::doc {

namespace {

using json = nlohmann::json;

constexpr const char* kKey = "vent_calc";

std::string fixed(double v, int digits) {
  char buffer[64];
  std::snprintf(buffer, sizeof buffer, "%.*f", digits, v);
  return buffer;
}

bool oneLine(const std::string& s, std::size_t max) { return s.size() <= max && s.find_first_of("\r\n") == std::string::npos; }

bool finite(double v) { return !std::isnan(v) && !std::isinf(v); }

bool validKind(const std::string& k) {
  return k == "straight" || k == "bend" || k == "terminal" || k == "device" || k == "other";
}

// The three parts the notice names: 直管部損失 / 局部損失 / 諸機器その他.
int partOf(const std::string& kind) { return kind == "straight" ? 0 : kind == "bend" || kind == "terminal" ? 1 : 2; }

std::vector<std::pair<double, double>> sorted(std::vector<std::pair<double, double>> pq) {
  std::sort(pq.begin(), pq.end());
  return pq;
}

std::string roleLabel(const std::string& role) { return role == "supply" ? "給気機" : "排気機"; }

std::string methodLabel(const std::string& m) {
  return m == "type1" ? "第一種" : m == "type2" ? "第二種" : m == "type3" ? "第三種" : "";
}

std::string pqText(const std::vector<std::pair<double, double>>& pq) {
  std::string out;
  for (const auto& [q, p] : sorted(pq)) out += (out.empty() ? "" : "、") + fixed(q, 0) + " m³/h：" + fixed(p, 0) + " Pa";
  return out;
}

}  // namespace

std::string ventLossKindLabel(const std::string& kind) {
  if (kind == "straight") return "直管部";
  if (kind == "bend") return "局部（曲がり・分岐など）";
  if (kind == "terminal") return "局部（端末・フード）";
  if (kind == "device") return "諸機器";
  if (kind == "other") return "その他";
  return "";
}

Result<VentilationCalc> ventilationCalcFromJson(const std::string& text) {
  const json root = json::parse(text, nullptr, false);
  if (!root.is_object()) return Result<VentilationCalc>::failure("換気能力の計算は {\"fans\": [...]} の形です");
  VentilationCalc calc;
  const json fans = root.value("fans", json::array());
  if (!fans.is_array()) return Result<VentilationCalc>::failure("fans は送風機の並びです");
  if (fans.size() > 20) return Result<VentilationCalc>::failure("送風機は 20 台までです");
  for (std::size_t i = 0; i < fans.size(); ++i) {
    const json& f = fans[i];
    const std::string where = "送風機 " + std::to_string(i + 1) + ": ";
    if (!f.is_object()) return Result<VentilationCalc>::failure(where + "{name, role, flow_m3h, ...} の形です");
    VentFan fan;
    const auto str = [&f](const char* key) {
      return f.contains(key) && f.at(key).is_string() ? f.at(key).get<std::string>() : std::string();
    };
    fan.name = str("name");
    fan.role = str("role");
    fan.pqSource = str("pq_source");
    if (fan.name.empty() || !oneLine(fan.name, 180)) return Result<VentilationCalc>::failure(where + "名前（1行、60 字まで）が要ります");
    if (fan.role != "supply" && fan.role != "exhaust") return Result<VentilationCalc>::failure(where + "role は supply（給気機）か exhaust（排気機）です");
    if (!oneLine(fan.pqSource, 600)) return Result<VentilationCalc>::failure(where + "P-Q の資料は1行、200 字までです");
    if (!f.contains("flow_m3h") || !f.at("flow_m3h").is_number())
      return Result<VentilationCalc>::failure(where + "設計風量 flow_m3h（m³/h）が要ります");
    fan.flowM3h = f.at("flow_m3h").get<double>();
    if (!finite(fan.flowM3h) || fan.flowM3h <= 0 || fan.flowM3h > 100000)
      return Result<VentilationCalc>::failure(where + "設計風量は 0 を超え 100000 m³/h までです");
    fan.ducted = f.contains("ducted") && f.at("ducted").is_boolean() ? f.at("ducted").get<bool>() : true;
    const json pq = f.value("pq", json::array());
    if (!pq.is_array() || pq.size() > 20) return Result<VentilationCalc>::failure(where + "pq は [風量 m³/h, 静圧 Pa] の点の並び（20 点まで）です");
    std::set<long long> seen;
    for (const json& p : pq) {
      if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number())
        return Result<VentilationCalc>::failure(where + "pq の点は [風量 m³/h, 静圧 Pa] です");
      const double q = p[0].get<double>(), s = p[1].get<double>();
      if (!finite(q) || !finite(s) || q < 0 || s < 0 || q > 100000 || s > 10000)
        return Result<VentilationCalc>::failure(where + "pq の点は 風量 0〜100000 m³/h、静圧 0〜10000 Pa です");
      if (!seen.insert(std::llround(q * 1000)).second) return Result<VentilationCalc>::failure(where + "pq に同じ風量の点が2つあります");
      fan.pq.emplace_back(q, s);
    }
    fan.pq = sorted(fan.pq);
    const json losses = f.value("losses", json::array());
    if (!losses.is_array() || losses.size() > 50) return Result<VentilationCalc>::failure(where + "losses は経路の部分の並び（50 まで）です");
    for (std::size_t k = 0; k < losses.size(); ++k) {
      const json& l = losses[k];
      const std::string at = where + "経路 " + std::to_string(k + 1) + ": ";
      if (!l.is_object()) return Result<VentilationCalc>::failure(at + "{kind, label, count, unit_pa, source} の形です");
      VentLoss loss;
      loss.kind = l.value("kind", std::string());
      loss.label = l.contains("label") && l.at("label").is_string() ? l.at("label").get<std::string>() : std::string();
      loss.source = l.contains("source") && l.at("source").is_string() ? l.at("source").get<std::string>() : std::string();
      if (!validKind(loss.kind))
        return Result<VentilationCalc>::failure(at + "kind は straight（直管部）・bend（曲がり等）・terminal（端末）・device（諸機器）・other です");
      if (!oneLine(loss.label, 180) || !oneLine(loss.source, 600))
        return Result<VentilationCalc>::failure(at + "名前は 60 字、資料は 200 字までの1行です");
      if (!l.contains("count") || !l.at("count").is_number() || !l.contains("unit_pa") || !l.at("unit_pa").is_number())
        return Result<VentilationCalc>::failure(at + "count（直管部は m、ほかは個数）と unit_pa（1 m・1 個の圧力損失 Pa）が要ります");
      loss.count = l.at("count").get<double>();
      loss.unitPa = l.at("unit_pa").get<double>();
      if (!finite(loss.count) || loss.count <= 0 || loss.count > 1000)
        return Result<VentilationCalc>::failure(at + "count は 0 を超え 1000 までです");
      if (!finite(loss.unitPa) || loss.unitPa < 0 || loss.unitPa > 10000)
        return Result<VentilationCalc>::failure(at + "unit_pa は 0〜10000 Pa です");
      // docs/lanes/rules-struct: 建研 第五章 付録 B.2 — a wall fan's way is its wall pipe and outdoor terminal.
      if (!fan.ducted && loss.kind != "straight" && loss.kind != "terminal")
        return Result<VentilationCalc>::failure(at + "ダクトの無い送風機（ducted false）の経路は、壁貫通管（straight）と屋外端末（terminal）だけです");
      if (l.contains("exponent") && !l.at("exponent").is_null()) {
        if (!l.at("exponent").is_number()) return Result<VentilationCalc>::failure(at + "exponent（指数 n）は数です");
        const double n = l.at("exponent").get<double>();
        if (!finite(n) || n <= 0 || n > 4) return Result<VentilationCalc>::failure(at + "exponent（指数 n）は 0 を超え 4 までです");
        loss.exponent = n;
      }
      fan.losses.push_back(std::move(loss));
    }
    calc.fans.push_back(std::move(fan));
  }
  return calc;
}

std::string ventilationCalcJson(const VentilationCalc& calc) {
  json fans = json::array();
  for (const VentFan& f : calc.fans) {
    json pq = json::array();
    for (const auto& [q, p] : f.pq) pq.push_back({q, p});
    json losses = json::array();
    for (const VentLoss& l : f.losses) {
      json j{{"kind", l.kind}, {"count", l.count}, {"unit_pa", l.unitPa}};
      if (!l.label.empty()) j["label"] = l.label;
      if (!l.source.empty()) j["source"] = l.source;
      if (l.exponent) j["exponent"] = *l.exponent;
      losses.push_back(std::move(j));
    }
    json j{{"name", f.name}, {"role", f.role}, {"flow_m3h", f.flowM3h}, {"ducted", f.ducted}, {"pq", pq}, {"losses", losses}};
    if (!f.pqSource.empty()) j["pq_source"] = f.pqSource;
    fans.push_back(std::move(j));
  }
  return json{{"fans", fans}}.dump();
}

std::optional<VentilationCalc> ventilationCalcOf(const Document& document, const ObjectId& room) {
  const Object* o = document.find(room);
  if (!o) return std::nullopt;
  const auto it = o->attributes.find(kKey);
  if (it == o->attributes.end() || it->second.empty()) return std::nullopt;
  auto calc = ventilationCalcFromJson(it->second);
  if (!calc || calc->fans.empty()) return std::nullopt;
  return *calc;
}

Status setVentilationCalc(Modeler& modeler, const ObjectId& room, const VentilationCalc& calc) {
  const Document& document = modeler.document();
  const RoomSchedule schedule = roomSchedule(document);
  const RoomRow* mine = nullptr;
  for (const RoomRow& r : schedule.rows)
    if (r.id == room) mine = &r;
  if (!mine) return Status::failure("室ツールで作った室を選びます");
  if (const Object* o = document.find(room); o && o->locked) return Status::failure("室がロックされています");
  // Checked as read back, so what is kept always reads.
  const std::string text = calc.fans.empty() ? std::string() : ventilationCalcJson(calc);
  if (!text.empty())
    if (auto back = ventilationCalcFromJson(text); !back) return Status::failure(back.error());
  std::vector<ObjectId> ids{room};
  if (!mine->fanUnit.empty())
    for (const RoomRow& r : schedule.rows) {
      if (r.id == room || r.fanUnit != mine->fanUnit) continue;
      const Object* o = document.find(r.id);
      if (o && !o->locked) ids.push_back(r.id);
    }
  return modeler.setAttribute(ids, kKey, text);
}

std::optional<double> pqPressureAt(std::vector<std::pair<double, double>> pq, double q) {
  pq = sorted(std::move(pq));
  if (pq.empty() || q < pq.front().first - 1e-9 || q > pq.back().first + 1e-9) return std::nullopt;
  for (std::size_t i = 0; i < pq.size(); ++i) {
    if (std::abs(pq[i].first - q) <= 1e-9) return pq[i].second;
    if (i + 1 < pq.size() && q > pq[i].first && q < pq[i + 1].first) {
      const double t = (q - pq[i].first) / (pq[i + 1].first - pq[i].first);
      return pq[i].second + t * (pq[i + 1].second - pq[i].second);
    }
  }
  return std::nullopt;
}

std::optional<double> pqOpenFlow(std::vector<std::pair<double, double>> pq) {
  pq = sorted(std::move(pq));
  std::optional<double> out;
  // The pressures kept are 0 or more, so the line reaches 0 Pa only at a point.
  for (const auto& [q, p] : pq)
    if (p <= 1e-9) out = std::max(out.value_or(0.0), q);
  return out;
}

VentOperatingPoint ventOperatingPoint(const VentFan& fan) {
  VentOperatingPoint out;
  if (fan.losses.empty()) {
    out.why = "経路の部分が無いので、抵抗の曲線がありません";
    return out;
  }
  for (const VentLoss& l : fan.losses)
    if (!l.exponent) {
      out.why = "指数 n の無い部分（" + (l.label.empty() ? ventLossKindLabel(l.kind) : l.label) +
                "）があるので、運転点は出しません（n は部材の資料の値。既定の値は持ちません）";
      return out;
    }
  const auto pq = sorted(fan.pq);
  if (pq.size() < 2) {
    out.why = "P-Q の点が 2 つ以上要ります";
    return out;
  }
  // The way's resistance: each part's loss at the design airflow carried along its own power (建研 付録 D: ΔP = aQ^n).
  const auto resistance = [&](double q) {
    double pa = 0;
    for (const VentLoss& l : fan.losses) pa += l.count * l.unitPa * std::pow(std::max(q, 0.0) / fan.flowM3h, *l.exponent);
    return pa;
  };
  const auto f = [&](double q) { return *pqPressureAt(pq, q) - resistance(q); };
  for (std::size_t i = 0; i + 1 < pq.size(); ++i) {
    double a = pq[i].first, b = pq[i + 1].first;
    double fa = f(a), fb = f(b);
    if (fa < 0 || fb > 0) continue;  // the fan's line comes down through the way's on this segment only when fa >= 0 >= fb
    for (int k = 0; k < 200 && b - a > 1e-9; ++k) {
      const double m = (a + b) / 2, fm = f(m);
      if (fm >= 0) a = m, fa = fm;
      else b = m, fb = fm;
    }
    const double q = (a + b) / 2;
    out.flowM3h = q;
    out.pressurePa = *pqPressureAt(pq, q);
    return out;
  }
  out.why = f(pq.front().first) < 0
                ? "P-Q のいちばん小さい風量の点でも、経路の抵抗が機器の静圧を超えます（点の外は読みません）"
                : "P-Q のいちばん大きい風量 " + fixed(pq.back().first, 1) + " m³/h でも機器の静圧が経路の抵抗を上回るので、交点は点の外です（点の外は読みません）";
  return out;
}

namespace {

bool habitable(const RoomRow& r) { return r.daylightKind == "dwelling" || r.daylightKind == "other"; }

std::string place(const RoomRow& r) { return (r.level.empty() ? "" : r.level + " ") + r.name; }

}  // namespace

VentFanResult ventFanResult(const VentFan& fan) {
  VentFanResult r;
  r.fan = fan;
  const std::string q = fixed(fan.flowM3h, 1) + " m³/h";
  if (!fan.ducted && fan.losses.empty()) {
    // 国交省の考え方 ②: the airflow at 0 Pa (開放状態) against the design airflow.
    r.openFlow = pqOpenFlow(fan.pq);
    if (!r.openFlow) {
      r.state = "未評価";
      r.text = "ダクトの無い送風機は、開放状態（静圧 0 Pa）の風量で比べます。P-Q の点に 0 Pa の点を入れます。";
    } else {
      r.state = *r.openFlow + 1e-9 >= fan.flowM3h ? "足りる" : "不足";
      r.text = "開放状態（0 Pa）の風量 " + fixed(*r.openFlow, 1) + " m³/h／設計風量 " + q;
    }
  } else {
    // 国交省の考え方 ① and 建研 第五章 付録 B.1 (B.2 for a wall fan with its pipe / terminal given): the losses of the way
    // at the design airflow (the operating point (Q, Pr)) against the fan's static pressure there (under its curve).
    for (const VentLoss& l : fan.losses) {
      const double pa = l.count * l.unitPa;
      (partOf(l.kind) == 0 ? r.straightPa : partOf(l.kind) == 1 ? r.localPa : r.devicePa) += pa;
    }
    r.lossPa = r.straightPa + r.localPa + r.devicePa;
    r.fanPa = pqPressureAt(fan.pq, fan.flowM3h);
    if (fan.losses.empty()) {
      r.state = "未評価";
      r.text = "ダクトの経路（直管部・曲がり・端末など）の圧力損失を入れます。";
    } else if (!r.fanPa) {
      r.state = "未評価";
      r.text = "設計風量 " + q + " が P-Q の点の範囲に無いので、その風量の時の静圧を読めません。点を入れます" +
               (fan.pq.empty() ? "。" : "（今は " + pqText(fan.pq) + "）。");
    } else {
      r.state = *r.fanPa + 1e-9 >= r.lossPa ? "足りる" : "不足";
      r.text = "設計風量 " + q + " の時：機器の静圧 " + fixed(*r.fanPa, 1) + " Pa／全圧力損失 " + fixed(r.lossPa, 1) +
               " Pa（直管部 " + fixed(r.straightPa, 1) + "・局部 " + fixed(r.localPa, 1) + "・諸機器その他 " +
               fixed(r.devicePa, 1) + "）" + (fan.ducted ? "" : "（壁付け：壁貫通管・屋外端末の損失。建研 付録 B.2）");
    }
    if (!fan.losses.empty()) {
      r.operating = ventOperatingPoint(fan);
      if (r.operating.flowM3h)
        r.text += "。運転点（参考）：" + fixed(*r.operating.flowM3h, 1) + " m³/h・" + fixed(*r.operating.pressurePa, 1) + " Pa";
      // docs/lanes/smallfix.md (A2-6): with n on every part (the person asks for the point) and still none (the curves
      // do not meet within the P-Q points, too few points), the reason, as the calculation sheet gives it (the dialog
      // and the AI showed nothing). With n on some parts only, nothing (the dialog's column says 空なら運転点なし).
      else if (std::all_of(fan.losses.begin(), fan.losses.end(), [](const VentLoss& l) { return l.exponent.has_value(); }))
        r.text += "。運転点（参考）：未評価　" + r.operating.why;
    }
  }
  if (fan.pqSource.empty() && r.state != "未評価") {
    r.state = "未評価";
    r.text += "。P-Q の資料（機器の型番・資料名）を入れます。";
  }
  return r;
}

std::vector<VentUnitCalc> ventilationCapacityCalcs(const Document& document) {
  const RoomSchedule schedule = roomSchedule(document);
  // Units by the name given on the rooms (rooms without one: each its own).
  std::vector<std::string> order;
  std::map<std::string, std::vector<const RoomRow*>> units;
  for (const RoomRow& r : schedule.rows) {
    const std::string key = r.fanUnit.empty() ? "#" + r.id : "u:" + r.fanUnit;
    if (!units.count(key)) order.push_back(key);
    units[key].push_back(&r);
  }
  std::vector<VentUnitCalc> out;
  const auto needs_ = ventilationUnits(document);  // lane auditfix2: the rooms on the ways, as the other sheets
  for (const std::string& key : order) {
    std::vector<const RoomRow*> rooms = units[key];
    std::stable_partition(rooms.begin(), rooms.end(), [](const RoomRow* r) { return habitable(*r); });
    VentUnitCalc u;
    u.unit = rooms.front()->fanUnit.empty() ? place(*rooms.front()) : rooms.front()->fanUnit;
    std::optional<VentilationCalc> calc;
    std::string calcText;
    bool needs = false;
    double required = 0;
    std::vector<std::string> unknown;
    for (const RoomRow* r : rooms) {
      u.rooms.push_back(r->id);
      if (u.method.empty()) u.method = r->ventMethod;
      if (u.capacity.empty()) u.capacity = r->ventCapacity;
      if (u.enteredM3h <= 0) u.enteredM3h = r->fanM3h;
      if (const auto c = ventilationCalcOf(document, r->id)) {
        const std::string t = ventilationCalcJson(*c);
        if (!calc) {
          calc = c;
          calcText = t;
        } else if (t != calcText) {
          u.mixed = true;
        }
      }
      if (!habitable(*r)) continue;
      const HchoRouteResult route = hchoRouteResult(*r);
      if (!route.mechanical && route.state == "対象外") continue;  // 告示273号 第2 二〜四: no mechanical ventilation needed
      if (r->ventCapacity == "calculated") needs = true;
      if (const auto vr = requiredAirflow(*r)) {
        required += *vr;
        u.roomLines.push_back(place(*r) + " Vr " + fixed(*vr, 1) + " m³/h");
      } else {
        unknown.push_back(place(*r));
        u.roomLines.push_back(place(*r) + " Vr 未評価（床面積・天井高・居室の区分）");
      }
    }
    if (!calc && !needs) continue;
    std::string sharedWords;
    if (const VentilationUnitNeed* unit = [&]() -> const VentilationUnitNeed* {
          for (const RoomRow* r : rooms)
            if (habitable(*r))
              if (const auto* of = ventilationUnitOf(needs_, r->id)) return of;
          return nullptr;
        }()) {
      if (unit->problem.empty()) required = unit->required;
      else if (unknown.empty()) unknown.push_back(unit->problem);  // lane lawsafe1: a room on the way is missing from the sum
      for (std::size_t k = 0; k < unit->otherNames.size(); ++k)
        for (const RoomRow& r : schedule.rows)
          if (r.id == unit->others[k]) u.roomLines.push_back((r.level.empty() ? "" : r.level + " ") + unit->otherNames[k]);
      for (const auto& s : unit->sharedNames) sharedWords += (sharedWords.empty() ? "" : "・") + s;
    }
    u.hasCalc = calc.has_value();
    if (!u.roomLines.empty() && unknown.empty()) u.required = required;
    if (calc)
      for (const VentFan& f : calc->fans) {
        u.fans.push_back(ventFanResult(f));
        (f.role == "supply" ? u.supplyM3h : u.exhaustM3h) += f.flowM3h;
      }
    // The comparison.
    std::vector<std::string> lines;
    std::string state;
    if (!calc) {
      state = "未入力";
      lines.push_back("能力の確かめ方が「全圧力損失を考慮した計算」の居室がありますが、計算の入力がありません（室のプロパティの「能力の計算…」、"
                      "AI では set_ventilation_calc）。");
    } else {
      bool short_ = false, open = false;
      for (const VentFanResult& f : u.fans) {
        short_ = short_ || f.state == "不足";
        open = open || f.state == "未評価";
      }
      // Which fans carry the unit's airflow: 第三種 exhaust, 第二種 supply, 第一種 both; not given: those there are.
      std::vector<std::pair<std::string, double>> sides;
      if (u.method == "type1" || (u.method.empty() && u.supplyM3h > 0 && u.exhaustM3h > 0)) {
        sides = {{"給気機", u.supplyM3h}, {"排気機", u.exhaustM3h}};
      } else if (u.method == "type2" || (u.method.empty() && u.exhaustM3h <= 0)) {
        sides = {{"給気機", u.supplyM3h}};
      } else {
        sides = {{"排気機", u.exhaustM3h}};
      }
      if (u.roomLines.empty()) {
        open = true;
        lines.push_back("この換気設備がまかなう居室（居室の区分を入れた室）がありません。");
      } else if (!u.required) {
        open = true;
        lines.push_back("必要有効換気量を出せない居室があります：" + [&] {
          std::string s;
          for (const auto& n : unknown) s += (s.empty() ? "" : "、") + n;
          return s;
        }());
      } else {
        for (const auto& [side, flow] : sides) {
          if (flow <= 0) {
            open = true;
            lines.push_back(side + "がありません（換気の方式 " + (u.method.empty() ? std::string("未入力") : methodLabel(u.method)) + "）。");
            continue;
          }
          const bool ok = flow + 1e-9 >= *u.required;
          short_ = short_ || !ok;
          lines.push_back(side + "の設計風量の合計 " + fixed(flow, 1) + " m³/h／必要有効換気量の合計 " + fixed(*u.required, 1) +
                          " m³/h（令第20条の8 第1項第一号イ(1)(2)）" + (ok ? "" : "：足りません"));
        }
      }
      if (!sharedWords.empty())
        lines.push_back(sharedWords + " はほかの換気設備とも経路でつながります。合わせた比べは必要換気量の計算（全体）の表。");
      for (const VentFanResult& f : u.fans)
        if (f.state != "足りる") lines.push_back(f.fan.name + "：" + f.state + "　" + f.text);
      state = short_ ? "不足" : open ? "未評価" : "足りる";
      if (u.mixed) {
        state = state == "不足" ? state : "要確認";
        lines.push_back("同じ換気設備の室で、計算の入力が違います（どれか 1 室で入れ直すと全部に入ります）。");
      }
      if (state == "足りる") {
        double carried = 0;
        for (const auto& s : sides) carried = carried == 0 ? s.second : std::min(carried, s.second);
        if (u.enteredM3h > carried + 1e-6) {
          state = "要確認";
          lines.push_back("室に入れた有効換気量 " + fixed(u.enteredM3h, 1) + " m³/h が、計算で確かめた設計風量 " + fixed(carried, 1) +
                          " m³/h を超えています（室のプロパティの「機械換気の量」）。");
        }
      }
      if (u.capacity == "obvious")
        lines.push_back("能力の確かめ方は「明らかな場合」になっています。計算を使うなら「全圧力損失を考慮した計算」にします。");
    }
    u.state = state;
    for (const auto& l : lines) u.text += (u.text.empty() ? "" : "\n") + l;
    out.push_back(std::move(u));
  }
  return out;
}

namespace {

std::vector<std::string> tableNotes() {
  return {
      "建築基準法 第28条の2 第三号、施行令 第20条の8 第1項第一号イ(1)〜(3)（e-Gov 法令検索 で 2026-12-02 確認）、平成15年国土交通省告示第274号 第1 一"
      "（給気機又は排気機は、換気経路の全圧力損失〔直管部損失、局部損失、諸機器その他における圧力損失の合計〕を考慮して計算により確かめられた"
      "給気能力又は排気能力を有する。国交省の告示 DB の全文〔平成18年告示第1169号までの改正〕で 2026-12-02 確認。その後の改正は無い〔国立国会図書館 日本法令索引の"
      "沿革、2026-12-03〕）。",
      "計算の式・係数は令・告示の本文にありません。確かめ方は、告示案への意見に対する国土交通省の考え方（https://www.mlit.go.jp/pubcom/02/kekka/pubcomk137/02.pdf、"
      "2026-12-02 確認）で「品確法の算定方法と同じもので結構です」とされた方法によります：ダクトのある物は、最長の経路の圧力損失を設計風量が流れた時で"
      "求め、その風量での換気扇の機外静圧と比べる。ダクトの無い壁付けの換気扇は、開放状態の風量と必要な風量を比べる。風量静圧特性（P-Q）・部材の"
      "圧力損失は機器・部材の資料の値。建物の給気側（給気口・隙間）の圧力損失は考えなくてよい。",
      "全圧力損失 ＝ Σ（直管部の長さ m × 1 m 当たりの損失 Pa）＋ Σ（曲がり・端末・諸機器の個数 × 1 個当たりの損失 Pa）。どの値も入力（資料の欄）"
      "の値で、SketchBRep は係数の表を持ちません。設計風量での機器の静圧は、P-Q の点の間を直線でつないで読みます（点の外は読みません）。",
      "必要有効換気量 Vr ＝ n A h（住宅等の居室 0.5、その他の居室 0.3。告示273号 第1・第2一 を選んだ居室はその n）。1 台で 2 以上の居室なら合計"
      "（令第20条の8 第1項第一号イ(2)）。比べるのは、第三種は排気機・第二種は給気機・第一種は両方の設計風量の合計。",
      "同じ形の確かめ方：建築研究所「エネルギー消費性能の計算方法（住宅）」第五章 換気設備 Ver.07 付録 B（https://www.kenken.go.jp/becc/documents/house/5_210401_v07.pdf、"
      "2026-12-02 確認）。屋外端末から送風機を経て室内端末までの圧力損失が最大になる経路（最大圧力損失経路。候補が複数なら全部）の合計圧力損失 Pr を"
      "設計風量で求め、送風機の風量-静圧特性曲線の図に運転ポイント（設計風量, Pr）を置き、曲線より下にある事を確かめる（B.1）。壁付け式は壁貫通管・"
      "屋外端末の特性から Pr を求めて同じく確かめる（B.2。損失を入れない壁付けは開放状態の風量で比べる）。ダクト式は 1 台に合計 1 m 以上のダクトを使う物（同 3.15）。",
      "運転点（参考）：部材の風量-静圧特性を ΔP(Q) = a·Q^n の累乗近似で表す（同 付録 D）ので、部分ごとに 数量×1 当たり×(Q/設計風量)^n とし、"
      "P-Q の線との交点を二分法で求める（同 3.8「設計風量」は両方の静圧-風量特性から推定する風量）。指数 n は資料の値だけを使い、既定の値は持ちません"
      "（n の無い部分があれば出しません）。交点は参考で、足りる／不足 の比べには使いません。直管の摩擦・曲がりの局部損失の係数の公的な表は見つからなかった"
      "（建研 付録 D・官庁営繕 建築設備設計基準の公開版にも無い）ので、係数の表は持ちません。",
      "足りる／不足 は入力の値の比べで、適否の判定ではありません。経路が最大圧力損失経路かどうか、資料の値かは図・資料で確かめます。扱いは審査機関に確かめます。",
  };
}

}  // namespace

draw::Table ventilationCapacityTable(const Document& document) {
  draw::Table t;
  t.title = "換気能力の計算書";
  t.headers = {"換気設備", "まかなう居室・必要有効換気量", "送風機", "設計風量 m³/h", "経路の部分", "数量", "1 当たり Pa", "圧力損失 Pa",
               "機器の静圧 Pa", "比べ", "資料"};
  for (const VentUnitCalc& u : ventilationCapacityCalcs(document)) {
    std::string rooms;
    for (const auto& l : u.roomLines) rooms += (rooms.empty() ? "" : "／") + l;
    const std::string need = u.required ? "合計 " + fixed(*u.required, 1) : std::string("合計 未評価");
    t.rows.push_back({u.unit + (u.method.empty() ? "" : "（" + methodLabel(u.method) + "）"), rooms.empty() ? need : rooms + "／" + need,
                      "", "", "", "", "", "", "", u.state, ""});
    for (const VentFanResult& f : u.fans) {
      const bool way = f.fan.ducted || !f.fan.losses.empty();
      t.rows.push_back({"", "", f.fan.name + "（" + roleLabel(f.fan.role) + "）", fixed(f.fan.flowM3h, 1),
                        f.fan.ducted ? "全圧力損失（最大圧力損失経路）"
                        : way        ? "全圧力損失（壁付け：壁貫通管・屋外端末）"
                                     : "ダクトなし（開放状態の風量 " + (f.openFlow ? fixed(*f.openFlow, 1) + " m³/h" : std::string("—")) + "）",
                        "", "", way ? fixed(f.lossPa, 1) : "", f.fanPa ? fixed(*f.fanPa, 1) : "", f.state,
                        "P-Q：" + (f.fan.pq.empty() ? std::string("なし") : pqText(f.fan.pq)) +
                            (f.fan.pqSource.empty() ? "" : "（" + f.fan.pqSource + "）")});
      for (const VentLoss& l : f.fan.losses)
        t.rows.push_back({"", "", "", "",
                          ventLossKindLabel(l.kind) + (l.label.empty() ? "" : "　" + l.label) +
                              (l.exponent ? "（指数 n " + fixed(*l.exponent, 2) + "）" : ""),
                          fixed(l.count, l.kind == "straight" ? 2 : 0) + (l.kind == "straight" ? " m" : " 個"), fixed(l.unitPa, 2),
                          fixed(l.count * l.unitPa, 1), "", "", l.source});
      if (!f.fan.losses.empty()) {
        t.rows.push_back({"", "", "", "", "小計：直管部 " + fixed(f.straightPa, 1) + "・局部 " + fixed(f.localPa, 1) + "・諸機器その他 " +
                                              fixed(f.devicePa, 1),
                          "", "", fixed(f.lossPa, 1), "", "", ""});
        // docs/lanes/rules-struct: the operating point, for reference (not the comparison).
        t.rows.push_back({"", "", "", f.operating.flowM3h ? fixed(*f.operating.flowM3h, 1) : "",
                          f.operating.flowM3h ? std::string("運転点（参考）：P-Q と経路の抵抗 ΣΔP(Q)=Σ数量×1当たり×(Q/設計風量)^n の交点")
                                              : "運転点（参考）：未評価　" + f.operating.why,
                          "", "", "", f.operating.pressurePa ? fixed(*f.operating.pressurePa, 1) : "", "参考", ""});
      }
    }
    if (!u.text.empty()) {
      std::string text = u.text;
      std::replace(text.begin(), text.end(), '\n', ' ');
      t.rows.push_back({"", "", "", "", text, "", "", "", "", "", ""});
    }
  }
  if (t.rows.empty()) return t;
  t.notes = tableNotes();
  return t;
}

std::vector<PermitCheck> ventilationCapacityChecks(const Document& document) {
  const auto units = ventilationCapacityCalcs(document);
  if (units.empty()) return {};
  bool short_ = false, open = false;
  std::vector<ObjectId> targets;
  std::string lines;
  for (const VentUnitCalc& u : units) {
    short_ = short_ || u.state == "不足";
    open = open || (u.state != "足りる" && u.state != "不足");
    if (u.state != "足りる") targets.insert(targets.end(), u.rooms.begin(), u.rooms.end());
    std::string text = u.text;
    std::replace(text.begin(), text.end(), '\n', ' ');
    lines += "\n・" + u.unit + "：" + u.state + (text.empty() ? "" : "　" + text);
  }
  const std::string state = short_ ? "参考値を外れる" : open ? "要確認" : "参考値内";
  std::string details =
      "換気設備ごとに、送風機の設計風量と、その風量での機器の静圧・経路の全圧力損失を比べます（平成15年国土交通省告示第274号 第1 一、"
      "確かめ方は告示案への国交省の考え方：品確法の算定方法と同じ）。計算書は表の窓・図面一式の「換気能力の計算書」、AI では export_schedule の "
      "ventilation_capacity。入力は室のプロパティの「能力の計算…」（AI では set_ventilation_calc）。" + lines +
      "\n足りる／不足 は入力の値の比べで、適否の判定ではありません。";
  return {{"給気・排気能力の計算書", state, details, targets, state != "参考値内"}};
}

}  // namespace sbr::doc
