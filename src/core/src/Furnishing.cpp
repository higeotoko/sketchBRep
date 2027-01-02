// 造作 as objects of the model (Furnishing.h, docs/lanes/furniture1.md).
#include "sbr/doc/Furnishing.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRep_Builder.hxx>
#include <Bnd_Box.hxx>
#include <Standard_Failure.hxx>
#include <TopoDS_Compound.hxx>
#include <TopoDS_Solid.hxx>
#include <gp_Ax2.hxx>
#include <gp_Ax3.hxx>
#include <nlohmann/json.hpp>

#include "InteriorRooms.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/CommandStack.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/EntrancePlatform.h"  // lane partdetail2
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string mm(double v) {
  std::string d = std::to_string(std::llround(std::abs(v)));
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return (std::llround(v) < 0 ? "-" : "") + d;
}

bool cabinet(const std::string& kind) { return furnishingCabinet(kind); }
bool bar(const std::string& kind) { return furnishingBar(kind); }
// `mount` its top (the others' bars: their centre).
bool byTop(const std::string& kind) { return kind == "counter" || kind == "handrail"; }

FurnishingSpec usualOf(const char* kind, double width, double depth, double height, double mount, double board, int tiers = 0, int doors = 0,
                       double middle = 0, double upperDepth = 0) {
  FurnishingSpec s;
  s.kind = kind;
  s.width = width, s.depth = depth, s.height = height, s.mount = mount, s.board = board;
  s.tiers = tiers, s.doors = doors, s.middle = middle, s.upperDepth = upperDepth;
  return s;
}

json specJson(const FurnishingSpec& s) {
  json j{{"kind", s.kind}, {"width", s.width}, {"depth", s.depth}, {"height", s.height}, {"mount", s.mount}, {"board", s.board}, {"guide", s.guide}};
  if (s.kind == "shelf" || cabinet(s.kind)) j["tiers"] = s.tiers;
  if (cabinet(s.kind)) j["doors"] = s.doors;
  if (s.kind == "closet") j["middle"] = s.middle, j["upper_depth"] = s.upperDepth;
  for (const auto& [key, value] : {std::pair<const char*, const std::string*>{"mark", &s.mark}, {"name", &s.name}, {"material", &s.material},
                                   {"finish", &s.finish}, {"hardware", &s.hardware}, {"backing", &s.backing}, {"note", &s.note}})
    if (!value->empty()) j[key] = *value;
  if (s.needsBacking) j["needs_backing"] = *s.needsBacking;
  // Lane fitout1: only what is given (what was made before is written as it was).
  if (s.backingWidth >= 0) j["backing_width"] = s.backingWidth;
  if (s.backingBottom >= 0) j["backing_bottom"] = s.backingBottom;
  if (s.backingTop >= 0) j["backing_top"] = s.backingTop;
  if (!s.shelfType.empty()) j["shelf_type"] = s.shelfType;
  if (s.drawers > 0) j["drawers"] = s.drawers, j["drawer_side"] = s.drawersLeft ? "left" : "right";
  if (s.bars > 0) j["bars"] = s.bars;
  return j;
}
std::optional<FurnishingSpec> specFrom(const std::string& text) {
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return std::nullopt;
  try {
    const FurnishingKind* kind = furnishingKind(j.value("kind", std::string()));
    if (!kind) return std::nullopt;
    FurnishingSpec s = kind->usual;
    s.width = j.value("width", s.width), s.depth = j.value("depth", s.depth), s.height = j.value("height", s.height);
    s.mount = j.value("mount", s.mount), s.board = j.value("board", s.board);
    s.tiers = j.value("tiers", s.tiers), s.doors = j.value("doors", s.doors);
    s.middle = j.value("middle", s.middle), s.upperDepth = j.value("upper_depth", s.upperDepth);
    s.guide = j.value("guide", false);
    s.mark = j.value("mark", std::string()), s.name = j.value("name", std::string());
    s.material = j.value("material", std::string()), s.finish = j.value("finish", std::string());
    s.hardware = j.value("hardware", std::string()), s.backing = j.value("backing", std::string()), s.note = j.value("note", std::string());
    if (j.contains("needs_backing")) s.needsBacking = j.at("needs_backing").get<bool>();
    s.backingWidth = j.value("backing_width", -1.0), s.backingBottom = j.value("backing_bottom", -1.0), s.backingTop = j.value("backing_top", -1.0);
    s.shelfType = j.value("shelf_type", std::string()), s.drawers = j.value("drawers", 0), s.bars = j.value("bars", 0);
    s.drawersLeft = j.value("drawer_side", std::string()) == "left";
    return s;
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

// ---- rooms

bool inside(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &a = outline[i], &b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}
struct Rooms {  // the closed ones, each with the height it goes up to
  struct One {
    RoomInfo info;
    double z0 = 0, z1 = 0;
  };
  std::vector<One> all;
  explicit Rooms(const Document& document) {
    std::vector<double> floors;
    for (const FloorLevel& l : document.settings().levels) floors.push_back(l.elevation);
    std::sort(floors.begin(), floors.end());
    for (RoomInfo& r : Modeler::roomsIn(document)) {
      if (!r.closed || r.centre.size() < 3) continue;
      One one;
      one.z0 = r.at.Z() - 700.0;  // a 土間 under the storey's floor
      one.z1 = r.at.Z() + 3000.0;
      for (const double f : floors)
        if (f > r.at.Z() + 700.0) {
          one.z1 = f - 700.0;
          break;
        }
      one.info = std::move(r);
      all.push_back(std::move(one));
    }
  }
  const One* at(const gp_Pnt& p) const {
    const One* best = nullptr;
    for (const One& r : all)
      if (p.Z() >= r.z0 && p.Z() < r.z1 && inside(r.info.centre, p.X(), p.Y()) &&
          (!best || std::abs(r.info.at.Z() - p.Z()) < std::abs(best->info.at.Z() - p.Z())))
        best = &r;
    return best;
  }
};

struct Side {  // a side of a room, as one faces it from inside
  gp_Pnt a, b;  // left, right
  gp_Dir in{0, -1, 0};
  double length = 0;
};
std::vector<Side> sidesOf(const std::vector<gp_Pnt>& outline) {
  double area = 0;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) area += outline[j].X() * outline[i].Y() - outline[i].X() * outline[j].Y();
  std::vector<Side> out;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &p = outline[j], &q = outline[i];
    const double dx = q.X() - p.X(), dy = q.Y() - p.Y(), length = std::hypot(dx, dy);
    if (length < 1.0) continue;
    Side s;
    s.length = length;
    s.in = area > 0 ? gp_Dir(-dy, dx, 0) : gp_Dir(dy, -dx, 0);
    s.a = area > 0 ? q : p, s.b = area > 0 ? p : q;
    out.push_back(s);
  }
  return out;
}
bool doorOn(const Side& s, const std::vector<OpeningRow>& openings, double floor) {
  const gp_Vec along(s.a, s.b);
  for (const OpeningRow& o : openings) {
    if (o.kind == "window" || o.bottom > floor + 1000.0 || o.bottom + o.height < floor) continue;
    const gp_Vec to(s.a, gp_Pnt(o.center.X(), o.center.Y(), s.a.Z()));
    if (std::abs(to.Dot(gp_Vec(s.in))) > 300.0 || std::abs(gp_Vec(o.normal).Dot(gp_Vec(s.in))) < 0.7) continue;
    const double t = to.Dot(along) / s.length;
    if (t > 0 && t < s.length) return true;
  }
  return false;
}

// 「造3」: the next number no furnishing has.
std::string freeMark(const Document& document) {
  std::set<std::string> taken;
  for (const FurnishingInfo& f : furnishingsIn(document, true)) taken.insert(f.spec.mark);
  int n = 1;
  while (taken.count("造" + std::to_string(n))) ++n;
  return "造" + std::to_string(n);
}
// All that a mark stands for.
std::string sameKey(FurnishingSpec s) {
  s.mark.clear();
  s.guide = false;
  return specJson(s).dump();
}

Status given(FurnishingSpec& s, const FurnishingInput& input) {
  if (input.width) s.width = *input.width;
  if (input.depth) s.depth = *input.depth;
  if (input.height) s.height = *input.height;
  if (input.mount) s.mount = *input.mount;
  if (input.board) s.board = *input.board;
  if (input.middle) s.middle = *input.middle;
  if (input.upperDepth) s.upperDepth = *input.upperDepth;
  if (input.tiers) s.tiers = *input.tiers;
  if (input.doors) s.doors = *input.doors;
  if (input.backingWidth) s.backingWidth = std::max(-1.0, *input.backingWidth);
  if (input.backingBottom) s.backingBottom = std::max(-1.0, *input.backingBottom);
  if (input.backingTop) s.backingTop = std::max(-1.0, *input.backingTop);
  if (input.drawers) s.drawers = *input.drawers;
  if (input.drawersLeft) s.drawersLeft = *input.drawersLeft;
  if (input.bars) s.bars = *input.bars;
  if (input.shelfType) {
    if (!input.shelfType->empty() && *input.shelfType != "movable" && *input.shelfType != "fixed") return Status::failure("棚板は movable（可動）・fixed（固定）・空（未入力）です");
    s.shelfType = *input.shelfType;
  }
  for (const auto& [to, from] : {std::pair<std::string*, const std::optional<std::string>*>{&s.mark, &input.mark}, {&s.name, &input.name},
                                 {&s.material, &input.material}, {&s.finish, &input.finish}, {&s.hardware, &input.hardware},
                                 {&s.backing, &input.backing}, {&s.note, &input.note}}) {
    if (!*from) continue;
    if ((*from)->size() > 300 || (*from)->find('\n') != std::string::npos) return Status::failure("言葉は 1 行・100 字までです");
    *to = **from;
  }
  if (input.needsBacking) s.needsBacking = *input.needsBacking;
  const std::string label = furnishingKind(s.kind)->label;
  if ((input.tiers && s.kind != "shelf" && !cabinet(s.kind)) || (input.doors && !cabinet(s.kind)) ||
      ((input.middle || input.upperDepth) && s.kind != "closet"))
    return Status::failure(label + "には、その寸法（段・扉・中段）はありません");
  if (((input.drawers || input.drawersLeft) && !cabinet(s.kind)) || (input.shelfType && s.kind != "shelf" && !cabinet(s.kind)) || (input.bars && !furnishingGuard(s.kind)))
    return Status::failure(label + "には、その項目（引出し・棚板の可動と固定・縦格子）はありません");
  if ((input.backingWidth || input.backingBottom || input.backingTop) && furnishingGuard(s.kind)) return Status::failure(label + "は床に立つので、壁の下地の範囲はありません");
  if (input.depth && s.kind == "mirror") return Status::failure("鏡の出は、厚さ（board）で決めます");
  if (input.board && s.kind == "paper_holder") return Status::failure("紙巻器に、板の厚さはありません");
  if (input.height && (bar(s.kind) || s.kind == "counter"))
    return Status::failure(label + "の高さは「取り付ける高さ」（mount）で決めます");
  if (input.mount && s.kind == "closet") return Status::failure("押入の高さは、中段（middle）と枕棚（height）の上端で決めます");
  if (input.sized()) s.guide = false;
  return Status::success();
}
}  // namespace

const std::vector<FurnishingKind>& furnishingKinds() {
  static const std::vector<FurnishingKind> kinds = [] {
    std::vector<FurnishingKind> k;
    const auto add = [&](const char* label, FurnishingSpec usual, bool fill, bool backing, const char* mountWord) {
      k.push_back({usual.kind, label, usual, fill, backing, mountWord});
    };
    add("玄関収納", usualOf("entrance_storage", 1200, 400, 900, 0, 20, 2, 3), false, false, "下端");
    add("カウンター", usualOf("counter", 1800, 450, 30, 750, 30), false, true, "上端");
    add("棚", usualOf("shelf", 900, 250, 724, 900, 24, 3), false, true, "いちばん下の棚板の下端");
    add("押入の中段・枕棚", usualOf("closet", 1700, 800, 1800, 0, 24, 0, 0, 800, 400), true, true, "床");
    add("ハンガーパイプ", usualOf("hanger_pipe", 1700, 300, 32, 1700, 32), true, true, "芯");
    add("洗面台（造作）", usualOf("washstand", 900, 600, 800, 0, 20, 1, 2), false, false, "下端");
    add("キッチン（造作）", usualOf("kitchen", 2400, 650, 850, 0, 20, 1, 4), false, false, "下端");
    add("手すり", usualOf("handrail", 600, 60, 35, 750, 35), false, true, "上端");
    // Lane fitout1: after the others, whose order the menus keep.
    add("紙巻器", usualOf("paper_holder", 160, 110, 120, 700, 5), false, true, "下端");
    add("タオル掛け", usualOf("towel_bar", 400, 70, 20, 1200, 20), false, true, "芯");
    add("鏡", usualOf("mirror", 600, 5, 800, 1000, 5), false, true, "下端");
    add("物干し金物", usualOf("laundry_bar", 1500, 400, 30, 1900, 30), false, true, "芯");
    add("カーテンレール", usualOf("curtain_rail", 1800, 80, 20, 2100, 20), false, true, "芯");
    add("ニッチ", usualOf("niche", 300, 80, 400, 1200, 15), false, false, "下端");
    add("手すり・柵（吹抜け）", usualOf("guard", 1800, 60, 1100, 0, 40), false, false, "下端");
    add("手すり・柵（階段の上り口）", usualOf("stair_guard", 900, 60, 1100, 0, 40), false, false, "下端");
    add("式台", usualOf(kEntrancePlatform, 1200, 300, 90, 0, 30), false, false, "土間からの下端");  // lane partdetail2
    return k;
  }();
  return kinds;
}
bool furnishingCabinet(const std::string& kind) { return kind == "entrance_storage" || kind == "washstand" || kind == "kitchen"; }
bool furnishingBar(const std::string& kind) {
  return kind == "hanger_pipe" || kind == "handrail" || kind == "towel_bar" || kind == "laundry_bar" || kind == "curtain_rail";
}
bool furnishingGuard(const std::string& kind) { return kind == "guard" || kind == "stair_guard"; }
bool furnishingSmall(const std::string& kind) {
  return kind == "paper_holder" || kind == "towel_bar" || kind == "mirror" || kind == "laundry_bar" || kind == "curtain_rail" || kind == "niche";
}
const FurnishingKind* furnishingKind(const std::string& key) {
  for (const FurnishingKind& k : furnishingKinds())
    if (k.key == key) return &k;
  return nullptr;
}

namespace {
constexpr double kNicheEdge = 1.0;  // a ニッチ's edge stands out from the wall's face by this, to be seen on the screen
}
double furnishingBottom(const FurnishingSpec& s) {
  if (byTop(s.kind)) return s.mount - s.board;
  if (bar(s.kind)) return s.mount - s.board / 2;
  if (s.kind == "closet") return (s.middle > 0 ? s.middle : s.height) - s.board;
  return s.mount;
}
double furnishingTop(const FurnishingSpec& s) {
  if (byTop(s.kind)) return s.mount;
  if (bar(s.kind)) return s.mount + s.board / 2;
  if (s.kind == "closet") return s.upperDepth > 0 ? s.height : s.middle;
  return s.mount + s.height;
}
double furnishingReach(const FurnishingSpec& s) {
  if (bar(s.kind)) return s.depth + s.board / 2;
  if (s.kind == "closet" && s.middle <= 0) return s.upperDepth;
  if (s.kind == "niche") return kNicheEdge;  // it goes into the wall
  return s.depth;
}

Result<FurnishingSpec> checkedFurnishing(FurnishingSpec s) {
  using R = Result<FurnishingSpec>;
  const FurnishingKind* kind = furnishingKind(s.kind);
  if (!kind) return R::failure("造作の種類がありません：" + s.kind + "（furnishing_catalog で種類を見ます）");
  const auto fits = [](double v, double lo, double hi) { return std::isfinite(v) && v >= lo && v <= hi; };
  if (!fits(s.width, 100, 12000)) return R::failure("幅は 100〜12,000 mm です");
  if (!fits(s.board, 5, 100)) return R::failure(bar(s.kind) ? "径は 5〜100 mm です" : "板の厚さは 5〜100 mm です");
  if (s.kind == "mirror") s.depth = s.board;
  if (!fits(s.depth, bar(s.kind) ? s.board / 2 : furnishingGuard(s.kind) ? 10.0 : furnishingSmall(s.kind) ? 5.0 : 50.0, 3000))
    return R::failure(bar(s.kind) ? "壁からの出は、径の半分〜3,000 mm です" : "奥行は 50〜3,000 mm です");
  if (bar(s.kind) || s.kind == "counter") s.height = s.board;
  if (s.kind == "closet") {
    s.mount = 0;
    if (s.middle <= 0) s.middle = 0;
    if (s.upperDepth <= 0) s.upperDepth = 0;
    if (s.middle == 0 && s.upperDepth == 0) return R::failure("中段か枕棚の、どちらかは要ります");
    if (s.middle > 0 && !fits(s.middle, s.board, 4000)) return R::failure("中段の高さは 4,000 mm までです");
    if (s.upperDepth > 0 && !fits(s.upperDepth, 50, 3000)) return R::failure("枕棚の奥行は 50〜3,000 mm です");
    if (s.upperDepth == 0) s.height = s.middle;
    else if (!fits(s.height, s.middle > 0 ? s.middle + s.board : s.board, 5000)) return R::failure("枕棚は中段より上、床から 5,000 mm までです");
  }
  if (s.kind == "shelf") {
    if (s.tiers < 1 || s.tiers > 20) return R::failure("棚板は 1〜20 枚です");
    if (s.tiers == 1) s.height = s.board;
    if (!fits(s.height, s.tiers * s.board, 5000)) return R::failure("棚の高さが、棚板の厚さの合計より低いです");
  }
  if (cabinet(s.kind)) {
    if (!fits(s.height, 100, 5000)) return R::failure("高さは 100〜5,000 mm です");
    if (s.width < 3 * s.board || s.depth < 3 * s.board) return R::failure("板の厚さに対して小さすぎます");
    if (s.tiers < 0 || s.tiers > 20 || (s.tiers + 2) * s.board > s.height) return R::failure("中の棚板は 0〜20 枚で、高さに入る数です");
    if (s.doors < 0 || s.doors > 20 || (s.doors > 0 && s.width / s.doors < 60)) return R::failure("扉は 0〜20 枚で、1 枚 60 mm 以上です");
  }
  if (s.kind == kEntrancePlatform && !fits(s.height, s.board, 600)) return R::failure("式台の高さは、踏板の厚さ〜600 mm です");  // lane partdetail2
  if (s.kind == "paper_holder" || s.kind == "mirror" || s.kind == "niche" || furnishingGuard(s.kind)) {  // lane fitout1
    if (!fits(s.height, 20, 5000)) return R::failure("高さは 20〜5,000 mm です");
    if (s.kind == "niche" && (s.width < 3 * s.board || s.height < 3 * s.board || s.depth <= s.board)) return R::failure("ニッチの板の厚さに対して小さすぎます");
    if (furnishingGuard(s.kind) && (s.width < 3 * s.board || s.height < 3 * s.board)) return R::failure("柵の材の太さに対して小さすぎます");
    if (s.bars < 0 || s.bars > 200 || (s.bars > 0 && (s.bars + 2) * s.board / 2 > s.width)) return R::failure("縦格子は 0〜200 本で、幅に入る数です");
  }
  if (s.drawers < 0 || s.drawers > 12 || (s.drawers > 0 && s.height / s.drawers < 50)) return R::failure("引出しは 0〜12 段で、1 段 50 mm 以上です");
  if (s.drawers > 0 && s.width / (s.doors + 1) < 100) return R::failure("引出しと扉が、幅に対して多すぎます");
  if (s.backingWidth >= 0 && !fits(s.backingWidth, 10, 12000)) return R::failure("下地の範囲の幅は 10〜12,000 mm です");
  if (s.backingBottom > 6000 || s.backingTop > 6000 || (s.backingBottom >= 0 && s.backingTop >= 0 && s.backingTop < s.backingBottom + 10))
    return R::failure("下地の範囲は、下端より上端が上で、床から 6,000 mm までです");
  if (!fits(furnishingBottom(s), -1e-6, 5000)) return R::failure("取り付ける高さは、床より上で 5,000 mm までです");
  return s;
}

std::vector<std::array<double, 6>> furnishingGuardParts(const FurnishingSpec& s) {
  const double w = s.width / 2, t = s.board, z0 = s.mount, z1 = s.mount + s.height, thin = t / 2;
  std::vector<std::array<double, 6>> out{{-w, -s.depth, z1 - t, w, 0, z1}, {-w, -s.depth, z0, -w + t, 0, z1 - t}, {w - t, -s.depth, z0, w, 0, z1 - t}};
  const double pitch = (s.width - t) / (s.bars + 1), in = std::max(0.0, (s.depth - thin) / 2);
  for (int k = 1; k <= s.bars; ++k) {
    const double x = -w + t / 2 + k * pitch;
    out.push_back({x - thin / 2, -s.depth + in, z0, x + thin / 2, -in, z1 - t});
  }
  return out;
}

TopoDS_Shape furnishingShape(const FurnishingSpec& s) {
  BRep_Builder builder;
  TopoDS_Compound all;
  builder.MakeCompound(all);
  const double w = s.width / 2, t = s.board;
  // y: out from the wall (0: at the wall).
  const auto box = [&](double x0, double y0, double z0, double x1, double y1, double z1) {
    if (x1 - x0 < 1e-6 || y1 - y0 < 1e-6 || z1 - z0 < 1e-6) return;
    builder.Add(all, BRepPrimAPI_MakeBox(gp_Pnt(x0, -y1, z0), gp_Pnt(x1, -y0, z1)).Solid());
  };
  try {
    if (bar(s.kind)) {
      const double z = (furnishingBottom(s) + furnishingTop(s)) / 2;
      builder.Add(all, BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(-w, -s.depth, z), gp::DX()), t / 2, s.width).Solid());
    } else if (s.kind == "counter") {
      box(-w, 0, s.mount - t, w, s.depth, s.mount);
    } else if (s.kind == "shelf") {
      for (int k = 0; k < s.tiers; ++k) {
        const double z = s.mount + (s.tiers > 1 ? k * (s.height - t) / (s.tiers - 1) : 0.0);
        box(-w, 0, z, w, s.depth, z + t);
      }
    } else if (s.kind == "closet") {
      if (s.middle > 0) box(-w, 0, s.middle - t, w, s.depth, s.middle);
      if (s.upperDepth > 0) box(-w, 0, s.height - t, w, s.upperDepth, s.height);
    } else if (furnishingGuard(s.kind)) {
      for (const auto& p : furnishingGuardParts(s)) box(p[0], -p[4], p[2], p[3], -p[1], p[5]);
    } else if (s.kind == kEntrancePlatform) {  // lane partdetail2
      for (const auto& p : platformParts(s)) box(p[0], -p[4], p[2], p[3], -p[1], p[5]);
    } else if (s.kind == "paper_holder" || s.kind == "mirror") {
      box(-w, 0, s.mount, w, s.depth, s.mount + s.height);
    } else if (s.kind == "niche") {  // its back and its four sides, in the wall
      const double z0 = s.mount, z1 = s.mount + s.height, e = kNicheEdge;
      box(-w, -s.depth, z0, w, -s.depth + t, z1);
      box(-w, -s.depth + t, z0, -w + t, e, z1), box(w - t, -s.depth + t, z0, w, e, z1);
      box(-w + t, -s.depth + t, z0, w - t, e, z0 + t), box(-w + t, -s.depth + t, z1 - t, w - t, e, z1);
    } else {  // a cabinet: its sides, its bottom, its top, the boards inside, the doors
      const double z0 = s.mount, z1 = s.mount + s.height, body = s.doors > 0 || s.drawers > 0 ? s.depth - t : s.depth;
      // Lane fitout1: the drawers' column at one end, a board between it and the doors' part.
      const double one = s.width / std::max(1, s.doors + (s.drawers > 0 ? 1 : 0)), column = s.drawers > 0 ? one : 0.0;
      const double shelf0 = s.drawersLeft ? -w + column : -w, shelf1 = s.drawersLeft ? w : w - column;
      if (s.drawers > 0 && s.doors > 0) {
        const double x = s.drawersLeft ? shelf0 : shelf1;
        box(x - t / 2, 0, z0 + t, x + t / 2, body, z1 - t);
      }
      box(-w, 0, z1 - t, w, s.depth, z1);
      box(-w, 0, z0, -w + t, body, z1 - t);
      box(w - t, 0, z0, w, body, z1 - t);
      box(-w + t, 0, z0, w - t, body, z0 + t);
      for (int k = 1; k <= s.tiers && shelf1 - shelf0 > 3 * t; ++k) {
        const double z = z0 + k * (s.height - t) / (s.tiers + 1);
        box(column > 0 && s.drawersLeft ? shelf0 + t / 2 : -w + t, 0, z, column > 0 && !s.drawersLeft ? shelf1 - t / 2 : w - t, body, z + t);
      }
      const double gap = 3.0;
      const auto front = [&](int k) { return std::pair<double, double>{shelf0 + k * one + (shelf0 + k * one > -w + 1.0 ? gap / 2 : 0), shelf0 + (k + 1) * one - (shelf0 + (k + 1) * one < w - 1.0 ? gap / 2 : 0)}; };
      for (int k = 0; k < s.doors; ++k) box(front(k).first, body, z0, front(k).second, s.depth, z1 - t - gap);
      const double each = (s.height - t) / std::max(1, s.drawers), x0 = s.drawersLeft ? -w : shelf1, x1 = s.drawersLeft ? shelf0 : w;
      for (int k = 0; k < s.drawers; ++k)
        box(x0 + (x0 > -w + 1.0 ? gap / 2 : 0), body, z0 + k * each + (k ? gap / 2 : 0), x1 - (x1 < w - 1.0 ? gap / 2 : 0), s.depth, z0 + (k + 1) * each - (k + 1 < s.drawers ? gap / 2 : gap));
    }
  } catch (const Standard_Failure&) {
    return {};
  }
  return all;
}

gp_Trsf furnishingPlace(const gp_Pnt& atWall, const gp_Dir& front) {
  const gp_Dir f(front.X(), front.Y(), 0);
  gp_Trsf t;
  t.SetTransformation(gp_Ax3(atWall, gp::DZ(), gp_Dir(-f.Y(), f.X(), 0)), gp_Ax3(gp::Origin(), gp::DZ(), gp::DX()));
  return t;
}

gp_Dir FurnishingInfo::front() const { return gp_Dir(0, -1, 0).Transformed(place); }
std::vector<gp_Pnt> FurnishingInfo::outline() const {
  const double w = spec.width / 2, d = -furnishingReach(spec), b = bar(spec.kind) ? spec.board / 2 - spec.depth : 0.0;
  return {at(-w, b, 0), at(w, b, 0), at(w, d, 0), at(-w, d, 0)};
}
bool FurnishingInfo::needsBacking() const {
  const FurnishingKind* kind = furnishingKind(spec.kind);
  return spec.needsBacking.value_or(kind && kind->backing);
}

bool isFurnishing(const Object& o) { return attr(o, "kind") == kFurnishing && o.attributes.count(kFurnishing) > 0; }

namespace {
std::vector<FurnishingInfo> readAll(const Document& document) {
  std::vector<FurnishingInfo> out;
  std::map<std::string, std::string> marks;  // mark -> what it stands for
  std::vector<std::size_t> unmarked;
  for (const Object& o : document.objects()) {
    if (!isFurnishing(o)) continue;
    const auto spec = specFrom(attr(o, kFurnishing));
    if (!spec) continue;
    FurnishingInfo f;
    f.id = o.id;
    f.spec = *spec;
    f.place = document.worldTransform(o);
    f.label = !spec->name.empty() ? spec->name : furnishingKind(spec->kind)->label;
    if (!o.recipe.modifiers.empty()) f.problems.push_back("形を手で変えています（図は、入れた寸法で描きます）");
    if (gp::DZ().Transformed(f.place).Z() < 0.9999) f.problems.push_back("傾いています（図は、まっすぐ立てて描きます）");
    // The same thing twice (a copy) has one mark; a copy changed since gets a mark of its own.
    if (f.spec.mark.empty() || !marks.emplace(f.spec.mark, sameKey(f.spec)).second) {
      if (f.spec.mark.empty() || marks[f.spec.mark] != sameKey(f.spec)) unmarked.push_back(out.size());
    }
    out.push_back(std::move(f));
  }
  int n = 0;
  std::map<std::string, std::string> late;  // the same among those
  for (const std::size_t i : unmarked) {
    const auto [it, fresh] = late.emplace(sameKey(out[i].spec), std::string());
    if (fresh) {
      do it->second = "造" + std::to_string(++n);
      while (marks.count(it->second));
      marks[it->second] = it->first;
    }
    out[i].spec.mark = it->second;
  }
  if (out.empty()) return out;

  // Where each is, and what does not fit there.
  const Rooms rooms(document);
  std::map<std::string, std::string> levels;
  for (const FloorLevel& l : document.settings().levels) levels[l.id] = l.name;
  const OpeningSchedule schedule = openingSchedule(document);
  std::map<ObjectId, std::optional<interior::Room>> read;
  for (FurnishingInfo& f : out) {
    const double reach = furnishingReach(f.spec), w = f.spec.width / 2, z0 = furnishingBottom(f.spec), z1 = furnishingTop(f.spec);
    const gp_Pnt middle = f.at(0, -reach / 2, 0);
    if (const Rooms::One* room = rooms.at(middle)) {
      f.room = room->info.id;
      f.roomName = room->info.name;
      const auto it = levels.find(room->info.level);
      f.level = it == levels.end() ? std::string() : it->second;
      auto& r = read.try_emplace(room->info.id, std::nullopt).first->second;
      if (!r) r = interior::roomOf(document, room->info);
      if (r) {
        if (f.level.empty()) f.level = r->level;
        double off = 1e300;
        const gp_Vec front(f.front());
        for (const Side& s : sidesOf(r->outline)) {
          if (gp_Vec(s.in).Dot(front) < 0.99) continue;
          const gp_Vec along = gp_Vec(s.a, s.b) / s.length, to(s.a, gp_Pnt(f.at(0, 0, 0).X(), f.at(0, 0, 0).Y(), s.a.Z()));
          if (to.Dot(along) < -1.0 || to.Dot(along) > s.length + 1.0) continue;
          if (std::abs(to.Dot(gp_Vec(s.in))) < std::abs(off)) off = to.Dot(gp_Vec(s.in));
        }
        if (furnishingGuard(f.spec.kind) || f.spec.kind == kEntrancePlatform) off = 0;  // stands by itself
        if (off < 1e299 && off > 5.0) f.problems.push_back("壁から " + mm(off) + " mm 離れています");
        else if (off < -5.0) f.problems.push_back("壁の中に " + mm(-off) + " mm 入っています");
        // Its ends, a little inside them.
        for (const double x : {-w + 5.0, w - 5.0}) {
          const gp_Pnt p = f.at(x, -std::max(6.0, reach - 5.0), 0);
          if (!inside(r->outline, p.X(), p.Y())) {
            f.problems.push_back("室からはみ出しています");
            break;
          }
        }
        const double top = f.place.TranslationPart().Z() + z1;
        if (r->ceiling && !r->sloped && top > *r->ceiling + 1.0) f.problems.push_back("天井より " + mm(top - *r->ceiling) + " mm 高いです");
      }
    } else {
      f.problems.push_back("閉じた室の中にありません");
    }
    if (f.spec.kind == kEntrancePlatform) {  // lane partdetail2: its back at the 上がり框
      const gp_Pnt back = f.at(0, 0, 0);
      const auto step = stepFaceNear(document, back);
      if (!step || step->away > 5.0) f.problems.push_back(step && step->away < 3000.0 ? "上がり框から " + mm(step->away) + " mm 離れています" : "近くに上がり框がありません");
      else if (f.spec.mount + f.spec.height > step->drop - 1.0) f.problems.push_back("上がり框より低くありません");
      else if (std::abs(back.Z() - step->a.Z()) > 1.0) f.problems.push_back("土間の上端と高さが合っていません");
    }
    if (f.spec.kind == "niche") {  // lane fitout1: behind it there must be wall still
      const gp_Pnt back = f.at(0, f.spec.depth + 1.0, (z0 + z1) / 2);
      if (std::none_of(document.objects().begin(), document.objects().end(), [&](const Object& o) { return attr(o, "kind") == "wall" && !o.shape.IsNull() && !document.worldBounds(o).IsOut(back); }))
        f.problems.push_back("ニッチが壁より深いです");
    }
    for (const OpeningRow& o : schedule.rows) {
      const gp_Pnt c = gp_Pnt(o.center.X(), o.center.Y(), o.bottom).Transformed(f.place.Inverted());
      if (f.spec.kind == "curtain_rail" || (f.spec.kind == "laundry_bar" && (o.kind == "window" || o.sill > 300.0))) {  // lane fitout1: before a window is their place
        if (f.spec.kind == "curtain_rail" && std::abs(gp_Vec(o.normal).Dot(gp_Vec(f.front()))) > 0.7 && std::abs(c.Y()) < 300.0 &&
            std::abs(c.X()) < w + o.width / 2 - 5.0 && c.Z() < f.spec.mount && c.Z() + o.height > f.spec.mount + 5.0)
          f.problems.push_back(std::string("レールの芯が") + (o.kind == "window" ? "窓" : "開口") + (o.mark.empty() ? std::string() : " " + o.mark) + " の上端より " + mm(c.Z() + o.height - f.spec.mount) + " mm 低いです");
        continue;
      }
      if (std::abs(gp_Vec(o.normal).Dot(gp_Vec(f.front()))) < 0.7 || c.Y() < -300.0 || c.Y() > 300.0) continue;
      if (std::abs(c.X()) > w + o.width / 2 - 5.0 || c.Z() > z1 - 5.0 || c.Z() + o.height < z0 + 5.0) continue;
      f.problems.push_back((o.kind == "window" ? "窓" : "戸") + (o.mark.empty() ? std::string() : " " + o.mark) + " の前にかかります");
    }
  }
  // One in another.
  const auto boxOf = [](const FurnishingInfo& f) {
    Bnd_Box b;
    for (const gp_Pnt& p : f.outline()) b.Add(p.Translated(gp_Vec(0, 0, furnishingBottom(f.spec)))), b.Add(p.Translated(gp_Vec(0, 0, furnishingTop(f.spec))));
    return b;
  };
  for (std::size_t i = 0; i < out.size(); ++i)
    for (std::size_t k = i + 1; k < out.size(); ++k) {
      double a[6], b[6];
      boxOf(out[i]).Get(a[0], a[1], a[2], a[3], a[4], a[5]);
      boxOf(out[k]).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
      bool over = true;
      for (int d = 0; d < 3; ++d) over = over && a[d] < b[d + 3] - 5.0 && b[d] < a[d + 3] - 5.0;
      if (!over || out[i].spec.kind == "closet" || out[k].spec.kind == "closet") continue;  // (a 押入 is open between its boards)
      out[i].problems.push_back(out[k].spec.mark + " と重なっています");
      out[k].problems.push_back(out[i].spec.mark + " と重なっています");
    }
  return out;
}
}  // namespace

std::vector<FurnishingInfo> furnishingsIn(const Document& document, bool all) {
  if (std::none_of(document.objects().begin(), document.objects().end(), [](const Object& o) { return isFurnishing(o); })) return {};
  std::vector<FurnishingInfo> out = document.kept<std::vector<FurnishingInfo>>("furnishings", [&] { return readAll(document); });
  if (!all) out.erase(std::remove_if(out.begin(), out.end(), [&](const FurnishingInfo& f) { return !document.isVisible(f.id); }), out.end());
  return out;
}
std::optional<FurnishingInfo> furnishingOf(const Document& document, const ObjectId& id) {
  for (FurnishingInfo& f : furnishingsIn(document, true))
    if (f.id == id) return std::move(f);
  return std::nullopt;
}

namespace {
// Lane fitout1: a 手すり・柵 goes along the edge of the floor's hole (吹抜け, the stair's) nearest the click, its back at the edge,
// on the floor's side, as long as the edge is within the room (that is what is open there); no hole near: where it was clicked.
FurnishingFit guardFit(const Document& document, FurnishingFit out, const std::vector<gp_Pnt>& outline, double floor, const gp_Pnt& pick, bool keepWidth) {
  const bool stair = out.spec.kind == "stair_guard";
  double least = 1500.0;
  std::optional<std::pair<double, double>> run;
  gp_Pnt from;
  gp_Vec along;
  gp_Dir front{0, -1, 0};
  bool upper = false;
  for (const FloorLevel& l : document.settings().levels) upper = upper || (floorLevelStorey(l.name) == 2 && std::abs(l.elevation - floor) < 700.0);
  // The walls standing on this floor: none where one of them is the edge already.
  std::vector<std::array<double, 4>> walls;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "wall" || o.shape.IsNull()) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || box.CornerMin().Z() > floor + 300.0 || box.CornerMax().Z() < floor + 900.0) continue;
    const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
    if (std::min(hi.X() - lo.X(), hi.Y() - lo.Y()) < 400.0) walls.push_back({lo.X(), lo.Y(), hi.X(), hi.Y()});  // not a slanted one's box
  }
  for (const FloorHole& hole : upper ? ceilingFloorHoles(document) : std::vector<FloorHole>()) {
    if (hole.stair != stair) continue;
    const auto& h = hole.at;
    const gp_Pnt a(h[0], h[1], floor), b(h[2], h[1], floor), c(h[2], h[3], floor), d(h[0], h[3], floor);
    for (const auto& [p, q, way] : {std::tuple{a, b, gp_Dir(0, -1, 0)}, std::tuple{b, c, gp_Dir(1, 0, 0)}, std::tuple{c, d, gp_Dir(0, 1, 0)}, std::tuple{d, a, gp_Dir(-1, 0, 0)}}) {
      const double length = p.Distance(q);
      if (length < 100.0) continue;
      const gp_Vec u = gp_Vec(p, q) / length;
      // The stretches whose floor side is in the room, 30 mm off the edge.
      std::vector<double> stops{0.0, length};
      const gp_Pnt o = p.Translated(gp_Vec(way) * 30.0);
      for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
        const gp_Vec e(outline[j], outline[i]), to(o, outline[j]);
        const double cross = u.X() * e.Y() - u.Y() * e.X();
        if (std::abs(cross) < 1e-9) continue;
        const double t = (to.X() * e.Y() - to.Y() * e.X()) / cross, s = (to.X() * u.Y() - to.Y() * u.X()) / cross;
        if (t > 0 && t < length && s >= 0 && s <= 1) stops.push_back(t);
      }
      const auto walled = [&](const gp_Pnt& at) {
        return std::any_of(walls.begin(), walls.end(), [&](const auto& w) { return at.X() > w[0] - 1.0 && at.X() < w[2] + 1.0 && at.Y() > w[1] - 1.0 && at.Y() < w[3] + 1.0; });
      };
      for (const auto& w : walls) {
        const double s0 = gp_Vec(p, gp_Pnt(w[0], w[1], floor)).Dot(u), s1 = gp_Vec(p, gp_Pnt(w[2], w[3], floor)).Dot(u);
        for (const double s : {s0, s1})
          if (s > 0 && s < length) stops.push_back(s);
      }
      std::sort(stops.begin(), stops.end());
      // Stops of what is not across the edge itself part nothing.
      const auto open = [&](double s0, double s1) {
        const double s = (s0 + s1) / 2;
        const gp_Pnt on = p.Translated(u * s), beside = o.Translated(u * s);
        return inside(outline, beside.X(), beside.Y()) && !walled(on);
      };
      std::vector<double> joined{stops.front()};
      for (std::size_t k = 1; k < stops.size(); ++k)
        if (k + 1 == stops.size() || open(stops[k - 1], stops[k]) != open(stops[k], stops[k + 1])) joined.push_back(stops[k]);
      stops = std::move(joined);
      for (std::size_t k = 1; k < stops.size(); ++k) {
        if (stops[k] - stops[k - 1] < 100.0 || walled(p.Translated(u * ((stops[k] + stops[k - 1]) / 2)))) continue;
        const gp_Pnt m = o.Translated(u * ((stops[k] + stops[k - 1]) / 2));
        if (!inside(outline, m.X(), m.Y())) continue;
        const double t = std::clamp(gp_Vec(p, pick).Dot(u), stops[k - 1], stops[k]);
        const gp_Pnt foot = p.Translated(u * t);
        const double away = std::hypot(foot.X() - pick.X(), foot.Y() - pick.Y());
        if (away >= least) continue;
        least = away, run = std::pair{stops[k - 1], stops[k]}, from = p, along = u, front = way;
      }
    }
  }
  if (!run) {
    out.place = furnishingPlace(gp_Pnt(pick.X(), pick.Y(), floor), gp_Dir(0, -1, 0));
    out.said = out.room + " の床に、その場で置きます（近くに" + (stair ? "階段" : "吹抜け") + "の床の開口が見つかりません。回転ツールで向きを直せます）";
    return out;
  }
  const double length = run->second - run->first, want = gp_Vec(from, gp_Pnt(pick.X(), pick.Y(), floor)).Dot(along);
  if (!keepWidth) out.spec.width = std::floor(std::min(length, 12000.0));
  const double half = std::min(out.spec.width, length) / 2, t = std::clamp(want, run->first + half, run->second - half);
  const gp_Pnt at = from.Translated(along * t);
  out.place = furnishingPlace(at, front);
  // Its own X runs with or against the edge.
  const bool same = gp_Vec(1, 0, 0).Transformed(out.place).Dot(along) > 0;
  out.wallLeft = same ? run->first - t : t - run->second, out.wallRight = same ? run->second - t : t - run->first;
  out.said = out.room + " の" + (stair ? "階段の開口" : "吹抜け") + "の縁に沿って置きます（縁の長さ " + mm(length) + "）";
  return out;
}
}  // namespace

FurnishingFit fitFurnishing(const Document& document, const FurnishingSpec& spec, const gp_Pnt& pick, bool keepWidth, bool usualDepth) {
  FurnishingFit out;
  out.spec = spec;
  out.place = furnishingPlace(pick, gp_Dir(0, -1, 0));
  const FurnishingKind* kind = furnishingKind(spec.kind);
  if (spec.kind == kEntrancePlatform) return fitPlatform(document, spec, pick, keepWidth);  // lane partdetail2
  const Rooms rooms(document);
  const Rooms::One* room = rooms.at(pick);
  const auto r = room ? interior::roomOf(document, room->info) : std::nullopt;
  if (!kind || !r || r->outline.size() < 3) {
    out.said = "閉じた室の外なので、その場に南向き（図の下向き）で置きます。室の中へ動かすと壁に付きます";
    return out;
  }
  out.inRoom = true;
  out.room = room->info.name;
  if (furnishingGuard(spec.kind)) return guardFit(document, std::move(out), r->outline, r->floor, pick, keepWidth);  // lane fitout1
  const std::vector<Side> sides = sidesOf(r->outline);
  std::vector<OpeningRow> openings;
  if (kind->fill && !keepWidth) openings = openingSchedule(document).rows;
  const Side* best = nullptr;
  double least = 1e300, along = 0;
  for (const Side& s : sides) {
    const gp_Vec u = gp_Vec(s.a, s.b) / s.length;
    const double t = std::clamp(gp_Vec(s.a, gp_Pnt(pick.X(), pick.Y(), s.a.Z())).Dot(u), 0.0, s.length);
    const gp_Pnt foot = s.a.Translated(u * t);
    double away = std::hypot(foot.X() - pick.X(), foot.Y() - pick.Y());
    if (kind->fill && !keepWidth && doorOn(s, openings, r->floor)) away += 1e5;
    // A 押入 (no deeper than 1,200 from its door): the wall behind, wherever it was clicked, not an end nearer the click.
    if (kind->fill && !keepWidth && std::any_of(sides.begin(), sides.end(), [&](const Side& d) {
          const double deep = gp_Vec(s.a, gp_Pnt(d.a.X(), d.a.Y(), s.a.Z())).Dot(gp_Vec(s.in));
          return gp_Vec(d.in).Dot(gp_Vec(s.in)) < -0.99 && deep > 0 && deep <= 1200.0 && doorOn(d, openings, r->floor);
        }))
      away -= 1e4;
    if (away < least) least = away, best = &s, along = t;
  }
  if (!best) return out;
  const gp_Vec u = gp_Vec(best->a, best->b) / best->length;
  bool cut = false, shallow = false;
  if (!keepWidth && (kind->fill ? best->length <= 4000.0 : best->length < out.spec.width) && best->length >= 100.0) {
    cut = !kind->fill;
    out.spec.width = std::floor(best->length);
  }
  // How deep the room is there: no deeper than that.
  double deep = 1e300;
  const gp_Pnt from = best->a.Translated(u * (best->length / 2) + gp_Vec(best->in));
  for (const Side& s : sides) {
    const double facing = gp_Vec(s.in).Dot(gp_Vec(best->in));
    if (facing > -0.7) continue;
    const gp_Vec v = gp_Vec(s.a, s.b) / s.length;
    const double d = -gp_Vec(s.a, from).Dot(gp_Vec(s.in)) / facing;
    const double t = gp_Vec(s.a, from.Translated(gp_Vec(best->in) * d)).Dot(v);
    if (d > 0 && t > -1.0 && t < s.length + 1.0) deep = std::min(deep, d + 1.0);
  }
  // (Lane codereview3: `usualDepth`: nobody gave the depth, though another size was typed: 「幅 1,650」 before the click.)
  if ((out.spec.guide || usualDepth) && !bar(spec.kind) && deep < 1e299 && deep >= 100.0 && deep < furnishingReach(out.spec)) {
    out.spec.depth = std::min(out.spec.depth, std::floor(deep));
    if (out.spec.upperDepth > 0) out.spec.upperDepth = std::min(out.spec.upperDepth, std::floor(deep));
    shallow = true;
  }
  const double half = out.spec.width / 2;
  const double t = best->length >= out.spec.width ? std::clamp(along, half, best->length - half) : best->length / 2;
  gp_Pnt at = best->a.Translated(u * t);
  at.SetZ(r->floor);
  out.place = furnishingPlace(at, best->in);
  out.wallLeft = -t, out.wallRight = best->length - t;
  out.said = room->info.name + " の壁に背を付けて置きます";
  if (kind->fill && !keepWidth && best->length <= 4000.0) out.said = room->info.name + " の壁から壁まで（幅 " + mm(out.spec.width) + "）で置きます";
  if (cut) out.said += "（壁の長さに合わせて幅 " + mm(out.spec.width) + "）";
  if (shallow) out.said += "（室の奥行に合わせて浅くしました）";
  return out;
}

namespace {
Result<Object> madeFrom(Object o, const FurnishingSpec& given) {
  using R = Result<Object>;
  auto spec = checkedFurnishing(given);
  if (!spec) return R::failure(spec.error());
  const TopoDS_Shape shape = furnishingShape(*spec);
  if (shape.IsNull()) return R::failure("この寸法では形が作れません");
  o.recipe = Recipe();
  o.recipe.base = ImportedShape{shape, kFurnishing};
  o.attributes["kind"] = kFurnishing;
  o.attributes[kFurnishing] = specJson(*spec).dump();
  return o;
}
}  // namespace

Status turnFurnishingOver(Object& object) {
  const auto it = object.attributes.find(kFurnishing);
  auto spec = it == object.attributes.end() ? std::nullopt : specFrom(it->second);
  if (!spec || spec->drawers <= 0 || spec->doors <= 0) return Status::success();  // (without doors they are the whole front)
  spec->drawersLeft = !spec->drawersLeft;
  auto made = madeFrom(object, *spec);
  if (!made) return Status::failure(made.error());
  object = *made;
  return Status::success();
}

Result<ObjectId> placeFurnishing(Modeler& modeler, const FurnishingInput& input, std::string* said) {
  using R = Result<ObjectId>;
  const FurnishingKind* kind = furnishingKind(input.kind);
  if (!kind) return R::failure("造作の種類がありません：" + input.kind + "（furnishing_catalog で種類を見ます）");
  if (!input.position) return R::failure("置く所（position）が要ります");
  FurnishingSpec spec = kind->usual;
  if (const Status s = given(spec, input); !s) return R::failure(s.message());
  if (auto checked = checkedFurnishing(spec); !checked) return R::failure(checked.error());  // before it is fitted: its own reason
  gp_Trsf place;
  if (input.front) {
    if (std::hypot(input.front->X(), input.front->Y()) < 1e-6) return R::failure("向き（front）は水平の向きです");
    place = furnishingPlace(*input.position, *input.front);
  } else {
    const FurnishingFit fit = fitFurnishing(modeler.document(), spec, *input.position, input.width.has_value(), !input.depth && !input.upperDepth);
    spec = fit.spec;
    place = fit.place;
    if (said) *said = fit.said;
  }
  if (spec.mark.empty()) {  // the same thing again has the same mark
    if (const auto checked = checkedFurnishing(spec); checked)
      for (const FurnishingInfo& f : furnishingsIn(modeler.document(), true))
        if (sameKey(f.spec) == sameKey(*checked)) spec.mark = f.spec.mark;
    if (spec.mark.empty()) spec.mark = freeMark(modeler.document());
  }
  Object o;
  o.name = modeler.freshName(!spec.name.empty() ? spec.name : kind->label);
  o.transform = place;
  auto made = madeFrom(std::move(o), spec);
  if (!made) return R::failure(made.error());
  return modeler.addMadeObject(*made, "Furnishing");
}

Status changeFurnishing(Modeler& modeler, const ObjectId& id, const FurnishingInput& input, std::string* said) {
  const Document& document = modeler.document();
  const Object* object = document.find(id);
  const auto now = object ? furnishingOf(document, id) : std::nullopt;
  if (!now) return Status::failure("造作ではありません：" + id);
  if (object->locked) return Status::failure("「" + object->name + "」はロックされています");
  FurnishingSpec spec = now->spec;
  if (const Status s = given(spec, input); !s) return s;
  auto checked = checkedFurnishing(spec);
  if (!checked) return Status::failure(checked.error());
  spec = *checked;
  gp_Trsf place = now->place;
  if (input.keep != 0 && std::abs(spec.width - now->spec.width) > 1e-9) {
    gp_Trsf shift;
    shift.SetTranslation(gp_Vec((spec.width - now->spec.width) / 2 * (input.keep < 0 ? 1 : -1), 0, 0));
    place = place * shift;
  }
  if (input.position || input.front) {
    if (input.front && std::hypot(input.front->X(), input.front->Y()) < 1e-6) return Status::failure("向き（front）は水平の向きです");
    place = furnishingPlace(input.position ? *input.position : gp_Pnt(place.TranslationPart()), input.front ? *input.front : now->front());
  }
  if (input.refit) {
    // By a point in front of its back: the wall it is at now stays the nearest.
    gp_Pnt pick = input.position ? *input.position : gp_Pnt(0, -std::min(100.0, furnishingReach(spec) / 2), 0).Transformed(place);
    const FurnishingFit fit = fitFurnishing(document, spec, pick, true);
    if (said) *said = fit.said;
    if (!fit.inRoom && !input.position) return Status::failure("閉じた室の中にないので、付ける壁が見つかりません");
    spec = fit.spec;
    place = fit.place;
    if (!fit.inRoom) place = furnishingPlace(pick, now->front());
  }
  // It alone is changed: it no longer shares its mark with its copies.
  if (!input.mark && sameKey(spec) != sameKey(now->spec))
    for (const FurnishingInfo& f : furnishingsIn(document, true))
      if (f.id != id && f.spec.mark == spec.mark) {
        // Lane codereview2: the mark of the one it is now the same as, as when it is placed (「同じ物は同じ符号」).
        std::string same;
        for (const FurnishingInfo& other : furnishingsIn(document, true))
          if (other.id != id && sameKey(other.spec) == sameKey(spec)) same = other.spec.mark;
        spec.mark = same.empty() ? freeMark(document) : same;
        break;
      }
  Object after = *object;
  if (input.name) after.name = modeler.freshName(!spec.name.empty() ? spec.name : furnishingKind(spec.kind)->label);
  const Object* parent = object->parent.empty() ? nullptr : document.find(object->parent);
  after.transform = parent ? document.worldTransform(*parent).Inverted() * place : place;
  const auto changed = madeFrom(std::move(after), spec);
  if (!changed) return Status::failure(changed.error());
  Object made = *changed;
  if (const Status s = rebuild(made, document.regenContext()); !s) return s;
  // Lane codereview3: put to the wall it is at already: nothing to undo.
  bool moved = made.name != object->name || specJson(spec) != specJson(now->spec);
  for (int row = 1; row <= 3; ++row)
    for (int column = 1; column <= 4; ++column) moved = moved || std::abs(made.transform.Value(row, column) - object->transform.Value(row, column)) > 1e-6;
  if (!moved) return Status::success();
  modeler.history().execute(Command{"Change Furnishing", {ObjectDelta{id, *object, made, document.indexOf(id)}}, {}, {}, {}});
  return Status::success();
}

std::vector<std::string> roomsWithoutFurnishings(const Document& document) {
  std::set<ObjectId> with;
  for (const FurnishingInfo& f : furnishingsIn(document)) with.insert(f.room);
  std::vector<std::string> out;
  for (const RoomInfo& r : Modeler::roomsIn(document)) {
    if (!r.closed || with.count(r.id) || !document.isVisible(r.id)) continue;
    for (const char* word : {"押入", "クローゼット", "WIC", "CL", "納戸", "物入", "収納", "パントリー", "玄関", "シューズ", "SIC"})
      if (r.name.find(word) != std::string::npos && r.name.find("玄関ホール") == std::string::npos && r.name.find("小屋裏") == std::string::npos) {
        if (std::find(out.begin(), out.end(), r.name) == out.end()) out.push_back(r.name);
        break;
      }
  }
  return out;
}

// ---- JSON

namespace {
json infoJson(const Document& document, const FurnishingInfo& f) {
  json j = specJson(f.spec);
  j["id"] = f.id;
  j["label"] = f.label;
  j["kind_label"] = furnishingKind(f.spec.kind)->label;
  const gp_Pnt at = f.at(0, 0, 0);
  const auto figure = [](double v) { return std::round(v * 1000.0) / 1000.0 + 0.0; };
  j["position"] = {figure(at.X()), figure(at.Y()), figure(at.Z())};
  j["front"] = {figure(f.front().X()), figure(f.front().Y())};
  json outline = json::array();
  for (const gp_Pnt& p : f.outline()) outline.push_back({figure(p.X()), figure(p.Y())});
  j["outline"] = std::move(outline);
  j["bottom"] = furnishingBottom(f.spec), j["top"] = furnishingTop(f.spec), j["reach"] = furnishingReach(f.spec);
  j["room"] = f.room, j["room_name"] = f.roomName, j["level"] = f.level;
  j["needs_backing"] = f.needsBacking();
  j["visible"] = document.isVisible(f.id);
  j["problems"] = f.problems;
  json missing = json::array();
  for (const auto& [key, value] : {std::pair<const char*, const std::string*>{"material", &f.spec.material}, {"finish", &f.spec.finish}, {"hardware", &f.spec.hardware}})
    if (value->empty()) missing.push_back(key);
  if (f.needsBacking() && f.spec.backing.empty()) missing.push_back("backing");
  if (f.needsBacking() && !f.spec.backingGiven()) missing.push_back("backing_range");  // lane fitout1
  if ((f.spec.kind == "shelf" || (cabinet(f.spec.kind) && f.spec.tiers > 0)) && f.spec.shelfType.empty()) missing.push_back("shelf_type");
  j["missing"] = std::move(missing);
  return j;
}
}  // namespace

std::string furnishingCatalogJson() {
  json kinds = json::array();
  for (const FurnishingKind& k : furnishingKinds()) {
    json usual = specJson(k.usual);
    usual.erase("kind"), usual.erase("guide");
    kinds.push_back({{"kind", k.key}, {"label", k.label}, {"usual", std::move(usual)}, {"wall_to_wall", k.fill}, {"needs_backing", k.backing}, {"mount_is", k.mountWord}});
  }
  return json{{"kinds", std::move(kinds)}, {"note", "既定の大きさは図を描くための目安で、法令や製品の値ではありません"}}.dump();
}
std::string furnishingsJson(const Document& document) {
  json all = json::array();
  for (const FurnishingInfo& f : furnishingsIn(document, true)) all.push_back(infoJson(document, f));
  return json{{"furnishings", std::move(all)}, {"rooms_without", roomsWithoutFurnishings(document)}}.dump();
}
std::string furnishingJson(const Document& document, const ObjectId& id) {
  const auto f = furnishingOf(document, id);
  return f ? infoJson(document, *f).dump() : std::string("{}");
}

Result<FurnishingInput> furnishingInputFromJson(const std::string& text) {
  using R = Result<FurnishingInput>;
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return R::failure("造作の入力が読めません");
  FurnishingInput in;
  const std::map<std::string, std::optional<double>*> numbers = {{"width", &in.width}, {"depth", &in.depth}, {"height", &in.height}, {"mount", &in.mount},
                                                                 {"board", &in.board}, {"middle", &in.middle}, {"upper_depth", &in.upperDepth}};
  const std::map<std::string, std::optional<int>*> counts = {{"tiers", &in.tiers}, {"doors", &in.doors}, {"drawers", &in.drawers}, {"bars", &in.bars}};
  const std::map<std::string, std::optional<double>*> clearable = {{"backing_width", &in.backingWidth}, {"backing_bottom", &in.backingBottom}, {"backing_top", &in.backingTop}};
  const std::map<std::string, std::optional<std::string>*> words = {{"mark", &in.mark}, {"name", &in.name}, {"material", &in.material}, {"finish", &in.finish},
                                                                    {"hardware", &in.hardware}, {"backing", &in.backing}, {"note", &in.note}, {"shelf_type", &in.shelfType}};
  const auto figures = [](const json& v, std::size_t least, std::size_t most) {
    if (!v.is_array() || v.size() < least || v.size() > most) return false;
    return std::all_of(v.begin(), v.end(), [](const json& n) { return n.is_number(); });
  };
  for (const auto& [key, v] : j.items()) {
    if (key == "id") continue;
    if (const auto n = numbers.find(key); n != numbers.end()) {
      if (!v.is_number()) return R::failure("'" + key + "' は数（mm）です");
      *n->second = v.get<double>();
    } else if (const auto c = counts.find(key); c != counts.end()) {
      if (!v.is_number_integer()) return R::failure("'" + key + "' は整数です");
      *c->second = v.get<int>();
    } else if (const auto w = words.find(key); w != words.end()) {
      if (!v.is_string()) return R::failure("'" + key + "' は言葉です");
      *w->second = v.get<std::string>();
    } else if (const auto b = clearable.find(key); b != clearable.end()) {
      if (!v.is_number() && !v.is_null()) return R::failure("'" + key + "' は数（mm）か null（未入力に戻す）です");
      *b->second = v.is_null() ? -1.0 : v.get<double>();
    } else if (key == "drawer_side" && v.is_string() && (v == "left" || v == "right")) {
      in.drawersLeft = v == "left";
    } else if (key == "kind" && v.is_string()) {
      in.kind = v.get<std::string>();
    } else if (key == "needs_backing" && v.is_boolean()) {
      in.needsBacking = v.get<bool>();
    } else if (key == "refit" && v.is_boolean()) {
      in.refit = v.get<bool>();
    } else if (key == "keep" && v.is_string() && (v == "left" || v == "right" || v == "middle")) {
      in.keep = v == "left" ? -1 : v == "right" ? 1 : 0;
    } else if (key == "position" && figures(v, 2, 3)) {
      in.position = gp_Pnt(v[0].get<double>(), v[1].get<double>(), v.size() > 2 ? v[2].get<double>() : 0.0);
    } else if (key == "front" && figures(v, 2, 3) && std::hypot(v[0].get<double>(), v[1].get<double>()) > 1e-6) {
      in.front = gp_Dir(v[0].get<double>(), v[1].get<double>(), 0);
    } else {
      return R::failure("造作の入力にない項目か、値の形が違います：'" + key + "'");
    }
  }
  return in;
}
}  // namespace sbr::doc
