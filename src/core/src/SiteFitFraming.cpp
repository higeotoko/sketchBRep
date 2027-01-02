// Lane workset2 (docs/lanes/workset2.md): what the carpenter and the site's manager would stop at when the frame is put up as it
// is drawn: a post that does not reach the beam running on over it, a 間柱 or a まぐさ with nothing at its end, a rafter with a
// support left out, a hatch in the ceiling under a beam, the edge of a stair's hole with nothing to stop a fall. Found from the
// model alone, for any house; for the construction set's sheets and its 「着工前に確かめる事」. See SiteFit.h.
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <set>

#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Vertex.hxx>
#include <nlohmann/json.hpp>

#include "ThicknessText.h"
#include "sbr/doc/Counted.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoughOpening.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/SlopedCeiling.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string whole(double v) { return std::to_string(std::llround(v)); }

const std::map<std::string, std::string>& names() {
  static const std::map<std::string, std::string> kNames = {
      {"floor_beam", "床梁"}, {"rim_beam", "胴差"}, {"eave_beam", "桁"}, {"roof_beam", "小屋梁"}, {"ridge", "棟木"}, {"purlin", "母屋"},
      {"rafter_hanger", "垂木掛け"}, {"lintel", "まぐさ"}, {"window_sill", "窓台"}, {"floor_girder", "大引"}, {"sill", "土台"}};
  return kNames;
}

struct Member {
  const Object* o = nullptr;
  std::string kind;
  double lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
  int way() const { return hi[0] - lo[0] >= hi[1] - lo[1] ? 0 : 1; }  // the plan axis it runs along
  double mid(int axis) const { return (lo[axis] + hi[axis]) / 2; }
  bool post() const { return kind == "column" || kind == "through_column"; }
  bool over(double x, double y, double by = 2.0) const { return x > lo[0] - by && x < hi[0] + by && y > lo[1] - by && y < hi[1] + by; }
};
using Members = std::vector<Member>;

// Things of one kind told in one line: how many, and the first few places.
struct Group {
  std::vector<ObjectId> ids;
  std::vector<gp_Pnt> at;
  double least = 1e300, most = -1e300;
  void add(const Object& o, const gp_Pnt& p, double v = 0) {
    ids.push_back(o.id), at.push_back(p);
    least = std::min(least, v), most = std::max(most, v);
  }
  std::string count() const { return std::to_string(ids.size()); }
  std::string range() const { return whole(least) + (most - least > 1.0 ? "〜" + whole(most) : ""); }
  std::string places(const Document& document) const {
    std::vector<std::string> each;
    for (const gp_Pnt& p : at)
      if (const std::string w = gridPlace(document, p); !w.empty() && std::find(each.begin(), each.end(), w) == each.end()) each.push_back(w);
    std::string out;
    for (std::size_t k = 0; k < each.size() && k < 6; ++k) out += (k ? "、" : "") + each[k];  // (a place has a 「・」 of its own)
    return out + (each.size() > 6 ? " ほか" : "");
  }
};
void tell(std::vector<SiteFit>& out, const char* kind, const Group& g, std::string text, std::string todo) {
  SiteFit f;
  f.kind = kind, f.at = g.at.front(), f.text = std::move(text), f.todo = std::move(todo), f.ids = g.ids;
  f.elsewhere = f.workOnly = true;  // the construction set's sheets only, and no row of stage 3's list
  out.push_back(std::move(f));
}

// The underside (or the top) of a timber that slopes along one plan axis, at `t` along it: from its corners in each half.
struct Slope {
  double t0 = 0, z0 = 1e300, t1 = 0, z1 = 1e300;
  double at(double t) const { return std::abs(t1 - t0) < 1.0 ? z0 : z0 + (z1 - z0) * (t - t0) / (t1 - t0); }
};
Slope undersideOf(const Document& document, const Member& m) {
  Slope u;
  const int along = m.way();
  for (TopExp_Explorer e(document.worldShape(*m.o), TopAbs_VERTEX); e.More(); e.Next()) {
    const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(e.Current()));
    const double t = p.Coord(along + 1);
    if (t < m.mid(along) ? p.Z() < u.z0 : p.Z() < u.z1) (t < m.mid(along) ? u.t0 : u.t1) = t, (t < m.mid(along) ? u.z0 : u.z1) = p.Z();
  }
  return u;
}

// --- a post cut to the deeper beam whose end it takes: the beam running on over it is in the air there ---
void postFits(const Document& document, const Members& members, std::vector<SiteFit>& out) {
  static const std::set<std::string> kBeams = {"floor_beam", "rim_beam", "eave_beam", "roof_beam"};
  constexpr double kOn = 70.0, kFar = 150.0;  // past the post's middle on both sides; farther up: carried by what is between
  std::map<std::pair<std::string, std::string>, Group> groups;  // what runs on, what ends there
  std::map<std::pair<std::string, std::string>, std::set<ObjectId>> beams;
  for (const Member& c : members) {
    if (!c.post()) continue;
    const double x = c.mid(0), y = c.mid(1);
    const Member *on = nullptr, *ends = nullptr;
    bool carried = false;
    double gap = 0;
    for (const Member& m : members) {
      if (!kBeams.count(m.kind) || !m.over(x, y)) continue;
      const int w = m.way();
      const double t = w == 0 ? x : y, up = m.lo[2] - c.hi[2];
      if (m.lo[w] < t - kOn && m.hi[w] > t + kOn) {
        carried = carried || (up < 5.0 && m.hi[2] > c.hi[2] - 5.0);
        if (up >= 5.0 && up <= kFar && (!on || up < gap)) on = &m, gap = up;
      } else if (std::abs(up) < 5.0) {
        ends = &m;
      }
    }
    if (!on || !ends || carried) continue;
    groups[{on->kind, ends->kind}].add(*c.o, gp_Pnt(x, y, c.hi[2]), gap);  // (at its head: of the sheet its beam is on)
    beams[{on->kind, ends->kind}].insert(on->o->id);
  }
  for (const auto& [key, g] : groups) {
    tell(out, "column_short", g,
         "柱 " + g.count() + " 本（" + g.places(document) + "）の上端が、上を通る" + names().at(key.first) + "の下端に " + g.range() + " mm 届いていない（端が載る" + names().at(key.second) +
             "の下端で切っている）",
         "通る材を受けるかを決めます：材のせいを揃えるか、柱を通る材まで延ばして深い梁を柱へ差すか、隙間に飼木を入れます");
    out.back().ids.insert(out.back().ids.end(), beams[key].begin(), beams[key].end());
  }
}

// --- a 間柱 with nothing over it to be fixed to ---
void studTopFits(const Document& document, const Members& members, std::vector<SiteFit>& out) {
  static const std::set<std::string> kLevel = {"sill", "floor_girder", "floor_beam", "rim_beam", "eave_beam", "roof_beam", "lintel", "window_sill", "ridge", "purlin", "rafter_hanger", "joist"};
  constexpr double kFar = 150.0;  // nearer: stud_short tells it
  std::map<std::string, Slope> slopes;
  Group g;
  for (const Member& s : members) {
    if (s.kind != "stud" || s.hi[2] - s.lo[2] < 150.0) continue;
    const double x = s.mid(0), y = s.mid(1), top = s.hi[2];
    const bool held = std::any_of(members.begin(), members.end(), [&](const Member& m) {
      if (&m == &s || !m.over(x, y, 30.0) || m.hi[2] < top - 5.0) return false;
      if (kLevel.count(m.kind)) return m.lo[2] < top + kFar;
      if (m.kind == "hip_rafter" || m.kind == "valley_rafter") return m.lo[2] < top + kFar;  // (it crosses the plan: by its box)
      if (m.kind != "rafter" && m.kind != "sloped_beam") return false;
      auto it = slopes.find(m.o->id);
      if (it == slopes.end()) it = slopes.emplace(m.o->id, undersideOf(document, m)).first;
      return it->second.at(m.way() == 0 ? x : y) < top + kFar;
    });
    if (!held) g.add(*s.o, gp_Pnt(x, y, s.lo[2]));
  }
  if (!g.ids.empty())
    tell(out, "stud_no_top", g, "間柱 " + g.count() + " 本（" + g.places(document) + "）の上に、上端を留める横の材（梁・頭つなぎ）が無い",
         "壁の上に梁か頭つなぎを入れるか、間柱を上の材まで延ばします");
}

// --- a まぐさ or 窓台 whose end is on no post and no 間柱 ---
void openingEndFits(const Document& document, const Members& members, std::vector<SiteFit>& out) {
  std::map<std::string, Group> groups;
  for (const Member& m : members) {
    if (m.kind != "lintel" && m.kind != "window_sill") continue;
    const int w = m.way(), across = 1 - w;
    const double c = m.mid(across), z = m.mid(2);
    int loose = 0;
    for (const double e : {m.lo[w], m.hi[w]})
      loose += std::none_of(members.begin(), members.end(), [&](const Member& p) {
        return (p.post() || p.kind == "stud") && p.lo[2] < z + 5.0 && p.hi[2] > m.lo[2] - 5.0 && c > p.lo[across] - 30.0 && c < p.hi[across] + 30.0 && e > p.lo[w] - 30.0 && e < p.hi[w] + 30.0;
      });
    if (loose) groups[m.kind].add(*m.o, gp_Pnt(m.mid(0), m.mid(1), z - 1500.0), m.hi[w] - m.lo[w]);
  }
  for (const auto& [kind, g] : groups)
    tell(out, "opening_no_post", g, names().at(kind) + " " + g.count() + " 本（" + g.places(document) + "、長さ " + g.range() + " mm）の端に、受ける柱も" + (kind == "lintel" ? "まぐさ受け" : "窓台受け") + "も無い",
         "開口の両脇に柱か" + std::string(kind == "lintel" ? "まぐさ受け" : "窓台受け") + "を立てます");
}

// --- a window's or a door's frame with less room than it asks for (lane roughopen1) ---
void openingRoomFits(const Document& document, std::vector<SiteFit>& out) {
  Group g;
  std::set<ObjectId> parts;
  std::string narrow;
  double head = 0, foot = 0;
  int sides = 0;
  for (const OpeningShort& f : shortOpenings(document)) {
    const Object* wall = document.find(f.host);
    if (!wall) continue;
    g.add(*wall, f.at);
    parts.insert(f.ids.begin(), f.ids.end());
    head = std::max(head, f.head), foot = std::max(foot, f.foot);
    if (f.sides > 0 || f.shift != 0) ++sides;
    if (f.sides > 0 && narrow.empty()) narrow = widthThatFits(f.between, f.rough);
  }
  if (g.ids.empty()) return;
  std::string what;
  const auto say = [&](const std::string& t) { what += (what.empty() ? "" : "、") + t; };
  if (head > 0) say("まぐさまで最大 " + whole(head) + " mm");
  if (foot > 0) say("窓台まで最大 " + whole(foot) + " mm");
  if (sides) say("脇の柱の間が " + std::to_string(sides) + " か所で");
  tell(out, "opening_frame_room", g, "窓・戸 " + g.count() + " か所（" + g.places(document) + "）で、枠の外形とすき間に対して、" + what + "足りない",
       "木造架構を作り直すと、動かせる材は枠の外に置かれます。手で決めた材は手で動かし、通り芯の柱の間に入らない窓は幅を選び直します" + (narrow.empty() ? "" : "（" + narrow + "）"));
  out.back().ids.insert(out.back().ids.end(), parts.begin(), parts.end());
}

// --- a short timber held at one end only, by the side of a post it cannot go on through ---
void stubFits(const Document& document, const Members& members, std::vector<SiteFit>& out) {
  static const std::set<std::string> kKinds = {"eave_beam", "rim_beam", "roof_beam", "floor_beam"};
  std::map<std::string, Group> groups;
  for (const Member& m : members) {
    if (!kKinds.count(m.kind)) continue;
    const int w = m.way(), across = 1 - w;
    const double length = m.hi[w] - m.lo[w], c = m.mid(across);
    if (length > 1000.0) continue;
    // What holds an end up: a post, or a level timber across it at its height or under it. (A 登り梁 or a rafter lies on it.)
    const auto held = [&](double e, bool through) {
      return std::any_of(members.begin(), members.end(), [&](const Member& p) {
        if (&p == &m || c < p.lo[across] - 5.0 || c > p.hi[across] + 5.0 || e < p.lo[w] - 90.0 || e > p.hi[w] + 90.0) return false;
        if (p.post()) return p.lo[2] < m.lo[2] + 5.0 && p.hi[2] > m.lo[2] - 5.0 && (!through || p.kind == "through_column");
        return !through && kKinds.count(p.kind) > 0 && p.way() != w && p.lo[2] < m.lo[2] + 5.0 && p.hi[2] > m.lo[2] - 5.0;
      });
    };
    const bool a = held(m.lo[w], false), b = held(m.hi[w], false);
    if (a != b && held(a ? m.lo[w] : m.hi[w], true)) groups[m.kind].add(*m.o, gp_Pnt(m.mid(0), m.mid(1), m.lo[2]), length);
  }
  for (const auto& [kind, g] : groups)
    tell(out, "stub_beam", g, "通し柱の横から持ち出す短い" + names().at(kind) + " " + g.count() + " 本（" + g.places(document) + "、長さ " + g.range() + " mm）は、柱の側だけで支えていて、ほぞだけでは持たない",
         "柱の上か内側から 1 本で持ち出すか、受ける金物・腕木を決めます");
}

// --- a rafter with a support left out: one span much longer than the house's others ---
void rafterSpans(const Document& document, const Members& members, std::vector<SiteFit>& out) {
  static const std::set<std::string> kCarry = {"eave_beam", "roof_beam", "rim_beam", "floor_beam", "ridge", "purlin", "rafter_hanger", "hip_rafter", "valley_rafter"};
  struct Span {
    const Member* m;
    double from, to;
  };
  std::map<std::string, std::vector<Span>> roofs;  // the 下屋's apart
  for (const Member& m : members) {
    if (m.kind != "rafter") continue;
    const int w = m.way(), across = 1 - w;
    const Slope under = undersideOf(document, m);
    std::vector<double> held;
    for (const Member& c : members) {
      if (!kCarry.count(c.kind) || m.mid(across) < c.lo[across] - 2.0 || m.mid(across) > c.hi[across] + 2.0) continue;
      if (c.kind == "hip_rafter" || c.kind == "valley_rafter" || c.way() == w) continue;
      const double t = c.mid(w);
      if (t < m.lo[w] - 60.0 || t > m.hi[w] + 60.0 || std::abs(c.hi[2] - under.at(t)) > 60.0) continue;
      held.push_back(t);
    }
    std::sort(held.begin(), held.end());
    for (std::size_t k = 0; k + 1 < held.size(); ++k)
      if (held[k + 1] - held[k] > 200.0) roofs[attr(*m.o, "roof_zone")].push_back({&m, held[k], held[k + 1]});
  }
  for (const auto& [zone, spans] : roofs) {
    std::map<long long, int> votes;
    for (const Span& s : spans) ++votes[std::llround((s.to - s.from) / 10.0)];
    const auto usual = std::max_element(votes.begin(), votes.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    if (usual->second * 2 < static_cast<int>(spans.size())) continue;  // no usual one
    const double each = static_cast<double>(usual->first) * 10.0;
    Group g;
    for (const Span& s : spans)
      if (s.to - s.from > 1.5 * each) {
        const double t = (s.from + s.to) / 2;
        g.add(*s.m->o, s.m->way() == 0 ? gp_Pnt(t, s.m->mid(1), s.m->lo[2]) : gp_Pnt(s.m->mid(0), t, s.m->lo[2]), s.to - s.from);
      }
    if (!g.ids.empty())
      tell(out, "rafter_span", g, "垂木 " + g.count() + " 本（" + g.places(document) + "）の、受ける材の間が " + g.range() + " mm あり、ほかの所（" + whole(each) + " mm）より長い（間の母屋が抜けている）",
           "間に母屋と小屋束を足すか、その間で足りる垂木の断面を設計で決めます");
  }
}

// --- the 小屋梁 of a 下屋 higher than the 胴差 it goes into ---
void receiverFits(const Document& document, const Members& members, std::vector<SiteFit>& out) {
  std::map<std::pair<std::string, std::string>, Group> groups;
  for (const Member& m : members) {
    if (m.kind != "roof_beam") continue;
    const int w = m.way(), across = 1 - w;
    for (const Member& r : members) {
      if ((r.kind != "rim_beam" && r.kind != "floor_beam") || r.way() == w || m.mid(across) < r.lo[across] || m.mid(across) > r.hi[across]) continue;
      const bool low = std::abs(m.lo[w] - r.hi[w]) < 70.0 || std::abs(m.lo[w] - r.mid(w)) < 5.0, high = std::abs(m.hi[w] - r.lo[w]) < 70.0 || std::abs(m.hi[w] - r.mid(w)) < 5.0;
      const double over = m.hi[2] - r.hi[2];
      if ((!low && !high) || over < 2.0 || m.lo[2] > r.hi[2] - 20.0) continue;
      const double t = low ? m.lo[w] : m.hi[w];
      groups[{m.kind, r.kind}].add(*m.o, w == 0 ? gp_Pnt(t, m.mid(1), m.lo[2]) : gp_Pnt(m.mid(0), t, m.lo[2]), over);
      break;
    }
  }
  for (const auto& [key, g] : groups)
    tell(out, "beam_over_receiver", g, names().at(key.first) + " " + g.count() + " 本（" + g.places(document) + "）の天端が、差し込む" + names().at(key.second) + "の天端より " + g.range() + " mm 高い",
         names().at(key.first) + "を下げるか、" + names().at(key.second) + "のせいを上げるか、高さの違う仕口（金物）を決めます");
}

// --- the hatch in the ceiling with a beam right over it ---
double hatchSize(const std::string& note) {  // 「450×450」; none given: the usual smallest
  const auto at = note.find("×");
  std::size_t from = at == std::string::npos ? 0 : at;
  while (from > 0 && std::isdigit(static_cast<unsigned char>(note[from - 1]))) --from;
  const double v = at == std::string::npos || from == at || at - from > 4 ? 0.0 : std::stod(note.substr(from, at - from));
  return v >= 300.0 && v <= 1200.0 ? v : 450.0;
}
void ceilingHatchFits(const Document& document, const Members& members, std::vector<SiteFit>& out) {
  static const std::set<std::string> kBeams = {"floor_beam", "rim_beam", "eave_beam", "roof_beam"};
  constexpr double kBody = 400.0;  // what has to be left open for a person; the drawing's guide, not a law's
  for (const auto& d : Modeler::devicesIn(document)) {
    if (d.kind != "ceiling_hatch") continue;
    const double half = hatchSize(d.note) / 2, p[2] = {d.position.X(), d.position.Y()};
    const Member* worst = nullptr;
    double left = 2 * half;
    for (const Member& m : members) {
      if (!kBeams.count(m.kind) || m.lo[2] < d.position.Z() - 20.0 || m.lo[2] > d.position.Z() + 450.0) continue;
      if (m.lo[0] > p[0] + half - 1.0 || m.hi[0] < p[0] - half + 1.0 || m.lo[1] > p[1] + half - 1.0 || m.hi[1] < p[1] - half + 1.0) continue;
      const int across = 1 - m.way();
      const double open = std::max({m.lo[across] - (p[across] - half), p[across] + half - m.hi[across], 0.0});
      if (open < left) left = open, worst = &m;
    }
    if (!worst || left >= std::min(kBody, 2 * half) - 1.0) continue;
    Group g;
    if (const Object* o = document.find(d.id)) g.add(*o, d.position);
    if (g.ids.empty()) continue;
    g.ids.push_back(worst->o->id);
    tell(out, "ceiling_hatch_beam", g, "天井点検口（" + gridPlace(document, d.position) + "）のすぐ上（天井から " + whole(worst->lo[2] - d.position.Z()) + " mm）を" + names().at(worst->kind) + "が通り、開く所が " + whole(left) + " mm しか残らない",
         "天井点検口を、梁と梁の間へずらします");
  }
}

// --- lane workset3 (例題K 洗面脱衣室: a downlight's middle 48 mm from the hatch's edge): both holes are cut in one board ---
void ceilingHatchLights(const Document& document, std::vector<SiteFit>& out) {
  constexpr double kNear = 75.0;  // half a small downlight's hole and the hatch's frame; the drawing's guide, not a maker's or a law's
  const auto devices = Modeler::devicesIn(document);
  for (const auto& hatch : devices) {
    if (hatch.kind != "ceiling_hatch") continue;
    const double half = hatchSize(hatch.note) / 2;
    for (const auto& d : devices) {
      const LightDeviceKind* const kind = lightDeviceKind(d.kind);
      if (!kind || kind->place != "ceiling" || std::abs(d.position.Z() - hatch.position.Z()) > 100.0) continue;
      const double dx = std::abs(d.position.X() - hatch.position.X()) - half, dy = std::abs(d.position.Y() - hatch.position.Y()) - half;
      const double away = std::hypot(std::max(dx, 0.0), std::max(dy, 0.0));
      if (away >= kNear) continue;
      Group g;
      if (const Object* o = document.find(d.id)) g.add(*o, d.position);
      if (g.ids.empty()) continue;
      g.ids.push_back(hatch.id);
      tell(out, "ceiling_hatch_light", g, kind->label + "（" + gridPlace(document, d.position) + "）の芯が、天井点検口の" + (dx < 0 && dy < 0 ? std::string("中にある") : "縁から " + whole(away) + " mm しか離れていない（照明の穴の大きさは品番で確かめる）"),
           "照明か天井点検口をずらします");
    }
  }
}

// --- the edge of a stair's hole in the upper floor with no wall, no rail and no step at it ---
void stairEdgeFits(const Document& document, std::vector<SiteFit>& out) {
  constexpr double kLow = 700.0, kFull = 1100.0, kNear = 200.0, kStep = 50.0, kRun = 600.0;
  std::optional<double> floor;
  for (const FloorLevel& l : document.settings().levels)
    if (floorLevelStorey(l.name) == 2 && (!floor || l.elevation < *floor)) floor = l.elevation;
  if (!floor) return;
  struct Guard {
    double lo[2], hi[2], top;
  };
  std::vector<Guard> guards;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    // a wall, a low one too; a rail or a counter put there as a furnishing
    if ((kind != "wall" && kind != "furnishing") || !document.isVisible(o.id) || o.shape.IsNull()) continue;
    // Not a paper holder, a mirror ... (lane codereview15): one in the middle of an open edge halved it, or left it out.
    if (const auto f = kind == "furnishing" ? furnishingOf(document, o.id) : std::nullopt; f && furnishingSmall(f->spec.kind)) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid() || b.CornerMin().Z() > *floor + kLow || b.CornerMax().Z() < *floor + kLow) continue;
    guards.push_back({{b.CornerMin().X(), b.CornerMin().Y()}, {b.CornerMax().X(), b.CornerMax().Y()}, b.CornerMax().Z() - *floor});
  }
  const auto rooms = Modeler::roomsIn(document);
  const auto inRoom = [&](double x, double y) {
    return std::any_of(rooms.begin(), rooms.end(), [&](const RoomInfo& r) {
      const auto& o = r.innerKnown && r.inner.size() >= 3 ? r.inner : r.centre;
      if (!r.closed || o.size() < 3 || std::abs(r.at.Z() - *floor) > 600.0) return false;
      bool in = false;
      for (std::size_t i = 0, j = o.size() - 1; i < o.size(); j = i++)
        if ((o[i].Y() > y) != (o[j].Y() > y) && x < (o[j].X() - o[i].X()) * (y - o[i].Y()) / (o[j].Y() - o[i].Y()) + o[i].X()) in = !in;
      return in;
    });
  };
  for (const FloorHole& hole : floorHoles(document, "second_floor")) {
    if (!hole.stair) continue;
    // Where the stair comes up: the end of its path.
    const Object* stair = nullptr;
    gp_Pnt2d top;
    for (const Object& o : document.objects()) {
      if (attr(o, "kind") != "stair" || !document.isVisible(o.id)) continue;
      const json spec = json::parse(attr(o, "stair_spec"), nullptr, false);
      if (!spec.is_object() || !spec.contains("path") || !spec.at("path").is_array() || spec.at("path").empty()) continue;
      const json& p = spec.at("path").back();
      if (!p.is_array() || p.size() < 2 || !p[0].is_number() || !p[1].is_number()) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid() || (b.CornerMin().X() + b.CornerMax().X()) / 2 < hole.at[0] || (b.CornerMin().X() + b.CornerMax().X()) / 2 > hole.at[2] ||
          (b.CornerMin().Y() + b.CornerMax().Y()) / 2 < hole.at[1] || (b.CornerMin().Y() + b.CornerMax().Y()) / 2 > hole.at[3])
        continue;
      const gp_Pnt local(p[0].get<double>(), p[1].get<double>(), 0);
      const gp_Pnt at = local.Transformed(document.worldTransform(o));
      stair = &o, top = gp_Pnt2d(at.X(), at.Y());
    }
    if (!stair) continue;
    // The side the stair comes up to: the nearest one to the path's end.
    const double away[4] = {std::abs(top.X() - hole.at[0]), std::abs(top.X() - hole.at[2]), std::abs(top.Y() - hole.at[1]), std::abs(top.Y() - hole.at[3])};
    const int arrives = static_cast<int>(std::min_element(away, away + 4) - away);
    Group g, low;
    double lowest = 1e300;
    for (int side = 0; side < 4; ++side) {
      if (side == arrives) continue;
      const int across = side / 2, along = 1 - across;  // sides 0, 1: at an x, running along y
      const double c = hole.at[across + (side % 2 ? 2 : 0)], out2 = side % 2 ? 1.0 : -1.0;
      double from = 0, run = 0, best = 0, bestAt = 0;
      double lowFrom = 0, lowRun = 0, lowBest = 0, lowAt = 0, lowTop = 1e300;  // lane wronganswer1: a low shelf or a low rail was a guard
      for (double t = hole.at[along] + kStep / 2; t < hole.at[along + 2]; t += kStep) {
        double high = 0;
        for (const Guard& w : guards)
          if (t > w.lo[along] - 1.0 && t < w.hi[along] + 1.0 && c > w.lo[across] - kNear && c < w.hi[across] + kNear) high = std::max(high, w.top);
        const bool guarded = high > 0;
        double q[2];
        q[across] = c + out2 * (kNear + 100.0), q[along] = t;
        const bool room = inRoom(q[0], q[1]);
        if (room && guarded && high < kFull - 1.0) {
          if (lowRun == 0) lowFrom = t - kStep / 2;
          lowRun += kStep, lowTop = std::min(lowTop, high);
          if (lowRun > lowBest) lowBest = lowRun, lowAt = lowFrom + lowRun / 2;
        } else lowRun = 0;
        if (guarded || !room) {
          run = 0;
          continue;
        }
        if (run == 0) from = t - kStep / 2;
        run += kStep;
        if (run > best) best = run, bestAt = from + run / 2;
      }
      if (lowBest >= kRun) low.add(*stair, across == 0 ? gp_Pnt(c, lowAt, *floor) : gp_Pnt(lowAt, c, *floor), lowBest), lowest = std::min(lowest, lowTop);
      if (best < kRun) continue;
      g.add(*stair, across == 0 ? gp_Pnt(c, bestAt, *floor) : gp_Pnt(bestAt, c, *floor), best);
    }
    if (!low.ids.empty())
      tell(out, "stair_edge_open", low, "2 階の階段の開口の縁（" + low.places(document) + "、長さ " + low.range() + " mm）にある手すり・腰壁・家具の高さが、低い所で床から " +
               whole(lowest) + " mm：落ちるのを止めるのに足りるか確かめる（バルコニーの手すりは 1,100 mm 以上、令第126条第1項。室内の開口の縁には法の数値が無い）",
           "手すりか腰壁の高さを決めて、モデルに入れます（棚などの家具は手すりの代わりにしません）");
    if (g.ids.empty()) continue;
    tell(out, "stair_edge_open", g, "2 階の階段の開口の縁（" + g.places(document) + "、長さ " + g.range() + " mm）に、落ちるのを止める手すりも腰壁もモデルに無い",
         "手すりか腰壁の位置・高さ・柱の留め方を決めて、モデルに入れます");
  }
}

// --- 畳 whose thickness is not given ---
void tatamiFits(const Document& document, const Members& members, std::vector<SiteFit>& out) {
  const auto earth = earthFloorsIn(document);
  for (const RoomInfo& room : Modeler::roomsIn(document)) {
    const Object* marker = document.find(room.id);
    if (!marker || !room.closed) continue;
    if (std::any_of(earth.begin(), earth.end(), [&](const EarthFloorShape& e) { return e.room == room.id && e.whole; })) continue;
    const RoomFinish finish = roomFinishOf(*marker);
    if (finish.floor.find("畳") == std::string::npos || givenThickness(finish.floor) > 0) continue;
    const double floor = room.at.Z() + finish.floorOffset.value_or(0.0), base = givenThickness(finish.floorBase);
    std::optional<double> top;
    for (const Member& m : members)
      if ((m.kind == "floor_girder" || m.kind == "floor_beam" || m.kind == "sill" || m.kind == "rim_beam") && m.hi[2] < floor + 1.0 && m.hi[2] > floor - 400.0 && m.over(room.at.X(), room.at.Y(), 1000.0))
        top = std::max(top.value_or(-1e300), m.hi[2]);
    if (!top) continue;
    Group g;
    g.add(*marker, room.at);
    tell(out, "tatami_thickness", g,
         "「" + room.name + "」の畳の厚さが未入力（FL から受ける材の天端まで " + thicknessText(floor - *top) + " mm" +
             (base > 0 ? "、床下地 " + thicknessText(base) + " mm を引くと畳に使えるのは " + thicknessText(std::max(0.0, floor - *top - base)) + " mm" : "") + "）",
         "畳の厚さを決めて床の仕上げに入れ、足りなければこの室の大引・床梁を下げます");
  }
}

// --- a ceiling that follows the 登り梁's underside: no height for its own boards ---
void slopedCeilingFits(const Document& document, std::vector<SiteFit>& out) {
  for (const RoomInfo& room : Modeler::roomsIn(document)) {
    const Object* marker = document.find(room.id);
    if (!marker || !roomFinishOf(*marker).slopedCeiling) continue;
    const auto c = slopedCeilingOfRoom(document, room.id);
    if (!c || !c->underBeams) continue;
    const RoomFinish finish = roomFinishOf(*marker);
    const double board = givenThickness(finish.ceilingBase) + givenThickness(finish.ceiling);
    Group g;
    g.add(*marker, room.at);
    tell(out, "ceiling_at_beams", g,
         "「" + room.name + "」の勾配天井の高さは登り梁の下端と同じで、天井の下地と板" + (board > 0 ? "（" + thicknessText(board) + " mm 以上）" : "") + "の厚さが入っていない（張るとその分低くなる）",
         "天井の高さを下地と板の厚さだけ下げて書き直すか、登り梁の間に張って梁を見せるかを決めます");
  }
}

// --- the roof's 充填断熱 with no layer to go into ---
void insulationLayerFits(const Document& document, std::vector<SiteFit>& out) {
  for (const InsulationDepthIssue& i : insulationDepthIssues(document)) {
    if (!i.layer.empty() || i.part != "屋根") continue;
    Group g;
    std::string which;
    for (const ObjectId& id : i.ids)
      if (const Object* o = document.find(id)) {
        const Bnd_Box b = document.worldBounds(*o);
        if (b.IsVoid()) continue;
        g.add(*o, gp_Pnt((b.CornerMin().XYZ() + b.CornerMax().XYZ()) / 2));
        if (!o->name.empty()) which += (which.empty() ? "" : "・") + o->name;
      }
    if (g.ids.empty()) continue;
    tell(out, "insulation_no_layer", g, "屋根" + (which.empty() ? std::string() : "（" + which + "）") + "の充填断熱「" + i.insulation + "」を入れる層（垂木の間など）が、屋根の構成に無い",
         "登り梁の間に入れるか野地の上に張るかを決めて、屋根の構成（層）に書きます");
  }
}
}  // namespace

void siteFitsOfTheFraming(const Document& document, std::vector<SiteFit>& out) {
  static const std::set<std::string> kKinds = {"stud", "column", "through_column", "sill", "floor_girder", "joist", "floor_beam", "rim_beam", "eave_beam", "roof_beam", "ridge", "purlin",
                                               "rafter", "lintel", "window_sill", "hip_rafter", "valley_rafter", "rafter_hanger", "sloped_beam"};
  Members members;
  for (const Object& o : document.objects()) {
    Member m{&o, attr(o, "kind")};
    if (!kKinds.count(m.kind) || o.shape.IsNull() || !counted(document, o) || attr(o, "display_only") == "true") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    for (int k = 0; k < 3; ++k) m.lo[k] = b.CornerMin().Coord(k + 1), m.hi[k] = b.CornerMax().Coord(k + 1);
    members.push_back(std::move(m));
  }
  if (!members.empty()) {
    postFits(document, members, out);
    studTopFits(document, members, out);
    openingEndFits(document, members, out);
    openingRoomFits(document, out);
    stubFits(document, members, out);
    rafterSpans(document, members, out);
    receiverFits(document, members, out);
    ceilingHatchFits(document, members, out);
    tatamiFits(document, members, out);
  }
  ceilingHatchLights(document, out);
  stairEdgeFits(document, out);
  slopedCeilingFits(document, out);
  insulationLayerFits(document, out);
}
}  // namespace sbr::doc
