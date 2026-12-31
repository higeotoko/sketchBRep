#include "sbr/doc/JointDetails.h"
#include "sbr/doc/OtherColumns.h"  // lane housefix2

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Vertex.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "JointFigures.h"
#include "sbr/doc/StandardSpecs.h"
#include "PrecutTables.h"

namespace sbr::doc {
namespace {

using json = nlohmann::json;

struct Section {
  double w = 0, d = 0;
};

// "120×240" (width × depth, as the take-off writes it).
std::optional<Section> parseSection(const std::string& text) {
  const std::string times = "×";
  const auto at = text.find(times);
  if (at == std::string::npos) return std::nullopt;
  char* end = nullptr;
  const double w = std::strtod(text.c_str(), &end);
  const double d = std::strtod(text.c_str() + at + times.size(), &end);
  if (!(w > 0 && d > 0)) return std::nullopt;
  return Section{w, d};
}

std::string joinMarks(const std::map<std::string, int>& marks) {
  std::string s;
  for (const auto& [mark, n] : marks) s += (s.empty() ? "" : "、") + mark + " " + std::to_string(n);
  return s;
}

// How steep a timber lies: its longest edge's rise over its run.
double slopeOf(const TopoDS_Shape& shape) {
  double longest = 0, slope = 0;
  for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
    TopoDS_Vertex a, b;
    TopExp::Vertices(TopoDS::Edge(e.Current()), a, b);
    if (a.IsNull() || b.IsNull()) continue;
    const gp_Vec v(BRep_Tool::Pnt(a), BRep_Tool::Pnt(b));
    if (v.Magnitude() <= longest) continue;
    longest = v.Magnitude();
    const double run = std::hypot(v.X(), v.Y());
    slope = run > 1 ? std::abs(v.Z()) / run : 0;
  }
  return slope;
}

// The 小屋組's members: their sizes and counts, the rafters' slope, the 火打梁's place.
void readRoof(const Document& document, const std::map<std::string, std::map<std::pair<double, double>, int>>& sizes, JointFigureInput& in) {
  const auto usual = [&](std::initializer_list<const char*> roles) {
    JointFigureInput::Member m;
    for (const char* role : roles) {
      const auto it = sizes.find(role);
      if (it == sizes.end()) continue;
      int most = 0;
      for (const auto& [size, n] : it->second) {
        if (n > most) most = n, m.w = size.first, m.d = size.second;
        m.count += n;
      }
      if (m.count > 0) break;
    }
    return m;
  };
  in.rafter = usual({"rafter"}), in.eave = usual({"eave_beam"}), in.purlin = usual({"purlin"}), in.ridge = usual({"ridge"}), in.roofPost = usual({"roof_post"});
  in.roofBeam = usual({"roof_beam", "eave_beam"}), in.cornerBrace = usual({"horizontal_brace"}), in.cornerBrace.count = 0;
  std::map<int, int> slopes;
  std::map<int, std::pair<int, double>> runs;  // to 5 mm: how many, their sum
  std::vector<std::array<double, 6>> beams, corners;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || o.shape.IsNull()) continue;
    const std::string& k = kind->second;
    if (k == "rafter") ++slopes[static_cast<int>(std::lround(slopeOf(document.worldShape(o)) * 200))];
    const bool corner = k == "horizontal_brace" && o.layer.find("床組") == std::string::npos;
    if (!corner && k != "eave_beam" && k != "roof_beam" && k != "rim_beam" && k != "floor_beam") continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    std::array<double, 6> b{};
    box.Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    (corner ? corners : beams).push_back(b);
  }
  for (const auto& [slope, n] : slopes)
    if (n > in.slopeAlike) in.slopeAlike = n, in.roofSlope = slope / 200.0;
  // A 火打梁's middle is half its run from each beam's middle line.
  for (const auto& c : corners) {
    const double x = (c[0] + c[3]) / 2, y = (c[1] + c[4]) / 2;
    double nearX = 1e9, nearY = 1e9;
    for (const auto& b : beams) {
      if (b[5] < c[2] - 1 || b[2] > c[5] + 1) continue;
      const bool alongX = b[3] - b[0] > b[4] - b[1];
      if (alongX && b[3] > c[0] && b[0] < c[3]) nearY = std::min(nearY, std::abs((b[1] + b[4]) / 2 - y));
      if (!alongX && b[4] > c[1] && b[1] < c[4]) nearX = std::min(nearX, std::abs((b[0] + b[3]) / 2 - x));
    }
    ++in.cornerBrace.count;
    if (nearX < 1000 && std::abs(nearX - nearY) < 30) {
      auto& [n, sum] = runs[static_cast<int>(std::lround((nearX + nearY) / 5))];
      ++n, sum += nearX + nearY;
    }
  }
  int alike = 0;
  for (const auto& [run, n] : runs)
    if (n.first > alike) alike = n.first, in.cornerRun = n.second / n.first;
}

// docs/lanes/codereview17.md: a house with two foundations or more: the figures of the columns' feet are of the first; what is another in
// the others (what these figures draw: the stem, its bars, the concrete's strength). Empty when they are all alike.
std::string otherFoundationsNote(const std::vector<std::pair<std::string, json>>& all) {
  if (all.size() < 2) return {};
  const auto figureOf = [](const json& j) {
    char b[32];
    std::snprintf(b, sizeof b, "%g", j.get<double>());
    return std::string(b);
  };
  using Facts = std::vector<std::pair<std::string, std::string>>;
  const auto factsOf = [&](const json& in) {
    const bool mat = in.value("type", std::string("strip")) == "mat";
    const json r = in.contains("rebar") && in.at("rebar").is_object() ? in.at("rebar") : json::object();
    const auto bar = [&](const char* key) {
      if (!r.contains(key) || !r.at(key).is_object() || r.at(key).value("bar", std::string()).empty()) return std::string("未入力");
      const json& b = r.at(key);
      std::string s = b.at("bar").get<std::string>();
      if (b.contains("pitch") && b.at("pitch").is_number()) s += "@" + figureOf(b.at("pitch"));
      else s = std::to_string(std::max(1, b.contains("count") && b.at("count").is_number() ? b.at("count").get<int>() : 1)) + "-" + s;
      return s + (b.value("hook", false) ? "（フック付き）" : "");
    };
    const auto number = [&](const json& from, const char* key, const std::string& none) { return from.contains(key) && from.at(key).is_number() ? figureOf(from.at(key)) : none; };
    return Facts{{"種類", mat ? "べた基礎" : "布基礎"},
                 {"立上りの幅", number(in, "stem_width", "150")},
                 {"立上りの高さ", number(in, "stem_height", mat ? "400" : "600")},
                 {"上端主筋", bar("top")},
                 {"腹筋", bar("web")},
                 {"縦筋", bar("vertical")},
                 {"下端主筋", bar("bottom")},
                 {"立上りのかぶり", number(r, "cover_stem", "未入力")},
                 {"Fc", number(r, "concrete_fc", "未入力")}};
  };
  const Facts drawn = factsOf(all[0].second);
  const auto nameOf = [&](std::size_t k) {
    const std::string& name = all[k].first;
    const bool alone = !name.empty() && std::count_if(all.begin(), all.end(), [&](const auto& a) { return a.first == name; }) == 1;
    return alone ? "「" + name + "」" : std::to_string(k + 1) + " つ目の基礎";
  };
  std::string others;
  for (std::size_t k = 1; k < all.size(); ++k) {
    const Facts facts = factsOf(all[k].second);
    std::string differs;
    for (std::size_t i = 0; i < facts.size(); ++i)
      if (facts[i].second != drawn[i].second) differs += (differs.empty() ? "" : "・") + facts[i].first + " " + facts[i].second + "（図は " + drawn[i].second + "）";
    if (!differs.empty()) others += nameOf(k) + "は、" + differs + "。";
  }
  return others.empty() ? std::string() : "基礎が " + std::to_string(all.size()) + " つあり、柱脚の図は" + nameOf(0) + "で描いている。違う所：" + others;
}
}  // namespace

std::vector<draw::View> jointDetailViews(const Document& document) {
  // What the frame holds: hardware parts by kind, members' sections by role, the sill joints' offset.
  static const std::set<std::string> hardwareKinds{"anchor_bolt", "beam_end_plate", "brace_plate", "column_connection",
                                                   "floor_post", "joint"};
  std::map<std::string, int> counts;
  int sillJoints = 0;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || !hardwareKinds.count(kind->second)) continue;
    ++counts[kind->second];
    const auto key = o.attributes.find("frame_key");
    if (kind->second == "joint" && key != o.attributes.end() && key->second.rfind("sill/", 0) == 0) ++sillJoints;
  }
  if (counts.empty()) return {};
  std::map<std::string, Section> sections;
  std::map<std::string, std::map<std::pair<double, double>, int>> sizes;  // every size of a role, its count
  std::vector<JointFigureInput::Brace> braces;
  if (const auto made = construction::takeOff(document)) {
    const json report = json::parse(*made, nullptr, false);
    if (report.is_object())
      for (const auto& row : report.value("rows", json::array())) {
        const std::string role = row.value("role", std::string());
        if (role == "brace")
          if (const auto b = parseSection(row.value("section", std::string()))) {
            const double thick = std::min(b->w, b->d), wide = std::max(b->w, b->d);
            auto it = std::find_if(braces.begin(), braces.end(), [&](const auto& x) { return std::abs(x.thick - thick) < 0.5 && std::abs(x.wide - wide) < 0.5; });
            if (it == braces.end()) braces.push_back({thick, wide}), it = braces.end() - 1;
            it->count += static_cast<int>(row.value("count", 0));
          }
        if (const auto s = parseSection(row.value("section", std::string()))) sizes[role][{s->w, s->d}] += static_cast<int>(row.value("count", 0));
        if (sections.count(role)) continue;
        if (const auto s = parseSection(row.value("section", std::string()))) sections[role] = *s;
      }
  }
  const auto section = [&](std::initializer_list<const char*> roles, Section fallback, bool* known = nullptr) {
    for (const char* r : roles)
      if (sections.count(r)) {
        if (known) *known = true;
        return sections.at(r);
      }
    if (known) *known = false;
    return fallback;
  };
  bool knownSill = false, knownColumn = false, knownBeam = false, knownGirder = false;
  const Section sill = section({"sill"}, {120, 120}, &knownSill);
  const Section column = section({"column", "through_column"}, {120, 120}, &knownColumn);
  const Section beam = section({"rim_beam", "eave_beam", "floor_beam"}, {120, 240}, &knownBeam);
  // (lane drawpolish4: a house of one storey has no 床梁: its 小屋梁 on its 桁, not a size of nothing in it)
  Section girder = section({"floor_beam", "rim_beam", "roof_beam", "eave_beam"}, {120, 240}, &knownGirder);
  // Lane structdraw (C-7): the beam's end on a member at least as deep (the 小梁 120×150 drawn under a 120×240 beam read
  // upside down): the deeper of the two carries the other.
  Section endBeam = section({"floor_beam", "rim_beam", "roof_beam", "eave_beam"}, {120, 240});
  {
    const Section rim = section({"rim_beam", "eave_beam", "floor_beam"}, {120, 240});
    girder = rim.d >= endBeam.d ? rim : endBeam;
    if (rim.d < endBeam.d) endBeam = rim;
  }
  double jointOffset = 150;
  for (const Object& o : document.objects())
    if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) {
      const json m = json::parse(g->constructionFrame, nullptr, false);
      if (m.is_object() && m.contains("inputs") && m.at("inputs").is_object() && m.at("inputs").contains("sill_joint_offset_mm") &&
          m.at("inputs").at("sill_joint_offset_mm").is_number())
        jointOffset = m.at("inputs").at("sill_joint_offset_mm").get<double>();
      break;
    }
  // The N-value joint marks at the heads and feet: on the sill, under a beam, on a beam.
  std::map<std::string, int> heads, feet;
  std::map<std::string, JointUse> uses;
  int open = 0;
  if (const auto made = construction::columnNValues(document)) {
    const json n = json::parse(*made, nullptr, false);
    if (n.is_object())
      for (const auto& c : n.value("columns", json::array())) {
        if (c.value("status", std::string()) != "evaluated") {
          ++open;
          continue;
        }
        const json place = c.value("at", json::array());
        const std::string where =
            c.value("floor", std::string()) + (place.size() == 2 ? " " + gridPlace(document, place[0].get<double>(), place[1].get<double>()) : std::string());
        for (const bool head : {true, false}) {
          const std::string mark = c.value(head ? "head" : "foot", std::string());
          if (mark.size() <= 2 || mark.front() != '(') continue;  // (a through column's middle)
          ++(head ? heads : feet)[mark];
          JointUse& use = uses[mark];
          (head ? use.heads : c.value("storey", 1) > 1 ? use.upperFeet : use.feet).push_back(where);
        }
      }
  }
  // The marks put at the columns with no bearing wall (set_column_joints): the same figures.
  const OtherColumnJoints others = otherColumnJoints(document);
  for (const bool head : {true, false})
    for (const auto& [mark, n] : head ? others.heads : others.feet) {
      JointUse& use = uses[mark];
      auto& at = head ? use.heads : use.feet;
      at.insert(at.end(), static_cast<std::size_t>(n), "耐力壁の付かない柱");  // (codereview17: with those of the N value, else the count was short)
    }
  const StructuralSpecs specs = structuralSpecsOf(document);
  const auto count = [&](const char* kind) { return counts.count(kind) ? counts.at(kind) : 0; };

  JointFigureInput in;
  std::vector<std::pair<std::string, json>> foundations;  // (codereview17: the figures are of the first one, the others are told)
  in.sillW = sill.w, in.sillD = sill.d, in.columnW = column.w, in.beamW = beam.w, in.beamD = beam.d;
  in.sillKnown = knownSill, in.columnKnown = knownColumn, in.beamKnown = knownBeam;
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs") || manifest.at("inputs").value("type", std::string("strip")) == "pads") continue;
    foundations.push_back({root.name, manifest.at("inputs")});
  }
  if (!foundations.empty()) in.foundation = foundations[0].second, in.packing = in.foundation.value("packing_mm", 20.0);
  in.packingName = specs.underfloorVent == "airtight" ? "気密パッキン" : specs.underfloorVent == "packing" ? "基礎パッキン（換気）" : "基礎パッキン";
  in.anchor = anchorSpecOf(specs, column.w);
  in.joints = specs.joints;
  in.wood = woodJointsOf(document), in.sillKind = woodJointKind(document, "sill_splice"), in.endKind = woodJointKind(document, "beam_end"), in.throughKind = woodJointKind(document, "through");  // lane stdspec3
  in.bracePlates = count("brace_plate"), in.sillJoints = sillJoints, in.anchorBolts = count("anchor_bolt"), in.jointOffset = jointOffset;
  {  // lane jointsize1: the splices, each way they are cut
    const std::vector<WoodJointPlace> places = woodJointPlaces(document);
    for (const char* group : {"sill_splice", "beam_splice"}) {
      const bool sills = std::string(group) == "sill_splice";
      const auto alike = woodJointsAlike(places, group);
      if (sills && !alike.empty()) {
        in.sillJoints = 0;
        for (const WoodJointAlike& a : alike) in.sillJoints += static_cast<int>(a.at.size());
        if (alike.size() == 1) in.sillKind = places[alike[0].at[0]].kind, in.wood.values.insert(places[alike[0].at[0]].joints.values.begin(), places[alike[0].at[0]].joints.values.end());
        if (alike.size() == 1)
          for (const auto& [key, v] : places[alike[0].at[0]].own.values) in.wood.values[key] = v;
      }
      if (sills && alike.size() < 2) continue;
      for (const WoodJointAlike& a : alike) {
        // The members they are in, the most of one size first: that one is drawn.
        std::vector<std::pair<std::string, std::vector<std::size_t>>> sizes;
        for (const std::size_t k : a.at) {
          const WoodJointPlace& p = places[k];
          const auto number = [](double v) { return std::to_string(std::lround(v)); };
          const std::string words = p.roleName + " " + number(p.w) + "×" + number(p.d) + (p.post > 0 ? "（" + p.postName + "の芯から " + number(p.offset) + "）" : "");
          auto it = std::find_if(sizes.begin(), sizes.end(), [&](const auto& s) { return s.first == words; });
          if (it == sizes.end()) sizes.push_back({words, {}}), it = sizes.end() - 1;
          it->second.push_back(k);
        }
        std::stable_sort(sizes.begin(), sizes.end(), [](const auto& x, const auto& y) { return x.second.size() > y.second.size(); });
        JointFigureInput::Splice cut;
        cut.at = places[sizes[0].second[0]], cut.count = static_cast<int>(a.at.size());
        std::string line = "図は " + sizes[0].first + " の " + std::to_string(sizes[0].second.size()) + " か所";
        for (std::size_t k = 1; k < sizes.size(); ++k) {
          if (k == 5 && sizes.size() > 6) {
            std::size_t rest = 0;
            for (std::size_t j = k; j < sizes.size(); ++j) rest += sizes[j].second.size();
            line += "、ほかの寸法 " + std::to_string(rest) + " か所";
            break;
          }
          line += (k == 1 ? "。ほかに " : "、") + sizes[k].first + " " + std::to_string(sizes[k].second.size()) + " か所";
        }
        cut.lines.push_back(line);
        if (alike.size() > 1 && &a != &alike[0]) cut.lines.push_back("場所：" + woodJointPlacesWords(places, a.at));
        std::vector<std::string> by;
        for (const std::size_t k : a.at)
          if (const std::string& s = places[k].own.source; !s.empty() && std::find(by.begin(), by.end(), s) == by.end()) by.push_back(s);
        std::string from;
        for (const std::string& s : by) from += (from.empty() ? "" : "、") + s;
        if (!from.empty()) cut.lines.push_back("場所ごとに変えた値の根拠：" + from);
        if (const std::string marks = woodJointPlacesStandards(places, group, a.at); !marks.empty()) cut.lines.push_back("標準の仕様から：" + marks);
        (sills ? in.sillCuts : in.beamCuts).push_back(std::move(cut));
      }
    }
  }
  in.girderW = girder.w, in.girderD = girder.d, in.endW = endBeam.w, in.endD = endBeam.d, in.girderKnown = knownGirder;
  // The braces' slopes (the usual one of each section), the through columns and the beams' ends at them.
  const auto boxOf = [&](const Object& o, double (&b)[6]) {
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) return false;
    box.Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    return true;
  };
  std::vector<std::array<double, 6>> through;
  std::map<std::size_t, std::map<std::pair<int, int>, int>> slopes;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    double b[6];
    if (kind == o.attributes.end() || o.shape.IsNull() || (kind->second != "through_column" && kind->second != "brace") || !boxOf(o, b)) continue;
    if (kind->second == "through_column") {
      through.push_back({b[0], b[1], b[2], b[3], b[4], b[5]});
      continue;
    }
    const double run = std::max(b[3] - b[0], b[4] - b[1]), thick = std::min(b[3] - b[0], b[4] - b[1]), rise = b[5] - b[2];
    for (std::size_t k = 0; k < braces.size(); ++k)
      if (std::abs(braces[k].thick - thick) < 3) {
        ++slopes[k][{static_cast<int>(std::lround(run / 5) * 5), static_cast<int>(std::lround(rise / 5) * 5)}];
        break;
      }
  }
  for (const auto& [k, all] : slopes)
    for (const auto& [slope, n] : all)
      if (n > braces[k].alike) braces[k].run = slope.first, braces[k].rise = slope.second, braces[k].alike = n;
  std::sort(braces.begin(), braces.end(), [](const auto& a, const auto& b) { return a.count > b.count; });
  in.braces = braces;
  if (!through.empty()) in.throughW = section({"through_column"}, column).w;
  for (const Object& o : document.objects()) {
    double b[6];
    if (const auto kind = o.attributes.find("kind"); kind == o.attributes.end() || kind->second != "beam_end_plate" || o.shape.IsNull() || !boxOf(o, b)) continue;
    const double x = (b[0] + b[3]) / 2, y = (b[1] + b[4]) / 2, z = (b[2] + b[5]) / 2;
    const bool at = std::any_of(through.begin(), through.end(), [&](const auto& t) {  // at its side, under its top (there the eaves' beam lies on it)
      return x > t[0] - 150 && x < t[3] + 150 && y > t[1] - 150 && y < t[4] + 150 && z < t[5] - 300;
    });
    ++(at ? in.endsOnThrough : in.endsOnBeams);
  }

  readRoof(document, sizes, in);
  in.rafterTie = specs.rafterTie, in.cornerSpec = specs.floorBracing;

  std::vector<JointUse> list;
  std::map<std::string, std::string> products;
  for (const auto& p : Modeler::jointProductsOf(document)) products[p.mark] = p.product;
  for (const auto& method : construction::jointMethods())
    if (auto it = uses.find(method.mark); it != uses.end()) {
      JointUse use = std::move(it->second);
      use.mark = method.mark, use.name = method.name, use.abbreviation = method.abbreviation;
      if (const auto p = products.find(method.mark); p != products.end()) use.product = p->second;
      list.push_back(std::move(use));
    }
  if (list.empty()) list.emplace_back();  // no N value: both ends, the metal not decided

  // Sheets that each fit A3 at 1:10: the columns' ends (as many as they need); the brace's end, the sill's joint and the beams' ends.
  // 構造詳細図 by name: the intake check (docs/286) looks for the drawing by it.
  std::vector<draw::View> pages;
  int number = 1;
  const auto titled = [&](std::vector<draw::View> views, const std::string& what) {
    for (std::size_t k = 0; k < views.size(); ++k) {
      views[k].spec.title = "構造詳細図（" + what + (k > 0 ? " " + std::to_string(k + 1) : std::string()) + "）";
      pages.push_back(std::move(views[k]));
    }
  };
  const bool given = std::any_of(list.begin(), list.end(), [](const JointUse& u) { return !u.product.empty(); });
  const std::string shapes = "金物は公開の寸法の Zマーク表示金物の形（" + std::string(given ? "製品を入れた物は、その行に名前。ほかの製品は未入力" : "製品は未選定") + "。同等以上）。くぎの位置・ボルトの頭など公開の寸法の無い所と、" + (in.wood.line("post").empty() ? "ほぞ（長さは短ほぞ 45〜60・長ほぞ 90）" : "入力の無いほぞの寸法") + "は標準の例。断面はモデルの部材" +
                             std::string(knownSill && knownColumn ? "" : "（無い物は 120 角で描いた）") + "。";
  const bool metalFrame = specs.joints.find("金物工法") != std::string::npos || specs.frameMethod.find("金物工法") != std::string::npos;
  const auto notesOf = [&](bool first, bool start) {
    std::vector<std::string> notes;
    if (first) {
      notes.push_back("N値の接合方法（告示1460号 表三）　柱脚：" + (feet.empty() ? std::string("求めた柱なし") : joinMarks(feet)) + "　柱頭：" + (heads.empty() ? std::string("求めた柱なし") : joinMarks(heads)) +
                      (open > 0 ? "　N値を求められない柱 " + std::to_string(open) : std::string()) + "（柱頭柱脚金物算定表）。");
      if (const std::string note = otherColumnNote(document); !note.empty()) notes.push_back(note);  // lane housefix2
    }
    if (start) {
      notes.push_back("アンカーボルトの" + std::string(kAnchorExample) + "。構造の仕様に入れた値を先に使う。");
      if (metalFrame) notes.push_back("金物工法（構造の仕様）：柱・梁の接合の形と寸法は、選んだ工法の製品の図による。この紙の図は、告示1460号 表三の接合方法の例。");
    }
    notes.push_back(shapes);
    if (start) notes.push_back("数と位置は、接合金物の一覧・基礎・土台伏図・柱頭柱脚金物算定平面図と同じモデルによります。");
    if (first)
      if (std::string note = otherFoundationsNote(foundations); !note.empty()) notes.push_back(std::move(note));
    if (first && !in.foundation.is_null() && in.foundation.contains("rebar") && in.foundation.at("rebar").is_object())
      notes.push_back("柱脚の図の立上りの鉄筋は入力の径・本数・間隔。かぶりは" + std::string(in.foundation.at("rebar").contains("cover_stem") ? "入力" : "未入力（40 mm で描いた）") +
                      "。フックの余長と定着は形だけで、値と底盤の配筋は基礎の断面図による。");
    return notes;
  };
  // The first sheet's notes stand over its figures: so many lines, about 84 full-width characters each (the list of the marks breaks sooner).
  in.firstNotes = 0;
  for (const std::string& note : notesOf(true, true)) {
    double wide = 0;
    for (const char c : note) wide += static_cast<unsigned char>(c) < 0x80 ? 0.5 : static_cast<unsigned char>(c) >= 0xC0 ? 1.0 : 0.0;
    in.firstNotes += static_cast<int>(std::ceil(wide / (in.firstNotes == 0 ? 68 : 84)));
  }
  {  // lane stdspec3: and each sheet's note on the standards the joints are from (StandardSpecs.cpp noteOf)
    std::string words;
    for (const StandardMark& m : standardMarks(document))
      if (m.field.rfind("wood_joints.", 0) == 0) {
        words += "・" + std::string(woodJointField(m.field.substr(12))->label) + "（" + m.at + "）";
        if (words.find(m.source) == std::string::npos) words += m.source;
      }
    const auto letters = std::count_if(words.begin(), words.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; });
    in.standardNotes = static_cast<int>((letters + 79) / 80);
  }
  titled(columnEndFigures(in, list, number), "柱脚・柱頭の仕口・金物");
  const std::size_t ends = pages.size();
  titled(memberEndFigures(in, number), "筋かい・継手・梁端");
  const std::size_t roofs = pages.size();
  titled(roofFigures(in, number), "小屋組の仕口・金物");
  for (std::size_t k = 0; k < pages.size(); ++k)
    for (std::string& note : notesOf(k == 0, k == 0 || k == ends)) pages[k].calculationNotes.push_back(std::move(note));
  // What the figures of the joints leave open, once: their names point here (「継手（形は注）」).
  std::string undecided;
  const auto left = [&](const std::string& words) { undecided += (undecided.empty() ? "" : "・") + words; };
  const std::string splice = in.sillKind.words.empty() ? specs.joints : in.sillKind.words, seated = in.endKind.words.empty() ? specs.joints : in.endKind.words;
  const auto unknown = [](const JointFigureInput::Splice& cut) { return cut.at.kind.words.empty(); };  // lane jointsize1: of any place
  if (std::any_of(in.sillCuts.begin(), in.sillCuts.end(), unknown) || std::any_of(in.beamCuts.begin(), in.beamCuts.end(), unknown) ||
      (in.sillCuts.empty() && in.sillKind.from != "given" && in.sillKind.from != "place" && !woodJointBow(splice) && !woodJointTail(splice, true)))
    left("継手の形");
  if (in.endKind.from != "given" && seated.find("大入") == std::string::npos) left("仕口の形");
  else if (woodJointAsked(document, "beam_end_housing")) left("大入れの寸法");
  if (pages.size() > roofs)
    pages[roofs].calculationNotes.push_back("「未入力のため標準の例」は、住宅の標準仕様（木造住宅工事仕様書 2025年版 5.6・5.9.7）の留め付けの例。軒桁・小屋梁の端は「梁の端」の図。隅木・谷木の図は無い。");
  if (pages.size() > ends) pages[ends].calculationNotes.push_back("未入力：" + undecided + (undecided.empty() ? "" : "・") + "梁端の金物の高さの位置（構造の仕様「継手・仕口の構造方法」）。");
  return pages;
}

}  // namespace sbr::doc
