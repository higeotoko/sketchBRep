#include "DrawMemo.h"  // lane drawspeed1
#include "sbr/OpeningSymbols.h"
#include "KeptArguments.h"  // lane fuzz1
#include "sbr/FittingExtras.h"  // lane fittings1

#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <tuple>

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <GC_MakeArcOfCircle.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/BayWindow.h"  // docs/lanes/baywindow.md
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SashCatalog.h"  // lane look3

namespace sbr::draw {
namespace {
using json = nlohmann::json;
constexpr double kLeaf = 30;     // drawn leaf thickness of sliding doors
constexpr double kTrack = 20;    // half the gap between the two tracks of 引違い
constexpr double kOverlap = 25;  // a sliding leaf runs past the jamb / the other leaf
constexpr double kGlass = 15;    // half the gap between the two glass lines of a window

// docs/188: 親子開き (swing_unequal) and 折れ戸 (folding), as the owner's SketchUp extension has them.
// Lane frameinputs (例題I 抜-5): すべり出し窓 (projected).
const std::set<std::string> kTypes = {"none", "window", "swing_single", "swing_double", "swing_unequal", "folding",
                                      "sliding_single", "sliding_double", "sliding_bi", "projected",
                                      "shutter", "sliding_pocket", "sliding_triple", "hatch"};  // lane fittings1
bool isWindow(const std::string& type) { return type == "window" || type == "projected"; }

TopoDS_Edge line(const gp_Pnt& a, const gp_Pnt& b) { return BRepBuilderAPI_MakeEdge(a, b).Edge(); }
}  // namespace

Result<std::string> normalizeFitting(const std::string& text) {
  const json in = json::parse(text, nullptr, false);
  if (!in.is_object() || !in.contains("type") || !in.at("type").is_string())
    return Result<std::string>::failure("fitting needs {\"type\": ...}");
  const std::string type = in.at("type");
  if (!kTypes.count(type)) {
    std::string known;  // lane mcpaudit2: what it may be
    for (const auto& t : kTypes) known += (known.empty() ? "" : ", ") + std::string(t);
    return Result<std::string>::failure("Unknown fitting type: " + type + " (one of " + known + ")");
  }
  json out = {{"type", type}};
  auto choose = [&](const char* key, const char* a, const char* b, const char* fallback) -> bool {
    const std::string v = in.value(key, std::string(fallback));
    if (v != a && v != b) return false;
    out[key] = v;
    return true;
  };
  // Sizes of the fitting's shape (docs/157), each optional: the frame's face width, a door
  // leaf's thickness, the glass.
  struct Size {
    const char* key;
    double low, high;
  };
  // Lane frameinputs: "transom" (欄間, a door's), 0 = none.
  static const Size sizes[] = {{"frame", 10.0, 200.0}, {"leaf", 10.0, 100.0}, {"glass", 3.0, 30.0}, {"sash", 10.0, 100.0},
                               {"transom", 0.0, 1500.0},
                               // Lane detailrest2: 枠の見込み and ちり (out of the room's finish): nothing is taken for them when left out.
                               {"frame_depth", 10.0, 500.0}, {"reveal", 0.0, 100.0},
                               // Lane detailrest3: under the leaf, the 敷居・沓摺 and the ケーシング: the same, never taken for granted.
                               {"undercut", 0.0, 100.0}, {"threshold_height", 0.0, 200.0}, {"threshold_width", 10.0, 500.0},
                               {"casing_width", 10.0, 300.0}, {"casing_thickness", 3.0, 60.0}};
  static const std::set<std::string> optional{"frame_depth", "reveal", "undercut", "threshold_height", "threshold_width", "casing_width", "casing_thickness"};
  for (const auto& [key, unused] : in.items()) {
    if (key == "type" || key == "hinge" || key == "swing" || key == "slide" || key == "fold" || key == "child" ||
        key == "pivot" || isFittingExtraKey(key))
      continue;
    if (key == "type_name") {
      // The registered fitting type it was made from (docs/171): a label, one line.
      const json& v = in.at(key);
      if (!v.is_string() || v.get<std::string>().empty() || v.get<std::string>().size() > 120 ||
          v.get<std::string>().find_first_of("\r\n") != std::string::npos)
        return Result<std::string>::failure("A fitting type's name is one line of at most 40 characters");
      if (type != "none") out[key] = v;
      continue;
    }
    if (key == "frame_material" || key == "threshold" || key == "casing") {  // lane detailrest3: words; "" or null: not given
      const json& v = in.at(key);
      if (v.is_null() || (v.is_string() && v.get<std::string>().empty())) continue;
      const std::string word = v.is_string() ? v.get<std::string>() : std::string();
      if (key == "frame_material" && (word.empty() || word.size() > 120 || word.find_first_of("\r\n") != std::string::npos))
        return Result<std::string>::failure("枠の材（frame_material）は 1 行、120 バイトまで（漢字で約 40 字）です");
      if (key == "threshold" && word != "none" && word != "shikii" && word != "kutsuzuri")
        return Result<std::string>::failure("敷居・沓摺（threshold）は none（なし）・shikii（敷居）・kutsuzuri（沓摺）です");
      if (key == "casing" && word != "none" && word != "yes") return Result<std::string>::failure("ケーシング（casing）は none（なし）・yes（あり）です");
      if (type != "none") out[key] = word;
      continue;
    }
    const Size* size = nullptr;
    for (const Size& s : sizes)
      if (key == s.key) size = &s;
    if (!size) return Result<std::string>::failure("Unknown fitting field: " + key);
    const json& v = in.at(key);
    if (v.is_null() && optional.count(key)) continue;  // not given (any more)
    if (!v.is_number() || !(v.get<double>() >= size->low && v.get<double>() <= size->high))
      return Result<std::string>::failure(std::string("A fitting's ") + key + " is " + std::to_string(static_cast<int>(size->low)) +
                                          " to " + std::to_string(static_cast<int>(size->high)));
    if (type != "none") out[key] = v.get<double>();
  }
  if (type == "swing_single" && !(choose("hinge", "left", "right", "left") && choose("swing", "in", "out", "in")))
    return Result<std::string>::failure("hinge is left|right and swing in|out");
  if (type == "swing_double" && !choose("swing", "in", "out", "in"))
    return Result<std::string>::failure("swing is in|out");
  if (type == "sliding_single" && !choose("slide", "left", "right", "left"))
    return Result<std::string>::failure("slide is left|right");
  if (type == "swing_unequal") {
    // The parent leaf's hinge, the way both open, and the child leaf's width (docs/188).
    if (!(choose("hinge", "left", "right", "left") && choose("swing", "in", "out", "in")))
      return Result<std::string>::failure("hinge is left|right and swing in|out");
    const json child = in.value("child", json(300.0));
    if (!child.is_number() || !(child.get<double>() >= 150 && child.get<double>() <= 900))
      return Result<std::string>::failure("A child leaf (child) is 150 to 900 wide");
    out["child"] = child.get<double>();
  }
  if (type == "folding") {
    const bool both = in.contains("fold") && in.at("fold") == "both";  // lane fittings1: half the leaves to each jamb
    if (both) out["fold"] = "both";
    if (!((both || choose("fold", "left", "right", "left")) && choose("swing", "in", "out", "in")))
      return Result<std::string>::failure("fold is left|right|both and swing in|out");
  }
  if (type == "projected") {
    if (!choose("pivot", "vertical", "horizontal", "vertical"))
      return Result<std::string>::failure("pivot is vertical (縦すべり出し) | horizontal (横すべり出し)");
    if (out.at("pivot") == "vertical" && !choose("hinge", "left", "right", "left"))
      return Result<std::string>::failure("hinge is left|right");
  }
  if (const Status s = normalizeFittingExtras(in, out); !s) return Result<std::string>::failure(s.message());  // lane fittings1
  if (isWindow(type) && (out.contains("undercut") || out.contains("threshold")))  // lane detailrest3
    return Result<std::string>::failure("戸の下のすき間（undercut）と敷居・沓摺（threshold）は戸に入れます。窓には入れません");
  for (const auto& [part, sizes_, name] : {std::tuple{"threshold", std::array{"threshold_height", "threshold_width"}, "敷居・沓摺（threshold: shikii・kutsuzuri）"},
                                           std::tuple{"casing", std::array{"casing_width", "casing_thickness"}, "ケーシング（casing: yes）"}})
    if (out.value(part, std::string("none")) == "none" && (out.contains(sizes_[0]) || out.contains(sizes_[1])))
      return Result<std::string>::failure(std::string("大きさは、") + name + "が有る時に入れます");
  if (out.contains("transom")) {
    if (isWindow(type)) return Result<std::string>::failure("transom (欄間) is for doors, not windows");
    if (out.at("transom").get<double>() < 1) out.erase("transom");
    else if (out.at("transom").get<double>() < 100) return Result<std::string>::failure("A transom (欄間) is 100 to 1500 high (0 = none)");
  }
  return out.dump();
}

FittingEdges fittingEdges(const std::string& fitting) {
  FittingEdges out;
  const json f = json::parse(fitting, nullptr, false);
  if (!f.is_object()) return out;
  const auto mm = [&](const char* key) -> std::string {
    const auto it = f.find(key);
    if (it == f.end() || !it->is_number()) return "未入力";
    char text[32];
    std::snprintf(text, sizeof text, "%.10g", it->get<double>());
    return text;
  };
  const auto word = [&](const char* key) { return f.contains(key) && f.at(key).is_string() ? f.at(key).get<std::string>() : std::string(); };
  out.material = word("frame_material");
  if (f.contains("undercut")) out.undercut = mm("undercut");
  if (const std::string t = word("threshold"); t == "none") out.threshold = "なし";
  else if (!t.empty()) out.threshold = std::string(t == "shikii" ? "敷居" : "沓摺") + "（床からの高さ " + mm("threshold_height") + "・見込み " + mm("threshold_width") + "）";
  if (const std::string c = word("casing"); c == "none") out.casing = "なし";
  else if (!c.empty()) out.casing = "見付 " + mm("casing_width") + "・厚さ " + mm("casing_thickness");
  return out;
}

std::string FittingEdges::line(bool door) const {
  if (empty()) return {};
  const auto part = [](const std::string& name, const std::string& value) { return name + " " + (value.empty() ? std::string("未入力") : value); };
  std::string w = part("枠の材", material);
  if (door) w += "、" + part("戸の下のすき間", undercut) + "、" + part("敷居・沓摺", threshold);
  return w + "、" + part("ケーシング", casing);
}

Result<std::string> fittingTowards(const std::string& current, const gp_Pnt& center, const gp_Dir& normal, double depth,
                                   const gp_Pnt& point) {
  const json in = json::parse(current, nullptr, false);
  if (!in.is_object()) return Result<std::string>::failure("No fitting");
  json out = in;
  const std::string type = in.value("type", std::string("none"));
  // The opening's face is on its `normal` side; the wall's middle `depth / 2` into it.
  const gp_Vec n(normal.X(), normal.Y(), 0), u = gp_Vec(0, 0, 1).Crossed(n);
  const gp_Vec to(gp_Pnt(center.X(), center.Y(), 0), gp_Pnt(point.X(), point.Y(), 0));
  const double across = to.Dot(n) + depth / 2;  // > 0: on the face side (outward)
  const double along = to.Dot(u);               // > 0: the +u half
  const bool outward = across > 0;
  // Seen from the side it opens to: from outside, right is +u; from inside, right is -u (as drawn).
  const bool rightHalf = outward ? along > 0 : along < 0;
  if (type == "swing_single" || type == "swing_unequal") {
    out["swing"] = outward ? "out" : "in";
    out["hinge"] = rightHalf ? "right" : "left";
  } else if (type == "swing_double") {
    out["swing"] = outward ? "out" : "in";
  } else if (type == "folding") {
    out["swing"] = outward ? "out" : "in";
    out["fold"] = along > 0 ? "right" : "left";  // gathers at the jamb on the side pointed at
  } else if (type == "sliding_single" || type == "sliding_pocket" || type == "sliding_triple") {
    out["slide"] = along > 0 ? "right" : "left";  // opens towards the side pointed at
  } else if (type == "projected" && in.value("pivot", std::string("vertical")) == "vertical") {
    out["hinge"] = along > 0 ? "right" : "left";  // lane frameinputs: hung on the side pointed at (from the cut side)
  } else {
    return Result<std::string>::failure("This fitting has no way to open to choose");
  }
  return normalizeFitting(out.dump());
}

const std::vector<FittingChoice>& fittingKinds() {
  static const std::vector<FittingChoice> kinds = {
      {"なし（開口だけ）", R"({"type":"none"})"},     {"窓", R"({"type":"window"})"},
      {"片開き", R"({"type":"swing_single"})"},       {"両開き", R"({"type":"swing_double"})"},
      {"親子開き", R"({"type":"swing_unequal"})"},    {"折れ戸", R"({"type":"folding"})"},
      {"片引き", R"({"type":"sliding_single"})"},     {"引違い", R"({"type":"sliding_double"})"},
      {"両引き", R"({"type":"sliding_bi"})"},
      {"すべり出し窓", R"({"type":"projected"})"},  // lane frameinputs
      // lane fittings1
      {"引込み戸", R"({"type":"sliding_pocket"})"},   {"3枚引き戸", R"({"type":"sliding_triple"})"},
      {"シャッター", R"({"type":"shutter"})"},        {"壁の点検口", R"({"type":"hatch"})"},
  };
  return kinds;
}

std::vector<FittingChoice> fittingWays(const std::string& type) {
  if (type == "swing_single" || type == "swing_unequal")
    return {{"左吊元・内開き", R"({"hinge":"left","swing":"in"})"}, {"右吊元・内開き", R"({"hinge":"right","swing":"in"})"},
            {"左吊元・外開き", R"({"hinge":"left","swing":"out"})"}, {"右吊元・外開き", R"({"hinge":"right","swing":"out"})"}};
  if (type == "swing_double") return {{"内開き", R"({"swing":"in"})"}, {"外開き", R"({"swing":"out"})"}};
  if (type == "folding")
    return {{"左へたたむ・内開き", R"({"fold":"left","swing":"in"})"}, {"右へたたむ・内開き", R"({"fold":"right","swing":"in"})"},
            {"左へたたむ・外開き", R"({"fold":"left","swing":"out"})"}, {"右へたたむ・外開き", R"({"fold":"right","swing":"out"})"},
            {"両側へたたむ・内開き", R"({"fold":"both","swing":"in"})"}, {"両側へたたむ・外開き", R"({"fold":"both","swing":"out"})"}};
  if (type == "sliding_single" || type == "sliding_pocket") return {{"左へ引く", R"({"slide":"left"})"}, {"右へ引く", R"({"slide":"right"})"}};
  if (type == "sliding_triple")
    return {{"左へ引く", R"({"slide":"left"})"}, {"右へ引く", R"({"slide":"right"})"}, {"3枚引違い", R"({"slide":"both"})"}};
  if (type == "shutter") return {{"巻き上げ", R"({"form":"roll"})"}, {"オーバーヘッドドア", R"({"form":"overhead"})"}};
  if (type == "projected")  // lane frameinputs: 吊元 seen from the cut side (outside)
    return {{"縦すべり出し 左吊元", R"({"pivot":"vertical","hinge":"left"})"},
            {"縦すべり出し 右吊元", R"({"pivot":"vertical","hinge":"right"})"},
            {"横すべり出し", R"({"pivot":"horizontal"})"}};
  return {};
}

const std::vector<FittingChoice>& fittingChoices() {
  static const std::vector<FittingChoice> choices = {
      {"なし（開口だけ）", R"({"type":"none"})"},
      {"窓", R"({"type":"window"})"},
      {"片開き 左吊元・内開き", R"({"type":"swing_single","hinge":"left","swing":"in"})"},
      {"片開き 右吊元・内開き", R"({"type":"swing_single","hinge":"right","swing":"in"})"},
      {"片開き 左吊元・外開き", R"({"type":"swing_single","hinge":"left","swing":"out"})"},
      {"片開き 右吊元・外開き", R"({"type":"swing_single","hinge":"right","swing":"out"})"},
      {"両開き 内開き", R"({"type":"swing_double","swing":"in"})"},
      {"両開き 外開き", R"({"type":"swing_double","swing":"out"})"},
      {"親子開き 内開き", R"({"type":"swing_unequal","hinge":"left","swing":"in","child":300})"},
      {"親子開き 外開き", R"({"type":"swing_unequal","hinge":"left","swing":"out","child":300})"},
      {"折れ戸 内開き", R"({"type":"folding","fold":"left","swing":"in"})"},
      {"折れ戸 外開き", R"({"type":"folding","fold":"left","swing":"out"})"},
      {"片引き 左へ引く", R"({"type":"sliding_single","slide":"left"})"},
      {"片引き 右へ引く", R"({"type":"sliding_single","slide":"right"})"},
      {"引違い", R"({"type":"sliding_double"})"},
      {"両引き", R"({"type":"sliding_bi"})"},
      // lane frameinputs (例題I 抜-5)
      {"縦すべり出し 左吊元", R"({"type":"projected","pivot":"vertical","hinge":"left"})"},
      {"縦すべり出し 右吊元", R"({"type":"projected","pivot":"vertical","hinge":"right"})"},
      {"横すべり出し", R"({"type":"projected","pivot":"horizontal"})"},
      // lane fittings1
      {"折れ戸 両側へたたむ・内開き", R"({"type":"folding","fold":"both","swing":"in"})"},
      {"折れ戸 両側へたたむ・外開き", R"({"type":"folding","fold":"both","swing":"out"})"},
      {"引込み戸 左へ引く", R"({"type":"sliding_pocket","slide":"left"})"},
      {"引込み戸 右へ引く", R"({"type":"sliding_pocket","slide":"right"})"},
      {"3枚引き戸 左へ引く", R"({"type":"sliding_triple","slide":"left"})"},
      {"3枚引き戸 右へ引く", R"({"type":"sliding_triple","slide":"right"})"},
      {"3枚引違い", R"({"type":"sliding_triple","slide":"both"})"},
      {"シャッター 巻き上げ", R"({"type":"shutter","form":"roll"})"},
      {"オーバーヘッドドア", R"({"type":"shutter","form":"overhead"})"},
      {"壁の点検口", R"({"type":"hatch"})"},
  };
  return choices;
}

std::vector<TopoDS_Edge> openingSymbols(const doc::Document& d, const SymbolOptions& options) {
  std::vector<TopoDS_Edge> out;
  const doc::BayWindowFronts bays = doc::bayWindowFronts(d);  // lane baywindow
  for (const auto& host : d.objects()) {
    const auto stored = host.attributes.find("opening_fittings");
    if (stored == host.attributes.end()) continue;
    if (options.only ? !options.only->count(host.id) : !d.isVisible(host.id)) continue;
    const json fittings = json::parse(stored->second, nullptr, false);
    if (!fittings.is_object()) continue;
    const auto list = doc::Modeler::openingsIn(d, host.id);
    if (!list) continue;
    for (auto o : *list) {
      // Lane baywindow: an opening that carries a bay window (出窓): its fitting is drawn at the bay's front.
      if (!bays.adjust(host.id, o)) continue;
      if (!options.onlyOpening.empty() && o.id != options.onlyOpening) continue;
      if (!options.skipOpening.empty() && o.id == options.skipOpening) continue;  // docs/299
      const auto stored = fittings.find(o.id);  // the opening's id (its number for walls from before ids)
      json overridden;
      if (!options.fittingOverride.empty()) overridden = json::parse(options.fittingOverride, nullptr, false);
      const json* fit = overridden.is_object() ? &overridden : stored == fittings.end() ? nullptr : &*stored;
      if (!fit || !fit->is_object()) continue;
      const json* it = fit;
      const std::string type = it->value("type", std::string("none"));
      // Only openings the plan cut passes through (a high window above the cut is not drawn).
      const bool cut = o.bottom < options.z && options.z < o.bottom + o.height;
      // (Lane slopewin1: where the cut passes a sloped top edge, over the whole width all the same: a plan tells an opening's
      // width and place whatever its height; Drawing.cpp opens the wall there.)
      if (options.beyondCut ? cut || o.storeyZ() < options.storeyBottom - 1.0 ||
                                    (o.bottom >= options.storeyTop - 1.0 && !(options.pastStorey && options.pastStorey->count(host.id)))
                              : !cut) continue;
      if (std::abs(o.normal.Z()) > 1e-6 || o.depth <= 0) continue;
      const gp_Vec n(o.normal.X(), o.normal.Y(), 0), u = gp_Vec(0, 0, 1).Crossed(n);
      const double w = o.width, t = o.depth;
      const gp_Pnt face(o.center.X(), o.center.Y(), options.z);  // middle of the opening on its face
      // A point at `s` along the wall from the middle, `depth` into the wall from the face.
      auto at = [&](double s, double depth) { return face.Translated(u * s - n * depth); };
      auto box = [&](double s0, double s1, double depth, double thick) {
        const gp_Pnt a = at(s0, depth - thick / 2), b = at(s1, depth - thick / 2), c = at(s1, depth + thick / 2),
                     e = at(s0, depth + thick / 2);
        out.push_back(line(a, b)); out.push_back(line(b, c)); out.push_back(line(c, e)); out.push_back(line(e, a));
      };
      // A small arrow along the wall (the way a sliding leaf opens).
      auto arrow = [&](double s, double depth, double sign) {
        const double len = std::min(w / 4, 300.0), head = std::min(len / 2, 80.0);
        const gp_Pnt tail = at(s - sign * len / 2, depth), tip = at(s + sign * len / 2, depth);
        out.push_back(line(tail, tip));
        out.push_back(line(tip, at(s + sign * (len / 2 - head), depth - head * 0.5)));
        out.push_back(line(tip, at(s + sign * (len / 2 - head), depth + head * 0.5)));
      };
      // A hinged leaf: from the hinge, square to the wall, with its quarter arc to the closing jamb.
      auto leaf = [&](double hingeS, double closeS, double radius, bool outward) {
        const double faceDepth = outward ? 0.0 : t;
        const gp_Pnt hinge = at(hingeS, faceDepth), close = at(closeS, faceDepth);
        const gp_Vec swing = outward ? n : -n;
        const gp_Pnt open = hinge.Translated(swing * radius);
        out.push_back(line(hinge, open));
        gp_Vec toClose(hinge, close);
        toClose.Normalize();
        gp_Vec mid = toClose + swing.Normalized();
        mid.Normalize();
        const Handle(Geom_TrimmedCurve) arc = GC_MakeArcOfCircle(open, hinge.Translated(mid * radius), close).Value();
        out.push_back(BRepBuilderAPI_MakeEdge(arc).Edge());
      };
      if (extraSymbols(*it, fittingPlace(d, host, o, options.z), out)) continue;  // lane fittings1
      if (type == "window" || type == "projected") {
        out.push_back(line(at(-w / 2, t / 2 - kGlass), at(w / 2, t / 2 - kGlass)));
        out.push_back(line(at(-w / 2, t / 2 + kGlass), at(w / 2, t / 2 + kGlass)));
        // Lane frameinputs: a 縦すべり出し's sash drawn open outwards (30°) from its hinge side (seen from the cut side).
        if (type == "projected" && it->value("pivot", std::string("vertical")) == "vertical") {
          const double hinge = it->value("hinge", std::string("left")) == "right" ? w / 2 : -w / 2, back = hinge > 0 ? -1 : 1;
          out.push_back(line(at(hinge, 0), at(hinge + back * w * std::cos(std::acos(-1.0) / 6), -w * std::sin(std::acos(-1.0) / 6))));
        }
      } else if (type == "swing_single") {
        const bool outward = it->value("swing", std::string("in")) == "out";
        // Seen from the side it opens to: from outside, right is +u; from inside, right is -u.
        const bool hingeHigh = (it->value("hinge", std::string("left")) == "right") == outward;
        leaf(hingeHigh ? w / 2 : -w / 2, hingeHigh ? -w / 2 : w / 2, w, outward);
      } else if (type == "swing_double") {
        const bool outward = it->value("swing", std::string("in")) == "out";
        leaf(-w / 2, 0, w / 2, outward);
        leaf(w / 2, 0, w / 2, outward);
      } else if (type == "swing_unequal") {
        // 親子開き (docs/188): the parent leaf from its hinge, the child from the other jamb, meeting
        // where the child ends; both arcs on the side they open to.
        const bool outward = it->value("swing", std::string("in")) == "out";
        const bool hingeHigh = (it->value("hinge", std::string("left")) == "right") == outward;
        const double child = std::min(it->value("child", 300.0), w / 2 - 1.0);
        const double h = hingeHigh ? w / 2 : -w / 2, meet = hingeHigh ? -w / 2 + child : w / 2 - child;
        leaf(h, meet, w - child, outward);
        leaf(-h, meet, child, outward);
      } else if (type == "folding") {
        // 折れ戸 (docs/188, as doors.rb draws it): the closed line across, and the leaves folded to
        // the jamb they gather at, a zigzag on the side they open to.
        const bool outward = it->value("swing", std::string("in")) == "out";
        const double side = it->value("fold", std::string("left")) == "right" ? 1 : -1;  // seen from the cut side
        const double first = side * w / 2, last = -side * w / 2;
        out.push_back(line(at(-w / 2, t / 2), at(w / 2, t / 2)));
        const double faceDepth = outward ? 0.0 : t, swing = outward ? -1.0 : 1.0;  // depth grows into the wall
        const gp_Pnt a = at(first, faceDepth), b = at(first + (last - first) * 0.32, faceDepth + swing * w * 0.26),
                     c = at(first + (last - first) * 0.64, faceDepth);
        out.push_back(line(a, b));
        out.push_back(line(b, c));
      } else if (type == "sliding_single") {
        // Seen from the cut side (+n): right is +u.
        const double sign = it->value("slide", std::string("left")) == "right" ? 1 : -1;
        box(-w / 2 - kOverlap, w / 2 + kOverlap, t / 2, kLeaf);
        arrow(0, t / 2, sign);
      } else if (type == "sliding_double") {
        box(-w / 2 - kOverlap, kOverlap, t / 2 - kTrack, kLeaf);
        box(-kOverlap, w / 2 + kOverlap, t / 2 + kTrack, kLeaf);
        // Lane marks1: a short line across where the two meet, no arrows (both leaves go both ways).
        const double half = std::max(0.6 * options.paper, kTrack + kLeaf / 2 + 0.3 * options.paper);
        out.push_back(line(at(0, t / 2 - half), at(0, t / 2 + half)));
      } else if (type == "sliding_bi") {
        box(-w / 2 - kOverlap, 0, t / 2, kLeaf);
        box(0, w / 2 + kOverlap, t / 2, kLeaf);
        arrow(-w / 4, t / 2, -1);
        arrow(w / 4, t / 2, 1);
      }
    }
  }
  return out;
}
std::vector<FittingSolid> fittingSolids(const doc::Document& d, const std::set<std::string>* only, bool catalogue) {
  // Lane baywindow: the windows of the bay windows (出窓) the wall openings' fittings do not draw (their sides), and
  // the openings that carry one: their fitting stands at the bay's front.
  std::vector<FittingSolid> out = doc::bayWindowFittings(d, only);
  const doc::BayWindowFronts bays = doc::bayWindowFronts(d);
  for (const auto& host : d.objects()) {
    const auto stored = host.attributes.find("opening_fittings");
    if (stored == host.attributes.end()) continue;
    if (only ? !only->count(host.id) : !d.isVisible(host.id)) continue;
    const json fittings = json::parse(stored->second, nullptr, false);
    if (!fittings.is_object()) continue;
    const auto list = doc::Modeler::openingsIn(d, host.id);
    if (!list) continue;
    std::map<std::string, const doc::SashProduct*> products;  // lane look3: opening id -> its product of the catalogue
    std::map<std::string, bool> outerSize;                    // cut to the outer size (W x H), else to the inner one
    if (catalogue && host.attributes.count("opening_sash"))
      for (const doc::OpeningSash& s : doc::openingSashes(d, host.id))
        if (const doc::SashProduct* p = s.stale || s.interior ? nullptr : doc::sashProduct(s.choice.product);
            p && p->w > 0 && p->h > 0 && p->W > p->w && p->H > p->h) {
          products[s.openingId] = p;
          outerSize[s.openingId] = s.choice.size == "outer";
        }
    for (auto o : *list) {
      if (!bays.adjust(host.id, o)) continue;  // lane baywindow
      const auto it = fittings.find(o.id);
      if (it == fittings.end() || !it->is_object()) continue;
      const std::string type = it->value("type", std::string("none"));
      if (type == "none" || std::abs(o.normal.Z()) > 1e-6 || o.depth <= 0) continue;
      // The drawing sizes (docs/146), or the fitting's own (docs/157).
      const double kFrame = it->value("frame", 30.0), kPane = it->value("glass", 6.0), kLeaf = it->value("leaf", 40.0);
      const double kSash = it->value("sash", 35.0);  // docs/174: a sliding sash's stiles and rails, on the face
      const gp_Vec n(o.normal.X(), o.normal.Y(), 0), u = gp_Vec(0, 0, 1).Crossed(n);
      const double w = o.width, h = o.height, t = o.depth, z0 = o.bottom;
      if (w <= 2 * kFrame + 10 || h <= 2 * kFrame + 10) continue;
      const bool door = doorFitting(type, o.sill);
      const gp_Pnt face(o.center.X(), o.center.Y(), 0.0);
      // A box: along the wall s0..s1 from the middle, up z0..z1, into the wall d0..d1 from the face.
      auto box = [&](double s0, double s1, double za, double zb, double d0, double d1) -> TopoDS_Shape {
        BRepBuilderAPI_MakePolygon polygon;
        for (const auto& [s, dd] : {std::pair{s0, d0}, std::pair{s1, d0}, std::pair{s1, d1}, std::pair{s0, d1}}) {
          const gp_Pnt p = face.Translated(u * s - n * dd);
          polygon.Add(gp_Pnt(p.X(), p.Y(), za));
        }
        polygon.Close();
        if (!polygon.IsDone()) return TopoDS_Shape();
        BRepBuilderAPI_MakeFace f(polygon.Wire(), Standard_True);
        if (!f.IsDone()) return TopoDS_Shape();
        BRepPrimAPI_MakePrism prism(f.Face(), gp_Vec(0, 0, zb - za));
        return prism.IsDone() ? prism.Shape() : TopoDS_Shape();
      };
      // Lane drawspeed1: a box less the one inside it (a frame, a sash), once for all the views of the set that show this wall
      // (each 展開図 is of a document of its own, and they were cut again for every one): by the numbers the two boxes are made
      // of, bit for bit. (Null: not cut.)
      using Sides = std::array<double, 6>;
      const auto ring = [&](const Sides& outer, const Sides& inner) -> TopoDS_Shape {
        const auto of = [&](const Sides& s) { return box(s[0], s[1], s[2], s[3], s[4], s[5]); };
        memo::Store* const store = memo::current();
        const keys::Key key = store ? keys::keyOf("fitting ring", face, n.X(), n.Y(), outer, inner) : keys::Key();
        if (store)
          if (const TopoDS_Shape* before = store->opened.find(key, store->run)) return *before;
        const TopoDS_Shape whole = of(outer), hole = of(inner);
        TopoDS_Shape made;
        if (!whole.IsNull() && !hole.IsNull()) {
          KeptArguments<BRepAlgoAPI_Cut> cut(whole, hole);
          if (cut.IsDone()) made = cut.Shape();
        }
        return store ? store->opened.put(key, made, store->run) : made;
      };
      auto add = [&](const TopoDS_Shape& shape, const char* part) {
        if (!shape.IsNull()) out.push_back({shape, part, host.id, o.id});
      };
      const FittingPlace place = fittingPlace(d, host, o);  // lane fittings1
      extraOutside(*it, place, add);
      // Lane detailrest2: how deep the frame is, when given: in the middle of the wall, or by its ちり from an outer wall's inside.
      double fd0 = 0, fd1 = t;
      if (const double depth = it->value("frame_depth", 0.0); depth > 0) {
        fd0 = (t - depth) / 2;
        if (it->contains("reveal") && doc::Modeler::exteriorWallNormal(d, host)) {
          const double reveal = it->value("reveal", 0.0);
          fd0 = place.outside ? t + reveal - depth : -reveal;
        }
        fd1 = fd0 + depth;
      }
      const double mid = (fd0 + fd1) / 2;  // lane codereview14: the glass and the leaves in the frame, not in the middle of the wall
      FittingPlace inFrame = place;  // (the three sashes: about the frame's middle)
      inFrame.face.Translate(place.n * (t / 2 - mid));
      // Lane detailrest3: the 敷居・沓摺 across the foot of a door that has no frame member there, when both its sizes are given, and
      // the leaf over it by the gap given. The ケーシング on the room's face (both faces of an inner wall), against the frame's outside.
      const auto given = [&](const char* key) { return it->contains(key) && it->at(key).is_number() ? it->at(key).get<double>() : 0.0; };
      const bool onFloor = door && o.sill < 1.0;
      const double sillUp = onFloor ? given("threshold_height") : 0.0;
      const double foot = door ? sillUp + given("undercut") : 0.0;
      if (sillUp > 0 && given("threshold_width") > 0)
        add(box(-w / 2 + kFrame, w / 2 - kFrame, z0, z0 + sillUp, mid - given("threshold_width") / 2, mid + given("threshold_width") / 2), "frame");  // (lane codereview15: under the leaf)
      if (const double cw = given("casing_width"), ct = given("casing_thickness"); cw > 0 && ct > 0 && !o.shape().raked()) {
        const bool outer = doc::Modeler::exteriorWallNormal(d, host).has_value();
        const double low = onFloor ? z0 : z0 - cw;
        for (const bool atFace : {true, false}) {
          if (outer && atFace == place.outside) continue;
          const double d0 = atFace ? -ct : t, d1 = d0 + ct;
          add(box(-w / 2 - cw, -w / 2, low, z0 + h + cw, d0, d1), "frame");
          add(box(w / 2, w / 2 + cw, low, z0 + h + cw, d0, d1), "frame");
          add(box(-w / 2, w / 2, z0 + h, z0 + h + cw, d0, d1), "frame");
          if (!onFloor) add(box(-w / 2, w / 2, z0 - cw, z0, d0, d1), "frame");
        }
      }
      // Lane slopewin1: under a top edge that is not level: a frame of the same shape and its glass (the leaf of a door), a
      // meeting stile in the middle of a pair. How it opens in this shape is the product's to say (not drawn).
      if (o.shape().raked()) {
        const auto prism = [&](const std::vector<std::pair<double, double>>& points, double d0, double d1) -> TopoDS_Shape {
          if (points.size() < 3) return {};
          BRepBuilderAPI_MakePolygon polygon;
          for (const auto& [s, z] : points) {
            const gp_Pnt p = face.Translated(u * (s - w / 2) - n * d0);
            polygon.Add(gp_Pnt(p.X(), p.Y(), z0 + z));
          }
          polygon.Close();
          if (!polygon.IsDone()) return {};
          BRepBuilderAPI_MakeFace f(polygon.Wire(), Standard_True);
          if (!f.IsDone()) return {};
          BRepPrimAPI_MakePrism made(f.Face(), n * (d0 - d1));
          return made.IsDone() ? made.Shape() : TopoDS_Shape();
        };
        const auto inside = o.shape().outline(kFrame, door ? 0.0 : kFrame);
        const TopoDS_Shape whole = prism(o.shape().outline(), fd0, fd1);
        auto hole = inside;
        if (door)
          for (auto& p : hole)
            if (p.second < 0.01) p.second = -1.0;
        const TopoDS_Shape open = prism(hole, fd0 - 1, fd1 + 1);
        if (!whole.IsNull() && !open.IsNull()) {
          KeptArguments<BRepAlgoAPI_Cut> raked(whole, open);
          if (raked.IsDone()) add(raked.Shape(), "frame");
        }
        if (door) add(prism(foot > 0 ? o.shape().outline(kFrame, foot) : inside, mid - kLeaf / 2, mid + kLeaf / 2), "leaf");
        else add(prism(inside, mid - kPane / 2, mid + kPane / 2), "glass");
        if (type == "sliding_double" || type == "sliding_bi" || type == "swing_double") {
          const double top = o.shape().topAt(w / 2) - 1.5 * kFrame;
          if (top > 2 * kFrame) add(box(-kSash / 2, kSash / 2, z0 + (door ? 0.0 : kFrame), z0 + top, mid - kLeaf / 2 - 1, mid + kLeaf / 2 + 1), "sash");
        }
        continue;
      }
      // Lane look3: a window or a sliding unit of the catalogue: its frame's outer and inner lines, its panes, and the
      // meeting line of a sliding one. The frame is (W - w) / 2 wide at each side; the catalogue gives H - h only as a
      // whole: 30 on every unit standing on the floor (its head: it has no sill member over the floor), so a head of 30 and
      // the rest at the sill. An opening cut to the inner size has the frame round it (on the wall's face), one cut to
      // the outer size inside it.
      if (const auto product = products.find(o.id); product != products.end() && (isWindow(type) || type == "sliding_double" || type == "sliding_single")) {
        const doc::SashProduct& p = *product->second;
        const double side = (p.W - p.w) / 2, whole = p.H - p.h, head = std::min(30.0, whole), sill = whole - head;
        const bool outer = outerSize[o.id];
        const double in0 = outer ? -w / 2 + side : -w / 2, in1 = outer ? w / 2 - side : w / 2;
        const double iz0 = outer ? z0 + sill : z0, iz1 = outer ? z0 + h - head : z0 + h;
        if (in1 - in0 > 50.0 && iz1 - iz0 > 50.0) {
          const double front = outer ? fd0 : -10.0, back = outer ? fd1 : 0.0;  // on the wall's face, or lining the opening
          add(ring({in0 - side, in1 + side, iz0 - sill, iz1 + head, front, back}, {in0, in1, iz0 - (sill > 0 ? 0.0 : 1.0), iz1, front - 1.0, back + 1.0}), "frame");
          const int panes = type == "sliding_double" ? (p.panels == 4 ? 4 : 2) : type == "sliding_single" ? 2 : 1;
          for (int k = 0; k < panes; ++k) {
            // Every other pane on the track in front, whole; the ones behind go on under it, so the one line seen between
            // two of them is where they meet.
            const bool before = k % 2 == 0;
            const double s0 = in0 + (in1 - in0) * k / panes - (before || k == 0 ? 0.0 : 20.0);
            const double s1 = in0 + (in1 - in0) * (k + 1) / panes + (before || k == panes - 1 ? 0.0 : 20.0);
            const double d0 = (outer ? mid : t / 2) + (before ? -20.0 : 10.0);
            add(box(s0, s1, iz0, iz1, d0, d0 + kPane), "glass");
          }
          if (type != "projected") continue;
        }
      }
      // The frame: the opening's lining, less what is inside it.
      const double iw = w - 2 * kFrame, bottom = door && o.sill < 1.0 ? 0.0 : kFrame, ih = h - kFrame - bottom;
      add(ring({-w / 2, w / 2, z0, z0 + h, fd0, fd1}, {-iw / 2, iw / 2, z0 + bottom - (bottom < 1.0 ? 1.0 : 0.0), z0 + bottom + ih, fd0 - 1, fd1 + 1}), "frame");
      const double zi0 = z0 + bottom + foot, zi1 = z0 + bottom + ih;
      if (!door) {
        if (type == "sliding_double") {
          // 引違い: two sashes on two tracks, overlapping in the middle (docs/174): each a frame
          // (stiles and rails kSash wide, 30 deep) with its pane inside.
          for (const auto& [s0, s1, track] : {std::tuple{-iw / 2, 25.0, mid - 15}, std::tuple{-25.0, iw / 2, mid + 15}}) {
            if (s1 - s0 > 2 * kSash + 10 && zi1 - zi0 > 2 * kSash + 10) {
              add(ring({s0, s1, zi0, zi1, track - 15, track + 15}, {s0 + kSash, s1 - kSash, zi0 + kSash, zi1 - kSash, track - 16, track + 16}), "sash");
              add(box(s0 + kSash, s1 - kSash, zi0 + kSash, zi1 - kSash, track - kPane / 2, track + kPane / 2), "glass");
            } else {
              add(box(s0, s1, zi0, zi1, track - kPane / 2, track + kPane / 2), "glass");
            }
          }
        } else if (!extraPanes(*it, inFrame, iw, zi0, zi1, kPane, add)) {
          add(box(-iw / 2, iw / 2, zi0, zi1, mid - kPane / 2, mid + kPane / 2), "glass");
        }
        // Lane frameinputs (例題I 抜-5): the elevation mark of a すべり出し窓, lines from the free side's corners to the
        // middle of the side it hangs on, just outside its glass: thin fins seen edge-on in the elevation.
        if (type == "projected") {
          const double d = mid - kPane / 2 - 1.0;
          auto fin = [&](double s0, double za, double s1, double zb) {
            const gp_Vec along = u * (s1 - s0) + gp_Vec(0, 0, zb - za);
            if (along.Magnitude() < 1) return;
            const gp_Vec across = gp_Vec(along.Normalized()).Crossed(n).Normalized() * 0.25;
            const gp_Pnt a0 = face.Translated(u * s0 - n * d), a(a0.X(), a0.Y(), za);
            BRepBuilderAPI_MakePolygon polygon(a.Translated(-across), a.Translated(along - across), a.Translated(along + across),
                                               a.Translated(across), Standard_True);
            if (!polygon.IsDone()) return;
            BRepBuilderAPI_MakeFace f(polygon.Wire(), Standard_True);
            if (!f.IsDone()) return;
            BRepPrimAPI_MakePrism prism(f.Face(), n * 1.0);
            if (prism.IsDone()) add(prism.Shape(), "symbol");
          };
          if (it->value("pivot", std::string("vertical")) == "horizontal") {
            fin(-iw / 2, zi0, 0, zi1);
            fin(iw / 2, zi0, 0, zi1);
          } else {
            const double hinge = it->value("hinge", std::string("left")) == "right" ? iw / 2 : -iw / 2;
            fin(-hinge, zi0, hinge, (zi0 + zi1) / 2);
            fin(-hinge, zi1, hinge, (zi0 + zi1) / 2);
          }
        }
        continue;
      }
      // Lane frameinputs (例題I 抜-5): a 欄間 (transom) over the leaves: a bar and fixed glass above, the leaves below.
      double top = zi1;
      if (const double transom = it->value("transom", 0.0); transom > 0) {
        const double bar = zi1 - std::min(transom, zi1 - zi0 - 600.0);
        if (bar < zi1 - kFrame - 10 && bar - kFrame > zi0 + 600) {
          add(box(-iw / 2, iw / 2, bar - kFrame, bar, fd0, fd1), "frame");
          add(box(-iw / 2, iw / 2, bar, zi1, mid - kPane / 2, mid + kPane / 2), "glass");
          top = bar - kFrame;
        }
      }
      const bool outward = it->value("swing", std::string("in")) == "out";
      // docs/174: a lever handle on both faces of a hinged leaf (its face d0..d0 + kLeaf): a rose
      // 50 square and a lever 120 long pointing to the hinge, 900 above the floor, 60 from the
      // closing edge `edge` (the lever runs the way `toHinge` says).
      auto handle = [&](double edge, double toHinge, double d0) {
        const double c = edge + toHinge * 60, hz = z0 + 900;
        if (hz + 30 > top) return;
        for (const double side : {-1.0, 1.0}) {
          const double face = side < 0 ? d0 : d0 + kLeaf;  // the leaf's face this side
          const double out0 = face + side * 0, out1 = face + side * 50;
          add(box(c - 25, c + 25, hz - 25, hz + 25, std::min(out0, out1), std::max(out0, out1)), "handle");
          const double l0 = face + side * 40, l1 = face + side * 60;
          add(box(std::min(c, c + toHinge * 120), std::max(c, c + toHinge * 120), hz - 10, hz + 10, std::min(l0, l1), std::max(l0, l1)), "handle");
        }
      };
      if (extraLeaves(*it, type == "sliding_triple" ? inFrame : place, iw, zi0, top, kLeaf, add)) continue;  // lane fittings1
      if (type == "swing_single") {
        const double d0 = outward ? fd0 : fd1 - kLeaf;
        add(box(-iw / 2, iw / 2, zi0, top, d0, d0 + kLeaf), "leaf");
        // The hinge side as the plan symbol has it (seen from the side it opens to).
        const bool hingeHigh = (it->value("hinge", std::string("left")) == "right") == outward;
        handle(hingeHigh ? -iw / 2 : iw / 2, hingeHigh ? 1.0 : -1.0, d0);
      } else if (type == "swing_double") {
        const double d0 = outward ? fd0 : fd1 - kLeaf;
        add(box(-iw / 2, 0, zi0, top, d0, d0 + kLeaf), "leaf");
        add(box(0, iw / 2, zi0, top, d0, d0 + kLeaf), "leaf");
        handle(0, -1.0, d0);  // the left leaf's, at the meeting edge
        handle(0, 1.0, d0);   // the right leaf's
      } else if (type == "swing_unequal") {
        // 親子開き (docs/188): the parent leaf and the child leaf side by side, closed.
        const double d0 = outward ? fd0 : fd1 - kLeaf;
        const bool hingeHigh = (it->value("hinge", std::string("left")) == "right") == outward;
        const double child = std::min(it->value("child", 300.0), iw / 2 - 1.0);
        const double meet = hingeHigh ? -iw / 2 + child : iw / 2 - child;
        add(box(std::min(meet, hingeHigh ? iw / 2 : -iw / 2), std::max(meet, hingeHigh ? iw / 2 : -iw / 2), zi0, top, d0, d0 + kLeaf), "leaf");
        add(box(std::min(meet, hingeHigh ? -iw / 2 : iw / 2), std::max(meet, hingeHigh ? -iw / 2 : iw / 2), zi0, top, d0, d0 + kLeaf), "leaf");
        handle(meet, hingeHigh ? 1.0 : -1.0, d0);  // the parent's, at the meeting edge
      } else if (type == "folding") {
        // 折れ戸 (docs/188): four panels across, closed, in the middle of the wall.
        const double panel = iw / 4;
        for (int k = 0; k < 4; ++k) add(box(-iw / 2 + k * panel, -iw / 2 + (k + 1) * panel, zi0, top, mid - kLeaf / 2, mid + kLeaf / 2), "leaf");
      } else if (type == "sliding_double") {
        add(box(-iw / 2, 25, zi0, top, mid - kLeaf, mid), "leaf");  // two tracks, side by side
        add(box(-25, iw / 2, zi0, top, mid, mid + kLeaf), "leaf");
      } else if (type == "sliding_bi") {
        add(box(-iw / 2, 0, zi0, top, mid - kLeaf / 2, mid + kLeaf / 2), "leaf");
        add(box(0, iw / 2, zi0, top, mid - kLeaf / 2, mid + kLeaf / 2), "leaf");
      } else {
        add(box(-iw / 2, iw / 2, zi0, top, mid - kLeaf / 2, mid + kLeaf / 2), "leaf");  // 片引き and others: one leaf
      }
    }
  }
  return out;
}

}  // namespace sbr::draw
