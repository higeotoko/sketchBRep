#include "sbr/doc/Counted.h"  // lane lowerfix2
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/ConstructionAssist.h"

#include <algorithm>
#include <array>
#include <optional>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <limits>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include <BRepMesh_IncrementalMesh.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <Poly_Triangulation.hxx>
#include <TopExp.hxx>
#include <TopLoc_Location.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionRoofFit.h"  // lane wallsafe1
#include "sbr/display/DisplayMesh.h"
#include "sbr/doc/Schedules.h"  // lane bugfix5: levelNameOfFloor
#include "AreaEvidence.h"  // lane guidefix1
#include "CheckMemo.h"  // lane calcspeed1
#include "SideBySide.h"
#include <mutex>
#include <unordered_map>

namespace sbr::construction {
namespace {
using json = nlohmann::json;
constexpr const char* kVersion = "structure-assist-1";
constexpr double kTol = 2.0;  // mm: contact between members' boxes

void require(bool ok, const std::string& message) {
  if (!ok) throw std::runtime_error("structure_assist: " + message);
}
std::string attribute(const doc::Document& d, const doc::Object& o, const std::string& key) {
  const auto own = o.attributes.find(key);
  if (own != o.attributes.end()) return own->second;
  const auto* instance = std::get_if<doc::ComponentInstance>(&o.recipe.base);
  const auto* definition = instance ? d.findDefinition(instance->definitionId) : nullptr;
  if (definition && definition->objects.size() == 1) {
    const auto inherited = definition->objects[0].attributes.find(key);
    if (inherited != definition->objects[0].attributes.end()) return inherited->second;
  }
  return {};
}
struct Box {
  double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
};
Box boxOf(const Bnd_Box& b) {
  Box r;
  b.Get(r.x0, r.y0, r.z0, r.x1, r.y1, r.z1);
  const double g = b.GetGap();
  r.x0 += g; r.y0 += g; r.z0 += g; r.x1 -= g; r.y1 -= g; r.z1 -= g;
  return r;
}
double round1(double v) { return std::round(v * 10) / 10; }
double round2(double v) { return std::round(v * 100) / 100; }
double up2(double v) { return std::ceil(v * 100 - 1e-6) / 100; }  // lane handcheck2: a 見付面積, the safe side

// A coverage raster on a plane (u, v): cells are filled where any triangle covers the cell centre.
struct Raster {
  double u0, v0, cell;
  int nu, nv;
  std::vector<std::uint8_t> bits;
  Raster(double uMin, double uMax, double vMin, double vMax, double c) : u0(uMin), v0(vMin), cell(c) {
    nu = std::max(1, static_cast<int>(std::ceil((uMax - uMin) / c)));
    nv = std::max(1, static_cast<int>(std::ceil((vMax - vMin) / c)));
    require(static_cast<double>(nu) * nv <= 4.0e7, "the raster is too large; use a larger cell_mm");
    bits.assign(static_cast<std::size_t>(nu) * nv, 0);
  }
  void triangle(double au, double av, double bu, double bv, double cu, double cv) {
    const double area = (bu - au) * (cv - av) - (bv - av) * (cu - au);
    if (std::abs(area) < 1e-9) return;
    const int i0 = std::max(0, static_cast<int>(std::floor((std::min({au, bu, cu}) - u0) / cell)));
    const int i1 = std::min(nu - 1, static_cast<int>(std::floor((std::max({au, bu, cu}) - u0) / cell)));
    const int j0 = std::max(0, static_cast<int>(std::floor((std::min({av, bv, cv}) - v0) / cell)));
    const int j1 = std::min(nv - 1, static_cast<int>(std::floor((std::max({av, bv, cv}) - v0) / cell)));
    const double s = area > 0 ? 1 : -1;
    // base490 (例題H): a cell whose centre is on an edge (to 0.0001 mm) is filled, always: with 1e-9 of the edge's product it
    // was in or out by the arithmetic's noise.
    constexpr double kOnEdge = 1e-4;
    const double t0 = -kOnEdge * std::hypot(bu - au, bv - av), t1 = -kOnEdge * std::hypot(cu - bu, cv - bv),
                 t2 = -kOnEdge * std::hypot(au - cu, av - cv);
    for (int j = j0; j <= j1; ++j) {
      const double pv = v0 + (j + .5) * cell;
      for (int i = i0; i <= i1; ++i) {
        const double pu = u0 + (i + .5) * cell;
        const double e0 = s * ((bu - au) * (pv - av) - (bv - av) * (pu - au));
        const double e1 = s * ((cu - bu) * (pv - bv) - (cv - bv) * (pu - bu));
        const double e2 = s * ((au - cu) * (pv - cv) - (av - cv) * (pu - cu));
        if (e0 >= t0 && e1 >= t1 && e2 >= t2) bits[static_cast<std::size_t>(j) * nu + i] = 1;
      }
    }
  }
  // Filled area (m2) of the cells whose centre is at or above v.
  double areaAbove(double v) const {
    std::size_t n = 0;
    for (int j = 0; j < nv; ++j) {
      if (v0 + (j + .5) * cell < v) continue;
      for (int i = 0; i < nu; ++i) n += bits[static_cast<std::size_t>(j) * nu + i];
    }
    return n * cell * cell / 1e6;
  }
  double area() const { return areaAbove(-1e300); }
  // Extent of the filled cells: [u0, u1, v0, v1] in model units, or nothing.
  std::optional<std::array<double, 4>> extent() const {
    int a = nu, b = -1, c = nv, e = -1;
    for (int j = 0; j < nv; ++j)
      for (int i = 0; i < nu; ++i)
        if (bits[static_cast<std::size_t>(j) * nu + i]) {
          a = std::min(a, i); b = std::max(b, i); c = std::min(c, j); e = std::max(e, j);
        }
    if (b < 0) return std::nullopt;
    return std::array<double, 4>{u0 + a * cell, u0 + (b + 1) * cell, v0 + c * cell, v0 + (e + 1) * cell};
  }
};

using Mesh = WindBody;  // lane wind1: the same triangles for the wind's faces (windBodies)
Mesh meshOf(const TopoDS_Shape& shape, double deflection) {
  Mesh out;
  TopTools_IndexedMapOfShape faces;
  TopExp::MapShapes(shape, TopAbs_FACE, faces);
  if (faces.Extent() == 0) return out;
  const TopoDS_Shape copy = display::makeDisplayCopy(shape);
  BRepMesh_IncrementalMesh mesher(copy, deflection, Standard_False, 0.5, Standard_False);  // (lane calcspeed1: a shape has few faces: its threads took longer to start than its triangles)
  TopTools_IndexedMapOfShape meshed;
  TopExp::MapShapes(copy, TopAbs_FACE, meshed);
  for (int i = 1; i <= meshed.Extent(); ++i) {
    TopLoc_Location location;
    const auto t = BRep_Tool::Triangulation(TopoDS::Face(meshed(i)), location);
    if (t.IsNull()) continue;
    const gp_Trsf trsf = location.Transformation();
    for (int k = 1; k <= t->NbTriangles(); ++k) {
      int a, b, c;
      t->Triangle(k).Get(a, b, c);
      out.triangles.push_back({t->Node(a).Transformed(trsf), t->Node(b).Transformed(trsf), t->Node(c).Transformed(trsf)});
    }
  }
  return out;
}

// Lane calcspeed1: the triangles of many shapes, a few at a time, each kept by its content, its placement and the deflection
// (CheckMemo.h): after an edit only what changed is meshed. Off with the check's memo.
std::vector<Mesh> meshesOf(const std::vector<TopoDS_Shape>& shapes, double deflection) {
  static std::mutex lock;
  static std::unordered_map<std::string, std::shared_ptr<const Mesh>> kept;
  static std::size_t held = 0;                  // triangles
  constexpr std::size_t kMaxTriangles = 400000;  // about 30 MB: past them forgotten and filled again
  const checkmemo::Pass pass;
  std::vector<Mesh> out(shapes.size());
  sideBySide(shapes.size(), [&](std::size_t i) {
    std::string key = checkmemo::shapeKey(shapes[i]);
    if (key.empty()) {
      out[i] = meshOf(shapes[i], deflection);
      return;
    }
    key += checkmemo::bits({deflection});
    std::shared_ptr<const Mesh> mesh;
    {
      const std::lock_guard<std::mutex> guard(lock);
      if (const auto it = kept.find(key); it != kept.end()) mesh = it->second;
    }
    if (!mesh) {
      mesh = std::make_shared<const Mesh>(meshOf(shapes[i], deflection));
      const std::lock_guard<std::mutex> guard(lock);
      if (held > kMaxTriangles) kept.clear(), held = 0;
      if (kept.emplace(std::move(key), mesh).second) held += mesh->triangles.size();
    }
    out[i] = *mesh;
  });
  return out;
}

// Lane perf4: the building's outlines (all that is seen but the grid) on the YZ and the XZ planes, in cells of `cell`: one
// making for the storeys' estimates and the 見付面積算定図's outlines (Document::kept). `box`: nothing seen when empty.
struct Outlines {
  std::optional<Box> box;
  std::optional<Raster> yz, xz;  // none: too large for the cell (of(): said as ever, by the one that needs it)
  std::string yzProblem, xzProblem;
  std::size_t skipped = 0;  // objects without faces
  const Raster& of(bool alongX) const {
    const auto& raster = alongX ? yz : xz;
    if (!raster) throw std::runtime_error(alongX ? yzProblem : xzProblem);
    return *raster;
  }
};
std::shared_ptr<const Outlines> outlinesOf(const doc::Document& d, double cell) {
  char name[64];
  std::snprintf(name, sizeof name, "wind_outlines:%.17g", cell);
  return d.kept<std::shared_ptr<const Outlines>>(name, [&] {
    auto out = std::make_shared<Outlines>();
    const WindBodies bodies = windBodies(d, cell);  // lane wind1: taken out, for WindLoad's faces too
    const std::vector<Mesh>& meshes = bodies.bodies;
    out->skipped = bodies.skipped;
    if (meshes.empty()) return std::shared_ptr<const Outlines>(out);
    const Box w{bodies.lo[0], bodies.lo[1], bodies.lo[2], bodies.hi[0], bodies.hi[1], bodies.hi[2]};
    out->box = w;
    try {
      out->yz.emplace(w.y0 - cell, w.y1 + cell, w.z0 - cell, w.z1 + cell, cell);
    } catch (const std::runtime_error& e) {
      out->yzProblem = e.what();
    }
    try {
      out->xz.emplace(w.x0 - cell, w.x1 + cell, w.z0 - cell, w.z1 + cell, cell);
    } catch (const std::runtime_error& e) {
      out->xzProblem = e.what();
    }
    for (const auto& m : meshes)
      for (const auto& t : m.triangles) {
        if (out->yz) out->yz->triangle(t[0].Y(), t[0].Z(), t[1].Y(), t[1].Z(), t[2].Y(), t[2].Z());
        if (out->xz) out->xz->triangle(t[0].X(), t[0].Z(), t[1].X(), t[1].Z(), t[2].X(), t[2].Z());
      }
    for (auto* raster : {&out->yz, &out->xz})  // lane sheeteyes1
      if (*raster)
        for (const std::size_t at : enclosedCells((*raster)->bits, (*raster)->nu, (*raster)->nv)) (*raster)->bits[at] = 1;
    return std::shared_ptr<const Outlines>(out);
  });
}

struct Member {
  std::string id, name, role;
  Box box;
  bool column = false, horizontal = false, alongX = false;
};
struct Storey {
  std::string id, name;
  double fl = 0;
};
}  // namespace

static Result<std::string> structureAssistMade(const doc::Document& d, const std::string& options) {
  try {
    const json opt = json::parse(options);
    require(opt.is_object(), "options must be an object");
    for (const auto& [key, unused] : opt.items()) {
      (void)unused;
      require(key == "storeys" || key == "cell_mm" || key == "wind_cut_mm" || key == "span_depth_limit" ||
                  key == "limit_basis" || key == "floor_band_mm",
              "unknown option: " + key);
    }
    const double cell = opt.value("cell_mm", 25.0);
    require(cell >= 5 && cell <= 500, "cell_mm must be 5..500");
    const double cut = opt.value("wind_cut_mm", 1350.0);
    require(cut >= 0 && cut <= 10000, "wind_cut_mm must be 0..10000");
    const double band = opt.value("floor_band_mm", 400.0);
    std::optional<double> limit;
    if (opt.contains("span_depth_limit")) {
      require(opt.at("span_depth_limit").is_number() && opt.at("span_depth_limit").get<double>() > 0,
              "span_depth_limit must be a positive number");
      require(opt.contains("limit_basis") && opt.at("limit_basis").is_string() &&
                  !opt.at("limit_basis").get<std::string>().empty(),
              "limit_basis (where the limit comes from) is required with span_depth_limit");
      limit = opt.at("span_depth_limit").get<double>();
    }

    // --- storeys: given, or the levels named "<n>FL" (1FL, 2FL ...)
    std::vector<Storey> storeys;
    json notes = json::array();
    if (opt.contains("storeys")) {
      require(opt.at("storeys").is_array(), "storeys must be [{id, fl}]");
      for (const auto& s : opt.at("storeys")) {
        require(s.is_object() && s.contains("id") && s.at("id").is_string() && s.contains("fl") && s.at("fl").is_number(),
                "each storey needs id and fl (world z of the floor, mm)");
        storeys.push_back({s.at("id"), s.value("name", s.at("id").get<std::string>()), s.at("fl")});
      }
    } else {
      for (int n = 1; n <= 9; ++n) {
        for (const auto& level : d.settings().levels) {
          if (!doc::levelNameOfFloor(level.name, std::to_string(n))) continue;  // lane bugfix5: 「1階」「1F」 too
          storeys.push_back({std::to_string(n) + "F", std::to_string(n) + "階", level.elevation});
          break;
        }
      }
      if (storeys.empty()) notes.push_back("階の床の高さが分かりません（レベル「1FL」「2FL」… がないため）。storeys で指定します");
      else notes.push_back("階の床の高さはレベル「<n>FL」から取りました");
    }
    std::sort(storeys.begin(), storeys.end(), [](const Storey& a, const Storey& b) { return a.fl < b.fl; });
    auto storeyOf = [&](double z) -> int {
      int k = -1;
      for (std::size_t i = 0; i < storeys.size(); ++i)
        if (z >= storeys[i].fl - 700) k = static_cast<int>(i);
      return k;
    };

    // Lane structaudit2: what is hidden is not in the 見付面積, and its value goes into the wall quantity.
    for (const auto& o : d.objects())
      if (!o.isContainer() && !d.isVisible(o.id) && attribute(d, o, "kind") == "roof")
        notes.push_back("隠れている屋根「" + o.name + "」があります。見付面積は見えている物だけで測るので、小さく出ます（見せてから測り直します）");

    // --- collect shapes and members
    std::vector<std::pair<const doc::Object*, Box>> slabs;
    std::vector<Member> members;
    for (const auto& o : d.objects()) {
      if (o.isContainer() || !doc::counted(d, o) || o.layer == "Grid") continue;
      const auto shape = d.worldShape(o);
      if (shape.IsNull()) continue;
      const Bnd_Box bb = construction::lineBounds(d, o);
      if (bb.IsVoid()) continue;
      const Box b = boxOf(bb);
      const auto kind = attribute(d, o, "kind");
      if (kind == "slab") slabs.emplace_back(&o, b);
      if (attribute(d, o, "material_class") == "timber" && attribute(d, o, "display_only") != "true") {
        Member m{o.id, o.name, kind, b};
        const double dx = b.x1 - b.x0, dy = b.y1 - b.y0, dz = b.z1 - b.z0;
        m.column = (kind == "column" || kind == "through_column" || kind == "roof_post") && dz > std::max(dx, dy);
        m.horizontal = !m.column && std::max(dx, dy) > 2 * dz && std::max(dx, dy) > 3 * std::min(dx, dy);
        m.alongX = dx >= dy;
        members.push_back(m);
      }
    }
    const auto outlines = outlinesOf(d, cell);  // lane perf4
    json out = {{"system", "timber"},
                {"version", kVersion},
                {"sequence", d.sequence()},
                {"notice", "モデルの形から読み取った数値です。設計者が確かめてから壁量計算などに入力します。"
                           "荷重・接合・断面・法適合は評価していません。"},
                {"notes", notes},
                {"cell_mm", cell},
                {"storeys", json::array()}};
    for (const auto& s : storeys) out["storeys"].push_back({{"id", s.id}, {"name", s.name}, {"fl", s.fl}});

    // --- wind projected areas: X (force along X) = projection on the YZ plane, Y = on XZ
    json wind = json::array();
    if (outlines->box && !storeys.empty()) {
      const Box& w = *outlines->box;
      const Raster& yz = outlines->of(true);
      const Raster& xz = outlines->of(false);
      for (const auto& s : storeys)
        wind.push_back({{"floor", s.id}, {"cut_z", s.fl + cut}, {"wind_x_m2", up2(yz.areaAbove(s.fl + cut))},
                        {"wind_y_m2", up2(xz.areaAbove(s.fl + cut))}});
      out["building_top_z"] = round1(w.z1);
    }
    out["wind"] = wind;
    out["wind_basis"] = "見える面・立体（架構と基礎の部材は隠していても入れます）を鉛直面に投影した外形の面積（セル" + std::to_string(static_cast<int>(cell)) +
                        "mm）。各階の床面＋" + std::to_string(static_cast<int>(cut)) +
                        "mm以下を除く。X＝X方向の力を受ける面（YZ面への投影）。通り芯は除外。";

    // --- floor slabs per storey (kind = slab, top within the band below the floor level)
    json floors = json::array();
    for (const auto& s : storeys) {
      std::vector<std::pair<const doc::Object*, Box>> here;
      for (const auto& [o, b] : slabs)
        if (b.z1 >= s.fl - band && b.z1 <= s.fl + 40) here.emplace_back(o, b);
      json row = {{"floor", s.id}, {"slabs", json::array()}, {"area_m2", nullptr}, {"plan", nullptr}};
      if (!here.empty()) {
        Box u = here[0].second;
        for (const auto& [o, b] : here) {
          u.x0 = std::min(u.x0, b.x0); u.y0 = std::min(u.y0, b.y0); u.x1 = std::max(u.x1, b.x1); u.y1 = std::max(u.y1, b.y1);
        }
        Raster plan(u.x0 - cell, u.x1 + cell, u.y0 - cell, u.y1 + cell, cell);
        // Lane mcpwalk1: the extent is the slabs' own, not the cells': a plan of 7,280 told as 7,275 left the bearing walls on
        // its last line outside the quarter strip of the 四分割法 (none there: fail).
        double x0 = u.x1, x1 = u.x0, y0 = u.y1, y1 = u.y0;
        for (const auto& [o, b] : here) {
          Raster one(b.x0 - cell, b.x1 + cell, b.y0 - cell, b.y1 + cell, cell);
          for (const auto& t : meshOf(d.worldShape(*o), std::max(1.0, cell / 5)).triangles) {
            plan.triangle(t[0].X(), t[0].Y(), t[1].X(), t[1].Y(), t[2].X(), t[2].Y());
            for (const auto& p : t) {
              x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X());
              y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
            }
            one.triangle(t[0].X(), t[0].Y(), t[1].X(), t[1].Y(), t[2].X(), t[2].Y());
          }
          row["slabs"].push_back({{"id", o->id}, {"name", o->name}, {"top", round1(b.z1)}, {"area_m2", round2(one.area())}});
        }
        row["area_m2"] = round2(plan.area());
        if (plan.extent()) row["plan"] = {{"x", {round1(x0), round1(x1)}}, {"y", {round1(y0), round1(y1)}}};
      }
      floors.push_back(row);
    }
    out["floor_slabs"] = floors;
    out["floor_basis"] = "kind=slab の物（床合板・土間など）のうち、天端が各階の床面の" + std::to_string(static_cast<int>(band)) +
                         "mm下〜40mm上にあるものの平面の和。バルコニー・吹抜けなど床面積に入れない物が含まれていないか確認すること。";

    // --- column alignment (直下率) and posts standing on beams (陸立ち)
    std::vector<std::vector<const Member*>> posts(storeys.size());
    for (const auto& m : members)
      if (m.column && (m.role == "column" || m.role == "through_column")) {
        const int k = storeyOf(m.box.z0);
        if (k >= 0) posts[k].push_back(&m);
        // a through column also counts in the storeys it passes
        for (std::size_t i = k + 1; k >= 0 && i < storeys.size(); ++i)
          if (m.box.z1 > storeys[i].fl + 100) posts[i].push_back(&m);
      }
    auto cx = [](const Box& b) { return (b.x0 + b.x1) / 2; };
    auto cy = [](const Box& b) { return (b.y0 + b.y1) / 2; };
    json alignment = json::array();
    for (std::size_t k = 1; k < storeys.size(); ++k) {
      json floating = json::array();
      std::size_t below = 0;
      for (const auto* p : posts[k]) {
        if (p->box.z0 < storeys[k].fl - 700) { ++below; continue; }  // through column
        bool found = false;
        for (const auto* q : posts[k - 1])
          if (std::abs(cx(q->box) - cx(p->box)) <= 1 && std::abs(cy(q->box) - cy(p->box)) <= 1) found = true;
        if (found) { ++below; continue; }
        json on = json::array();
        for (const auto& m : members)
          if (m.horizontal && std::abs(m.box.z1 - p->box.z0) <= kTol && cx(p->box) >= m.box.x0 - kTol &&
              cx(p->box) <= m.box.x1 + kTol && cy(p->box) >= m.box.y0 - kTol && cy(p->box) <= m.box.y1 + kTol)
            on.push_back({{"id", m.id}, {"name", m.name}, {"role", m.role}});
        floating.push_back({{"id", p->id}, {"name", p->name}, {"xy", {round1(cx(p->box)), round1(cy(p->box))}},
                            {"base_z", round1(p->box.z0)}, {"stands_on", on},
                            {"status", on.empty() ? "no_support_found" : "on_beam"}});
      }
      alignment.push_back({{"floor", storeys[k].id}, {"posts", posts[k].size()}, {"with_post_below", below},
                           {"ratio", posts[k].empty() ? json() : json(round2(static_cast<double>(below) / posts[k].size()))},
                           {"floating", floating}});
    }
    out["column_alignment"] = alignment;
    out["column_alignment_basis"] = "上の階の柱のうち、真下（平面位置の差1mm以内）に下の階の柱がある本数の割合（柱直下率）。"
                                    "直下率は法令の基準ではなく設計の目安。陸立ちの柱は乗っている横架材とともに列挙。";

    // --- beam spans between supports
    const std::set<std::string> spanRoles{"beam", "girder", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "purlin", "ridge"};
    json beams = json::array();
    for (const auto& b : members) {
      if (!b.horizontal || !spanRoles.count(b.role)) continue;
      const double a0 = b.alongX ? b.box.x0 : b.box.y0, a1 = b.alongX ? b.box.x1 : b.box.y1;
      const double c0 = b.alongX ? b.box.y0 : b.box.x0, c1 = b.alongX ? b.box.y1 : b.box.x1;
      const double depth = b.box.z1 - b.box.z0, length = a1 - a0;
      std::vector<double> at;
      json supports = json::array();
      auto along = [&](const Box& m) { return b.alongX ? std::pair{m.x0, m.x1} : std::pair{m.y0, m.y1}; };
      auto across = [&](const Box& m) { return b.alongX ? std::pair{m.y0, m.y1} : std::pair{m.x0, m.x1}; };
      for (const auto& m : members) {
        if (m.id == b.id) continue;
        const auto [m0, m1] = along(m.box);
        const auto [n0, n1] = across(m.box);
        const bool crossesLine = n0 <= c1 + kTol && n1 >= c0 - kTol;
        if (!crossesLine) continue;
        if ((m.column || m.horizontal) && std::abs(m.box.z1 - b.box.z0) <= kTol && m1 >= a0 - kTol && m0 <= a1 + kTol) {
          // under the beam: a post, or a member it rests on
          // a post bears at its centre line; a member below, at the middle of the overlap
          const double s = m.column ? std::clamp((m0 + m1) / 2, a0, a1)
                                    : std::clamp((std::max(m0, a0) + std::min(m1, a1)) / 2, a0, a1);
          at.push_back(s);
          supports.push_back({{"id", m.id}, {"name", m.name}, {"role", m.role}, {"at", round1(s - a0)}, {"kind", "under"}});
          continue;
        }
        // at an end: the beam butts into the side of a member that overlaps it in height
        const bool sideBySide = std::min(m.box.z1, b.box.z1) - std::max(m.box.z0, b.box.z0) > depth / 2;
        if ((m.column || m.horizontal) && sideBySide) {
          if (std::abs(m1 - a0) <= kTol || (m0 <= a0 + kTol && m1 >= a0 - kTol && m0 < a0 - kTol)) {
            at.push_back(a0);
            supports.push_back({{"id", m.id}, {"name", m.name}, {"role", m.role}, {"at", 0.0}, {"kind", "end_side"}});
          } else if (std::abs(m0 - a1) <= kTol || (m0 <= a1 + kTol && m1 >= a1 - kTol && m1 > a1 + kTol)) {
            at.push_back(a1);
            supports.push_back({{"id", m.id}, {"name", m.name}, {"role", m.role}, {"at", round1(length)}, {"kind", "end_side"}});
          }
        }
      }
      std::sort(at.begin(), at.end());
      std::vector<double> stations;
      for (double s : at)
        if (stations.empty() || s - stations.back() > 50) stations.push_back(s);
      double span = 0;
      for (std::size_t i = 1; i < stations.size(); ++i) span = std::max(span, stations[i] - stations[i - 1]);
      json row = {{"id", b.id}, {"name", b.name}, {"role", b.role}, {"axis", b.alongX ? "X" : "Y"},
                  {"length", round1(length)}, {"width", round1(c1 - c0)}, {"depth", round1(depth)},
                  {"supports", supports}, {"max_span", nullptr}, {"span_to_depth", nullptr},
                  {"cantilever_start", nullptr}, {"cantilever_end", nullptr}, {"status", "not_evaluated"}};
      if (stations.empty()) {
        row["status"] = "no_support_found";
      } else {
        if (stations.front() - a0 > 50) row["cantilever_start"] = round1(stations.front() - a0);
        if (a1 - stations.back() > 50) row["cantilever_end"] = round1(a1 - stations.back());
        if (stations.size() >= 2) {
          row["max_span"] = round1(span);
          row["span_to_depth"] = round2(span / depth);
          row["status"] = "measured";
          if (limit) row["status"] = span / depth > *limit + 1e-9 ? "over_limit" : "within_limit";
        } else {
          row["status"] = "single_support";
        }
      }
      beams.push_back(row);
    }
    std::sort(beams.begin(), beams.end(), [](const json& a, const json& b) {
      const double ra = a.at("span_to_depth").is_number() ? a.at("span_to_depth").get<double>() : -1;
      const double rb = b.at("span_to_depth").is_number() ? b.at("span_to_depth").get<double>() : -1;
      return ra > rb;
    });
    out["beams"] = beams;
    out["beam_basis"] = limit ? "支点間の最大距離÷梁せい。判定の上限 " + json(*limit).dump() + "（根拠: " +
                                    opt.at("limit_basis").get<std::string>() + "）。断面照査ではありません。"
                              : "支点間の最大距離÷梁せい（目安の比較用）。上限を指定していないため判定しません。断面照査ではありません。";
    out["beam_supports_basis"] = "支点＝梁の下面に接する柱・横架材、または梁の端が側面に取り付く部材（箱の接触、2mm以内）。"
                                 "接合の仕様・耐力は評価しません。";

    // --- inputs the designer can review and pass to set_wall_calculation
    // Lane guidefix1 (docs/lanes/guide2.md 不具合 5・6): what the other papers and checks take - the 床面積 and its extent
    // of the area table (within the wall lines), the floor slabs' only where the storey has no enclosed walls; and the
    // 見付面積 the 見付面積算定図 sums from its parts, not the rough projection above (they differed by about 1.4 m²).
    json suggested = json::array();
    const doc::AreaTable areas = storeys.empty() ? doc::AreaTable{} : doc::areaTable(d);
    const auto extents = storeys.empty() ? std::map<std::string, std::array<double, 4>>{} : doc::detail::legalFloorExtents(d);
    std::vector<double> cuts;
    for (const auto& s : storeys) cuts.push_back(s.fl + cut);
    const auto windX = outlines->box ? windStoreyAreas(d, true, cuts, cell) : std::vector<double>{};
    const auto windY = outlines->box ? windStoreyAreas(d, false, cuts, cell) : std::vector<double>{};
    for (std::size_t i = 0; i < storeys.size(); ++i) {
      json f = {{"id", storeys[i].id}, {"name", storeys[i].name}};
      const doc::AreaRow* legal = nullptr;
      for (const auto& r : areas.rows)
        if (r.enclosedKnown && r.legalKnown && !r.level.empty() && r.legalFloor > 0 && std::abs(r.elevation - storeys[i].fl) < 1.0) legal = &r;
      const auto extent = legal ? extents.find(legal->level) : extents.end();
      if (legal) f["area_m2"] = round2(legal->legalFloor / 1e6);
      else if (i < floors.size() && !floors[i].at("area_m2").is_null()) f["area_m2"] = floors[i].at("area_m2");
      if (extent != extents.end())
        f["plan"] = {{"x", {extent->second[0], extent->second[1]}}, {"y", {extent->second[2], extent->second[3]}}};
      else if (i < floors.size() && !floors[i].at("plan").is_null()) f["plan"] = floors[i].at("plan");
      if (i < windX.size()) f["wind_x_m2"] = up2(windX[i] / 1e6);
      if (i < windY.size()) f["wind_y_m2"] = up2(windY[i] / 1e6);
      suggested.push_back(f);
    }
    out["suggested_wall_floors"] = suggested;
    out["suggested_basis"] = "床面積・平面の範囲は面積の表と同じ（壁芯。囲まれた壁が無い階は床の板から）。見付面積は見付面積算定図の区画の和（100 分の 1 ㎡ 未満は切り上げ）。";
    out["skipped_without_faces"] = outlines->skipped;
    return out.dump();
  } catch (const std::exception& e) {
    return Result<std::string>::failure(e.what());
  }
}
std::vector<std::size_t> enclosedCells(const std::vector<std::uint8_t>& filled, int nu, int nv) {
  std::vector<std::size_t> out;
  if (nu < 1 || nv < 1 || filled.size() != static_cast<std::size_t>(nu) * nv) return out;
  std::vector<std::uint8_t> seen(filled);
  std::vector<std::size_t> open;
  const auto visit = [&](int i, int j) {
    if (i < 0 || j < 0 || i >= nu || j >= nv) return;
    const std::size_t at = static_cast<std::size_t>(j) * nu + i;
    if (seen[at]) return;
    seen[at] = 1;
    open.push_back(at);
  };
  for (int i = 0; i < nu; ++i) visit(i, 0), visit(i, nv - 1);
  for (int j = 0; j < nv; ++j) visit(0, j), visit(nu - 1, j);
  while (!open.empty()) {
    const std::size_t at = open.back();
    open.pop_back();
    const int i = static_cast<int>(at % nu), j = static_cast<int>(at / nu);
    visit(i - 1, j), visit(i + 1, j), visit(i, j - 1), visit(i, j + 1);
  }
  for (std::size_t at = 0; at < seen.size(); ++at)
    if (!seen[at]) out.push_back(at);
  return out;
}

// Lane guidefix1 (不具合 5).
std::vector<double> windStoreyAreas(const doc::Document& d, bool windAlongX, const std::vector<double>& cuts, double cell) {
  std::vector<double> out(cuts.size(), 0.0);
  draw::View view;
  draw::Table table;
  for (std::size_t k = 0; k < cuts.size(); ++k) {
    const double hi = k + 1 < cuts.size() ? cuts[k + 1] : std::numeric_limits<double>::infinity();
    std::vector<std::vector<gp_Pnt2d>> loops;
    for (const auto& polygon : windOutlines(d, windAlongX, cuts[k], hi, cell)) {
      std::vector<gp_Pnt2d> loop;
      for (const auto& [h, z] : polygon) loop.emplace_back(std::round(h), std::round(z));  // as the drawing: whole millimetres
      loops.push_back(std::move(loop));
    }
    out[k] = doc::detail::areaPiecesOf(view, table, loops, "", "", 100.0);
  }
  for (std::size_t k = out.size(); k-- > 1;) out[k - 1] += out[k];  // a storey's area: all of the outline above its line
  return out;
}

namespace {
using Profile = std::vector<std::array<double, 2>>;
// Douglas–Peucker: the points kept within `tol` of the polyline through the kept ones.
void simplify(const Profile& p, std::size_t a, std::size_t b, double tol, std::vector<bool>& keep) {
  if (b <= a + 1) return;
  const double ux = p[b][0] - p[a][0], uz = p[b][1] - p[a][1], len = std::hypot(ux, uz);
  double worst = -1;
  std::size_t at = a;
  for (std::size_t k = a + 1; k < b; ++k) {
    const double d = len < 1e-9 ? std::hypot(p[k][0] - p[a][0], p[k][1] - p[a][1])
                                : std::abs(ux * (p[k][1] - p[a][1]) - uz * (p[k][0] - p[a][0])) / len;
    if (d > worst) {
      worst = d;
      at = k;
    }
  }
  if (worst <= tol) return;
  keep[at] = true;
  simplify(p, a, at, tol, keep);
  simplify(p, at, b, tol, keep);
}
Profile simplified(const Profile& p, double tol) {
  if (p.size() <= 2) return p;
  std::vector<bool> keep(p.size(), false);
  keep.front() = keep.back() = true;
  simplify(p, 0, p.size() - 1, tol, keep);
  Profile out;
  for (std::size_t k = 0; k < p.size(); ++k)
    if (keep[k]) out.push_back({std::round(p[k][0]), std::round(p[k][1])});
  return out;
}
}  // namespace

std::vector<std::vector<std::array<double, 2>>> windOutlines(const doc::Document& d, bool windAlongX, double lo, double hi,
                                                             double cell) {
  std::vector<std::vector<std::array<double, 2>>> out;
  cell = std::clamp(cell, 5.0, 500.0);
  const auto outlines = outlinesOf(d, cell);  // lane perf4
  if (!outlines->box) return out;
  const Raster& r = outlines->of(windAlongX);
  // Each column's lowest and highest filled cell in the band (their centres in [lo, hi)).
  std::vector<std::optional<std::pair<double, double>>> columns(static_cast<std::size_t>(r.nu));
  for (int i = 0; i < r.nu; ++i)
    for (int j = 0; j < r.nv; ++j) {
      const double zc = r.v0 + (j + .5) * cell;
      if (zc < lo || zc >= hi || !r.bits[static_cast<std::size_t>(j) * r.nu + i]) continue;
      const double z0 = std::max(lo, r.v0 + j * cell), z1 = std::min(hi, r.v0 + (j + 1) * cell);
      auto& c = columns[static_cast<std::size_t>(i)];
      c = c ? std::make_pair(std::min(c->first, z0), std::max(c->second, z1)) : std::make_pair(z0, z1);
    }
  // Each column from the band's foot (the FL+1,350 line) up to its highest filled cell: the space under an eave or a
  // verge counted with it (the safe side for the 必要壁量: a larger 見付面積), as the outline of the elevation is the
  // area the wind meets and a drawing of it is of simple parts (the soffit's notches were slivers of a few cm).
  for (auto& c : columns)
    if (c) c->first = std::max(lo, r.v0);
  for (int i = 0; i < r.nu;) {
    if (!columns[static_cast<std::size_t>(i)]) {
      ++i;
      continue;
    }
    int k = i;
    while (k < r.nu && columns[static_cast<std::size_t>(k)]) ++k;
    // Columns i .. k-1 filled: the upper and lower profiles through the columns' middles (the run's end columns at its
    // edges), each a step where a column's height changes.
    Profile upper, lower;
    for (int c = i; c < k; ++c) {
      const auto& [z0, z1] = *columns[static_cast<std::size_t>(c)];
      const double u = c == i ? r.u0 + c * cell : c == k - 1 ? r.u0 + (c + 1) * cell : r.u0 + (c + .5) * cell;
      upper.push_back({u, z1});
      lower.push_back({u, z0});
    }
    upper = simplified(upper, 1.5 * cell);
    lower = simplified(lower, 1.5 * cell);
    // The corners of both profiles within 200 mm (two cells at least) of one another along h are one place (their middle,
    // to the 5 mm; a gap of a few cm between two blocks is no part of its own): a
    // step of the outline is upright and the parts have no slivers between the upper's corner and the lower's.
    {
      std::vector<double> us;
      for (const Profile* p : {&upper, &lower})
        for (const auto& q : *p) us.push_back(q[0]);
      std::sort(us.begin(), us.end());
      std::vector<std::pair<double, double>> groups;  // (first, last) of each group
      for (const double u : us)
        if (groups.empty() || u - groups.back().second > std::max(2 * cell, 200.0)) groups.push_back({u, u});
        else groups.back().second = u;
      const double first = us.front(), last = us.back();
      const auto snap = [&](double u) {
        for (const auto& [a, b] : groups)
          if (u >= a - 1e-9 && u <= b + 1e-9) {
            if (a <= first + 1e-9) return a;  // the run's own ends stay where they are
            if (b >= last - 1e-9) return b;
            return std::round((a + b) / 2 / 5.0) * 5.0;
          }
        return u;
      };
      for (Profile* p : {&upper, &lower}) {
        for (auto& q : *p) q[0] = snap(q[0]);
        // the same place twice in a row: an upright step (both kept), three or more: the ends only
        Profile kept;
        for (std::size_t n = 0; n < p->size(); ++n) {
          if (kept.size() >= 2 && std::abs(kept[kept.size() - 1][0] - (*p)[n][0]) < 1e-9 &&
              std::abs(kept[kept.size() - 2][0] - (*p)[n][0]) < 1e-9)
            kept.back() = (*p)[n];
          else
            kept.push_back((*p)[n]);
        }
        *p = std::move(kept);
      }
    }
    std::vector<std::array<double, 2>> polygon = lower;
    for (auto it = upper.rbegin(); it != upper.rend(); ++it) polygon.push_back(*it);
    if (polygon.size() >= 3) out.push_back(std::move(polygon));
    i = k;
  }
  return out;
}

// Lane wind1 (docs/lanes/wind1.md): the bodies the wind's projections are made of.
WindBodies windBodies(const doc::Document& d, double cell, bool hiddenWalls) {
  WindBodies out;
  Bnd_Box all;
  std::vector<TopoDS_Shape> shapes;
  std::vector<Bnd_Box> boxes;
  for (const auto& o : d.objects()) {
    if (o.isContainer() || o.layer == "Grid" || (!doc::counted(d, o) && !(hiddenWalls && attribute(d, o, "kind") == "wall"))) continue;
    const auto shape = d.worldShape(o);
    if (shape.IsNull()) continue;
    const Bnd_Box bb = construction::lineBounds(d, o);
    if (bb.IsVoid()) continue;
    shapes.push_back(shape);
    boxes.push_back(bb);
  }
  auto meshes = meshesOf(shapes, std::max(1.0, cell / 5));
  for (std::size_t i = 0; i < meshes.size(); ++i) {
    if (meshes[i].triangles.empty()) { ++out.skipped; continue; }
    out.bodies.push_back(std::move(meshes[i]));
    all.Add(boxes[i]);
  }
  if (all.IsVoid()) return out;
  // Lane wallsafe1: walls that stop at the eaves' height leave the gable's triangle, and a 片流れ's ends and high side, open under the
  // roof in the model: the wind met nothing there. The house is closed there: an upright face on each line the roof bears on,
  // from the height it bears at to its underside. Where a wall goes up to the roof it is inside the wall.
  for (const RoofFit& roof : roofsToFit(d, gp_Trsf())) {
    if (!d.isVisible(roof.id) || roof.outline.size() < 3) continue;
    const std::size_t n = roof.outline.size();
    double twice = 0;
    for (std::size_t i = 0; i < n; ++i) {
      const RoofFitPoint &a = roof.outline[i], &b = roof.outline[(i + 1) % n];
      twice += a.x * b.y - b.x * a.y;
    }
    WindBody closed;
    for (std::size_t i = 0; i < n; ++i) {
      const RoofFitPoint &a = roof.outline[i], &b = roof.outline[(i + 1) % n];
      const double length = std::hypot(b.x - a.x, b.y - a.y);
      if (length < 1) continue;
      const double ux = (b.x - a.x) / length, uy = (b.y - a.y) / length, in = twice > 0 ? 5.0 : -5.0;
      const int steps = std::max(1, static_cast<int>(std::ceil(length / 50.0)));
      std::optional<gp_Pnt> foot, top;  // the station before
      for (int k = 0; k <= steps; ++k) {
        const double t = length * k / steps, inner = std::clamp(t, std::min(5.0, length / 2), std::max(length - 5.0, length / 2));
        const double x = a.x + ux * inner - uy * in, y = a.y + uy * inner + ux * in;  // just inside, where the underside is
        const int plane = roof.planeAt(x, y);
        const double z = plane < 0 ? roof.bearing : roof.planes[static_cast<std::size_t>(plane)].z(x, y);
        if (plane < 0 || z < roof.bearing + 30) {
          foot.reset();
          top.reset();
          continue;
        }
        const gp_Pnt low(a.x + ux * t, a.y + uy * t, roof.bearing), high(low.X(), low.Y(), z);
        if (foot) {
          closed.triangles.push_back({*foot, low, high});
          closed.triangles.push_back({*foot, high, *top});
        }
        foot = low;
        top = high;
      }
    }
    if (!closed.triangles.empty()) out.bodies.push_back(std::move(closed));
  }
  const Box w = boxOf(all);
  // base490 (例題H): the box to 0.001 mm, the arithmetic's noise off: every place of the outlines is counted from it, and one on the
  // half of the 5 mm they are put to (windOutlines) went either way with it (18.58 m² as built, 18.59 once saved and opened).
  const auto noNoise = [](double v) { return std::round(v * 1e3) / 1e3; };
  out.lo = {noNoise(w.x0), noNoise(w.y0), noNoise(w.z0)};
  out.hi = {noNoise(w.x1), noNoise(w.y1), noNoise(w.z1)};
  return out;
}

// Lane guispeed1: once while the document stays the same (Document::kept: its changes counted, its settings), as the wall quantity
// asks it again for each number typed in its window (1 s on 例題H). The document's own number, which the answer tells, is counted
// with it: the hand work on the drawings' papers moves that one alone.
Result<std::string> structureAssist(const doc::Document& d, const std::string& options) {
  return d.kept<Result<std::string>>("structure_assist:" + std::to_string(d.sequence()) + ":" + options, [&] { return structureAssistMade(d, options); });
}

}  // namespace sbr::construction
