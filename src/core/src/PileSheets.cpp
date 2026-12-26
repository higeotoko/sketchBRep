// Lane pile2 (docs/lanes/pile2.md): the piles on paper. See PileSheets.h.
#include "sbr/doc/PileSheets.h"

#include <cmath>
#include <cstdio>
#include <set>
#include <variant>

#include <gp_Dir2d.hxx>
#include <gp_Pnt.hxx>
#include <gp_Vec2d.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionFoundation.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string number(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", std::round(v * 10) / 10);
  return b;
}
// 「−」 (U+2212) is not in Shift_JIS (the DXF and JWW sheets wrote 「?」): the full-width 「－」 on paper.
std::string sjis(std::string s) {
  for (std::size_t at; (at = s.find("−")) != std::string::npos;) s.replace(at, 3, "－");
  return s;
}
std::string valueText(const json& v) {
  if (v.is_string()) return v.get<std::string>();
  if (v.is_number()) return number(v.get<double>());
  return v.is_null() ? std::string("未入力") : v.dump();
}
std::string underWords(const json& kinds) {
  std::set<std::string> words;
  for (const auto& k : kinds) {
    const std::string s = k.is_string() ? k.get<std::string>() : std::string();
    words.insert(s == "foundation_stem"           ? "立上り"
                 : s == "foundation_slab"         ? "耐圧盤"
                 : s == "foundation_edge_footing" ? "立上りの根入れ部"
                 : s == "foundation_footing"      ? "底盤"
                 : s == "foundation_ground_beam"  ? "地中梁"
                 : s == "foundation_step"         ? "基礎の段差"  // lane refbuild6
                 : s == "foundation_pad"          ? "束石・独立基礎"
                 : s == "foundation_post_footing" ? "独立柱の基礎"  // lane porch2
                 : s == "foundation_terrace"      ? "テラス基礎"
                                                  : s);
  }
  std::string out;
  for (const auto& w : words) out += (out.empty() ? "" : "・") + w;
  return out;
}
json readAll(const Document& document) {
  const auto made = construction::foundationPiles(document);
  if (!made) return json::object();
  const json j = json::parse(*made, nullptr, false);
  return j.is_object() ? j : json::object();
}
}  // namespace

std::vector<PilePlan> pilePlans(const Document& document) {
  std::vector<PilePlan> out;
  // Cheap first: no foundation plan with piles in its inputs, nothing to read.
  bool any = false;
  for (const Object& o : document.objects()) {
    const auto it = o.attributes.find("foundation_plan");
    if (it != o.attributes.end() && it->second.find("\"piles\"") != std::string::npos) any = true;
  }
  if (!any) return out;
  const json all = readAll(document);
  for (const auto& plan : all.value("plans", json::array())) {
    const json list = plan.value("piles", json::array());
    if (list.empty()) continue;
    PilePlan p;
    p.foundation = plan.value("foundation", std::string());
    p.name = plan.value("name", std::string());
    p.type = plan.value("type", std::string("strip"));
    p.json = plan.dump();
    const json spec = plan.value("spec", json::object());
    for (const auto& row : list) {
      PilePoint pt;
      pt.n = row.value("n", std::string());
      const json at = row.value("at", json::array());
      if (at.size() < 2) continue;
      pt.x = at[0].get<double>();
      pt.y = at[1].get<double>();
      if (row.contains("length") && row["length"].is_number()) pt.length = row["length"].get<double>();
      else if (spec.contains("length") && spec["length"].is_number()) pt.length = spec["length"].get<double>();
      pt.onStem = row.value("on_stem", false);
      pt.offFoundation = row.value("off_foundation", false);
      pt.under = underWords(row.value("under", json::array()));
      p.piles.push_back(pt);
    }
    out.push_back(std::move(p));
  }
  return out;
}

bool hasPiles(const Document& document) { return !pilePlans(document).empty(); }

std::string pileGridReference(const Document& document, double x, double y) {
  for (const Object& o : document.objects()) {
    const auto* node = std::get_if<GroupNode>(&o.recipe.base);
    if (!node || !node->grid || !document.isVisible(o.id)) continue;
    if (node->grid->x.empty() && node->grid->y.empty()) continue;
    const gp_Pnt local = gp_Pnt(x, y, 0).Transformed(document.worldTransform(o).Inverted());
    const auto nearest = [](const std::vector<GridAxis>& axes, double at) {
      std::string out;
      double best = 1e300;
      for (const GridAxis& a : axes)
        if (std::abs(at - a.offset) < std::abs(best)) {
          best = at - a.offset;
          out = a.name;
        }
      if (out.empty()) return std::string();
      const long long d = std::llround(best);
      if (d != 0) out += (d > 0 ? "+" : "－") + std::to_string(std::llabs(d));
      return out;
    };
    const std::string a = nearest(node->grid->x, local.X()), b = nearest(node->grid->y, local.Y());
    return a + (a.empty() || b.empty() ? "" : "・") + b;
  }
  return {};
}

draw::Table pileSpecTable(const Document& document) {
  draw::Table t;
  t.title = "杭の仕様表";
  t.headers = {"項目", "内容"};
  const auto plans = pilePlans(document);
  for (const PilePlan& plan : plans) {
    const json entry = json::parse(plan.json);
    const std::string prefix = plans.size() > 1 ? (plan.name.empty() ? std::string("基礎") : plan.name) + "：" : std::string();
    std::string source;
    for (const auto& f : entry.value("spec_fields", json::array())) {
      const std::string key = f.value("key", std::string()), label = f.value("label", std::string());
      if (key == "count_spec") continue;  // in the count's row
      const bool given = f.value("given", false);
      std::string value = given ? valueText(f.at("value")) : std::string("未入力");
      if (given && (key == "pipe_d" || key == "pipe_t" || key == "wing_d" || key == "wing_t" || key == "length" ||
                    key == "unit_length" || key == "embed_mm"))
        value += " mm";
      if (given && key == "tip_depth_gl") value = "GL－" + value + " mm";
      if (key == "length" && !given) {  // each pile its own length
        bool all = !plan.piles.empty();
        for (const auto& p : plan.piles) all = all && p.length;
        if (all) value = "杭ごと（杭の位置の表）";
      }
      if (key == "source") {
        source = value;
        continue;
      }
      t.rows.push_back({prefix + sjis(label), sjis(value)});
    }
    const json spec = entry.value("spec", json::object());
    std::string count = "モデル " + std::to_string(plan.piles.size()) + " 本";
    count += spec.contains("count_spec") ? "（図書 " + valueText(spec["count_spec"]) + " 本）" : std::string("（図書の本数 未入力）");
    t.rows.push_back({prefix + "本数", count});
    double total = 0;
    int unknown = 0;
    for (const auto& p : plan.piles) {
      if (p.length) total += *p.length;
      else ++unknown;
    }
    t.rows.push_back({prefix + "長さの計", unknown == static_cast<int>(plan.piles.size())
                                               ? std::string("未入力")
                                               : number(total / 1000.0) + " m" +
                                                     (unknown ? "（長さ未入力 " + std::to_string(unknown) + " 本）" : "")});
    t.rows.push_back({prefix + "出典", source});
    // The rows of foundation_piles' checks that are not settled, named under the table.
    std::string open;
    for (const auto& c : entry.value("checks", json::array())) {
      const std::string state = c.value("state", std::string());
      if (state != "要確認" && state != "未評価" && state != "未入力") continue;
      const std::string basis = c.value("basis", std::string());
      open += (open.empty() ? "" : "、") + c.value("item", std::string()) + "（" + state + (basis.empty() ? "" : "：" + basis) + "）";
    }
    if (!open.empty()) t.notes.push_back(prefix + "照合が済んでいない行：" + open + "。基礎・地盤説明書の基礎ぐいの行に示します。");
  }
  if (!t.rows.empty()) {
    t.notes.insert(t.notes.begin(),
                   "値は入力と出典のままです（未入力は原図・資料に無い値。推測で埋めていません）。支持力・支持層・杭頭の接合はアプリが照合していません。");
  }
  return t;
}

draw::Table pilePlaceTable(const Document& document) {
  draw::Table t;
  t.title = "杭の位置";
  t.headers = {"番号", "位置（通り芯から）", "杭頭（上の基礎）", "長さ"};
  const auto plans = pilePlans(document);
  for (const PilePlan& plan : plans)
    for (const PilePoint& p : plan.piles) {
      std::string where = pileGridReference(document, p.x, p.y);
      if (where.empty()) where = "X " + number(p.x) + "・Y " + number(p.y);
      const std::string under = p.offFoundation ? std::string("基礎の下に無い（要確認）") : p.under + "の下";
      t.rows.push_back({(plans.size() > 1 ? plan.name + " " : std::string()) + p.n, where, under,
                        p.length ? number(*p.length) + " mm" : std::string("未入力")});
    }
  if (!t.rows.empty())
    t.notes.push_back("位置は基礎の計画の入力（杭の中心）。通り芯の名前の後の数は一番近い通り芯からの距離（mm）です。");
  return t;
}

std::vector<draw::Item> pileMark(const gp_Pnt2d& at, double unit) {
  std::vector<draw::Item> out;
  draw::Item ring;
  ring.kind = draw::Item::Kind::Arc;
  ring.pen = draw::Pen::Visible;
  ring.centre = at;
  ring.radius = 1.6 * unit;
  ring.start = 0;
  ring.sweep = 2 * M_PI;
  out.push_back(ring);
  for (const gp_Dir2d d : {gp_Dir2d(1, 0), gp_Dir2d(0, 1)}) {
    draw::Item l;
    l.kind = draw::Item::Kind::Line;
    l.pen = draw::Pen::Visible;
    const gp_Vec2d v(d.X() * kPileMarkReachMm * unit, d.Y() * kPileMarkReachMm * unit);
    l.points = {at.Translated(-v), at.Translated(v)};
    out.push_back(l);
  }
  return out;
}

}  // namespace sbr::doc
