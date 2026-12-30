// Lane exterior3 (docs/lanes/exterior3.md): the devices of the site. See ExteriorDevices.h.
#include "sbr/doc/ExteriorDevices.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include "LightingWalls.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SiteFence.h"
#include "sbr/doc/SiteMarkers.h"
#include "sbr/doc/Switchboard.h"

namespace sbr::doc {
namespace {
constexpr double kReach = 600.0;     // a 門柱 or a 塀 this near what was pointed at is what is meant
constexpr double kAtHouse = 1500.0;  // the storey's plan shows what is this near its rooms
constexpr double kUnderTop = 150.0;  // from the top of a post lower than the usual height
constexpr double kEnds = 60.0;       // kept off the ends of a face, when it is long enough

using At = std::array<double, 2>;

std::string mm(double v) {
  const long long n = std::llround(v);
  std::string s = std::to_string(std::llabs(n));
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return (n < 0 ? "-" : "") + s;
}
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
void addFace(std::vector<StandFace>& out, const std::string& name, const At& a, const At& b, bool outOnRight, double top) {
  const double dx = b[0] - a[0], dy = b[1] - a[1], l = std::hypot(dx, dy);
  if (l < 20.0) return;
  StandFace f;
  f.name = name;
  f.from = gp_Pnt(a[0], a[1], 0);
  f.along = gp_Dir(dx, dy, 0);
  f.out = outOnRight ? gp_Dir(dy, -dx, 0) : gp_Dir(-dy, dx, 0);
  f.length = l, f.topMm = top;
  out.push_back(f);
}
// A wall along a line: its two long faces; a closed outline: each side from outside.
void addStand(std::vector<StandFace>& out, const std::string& name, const std::vector<At>& p, double thickness, double top) {
  if (p.size() < 2) return;
  if (p.size() > 3 && std::hypot(p.front()[0] - p.back()[0], p.front()[1] - p.back()[1]) < 1.0) {
    double turn = 0;
    for (std::size_t i = 0; i + 1 < p.size(); ++i) turn += p[i][0] * p[i + 1][1] - p[i + 1][0] * p[i][1];
    for (std::size_t i = 0; i + 1 < p.size(); ++i) addFace(out, name, p[i], p[i + 1], turn > 0, top);
    return;
  }
  const auto left = offsetFenceLine(p, thickness / 2), right = offsetFenceLine(p, -thickness / 2);
  for (std::size_t i = 0; i + 1 < p.size(); ++i) addFace(out, name, left[i], left[i + 1], false, top), addFace(out, name, right[i], right[i + 1], true, top);
}
std::string labelOf(const std::string& kind) {
  if (const SiteDeviceKind* k = siteDeviceKind(kind)) return k->label;
  if (const LightDeviceKind* k = lightDeviceKind(kind)) return k->label;
  return kind;
}
std::string problemOf(const SiteDeviceInput& in) {
  if (in.front && std::hypot(in.front->X(), in.front->Y()) < 1e-6) return "向き（front）は水平の向きです";
  for (const auto* t : {&in.product, &in.note})
    if (*t && ((*t)->size() > 300 || (*t)->find_first_of("\r\n") != std::string::npos)) return "品番・注記は 1 行、100 字までです";
  return {};
}
}  // namespace

const std::vector<SiteDeviceKind>& siteDeviceKinds() {
  static const std::vector<SiteDeviceKind> kinds = {
      {"nameplate", "表札", 1400, "表"}, {"mailbox", "ポスト", 1200, "ポ"}, {"ground_tap", "散水栓", 0, "散"}};
  return kinds;
}
const SiteDeviceKind* siteDeviceKind(const std::string& kind) {
  for (const SiteDeviceKind& k : siteDeviceKinds())
    if (k.key == kind) return &k;
  return nullptr;
}
bool isPutOnSite(const std::string& kind) {
  const LightDeviceKind* light = lightDeviceKind(kind);
  return isSiteDeviceKind(kind) || (light && light->place == "site");
}

std::vector<StandFace> standFaces(const Document& document) {
  std::vector<StandFace> out;
  const ExteriorWorks works = exteriorWorksOf(document);
  const auto marks = exteriorMarks(works);
  for (std::size_t i = 0; i < works.works.size(); ++i)
    if (const ExteriorWork& w = works.works[i]; w.kind == "gate_post" && w.status != "remove")
      addStand(out, marks[i] + " 門柱", w.points, w.thicknessMm, w.heightMm);
  int n = 0;
  for (const SiteFence& f : siteFencesOf(document).fences) {
    ++n;
    if (f.status != "remove") addStand(out, "塀" + std::to_string(n), f.points, f.structure == "fence" ? 0.0 : f.thicknessMm, (f.structure == "fence" ? 0.0 : f.wallHeightMm) + f.fenceHeightMm);
  }
  return out;
}

const StandFace* standFaceAt(const std::vector<StandFace>& faces, const gp_Pnt& p, double within) {
  const StandFace* best = nullptr;
  double least = within;
  for (const StandFace& f : faces) {
    const gp_Vec v(f.from, gp_Pnt(p.X(), p.Y(), 0));
    const double t = std::clamp(v.Dot(gp_Vec(f.along)), 0.0, f.length), side = v.Dot(gp_Vec(f.out));
    const double away = std::hypot(v.Dot(gp_Vec(f.along)) - t, side);
    // Of a thin wall's two faces the one on the side pointed from.
    if (away + (side < -1e-6 ? 1.0 : 0.0) < least) least = away + (side < -1e-6 ? 1.0 : 0.0), best = &f;
  }
  return best;
}

Result<LightFit> fitSiteDevice(const std::vector<StandFace>& faces, double groundZ, const std::string& kind, const gp_Pnt& pick, std::optional<double> given) {
  using R = Result<LightFit>;
  const SiteDeviceKind* site = siteDeviceKind(kind);
  const LightDeviceKind* light = lightDeviceKind(kind);
  if (!site && !light) return R::failure("外に置く物の種類ではありません: " + kind);
  if (given && (*given < 0 || *given > 10000)) return R::failure("高さは地面から 0〜10,000 mm です");
  LightFit out;
  double h = given.value_or(site ? site->height : light->height);
  // What is on the ground by its nature stays where it is pointed at.
  const StandFace* face = h > 1.0 ? standFaceAt(faces, pick, kReach) : nullptr;
  // The usual height over the top of a lower one: just under its top.
  if (face && !given && face->topMm > 500.0) h = std::min(h, face->topMm - kUnderTop);
  out.height = h;
  if (!face) {
    out.position = gp_Pnt(pick.X(), pick.Y(), groundZ + h);
    out.said = h > 1.0 ? "地面に立てる（門柱・塀が近くに無い）、地面から " + mm(h) : std::string("地面");
    return out;
  }
  double t = gp_Vec(face->from, gp_Pnt(pick.X(), pick.Y(), 0)).Dot(gp_Vec(face->along));
  t = face->length > 2 * kEnds ? std::clamp(t, kEnds, face->length - kEnds) : face->length / 2;
  out.position = gp_Pnt(face->from.X() + face->along.X() * t, face->from.Y() + face->along.Y() * t, groundZ + h);
  out.front = face->out;
  out.said = face->name + " の面、地面から " + mm(h) + (face->topMm > 0 && h > face->topMm ? "（高さ " + mm(face->topMm) + " の上に出る）" : "");
  return out;
}

Status changeSiteDevice(Modeler& modeler, const ObjectId& id, const SiteDeviceInput& in) {
  const Object* o = modeler.document().find(id);
  const auto* note = o ? std::get_if<TextNote>(&o->recipe.base) : nullptr;
  if (!note || attr(*o, "kind") != "device" || !isSiteDeviceKind(attr(*o, "device"))) return Status::failure("表札・ポスト・散水栓ではありません: " + id);
  if (const std::string problem = problemOf(in); !problem.empty()) return Status::failure(problem);
  const gp_Trsf world = modeler.document().worldTransform(*o);
  std::map<std::string, std::string> set;
  if (in.product) set["device_product"] = *in.product;
  if (in.guide) set["device_guide"] = *in.guide ? "1" : "";
  if (in.front) {
    const gp_Dir d = in.front->Transformed(world.Inverted());
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.6f %.6f", d.X(), d.Y());
    set["device_front"] = buf;
  }
  modeler.history().beginGroup("Edit site device");
  Status ok = Status::success();
  if (in.position || in.note) ok = modeler.setDevice(id, in.position.value_or(note->position.Transformed(world)), std::nullopt, in.note.value_or(attr(*o, "device_note")));
  for (const auto& [key, value] : set)
    if (ok) ok = modeler.setAttribute({id}, key, value);
  if (!ok) modeler.history().abortGroup();
  else modeler.history().endGroup();
  return ok;
}

Result<ObjectId> placeSiteDevice(Modeler& modeler, const SiteDeviceInput& in) {
  using R = Result<ObjectId>;
  if (!isSiteDeviceKind(in.kind)) return R::failure("表札・ポスト・散水栓の種類ではありません: " + in.kind);
  if (!in.position) return R::failure("置く位置（position）がありません");
  if (const std::string problem = problemOf(in); !problem.empty()) return R::failure(problem);
  modeler.history().beginGroup("Place site device");
  const auto made = modeler.placeDevice(in.kind, *in.position, std::nullopt, in.note.value_or(std::string()));
  SiteDeviceInput rest = in;
  rest.position.reset(), rest.note.reset();
  const Status ok = made ? changeSiteDevice(modeler, made.value(), rest) : Status::failure(made.error());
  if (!ok) {
    modeler.history().abortGroup();
    return R::failure(ok.message());
  }
  modeler.history().endGroup();
  return made.value();
}

std::vector<ExteriorDevice> exteriorDevices(const Document& document) {
  std::vector<ExteriorDevice> out;
  const LightModel model = lightModel(document);
  const auto add = [&](ExteriorDevice d) {
    if (!document.isVisible(d.id)) return;
    d.heightMm = d.at.Z() - model.groundZ;
    out.push_back(std::move(d));
  };
  for (const LightDevice& l : lightDevicesIn(document)) {
    const LightDeviceKind& kind = *lightDeviceKind(l.kind);
    if (kind.place != "site" && (kind.place != "wall" || kind.group == "switch" || kind.group == "air" || l.kind == "intercom_main" || model.storeyOf(l) != 0 || model.roomOf(l) || model.roomAt(l.position))) continue;
    ExteriorDevice d;
    d.id = l.id, d.kind = l.kind, d.at = l.position, d.front = l.front, d.guide = l.guide;
    d.label = kind.label + (l.count > 1 ? " " + std::to_string(l.count) + " 口" : "") + (l.earth ? "　アース付き" : "");
    d.outlet = isPowerOutlet(l.kind), d.weatherproof = l.weatherproof, d.takesCircuit = takesCircuit(l);
    d.product = l.product, d.circuit = l.circuit, d.note = l.use + (l.use.empty() || l.note.empty() ? "" : "　") + l.note;
    add(std::move(d));
  }
  for (const Modeler::DeviceInfo& i : Modeler::devicesIn(document)) {
    const SiteDeviceKind* site = siteDeviceKind(i.kind);
    if (!site && i.kind != "outdoor_tap") continue;
    if (!site && model.storeyAt(i.position.Z() + 50.0) > 0) continue;  // on a balcony
    const Object* o = document.find(i.id);
    ExteriorDevice d;
    d.id = i.id, d.kind = i.kind, d.at = i.position, d.note = i.note;
    d.label = site ? site->label : std::string("屋外水栓");
    d.product = attr(*o, "device_product"), d.guide = attr(*o, "device_guide") == "1";
    double x = 0, y = 0;
    if (std::sscanf(attr(*o, "device_front").c_str(), "%lf %lf", &x, &y) == 2 && std::hypot(x, y) > 1e-9) d.front = gp_Dir(x, y, 0).Transformed(document.worldTransform(*o));
    add(std::move(d));
  }
  static const std::vector<std::string> order{"gate_light", "garden_light", "wall_light", "intercom_door", "nameplate", "mailbox", "outdoor_tap", "ground_tap", "site_outlet", "outlet"};
  const auto rank = [&](const std::string& k) { return std::find(order.begin(), order.end(), k) - order.begin(); };
  std::stable_sort(out.begin(), out.end(), [&](const ExteriorDevice& a, const ExteriorDevice& b) {
    if (rank(a.kind) != rank(b.kind)) return rank(a.kind) < rank(b.kind);
    if (a.kind != b.kind) return a.kind < b.kind;
    if (std::abs(a.at.Y() - b.at.Y()) > 1.0) return a.at.Y() > b.at.Y();
    return a.at.X() < b.at.X();
  });
  for (std::size_t i = 0; i < out.size(); ++i) out[i].mark = "設" + std::to_string(i + 1);
  return out;
}

bool deviceOnExteriorPlanOnly(const Document& document, const LightModel& model, const LightDevice& d) {
  const LightDeviceKind* kind = lightDeviceKind(d.kind);
  if (!kind || (kind->place != "site" && kind->place != "wall") || model.storeyOf(d) != 0 || model.roomOf(d) || model.rooms.empty()) return false;
  for (const LightRoom& r : model.rooms) {
    if (r.storey != 0) continue;
    if (lighting::inside(r.centre, d.position.X(), d.position.Y())) return false;
    for (std::size_t i = 0, j = r.centre.size() - 1; i < r.centre.size(); j = i++) {
      const double dx = r.centre[i].X() - r.centre[j].X(), dy = r.centre[i].Y() - r.centre[j].Y(), l2 = dx * dx + dy * dy;
      const double px = d.position.X() - r.centre[j].X(), py = d.position.Y() - r.centre[j].Y(), t = l2 > 0 ? std::clamp((px * dx + py * dy) / l2, 0.0, 1.0) : 0.0;
      if (std::hypot(px - t * dx, py - t * dy) < kAtHouse) return false;
    }
  }
  return hasExteriorPlan(document);
}

draw::Table exteriorDeviceTable(const Document& document) {
  draw::Table t;
  t.title = kExteriorDeviceTitle;
  t.headers = {"符号", "種類", "位置", "高さ（地面から mm）", "品番・製品名", "回路", "備考"};
  t.keyColumns = 2;
  bool guide = false;
  for (const ExteriorDevice& d : exteriorDevices(document)) {
    guide = guide || d.guide;
    std::string note = d.outlet ? (d.weatherproof ? "防雨形" : "防雨形か 未入力") : "";
    if (!d.note.empty()) note += (note.empty() ? "" : "　") + d.note;
    t.rows.push_back({d.mark, d.label, outsidePlace(document, d.at.X(), d.at.Y()), d.heightMm < 1.0 ? "地面" : mm(d.heightMm) + (d.guide ? "（目安）" : ""), d.product.empty() ? "未入力" : d.product,
                      !d.takesCircuit ? "―" : d.circuit.empty() ? "未入力" : d.circuit, note.empty() ? "―" : note});
  }
  if (t.rows.empty()) return t;
  t.notes = {"位置は置いた所。高さは器具の中心。" + std::string(guide ? "（目安）：よくある高さのままの物で、決まりの値ではない。使う人と製品に合わせて決める。" : "")};
  t.notes.push_back("配線・配管の経路、支える物の強さ、器具の適否は見ていない。");
  return t;
}

int addExteriorDevices(const Document& document, const draw::ViewSpec& spec, draw::View& view) {
  const gp_Pnt o = spec.frame.Location();
  const gp_Vec xd(spec.frame.XDirection()), yd(spec.frame.YDirection());
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const auto uv = [&](const gp_Pnt& p) { return gp_Pnt2d(gp_Vec(o, p).Dot(xd), gp_Vec(o, p).Dot(yd)); };
  const std::vector<ExteriorDevice> devices = exteriorDevices(document);
  std::vector<gp_Pnt2d> at;
  for (const ExteriorDevice& d : devices) at.push_back(uv(d.at));
  // What is on a 門柱 or a 塀 stands beside its face, a line to its place: over the post's own lines nothing is read. In a row
  // 5 mm apart on paper; on the face's side, else (the boundary passes there) behind.
  const std::vector<StandFace> stands = standFaces(document);
  const auto sides = siteBoundaryRows(document).rows;
  const auto onBoundary = [&](const gp_Pnt2d& p) {
    for (std::size_t i = 0; i < sides.size(); ++i) {
      const auto &a = sides[i].at, &b = sides[(i + 1) % sides.size()].at;
      const gp_Pnt2d from = uv(gp_Pnt(a.X(), a.Y(), 0)), to = uv(gp_Pnt(b.X(), b.Y(), 0));
      const gp_Vec2d along(from, to), v(from, p);
      const double l = along.Magnitude();
      if (l < 1.0) continue;
      const double t = std::clamp(v.Dot(along) / (l * l), 0.0, 1.0);
      if (p.Distance(from.Translated(along * t)) < 2.6 * sp) return true;
    }
    return false;
  };
  std::map<const StandFace*, std::vector<std::size_t>> rows;
  std::vector<bool> led(devices.size(), false);
  for (std::size_t i = 0; i < devices.size(); ++i)
    if (const StandFace* f = standFaceAt(stands, devices[i].at, 100.0)) rows[f].push_back(i);
  for (auto& [face, row] : rows) {
    const gp_Vec2d along(gp_Vec(face->along).Dot(xd), gp_Vec(face->along).Dot(yd)), out(gp_Vec(face->out).Dot(xd), gp_Vec(face->out).Dot(yd));
    const gp_Pnt2d from = uv(face->from);
    const auto place = [&](std::size_t i) { return gp_Vec2d(from, uv(devices[i].at)).Dot(along); };
    std::sort(row.begin(), row.end(), [&](std::size_t a, std::size_t b) { return place(a) < place(b); });
    std::vector<double> t;
    double shift = 0;
    for (const std::size_t i : row) t.push_back(t.empty() ? place(i) : std::max(place(i), t.back() + 5.0 * sp));
    for (std::size_t k = 0; k < row.size(); ++k) shift += (t[k] - place(row[k])) / static_cast<double>(row.size());
    const auto beside = [&](double off) {
      std::vector<gp_Pnt2d> p;
      for (const double v : t) p.push_back(from.Translated(along * (v - shift) + out * off));
      return p;
    };
    std::vector<gp_Pnt2d> put = beside(4.0 * sp);
    if (std::any_of(put.begin(), put.end(), onBoundary)) {
      double thick = 0;  // to the face behind
      for (const StandFace& f : stands)
        if (f.name == face->name) thick = std::max(thick, -gp_Vec(face->from, f.from).Dot(gp_Vec(face->out)));
      put = beside(-thick - 4.0 * sp);
    }
    for (std::size_t k = 0; k < row.size(); ++k) at[row[k]] = put[k], led[row[k]] = true;
  }
  int count = 0;
  for (std::size_t n = 0; n < devices.size(); ++n) {
    const ExteriorDevice& d = devices[n];
    gp_Vec2d way(0, 1);
    if (d.front) way = gp_Vec2d(gp_Vec(*d.front).Dot(xd), gp_Vec(*d.front).Dot(yd));
    for (draw::Item& i : draw::deviceSymbol(d.kind, at[n], way, sp)) view.items.push_back(std::move(i));
    if (led[n]) {
      const gp_Pnt2d place = uv(d.at);
      const gp_Vec2d to(at[n], place);
      if (to.Magnitude() > 2.3 * sp) {
        draw::Item line;
        line.pen = draw::Pen::Visible;
        line.points = {at[n].Translated(to.Normalized() * (2.3 * sp)), place};
        line.width = 0.13;
        view.items.push_back(std::move(line));
      }
    }
    draw::View::BracingMark m;
    m.at = at[n], m.target = at[n], m.height = view.markTextHeight;
    // Of several on one post the mark alone (what each is stands in its symbol and in the table).
    m.text = d.mark + (led[n] ? "" : " " + d.label + (d.circuit.empty() ? "" : " 回路 " + d.circuit));
    view.bracingMarks.push_back(std::move(m));
    ++count;
  }
  return count;
}
}  // namespace sbr::doc
