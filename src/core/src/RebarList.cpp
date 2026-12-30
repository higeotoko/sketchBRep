// Lane rebarcorner1: the sheets of the bars' details, and 「鉄筋の一覧」.
#include <algorithm>
#include <cmath>

#include "FoundationSectionDraw.h"
#include "RebarPanels.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/FoundationDeepWork.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/Porch.h"

namespace sbr::doc {
using namespace rebar;
namespace {
constexpr const char* kUnjudged = "鉄筋の本数・長さが強さに足りるかは、確かめていません（未評価）。";
}

std::vector<RebarSheet> rebarDetailSheets(const Document& document) {
  std::vector<RebarSheet> out;
  const std::vector<Plan> plans = plansWithBars(document);
  bool first = true;
  for (const Plan& plan : plans) {
    const std::string whose = plans.size() > 1 ? plan.name + "・" : std::string();
    std::vector<Make> joints, rest;
    stemJointPanels(document, plan, joints), basePanels(document, plan, joints);
    std::vector<std::string> open;
    openingPanels(document, plan, first, rest, open);
    if (first) earthFloorPanels(document, plan, rest);
    std::vector<std::string> notes = jointNotes(document, plan);
    if (rest.empty()) notes.insert(notes.end(), open.begin(), open.end());  // (lane drawfix3: no sheet of openings to say it on)
    open.push_back(kUnjudged);
    notes.push_back("平面の図は、所ごとに向きを合わせて（回して・裏返して）使います。"), notes.push_back(kUnjudged);
    laySheets(whose + "立上り・底盤の隅の配筋", joints, notes, out);
    laySheets(whose + "開口・土間の配筋", rest, open, out);
    first = false;
  }
  return out;
}

draw::Table rebarListTable(const Document& document) {
  draw::Table t;
  t.title = "鉄筋の一覧";
  t.headers = {"鉄筋", "径・間隔（本数）", "使う所", "形", "端・重ね"};
  const std::vector<Plan> plans = plansWithBars(document);
  bool first = true;
  for (const Plan& plan : plans) {
    const std::string whose = plans.size() > 1 ? plan.name + "：" : std::string();
    const auto row = [&](const std::string& name, const std::string& size, const std::string& where, const std::string& shape, const std::string& ends) {
      t.rows.push_back({whose + name, size, where, shape, ends});
    };
    const auto size = [&](const char* key) {
      const json& j = plan.bars.at(key);
      const RebarBar bar = *plan.bar(key);
      if (j.contains("pitch")) return bar.text + "@" + figure(j.at("pitch").get<double>()) + (j.value("both_ways", false) ? " 縦横" : "") + (j.value("layers", 1) == 2 ? "・ダブル" : "");
      return std::to_string(std::max(1, j.value("count", 1))) + "-" + bar.text;
    };
    const auto ends = [&](const char* key, bool lap, bool hold) {
      const double d = plan.bar(key)->dia;
      std::vector<std::string> w;
      if (lap) w.push_back(plan.lengthWords("重ね", "lap", d));
      if (hold) w.push_back(plan.lengthWords("定着", "anchorage", d));
      return joined(w, "、");
    };
    const auto nodes = stemNodes(document, plan.id);
    const bool corner = std::any_of(nodes.begin(), nodes.end(), [](const StemNode& n) { return n.kind == StemNode::Kind::Corner; });
    const std::string turned = corner ? "直線。隅で折り曲げ" : "直線";
    if (plan.bar("top")) row("上端主筋", size("top"), "立上りの上", turned, ends("top", true, true));
    if (plan.bar("web")) row("腹筋", size("web"), "立上りの中ほど", turned, ends("web", true, true));
    if (plan.bar("bottom")) row("下端主筋", size("bottom"), plan.mat ? "立上りの下（耐圧盤・根入れ部の中）" : "底盤の中", turned, ends("bottom", true, true));
    if (plan.bar("vertical")) {
      const bool hook = plan.bars.at("vertical").value("hook", false);
      const double d = plan.bar("vertical")->dia;
      row("縦筋", size("vertical"), "立上り", std::string("下を L に曲げ") + (hook ? "、上にフック" : ""),
          ends("vertical", false, true) + (hook ? "、" + plan.lengthWords("余長", "hook_tail", d) : std::string()));
    }
    if (plan.bar("slab")) row("底盤筋", size("slab"), "耐圧盤", "直線。端は外周の立上りの中で折り曲げ", ends("slab", true, true));
    if (plan.bar("footing")) row("底盤筋", size("footing"), "底盤（立上りと直角）", "直線", "底盤の端まで");
    if (plan.bar("footing_edge")) row("底盤の両端の筋", "2-" + plan.bar("footing_edge")->text, "底盤の両端", turned, ends("footing_edge", true, false));
    if (plan.bar("corner")) {
      const json& j = plan.bars.at("corner");
      row("隅の補強筋", size("corner"), "立上りの隅・T 字（1 か所の本数）", "L 形", j.contains("leg") ? "片足 " + figure(j.at("leg").get<double>()) : std::string("片足の長さ 未入力"));
    }
    if (plan.bar("vent")) row("換気口の補強筋", plan.bar("vent")->text, "換気口の周り", "—", "—");
    std::vector<std::string> said;
    for (const auto& p : foundationPassageRows(plan.manifest)) {
      const json rf = p.value("reinforcement", json());
      if (!rf.is_object() || rf.empty() || p.value("from", std::string()) == "step") continue;
      const std::string key = rf.dump();
      if (std::find(said.begin(), said.end(), key) != said.end()) continue;
      said.push_back(key);
      const auto length = [&](const char* k) { return rf.contains(k) && rf.at(k).is_number() ? " " + figure(rf.at(k).get<double>()) : std::string(" 未入力"); };
      if (rf.contains("bar")) row("人通口の横筋", rf.value("bar", std::string()), "人通口の上（下）", "直線", "開口の両側へ" + length("extend"));
      if (rf.contains("diagonal")) row("人通口の斜め筋", rf.value("diagonal", std::string()), "人通口の角", "斜め 45°", "定着" + length("anchorage"));
    }
    if (first) {
      std::vector<std::pair<std::string, std::vector<std::string>>> sleeves;
      for (const PipeSleeve& s : pipeSleeves(document).sleeves) {
        const std::string words = s.bars.empty() ? "未入力" : s.bars;
        auto at = std::find_if(sleeves.begin(), sleeves.end(), [&](const auto& g) { return g.first == words; });
        if (at == sleeves.end()) sleeves.push_back({words, {}}), at = std::prev(sleeves.end());
        at->second.push_back(s.name());
      }
      for (const auto& [words, names] : sleeves) row("スリーブの補強筋", words, joined(namesTogether(names), "・"), "斜め・縦・横", plan.number("anchorage") ? "定着 " + figure(*plan.number("anchorage")) + "d" : "定着 未入力");
      const auto floors = earthFloorsIn(document);
      const auto cover = [&](const char* key) { const json& j = plan.bars.at(key); return j.contains("cover") ? "上端のかぶり " + figure(j.at("cover").get<double>()) : std::string("上端のかぶり 未入力"); };
      if (!floors.empty()) {
        std::vector<std::string> names;
        for (const auto& f : floors) addOnce(names, f.whole ? f.name : earthFloorRowName(f));
        if (plan.bar("earth_floor")) row("土間の鉄筋", size("earth_floor") + " 縦横", joined(names, "・"), "直線（網）", cover("earth_floor"));
        else row("土間の鉄筋", "未入力", joined(names, "・"), "—", "—");
        if (plan.bar("earth_dowel")) row("土間の差し筋", size("earth_dowel"), "立上りと土間の境", "立上りの中で L に曲げ", ends("earth_dowel", true, true));
        else row("土間の差し筋", "未入力", "立上りと土間の境", "—", "—");
      }
      const auto porches = porchesIn(document);
      if (std::any_of(porches.begin(), porches.end(), [](const PorchInfo& p) { return !p.slope(); })) {
        if (plan.bar("porch_floor")) row("ポーチの鉄筋", size("porch_floor") + " 縦横", "ポーチの土間", "直線（網）", cover("porch_floor"));
        else row("ポーチの鉄筋", "未入力", "ポーチの土間", "—", "—");
      }
    }
    first = false;
  }
  if (!t.rows.empty()) {  // lane drawfix3: only what holds for this list
    const bool times = std::any_of(plans.begin(), plans.end(), [](const Plan& p) { return p.number("lap") || p.number("anchorage") || p.number("hook_tail"); });
    const bool step = !deepBarTable(document).rows.empty();
    if (times) t.notes.push_back("d は鉄筋の名前の数字（D13 → 13）です。長さは入力の倍数から計算しています。");
    t.notes.push_back(std::string("告示の数値との照合は「基礎の配筋表」") + (step ? "、段差の鉄筋は「基礎の段差の配筋表（鉄筋の拾い）」" : "") + "にあります。");
  }
  return t;
}
}  // namespace sbr::doc
