// Lane report1 (docs/lanes/structurecalc.md): the one place that reads the other lanes' calculations for the 構造計算書, from their
// JSON answers. Lane link1: they come by StructuralChain, each with the chapters before it joined on.
#include "sbr/doc/StructuralReport.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <tuple>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"

#include "sbr/doc/StructuralChain.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string fixed(double v, int decimals) {
  char out[64];
  std::snprintf(out, sizeof out, "%.*f", decimals, v);
  std::string s = out;
  if (s.find_first_not_of("-0.") == std::string::npos && !s.empty() && s[0] == '-') s.erase(0, 1);  // -0.00
  return s;
}
// The value at a dotted path ("total.earthquake_ratio", "at.0"); null where there is none.
const json& at(const json& j, const std::string& path) {
  static const json none;
  const json* here = &j;
  for (std::size_t from = 0; from <= path.size();) {
    const std::size_t dot = std::min(path.find('.', from), path.size());
    const std::string key = path.substr(from, dot - from);
    if (here->is_object() && here->contains(key)) here = &here->at(key);
    else if (here->is_array() && !key.empty() && key.find_first_not_of("0123456789") == std::string::npos && std::stoul(key) < here->size())
      here = &here->at(std::stoul(key));
    else return none;
    from = dot + 1;
  }
  return *here;
}
const json& listAt(const json& j, const std::string& path) {
  static const json none = json::array();
  const json& v = at(j, path);
  return v.is_array() ? v : none;
}
std::optional<double> numberAt(const json& j, const std::string& path) {
  const json& v = at(j, path);
  return v.is_number() ? std::optional<double>(v.get<double>()) : std::nullopt;
}
std::string wordsAt(const json& j, const std::string& path) {
  const json& v = at(j, path);
  return v.is_string() ? v.get<std::string>() : std::string();
}
std::string cell(const json& v, int decimals) {
  if (v.is_number()) return fixed(v.get<double>(), std::max(0, decimals));
  if (v.is_boolean()) return v.get<bool>() ? "はい" : "いいえ";
  if (v.is_array()) {
    std::string out;
    for (const auto& x : v) out += (out.empty() ? "" : "・") + cell(x, decimals);
    return out;
  }
  return v.is_string() && !v.get<std::string>().empty() ? v.get<std::string>() : "―";
}
struct Column {
  std::string header, path;
  int decimals = 0;
  bool state = false;  // a status word
  bool ratio = false;  // a 検定比 (over 1 is never shown as 1.00)
};
draw::Table tableOf(const std::string& title, const json& rows, const std::vector<Column>& columns) {
  draw::Table t;
  t.title = title;
  for (const auto& c : columns) t.headers.push_back(c.header);
  if (rows.is_array())
    for (const auto& r : rows) {
      std::vector<std::string> cells;
      for (const auto& c : columns)
        if (c.ratio && at(r, c.path).is_number()) cells.push_back(reportRatioText(at(r, c.path).get<double>(), c.path == "ratio" && reportStateWord(wordsAt(r, "status")) == "超える"));
        else cells.push_back(c.state ? reportStateWord(wordsAt(r, c.path)) : cell(c.path.empty() ? r : at(r, c.path), c.decimals));
      t.rows.push_back(std::move(cells));
    }
  return t;
}
void add(ReportAnswer& a, draw::Table t) {
  if (!t.rows.empty()) a.tables.push_back(std::move(t));
}
void once(std::vector<std::string>& list, const std::string& text) {
  if (!text.empty() && std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
}
void lines(std::vector<std::string>& to, const json& v) {
  if (v.is_string()) once(to, v.get<std::string>());
  if (v.is_array())
    for (const auto& x : v) lines(to, x.is_object() ? json(wordsAt(x, "text")) : x);
}
std::string joined(const json& v, const char* with = "／") {
  std::vector<std::string> list;
  lines(list, v);
  std::string out;
  for (const auto& s : list) out += (out.empty() ? "" : with) + s;
  return out;
}
ReportRatio ratioOf(const std::string& part, const std::string& place, const std::string& what, const std::string& load, const json& ratio,
                    const std::string& status) {
  const std::optional<double> number = ratio.is_number() ? std::optional<double>(ratio.get<double>()) : std::nullopt;
  std::string state = reportStateWord(status);
  // 「以内」 only with a ratio that says so: none (a NaN or an endless one is null in JSON) or one under 0 is not evaluated, over 1 is over.
  if (state == "以内" && (!number || *number < -1e-9)) state = "未評価";
  else if (state == "以内" && *number > 1.0 + 1e-6) state = "超える";
  return {part, place, what, load, number, state};
}
std::string ratioCell(const json& ratio, const std::string& status) { return ratio.is_number() ? reportRatioText(ratio.get<double>(), reportStateWord(status) == "超える") : cell(ratio, 2); }
std::string stateOf(double ratio) { return ratio > 1.0 + 1e-9 ? "over" : "within"; }
// A ratio of the loads there are: over 1 is over whatever is still to come, but 1 or less says nothing while a load is missing.
std::string stateOf(double ratio, bool open) { return ratio <= 1.0 + 1e-9 && open ? "not_evaluated" : stateOf(ratio); }

// ---- one reader per lane: tables and ratios from its JSON; the status, the missing and the notes are read alike after it

void readSeismic(const json& j, ReportAnswer& a) {
  a.text = "Qi＝Ci・ΣWi、Ci＝Z・Rt・Ai・C0（令第88条第1項・第2項、昭和55年建設省告示第1793号）。";
  add(a, tableOf("地震層せん断力", listAt(j, "storeys"),
                 {{"階", "name"}, {"Wi (kN)", "w_kn", 2}, {"ΣWi (kN)", "sum_kn", 2}, {"αi", "alpha", 3}, {"Ai", "ai", 3}, {"Ci", "ci", 3},
                  {"Qi (kN)", "qi_kn", 2}, {"Pi (kN)", "pi_kn", 2}}));
  draw::Table f;
  f.title = "係数";
  f.headers = {"係数", "内容"};
  for (const auto& [key, label] : std::vector<std::pair<std::string, std::string>>{
           {"z", "Z"}, {"height", "高さ h"}, {"t", "固有周期 T"}, {"soil", "地盤の種別・Tc"}, {"rt", "Rt"}, {"c0", "C0"}, {"heavy_snow", "多雪区域"}})
    if (std::string text = wordsAt(j, "factors." + key + ".text"); !text.empty()) {
      const auto value = numberAt(j, "factors." + key + ".value");  // (the other texts have theirs in the formula)
      if (value && key == "z") text = fixed(*value, 2) + "（" + text + "）";
      if (value && key == "height") text = fixed(*value, 3) + " m（" + text + "）";
      f.rows.push_back({label, text});
    }
  add(a, std::move(f));
  for (const auto& s : listAt(j, "storeys"))
    add(a, tableOf("建物の重さの内訳（" + wordsAt(s, "name") + "）", listAt(s, "parts"),
                   {{"部分", "part"}, {"名前", "name"}, {"数量", "amount", 2}, {"単位", "amount_unit"}, {"単位の重さ", "unit_weight", 0},
                    {"単位", "unit_weight_unit"}, {"重さ (kN)", "kn", 2}, {"根拠", "basis"}}));
}
void readWind(const json& j, ReportAnswer& a) {
  a.text = "W＝q・Cf、q＝0.6 E V0²（令第87条、平成12年建設省告示第1454号）。" + wordsAt(j, "text");
  add(a, tableOf("風圧力（層ごと）", listAt(j, "rows"),
                 {{"方向", "direction"}, {"風向", "wind"}, {"階", "name"}, {"見付面積 (m²)", "area_m2", 2}, {"q (N/m²)", "q_n_m2", 0},
                  {"Cf", "cf", 2}, {"風圧力 (kN)", "force_kn", 2}, {"層せん断力 (kN)", "shear_kn", 2}}));
  add(a, tableOf("屋根の吹上げ", listAt(j, "roof"), {{"屋根", "name"}, {"下る向き", "faces"}, {"場所（軒の出を含む）", "where"}, {"勾配 (度)", "theta", 1}, {"Cf", "uplift_cf", 2}, {"吹上げ (N/m²)", "uplift_n_m2", 0}}));
}
void readWalls(const json& j, ReportAnswer& a) {
  a.text = "階の地震力・風圧力を各通りの剛性で分け、ねじれの補正を掛けて、通りの短期許容せん断耐力と比べる。";
  for (const auto& s : listAt(j, "storeys"))
    for (const auto& d : listAt(s, "directions")) {
      const std::string where = wordsAt(s, "name") + " " + wordsAt(d, "direction") + " 方向";
      auto t = tableOf("耐力壁線の検定（" + where + "）", listAt(d, "lines"),
                       {{"通り", "name"}, {"Qa (kN)", "qa_kn", 2}, {"剛性 (kN/m)", "d_kn_m", 0}, {"ねじれ α", "alpha", 2}, {"地震 Q (kN)", "qe_kn", 2},
                        {"風 Q (kN)", "qw_kn", 2}, {"検定比 地震", "earthquake_ratio", 2, false, true}, {"検定比 風", "wind_ratio", 2, false, true}, {"状態", "status", 0, true}});
      const std::string twist = wordsAt(d, "eccentricity_status");
      if (const auto e = numberAt(d, "eccentricity")) {
        const bool near15 = twist != "within" && fixed(*e, 2) == "0.15", near30 = twist == "over" && fixed(*e, 2) == "0.30";
        t.notes.push_back("偏心率 " + fixed(*e, near15 || near30 ? 4 : 2) + "（" +
                          (twist == "within_with_torsion" ? "0.15 を超え 0.3 以下。ねじれの割増しを入れて検定" : twist == "over" ? "0.3 を超える" : reportStateWord(twist)) + "）");
      }
      const std::string why = joined(at(d, "reasons"));
      if (!why.empty()) t.notes.push_back(why);
      add(a, std::move(t));
      for (const auto& l : listAt(d, "lines")) {
        bool any = false;
        for (const auto& [key, load] : {std::pair<const char*, const char*>{"earthquake_ratio", "地震時"}, {"wind_ratio", "暴風時"}})
          if (const auto r = numberAt(l, key)) {
            a.ratios.push_back(ratioOf("耐力壁線", where + " " + wordsAt(l, "name"), "せん断", load, *r, stateOf(*r)));
            any = true;
          } else if (numberAt(l, "earthquake_ratio") || numberAt(l, "wind_ratio"))  // the other load of the two is still open
            a.ratios.push_back(ratioOf("耐力壁線", where + " " + wordsAt(l, "name"), "せん断", load, nullptr, "not_evaluated"));
        if (!any) a.ratios.push_back(ratioOf("耐力壁線", where + " " + wordsAt(l, "name"), "せん断", "―", nullptr, "not_evaluated"));
      }
      if (listAt(d, "lines").empty()) a.ratios.push_back(ratioOf("耐力壁線", where, "せん断", "―", nullptr, "not_evaluated"));
      // Over 0.3 is over though every line holds (the chapter's own answer).
      if (twist == "over") a.ratios.push_back(ratioOf("耐力壁線", where, "偏心率（0.3 以下）", "地震時", numberAt(d, "eccentricity") ? json(*numberAt(d, "eccentricity") / 0.3) : json(nullptr), "over"));  // lane structcalc1: over its limit by this much, so that the chapter's worst is not another line's 以内
    }
}
void readFloor(const json& j, ReportAnswer& a) {
  a.text = "各階の水平構面を耐力壁線で支えた梁とみて、せん断と外周の接合部の引張りを確かめる。";
  for (const auto& s : listAt(j, "storeys"))
    for (const auto& d : listAt(s, "directions")) {
      const std::string where = wordsAt(s, "name") + " " + wordsAt(d, "direction") + " 方向";
      add(a, tableOf("水平構面のせん断（" + where + "）", listAt(d, "bays"),
                     {{"区間", "name"}, {"長さ (m)", "width_m", 2}, {"許容 Qa (kN)", "qa_kn", 2}, {"検定比", "ratio", 2, false, true}, {"状態", "status", 0, true},
                      {"内容", "text"}}));
      for (const auto& b : listAt(d, "bays"))
        a.ratios.push_back(ratioOf("水平構面", where + " " + wordsAt(b, "name"), "せん断", "短期",  // no strength and no force: 0
                                   wordsAt(b, "status") == "within" && at(b, "ratio").is_null() ? json(0.0) : at(b, "ratio"), wordsAt(b, "status")));
    }
  const auto joint = [&](const char* key, const std::string& title, const std::string& part) {
    add(a, tableOf(title, listAt(j, key),
                   {{"階", "storey"}, {"方向", "direction"}, {"横架材", "beam_word"}, {"所", "place"}, {"見る物", "what"}, {"検定比", "ratio", 2, false, true}, {"状態", "status", 0, true}, {"内容", "text"}}));
    for (const auto& r : listAt(j, key))
      a.ratios.push_back(ratioOf(part, wordsAt(r, "storey") + " " + wordsAt(r, "direction") + " 方向 " + wordsAt(r, "beam_word") + (wordsAt(r, "place").empty() ? "" : "（" + wordsAt(r, "place") + "）"), "引張り", "短期", at(r, "ratio"), wordsAt(r, "status")));
  };
  joint("joints", "横架材の継手・仕口の引張り", "横架材の接合部");
  joint("brace_tops", "筋かいが取り付く梁端の引張り", "梁端の接合部");
}
void readJoints(const json& j, ReportAnswer& a) {
  a.text = "柱の両側の壁のせん断力の差から柱頭・柱脚の引抜き力を求め、付けた金物の短期許容引張耐力と比べる（平成12年建設省告示第1460号）。";
  draw::Table t;
  t.title = "柱頭・柱脚の引抜き";
  t.headers = {"階", "柱番号", "Nw (kN)", "端", "引抜き力 (kN)", "金物", "短期許容 (kN)", "検定比", "状態"};
  // The number is the 柱番号 of this table and of the 柱頭柱脚金物算定表; the grid says where it stands.
  const auto standsAt = [](const json& c) {
    const json& p = at(c, "at");
    if (!p.is_array() || p.size() < 2 || !p[0].is_number() || !p[1].is_number()) return std::string();
    return "（X " + std::to_string(std::llround(p[0].get<double>())) + "・Y " + std::to_string(std::llround(p[1].get<double>())) + "）";
  };
  draw::Table lifted;  // lane structfig1: the vertical loads alone
  lifted.title = "柱頭・柱脚を引き上げる力（長期・積雪時、壁の力なし）";
  lifted.headers = {"階", "柱番号", "端", "荷重", "引き上げる力 (kN)", "金物", "長期許容 (kN)", "検定比", "状態"};
  for (const auto& c : listAt(j, "columns"))
    for (const auto& [end, word] : {std::pair<const char*, const char*>{"head", "柱頭"}, {"foot", "柱脚"}}) {
      const json& e = at(c, std::string("ends.") + end);
      if (!e.is_object()) continue;
      const std::string pushed = wordsAt(e, "short_status"), status = pushed.empty() ? wordsAt(e, "status") : pushed, place = wordsAt(c, "floor") + " 柱番号 " + cell(at(c, "number"), 0) + standsAt(c);
      const json& ratio = at(e, "combined").is_number() ? at(e, "combined") : at(e, "ratio");
      t.rows.push_back({wordsAt(c, "floor"), cell(at(c, "number"), 0), cell(at(c, "nw_kn"), 2), word, cell(at(e, "pull_kn"), 2), cell(at(e, "mark"), 0),
                        cell(at(e, "ta_kn"), 1), ratioCell(ratio, status), reportStateWord(status)});
      if (status != "none") a.ratios.push_back(ratioOf(word, place, "引抜き", "短期", ratio, status));
      for (const auto& v : listAt(e, "vertical")) {
        const std::string is = wordsAt(v, "status");
        lifted.rows.push_back({wordsAt(c, "floor"), cell(at(c, "number"), 0), word, wordsAt(v, "label"), cell(at(v, "pull_kn"), 2), cell(at(e, "mark"), 0), cell(at(v, "ta_long_kn"), 1),
                               ratioCell(at(v, "ratio"), is), reportStateWord(is)});
        a.ratios.push_back(ratioOf(word, place, "引き上げ", wordsAt(v, "label"), at(v, "ratio"), is));
      }
    }
  add(a, std::move(t));
  if (!lifted.rows.empty()) add(a, std::move(lifted));
  add(a, tableOf("筋かい端部の引張り", listAt(j, "braces"),
                 {{"階", "storey"}, {"方向", "direction"}, {"許容 (kN)", "capacity_kn", 2}, {"検定比", "ratio", 2, false, true}, {"状態", "status", 0, true}, {"内容", "text"}}));
  for (const auto& b : listAt(j, "braces"))
    a.ratios.push_back(ratioOf("筋かい端部", cell(at(b, "storey"), 0) + " 階 " + wordsAt(b, "direction") + " 方向", "引張り", "短期", at(b, "ratio"), wordsAt(b, "status")));
}
// Lane member1's rows. Members that read the same (storey, name, section, length, every ratio) are one block with their number; a
// block with nothing worked out is one row.
void readMembers(const json& j, ReportAnswer& a, const char* group) {
  const bool beams = std::string(group) == "beam";
  const std::string part = beams ? "横架材" : "柱";
  a.text = "令第82条第二号の組合せごとに、応力度を令第89条の許容応力度と比べる" + std::string(beams ? "（たわみは令第82条第四号）。" : "（圧縮は座屈を見る）。");
  draw::Table t;
  t.title = beams ? "横架材の断面検定" : "柱の断面検定";
  t.headers = {"階", "部材", "断面 (mm)", "長さ (mm)", "本数", "組合せ", "曲げ", beams ? "梁のせん断" : "せん断", beams ? "たわみ" : "圧縮", "状態"};
  using Rows = std::vector<std::vector<std::string>>;
  std::vector<std::pair<Rows, int>> blocks;
  bool unloaded = false;
  for (const auto& m : listAt(j, "members")) {
    if (wordsAt(m, "group") != group) continue;
    const std::string section = cell(at(m, "section.width_mm"), 0) + "×" + cell(at(m, "section.depth_mm"), 0), where = wordsAt(m, "place");
    const std::string storey = cell(at(m, "storey"), 0);
    const std::string place = storey + (at(m, "storey").is_number() ? " 階" : "") + " " + wordsAt(m, "name") + " " + section + (where.empty() ? "" : "　" + where);
    Rows rows;
    bool worked = false, over = false;
    const auto row = [&](const std::string& load, const std::string& bending, const std::string& shear, const std::string& last, const std::string& status) {
      const bool first = rows.empty();
      rows.push_back({first ? storey : "", first ? wordsAt(m, "name") : "", first ? section : "", first ? (numberAt(m, "length_mm").value_or(0) > 0 ? cell(at(m, "length_mm"), 0) : "―") : "", "", load, bending, shear, last,
                      reportStateWord(status)});
    };
    for (const auto& c : listAt(m, "cases")) {
      const auto of = [&](const char* what) { return numberAt(c, std::string(what) + ".ratio"); };
      // The lane rounds its ratios (1.0004 is 1.0 in its answer): its own word tells that the case is over; the greatest is the one then.
      double greatest = -1;
      for (const char* key : {"compression", "bending", "shear"}) greatest = std::max(greatest, of(key).value_or(-1));
      const auto isOver = [&](double r) { return r > 1.0 + 1e-9 || (wordsAt(c, "status") == "over" && greatest <= 1.0 + 1e-9 && r >= greatest); };
      const auto text = [&](const char* what) {
        const json& one = at(c, what);
        const std::string ratio = at(one, "ratio").is_number() ? reportRatioText(at(one, "ratio").get<double>(), isOver(at(one, "ratio").get<double>())) : cell(at(one, "ratio"), 2);
        return at(one, "stress").is_number() && at(one, "allowable").is_number() ? cell(at(one, "stress"), 2) + "/" + cell(at(one, "allowable"), 2) + "＝" + ratio : ratio;
      };
      const std::string label = wordsAt(c, "label");
      const double most = greatest;
      std::string status = wordsAt(c, "status");
      // Nothing on it at all: the roof or the floor over it is not in the model, not a member that holds.
      if (beams && most == 0 && status == "within") status = "not_evaluated", unloaded = true;
      const bool open = status == "not_evaluated" || !listAt(c, "missing").empty();
      worked = worked || most >= 0;
      row(label, text("bending"), text("shear"), beams ? "" : text("compression"), status);
      if (status == "not_evaluated") {
        a.ratios.push_back(ratioOf(part, place, "―", label, nullptr, status));
        continue;
      }
      for (const auto& [key, what] : {std::pair<const char*, const char*>{"compression", "圧縮"}, {"bending", "曲げ"}, {"shear", beams ? "梁のせん断" : "せん断"}})
        if (const auto r = of(key)) over = isOver(*r) || over, a.ratios.push_back(ratioOf(part, place, what, label, *r, isOver(*r) ? "over" : stateOf(*r, open)));
      if (status == "over" && most < 0) a.ratios.push_back(ratioOf(part, place, "―", label, nullptr, status)), over = true;
    }
    if (const auto r = numberAt(m, "deflection.ratio")) {
      row("使用上の支障", "", "", ratioCell(*r, wordsAt(m, "deflection.status")), wordsAt(m, "deflection.status"));
      over = over || wordsAt(m, "deflection.status") == "over";
      a.ratios.push_back(ratioOf(part, place, "たわみ", "使用上の支障", *r, wordsAt(m, "deflection.status")));
      worked = true;
    }
    if (wordsAt(m, "status") == "over" && !over) {  // by a rule of its own (有効細長比 150), not by a stress
      row("組合せによらない", "", "", "", "over");
      a.ratios.push_back(ratioOf(part, place, wordsAt(m, "reason").empty() ? "組合せによらない決まり" : wordsAt(m, "reason"), "―", nullptr, "over"));
      worked = true;
    }
    if (!worked && rows.size() > 1) rows.resize(1), rows[0][5] = "どの組合せも";
    if (!rows.empty()) {
      const auto same = std::find_if(blocks.begin(), blocks.end(), [&](const auto& b) { return b.first == rows; });
      if (same == blocks.end()) blocks.push_back({std::move(rows), 1});
      else ++same->second;
    }
    if (wordsAt(m, "status") == "not_evaluated") {
      if (joined(at(m, "missing")).empty()) once(a.missing, wordsAt(m, "reason"));
      else lines(a.missing, at(m, "missing"));
    }
  }
  for (auto& [rows, count] : blocks) {
    rows[0][4] = std::to_string(count);
    for (auto& r : rows) t.rows.push_back(std::move(r));
  }
  t.notes = {"数字は検定比（応力度÷許容応力度）。1.00 以下が「以内」。同じ中身の部材は 1 つにまとめて本数を書く。",
             "曲げ・せん断・圧縮は、生ずる応力度／許容応力度 (N/mm²)＝検定比。",
             "「未評価」の行の数字は、今入っている力だけの比。足りない力を足すと大きくなる事がある。"};
  if (unloaded) once(a.missing, "載る荷重が 0 の横架材がある（上に屋根・床がモデルに無いか、荷重が未入力）");
  add(a, std::move(t));
}
// Lane beam2: each span's checks; a row for the greatest of each kind, the formulas are on its own screen.
void readBeamDetails(const json& j, ReportAnswer& a) {
  a.text = "欠き取りの残る断面・梁の上の耐力壁・継手と仕口が受ける力・たわみの荷重を、支えの間ごとに確かめる（断面だけの検定は「横架材の断面検定」）。";
  draw::Table t;
  t.title = "横架材の欠き取り・耐力壁・仕口・たわみ";
  t.headers = {"階", "部材", "所", "支えの間 (mm)", "見る事", "組合せ", "検定比", "状態"};
  bool differs = false;  // lane structbase2: a joint that takes more than the beam's own shear
  for (const auto& beam : listAt(j, "beams"))
    for (const auto& span : listAt(beam, "spans")) {
      const std::string storey = at(beam, "storey").is_string() ? wordsAt(beam, "storey") : cell(at(beam, "storey"), 0);
      const std::string place = storey + " " + wordsAt(beam, "name") + "　" + wordsAt(beam, "place") + "（" + cell(at(span, "index"), 0) + " 番目の間）";
      lines(a.missing, at(span, "missing"));
      const json& checks = listAt(span, "checks");
      bool first = true;
      const auto put = [&](const std::string& what, const std::string& label, const json& ratio, const std::string& status) {
        t.rows.push_back({first ? storey : "", first ? wordsAt(beam, "name") : "", first ? wordsAt(beam, "place") : "", first ? cell(at(span, "span_mm"), 0) : "", what, label, ratioCell(ratio, status), reportStateWord(status)});
        first = false;
        a.ratios.push_back(ratioOf("横架材", place, what, label, ratio, status));
      };
      for (const auto& [kind, name, own] : {std::tuple<const char*, const char*, bool>{"bending", "欠き取り・耐力壁の曲げ", false}, {"shear", "仕口が受ける力", false}, {"shear", "梁のせん断（耐力壁が載る時）", true}, {"deflection", "たわみ", false}}) {
        const json* most = nullptr;
        for (const auto& c : checks)
          if (wordsAt(c, "what") == kind && (wordsAt(c, "name") == "梁のせん断") == own && numberAt(c, "ratio") &&
              (!most || *numberAt(c, "ratio") > *numberAt(*most, "ratio") || (*numberAt(c, "ratio") == *numberAt(*most, "ratio") && wordsAt(c, "status") == "over"))) most = &c;
        if (most) put(name, wordsAt(*most, "label"), at(*most, "ratio"), wordsAt(*most, "status")), differs = differs || !wordsAt(*most, "why").empty();
      }
      if (wordsAt(span, "status") == "not_evaluated") put("この間の残り", "", json(), "not_evaluated");  // something of it is still open
    }
  if (differs)
    t.notes.push_back("「仕口が受ける力」が「梁のせん断」（横架材の断面検定）より大きい所は、支えの真下が柱でない（梁が受ける、通し柱の横に付く、決められない）端で、支えの真上と支えの外の荷重も仕口が受けると見た所。");
  add(a, std::move(t));
}
void readPosts(const json& j, ReportAnswer& a) {
  a.text = "屋根・床・壁の荷重を横架材から柱へ集めて軸力を出し、座屈を見た圧縮、面外の風との組合せ、柱脚のめり込みを確かめる。";
  const auto whereOf = [](const json& c) {  // (the lane's place begins with the storey already)
    const std::string storey = cell(at(c, "storey"), 0) + " 階", place = wordsAt(c, "place");
    return place.rfind(storey, 0) == 0 ? place : storey + " " + place;
  };
  const auto put = [&](const char* list, const std::string& title, const std::string& part) {
    bool anyLifted = false;
    draw::Table t;
    t.title = title;
    t.headers = {"階", "所", part == "柱" ? "断面 (mm)" : "受ける材", "決まる組合せ", "軸力 (kN)", "検定比", "状態"};
    for (const auto& c : listAt(j, list)) {
      const std::string storey = cell(at(c, "storey"), 0);
      const json* worst = nullptr;
      const json* lifted = nullptr;
      double most = -1;
      for (const auto& k : listAt(c, "cases")) {
        if (wordsAt(k, "status") == "not_needed") continue;
        const bool pulled = wordsAt(k, "kind") == "tension";  // lane structfig1: no 圧縮 there
        if (pulled && !lifted) lifted = &k, anyLifted = true;
        double r = -1;
        for (const char* key : {"combined.ratio", "combined", "compression.ratio", "bending.ratio", "bearing.ratio", "ratio"})
          if (const auto v = numberAt(k, key)) r = std::max(r, *v);
        if (r > most || (worst && r == most && wordsAt(k, "status") == "over")) most = r, worst = &k;
        if (r <= 1.0 + 1e-9 && wordsAt(k, "status") == "not_evaluated")
          a.ratios.push_back(ratioOf(part, whereOf(c), pulled ? "引張り（圧縮の検定は無し）" : "―", wordsAt(k, "label"), nullptr, "not_evaluated"));
      }
      const json* tells = worst ? worst : lifted;  // (nothing to compare: the pull is told, not left as a blank)
      const json& section = at(c, "section");
      t.rows.push_back({storey, wordsAt(c, "place"),
                        part != "柱" ? wordsAt(c, "on_name") : section.is_object() ? cell(at(section, "width_mm"), 0) + "×" + cell(at(section, "depth_mm"), 0) : cell(section, 0),
                        tells ? wordsAt(*tells, "label") : "―", tells ? cell(at(*tells, "n_kn"), 2) : "―",
                        most >= 0 ? reportRatioText(most, worst && wordsAt(*worst, "status") == "over") : lifted ? "引張り" : "―",
                        reportStateWord(wordsAt(c, "status"))});
      if (worst && (most > 1.0 + 1e-9 || wordsAt(*worst, "status") != "not_evaluated")) a.ratios.push_back(ratioOf(part, whereOf(c), part != "柱" ? "めり込み" : wordsAt(*worst, "kind") == "tension" ? (worst->contains("bending") ? "引張りと面外の風の曲げ" : "引張り") : "圧縮（座屈・面外の風）", wordsAt(*worst, "label"), most, wordsAt(*worst, "status") == "over" ? "over" : stateOf(most)));
      else if (!worst && (listAt(c, "cases").empty() || wordsAt(c, "status") == "within"))  // nothing compared: not a pass, and not left out
        a.ratios.push_back(ratioOf(part, whereOf(c), "―", "―", nullptr, "not_evaluated"));
      lines(a.missing, at(c, "missing"));
    }
    t.notes = {"所ごとに検定比の一番大きい組合せ。1.00 以下が「以内」。"};
    if (anyLifted) t.notes.push_back("「引張り」：柱を引き上げる側の軸力（負の値）。引張り（圧縮の検定は無し）。検定比は柱の材の引張り。引抜きは柱頭・柱脚と土台・アンカーボルトの検定で見る。");
    add(a, std::move(t));
  };
  put("columns", "柱の軸力と座屈", "柱");
  put("bearings", "柱脚のめり込み", "めり込み");
  if (const std::string balance = wordsAt(j, "balance.text"); !balance.empty()) once(a.notes, balance);
}
void readSill(const json& j, ReportAnswer& a) {
  a.text = "柱の引抜き力による土台の曲げ・せん断と、アンカーボルトの引張り・めり込み・せん断を確かめる。";
  const auto put = [&](const char* list, const std::string& title, const std::string& part, const std::vector<Column>& columns) {
    add(a, tableOf(title, listAt(j, list), columns));
    for (const auto& r : listAt(j, list)) {
      if (wordsAt(r, "status") == "not_needed") continue;
      const std::string place = !wordsAt(r, "place").empty() ? wordsAt(r, "place") : !wordsAt(r, "name").empty() ? wordsAt(r, "name") : wordsAt(r, "key");
      for (const auto& v : listAt(r, "vertical"))  // lane structfig1: the loads that lift the column with no push on the walls
        a.ratios.push_back(ratioOf(part, place, std::string(list) == "anchors" ? "引張り・めり込み" : "曲げ・せん断", wordsAt(v, "label"), at(v, "ratio"), wordsAt(v, "status")));
      const std::string word = !wordsAt(r, "short_status").empty() ? wordsAt(r, "short_status") : wordsAt(r, "status");
      if (word == "not_needed") continue;
      double most = -1;
      for (const char* key : {"ratio", "bending.ratio", "shear.ratio", "washer.ratio", "tension.ratio"})
        if (const auto v = numberAt(r, key)) most = std::max(most, *v);
      a.ratios.push_back(ratioOf(part, place, std::string(list) == "lines" ? "せん断" : std::string(list) == "anchors" ? "引張り・めり込み" : "曲げ・せん断", "短期",
                                 most >= 0 ? json(most) : json(nullptr), word));
    }
  };
  put("columns", "土台の曲げ・せん断", "土台",
      {{"柱の所", "place"}, {"金物", "mark"}, {"引抜き (kN)", "pull_kn", 2}, {"状態", "status", 0, true}, {"計算", "text"}});
  put("anchors", "アンカーボルトの引張り", "アンカーボルト",
      {{"径", "size"}, {"柱の所", "place"}, {"引張り (kN)", "demand_kn", 2}, {"付着 (kN)", "bond_kn", 2}, {"鋼材 (kN)", "steel_kn", 2}, {"状態", "status", 0, true}, {"計算", "text"}});
  put("lines", "アンカーボルトのせん断（通りごと）", "アンカーボルト",
      {{"通り", "name"}, {"M12", "m12", 0}, {"M16", "m16", 0}, {"Q (kN)", "q_kn", 2}, {"許容 (kN)", "capacity_kn", 2}, {"検定比", "ratio", 2, false, true}, {"状態", "status", 0, true}});
}
void readGround(const json& j, ReportAnswer& a) {
  a.text = "地盤（令第93条、平成13年国土交通省告示第1113号）・鉄筋（令第90条）・コンクリート（令第91条）の許容応力度と、平均の接地圧。";
  add(a, tableOf("許容応力度と接地圧", listAt(j, "rows"), {{"区分", "part"}, {"項目", "item"}, {"内容", "value"}, {"根拠", "basis"}, {"状態", "state"}}));
  for (const auto& [key, load] : {std::pair<const char*, const char*>{"long", "長期"}, {"short", "短期"}}) {
    const std::string path = std::string("contact.") + key;
    if (const auto r = numberAt(j, path + ".ratio")) a.ratios.push_back(ratioOf("地盤", "底盤の全体", "平均の接地圧", load, *r, stateOf(*r)));
    else {
      a.ratios.push_back(ratioOf("地盤", "底盤の全体", "平均の接地圧", load, nullptr, "not_evaluated"));
      a.missing.push_back(std::string("平均の接地圧（") + load + "）：底盤に掛かる力・底の面積・地盤の" + load + "の許容応力度のうち、まだ決まっていない物（表の「接地圧」の行）");
    }
    for (const auto& p : listAt(j, "contact.parts"))  // the parts the person gave: each is a check of its own
      if (const auto r = numberAt(p, std::string(key) + ".ratio")) a.ratios.push_back(ratioOf("地盤", wordsAt(p, "name"), "平均の接地圧", load, *r, stateOf(*r)));
  }
}
void readPressure(const json& j, ReportAnswer& a) {
  a.text = "基礎の区画ごとの長期の接地圧と、全体を 1 つの剛体とみた短期の接地圧・転倒を確かめる。";
  add(a, tableOf("長期の接地圧（区画ごと）", listAt(j, "regions"),
                 {{"区画", "name"}, {"面積 (m²)", "area_m2", 2}, {"建物 (kN)", "building_kn", 2}, {"接地圧 (kN/m²)", "pressure_kn_m2", 2},
                  {"有効な地耐力 (kN/m²)", "effective_kn_m2", 2}, {"検定比", "ratio", 2, false, true}, {"状態", "status", 0, true}}));
  for (const auto& r : listAt(j, "regions")) a.ratios.push_back(ratioOf("地盤", wordsAt(r, "name"), "接地圧", "長期", at(r, "ratio"), wordsAt(r, "status")));
  if (const json whole = at(j, "whole_long"); whole.is_object()) {  // lane structaudit2: the whole base tilted by the weights' own offset
    add(a, tableOf("長期の接地圧（底盤全体の偏り）", json::array({whole}),
                   {{"重さ (kN)", "total_kn", 2}, {"ずれ X (m)", "offset_x_m", 3}, {"ずれ Y (m)", "offset_y_m", 3}, {"端の圧 (kN/m²)", "pressure_kn_m2", 2},
                    {"地耐力 (kN/m²)", "allowable_kn_m2", 2}, {"検定比", "ratio", 2, false, true}, {"状態", "status", 0, true}}));
    a.ratios.push_back(ratioOf("地盤", "底盤全体の偏り", "接地圧", "長期", at(whole, "ratio"), wordsAt(whole, "status")));
  }
  if (const json snow = at(j, "snow"); snow.is_object()) {  // lane structfig1: 令第82条の表 G + P + S
    add(a, tableOf("積雪時の短期の接地圧（区画ごと）", listAt(snow, "regions"),
                   {{"区画", "name"}, {"積雪 S (kN)", "snow_kn", 2}, {"接地圧 (kN/m²)", "pressure_kn_m2", 2}, {"有効な地耐力・短期 (kN/m²)", "effective_kn_m2", 2}, {"検定比", "ratio", 2, false, true}, {"状態", "status", 0, true}}));
    for (const auto& r : listAt(snow, "regions")) a.ratios.push_back(ratioOf("地盤", wordsAt(r, "name"), "接地圧", "積雪時", at(r, "ratio"), wordsAt(r, "status")));
    if (listAt(snow, "regions").empty()) a.ratios.push_back(ratioOf("地盤", "区画", "接地圧", "積雪時", json(), wordsAt(snow, "status")));
    if (const json whole = at(snow, "whole"); whole.is_object()) a.ratios.push_back(ratioOf("地盤", "底盤全体の偏り", "接地圧", "積雪時", at(whole, "ratio"), wordsAt(whole, "status")));
  }
  draw::Table t;
  t.title = "短期の接地圧と転倒";
  t.headers = {"方向", "荷重", "転倒モーメント (kN·m)", "検定比", "状態", "計算"};
  for (const auto& o : listAt(j, "overturning")) {
    const std::string load = wordsAt(o, "cause") == "wind" ? "暴風時" : "地震時";
    t.rows.push_back({wordsAt(o, "direction"), load, cell(at(o, "moment_knm"), 1), ratioCell(at(o, "ratio"), wordsAt(o, "status")), reportStateWord(wordsAt(o, "status")), joined(at(o, "lines"), "\n")});
    a.ratios.push_back(ratioOf("地盤", "全体 " + wordsAt(o, "direction") + " 方向", "接地圧・転倒", load, at(o, "ratio"), wordsAt(o, "status")));
  }
  add(a, std::move(t));
}
void readRoute(const json& j, ReportAnswer& a) {
  a.text = wordsAt(j, "reason");
  add(a, tableOf("規模と構造計算の要否", listAt(j, "steps"), {{"見る事", "question"}, {"この建物", "value"}, {"境", "limit"}, {"答え", "answer"}, {"根拠", "basis"}}));
  add(a, tableOf("仕様規定の扱い", listAt(j, "rules"), {{"条", "article"}, {"規定", "title"}, {"今", "now"}, {"根拠", "basis"}}));
  // The book's calculation (令第82条各号・第82条の4) is not enough by itself for these: the book must not read as done.
  const std::string method = wordsAt(j, "method");
  if (method == "time_history" || method == "lateral_capacity" || method == "allowable_stress_plus")
    once(a.missing, "この規模（法第20条第1項" + wordsAt(j, "clause") + "）に要る計算：" + wordsAt(j, "method_label") + "。この計算書の章（令第82条各号・第82条の4）だけでは足りません");
  if (wordsAt(j, "scope") == "要確認") once(a.missing, wordsAt(j, "reason"));
  if (wordsAt(j, "facts.method") == "other") once(a.missing, "木造軸組工法ではない建物の計算（この計算書の章は軸組工法の物です）");
  if (const auto storeys = numberAt(j, "facts.storeys"), height = numberAt(j, "facts.height_m"); method == "allowable_stress" && storeys && *storeys >= 3 - 1e-9 && height && *height > 13.0 + 1e-9)
    once(a.missing, "3 階で高さ 13 m を超える時の、壁量充足率比か剛性率の確認（昭56建告1100号 第五）");
}
// A lane that gives its part of the book itself: {"report": {"text", "tables": [{title, headers, rows, notes}], "ratios": [{part,
// place, what, load, ratio, status}], "notes"}}: no reader is needed here.
bool readOwn(const json& j, ReportAnswer& a) {
  const json& r = at(j, "report");
  if (!r.is_object()) return false;
  a.text = wordsAt(r, "text");
  for (const auto& t : listAt(r, "tables")) {
    draw::Table table;
    table.title = wordsAt(t, "title");
    for (const auto& h : listAt(t, "headers")) table.headers.push_back(cell(h, 0));
    for (const auto& row : listAt(t, "rows")) {
      std::vector<std::string> cells;
      for (const auto& c : row) cells.push_back(c == "" ? std::string() : cell(c, 2));  // "" of a lane: the row above goes on
      cells.resize(table.headers.size());
      table.rows.push_back(std::move(cells));
    }
    lines(table.notes, at(t, "notes"));
    add(a, std::move(table));
  }
  for (const auto& x : listAt(r, "ratios"))
    a.ratios.push_back(ratioOf(wordsAt(x, "part"), wordsAt(x, "place"), wordsAt(x, "what"), wordsAt(x, "load"), at(x, "ratio"),
                               wordsAt(x, "status").empty() && at(x, "ratio").is_number() ? stateOf(at(x, "ratio").get<double>()) : wordsAt(x, "status")));
  lines(a.notes, at(r, "notes"));
  return true;
}
// Lane eave1: {members, joints, wind_beams, roofing}: rows with their cases.
void readEaves(const json& j, ReportAnswer& a) {
  a.text = "軒先・けらばの吹上げによる垂木・軒桁等の曲げと接合部の引張り（令第87条、平成12年建設省告示第1454号）、屋根ふき材（令第82条の4、告示第1458号）を確かめる。" + wordsAt(j, "wind.text") + "。" + wordsAt(j, "cladding.text") + "。";
  for (const auto& [key, title, part] : std::vector<std::tuple<std::string, std::string, std::string>>{{"members", "軒先・けらばの部材", "軒先"},
                                                                                                      {"joints", "垂木などの接合部（吹上げ）", "軒先"},
                                                                                                      {"roofing", "屋根ふき材（令第82条の4）", "屋根ふき材"}}) {
    draw::Table t;
    t.title = title;
    t.headers = {"部位", "所", "一番大きい比", "状態", "計算"};
    for (const auto& r : listAt(j, key)) {
      const std::string name = wordsAt(r, "name") + (wordsAt(r, "section").empty() ? "" : " " + wordsAt(r, "section")), place = wordsAt(r, "place");
      std::vector<std::string> how;
      std::string status = wordsAt(r, "status");
      for (const auto& c : listAt(r, "cases"))
        if (wordsAt(c, "status") == "over") status = "over";  // (the row's own word comes from a rounded ratio)
      once(how, wordsAt(r, "text"));
      for (const auto& c : listAt(r, "cases")) {
        once(how, wordsAt(c, "label") + "：" + wordsAt(c, "text"));
        a.ratios.push_back(ratioOf(part, name + (place.empty() ? "" : "（" + place + "）"), wordsAt(c, "label"), "暴風時", at(c, "ratio"), wordsAt(c, "status")));
      }
      if (listAt(r, "cases").empty() || wordsAt(r, "status") == "not_evaluated")
        a.ratios.push_back(ratioOf(part, name + (place.empty() ? "" : "（" + place + "）"), "検定", "暴風時", nullptr, wordsAt(r, "status")));
      std::string worked;
      for (const auto& h : how) worked += (worked.empty() ? "" : "\n") + h;
      t.rows.push_back({name, place, ratioCell(at(r, "ratio"), status), reportStateWord(status), worked.empty() ? joined(at(r, "missing")) : worked});
      for (const auto& m : listAt(r, "missing"))
        if (m.is_string()) once(a.missing, m.get<std::string>());
    }
    add(a, std::move(t));
  }
  // Lane windbeam1: the 耐風梁 are checked with their sideways span and what is cut out of them in 「横架材」; not twice.
  if (!listAt(j, "wind_beams").empty()) a.notes.push_back("耐風梁は「横架材」の章の「耐風梁・外周の柱・横架材の軸力」で確かめます");
  lines(a.missing, at(j, "wind.missing"));
}
// Lane fbeam1: rows [{part, item, value, basis, state}] (its own table), and the checks of the beams, slabs and footings.
void readFoundationBeams(const json& j, ReportAnswer& a) {
  a.text = "接地圧と耐力壁の柱脚の力による、基礎梁と底盤の曲げ・せん断を確かめる。";
  add(a, tableOf("基礎梁・底盤の検定", listAt(j, "rows"), {{"区分", "part"}, {"項目", "item"}, {"内容", "value"}, {"根拠", "basis"}, {"状態", "state"}}));
  const auto take = [&](const json& checks, const std::string& part, const std::string& place) {
    for (const auto& c : checks) {
      const std::string what = wordsAt(c, "name");
      a.ratios.push_back(ratioOf(part, place, what, what.find("短期") != std::string::npos ? "短期" : what.find("長期") != std::string::npos ? "長期" : "―", at(c, "ratio"),
                                 wordsAt(c, "status")));
    }
  };
  for (const auto& [key, part] : {std::pair<const char*, const char*>{"beams", "基礎ばり"}, {"slabs", "底盤"}, {"footings", "底盤"}})
    for (const auto& one : listAt(j, key)) {
      take(listAt(one, "checks"), part, wordsAt(one, "name"));
      for (const auto& o : listAt(one, "openings")) take(listAt(o, "checks"), part, wordsAt(one, "name") + " " + wordsAt(o, "name"));
    }
}
// No reader and no "report": the rows the lanes' answers have in common ({part, item, value, basis, state}).
void readAny(const json& j, ReportAnswer& a) {
  a.text = wordsAt(j, "text");
  add(a, tableOf("計算の結果", listAt(j, "rows"), {{"区分", "part"}, {"項目", "item"}, {"内容", "value"}, {"根拠", "basis"}, {"状態", "state"}}));
}

}  // namespace

std::string reportRatioText(double ratio, bool over) {
  const std::string text = fixed(ratio, 2);
  if ((!over && ratio <= 1.0 + 1e-9) || text != "1.00") return text;
  for (const int d : {3, 4})
    if (const std::string longer = fixed(ratio, d); std::stod(longer) > 1.0) return longer;
  return "1.00 超";
}
std::string reportStateWord(const std::string& status) {
  if (status == "within" || status == "ok" || status == "pass") return "以内";
  if (status == "over" || status == "fail") return "超える";
  if (status == "not_evaluated" || status == "partial" || status.empty()) return "未評価";
  if (status == "none" || status == "not_needed") return "対象外";
  return status;
}

const std::vector<ReportSlot>& reportSlots() {
  static const std::vector<ReportSlot> slots = [] {
    std::vector<ReportSlot> s{
        {"route", "policy", "構造計算の要否と仕様規定の扱い", "route1", "structural_route", {}},
        {"seismic", "seismic", "地震力（令第88条）", "seismic1", "seismic_load", {}},
        {"wind", "wind", "風圧力（令第87条）", "wind1", "wind_load", {}},
        {"wall_lines", "walls", "鉛直構面（耐力壁線）の検定", "wallasd1", "check_wall_lines", {}},
        {"diaphragm", "diaphragm", "水平構面の検定", "floor1", "floor_diaphragm", {}},
        {"joints", "joints", "柱頭・柱脚と筋かい端部の引抜き", "joint1", "column_joint_checks", {}},
        {"beams", "beams", "横架材の断面検定（長期・短期）", "member1", "member_checks", {}},
        {"beam_details", "beams", "横架材の継手・仕口・集中荷重", "beam2", "beam_detail_checks", {}},
        {"wind_beams", "beams", "耐風梁・外周の柱・横架材の軸力", "windbeam1", "wind_beam_checks", {}},
        {"columns", "columns", "柱の断面検定（長期・短期）", "member1", "member_checks", {}},
        {"posts", "columns", "柱の軸力・面外の風・めり込み", "post2", "column_post_checks", {}},
        {"sill", "sill", "土台・アンカーボルトの検定", "sill1", "sill_checks", {}},
        {"eaves", "roofing", "屋根ふき材・軒先の検定", "eave1", "eave_checks", {}},
        {"ground", "ground", "地盤・材料の許容応力度と接地圧", "ground2", "ground_stress", {}},
        {"pressure", "ground", "べた基礎の接地圧と転倒", "ground3", "foundation_pressure", {}},
        {"foundation_beams", "foundation", "基礎ばり・底盤の断面検定", "fbeam1", "foundation_beam_checks", {}},
    };
    for (auto& slot : s) {
      const std::string chapter = slot.id == "beams" || slot.id == "columns" ? "members" : slot.id;
      slot.read = [chapter](StructuralChain& chain) { return chain.answer(chapter); };
    }
    return s;
  }();
  return slots;
}

ReportAnswer reportAnswerOf(const ReportSlot& slot, const std::string& text) {
  ReportAnswer a;
  a.source = slot.title;
  a.command = slot.command;
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) {
    a.missing = {slot.title + "：計算の答えを読めませんでした"};
    return a;
  }
  try {
    if (readOwn(j, a)) {
    } else if (slot.id == "route") readRoute(j, a);
    else if (slot.id == "seismic") readSeismic(j, a);
    else if (slot.id == "wind") readWind(j, a);
    else if (slot.id == "wall_lines") readWalls(j, a);
    else if (slot.id == "diaphragm") readFloor(j, a);
    else if (slot.id == "joints") readJoints(j, a);
    else if (slot.id == "beams") readMembers(j, a, "beam");
    else if (slot.id == "columns") readMembers(j, a, "column");
    else if (slot.id == "beam_details") readBeamDetails(j, a);
    else if (slot.id == "posts") readPosts(j, a);
    else if (slot.id == "sill") readSill(j, a);
    else if (slot.id == "ground") readGround(j, a);
    else if (slot.id == "pressure") readPressure(j, a);
    else if (slot.id == "eaves") readEaves(j, a);
    else if (slot.id == "foundation_beams") readFoundationBeams(j, a);
    else readAny(j, a);
  } catch (const std::exception& e) {
    a = {};
    a.source = slot.title;
    a.command = slot.command;
    a.missing = {slot.title + "：計算の答えを読めませんでした（" + e.what() + "）"};
    return a;
  }
  lines(a.missing, at(j, "missing"));
  // Lane link1: what the calculation took from the ones before it, and what the person gave.
  if (const json& links = listAt(j, "links"); !links.empty()) {
    draw::Table t;
    t.title = "前の章から受けた値（人の入力がある物は、そちらを使う）";
    t.headers = {"受けた物", "どの計算から", "計算の値（件）", "人の入力（件）", "無い（件）", "無い訳"};
    int given = 0;
    for (const auto& l : links) {
      const auto count = [&](const char* key) { return at(l, key).is_number() ? at(l, key).get<int>() : 0; };
      given += count("given");
      t.rows.push_back({wordsAt(l, "what"), wordsAt(l, "from_title"), std::to_string(count("worked")), std::to_string(count("given")), std::to_string(count("none")), wordsAt(l, "why")});
    }
    a.tables.push_back(std::move(t));
    // The columns are checked by 「柱の軸力・面外の風・めり込み」: this one looks at the same forces again, unless the person gave it forces of
    // its own or it finds one over.
    if (slot.id == "columns" && given == 0 && std::none_of(a.ratios.begin(), a.ratios.end(), [](const auto& r) { return r.state == "超える"; })) a.reference = true;
  }
  // The state: what was compared (or worked out) against what is left open.
  const std::string status = wordsAt(j, "status");
  // The chapter's own answer and the book's never part: what makes the chapter over is over here too, though no row of it tells.
  if (status == "over" && std::none_of(a.ratios.begin(), a.ratios.end(), [](const auto& r) { return r.state == "超える"; }))
    a.ratios.push_back(ratioOf(slot.title, "この章", "この章の答え", "―", nullptr, "over"));
  int closed = 0, open = 0;
  for (const auto& r : a.ratios) (r.state == "以内" || r.state == "超える" ? closed : open) += r.state != "対象外";
  // What only the rows tell (each once): a chapter that is not evaluated always says what it lacks.
  if (open > 0 && a.missing.empty())
    for (const auto& m : missingWithin(j.dump())) once(a.missing, m);
  // Every row closed, and yet the chapter calls itself open: open.
  if (closed > 0 && open == 0 && a.missing.empty() && (status == "not_evaluated" || status == "partial")) a.missing.push_back(slot.title + "：この章の答えが未評価です（わけは、この章の画面にあります）");
  // Nothing compared is not 「以内」 (a check with no wall, no column ... in it).
  static const std::set<std::string> compares = {"wall_lines", "diaphragm", "joints", "pressure", "foundation_beams"};
  if (closed + open == 0 && compares.count(slot.id) && (status == "ok" || status == "within")) {
    if (a.missing.empty()) a.missing.push_back(slot.title + "：比べた所が 1 つもありません");
    a.state = kReportNotCalculated;
  } else if (closed + open > 0) a.state = open == 0 && a.missing.empty() ? kReportCalculated : closed > 0 ? kReportPartial : kReportNotCalculated;
  else if (status == "ok" || status == "within" || status == "over") a.state = a.missing.empty() ? kReportCalculated : kReportPartial;
  else if (slot.id == "route") a.state = a.missing.empty() ? kReportCalculated : kReportPartial;
  else a.state = kReportNotCalculated;
  for (const char* key : {"notes", "assumptions", "reading", "not_included", "way", "basis", "notice"}) lines(a.notes, at(j, key));
  // "参考値です（構造計算書ではありません…）。" is a screen's sentence; the book says it on its cover. What follows it stays.
  for (auto& n : a.notes) {
    if (n.rfind("参考値です。構造計算書", 0) == 0) {  // the other lanes' form of it: that sentence and the next
      const std::string stop = "。";
      const auto next = n.find(stop, n.find(stop) + stop.size());
      n = next == std::string::npos ? "" : n.substr(next + stop.size());
      continue;
    }
    const std::string end = "）。";
    const auto at = n.find("構造計算書ではありません");
    if (n.rfind("参考値です（", 0) != 0 || at == std::string::npos) continue;
    const auto stop = n.find(end, at);
    n = stop == std::string::npos ? "" : n.substr(stop + end.size());
  }
  a.notes.erase(std::remove(a.notes.begin(), a.notes.end(), std::string()), a.notes.end());
  return a;
}

}  // namespace sbr::doc
