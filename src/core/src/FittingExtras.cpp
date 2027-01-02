#include "sbr/FittingExtras.h"

#include <algorithm>
#include <cmath>

#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopLoc_Location.hxx>
#include <gp_Ax3.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include "ShutterShapes.h"
#include "ToldBeside.h"
#include "sbr/OpeningSymbols.h"

namespace sbr::draw {
namespace {
using json = nlohmann::json;
// Signs, not sizes of any product (as the leaf and track widths of OpeningSymbols.cpp).
constexpr double kLeafSign = 30.0, kRail = 40.0, kCaseHeight = 200.0, kCaseDepth = 150.0, kBoxDepth = 100.0, kSlat = 150.0;

std::string typeOf(const json& f) { return f.value("type", std::string("none")); }
std::string coverOf(const json& f) { return f.value("cover", std::string()); }

struct Stroke {
  const FittingPlace& p;
  std::vector<TopoDS_Edge>& out;
  gp_Pnt at(double s, double depth) const { return p.face.Translated(p.u * s - p.n * depth); }
  void line(double s0, double d0, double s1, double d1) const {
    const gp_Pnt a = at(s0, d0), b = at(s1, d1);
    if (a.Distance(b) > 0.5) out.push_back(BRepBuilderAPI_MakeEdge(a, b).Edge());
  }
  void box(double s0, double s1, double d0, double d1) const { line(s0, d0, s1, d0), line(s1, d0, s1, d1), line(s1, d1, s0, d1), line(s0, d1, s0, d0); }
  // Along a pattern of shares of a period, whole periods and the first dash once more at the end.
  void pattern(double s0, double d0, double s1, double d1, const std::vector<double>& marks) const {
    const double length = std::hypot(s1 - s0, d1 - d0);
    if (length < 1.0) return;
    double period = 0.0;
    for (const double m : marks) period += m;
    const double n = std::max(1.0, std::round((length - marks[0]) / period)), scale = length / (n * period + marks[0]);
    const auto piece = [&](double a, double b) {
      a = std::min(a / length, 1.0), b = std::min(b / length, 1.0);
      line(s0 + (s1 - s0) * a, d0 + (d1 - d0) * a, s0 + (s1 - s0) * b, d0 + (d1 - d0) * b);
    };
    double x = 0.0;
    for (int k = 0; k < static_cast<int>(n); ++k)
      for (std::size_t i = 0; i < marks.size(); ++i) {
        if (i % 2 == 0) piece(x, x + marks[i] * scale);
        x += marks[i] * scale;
      }
    piece(x, length);
  }
  void chain(double s0, double d0, double s1, double d1) const { pattern(s0, d0, s1, d1, {300.0, 60.0, 30.0, 60.0}); }  // 一点鎖線
  void dashed(double s0, double d0, double s1, double d1) const { pattern(s0, d0, s1, d1, {100.0, 60.0}); }
  void arrow(double s, double depth, double way, double room) const {
    const double half = std::min(room / 4, 300.0) / 2, head = std::min(half, 80.0);
    line(s - way * half, depth, s + way * half, depth);
    line(s + way * half, depth, s + way * (half - head), depth - head * 0.5);
    line(s + way * half, depth, s + way * (half - head), depth + head * 0.5);
  }
};

// s0..s1 along the wall from the middle, za..zb up (world), d0..d1 into the wall from the face it was cut from.
TopoDS_Shape block(const FittingPlace& p, double s0, double s1, double za, double zb, double d0, double d1) {
  if (!(s1 - s0 > 0.1) || !(zb - za > 0.1) || !(d1 - d0 > 0.1)) return {};
  BRepBuilderAPI_MakePolygon polygon;
  for (const auto& [s, d] : {std::pair{s0, d0}, std::pair{s1, d0}, std::pair{s1, d1}, std::pair{s0, d1}}) {
    const gp_Pnt q = p.face.Translated(p.u * s - p.n * d);
    polygon.Add(gp_Pnt(q.X(), q.Y(), za));
  }
  polygon.Close();
  if (!polygon.IsDone()) return {};
  BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
  if (!face.IsDone()) return {};
  BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, 0, zb - za));
  return prism.IsDone() ? prism.Shape() : TopoDS_Shape();
}
// The same, `from`..`to` measured out of the outer face.
TopoDS_Shape outsideBlock(const FittingPlace& p, double s0, double s1, double za, double zb, double from, double to) {
  return p.outside ? block(p, s0, s1, za, zb, -to, -from) : block(p, s0, s1, za, zb, p.t + from, p.t + to);
}

// The 戸袋 of a 雨戸 along the wall (from the opening's middle, by `u`): one leaf wide, two leaves on a two-sash window.
std::vector<std::pair<double, double>> amadoBoxes(const json& f, const FittingPlace& p) {
  const std::string side = f.value("cover_side", std::string("right")), type = typeOf(f);
  const bool halves = side == "both" || type == "sliding_double" || type == "sliding_bi";
  const double wide = f.value("case_width", halves ? p.w / 2 : p.w);
  std::vector<std::pair<double, double>> out;
  // Left and right as seen from outside: `u` runs to the right as seen from the face it was cut from.
  if (side == "both" || (side == "right") == p.outside) out.push_back({p.w / 2, p.w / 2 + wide});
  if (side == "both" || (side == "right") != p.outside) out.push_back({-p.w / 2 - wide, -p.w / 2});
  return out;
}
bool ofShutter(const json& f) { return typeOf(f) == "shutter" || coverOf(f) == "shutter"; }
bool sizesOpen(const json& f) {
  if (coverOf(f) == "amado") return !f.contains("case_width") || !f.contains("case_depth");
  return ofShutter(f) && (!f.contains("case_height") || !f.contains("case_depth"));
}
json fittingOf(const doc::Object& wall, const std::string& openingId) {
  const auto stored = wall.attributes.find("opening_fittings");
  if (stored == wall.attributes.end()) return {};
  const json all = json::parse(stored->second, nullptr, false);
  return all.is_object() && all.contains(openingId) && all.at(openingId).is_object() ? all.at(openingId) : json();
}
}  // namespace

bool doorFitting(const std::string& type, double sill) {
  if (type == "shutter" || type == "hatch") return true;
  return type != "window" && type != "projected" && sill < 1.0;
}
bool takesCover(const std::string& type) {
  return type != "none" && type != "shutter" && type != "hatch" && type != "sliding_pocket" && type != "folding";
}
bool isFittingExtraKey(const std::string& key) {
  return key == "form" || key == "hung" || key == "cover" || key == "cover_side" || key == "case_height" || key == "case_depth" || key == "case_width";
}

Status normalizeFittingExtras(const json& in, json& out) {
  const std::string type = typeOf(out);
  if (type == "none") return Status::success();
  const auto word = [&](const char* key, const std::string& fallback) {
    return !in.contains(key) ? fallback : in.at(key).is_string() ? in.at(key).get<std::string>() : std::string("?");
  };
  if (type == "shutter") {
    const std::string form = word("form", "roll");
    if (form != "roll" && form != "overhead") return Status::failure("form is roll (巻き上げ) | overhead (オーバーヘッドドア)");
    out["form"] = form;
  }
  if (type == "sliding_pocket" || type == "sliding_triple") {
    const std::string slide = word("slide", "left");
    if (slide != "left" && slide != "right" && !(slide == "both" && type == "sliding_triple"))
      return Status::failure(type == "sliding_triple" ? "slide is left|right|both (both: 3枚引違い)" : "slide is left|right");
    out["slide"] = slide;
  }
  if (in.contains("hung")) {
    const std::string hung = word("hung", "");
    if (hung != "top" && hung != "none") return Status::failure("hung is top (上吊り) | none");
    if (hung == "top") {
      if (type != "sliding_single" && type != "sliding_bi" && type != "sliding_pocket" && type != "sliding_triple")
        return Status::failure("上吊り (hung) は、片引き・両引き・引込み戸・3枚引き戸に付けます");
      out["hung"] = "top";
    }
  }
  const std::string cover = word("cover", "none");
  if (cover != "none" && cover != "shutter" && cover != "amado") return Status::failure("cover is shutter (窓シャッター) | amado (雨戸) | none");
  if (cover != "none") {
    if (!takesCover(type)) return Status::failure("雨戸・窓シャッター (cover) は、窓と、引違い・開きなどの戸に付けます");
    out["cover"] = cover;
    if (cover == "amado") {
      const std::string side = word("cover_side", "right");
      if (side != "left" && side != "right" && side != "both") return Status::failure("cover_side is left|right|both (戸袋の側、屋外から見て)");
      out["cover_side"] = side;
    }
  }
  struct Size {
    const char* key;
    double low, high;
    bool fits;
  };
  for (const Size& s : {Size{"case_height", 50, 1000, ofShutter(out)}, Size{"case_depth", 30, 1000, ofShutter(out) || cover == "amado"},
                        Size{"case_width", 100, 6000, cover == "amado"}}) {
    if (!in.contains(s.key)) continue;
    if (cover == "none" && type != "shutter") continue;  // the cover it was given for is gone
    if (!s.fits) return Status::failure(std::string(s.key) + " は、" + (std::string(s.key) == "case_width" ? "雨戸の戸袋" : "シャッターのケース") + "の寸法です");
    const json& v = in.at(s.key);
    if (!v.is_number() || !(v.get<double>() >= s.low && v.get<double>() <= s.high))
      return Status::failure(std::string(s.key) + " is " + std::to_string(static_cast<int>(s.low)) + " to " + std::to_string(static_cast<int>(s.high)));
    out[s.key] = v.get<double>();
  }
  return Status::success();
}

void keepCover(const json& before, json& next) {
  if (!before.is_object() || !before.contains("cover") || next.contains("cover") || !takesCover(typeOf(next))) return;
  for (const char* key : {"cover", "cover_side", "case_height", "case_depth", "case_width"})
    if (before.contains(key)) next[key] = before.at(key);
}

std::string fittingExtraWords(const json& f) {
  std::string words;
  if (f.value("hung", std::string()) == "top") words += "・上吊り";
  if (const std::string cover = coverOf(f); !cover.empty()) words += cover == "amado" ? "・雨戸付き" : "・窓シャッター付き";
  std::string sizes;
  for (const auto& [key, name] : {std::pair{"case_width", "幅"}, std::pair{"case_height", "高さ"}, std::pair{"case_depth", "出"}})
    if (f.contains(key)) sizes += (sizes.empty() ? "" : "・") + std::string(name) + " " + std::to_string(std::lround(f.at(key).get<double>()));
  if (!sizes.empty()) words += (coverOf(f) == "amado" ? "（戸袋 " : "（ケース ") + sizes + "）";
  return words;
}

FittingPlace fittingPlace(const doc::Document& document, const doc::Object& wall, const doc::Modeler::OpeningInfo& o, double z) {
  FittingPlace p;
  p.n = gp_Vec(o.normal.X(), o.normal.Y(), 0);
  p.u = gp_Vec(0, 0, 1).Crossed(p.n);
  p.face = gp_Pnt(o.center.X(), o.center.Y(), z);
  p.w = o.width, p.h = o.height, p.t = o.depth, p.z0 = o.bottom;
  // A wall without a build-up tells no outside: the face it was cut from is it.
  if (const auto out = doc::Modeler::exteriorWallNormal(document, wall)) p.outside = out->Dot(o.normal) > 0, p.exterior = true;
  return p;
}

// ---- Lane sashshape3: the shutters by their parts ----
std::optional<ShutterAsk> shutterAskOf(const json& f, const FittingPlace& p) {
  if (!p.exterior || !ofShutter(f)) return std::nullopt;
  ShutterAsk a;
  a.window = typeOf(f) != "shutter", a.overhead = !a.window && f.value("form", std::string("roll")) == "overhead", a.plain = p.plain;
  a.w = p.w, a.h = p.h;
  if (a.window) a.side = p.frameSide, a.head = p.frameHead, a.nose = p.frameNose;
  a.caseHigh = f.value("case_height", 0.0), a.caseDeep = f.value("case_depth", 0.0);
  return a;
}
namespace {
bool putShutter(const json& f, const FittingPlace& p, const PutSolid& add) {
  const auto ask = shutterAskOf(f, p);
  if (!ask) return false;
  const auto solids = shutterSolids(*ask);
  if (solids->empty()) return false;
  // Off the wall's face: a window's from the outer one outwards, a garage's from the room's into the room.
  const gp_Vec outward = p.outside ? p.n : -p.n, off = ask->window ? outward : -outward, along = off.Crossed(gp_Vec(0, 0, 1));
  const bool atFace = ask->window == p.outside;  // on the face it was cut from
  gp_Pnt at = p.face.Translated((atFace ? gp_Vec(0, 0, 0) : p.n * -p.t) - along * (p.w / 2));
  at.SetZ(p.z0);
  gp_Trsf there;
  there.SetTransformation(gp_Ax3(at, gp_Dir(0, 0, 1), gp_Dir(along)), gp_Ax3());
  for (const auto& [role, shape] : *solids)
    add(shape.Moved(TopLoc_Location(there)), ask->window ? "cover" : role == ShutterRole::Curtain || role == ShutterRole::Panel || role == ShutterRole::Bottom ? "leaf" : "frame");
  return true;
}
}  // namespace

// Lane sashshape3: which of the three tracks the leaf `k` along the wall is in, -1, 0 or 1 into the wall from the face it was cut from. In an
// outer wall as the 3D has it: from the room the right one the nearest, those that all go to one side before the fixed one there.
static int tripleTrack(const json& f, const FittingPlace& p, int k) {
  if (!p.exterior) return k - 1;
  const std::string slide = f.value("slide", std::string("left"));
  const int fromLeft = p.outside ? 2 - k : k;  // as seen from the room
  const bool fixedLeft = slide == "both" || (slide == "right") == p.outside;
  const int inward = (fixedLeft ? fromLeft : 2 - fromLeft) - 1;  // 1: the nearest to the room
  return p.outside ? inward : -inward;
}
bool extraSymbols(const json& f, const FittingPlace& p, std::vector<TopoDS_Edge>& out) {
  const Stroke pen{p, out};
  const std::string type = typeOf(f);
  const double w = p.w, t = p.t;
  // An outer face's depth, and a step out of it.
  const double outer = p.outside ? 0.0 : t, inner = t - outer, away = p.outside ? -1.0 : 1.0;
  if (coverOf(f) == "shutter") {
    pen.chain(-w / 2, outer + away * kRail, w / 2, outer + away * kRail);
  } else if (coverOf(f) == "amado") {
    const double deep = f.value("case_depth", kBoxDepth);
    pen.line(-w / 2, outer + away * deep / 2, w / 2, outer + away * deep / 2);  // the leaves' track
    for (const auto& [s0, s1] : amadoBoxes(f, p)) pen.box(s0, s1, outer, outer + away * deep);
  }
  if (type == "shutter") {
    // JIS A 0150:1999 付表1 「シャッター」: a chain line (一点鎖線) from jamb to jamb in line with a wall's face; the room's here.
    pen.chain(-w / 2, inner, w / 2, inner);
    if (f.value("form", std::string("roll")) == "overhead") {  // the door under the ceiling when open: as deep as it is high
      const double end = inner - away * p.h;
      pen.dashed(-w / 2, inner, -w / 2, end), pen.dashed(-w / 2, end, w / 2, end), pen.dashed(w / 2, end, w / 2, inner);
    }
    return true;
  }
  if (type == "sliding_pocket") {
    const double way = f.value("slide", std::string("left")) == "right" ? 1.0 : -1.0, half = kLeafSign / 2;
    // (Lane sashshape3: in an outer wall where the 3D has it: behind the board the sash's fin is on.)
    const double m = p.exterior && p.pocketAt > 0 ? (p.outside ? p.pocketAt : t - p.pocketAt) : t / 2;
    pen.box(-w / 2, w / 2, m - half, m + half);
    const double s0 = way * w / 2, s1 = way * 1.5 * w, wide = half + 10.0;  // the place in the wall the leaf goes to
    pen.dashed(s0, m - wide, s1, m - wide), pen.dashed(s0, m + wide, s1, m + wide), pen.line(s1, m - wide, s1, m + wide);
    pen.arrow(0, m, way, w);
    return true;
  }
  if (type == "sliding_triple") {
    const std::string slide = f.value("slide", std::string("left"));
    const double third = w / 3, thick = std::min(kLeafSign, t / 4), gap = thick + std::min(10.0, t / 20);
    for (int k = 0; k < 3; ++k) {
      const double depth = t / 2 + tripleTrack(f, p, k) * gap;
      pen.box(-w / 2 + k * third - (k ? 25.0 : 0.0), -w / 2 + (k + 1) * third + (k < 2 ? 25.0 : 0.0), depth - thick / 2, depth + thick / 2);
      const double way = slide == "both" ? (k == 0 ? 1.0 : k == 2 ? -1.0 : 0.0) : slide == "right" ? (k == 2 ? 0.0 : 1.0) : (k == 0 ? 0.0 : -1.0);
      if (way != 0.0) pen.arrow(-w / 2 + (k + 0.5) * third, depth, way, third);
    }
    return true;
  }
  if (type == "hatch") {
    pen.box(-w / 2, w / 2, 0, std::min(kLeafSign, t / 2));  // the lid, on the face it was cut from
    return true;
  }
  if (type == "folding" && f.value("fold", std::string()) == "both") {  // half the leaves to each jamb
    const bool outward = f.value("swing", std::string("in")) == "out";
    const double depth = outward ? 0.0 : t, swing = outward ? -1.0 : 1.0;
    pen.line(-w / 2, t / 2, w / 2, t / 2);
    for (const double side : {-1.0, 1.0}) {
      const double first = side * w / 2, half = w / 2;
      pen.line(first, depth, first - side * half * 0.32, depth + swing * half * 0.26);
      pen.line(first - side * half * 0.32, depth + swing * half * 0.26, first - side * half * 0.64, depth);
    }
    return true;
  }
  return false;
}

bool extraLeaves(const json& f, const FittingPlace& p, double iw, double zi0, double top, double leaf, const PutSolid& add) {
  const std::string type = typeOf(f);
  const double t = p.t;
  if (type == "shutter" && putShutter(f, p, add)) return true;
  if (type == "shutter") {
    const double d0 = p.outside ? std::max(0.0, t - leaf) : 0.0, d1 = std::min(t, d0 + leaf);
    const int n = f.value("form", std::string("roll")) == "overhead" ? 4 : std::max(1, static_cast<int>(std::lround((top - zi0) / kSlat)));
    for (int k = 0; k < n; ++k) add(block(p, -iw / 2, iw / 2, zi0 + (top - zi0) * k / n, zi0 + (top - zi0) * (k + 1) / n, d0, d1), "leaf");
    return true;
  }
  if (type == "sliding_triple") {
    const double thick = std::min(leaf, (t - 10.0) / 3), third = iw / 3;
    for (int k = 0; k < 3; ++k) {
      const double d0 = t / 2 + (tripleTrack(f, p, k) - 0.5) * thick;
      add(block(p, -iw / 2 + k * third - (k ? 25.0 : 0.0), -iw / 2 + (k + 1) * third + (k < 2 ? 25.0 : 0.0), zi0, top, d0, d0 + thick), "leaf");
    }
    return true;
  }
  if (type == "hatch") {
    add(block(p, -iw / 2, iw / 2, zi0, top, 0, std::min(leaf, t)), "leaf");
    // The crossed square of a 点検口 (as the 天井伏図's), thin fins on the lid seen in the elevation of its side.
    for (const double way : {-1.0, 1.0}) {
      const gp_Pnt a0 = p.face.Translated(p.u * (-way * iw / 2) + p.n * 1.0);
      const gp_Pnt a(a0.X(), a0.Y(), zi0);
      const gp_Vec along = p.u * (way * iw) + gp_Vec(0, 0, top - zi0), across = along.Crossed(p.n).Normalized() * 0.25;
      BRepBuilderAPI_MakePolygon polygon(a.Translated(-across), a.Translated(along - across), a.Translated(along + across), a.Translated(across), Standard_True);
      if (!polygon.IsDone()) continue;
      BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
      if (!face.IsDone()) continue;
      BRepPrimAPI_MakePrism prism(face.Face(), p.n * 1.0);
      if (prism.IsDone()) add(prism.Shape(), "symbol");
    }
    return true;
  }
  return false;
}

bool extraPanes(const json& f, const FittingPlace& p, double iw, double zi0, double zi1, double glass, const PutSolid& add) {
  if (typeOf(f) != "sliding_triple") return false;
  const double third = iw / 3, step = std::min(30.0, p.t / 4);
  for (int k = 0; k < 3; ++k) {
    const double d = p.t / 2 + tripleTrack(f, p, k) * step;
    add(block(p, -iw / 2 + k * third - (k ? 25.0 : 0.0), -iw / 2 + (k + 1) * third + (k < 2 ? 25.0 : 0.0), zi0, zi1, d - glass / 2, d + glass / 2), "glass");
  }
  return true;
}

void extraOutside(const json& f, const FittingPlace& p, const PutSolid& add) {
  const double w = p.w, z0 = p.z0, z1 = p.z0 + p.h;
  const bool roll = f.value("form", std::string("roll")) != "overhead";  // (its case is one of its parts in an outer wall)
  if (typeOf(f) == "shutter" && f.contains("case_height") && f.contains("case_depth") && !(roll && p.exterior)) {  // over the opening, on the room's side
    const double high = f.at("case_height").get<double>(), deep = f.at("case_depth").get<double>();
    add(p.outside ? block(p, -w / 2, w / 2, z1, z1 + high, p.t, p.t + deep) : block(p, -w / 2, w / 2, z1, z1 + high, -deep, 0), "frame");
  }
  if (coverOf(f) == "shutter" && !putShutter(f, p, add)) {
    const double high = f.value("case_height", kCaseHeight), deep = f.value("case_depth", kCaseDepth);
    add(outsideBlock(p, -w / 2 - kRail, w / 2 + kRail, z1, z1 + high, 0, deep), "cover");
    add(outsideBlock(p, -w / 2 - kRail, -w / 2, z0, z1, 0, kRail), "cover");
    add(outsideBlock(p, w / 2, w / 2 + kRail, z0, z1, 0, kRail), "cover");
  } else if (coverOf(f) == "amado") {  // (lane sashshape3: as before, boxes)
    const double deep = f.value("case_depth", kBoxDepth);
    add(outsideBlock(p, -w / 2, w / 2, z1, z1 + kRail, 0, deep), "cover");
    add(outsideBlock(p, -w / 2, w / 2, z0 - kRail, z0, 0, deep), "cover");
    for (const auto& [s0, s1] : amadoBoxes(f, p)) add(outsideBlock(p, s0, s1, z0 - kRail, z1 + kRail, 0, deep), "cover");
  }
}

std::vector<std::string> fittingNotes(const doc::Document& document, const std::set<std::string>& walls, bool plan,
                                      std::optional<std::pair<double, double>> storey, std::optional<gp_Dir> towards) {
  bool roll = false, overhead = false, pocket = false, hatch = false, shutter = false, amado = false;
  int open = 0, garages = 0;
  for (const doc::Object& wall : document.objects()) {
    const auto stored = wall.attributes.find("opening_fittings");
    if (stored == wall.attributes.end() || !walls.count(wall.id)) continue;
    const std::string& text = stored->second;
    if (text.find("\"cover\"") == std::string::npos && text.find("\"shutter\"") == std::string::npos &&
        text.find("\"sliding_pocket\"") == std::string::npos && text.find("\"hatch\"") == std::string::npos)
      continue;
    const auto list = doc::Modeler::openingsIn(document, wall.id);
    if (!list) continue;
    for (const auto& o : *list) {
      const json f = fittingOf(wall, o.id);
      if (!f.is_object()) continue;
      if (storey && (o.storeyZ() < storey->first - 1.0 || o.storeyZ() >= storey->second - 1.0)) continue;
      if (towards) {
        const FittingPlace p = fittingPlace(document, wall, o);
        if ((p.outside ? 1.0 : -1.0) * gp_Vec(*towards).Dot(p.n) < 0.1) continue;
      }
      const std::string type = typeOf(f), cover = coverOf(f);
      roll |= type == "shutter", overhead |= type == "shutter" && f.value("form", std::string()) == "overhead";
      pocket |= type == "sliding_pocket", hatch |= type == "hatch";
      shutter |= cover == "shutter", amado |= cover == "amado";
      open += sizesOpen(f) && (plan ? cover == "amado" : !cover.empty());
      garages += !plan && type == "shutter" && f.value("form", std::string("roll")) != "overhead" && sizesOpen(f) && doc::Modeler::exteriorWallNormal(document, wall);  // lane sashshape3: it has a case now
    }
  }
  std::vector<std::string> out;
  if (plan) {
    if (roll) out.push_back(std::string("開口を渡る一点鎖線はシャッターです") + (overhead ? "（破線は、開けた時に天井の下へ入る戸の範囲）。" : "。"));
    if (pocket) out.push_back("引込み戸の横の破線は、戸が入る壁の中の範囲です。この範囲の柱・間柱・筋かいは要確認です。");
    if (hatch) out.push_back("壁の点検口は、開口の面に戸を描いています。");
    if (shutter) out.push_back("窓の外の一点鎖線は窓シャッターです。");
    if (amado) out.push_back("窓の外の四角は雨戸の戸袋です。");
  }
  if (open > 0) out.push_back("雨戸の戸袋・窓シャッターのケースは寸法が未入力です（" + std::to_string(open) + " か所）。図の大きさは記号で、実寸ではありません。");
  if (garages > 0) out.push_back("車庫などのシャッターのケースは寸法が未入力です（" + std::to_string(garages) + " か所）。図の大きさは、巻いた幕が入る標準の形で、製品の寸法ではありません。");
  return out;
}

std::vector<std::string> fittingProblems(const doc::Document& document, const doc::ObjectId& wallId, const std::string& openingId) {
  std::vector<std::string> out;
  const doc::Object* wall = document.find(wallId);
  if (!wall) return out;
  const json f = fittingOf(*wall, openingId);
  if (!f.is_object()) return out;
  // Lane sashshape3: a window or door of an outer wall that is not drawn by its real parts: why, in one line.
  if (const SashAsked sash = openingSash(document, wallId, openingId); !sash.why.empty()) out.push_back(sash.why + "ため、断面の部品ではなく箱の形で描いています");
  const bool pocket = typeOf(f) == "sliding_pocket", amado = coverOf(f) == "amado";
  if (!pocket && !amado) return out;
  const auto list = doc::Modeler::openingsIn(document, wallId);
  if (!list) return out;
  const auto self = std::find_if(list->begin(), list->end(), [&](const auto& o) { return o.id == openingId; });
  if (self == list->end() || std::abs(self->normal.Z()) > 1e-6) return out;
  const FittingPlace p = fittingPlace(document, *wall, *self);
  const auto along = [&](const gp_Pnt& q) { return gp_Vec(gp_Pnt(p.face.X(), p.face.Y(), 0), gp_Pnt(q.X(), q.Y(), 0)).Dot(p.u); };
  double w0 = 1e300, w1 = -1e300;
  for (TopExp_Explorer e(document.worldShape(*wall), TopAbs_VERTEX); e.More(); e.Next()) {
    const double s = along(BRep_Tool::Pnt(TopoDS::Vertex(e.Current())));
    w0 = std::min(w0, s), w1 = std::max(w1, s);
  }
  std::vector<std::pair<double, double>> places;
  if (pocket) places.push_back(f.value("slide", std::string("left")) == "right" ? std::pair{p.w / 2, 1.5 * p.w} : std::pair{-1.5 * p.w, -p.w / 2});
  else places = amadoBoxes(f, p);
  const std::string what = pocket ? "引込み戸の戸が入る壁の範囲" : "雨戸の戸袋";
  for (const auto& [s0, s1] : places) {
    if (const double over = std::max(w0 - s0, s1 - w1); over > 1.0) out.push_back(what + "が、壁の端から " + std::to_string(std::lround(over)) + " mm 出ます（要確認）");
    for (const auto& o : *list) {
      if (o.id == openingId || std::abs(o.normal.Z()) > 1e-6) continue;
      const double c = along(o.center);
      if (c + o.width / 2 > s0 + 1.0 && c - o.width / 2 < s1 - 1.0 && o.bottom < p.z0 + p.h - 1.0 && o.bottom + o.height > p.z0 + 1.0)
        out.push_back(what + "が、隣の開口に当たります（要確認）");
    }
    if (!pocket) continue;
    int members = 0;
    for (const doc::Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || (kind->second != "column" && kind->second != "stud" && kind->second != "brace")) continue;
      const Bnd_Box box = document.worldBounds(o);
      if (box.IsVoid()) continue;
      const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
      if (hi.Z() < p.z0 + 1.0 || lo.Z() > p.z0 + p.h - 1.0) continue;
      double a0 = 1e300, a1 = -1e300, d0 = 1e300, d1 = -1e300;
      for (const double x : {lo.X(), hi.X()})
        for (const double y : {lo.Y(), hi.Y()}) {
          const gp_Pnt q(x, y, 0);
          const double s = along(q), d = -gp_Vec(gp_Pnt(p.face.X(), p.face.Y(), 0), q).Dot(p.n);
          a0 = std::min(a0, s), a1 = std::max(a1, s), d0 = std::min(d0, d), d1 = std::max(d1, d);
        }
      members += a1 > s0 + 1.0 && a0 < s1 - 1.0 && d1 > 1.0 && d0 < p.t - 1.0;
    }
    if (members > 0) out.push_back(what + "に、柱・間柱・筋かいが " + std::to_string(members) + " 本あります（要確認。部材は動かしていません）");
  }
  return out;
}

std::string takeTold() {
  std::string words;
  for (const std::string& t : toldBeside()) words += (words.empty() ? "" : "。") + t;
  toldBeside().clear();
  return words;
}
}  // namespace sbr::draw
