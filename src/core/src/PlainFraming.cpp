// Lane plainframe1 (docs/lanes/plainframe1.md): see PlainFraming.h.
#include "PlainFraming.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <utility>

#include <BRep_Tool.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Trsf.hxx>

#include "DrawingInternal.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"

namespace sbr::draw::detail {
namespace {

using Outline = std::vector<gp_Pnt2d>;
using Segment = std::pair<gp_Pnt2d, gp_Pnt2d>;

std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

double crossed(const gp_Pnt2d& o, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  return (a.X() - o.X()) * (b.Y() - o.Y()) - (a.Y() - o.Y()) * (b.X() - o.X());
}

// The convex outline round the points, anticlockwise (fewer than 3: none).
Outline outlineRound(std::vector<gp_Pnt2d> p) {
  std::sort(p.begin(), p.end(), [](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.X() < b.X() || (a.X() == b.X() && a.Y() < b.Y()); });
  p.erase(std::unique(p.begin(), p.end(), [](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.Distance(b) < 1e-3; }), p.end());
  if (p.size() < 3) return {};
  Outline h(2 * p.size());
  std::size_t k = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    while (k >= 2 && crossed(h[k - 2], h[k - 1], p[i]) <= 1e-3) --k;
    h[k++] = p[i];
  }
  for (std::size_t i = p.size() - 1, t = k + 1; i-- > 0;) {
    while (k >= t && crossed(h[k - 2], h[k - 1], p[i]) <= 1e-3) --k;
    h[k++] = p[i];
  }
  h.resize(k - 1);
  if (h.size() < 3) return {};
  return h;
}

// The parts of the segment outside the convex outline (a segment along one of its sides is outside it).
void cutOut(std::vector<Segment>& parts, const Outline& by) {
  if (by.size() < 3) return;
  std::vector<Segment> out;
  for (const auto& [a, b] : parts) {
    const double length = a.Distance(b);
    if (length < 1e-6) continue;
    double t0 = 0.0, t1 = 1.0;
    bool outside = false;
    for (std::size_t i = 0; i < by.size() && !outside; ++i) {
      const gp_Pnt2d& p = by[i];
      const gp_Pnt2d& q = by[(i + 1) % by.size()];
      const double side = p.Distance(q);
      if (side < 1e-6) continue;
      const double da = crossed(p, q, a) / side - 0.5, db = crossed(p, q, b) / side - 0.5;  // how far inside this side
      if (da <= 0 && db <= 0) outside = true;
      else if (da <= 0) t0 = std::max(t0, da / (da - db));
      else if (db <= 0) t1 = std::min(t1, da / (da - db));
    }
    if (outside || t1 <= t0) {
      out.push_back({a, b});
      continue;
    }
    const auto at = [&](double t) { return gp_Pnt2d(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t); };
    if (t0 * length > 1.0) out.push_back({a, at(t0)});
    if ((1.0 - t1) * length > 1.0) out.push_back({at(t1), b});
  }
  parts = std::move(out);
}

struct Member {
  const doc::Object* object = nullptr;
  std::string kind;
  Outline outline;
  double low = 0.0, high = 0.0;  // along the way to the viewer
  double middle() const { return (low + high) / 2; }
};

std::optional<Member> memberOf(const doc::Document& document, const doc::Object& o, const gp_Trsf& toLocal) {
  Member m;
  m.object = &o;
  m.kind = attribute(o, "kind");
  std::vector<gp_Pnt2d> corners;
  double low = 1e300, high = -1e300;
  const TopoDS_Shape shape = document.worldShape(o);
  if (shape.IsNull()) return std::nullopt;
  for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) {
    const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).Transformed(toLocal);
    corners.emplace_back(p.X(), p.Y());
    low = std::min(low, p.Z()), high = std::max(high, p.Z());
  }
  m.outline = outlineRound(std::move(corners));
  if (m.outline.size() < 3) return std::nullopt;
  m.low = low, m.high = high;
  return m;
}

bool frameRole(const std::string& kind) {
  static const std::set<std::string> kRoles = {"column", "through_column", "sill", "floor_beam", "rim_beam", "eave_beam", "roof_beam",
                                               "ridge", "purlin", "sloped_beam", "roof_post"};
  return kRoles.count(kind) > 0;
}

// 1: rises to the right, -1: to the left.
int rises(const Member& m) {
  const auto low = std::min_element(m.outline.begin(), m.outline.end(), [](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.Y() < b.Y(); });
  const auto high = std::max_element(m.outline.begin(), m.outline.end(), [](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.Y() < b.Y(); });
  return low->X() < high->X() ? 1 : -1;
}

// Which is drawn over which among the outlines of this file (the smaller is over): a brace over a lintel over a stud.
int rankOf(const std::string& kind) { return kind == "brace" ? 1 : kind == "stud" ? 3 : 2; }

bool anyJoist(const doc::Document& document, const ViewSpec& spec) {
  const auto& objects = document.objects();
  return std::any_of(objects.begin(), objects.end(), [&](const doc::Object& o) {
    return attribute(o, "kind") == "joist" && !o.shape.IsNull() && (spec.includeHidden || document.isVisible(o.id)) &&
           (spec.tags.empty() || std::find(spec.tags.begin(), spec.tags.end(), o.layer) != spec.tags.end());
  });
}

}  // namespace

bool framingPlan(const ViewSpec& spec) {
  static const std::set<std::string> kPresets = {"foundation", "first_floor", "second_floor", "roof"};
  return spec.kind == ViewKind::Plan && !spec.pilePlan && kPresets.count(spec.framingPreset) > 0;
}

bool frameElevation(const ViewSpec& spec) { return spec.kind == ViewKind::Section && spec.memberLabels && spec.sectionDepth > 0; }

bool drawnAsOutline(const doc::Document& document, const doc::Object& o, const ViewSpec& spec) {
  const std::string kind = attribute(o, "kind");
  if (frameElevation(spec)) return kind == "stud" || kind == "brace" || kind == "lintel" || kind == "window_sill" || kind == "wall_panel";
  if (framingPlan(spec) && kind == "horizontal_brace") return true;  // its ends stop at the sills' and beams' faces
  // The 大引 under the 根太: drawn hidden under them (a floor with no 根太 has them as they are seen).
  if (spec.framingPreset == "first_floor" || spec.framingPreset == "second_floor") return kind == "floor_girder" && anyJoist(document, spec);
  return false;
}

std::set<std::string> notOnFrame(const doc::Document& document, const ViewSpec& spec) {
  std::set<std::string> out;
  if (!frameElevation(spec)) return out;
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  bool onEnd = false;
  for (const doc::Object& o : document.objects()) {
    // Another line's brace or opening member where it meets this line: its slice says nothing here.
    static const std::set<std::string> kOfALine{"brace", "lintel", "window_sill"};
    if (!o.shape.IsNull() && kOfALine.count(attribute(o, "kind")))
      if (const auto m = memberOf(document, o, toLocal)) {
        double u0 = 1e300, u1 = -1e300;
        for (const gp_Pnt2d& p : m->outline) u0 = std::min(u0, p.X()), u1 = std::max(u1, p.X());
        if (u1 - u0 < m->high - m->low) out.insert(o.id);
      }
  }
  std::set<std::string> rafters;
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "rafter" || o.shape.IsNull()) continue;
    const auto m = memberOf(document, o, toLocal);
    if (!m || m->low > 1.0 || m->high < -spec.sectionDepth - 1.0) continue;
    rafters.insert(o.id);
    const auto [a, b] = std::minmax_element(m->outline.begin(), m->outline.end(), [](const gp_Pnt2d& p, const gp_Pnt2d& q) { return p.X() < q.X(); });
    onEnd = onEnd || b->X() - a->X() < m->high - m->low;
  }
  if (onEnd) out.insert(rafters.begin(), rafters.end());
  return out;
}

int addMemberOutlines(const doc::Document& document, const ViewSpec& spec, const std::vector<const doc::Object*>& mine, std::set<std::string>& drawn,
                      View& view) {
  const bool elevation = frameElevation(spec);
  if (!elevation && !framingPlan(spec)) return 0;
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  std::vector<Member> own, over;
  for (const doc::Object* o : mine)
    if (auto m = memberOf(document, *o, toLocal); m && (!elevation || (m->low < 1.0 && m->high > -spec.sectionDepth - 1.0))) {
      drawn.insert(o->id);
      own.push_back(std::move(*m));
    }
  if (elevation && !own.empty())
    for (const doc::Object& o : document.objects())
      if (drawn.count(o.id) && !o.shape.IsNull() && frameRole(attribute(o, "kind")))
        if (auto m = memberOf(document, o, toLocal)) over.push_back(std::move(*m));
  if (!elevation && std::any_of(own.begin(), own.end(), [](const Member& m) { return m.kind == "horizontal_brace"; })) {
    static const std::set<std::string> kBears{"sill", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "sloped_beam"};
    for (const doc::Object& o : document.objects())
      if (!o.shape.IsNull() && document.isVisible(o.id) && kBears.count(attribute(o, "kind")))
        if (auto m = memberOf(document, o, toLocal)) over.push_back(std::move(*m));
  }
  // The boards of the walls are in front of the frame: a thin dashed cross over their bay, not a body that hides the columns.
  std::set<std::array<long long, 4>> boards;
  own.erase(std::remove_if(own.begin(), own.end(), [&](const Member& m) {
    if (m.kind != "wall_panel") return false;
    double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
    for (const gp_Pnt2d& p : m.outline) u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y());
    if (u1 - u0 < 200.0 || !boards.insert({std::llround(u0 / 50), std::llround(v0 / 50), std::llround(u1 / 50), std::llround(v1 / 50)}).second) return true;
    for (const auto& [a, b] : {std::make_pair(gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v1)), std::make_pair(gp_Pnt2d(u0, v1), gp_Pnt2d(u1, v0))}) {
      Item line;
      line.kind = Item::Kind::Line;
      line.pen = Pen::Hidden;
      line.width = kThinMember;
      line.points = {a, b};
      view.items.push_back(std::move(line));
    }
    return true;
  }), own.end());
  const int crosses = static_cast<int>(boards.size());
  if (crosses > 0) view.symbols.insert("frame_board");
  bool girder = false;
  for (std::size_t i = 0; i < own.size(); ++i) {
    const Member& m = own[i];
    const bool corner = m.kind == "horizontal_brace";
    const Pen pen = elevation || corner ? Pen::Visible : Pen::Hidden;
    girder = girder || (!elevation && !corner);
    std::vector<Segment> sides;
    for (std::size_t k = 0; k < m.outline.size(); ++k) sides.push_back({m.outline[k], m.outline[(k + 1) % m.outline.size()]});
    if (corner)
      for (const Member& o : over)
        if (o.low < m.high - 1.0 && o.high > m.low + 1.0) cutOut(sides, o.outline);
    if (elevation) {
      for (const Member& o : over) cutOut(sides, o.outline);
      for (std::size_t j = 0; j < own.size(); ++j) {
        if (j == i) continue;
        const Member& o = own[j];
        const int mine = rankOf(m.kind), other = rankOf(o.kind);
        bool under = other < mine;
        // Two crossed braces: the one behind is cut (of two in one plane, the one that rises to the left).
        if (mine == 1 && other == 1) under = std::abs(o.middle() - m.middle()) > 1.0 ? o.middle() > m.middle() : rises(o) > rises(m);
        if (under) cutOut(sides, o.outline);
      }
    }
    for (const auto& [a, b] : sides) {
      Item line;
      line.kind = Item::Kind::Line;
      line.pen = pen;
      line.points = {a, b};
      view.items.push_back(std::move(line));
    }
  }
  if (girder) view.symbols.insert("girder_under");
  return static_cast<int>(own.size()) + crosses;
}

void dropHiddenOnSeen(View& view) {
  struct Seen {
    gp_Pnt2d a, b;
  };
  constexpr double kSame = 1.5;  // view mm
  std::vector<Seen> seen;
  const auto take = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
    if (a.Distance(b) > 1e-6) seen.push_back({a, b});
  };
  for (const Item& i : view.items) {
    if (i.pen != Pen::Visible && i.pen != Pen::Cut) continue;
    if (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) continue;
    for (std::size_t k = 1; k < i.points.size(); ++k) take(i.points[k - 1], i.points[k]);
    if (i.closed && i.points.size() > 2) take(i.points.back(), i.points.front());
  }
  std::vector<Item> kept;
  kept.reserve(view.items.size());
  for (Item& i : view.items) {
    if (i.pen != Pen::Hidden || i.kind != Item::Kind::Line || i.points.size() != 2 || !i.legend.empty()) {
      kept.push_back(std::move(i));
      continue;
    }
    const gp_Pnt2d a = i.points[0], b = i.points[1];
    const double length = a.Distance(b);
    if (length < 1e-6) continue;
    const gp_Vec2d along = gp_Vec2d(a, b) / length;
    std::vector<std::pair<double, double>> covered;
    for (const Seen& s : seen) {
      const gp_Vec2d p(a, s.a), q(a, s.b);
      if (std::abs(along.Crossed(p)) > kSame || std::abs(along.Crossed(q)) > kSame) continue;
      const double lo = std::max(0.0, std::min(p.Dot(along), q.Dot(along))), hi = std::min(length, std::max(p.Dot(along), q.Dot(along)));
      if (hi - lo > 1e-6) covered.push_back({lo, hi});
    }
    if (covered.empty()) {
      seen.push_back({a, b});  // a second hidden line on it is drawn once
      kept.push_back(std::move(i));
      continue;
    }
    std::sort(covered.begin(), covered.end());
    double from = 0.0;
    const auto keep = [&](double lo, double hi) {
      if (hi - lo < 5.0) return;
      Item part = i;
      part.points = {a.Translated(along * lo), a.Translated(along * hi)};
      seen.push_back({part.points[0], part.points[1]});
      kept.push_back(std::move(part));
    };
    for (const auto& [lo, hi] : covered) {
      if (lo > from) keep(from, lo);
      from = std::max(from, hi);
    }
    keep(from, length);
  }
  view.items = std::move(kept);
}

namespace {

// 「105×240」: its width and depth; nullopt for another section (H-…, a board).
std::optional<std::pair<double, double>> widthAndDepth(const std::string& section) {
  const std::string times = "×";
  const auto x = section.find(times);
  if (x == std::string::npos || x == 0) return std::nullopt;
  try {
    return std::make_pair(std::stod(section.substr(0, x)), std::stod(section.substr(x + times.size())));
  } catch (...) {
    return std::nullopt;
  }
}

// The mark's words without the mark: 「J01 45×60 @303」 → 「45×60」, 「@303」 (and 「ほか」, 「続き n本」 left out).
std::pair<std::string, std::string> sectionAndPitch(const std::string& text) {
  const auto space = text.find(' ');
  if (space == std::string::npos) return {text, ""};
  std::string rest = text.substr(space + 1), pitch;
  const std::string others = "ほか";
  if (rest.rfind(others, 0) == 0) rest = rest.substr(others.size());
  while (!rest.empty() && rest.front() == ' ') rest.erase(rest.begin());
  if (const auto at = rest.find(" @"); at != std::string::npos) pitch = rest.substr(at + 1), rest = rest.substr(0, at);
  if (const auto at = rest.find("　"); at != std::string::npos) rest = rest.substr(0, at);
  return {rest, pitch};
}

// The roles in the order a framing plan's notes have them; `beam`: its section is written beside each.
struct Role {
  const char* role;
  bool beam;
};
constexpr Role kRoleOrder[] = {{"sill", false},         {"column", false},     {"through_column", false}, {"stud", false},
                               {"brace", false},        {"lintel", false},     {"window_sill", false},    {"floor_girder", false},
                               {"floor_post", false},   {"joist", false},      {"rim_beam", true},        {"floor_beam", true},
                               {"eave_beam", true},     {"roof_beam", true},   {"sloped_beam", true},     {"ridge", true},
                               {"purlin", false},       {"roof_post", false},  {"rafter", false},         {"eave_arm", false},
                               {"verge_arm", false},    {"horizontal_brace", false}, {"hip_rafter", true}, {"valley_rafter", true}};

}  // namespace

std::vector<std::string> sectionsInsteadOfMarks(const ViewSpec& spec, const std::vector<View::MemberMark>& each, View& view) {
  view.parts = std::move(view.members);
  // The braces across the corners of the sills are the 火打土台 (the model has the one role for both).
  const bool onSills = spec.framingPreset == "foundation" || spec.framingPreset == "first_floor";
  const auto named = [&](const View::MemberMark& m) { return onSills && m.role == "horizontal_brace" ? std::string("火打土台") : m.name; };
  for (View::MemberMark& m : view.parts) m.name = named(m);
  view.members.clear();
  struct Kind {
    std::string name, common, material, grade, pitch;
    bool beam = false;
  };
  std::vector<std::string> order;
  std::map<std::string, Kind> kinds;
  {
    std::map<std::string, std::map<std::string, int>> sections, pitches;
    for (const View::MemberMark& m : each) {
      const std::string section = sectionAndPitch(m.text).first;
      if (section.empty() || named(m) == m.role) continue;  // (a mark's own body, without a name of a 部材: a joint's)
      ++sections[m.role][section];
      Kind& k = kinds[m.role];
      if (k.name.empty()) k.name = named(m);
      if (k.material.empty()) k.material = m.material, k.grade = m.grade == "—" ? std::string() : m.grade;
    }
    for (const View::MemberMark& m : view.parts)
      if (const std::string pitch = sectionAndPitch(m.text).second; !pitch.empty()) ++pitches[m.role][pitch];
    for (auto& [role, k] : kinds) {
      int most = 0;
      for (const auto& [section, n] : sections[role])
        if (n > most) k.common = section, most = n;
      most = 0;
      for (const auto& [pitch, n] : pitches[role])
        if (n > most) k.pitch = pitch, most = n;
    }
    for (const Role& r : kRoleOrder)
      if (const auto it = kinds.find(r.role); it != kinds.end()) it->second.beam = r.beam, order.push_back(r.role);
    for (const auto& [role, k] : kinds)
      if (std::find(order.begin(), order.end(), role) == order.end()) order.push_back(role);
  }
  // A beam's section is written beside it, but the square ones' (105×105), told once: the least of them, where there are any.
  for (auto& [role, k] : kinds) {
    if (!k.beam) continue;
    std::optional<std::string> square;
    for (const View::MemberMark& m : each) {
      if (m.role != role) continue;
      const std::string section = sectionAndPitch(m.text).first;
      const auto wd = widthAndDepth(section);
      if (wd && std::abs(wd->first - wd->second) < 0.5 && (!square || section < *square)) square = section;
    }
    k.common = square.value_or(std::string());
  }

  const auto extent = [](const View::MemberMark& m, bool u) {
    double lo = 1e300, hi = -1e300;
    for (const gp_Pnt2d& p : m.body) lo = std::min(lo, u ? p.X() : p.Y()), hi = std::max(hi, u ? p.X() : p.Y());
    return std::make_pair(lo, hi);
  };
  // The beams: the pieces of one section laid end to end have it once, beside the run's middle piece.
  for (const bool u : {true, false}) {
    std::map<std::pair<std::string, long long>, std::vector<const View::MemberMark*>> lines;
    for (const View::MemberMark& m : each) {
      const auto k = kinds.find(m.role);
      if (k == kinds.end() || !k->second.beam || m.body.size() < 3) continue;
      const std::string section = sectionAndPitch(m.text).first;
      if (section.empty() || section == k->second.common) continue;
      const auto along = extent(m, u), across = extent(m, !u);
      const double run = along.second - along.first, wide = across.second - across.first;
      if (run < wide || (run == wide && !u)) continue;
      if (run < 1.5 * wide || (!u && frameElevation(spec))) continue;  // seen end on
      lines[{section, std::llround((across.first + across.second) / 2 / 10.0)}].push_back(&m);
    }
    for (auto& [key, row] : lines) {
      std::sort(row.begin(), row.end(), [&](const auto* a, const auto* b) { return extent(*a, u).first < extent(*b, u).first; });
      for (std::size_t from = 0; from < row.size();) {
        std::size_t to = from;
        double reach = extent(*row[from], u).second;
        while (to + 1 < row.size() && extent(*row[to + 1], u).first <= reach + 200.0) reach = std::max(reach, extent(*row[++to], u).second);
        const double middle = (extent(*row[from], u).first + reach) / 2;
        const View::MemberMark* at = row[from];
        for (std::size_t k = from; k <= to; ++k) {
          const auto [lo, hi] = extent(*row[k], u);
          const auto [lo0, hi0] = extent(*at, u);
          if (std::abs((lo + hi) / 2 - middle) < std::abs((lo0 + hi0) / 2 - middle)) at = row[k];
        }
        View::MemberMark one = *at;
        one.text = key.first;
        one.beside = true;
        // (a sloped one on a 軸組図: along its slope)
        const auto [a0, a1] = extent(one, u);
        const auto [c0, c1] = extent(one, !u);
        one.angle = u ? 0.0 : M_PI / 2;
        one.at = u ? gp_Pnt2d((a0 + a1) / 2, (c0 + c1) / 2) : gp_Pnt2d((c0 + c1) / 2, (a0 + a1) / 2);
        view.members.push_back(std::move(one));
        from = to + 1;
      }
    }
  }
  // The others: only where the section is not the kind's own; the 垂木 of a 小屋伏図 with their name where a run of them is drawn.
  std::set<std::pair<std::string, std::string>> told;
  for (const View::MemberMark& m : view.parts) {
    const auto k = kinds.find(m.role);
    if (k == kinds.end() || k->second.beam) continue;
    const auto [section, pitch] = sectionAndPitch(m.text);
    if (section.empty()) continue;
    const bool rafters = m.role == "rafter" && spec.framingPreset == "roof" && !pitch.empty();
    if (section == k->second.common && !rafters) continue;
    View::MemberMark one = m;
    // (no plain space: the sheet takes what is before one for a mark)
    one.text = k->second.name + "　" + section + (pitch.empty() ? "" : "　" + pitch);
    view.members.push_back(std::move(one));
  }
  // Two lines at the most: what stands and lies under the floors, then the floors' and the roof's.
  static const std::set<std::string> kFirst = {"sill", "column", "through_column", "stud", "brace", "lintel", "window_sill"};
  std::vector<std::string> lines(2);
  for (const std::string& role : order) {
    const Kind& k = kinds.at(role);
    if (k.common.empty() || role == "floor_sheathing" || role == "roof_sheathing" || role == "wall_panel") continue;
    std::string& line = lines[kFirst.count(role) ? 0 : 1];
    const std::string kind = k.material + (k.grade.empty() ? "" : (k.material.empty() ? "" : " ") + k.grade);
    line += (line.empty() ? "" : "、") + k.name + " " + k.common + (k.pitch.empty() ? "" : " " + k.pitch) + (kind.empty() ? "" : "（" + kind + "）");
  }
  if (spec.framingPreset == "roof") {  // which of the double lines is which
    if (kinds.count("purlin") || kinds.count("ridge")) view.symbols.insert("plan_purlin");
    if (kinds.count("rafter")) view.symbols.insert("plan_rafter");
  }
  if (spec.framingPreset == "first_floor" && kinds.count("floor_girder") && !view.symbols.count("girder_under")) view.symbols.insert("plan_girder");
  lines.erase(std::remove(lines.begin(), lines.end(), std::string()), lines.end());
  return lines;
}

bool forTheCheckOnly(const std::string& sentence) {
  static const char* const kWords[] = {"未入力", "未確認", "未評価", "未照査", "要確認", "納まりません", "モデル", "標準の例", "描いていません", "描いていない", "概略", "入力",
                                       "入れます", "http", "図に書く場所が無い", "場所が無い", "行っていません", "決めてください", "確かめ", "計算していない", "計算していません",
                                       "製品未選定", "標準的な例", "標準の出所", "照合", "構造の仕様", "絵のため", "手引き", "低くなります", "入らないため", "部材に選んだ", "数えずに",
                                       "一覧の値", "条文による", "とした例", "形だけ", "の別は 未定", "部材の「", "面で切って描いて", "測点", "寸法は 未定", "を入れる欄", "標準の納まりで描いた", "変える時は", "図に書いていない", "未選定", "窓・戸の脇の"};
  return std::any_of(std::begin(kWords), std::end(kWords), [&](const char* w) { return sentence.find(w) != std::string::npos; });
}

namespace {
std::vector<std::string> sentencesOf(const std::string& note) {
  static const std::string stop = "。";
  std::vector<std::string> out;
  std::size_t from = 0;
  int open = 0;  // within brackets a stop does not end the sentence
  for (std::size_t i = 0; i < note.size();) {
    const auto at = [&](const char* w) { return note.compare(i, std::string(w).size(), w) == 0; };
    if (at("（") || at("「")) ++open;
    if (at("）") || at("」")) open = std::max(0, open - 1);
    if (open == 0 && at("。")) {
      out.push_back(note.substr(from, i - from));
      from = i + stop.size();
    }
    const auto c = static_cast<unsigned char>(note[i]);
    i += c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
  }
  if (from < note.size()) out.push_back(note.substr(from));
  return out;
}
}  // namespace

namespace {
void replaceEach(std::string& s, const std::string& a, const std::string& b) {
  for (std::size_t at = s.find(a); at != std::string::npos; at = s.find(a, at + b.size())) s.replace(at, a.size(), b);
}
// Without the brackets (the outer ones) that are for the check.
std::string withoutCheckBrackets(const std::string& s) {
  static const std::string open = "（", shut = "）";
  std::string out;
  std::size_t from = 0;
  int depth = 0;
  for (std::size_t i = 0; i < s.size();) {
    if (s.compare(i, open.size(), open) == 0) {
      if (depth++ == 0) out += s.substr(from, i - from), from = i;
      i += open.size();
    } else if (depth > 0 && s.compare(i, shut.size(), shut) == 0) {
      i += shut.size();
      if (--depth > 0) continue;
      const std::string group = s.substr(from, i - from);
      if (group == "（寸法 未入力）" || group == "（断面 未入力）" || group == "（長さ 未入力）" || group == "（幅・高さ 未入力）" || !forTheCheckOnly(group)) out += group;
      from = i;
    } else {
      ++i;
    }
  }
  return out + s.substr(from);
}
std::string trimmedWords(std::string s) {
  while (!s.empty() && s.back() == ' ') s.pop_back();
  while (!s.empty() && s.front() == ' ') s.erase(s.begin());
  return s;
}
// 「けらばの腕木：45×105、妻の壁芯から外へ 455／内へ 910、留め付け 未入力（4 本）」 without the items not given: what is given stays on
// the paper. A bracket after the last item is of the whole line. Empty when nothing is left.
std::string withoutOpenItems(const std::string& s) {
  static const std::string colon = "：", comma = "、", bracket = "（", shut = "）", notGiven = " 未入力";
  const auto head = s.find(colon);
  if (head == std::string::npos || s.find(notGiven) == std::string::npos || head > s.find(comma)) return s;
  std::vector<std::string> items;
  int depth = 0;
  std::size_t from = head + colon.size();
  for (std::size_t i = from; i <= s.size();) {
    if (i == s.size() || (depth == 0 && s.compare(i, comma.size(), comma) == 0)) {
      items.push_back(s.substr(from, i - from));
      from = i + comma.size();
      if (i == s.size()) break;
      i = from;
      continue;
    }
    if (s.compare(i, bracket.size(), bracket) == 0) ++depth;
    if (s.compare(i, shut.size(), shut) == 0) depth = std::max(0, depth - 1);
    const auto c = static_cast<unsigned char>(s[i]);
    i += c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
  }
  std::string out, tail;
  for (const std::string& item : items) {
    const auto open = item.find(notGiven);
    if (open == std::string::npos) {
      out += (out.empty() ? "" : comma) + item;
      continue;
    }
    const std::string after = item.substr(open + notGiven.size());
    if (after.rfind(bracket, 0) == 0) tail = after;
    else if (!after.empty()) return s;  // not a plain item: left to the other rules
  }
  return out.empty() ? std::string() : s.substr(0, head + colon.size()) + out + tail;
}
}  // namespace

void plainNotes(const doc::Document& document, const ViewSpec& spec, const std::vector<std::string>& sections, View& view) {
  std::vector<std::string> kept;
  const auto leave = [&](const std::string& words) {
    if (std::find(view.leftOutWords.begin(), view.leftOutWords.end(), words) == view.leftOutWords.end()) view.leftOutWords.push_back(words);
  };
  for (const std::string& note : view.calculationNotes) {
    std::string stays;
    bool rest = false;  // what follows a first sentence that is for the check goes with it
    for (const std::string& whole : sentencesOf(note)) {
      if (whole.empty()) continue;
      const std::string sentence = trimmedWords(withoutOpenItems(withoutCheckBrackets(whole)));
      if (rest || sentence.empty() || forTheCheckOnly(sentence)) {
        rest = rest || stays.empty();
        leave(whole + "。");
        continue;
      }
      if (sentence != whole) leave(whole + "。");
      stays += (stays.empty() ? "" : "。") + sentence;
    }
    if (!stays.empty()) kept.push_back(std::move(stays));
  }
  for (const std::string& note : view.notes) leave(note);
  view.notes.clear();
  std::vector<std::string> lines = sections;
  if (spec.bracingFloor.empty()) lines.push_back(datumApartWords(document));
  lines.erase(std::remove(lines.begin(), lines.end(), std::string()), lines.end());
  lines.insert(lines.end(), kept.begin(), kept.end());
  view.calculationNotes.clear();
  if (lines.empty()) return;
  if (spec.bracingFloor.empty()) view.calculationNotes.push_back(kUnlessTold);
  for (std::string& line : lines) view.calculationNotes.push_back(std::move(line));
}

namespace {
// One sentence; short ones with a value open keep it as 未定.
std::string paperSentence(const std::string& sentence, std::vector<std::string>& left) {
  std::string out = trimmedWords(withoutCheckBrackets(sentence));
  const bool open = out.find("未入力") != std::string::npos;
  replaceEach(out, "は 未入力", "は 未定"), replaceEach(out, "未入力", "未定");
  if (forTheCheckOnly(out) || out.rfind("注意：", 0) == 0 || out.rfind("未定：", 0) == 0 || (open && out.size() > 120)) out.clear();
  if (out != trimmedWords(sentence)) left.push_back(sentence + "。");
  return out;
}
void addOnce(std::vector<std::string>& to, const std::vector<std::string>& from) {
  for (const std::string& s : from)
    if (std::find(to.begin(), to.end(), s) == to.end()) to.push_back(s);
}
// A name or a value in a figure: it has its leader, so it is never taken away whole unless it was a bracket only.
std::string paperName(const std::string& words, std::vector<std::string>& left) {
  std::string out = withoutCheckBrackets(words);
  replaceEach(out, "未入力", "未定");
  if (out == words) return words;
  out = trimmedWords(out);
  left.push_back(words);
  return out;
}
}  // namespace

std::string paperWords(const std::string& words, std::vector<std::string>& left) {
  std::string out;
  bool rest = false;
  for (const std::string& sentence : sentencesOf(words)) {
    if (sentence.empty()) continue;
    const std::string kept = rest ? std::string() : paperSentence(sentence, left);
    rest = rest || (out.empty() && kept.empty());
    if (!kept.empty()) out += (out.empty() ? "" : "。") + kept;
  }
  return out;
}

bool detailPaper(const std::string& title) { return title.rfind("構造詳細図", 0) == 0 || title.rfind(doc::kPartialDetailTitle, 0) == 0; }

void plainDetail(View& view) {
  std::vector<std::string> left, kept;
  for (const std::string& note : view.calculationNotes)
    if (std::string words = paperWords(note, left); !words.empty()) kept.push_back(std::move(words));
  view.calculationNotes = std::move(kept);
  for (const std::string& note : view.notes) left.push_back(note);
  view.notes.clear();
  // (a bracket broken over two lines is one: the lines are put together first)
  for (std::size_t k = 0; k + 1 < view.items.size(); ++k) {
    Item& first = view.items[k];
    if (first.kind != Item::Kind::Text || first.points.empty()) continue;
    const auto open = [](const std::string& t) { return t.rfind("（") != std::string::npos && (t.rfind("）") == std::string::npos || t.rfind("）") < t.rfind("（")); };
    while (open(first.text) && k + 1 < view.items.size()) {
      Item& next = view.items[k + 1];
      if (next.kind != Item::Kind::Text || next.points.empty() || std::abs(next.points[0].X() - first.points[0].X()) > 1.0) break;
      if (!forTheCheckOnly(first.text.substr(first.text.rfind("（")) + next.text)) break;
      first.text += next.text;
      view.items.erase(view.items.begin() + static_cast<std::ptrdiff_t>(k) + 1);
    }
  }
  for (Item& i : view.items)
    if (i.kind == Item::Kind::Text) i.text = paperName(i.text, left);
  view.items.erase(std::remove_if(view.items.begin(), view.items.end(), [](const Item& i) { return i.kind == Item::Kind::Text && i.text.empty(); }), view.items.end());
  for (auto& m : view.members) m.text = paperName(m.text, left);
  for (auto& d : view.dimensions) d.text = paperName(d.text, left);
  addOnce(view.leftOutWords, left);
}

void plainDetail(Table& table) {
  std::vector<std::string> left, kept;
  for (const std::string& note : table.notes)
    if (std::string words = paperWords(note, left); !words.empty()) kept.push_back(std::move(words));
  table.notes = std::move(kept);
  for (auto& row : table.rows) {
    std::string open;
    for (std::string& cell : row) {
      const std::string was = cell;
      std::vector<std::string> here;
      if (auto said = sentencesOf(cell); said.size() > 1) {  // 「種類・寸法。未入力：首」: the second is for the check
        const auto asks = [](const std::string& s) { return s.rfind("未入力：", 0) == 0 || s.rfind("要確認：", 0) == 0; };
        std::string rest;
        for (const std::string& s : said)
          if (asks(s)) here.push_back(s);
          else rest += (rest.empty() ? "" : "。") + s;
        if (!here.empty() && !rest.empty()) cell = rest;
      }
      cell = paperName(cell, here);
      if (!here.empty()) open += (open.empty() ? "" : "、") + was;
      if (cell.empty() && !was.empty()) cell = "未定";
    }
    if (!open.empty()) left.push_back((row.empty() ? std::string() : row[0] + (row.size() > 2 ? " " + row[1] : std::string()) + "：") + open);
  }
  if (const auto at = std::find(table.headers.begin(), table.headers.end(), "状態"); at != table.headers.end())
    for (auto& row : table.rows)  // what is to be looked into is the check's; 規定外 stays
      if (const auto c = static_cast<std::size_t>(at - table.headers.begin()); c < row.size() && row[c] == "要確認") {
        left.push_back((row.empty() ? std::string() : row[0] + "：") + (row.size() > 1 ? row[1] : std::string()) + "：要確認");
        row[c] = "―";
      }
  // 「入力済み」 is the program's word, 「未定」 is said by the content itself: the column stays for what it judges only.
  if (const auto at = std::find(table.headers.begin(), table.headers.end(), "状態"); at != table.headers.end()) {
    const auto c = static_cast<std::size_t>(at - table.headers.begin());
    bool judged = false;
    for (auto& row : table.rows) {
      if (c >= row.size()) continue;
      if (row[c] == "入力済み" || row[c] == "未定") row[c] = "―";
      judged = judged || row[c] != "―";
    }
    if (!judged) {
      table.headers.erase(at);
      for (auto& row : table.rows)
        if (c < row.size()) row.erase(row.begin() + static_cast<std::ptrdiff_t>(c));
    } else {
      table.headers[c] = "判定";
    }
  }
  addOnce(table.leftOutWords, left);
}

double framingDatumZ(const doc::Document& document) {
  std::optional<double> gl;
  for (const doc::FloorLevel& l : document.settings().levels)
    if (doc::isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) gl = l.elevation;
  return gl.value_or(levelDatumZ(document));
}

std::string datumApartWords(const doc::Document& document) {
  const auto& site = document.settings().siteBoundary;
  if (!site || !site->ground || !site->ground->datumZ) return {};
  const double apart = framingDatumZ(document) - *site->ground->datumZ;
  if (std::abs(apart) < 0.5) return "高さは設計GL（±0）から";
  const std::string name = site->ground->datum.empty() ? std::string("敷地の基準点") : site->ground->datum;
  return "高さは設計GL（±0）から。設計GL＝" + name + (apart > 0 ? "＋" : "－") + std::to_string(std::lround(std::abs(apart)));
}

std::string innerStemMark(const doc::Document& document) {
  for (const doc::Object& o : document.objects()) {
    const auto f = o.attributes.find("foundation_plan");
    if (f == o.attributes.end()) continue;
    const auto m = nlohmann::json::parse(f->second, nullptr, false);
    if (!m.is_object() || !m.contains("inputs") || !m.at("inputs").is_object()) continue;
    const auto& in = m.at("inputs");
    const auto size = [&](const char* key) { return in.contains(key) && in.at(key).is_number() ? in.at(key).get<double>() : 0.0; };
    if (size("inner_stem_width") > 0 || size("inner_stem_height") > 0 || (in.value("type", std::string("strip")) == "mat" && size("edge_depth") > 0)) return "F2";
  }
  return {};
}

std::string deepStemMark(const doc::Document& document) { return innerStemMark(document).empty() ? "F2" : "F3"; }

std::vector<ViewSpec> foundationSheets(const doc::Document& document, const ViewSpec& plan) {
  if (plan.framingPreset != "foundation" || !plan.foundationPart.empty()) return {plan};
  bool concrete = false, sill = false;
  for (const doc::Object& o : document.objects()) {
    if (!plan.includeHidden && !document.isVisible(o.id)) continue;
    concrete = concrete || o.attributes.count("foundation_plan") > 0;
    sill = sill || (attribute(o, "kind") == "sill" && attribute(o, "display_only") != "true" && !o.shape.IsNull());
  }
  ViewSpec low = plan, top = plan;
  low.foundationPart = "concrete", low.title = "基礎伏図";
  top.foundationPart = "sill", top.title = "土台伏図";
  if (!sill) return {low};
  if (!concrete) return {top};
  // (the 大引 and the 床束 are read with the 土台 they run between)
  if (!top.tags.empty() && std::find(top.tags.begin(), top.tags.end(), "1階床組") == top.tags.end()) top.tags.push_back("1階床組");
  return {low, top};
}

bool offFoundationPart(const doc::Object& o, const ViewSpec& spec) {
  if (spec.foundationPart.empty()) return false;
  static const std::set<std::string> kTimber = {"sill", "floor_girder", "horizontal_brace", "floor_post"};
  const std::string kind = attribute(o, "kind");
  if (spec.foundationPart == "sill") return !kTimber.count(kind);
  return kTimber.count(kind) > 0 || kind == "joist" || kind == "floor_sheathing" || kind == "blocking";
}

}  // namespace sbr::draw::detail
