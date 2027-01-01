#include "sbr/doc/JointDetails.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/doc/OtherColumns.h"  // lane housefix2

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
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
#include "FoundationSectionDraw.h"  // lane anchorseat1
#include "JointFigures.h"
#include "JointPlaces.h"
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
    const Bnd_Box box = construction::lineBounds(document, o);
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

// ---- lane structfix1: what a figure is drawn with, from its places (JointPlaces.h) ----
// The places alike, the most first; what of them is drawn is the first group's, the others are told.
struct Alike {
  std::string words;               // 「柱 105×105・横架材 105×240」
  std::vector<std::size_t> at;     // indexes of the places
};
template <class Words>
std::vector<Alike> alike(std::size_t count, const Words& words) {  // words(k): empty: not to be read
  std::vector<Alike> out;
  for (std::size_t k = 0; k < count; ++k) {
    const std::string w = words(k);
    if (w.empty()) continue;
    auto it = std::find_if(out.begin(), out.end(), [&](const Alike& a) { return a.words == w; });
    if (it == out.end()) out.push_back({w, {}}), it = out.end() - 1;
    it->at.push_back(k);
  }
  std::stable_sort(out.begin(), out.end(), [](const Alike& a, const Alike& b) { return a.at.size() > b.at.size(); });
  return out;
}
// 「図は 柱 105×105・横架材 105×240 の 5 か所。ほかに 柱 120×120・横架材 105×300 が 2 か所（1階 X1・Y1、1階 X9・Y1）」
template <class Where>
std::vector<std::string> othersTold(const std::vector<Alike>& groups, const Where& where) {
  if (groups.size() < 2) return {};
  std::string s = "図は " + groups[0].words + " の " + std::to_string(groups[0].at.size()) + " か所。ほかに ";
  for (std::size_t g = 1; g < groups.size(); ++g) {
    if (g == 5 && groups.size() > 6) {
      std::size_t rest = 0;
      for (std::size_t k = g; k < groups.size(); ++k) rest += groups[k].at.size();
      s += "、ほかの寸法が " + std::to_string(rest) + " か所";
      break;
    }
    s += (g > 1 ? "、" : "") + groups[g].words + " が " + std::to_string(groups[g].at.size()) + " か所";
    std::string places;
    if (groups[g].at.size() <= 3)
      for (const std::size_t k : groups[g].at) {
        const std::string at = where(k);
        if (at.empty()) {
          places.clear();
          break;
        }
        places += (places.empty() ? "" : "、") + at;
      }
    if (!places.empty()) s += "（" + places + "）";
  }
  return {s};
}
std::string numberWords(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", std::round(v * 10) / 10);
  return b;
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
  // The N-value joint marks at the heads and feet (and those put at the columns with no bearing wall), with what is there.
  const JointPlaces places = jointPlaces(document);
  std::map<std::string, int> heads, feet;
  std::map<std::string, JointUse> uses;
  const int open = places.openColumns;
  for (const ColumnEndPlace& e : places.columnEnds) {
    if (e.mark.empty()) continue;
    if (e.where != kOtherColumn) ++(e.at == ColumnEndPlace::At::Under ? heads : feet)[e.mark];
    JointUse& use = uses[e.mark];
    (e.at == ColumnEndPlace::At::Under ? use.heads : e.at == ColumnEndPlace::At::Over ? use.upperFeet : use.feet).push_back(e.where);
  }
  const StructuralSpecs specs = structuralSpecsOf(document);
  const auto count = [&](const char* kind) { return counts.count(kind) ? counts.at(kind) : 0; };

  JointFigureInput in;
  std::vector<std::pair<std::string, json>> foundations;  // (codereview17: the figures are of the first one, the others are told)
  in.sillW = sill.w, in.sillD = sill.d, in.columnW = column.w, in.beamW = beam.w, in.beamD = beam.d;
  in.sillKnown = knownSill, in.columnKnown = knownColumn, in.beamKnown = knownBeam;
  // The foundation most of the figures' feet stand on is drawn; the others are told.
  std::vector<std::size_t> feetOn(places.foundations.size(), 0);
  for (const ColumnEndPlace& e : places.columnEnds)
    if (e.foundation >= 0) ++feetOn[static_cast<std::size_t>(e.foundation)];
  const std::size_t drawn = feetOn.empty() ? 0 : static_cast<std::size_t>(std::max_element(feetOn.begin(), feetOn.end()) - feetOn.begin());
  if (!places.foundations.empty()) foundations.push_back(places.foundations[drawn]);
  for (std::size_t k = 0; k < places.foundations.size(); ++k)
    if (k != drawn) foundations.push_back(places.foundations[k]);
  if (!foundations.empty()) in.foundation = foundations[0].second, in.packing = in.foundation.value("packing_mm", 20.0);
  in.packingName = specs.underfloorVent == "airtight" ? "気密パッキン" : specs.underfloorVent == "packing" ? "基礎パッキン（換気）" : "基礎パッキン";
  in.anchor = anchorSpecOf(specs, column.w);
  in.joints = specs.joints;
  in.wood = woodJointsOf(document), in.sillKind = woodJointKind(document, "sill_splice"), in.endKind = woodJointKind(document, "beam_end"), in.throughKind = woodJointKind(document, "through");  // lane stdspec3
  in.bracePlates = count("brace_plate"), in.sillJoints = sillJoints, in.anchorBolts = count("anchor_bolt"), in.boltsSunk = anchorsSunk(document), in.jointOffset = jointOffset;
  {  // lane jointsize1: the splices, each way they are cut
    const std::vector<WoodJointPlace> cuts = woodJointPlaces(document);
    for (const char* group : {"sill_splice", "beam_splice"}) {
      const bool sills = std::string(group) == "sill_splice";
      const auto alike = woodJointsAlike(cuts, group);
      if (sills && !alike.empty()) {
        in.sillJoints = 0;
        for (const WoodJointAlike& a : alike) in.sillJoints += static_cast<int>(a.at.size());
        if (alike.size() == 1) {  // their own alone, as where they are of more than one way (lane codereview19: the building's may be of another kind)
          const WoodJointPlace& one = cuts[alike[0].at[0]];
          in.sillKind = one.kind;
          for (auto it = in.wood.values.begin(); it != in.wood.values.end();) it = it->first.rfind("sill_splice", 0) == 0 ? in.wood.values.erase(it) : std::next(it);
          in.wood.values.insert(one.joints.values.begin(), one.joints.values.end());
        }
      }
      if (sills && alike.size() < 2) continue;
      for (const WoodJointAlike& a : alike) {
        // The members they are in, the most of one size first: that one is drawn.
        std::vector<std::pair<std::string, std::vector<std::size_t>>> sizes;
        for (const std::size_t k : a.at) {
          const WoodJointPlace& p = cuts[k];
          const auto number = [](double v) { return std::to_string(std::lround(v)); };
          const std::string words = p.roleName + " " + number(p.w) + "×" + number(p.d) + (p.post > 0 ? "（" + p.postName + "の芯から " + number(p.offset) + "）" : "");
          auto it = std::find_if(sizes.begin(), sizes.end(), [&](const auto& s) { return s.first == words; });
          if (it == sizes.end()) sizes.push_back({words, {}}), it = sizes.end() - 1;
          it->second.push_back(k);
        }
        std::stable_sort(sizes.begin(), sizes.end(), [](const auto& x, const auto& y) { return x.second.size() > y.second.size(); });
        JointFigureInput::Splice cut;
        cut.at = cuts[sizes[0].second[0]], cut.count = static_cast<int>(a.at.size());
        for (const SillJointPlace& s : places.sillJoints)
          if (s.joint == cut.at.joint && s.foundation >= 0) cut.foundation = places.foundations[static_cast<std::size_t>(s.foundation)].second;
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
        if (alike.size() > 1 && &a != &alike[0]) cut.lines.push_back("場所：" + woodJointPlacesWords(cuts, a.at));
        std::vector<std::string> by;
        for (const std::size_t k : a.at)
          if (const std::string& s = cuts[k].own.source; !s.empty() && std::find(by.begin(), by.end(), s) == by.end()) by.push_back(s);
        std::string from;
        for (const std::string& s : by) from += (from.empty() ? "" : "、") + s;
        if (!from.empty()) cut.lines.push_back("場所ごとに変えた値の根拠：" + from);
        if (const std::string marks = woodJointPlacesStandards(cuts, group, a.at); !marks.empty()) cut.lines.push_back("標準の仕様から：" + marks);
        (sills ? in.sillCuts : in.beamCuts).push_back(std::move(cut));
      }
    }
  }
  in.girderW = girder.w, in.girderD = girder.d, in.endW = endBeam.w, in.endD = endBeam.d, in.girderKnown = knownGirder;
  // The braces' slopes (the usual one of each section), the through columns and the beams' ends at them.
  const auto boxOf = [&](const Object& o, double (&b)[6]) {
    const Bnd_Box box = construction::lineBounds(document, o);
    if (box.IsVoid()) return false;
    box.Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    return true;
  };
  std::map<std::size_t, std::map<std::pair<int, int>, int>> slopes;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    double b[6];
    if (kind == o.attributes.end() || o.shape.IsNull() || kind->second != "brace" || !boxOf(o, b)) continue;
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
  // Each brace's section: the column and the member at its foot.
  for (auto& brace : in.braces) {
    std::vector<const BraceFootPlace*> at;
    for (const bool sill : {true, false}) {  // the sill's first: only where none is on one, a beam's
      for (const BraceFootPlace& p : places.braceFeet)
        if (p.onSill == sill && std::abs(p.brace.w - brace.thick) < 1 && std::abs(p.brace.d - brace.wide) < 1 && p.column.known() && p.member.known()) at.push_back(&p);
      if (!at.empty()) break;
    }
    const auto groups = alike(at.size(), [&](std::size_t k) { return "柱 " + at[k]->column.words() + "・" + (at[k]->onSill ? "土台 " : "横架材 ") + at[k]->member.words(); });
    if (groups.empty()) continue;
    const BraceFootPlace& p = *at[groups[0].at[0]];
    brace.columnW = p.column.w, brace.lowerW = p.member.w, brace.lowerD = p.member.d, brace.onSill = p.onSill;
    brace.sizes = othersTold(groups, [](std::size_t) { return std::string(); });
  }
  // The sill's joints.
  {
    const auto& at = places.sillJoints;
    const auto groups = alike(at.size(), [&](std::size_t k) { return at[k].sill.known() && at[k].column.known() ? "柱 " + at[k].column.words() + "・土台 " + at[k].sill.words() : std::string(); });
    if (!groups.empty()) {
      const SillJointPlace& p = at[groups[0].at[0]];
      in.jointColumnW = p.column.w, in.jointSillW = p.sill.w, in.jointSillD = p.sill.d;
      if (p.foundation >= 0) in.jointFoundation = places.foundations[static_cast<std::size_t>(p.foundation)].second;
      in.jointSizes = othersTold(groups, [](std::size_t) { return std::string(); });
    }
  }
  // The beams' ends: on a 通し柱, on another beam. A 火打梁's own are in the count, not in the sizes.
  for (const bool post : {true, false}) {
    const auto& at = places.beamEnds;
    const auto groups = alike(at.size(), [&](std::size_t k) {
      const BeamEndPlace& e = at[k];
      if (e.onThrough != post || e.cornerBrace || !e.beam.known() || !e.carrier.known()) return std::string();
      return (post ? "梁 " : "梁 ") + e.beam.words() + (post ? "・通し柱 " : "・受け材 ") + e.carrier.words();
    });
    for (const BeamEndPlace& e : at)
      if (e.onThrough == post) ++(post ? in.endsOnThrough : in.endsOnBeams);
    if (post)
      for (const BeamEndPlace& e : at)
        if (e.onThrough && in.throughW <= 0) in.throughW = e.carrier.w;
    if (groups.empty()) continue;
    const BeamEndPlace& e = at[groups[0].at[0]];
    auto told = othersTold(groups, [](std::size_t) { return std::string(); });
    if (post) in.throughW = e.carrier.w, in.endThroughW = e.beam.w, in.endThroughD = e.beam.d, in.throughSizes = std::move(told);
    else in.girderW = e.carrier.w, in.girderD = e.carrier.d, in.endW = e.beam.w, in.endD = e.beam.d, in.girderKnown = true, in.endSizes = std::move(told);
    int braces = 0;
    for (const BeamEndPlace& b : at) braces += b.onThrough == post && b.cornerBrace;
    if (braces > 0) (post ? in.throughSizes : in.endSizes).push_back("か所の数のうち " + std::to_string(braces) + " は火打梁の端");
  }

  readRoof(document, sizes, in);
  in.rafterTie = specs.rafterTie, in.cornerSpec = specs.floorBracing;
  for (const char* word : {"鋼製火打", "鋼製の火打", "火打金物", "HB"}) in.cornerSteel = in.cornerSteel || specs.floorBracing.find(word) != std::string::npos;
  {
    // The sloping timbers on the level ones: a figure for each joint the house has, no other.
    const auto& at = places.slopes;
    for (const auto& [over, under] : {std::pair<const char*, const char*>{"rafter", "eave_beam"}, {"rafter", "purlin"}, {"rafter", "ridge"}, {"rafter", "rafter_hanger"}, {"sloped_beam", "eave_beam"}, {"sloped_beam", "ridge"}}) {
      const std::string top = std::string(over) == "rafter" ? "垂木 " : "登り梁 ", low = std::string(under) == "eave_beam" ? "桁 " : std::string(under) == "purlin" ? "母屋 " : std::string(under) == "ridge" ? "棟木 " : "垂木掛け ";
      const auto groups = alike(at.size(), [&, o = std::string(over), u = std::string(under)](std::size_t k) {
        const SlopePlace& p = at[k];
        if (p.over != o || p.under != u || !p.top.known() || !p.bearer.known() || p.slope < 0.01) return std::string();
        const std::string joint = p.joint == "watariago" ? "・渡り腮" : p.joint == "ookire" ? "・大入れ蟻掛け" : p.joint == "arms" ? "・腕木" : p.joint == "butt" ? "・突き付け" : std::string();
        return top + p.top.words() + "・" + low + p.bearer.words() + "・勾配 " + numberWords(std::round(p.slope * 200) / 20) + "/10" + joint;
      });
      if (groups.empty()) continue;
      const SlopePlace& p = at[groups[0].at[0]];
      JointFigureInput::Slope j;
      j.over = over, j.under = under;
      j.top = {p.top.w, p.top.d, static_cast<int>(groups[0].at.size())}, j.bearer = {p.bearer.w, p.bearer.d, static_cast<int>(groups[0].at.size())};
      j.slope = std::round(p.slope * 200) / 200, j.sink = p.sink, j.joint = p.joint, j.hardware = p.hardware;
      std::size_t pairs = 0;
      for (const std::size_t k : groups[0].at) pairs += at[k].pair;
      j.pair = pairs * 2 > groups[0].at.size();
      j.sizes = othersTold(groups, [](std::size_t) { return std::string(); });
      in.slopes.push_back(std::move(j));
    }
    const auto& posts = places.roofPosts;
    const auto groups = alike(posts.size(), [&](std::size_t k) {
      return posts[k].under.known() && posts[k].over.known() ? "小屋束 " + posts[k].post.words() + "・小屋梁 " + posts[k].under.words() + (posts[k].ridge ? "・棟木 " : "・母屋 ") + posts[k].over.words() : std::string();
    });
    if (!groups.empty()) {
      const RoofPostPlace& p = posts[groups[0].at[0]];
      const int n = static_cast<int>(groups[0].at.size());
      in.roofPost.w = p.post.w, in.roofPost.d = p.post.d;
      in.postUnder = {p.under.w, p.under.d, n}, in.postOver = {p.over.w, p.over.d, n}, in.postRidge = p.ridge;
      in.postSizes = othersTold(groups, [](std::size_t) { return std::string(); });
    }
    const auto& ends = places.beamEnds;
    const auto corners = alike(ends.size(), [&](std::size_t k) { return ends[k].roofBrace && ends[k].carrier.known() && ends[k].beam.known() ? "軒桁・梁 " + ends[k].carrier.words() : std::string(); });
    if (!corners.empty() && in.eave.count > 0) {
      in.eave.w = ends[corners[0].at[0]].carrier.w, in.eave.d = ends[corners[0].at[0]].carrier.d;  // (the 火打梁's figure alone has it: the rafters' have their own)
      in.cornerSizes = othersTold(corners, [](std::size_t) { return std::string(); });
    }
  }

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
  const bool given = std::any_of(list.begin(), list.end(), [](const JointUse& u) { return !u.product.empty(); });
  const std::string shapes = "金物は公開の寸法の Zマーク表示金物の形（" + std::string(given ? "製品を入れた物は、その行に名前。ほかの製品は未入力" : "製品は未選定") + "。同等以上）。くぎの位置・ボルトの頭など公開の寸法の無い所と、" + (in.wood.line("post").empty() ? "ほぞ（長さは短ほぞ 45〜60・長ほぞ 90）" : "入力の無いほぞの寸法") + "は標準の例。断面はモデルの部材" +
                             std::string(knownSill && knownColumn ? "" : "（無い物は 120 角で描いた）") + "。";
  const bool metalFrame = specs.joints.find("金物工法") != std::string::npos || specs.frameMethod.find("金物工法") != std::string::npos;
  std::string firstTitle;  // the first sheet's, known while the sheets are still being laid (none is in pages yet)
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
    // Lane anchorseat1: what is the same on every page is said on the first.
    notes.push_back(first ? shapes : "金物の形と標準の例（くぎの位置・ほぞの寸法など）は、" + firstTitle + "の注による。");
    if (first) notes.push_back("数と位置は、接合金物の一覧・基礎・土台伏図・柱頭柱脚金物算定平面図と同じモデルによります。");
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
  // Lane jointsheet1 (docs/lanes/jointsheet1.md): the sheets as they are laid, each with its own notes over it: one that does not hold on its
  // A3 is given less height, what no longer goes on it goes on the next. The scale stays 1:10; a smaller one only where a figure alone is
  // larger than a sheet, drawn again for it (the words' room is on the paper).
  const auto titled = [&](const std::string& what, const std::function<std::vector<draw::View>(const JointFigureInput&, int&)>& make,
                          const std::function<std::vector<std::string>(std::size_t)>& notes) {
    const int first = number;
    std::vector<draw::View> views, kept;
    int after = number, keptAfter = number;
    const auto made = [&](JointFigureInput at) {  // the first sheet that runs off; their count: none does
      after = first, views = make(at, after);
      std::size_t off = views.size();
      for (std::size_t k = 0; k < views.size(); ++k) {
        views[k].spec.title = "構造詳細図（" + what + (k > 0 ? " " + std::to_string(k + 1) : std::string()) + "）";
        if (pages.empty() && k == 0) firstTitle = views[k].spec.title;
        views[k].calculationNotes = notes(k);
        if (off < views.size()) continue;
        draw::View noted = views[k];
        noteStandardValues(document, noted);
        draw::SheetSpec paper;
        paper.paper = "A3", paper.scale = at.paper, paper.title.drawing = noted.spec.title;
        const auto laid = draw::layoutSheet(noted, paper);
        if (laid && laid->overflows) off = k;
      }
      return off;
    };
    for (const double scale : {kJointScale, 1.5 * kJointScale, 2 * kJointScale}) {
      JointFigureInput at = in;
      at.paper = scale;
      std::size_t off = made(at);
      if (kept.empty()) kept = views, keptAfter = after;
      while (off < views.size() && std::max(at.firstLess, at.restLess) < 600) {
        (off == 0 ? at.firstLess : at.restLess) += 30;
        off = made(at);
      }
      if (off < views.size()) continue;
      kept = std::move(views), keptAfter = after;
      break;
    }
    number = keptAfter;
    for (draw::View& v : kept) pages.push_back(std::move(v));
  };
  {
    // Each figure with the column, the member and the foundation of its own places. What meets under a column's head and what is under
    // the foot over it are one figure while they are the same.
    std::vector<ColumnEndPart> parts;
    std::vector<CornerFoot> corners;
    const auto& at = places.columnEnds;
    for (ColumnEndPart& whole : columnEndParts(in, list)) {
      const std::string mark = whole.use.mark;
      using At = ColumnEndPlace::At;
      const auto of = [&](std::initializer_list<At> kinds) {
        std::vector<std::size_t> found;
        for (std::size_t k = 0; k < at.size(); ++k)
          if (at[k].mark == mark && std::find(kinds.begin(), kinds.end(), at[k].at) != kinds.end()) found.push_back(k);
        return found;
      };
      const bool holds = holdDownBolts(mark) > 0;
      const auto fill = [&](ColumnEndPart part, const std::vector<std::size_t>& here) {
        const auto wordsOf = [&](std::size_t k) {
          const ColumnEndPlace& e = at[here[k]];
          if (!e.column.known() || !e.member.known()) return std::string();
          std::string w = "柱 " + e.column.words() + (part.sill ? "・土台 " : "・横架材 ") + e.member.words();
          if (part.sill && holds) {
            const AnchorSpec a = anchorSpecOf(specs, e.column.w);
            if (a.holdOffset > 0) w += "（アンカーの離れ " + numberWords(a.holdOffset) + "）";
          }
          return w;
        };
        const auto groups = alike(here.size(), wordsOf);
        if (groups.empty()) return part;
        const ColumnEndPlace& e = at[here[groups[0].at[0]]];
        part.in.columnW = e.column.w, part.in.columnKnown = true, part.in.anchor = anchorSpecOf(specs, e.column.w);
        if (part.sill) part.in.sillW = e.member.w, part.in.sillD = e.member.d, part.in.sillKnown = true;
        else part.in.beamW = e.member.w, part.in.beamD = e.member.d, part.in.beamKnown = true;
        part.sizes = othersTold(groups, [&](std::size_t k) { return at[here[k]].where == kOtherColumn ? std::string() : at[here[k]].where; });
        if (!part.sill) return part;
        std::map<int, int> on;
        for (const std::size_t k : here)
          if (at[k].foundation >= 0) ++on[at[k].foundation];
        const auto most = std::max_element(on.begin(), on.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
        if (most != on.end() && static_cast<std::size_t>(most->first) != drawn) {
          const auto& own = places.foundations[static_cast<std::size_t>(most->first)];
          part.in.foundation = own.second, part.in.packing = own.second.value("packing_mm", 20.0);
          part.sizes.push_back("この図の基礎は「" + own.first + "」");
        }
        if (!holds) return part;
        // A corner's foot: the foundation and the sill go on one way alone. Drawn so where every place of the metal is at one.
        std::vector<std::size_t> straight, ending;
        for (const std::size_t k : here) (at[k].ends() ? ending : straight).push_back(k);
        const auto boltAt = [&](bool own) {  // the nearest M12 of the sill at those at the end of it (own), or at the others
          std::map<int, int> count;
          for (const std::size_t k : own ? ending : straight)
            for (const double b : at[k].bolt)
              if (b > 0) ++count[static_cast<int>(std::lround(b))];
          const auto usual = std::max_element(count.begin(), count.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
          return usual == count.end() ? 0.0 : static_cast<double>(usual->first);
        };
        if (straight.empty() && !ending.empty()) part.in.footEnds = true, part.in.footBolt = boltAt(true);
        else if (e.foundation >= 0) {
          const double b = boltAt(false);
          if (b > 0) part.in.footBolt = -b;
        }
        std::vector<std::size_t> inCorner;
        for (const std::size_t k : here)
          if (at[k].corner()) inCorner.push_back(k);
        if (!inCorner.empty()) {
          const auto cornerGroups = alike(inCorner.size(), [&](std::size_t k) { return at[inCorner[k]].column.known() && at[inCorner[k]].member.known() ? "柱 " + at[inCorner[k]].column.words() + "・土台 " + at[inCorner[k]].member.words() : std::string(); });
          if (!cornerGroups.empty()) {
            const ColumnEndPlace& c = at[inCorner[cornerGroups[0].at[0]]];
            CornerFoot foot{part.in, part.use, {}, othersTold(cornerGroups, [&](std::size_t k) { return at[inCorner[k]].where == kOtherColumn ? std::string() : at[inCorner[k]].where; })};
            foot.in.columnW = c.column.w, foot.in.sillW = c.member.w, foot.in.sillD = c.member.d, foot.in.anchor = anchorSpecOf(specs, c.column.w);
            foot.use.feet.clear();
            for (const std::size_t k : inCorner) foot.use.feet.push_back(at[k].where);
            foot.bolt = {c.stem[0] ? c.bolt[0] : c.bolt[2], c.stem[1] ? c.bolt[1] : c.bolt[3]};
            corners.push_back(std::move(foot));
          }
        }
        return part;
      };
      if (whole.sill) {
        parts.push_back(fill(whole, of({At::Sill})));
        continue;
      }
      const auto under = of({At::Under}), over = of({At::Over});
      const auto usual = [&](const std::vector<std::size_t>& here) {
        const auto groups = alike(here.size(), [&](std::size_t k) { return at[here[k]].column.known() && at[here[k]].member.known() ? at[here[k]].column.words() + at[here[k]].member.words() : std::string(); });
        return groups.empty() ? std::string() : groups[0].words;
      };
      const std::string a = usual(under), b = usual(over);
      if (!mark.empty() && !a.empty() && !b.empty() && a != b) {
        ColumnEndPart lower = whole, upper = whole;
        lower.use.upperFeet.clear(), upper.use.heads.clear();
        parts.push_back(fill(lower, under)), parts.push_back(fill(upper, over));
      } else {
        parts.push_back(fill(whole, of({At::Under, At::Over})));
      }
    }
    // One corner from above for the strongest metal; the others' corners are told under it.
    if (corners.size() > 1) {
      std::stable_sort(corners.begin(), corners.end(), [](const CornerFoot& a, const CornerFoot& b) {
        const auto rank = [](const CornerFoot& c) { return std::make_pair(c.use.mark == "(ぬ)" ? 1 : 0, holdDownBolts(c.use.mark)); };
        return rank(a) > rank(b);
      });
      std::string others;
      for (std::size_t k = 1; k < corners.size(); ++k) {
        others += (others.empty() ? "" : "、") + corners[k].use.mark + " " + std::to_string(corners[k].use.feet.size()) + " か所";
        if (corners[k].in.columnW != corners[0].in.columnW) others += "（柱 " + numberWords(corners[k].in.columnW) + "、離れ " + numberWords(corners[k].in.anchor.holdOffset) + "）";
      }
      corners[0].sizes.push_back("ほかの隅：" + others + " も、金物の数のほかは同じ");
      corners.resize(1);
    }
    titled("柱脚・柱頭の仕口・金物", [&](const JointFigureInput& at, int& n) { return columnEndFigures(at, parts, corners, n); },
           [&](std::size_t k) { return notesOf(k == 0, k == 0); });
  }
  // What the figures of the joints leave open, once: their names point here (「継手（形は注）」).
  const std::string undecided = openJointForms(document);
  titled("筋かい・継手・梁端", [&](const JointFigureInput& at, int& n) { return memberEndFigures(at, n); },
         [&](std::size_t k) {
           auto notes = notesOf(false, k == 0);
           if (k == 0) notes.push_back("未入力：" + undecided + (undecided.empty() ? "" : "・") + "梁端の金物の高さの位置（構造の仕様「継手・仕口の構造方法」）。");
           return notes;
         });
  // What this house has and no figure shows: no public drawing gives its sizes.
  std::string without;
  for (const auto& [role, name] : {std::pair{"hip_rafter", "隅木"}, {"valley_rafter", "谷木"}, {"sloped_beam", "登り梁"}})
    if (sizes.count(role)) without += (without.empty() ? "" : "・") + std::string(name);
  titled("小屋組の仕口・金物", [&](const JointFigureInput& at, int& n) { return roofFigures(at, n); },
         [&](std::size_t k) {
           auto notes = notesOf(false, false);
           if (k == 0) {
             notes.push_back("「未入力のため標準の例」は、住宅の標準仕様（木造住宅工事仕様書 2025年版 5.6・5.9.7）の留め付けの例。軒桁・小屋梁の端は「梁の端」の図。");
             if (!without.empty()) notes.push_back(without + "の端の図は無い（公開の標準に仕口の寸法が無い）。仕口と金物は特記・工作図で決める。");
           }
           return notes;
         });
  return pages;
}

}  // namespace sbr::doc
