#include "DrawMemo.h"  // lane drawspeed1
#include "sbr/OpeningSymbols.h"
#include "KeptArguments.h"  // lane fuzz1
#include "sbr/FittingExtras.h"  // lane fittings1

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <tuple>

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <GC_MakeArcOfCircle.hxx>
#include <TopLoc_Location.hxx>
#include <gp_Ax3.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/BayWindow.h"  // docs/lanes/baywindow.md
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SashCatalog.h"  // lane look3
#include "sbr/doc/SashSolids.h"   // lane sashmodel1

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
  // Lane plainplan1: at 1:100 a leaf's box (30 mm) was 0.3 mm of paper: two lines run into one.
  const double track = options.oneLine ? std::max(kTrack, 0.3 * options.paper) : kTrack;
  const double glassGap = options.oneLine ? std::max(kGlass, 0.25 * options.paper) : kGlass, paneGap = options.oneLine ? 0.0 : kGlass;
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
        if (options.oneLine) {
          out.push_back(line(at(s0, depth), at(s1, depth)));
          return;
        }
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
      FittingPlace extra = fittingPlace(d, host, o, options.z);
      if (type == "sliding_pocket" && extra.exterior)  // lane sashshape3
        if (const SashAsked sash = openingSash(d, host.id, o.id)) extra.pocketAt = sash.ask->wallFace - (doc::sashPocket(sash.ask->sash).first + doc::sashPocket(sash.ask->sash).second) / 2;
      if (extraSymbols(*it, extra, out)) continue;  // lane fittings1
      if (type == "window" || type == "projected") {
        out.push_back(line(at(-w / 2, t / 2 - glassGap), at(w / 2, t / 2 - glassGap)));
        out.push_back(line(at(-w / 2, t / 2 + glassGap), at(w / 2, t / 2 + glassGap)));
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
        if (doc::Modeler::exteriorWallNormal(d, host)) {
          // Lane sashshape2: in an outer wall as the 3D has it: half of it fixed (its glass), the leaf of the other half in the
          // room's track slides behind it.
          const double in = fittingPlace(d, host, o, options.z).outside ? 1.0 : -1.0;
          box(sign > 0 ? -w / 2 - kOverlap : -kOverlap, sign > 0 ? kOverlap : w / 2 + kOverlap, t / 2 + in * track, kLeaf);
          for (const double glass : {-0.5, 0.5}) out.push_back(line(at(0, t / 2 - in * track + glass * paneGap), at(sign * w / 2, t / 2 - in * track + glass * paneGap)));
          arrow(-sign * w / 4, t / 2 + in * track, sign);
          continue;
        }
        box(-w / 2 - kOverlap, w / 2 + kOverlap, t / 2, kLeaf);
        arrow(0, t / 2, sign);
      } else if (type == "sliding_double") {
        // Lane sashmodel1: the right leaf is the one nearer to whoever looks, from the one side as from the other.
        box(-w / 2 - kOverlap, kOverlap, t / 2 + track, kLeaf);
        box(-kOverlap, w / 2 + kOverlap, t / 2 - track, kLeaf);
        // Lane marks1: a short line across where the two meet, no arrows (both leaves go both ways).
        const double half = options.oneLine ? track + 0.3 * options.paper : std::max(0.6 * options.paper, track + kLeaf / 2 + 0.3 * options.paper);
        out.push_back(line(at(0, t / 2 - half), at(0, t / 2 + half)));
      } else if (type == "sliding_bi") {
        if (doc::Modeler::exteriorWallNormal(d, host)) {  // lane sashshape3: as the 3D has it: the two in the middle before the fixed ones
          const double in = fittingPlace(d, host, o, options.z).outside ? 1.0 : -1.0;
          for (const double side : {-1.0, 1.0}) {
            box(std::min(0.0, side * (w / 4 + kOverlap)), std::max(0.0, side * (w / 4 + kOverlap)), t / 2 + in * track, kLeaf);
            for (const double glass : {-0.5, 0.5}) out.push_back(line(at(side * w / 4, t / 2 - in * track + glass * paneGap), at(side * w / 2, t / 2 - in * track + glass * paneGap)));
            arrow(side * w / 8, t / 2 + in * track, side);
          }
          continue;
        }
        box(-w / 2 - kOverlap, 0, t / 2, kLeaf);
        box(0, w / 2 + kOverlap, t / 2, kLeaf);
        arrow(-w / 4, t / 2, -1);
        arrow(w / 4, t / 2, 1);
      }
    }
  }
  return out;
}

FittingColor fittingColor(const std::string& part, const std::string& finish) {
  if (finish == "resin") return {0.90, 0.90, 0.88, 1.0};
  if (finish == "packing") return {0.93, 0.92, 0.89, 1.0};
  if (part == "glass") return {0.62, 0.80, 0.92, 0.45};
  if (part == "leaf" && finish == "metal") return {0.42, 0.40, 0.38, 1.0};
  if (part == "leaf") return {0.72, 0.56, 0.38, 1.0};
  if (part == "trim" || finish == "wood") return {0.80, 0.62, 0.42, 1.0};
  if (part == "handle") return {0.62, 0.62, 0.64, 1.0};
  if (part == "cover") return {0.55, 0.55, 0.57, 1.0};
  return {0.30, 0.30, 0.32, 1.0};
}

namespace {
// Lane sashmodel1: how far the sash's fin stands in from an outer wall's outside face: on the structural board, or on the
// posts. A wall that tells no layers: the usual cladding and its air space.
double cladding(const doc::Object& wall, double thick) {
  const auto it = wall.attributes.find("wall_layers");
  const json layers = it == wall.attributes.end() ? json() : json::parse(it->second, nullptr, false);
  if (!layers.is_array() || layers.empty()) return std::min(34.0, thick / 4);
  double before = 0, last = 0;
  std::string name;
  for (const json& l : layers) {
    if (!l.is_object()) continue;
    if (l.value("role", std::string()) == "core") {
      const bool board = name.find("合板") != std::string::npos || name.find("面材") != std::string::npos || name.find("パネル") != std::string::npos ||
                         name.find("OSB") != std::string::npos || name.find("ハイベスト") != std::string::npos || name.find("ダイライト") != std::string::npos;
      return board ? before - last : before;
    }
    before += last = l.value("thickness", 0.0), name = l.value("name", std::string());
  }
  return std::min(34.0, thick / 4);
}

// What is asked for it; nothing: not one the section tells.
std::optional<doc::SashSolidsAsk> sashAskOf(const doc::Object& wall, const doc::Modeler::OpeningInfo& o, const json& f, const FittingPlace& p, const doc::OpeningSash* chosen, bool door, bool bay, std::string* why = nullptr) {
  const auto no = [&](const char* words) -> std::optional<doc::SashSolidsAsk> {  // lane sashshape3: why it stays as the boxes below
    if (why) *why = words;
    return std::nullopt;
  };
  const std::string type = f.value("type", std::string());
  const bool hung = type.rfind("swing", 0) == 0 || type == "folding";
  if (type != "window" && type != "projected" && type != "sliding_double" && type != "sliding_single" && type != "sliding_bi" && type != "sliding_triple" && type != "sliding_pocket" && !hung) return std::nullopt;
  const doc::SashFamily* family = nullptr;
  const doc::SashProduct* product = chosen && !chosen->stale && !chosen->interior ? doc::sashProduct(chosen->choice.product, &family) : nullptr;
  const bool four = product && product->panels == 4 && type == "sliding_double";
  if (product && product->panels > 2 && !four && !(product->panels == 3 && type == "sliding_triple") && !(product->panels == 4 && type == "sliding_bi")) return std::nullopt;
  if (product && o.shape().raked()) return no("上の辺が傾いた開口に製品を選んでいて、枠の形は製品で決まる");
  if (!product && f.value("frame_depth", 0.0) > 0)
    for (const char* key : {"threshold_width", "threshold_height", "casing_width", "casing_thickness", "undercut"})
      if (f.contains(key) && f.at(key).is_number() && f.at(key).get<double>() > 0) return no("枠の見込みと一緒に敷居・ケーシング・戸の下のすき間の寸法が入っていて、標準のサッシ枠ではない");
  const auto says = [&](const char* w) { return product && ((product->product + product->label + (family ? family->series + family->kind : std::string())).find(w) != std::string::npos); };
  const std::string named = f.contains("type_name") && f.at("type_name").is_string() ? f.at("type_name").get<std::string>() : std::string();
  const bool glazed = says("勝手口") || says("テラスドア") || named.find("ガラス") != std::string::npos || named.find("勝手口") != std::string::npos;
  doc::SashSolidsAsk ask;
  ask.sash.way = doc::sashWayOf(type, f.value("pivot", std::string("vertical")), product ? product->openingWay : std::string(), door && hung, glazed);
  ask.sash.toFloor = o.sill < 1.0;
  ask.sash.W = o.width, ask.sash.H = o.height;
  if (const doc::OpeningShape shape = o.shape(); shape.raked())  // (its left and right from the face it was cut from)
    std::tie(ask.sash.rakeLow, ask.sash.rakeHigh) = p.outside ? std::pair{shape.dropRight, shape.dropLeft} : std::pair{shape.dropLeft, shape.dropRight};
  ask.panels = four ? 4 : 2;
  if (product) {
    ask.sash.family = family ? family->id : std::string(), ask.sash.frame = chosen->choice.frame, ask.sash.use = product->use;
    if (!doc::sashGlassOf(chosen->glassText, ask.sash.panes, ask.sash.gaps)) ask.sash.panes = {3, 3}, ask.sash.gaps = {16};
    if (!bay && chosen->choice.size != "outer" && product->w > 0 && product->h > 0 && product->W > product->w && product->H > product->h) {
      ask.holeSide = (product->W - product->w) / 2, ask.holeHead = std::min(30.0, product->H - product->h), ask.holeFoot = product->H - product->h - ask.holeHead;
      if (ask.sash.toFloor) ask.sash.sunk = std::max(0.0, ask.holeFoot), ask.holeFoot = 0;  // docs/lanes/codereview18.md
      ask.sash.W += 2 * ask.holeSide, ask.sash.H += ask.holeHead + ask.holeFoot;
    }
  }
  const double fin = bay ? std::min(34.0, o.depth / 4) : cladding(wall, o.depth);  // from the wall's outside face
  constexpr double kReveal = 10.0;
  ask.hingeLeft = doc::sashSetOf(ask.sash, product ? [&] { json g = f; g.erase("frame_depth"); return g; }().dump() : f.dump(), ask.holeSide, ask.holeHead, p.outside);
  const double finAt = doc::sashFin(ask.sash);      // (lane sashshape3: a frame deeper than the usual one is so towards the room)
  const double room = o.depth - fin - finAt;        // from the wall's room face to the frame's
  if (finAt > kSashFin + 0.5 && room < -0.5) return no(f.value("frame_depth", 0.0) > 0 ? "入れた枠の見込みが、この壁の厚さに納まらない" : "障子 3 枚分の溝のある枠が、この壁の厚さに納まらない");
  ask.wallFace = finAt + fin;
  ask.trimInto = room > 5.0 ? room + f.value("reveal", kReveal) : 0.0;
  ask.trimThick = std::clamp(f.value("frame", 25.0), 10.0, 30.0);
  // The grip of a door: at the height given, else the usual one over the floor inside.
  const double given = std::atof(f.value("handle_height", std::string()).c_str());
  ask.grip = given > 0 ? given : 950.0 - std::min(0.0, o.sill);
  if (const std::string words = doc::sashWhyNot(ask.sash); !words.empty()) return no(words.c_str());
  return ask;
}
// The sash of one opening of an outer wall as solids; false: not one the section tells (the boxes below draw it).
bool sashOf(const doc::Object& wall, const doc::Modeler::OpeningInfo& o, const json& f, const FittingPlace& p, const doc::OpeningSash* chosen,
            FittingUse use, bool door, bool bay, const TopoDS_Shape* shown, std::vector<FrameHole>* holes, std::vector<FittingSolid>& out) {
  auto asked = sashAskOf(wall, o, f, p, chosen, door, bay);
  if (!asked) return false;
  doc::SashSolidsAsk& ask = *asked;
  sashFor(use, ask);
  const double room = o.depth - ask.wallFace;
  // The frame's room face, its left end as seen from the room, its foot.
  const gp_Vec outward = p.outside ? p.n : -p.n, right = outward.Crossed(gp_Vec(0, 0, 1));
  const double foot = o.bottom - ask.holeFoot;
  if (holes && shown && ask.holeSide >= 1.0) {
    FrameHole hole;
    hole.foot = gp_Pnt(p.face.X(), p.face.Y(), o.bottom), hole.along = p.u;
    hole.w = o.width, hole.h = o.height, hole.side = ask.holeSide, hole.head = ask.holeHead, hole.below = ask.holeFoot;
    if (ask.trimInto > 1.0) {  // no edge of the wall is seen beside the 額縁
      const doc::SashSection across = doc::sashSection(ask.sash, false, false), up = doc::sashSection(ask.sash, true, false);
      hole.room = -outward, hole.middle = (p.outside ? 0.5 : -0.5) * o.depth;
      hole.roomSide = ask.holeSide - std::min(across.insetLow, across.insetHigh) + ask.trimThick;
      hole.roomHead = ask.holeHead - up.insetHigh + ask.trimThick;
      hole.roomBelow = ask.sash.toFloor ? ask.holeFoot : ask.holeFoot - up.insetLow + ask.trimThick;
    }
    if (!widened(*shown, hole).IsNull()) {
      holes->push_back(hole);
      ask.holeSide = ask.holeHead = ask.holeFoot = 0, ask.wallMeetsTrim = true;
    }
  }
  const double depth = p.outside ? ask.wallFace : room;  // of the frame's room face from the face the opening was cut from
  gp_Pnt at = p.face.Translated(-p.n * depth - right * (ask.sash.W / 2));
  at.SetZ(foot);
  return putSash(ask, at, right, wall.id, o.id, out);
}
}  // namespace

SashAsked openingSash(const doc::Document& d, const doc::ObjectId& id, const std::string& openingId) {
  SashAsked out;
  std::string told;
  const doc::Object* host = d.find(id);
  if (!host || !host->attributes.count("opening_fittings") || !doc::Modeler::exteriorWallNormal(d, *host)) return out;
  const json fittings = json::parse(host->attributes.at("opening_fittings"), nullptr, false);
  if (!fittings.is_object() || !fittings.contains(openingId) || !fittings.at(openingId).is_object()) return out;
  const json& f = fittings.at(openingId);
  const auto list = doc::Modeler::openingsIn(d, id);
  if (!list) return out;
  for (auto o : *list) {
    if (o.id != openingId || std::abs(o.normal.Z()) > 1e-6 || o.depth <= 0) continue;
    const gp_Pnt uncut = o.center;
    if (!doc::bayWindowFronts(d).adjust(id, o) || uncut.Distance(o.center) > 1e-6) return out;
    std::vector<doc::OpeningSash> chosen;
    if (host->attributes.count("opening_sash")) chosen = doc::openingSashes(d, id);
    const auto its = std::find_if(chosen.begin(), chosen.end(), [&](const doc::OpeningSash& s) { return s.openingId == openingId; });
    const FittingPlace place = fittingPlace(d, *host, o);
    if (const auto ask = sashAskOf(*host, o, f, place, its == chosen.end() ? nullptr : &*its, doorFitting(f.value("type", std::string("none")), o.sill), false, &told))
      out.ask = std::make_shared<const doc::SashSolidsAsk>(*ask), out.fromRoom = !place.outside;
    else out.why = told;
  }
  return out;
}

void sashFor(FittingUse use, doc::SashSolidsAsk& ask) {
  ask.form = use == FittingUse::Screen         ? doc::SashForm::Outer
             : use == FittingUse::Exchange     ? doc::SashForm::Exchange
             : use == FittingUse::SmallDrawing ? doc::SashForm::Small
             : use == FittingUse::MiddleDrawing ? doc::SashForm::Middle
                                               : doc::SashForm::Plain;
}

bool putSash(const doc::SashSolidsAsk& ask, const gp_Pnt& at, const gp_Vec& right, const doc::ObjectId& host, const std::string& opening, std::vector<FittingSolid>& out) {
  const auto pieces = doc::sashSolids(ask);
  if (pieces->empty()) return false;
  gp_Trsf place;
  place.SetTransformation(gp_Ax3(at, gp_Dir(0, 0, 1), gp_Dir(right)), gp_Ax3());
  const TopLoc_Location there(place);
  for (const doc::SashPiece& s : *pieces) {
    FittingSolid made;
    made.shape = s.shape.Moved(there);
    made.host = host, made.openingId = opening;
    made.part = s.fitment != doc::SashFitment::None     ? "handle"
                : s.role == doc::SashRole::Glass        ? "glass"
                : s.role == doc::SashRole::Trim         ? "trim"
                : s.material == doc::SashMaterial::Steel ? "leaf"
                : s.leaf >= 0                            ? "sash"
                                                         : "frame";
    if (s.role == doc::SashRole::Trim && s.material == doc::SashMaterial::Unknown) made.finish = "packing";
    else if (s.material == doc::SashMaterial::Resin) made.finish = "resin";
    else if (s.material == doc::SashMaterial::Steel) made.finish = "metal";
    out.push_back(std::move(made));
  }
  return true;
}

TopoDS_Shape wallAsShown(const TopoDS_Shape& wall, const std::vector<FrameHole>& holes) {
  TopoDS_Shape out = wall;
  for (const FrameHole& h : holes)
    if (TopoDS_Shape s = widened(out, h); !s.IsNull()) out = s;
  return out;
}

// A frame's face is about 20 mm: on paper at 1:75 and smaller its lines and the leaves' run together; at 1:25 to 1:74 the
// lips and rails of a section do.
FittingUse drawingUse(double paperScale) { return paperScale > 74.0 ? FittingUse::SmallDrawing : paperScale > 24.0 ? FittingUse::MiddleDrawing : FittingUse::Drawing; }

std::vector<FittingSolid> fittingSolids(const doc::Document& d, const std::set<std::string>* only, FittingUse use, FrameHoles* holes) {
  const bool catalogue = use == FittingUse::Drawing || use == FittingUse::MiddleDrawing || use == FittingUse::SmallDrawing;
  // Lane baywindow: the windows of the bay windows (出窓) the wall openings' fittings do not draw (their sides), and
  // the openings that carry one: their fitting stands at the bay's front.
  std::vector<FittingSolid> out = doc::bayWindowFittings(d, only, use);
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
    const bool outerWall = doc::Modeler::exteriorWallNormal(d, host).has_value();  // lane sashmodel1
    // The wall with the holes shown wider so far: the next one must find room beside them.
    TopoDS_Shape shown = holes && outerWall && host.attributes.count("opening_sash") ? d.worldShape(host) : TopoDS_Shape();
    std::vector<FrameHole> wider;
    std::vector<doc::OpeningSash> chosen;
    if (outerWall && host.attributes.count("opening_sash")) chosen = doc::openingSashes(d, host.id);
    if (catalogue && host.attributes.count("opening_sash"))
      for (const doc::OpeningSash& s : doc::openingSashes(d, host.id))
        if (const doc::SashProduct* p = s.stale || s.interior ? nullptr : doc::sashProduct(s.choice.product);
            p && p->w > 0 && p->h > 0 && p->W > p->w && p->H > p->h) {
          products[s.openingId] = p;
          outerSize[s.openingId] = s.choice.size == "outer";
        }
    for (auto o : *list) {
      const gp_Pnt uncut = o.center;
      if (!bays.adjust(host.id, o)) continue;  // lane baywindow
      const bool inBay = uncut.Distance(o.center) > 1e-6;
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
      const std::size_t from = out.size();
      auto add = [&](const TopoDS_Shape& shape, const char* part) {
        if (!shape.IsNull()) out.push_back({shape, part, host.id, o.id});
      };
      FittingPlace place = fittingPlace(d, host, o);  // lane fittings1
      place.plain = use == FittingUse::MiddleDrawing || use == FittingUse::SmallDrawing;
      if (outerWall && it->value("cover", std::string()) == "shutter") {  // lane sashshape3: clear of the sash's frame
        const auto its = std::find_if(chosen.begin(), chosen.end(), [&](const doc::OpeningSash& s) { return s.openingId == o.id; });
        if (const auto ask = sashAskOf(host, o, *it, place, its == chosen.end() ? nullptr : &*its, door, inBay))
          place.frameSide = ask->holeSide, place.frameHead = ask->holeHead, place.frameNose = std::max(0.0, doc::sashSection(ask->sash, true).depth - ask->wallFace);
      }
      extraOutside(*it, place, add);
      // Lane frameinputs (例題I 抜-5): the elevation mark of a すべり出し窓, lines from the free side's corners to the
      // middle of the side it hangs on, just outside its glass: thin fins seen edge-on in the elevation.
      const auto opensAs = [&](double iw, double zi0, double zi1, double d) {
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
      };
      if (outerWall) {  // lane sashmodel1
        const auto its = std::find_if(chosen.begin(), chosen.end(), [&](const doc::OpeningSash& s) { return s.openingId == o.id; });
        const std::size_t before = wider.size();
        const bool made = sashOf(host, o, *it, place, its == chosen.end() ? nullptr : &*its, use, door, inBay, shown.IsNull() || inBay ? nullptr : &shown,
                                 shown.IsNull() ? nullptr : &wider, out);
        if (!made) wider.resize(before);
        if (wider.size() > before) {
          shown = widened(shown, wider.back());
          (*holes)[host.id] = wider;
        }
        if (made) {
          if (type == "projected") opensAs(w - 100.0, z0 + 60.0, z0 + h - 50.0, place.outside ? cladding(host, t) - 45.0 : t - cladding(host, t) + 45.0);
          continue;
        }
      }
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
            // (Lane sashmodel1: the right one of two is the nearer; of four the middle two are the room's.)
            const bool before = panes == 4 ? (k == 1 || k == 2) != place.outside : k % 2 == 1;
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
          for (const auto& [s0, s1, track] : {std::tuple{-iw / 2, 25.0, mid + 15}, std::tuple{-25.0, iw / 2, mid - 15}}) {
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
        if (type == "projected") opensAs(iw, zi0, zi1, mid - kPane / 2 - 1.0);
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
      // Lane sashmodel1: x along the wall, y into it from its face, z up.
      const auto put = [&](const std::vector<TopoDS_Shape>& parts) {
        gp_Trsf there;
        there.SetTransformation(gp_Ax3(face, gp_Dir(0, 0, 1), gp_Dir(u)), gp_Ax3());
        for (const TopoDS_Shape& s : parts)
          if (!s.IsNull()) add(s.Moved(TopLoc_Location(there)), "handle");
      };
      // An inner door on the screen: the 戸当り round the leaf, on the side it does not open to; the 引手 on both faces.
      const bool seen = use == FittingUse::Screen && !outerWall && !inBay;
      for (std::size_t k = from; seen && k < out.size(); ++k)
        if (out[k].part == "frame") out[k].finish = "wood";
      const auto stop = [&](double d0) {
        constexpr double kInto = 12.0, kDeep = 30.0;
        const double a = outward ? d0 + kLeaf : d0 - kDeep, b = a + kDeep;
        if (!seen || a < fd0 - 0.1 || b > fd1 + 0.1) return;
        add(box(-iw / 2, -iw / 2 + kInto, zi0, top, a, b), "trim"), add(box(iw / 2 - kInto, iw / 2, zi0, top, a, b), "trim");
        add(box(-iw / 2 + kInto, iw / 2 - kInto, top - kInto, top, a, b), "trim");
        for (std::size_t k = out.size() - 3; k < out.size(); ++k) out[k].finish = "stop";
      };
      const auto pulls = [&](double s, double d0) {
        if (!seen || z0 + 1000.0 > top) return;
        for (const double side : {-1.0, 1.0}) put(doc::fingerPull(s, z0 + 900.0, side < 0 ? d0 : d0 + kLeaf, side, 55.0));
      };
      // docs/174: a lever handle on both faces of a hinged leaf (its face d0..d0 + kLeaf): a rose
      // 50 square and a lever 120 long pointing to the hinge, 900 above the floor, 60 from the
      // closing edge `edge` (the lever runs the way `toHinge` says).
      auto handle = [&](double edge, double toHinge, double d0) {
        const double c = edge + toHinge * 60, hz = z0 + 900;
        if (hz + 30 > top) return;
        if (use == FittingUse::Screen) {  // lane sashmodel1: on the screen in its usual form
          for (const double side : {-1.0, 1.0}) put(doc::leverHandle(c, hz, side < 0 ? d0 : d0 + kLeaf, side, toHinge));
          return;
        }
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
        stop(d0);
      } else if (type == "swing_double") {
        const double d0 = outward ? fd0 : fd1 - kLeaf;
        add(box(-iw / 2, 0, zi0, top, d0, d0 + kLeaf), "leaf");
        add(box(0, iw / 2, zi0, top, d0, d0 + kLeaf), "leaf");
        handle(0, -1.0, d0);  // the left leaf's, at the meeting edge
        handle(0, 1.0, d0);   // the right leaf's
        stop(d0);
      } else if (type == "swing_unequal") {
        // 親子開き (docs/188): the parent leaf and the child leaf side by side, closed.
        const double d0 = outward ? fd0 : fd1 - kLeaf;
        const bool hingeHigh = (it->value("hinge", std::string("left")) == "right") == outward;
        const double child = std::min(it->value("child", 300.0), iw / 2 - 1.0);
        const double meet = hingeHigh ? -iw / 2 + child : iw / 2 - child;
        add(box(std::min(meet, hingeHigh ? iw / 2 : -iw / 2), std::max(meet, hingeHigh ? iw / 2 : -iw / 2), zi0, top, d0, d0 + kLeaf), "leaf");
        add(box(std::min(meet, hingeHigh ? -iw / 2 : iw / 2), std::max(meet, hingeHigh ? -iw / 2 : iw / 2), zi0, top, d0, d0 + kLeaf), "leaf");
        handle(meet, hingeHigh ? 1.0 : -1.0, d0);  // the parent's, at the meeting edge
        stop(d0);
      } else if (type == "folding") {
        // 折れ戸 (docs/188): its panels across, closed, in the middle of the wall (as many as the 建具表's drawing has).
        const int folds = doc::sashFolds(w, it->value("fold", std::string()) == "both");
        const double panel = iw / folds;
        for (int k = 0; k < folds; ++k) add(box(-iw / 2 + k * panel, -iw / 2 + (k + 1) * panel, zi0, top, mid - kLeaf / 2, mid + kLeaf / 2), "leaf");
      } else if (type == "sliding_double") {
        add(box(-iw / 2, 25, zi0, top, mid, mid + kLeaf), "leaf");  // two tracks, side by side (the right leaf the nearer: lane sashmodel1)
        add(box(-25, iw / 2, zi0, top, mid - kLeaf, mid), "leaf");
        pulls(-iw / 2 + 45, mid), pulls(iw / 2 - 45, mid - kLeaf);
      } else if (type == "sliding_bi") {
        add(box(-iw / 2, 0, zi0, top, mid - kLeaf / 2, mid + kLeaf / 2), "leaf");
        add(box(0, iw / 2, zi0, top, mid - kLeaf / 2, mid + kLeaf / 2), "leaf");
        pulls(-45, mid - kLeaf / 2), pulls(45, mid - kLeaf / 2);
      } else {
        add(box(-iw / 2, iw / 2, zi0, top, mid - kLeaf / 2, mid + kLeaf / 2), "leaf");  // 片引き and others: one leaf
        // (Seen from the side it is cut from, as the plan's arrow: it goes to `slide`, pulled by its other end.)
        if (type == "sliding_single") pulls((it->value("slide", std::string("left")) == "right" ? -1.0 : 1.0) * (iw / 2 - 45), mid - kLeaf / 2);
      }
    }
  }
  return out;
}

}  // namespace sbr::draw
