// Lane beam2: see sbr/doc/BeamDetailCheck.h.
#include "CheckMemo.h"
#include "sbr/Probe.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/doc/BeamDetailCheck.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <optional>
#include <set>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepBndLib.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_ListOfShape.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "PublicSources.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
constexpr const char* kKey = "beam_detail";
constexpr double kAtSupport = 60;     // mm: this near a support is at it
constexpr double kSamePlace = 100;    // mm: a given place this near a read one is the same
constexpr double kBeamLine = 100;     // mm: a beam this near a wall's line is under it
constexpr double kUnitShear = 1.96;   // kN/m of a wall of 倍率 1
constexpr double kHair = 1e-9;

std::string num(double v, int decimals) {
  char text[64];
  std::snprintf(text, sizeof text, "%.*f", decimals, v);
  return text;
}
double cut(double v, int decimals) {
  const double k = std::pow(10.0, decimals);
  return std::round(v * k) / k;
}
void add(std::vector<std::string>& list, const std::string& text) {
  if (!text.empty() && std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
}
void addAll(std::vector<std::string>& list, const std::vector<std::string>& more) {
  for (const auto& t : more) add(list, t);
}
std::string joined(const std::vector<std::string>& list, const char* between = "／") {
  std::string out;
  for (const auto& t : list) out += (out.empty() ? "" : between) + t;
  return out;
}
std::string attr(const Object& o, const Document& d, const char* key) {
  if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
  const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def = ref ? d.findDefinition(ref->definitionId) : nullptr;
  if (def && def->objects.size() == 1)
    if (const auto it = def->objects[0].attributes.find(key); it != def->objects[0].attributes.end()) return it->second;
  return {};
}
std::optional<double> numberIn(const json& j, const char* key) {
  if (!j.is_object() || !j.contains(key) || !j.at(key).is_number()) return std::nullopt;
  return j.at(key).get<double>();
}
std::string stringIn(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
json part(const json& j, const char* key) { return j.is_object() && j.contains(key) ? j.at(key) : json(); }
json inputOf(const Document& document) {
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  const json own = part(all, kKey);
  return own.is_object() ? own : json::object();
}
std::string sourceWords(const json& j) {
  const std::string s = stringIn(j, "source");
  return s.empty() ? std::string("寸法の入力") : "出典：" + s;
}

// ---- a simply supported beam under point loads (x mm from the start, N)
using Loads = std::vector<std::pair<double, double>>;
Loads together(const Loads& a, const Loads& b, double times) {
  Loads out = a;
  if (times > 0)
    for (const auto& [x, n] : b) out.emplace_back(x, n * times);
  return out;
}
class SimpleBeam {
 public:
  SimpleBeam(Loads loads, double span) : loads_(std::move(loads)), span_(span) {
    std::sort(loads_.begin(), loads_.end());
    for (const auto& [x, n] : loads_) left_ += n * (span_ - x) / span_, right_ += n * x / span_;
    double force = 0, turn = 0;  // what is to the left of each load
    for (const auto& [x, n] : loads_) {
      force += n, turn += n * x;
      sums_.push_back({force, turn});
    }
    for (const auto& [x, n] : loads_) {
      (void)n;
      if (const double m = momentAt(x); m > most_) most_ = m, at_ = x;
    }
  }
  double left() const { return left_; }
  double right() const { return right_; }
  double most() const { return most_; }
  double mostAt() const { return at_; }
  double momentAt(double x) const {
    const auto it = std::lower_bound(loads_.begin(), loads_.end(), x, [](const auto& l, double v) { return l.first < v; });
    if (it == loads_.begin()) return left_ * x;
    const auto& s = sums_[static_cast<std::size_t>(it - loads_.begin()) - 1];
    return left_ * x - (s.first * x - s.second);
  }
  // The largest between a and b.
  double mostIn(double a, double b) const {
    double m = std::max(momentAt(a), momentAt(b));
    for (const auto& [x, n] : loads_) {
      (void)n;
      if (x > a && x < b) m = std::max(m, momentAt(x));
    }
    return m;
  }
  double sag(double ei) const {  // the largest, mm
    double most = 0;
    for (int i = 1; i < 200; ++i) {
      const double x = span_ * i / 200;
      double d = 0;
      for (const auto& [a, n] : loads_) {
        const double b = span_ - a, y = span_ - x;
        d += x <= a ? n * b * x * (span_ * span_ - b * b - x * x) : n * a * y * (span_ * span_ - a * a - y * y);
      }
      most = std::max(most, d / (6 * ei * span_));
    }
    return most;
  }

 private:
  Loads loads_;
  std::vector<std::pair<double, double>> sums_;
  double span_ = 1, left_ = 0, right_ = 0, most_ = 0, at_ = 0;
};

const std::vector<std::pair<std::string, std::string>>& jointKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds = {
      {"beam", "梁に掛ける仕口"}, {"through_column", "通し柱に差す仕口"}, {"splice", "継手"}, {"corner", "隅の仕口（柱の上で、ほかの梁と出会う端）"}};
  return kinds;
}
std::string jointName(const std::string& kind) {
  for (const auto& [k, name] : jointKinds())
    if (k == kind) return name;
  return kind == "section" ? "通っている所（横架材の断面で見る）" : kind;
}
const std::vector<std::pair<std::string, std::string>>& sagCases() {
  static const std::vector<std::pair<std::string, std::string>> list = {{"long", "長期・常時"}, {"long_snow", "長期・積雪時"}, {"short_snow", "短期・積雪時"}};
  return list;
}
bool isBeamKind(const std::string& k) {
  static const std::set<std::string> kinds = {"rim_beam", "floor_beam", "eave_beam", "roof_beam", "beam", "girder", "purlin", "ridge", "sloped_beam"};
  return kinds.count(k) > 0;
}

struct Case {
  const char *id, *label, *formula;
  bool shortTerm, snowTime;
  double s;   // S's factor
  bool wall;  // the walls on the beam at their 短期許容せん断耐力
};
// 令第82条第二号の表; the 地震時・暴風時 as the walls on the beam hand them down.
std::vector<Case> casesFor(const std::string& region) {
  if (region == "heavy")
    return {{"long_always", "長期・常時", "G＋P", false, false, 0, false},
            {"long_snow", "長期・積雪時", "G＋P＋0.7S", false, true, 0.7, false},
            {"short_snow", "短期・積雪時", "G＋P＋S", true, true, 1, false},
            {"short_wall", "短期・水平力時", "G＋P＋梁に載る耐力壁", true, false, 0, true},
            {"short_wall_snow", "短期・水平力時（積雪）", "G＋P＋0.35S＋梁に載る耐力壁", true, false, 0.35, true}};
  return {{"long_always", "長期・常時", "G＋P", false, false, 0, false},
          {"short_snow", "短期・積雪時", "G＋P＋S", true, true, 1, false},
          {"short_wall", "短期・水平力時", "G＋P＋梁に載る耐力壁", true, false, 0, true}};
}

struct Body {  // a member of the model, as a box
  std::string id, kind, name;
  double x0, y0, z0, x1, y1, z1;
  double from(bool alongX) const { return alongX ? x0 : y0; }
  double to(bool alongX) const { return alongX ? x1 : y1; }
  double line(bool alongX) const { return alongX ? (y0 + y1) / 2 : (x0 + x1) / 2; }
};

struct Place {  // where the section is cut
  double at = 0, half = 0;                  // mm from the span's start; half its length along the beam
  std::string left, right, post;            // who is there
  bool below = false;                       // lane structfig1: a post under it, its ほぞ in the beam's foot (looked at at a support only)
  std::vector<SectionCut> cuts;
  double loss = 0;                          // the given shares, added
  bool byLoss = false, given = false;
  bool shareTold = false;  // a share (0 too) of the whole 仕口 is told: its bolts are in it
  std::vector<std::string> how, missing, warnings;
  double factor = 1, inertia = 1;           // Ze / Z, Ie / I (inertia: of the cuts)
  // Lane windbeam1: what is left for the bending sideways and for the axial force; nothing: only a share of Z is given
  std::optional<double> weak = 1.0, area = 1.0;
  double weakInertia = 1;
  double weakLoss = 0, areaLoss = 0;
  bool weakOpen = false, areaOpen = false;
  bool row = false;                         // a row of like cuts (根太・垂木), looked at as if it went on from the first to the last
  std::string label;                        // instead of the place's coordinate
};
// Lane windbeam1: something that lies across a beam or in its top, as the model has it.
struct Lying {
  std::string rule, name;                   // joist | rafter | crossing | own (cut out of the beam itself)
  double at = 0, half = 0;                  // world mm along the beam
  std::optional<SectionCut> cut;            // the size, when the two bodies overlap in the model
  bool under = false;                       // it is under the beam
};

struct Joint {  // how the shear goes over at an end
  std::string kind;      // beam | through_column | splice | corner | section
  double area = 0;       // Ae
  double shape = 1.5;    // the 断面形状係数
  std::optional<double> hardwareKn;
  std::string text;
  std::vector<std::string> missing;
};

struct Wall {
  std::string id, floor, direction;
  double line = 0, from = 0, to = 0, height = 0, plus = 0, minus = 0;
  std::vector<std::string> missing;
  std::string text;
};
struct WallEffect {
  bool done = false;
  PanelEffect sum;
  json panels = json::array(), carried = json::array();
  std::vector<std::string> missing;
};
}  // namespace

// ---- the mechanics

NetSection netSection(double b, double h, const std::vector<SectionCut>& cuts) {
  std::vector<double> levels = {0, h};
  for (const auto& c : cuts) levels.push_back(std::clamp(c.top, 0.0, h)), levels.push_back(std::clamp(c.bottom, 0.0, h));
  std::sort(levels.begin(), levels.end());
  struct Strip { double top, bottom, width; };
  std::vector<Strip> strips;
  for (std::size_t i = 0; i + 1 < levels.size(); ++i) {
    const double t = levels[i], u = levels[i + 1];
    if (u - t < 1e-9) continue;
    std::vector<std::pair<double, double>> gone;
    for (const auto& c : cuts)
      if (c.top <= t + 1e-9 && c.bottom >= u - 1e-9 && c.right > c.left) gone.emplace_back(std::clamp(c.left, 0.0, b), std::clamp(c.right, 0.0, b));
    std::sort(gone.begin(), gone.end());
    double left = b, reach = 0;
    for (const auto& [a, z] : gone)
      if (z > reach) left -= z - std::max(a, reach), reach = z;
    if (left > 1e-9) strips.push_back({t, u, left});
  }
  NetSection out;
  double first = 0;
  for (const auto& s : strips) out.area += s.width * (s.bottom - s.top), first += s.width * (s.bottom - s.top) * (s.top + s.bottom) / 2;
  if (out.area <= 0) return out;
  const double axis = first / out.area;
  double reach = 0;
  for (const auto& s : strips) {
    const double t = s.bottom - s.top, d = (s.top + s.bottom) / 2 - axis;
    out.inertia += s.width * t * t * t / 12 + s.width * t * d * d;
    reach = std::max({reach, std::abs(s.top - axis), std::abs(s.bottom - axis)});
  }
  out.modulus = reach > 0 ? out.inertia / reach : 0;
  return out;
}

PanelEffect pushOnBeam(double span, std::vector<std::pair<double, double>> loads) {
  PanelEffect out;
  if (span <= 0) return out;
  std::sort(loads.begin(), loads.end());
  for (const auto& [x, p] : loads) out.onStartKn += p * (span - x) / span, out.onEndKn += p * x / span;
  double q = out.onStartKn, m = 0, at = 0;  // kN, kN·mm: what is left of `at`
  bool first = true;
  const auto go = [&](double to) {
    if (to - at <= 1e-9) return;
    if (first) out.startKn = std::abs(q), first = false;
    out.endKn = std::abs(q);
    out.shearKn = std::max(out.shearKn, std::abs(q));
    m += q * (to - at), at = to;
    out.momentKnm = std::max(out.momentKnm, std::abs(m) / 1000);
  };
  for (const auto& [x, p] : loads) go(x), q -= p;
  if (at < span - 1e-9) go(span);
  return out;
}

namespace {
// A wall pushed toward + lifts at its start and presses at its end.
std::vector<std::pair<double, double>> pairsOf(double span, const std::vector<BeamPanel>& panels) {
  std::vector<std::pair<double, double>> out;
  for (const auto& p : panels) {
    const double a = std::clamp(p.fromMm, 0.0, span), b = std::clamp(p.toMm, 0.0, span), force = p.shearKnM * p.heightMm / 1000;
    if (b - a > 1e-9 && force != 0) out.emplace_back(a, -force), out.emplace_back(b, force);
  }
  return out;
}
}  // namespace
PanelEffect panelsOnBeam(double span, const std::vector<BeamPanel>& panels) { return pushOnBeam(span, pairsOf(span, panels)); }

double jointArea(double netArea, double jointDepth, double beamDepth) { return beamDepth > 0 ? netArea * jointDepth / beamDepth : 0; }

// ---- the inputs

Status setBeamDetail(Modeler& modeler, const std::string& text) {
  return modeler.setProjectOutlineData(kKey, text, "", "", "梁の欠き取り・仕口・たわみの入力");
}

Result<std::string> beamDetailText(const Document& document, const std::string& edit) {
  using R = Result<std::string>;
  const json e = json::parse(edit, nullptr, false);
  if (!e.is_object()) return R::failure("梁の欠き取り・仕口の入力は object です（notches・places・parallel・sag_section・joints・ends・sag_limits・walls）");
  json all = inputOf(document);
  std::string wrong;
  const auto fail = [&](const std::string& t) {
    if (wrong.empty()) wrong = t;
  };
  const auto keys = [&](const json& j, const std::string& where, const std::set<std::string>& known) {
    if (!j.is_object()) return fail(where + "は object です"), false;
    for (const auto& [k, v] : j.items()) {
      (void)v;
      if (!known.count(k)) return fail(where + "に「" + k + "」という項目はありません"), false;
    }
    return true;
  };
  const auto number = [&](const json& j, const char* key, const std::string& where, double least, double most, bool needed) {
    if (!j.contains(key)) {
      if (needed) fail(where + "に " + key + " が要ります");
      return;
    }
    const auto v = numberIn(j, key);
    if (!v || !std::isfinite(*v) || *v < least || *v > most) fail(where + "の " + key + " は " + num(least, least < 1 && least > 0 ? 2 : 0) + "〜" + num(most, 0) + " の数です");
  };
  const auto source = [&](const json& j, const std::string& where, bool needed) {
    if (!j.contains("source") && !needed) return;
    const std::string s = stringIn(j, "source");
    if (s.empty() || s.size() > 300 || s.find('\n') != std::string::npos) fail(where + "の値の出典が要ります（1行、100 字まで。書名と章、メーカーの資料など）");
  };
  std::set<std::string> members;
  for (const auto& o : document.objects()) {
    if (!isBeamKind(attr(o, document, "kind"))) continue;
    members.insert("member:" + o.id);
    if (const auto it = o.attributes.find("frame_key"); it != o.attributes.end()) members.insert("member:" + it->second);
  }
  // Each key of a map: checked by `one`, put over what is there; null takes it away.
  const auto map = [&](const char* name, const std::function<void(const std::string&, const json&, bool)>& one) {
    if (!e.contains(name)) return;
    const json& given = e.at(name);
    if (given.is_null()) {
      all.erase(name);
      return;
    }
    if (!given.is_object()) return fail(std::string(name) + " は {鍵: 値} の object です");
    json kept = all.contains(name) ? all.at(name) : json::object();
    for (const auto& [key, j] : given.items()) {
      if (j.is_null() || j.empty()) {
        kept.erase(key);
        continue;
      }
      one(key, j, kept.contains(key));
      kept[key] = j;
    }
    if (kept.empty()) all.erase(name);
    else all[name] = kept;
  };
  const auto joint = [&](const json& j, const std::string& where) {
    if (!keys(j, where, {"sizes", "round", "hardware_kn", "source"})) return;
    source(j, where, true);
    if (j.contains("sizes") == j.contains("hardware_kn")) return fail(where + "は、断面の寸法（sizes）か、金物の短期許容せん断耐力（hardware_kn）の、どちらか一方を入れます");
    if (j.contains("round") && !j.at("round").is_boolean()) fail(where + "の round は true か false です");
    number(j, "hardware_kn", where, 0.01, 1000, false);
    if (!j.contains("sizes")) return;
    if (!j.at("sizes").is_array() || j.at("sizes").empty()) return fail(where + "の sizes は、梁せいごとの寸法の並びです");
    for (const auto& s : j.at("sizes")) {
      if (!keys(s, where + "の寸法", {"depth_mm", "width_mm", "b_mm", "d_mm", "a0_mm2", "ae_mm2"})) return;
      const bool direct = s.contains("ae_mm2");
      if (direct && (s.contains("b_mm") || s.contains("d_mm") || s.contains("a0_mm2"))) return fail(where + "の寸法は、b_mm・d_mm（と a0_mm2）か、ae_mm2 の、どちらか一方です");
      number(s, "ae_mm2", where + "の寸法", 1, 1e6, false);
      number(s, "b_mm", where + "の寸法", 1, 1000, !direct);
      number(s, "d_mm", where + "の寸法", 1, 2000, !direct);
      number(s, "a0_mm2", where + "の寸法", 1, 1e6, false);
      number(s, "depth_mm", where + "の寸法", 1, 2000, false);
      number(s, "width_mm", where + "の寸法", 1, 1000, false);
    }
  };
  if (!keys(e, "梁の欠き取り・仕口の入力", {"notches", "places", "parallel", "sag_section", "joints", "ends", "sag_limits", "walls"})) return R::failure(wrong);
  map("notches", [&](const std::string& key, const json& j, bool) {
    const std::string where = "欠き取り「" + key + "」";
    if (key == "bolt") {
      if (!keys(j, where, {"diameter_mm", "from_top_mm", "source"})) return;
      number(j, "diameter_mm", where, 0, 100, true);
      number(j, "from_top_mm", where, 1, 2000, false);
      return;
    }
    const bool resting = key == "joist" || key == "rafter" || key == "crossing";
    if (key != "beam_side" && key != "post_top" && !resting)
      return fail(where + "：beam_side（横から掛かる梁）・post_top（上に立つ柱のほぞ）・joist（根太）・rafter（垂木）・crossing（上下に渡る梁＝渡りあご）・bolt（ボルトの穴）のどれかです");
    if (!keys(j, where, {"loss", "weak_loss", "area_loss", "least_depth_mm", "across_mm", "down_mm", "source"})) return;
    const bool loss = j.contains("loss");
    if (loss == (j.contains("across_mm") || j.contains("down_mm"))) return fail(where + "は、断面係数の失われる割合（loss）か、欠き取りの寸法（across_mm・down_mm）の、どちらか一方です");
    if (!loss && (j.contains("weak_loss") || j.contains("area_loss"))) return fail(where + "：weak_loss・area_loss は、割合（loss）で入れる時だけです（寸法からは計算します）");
    number(j, "loss", where, 0, 1, false), number(j, "weak_loss", where, 0, 1, false), number(j, "area_loss", where, 0, 1, false);
    number(j, "least_depth_mm", where, 1, 2000, false);
    number(j, "across_mm", where, 1, 1000, !loss && !resting);
    number(j, "down_mm", where, resting ? 0 : 1, 2000, !loss);
    source(j, where, loss);
  });
  map("parallel", [&](const std::string& key, const json& j, bool kept) {
    const std::string where = "並列材「" + key + "」";
    if (!kept && !members.count(key)) return fail(where + "：member:<梁の id か frame_key> で書きます");
    if (!keys(j, where, {"panel", "source"})) return;
    if (!j.contains("panel") || !j.at("panel").is_boolean()) return fail(where + "の panel は、構造用合板か同等以上の面材を張るなら true、張らないなら false です");
    if (stringIn(j, "source").empty()) return fail(where + "：荷重を分けて負担するために並べた材と見る根拠と出典が要ります（告示第1452号のただし書の条件。人が確かめた時だけ入れます）");
    source(j, where, true);
  });
  map("places", [&](const std::string& key, const json& j, bool kept) {
    const std::string where = "場所ごとの欠き取り「" + key + "」";
    if (!kept && !members.count(key)) return fail(where + "：member:<梁の id か frame_key> で書きます");
    if (!j.is_array()) return fail(where + "は、場所の並びです");
    for (const auto& p : j) {
      if (!keys(p, where, {"at_mm", "along_mm", "loss", "weak_loss", "area_loss", "cuts", "source"})) return;
      number(p, "at_mm", where, -1e7, 1e7, true);
      number(p, "along_mm", where, 0, 2000, false);
      number(p, "loss", where, 0, 1, false), number(p, "weak_loss", where, 0, 1, false), number(p, "area_loss", where, 0, 1, false);
      if (!p.contains("loss") && (p.contains("weak_loss") || p.contains("area_loss"))) return fail(where + "：weak_loss・area_loss は、割合（loss）で入れる時だけです");
      if (p.contains("loss") == p.contains("cuts")) return fail(where + "は、loss か cuts の、どちらか一方です");
      source(p, where, p.contains("loss") && numberIn(p, "loss").value_or(1) > 0);
      if (!p.contains("cuts")) continue;
      if (!p.at("cuts").is_array() || p.at("cuts").empty()) return fail(where + "の cuts は、欠き取りの並びです");
      for (const auto& c : p.at("cuts")) {
        if (!keys(c, where + "の cuts", {"face", "across_mm", "down_mm"})) return;
        const std::string face = stringIn(c, "face");
        if (face != "left" && face != "right" && face != "top" && face != "bottom") return fail(where + "の cuts の face は left・right・top・bottom です");
        number(c, "across_mm", where + "の cuts", 1, 1000, true);
        number(c, "down_mm", where + "の cuts", 1, 2000, true);
      }
    }
  });
  map("joints", [&](const std::string& key, const json& j, bool) {
    if (jointName(key) == key || key == "section") return fail("継手・仕口「" + key + "」：beam・through_column・splice・corner のどれかです");
    joint(j, "継手・仕口「" + jointName(key) + "」");
  });
  map("ends", [&](const std::string& key, const json& j, bool kept) {
    const std::string where = "梁の端「" + key + "」";
    const std::size_t last = key.rfind('/'), before = last == std::string::npos || last == 0 ? std::string::npos : key.rfind('/', last - 1);
    bool ok = before != std::string::npos && (key.substr(last + 1) == "start" || key.substr(last + 1) == "end") && last > before + 1 && last - before <= 4;
    if (ok)
      for (std::size_t i = before + 1; i < last; ++i) ok = ok && key[i] >= '0' && key[i] <= '9';
    if (!ok || (!kept && !members.count(key.substr(0, before)))) return fail(where + "：member:<梁の id か frame_key>/<支えの間の番号 1〜>/start か end で書きます");
    if (j.contains("section")) {
      if (j.size() != 1 || j.at("section") != true) fail(where + "：横架材の断面で見る時は {\"section\": true} だけです");
      return;
    }
    joint(j, where);
  });
  map("walls", [&](const std::string& key, const json& j, bool) {
    const std::string where = "耐力壁「" + key + "」";
    if (!keys(j, where, {"plus_kn_m", "minus_kn_m", "source"})) return;
    number(j, "plus_kn_m", where, 0, 100, true);
    number(j, "minus_kn_m", where, 0, 100, true);
    source(j, where, true);
  });
  for (const char* whole : {"sag_section", "sag_limits"}) {
    if (!e.contains(whole)) continue;
    const json& j = e.at(whole);
    if (j.is_null() || j.empty()) {
      all.erase(whole);
      continue;
    }
    if (std::string(whole) == "sag_section") {
      const std::string where = "たわみの断面二次モーメントの残り";
      if (!keys(j, where, {"other", "both_and_post", "source"})) break;
      number(j, "other", where, 0.01, 1, true);
      source(j, where, true);
      if (j.contains("both_and_post")) {
        const json& b = j.at("both_and_post");
        if (!keys(b, where + "（両側の梁と柱）", {"shallow", "deep", "depth_mm"})) break;
        for (const char* k : {"shallow", "deep"}) number(b, k, where, 0.01, 1, true);
        number(b, "depth_mm", where, 1, 2000, true);
      }
    } else {
      const std::string where = "たわみの限度";
      if (!keys(j, where, {"floor", "roof", "source"})) break;
      source(j, where, true);
      for (const char* role : {"floor", "roof"}) {
        if (!j.contains(role)) continue;
        if (!keys(j.at(role), where, {"long", "long_snow", "short_snow"})) break;
        for (const auto& [name, label] : sagCases()) {
          if (!j.at(role).contains(name)) continue;
          const json& one = j.at(role).at(name);
          if (!keys(one, where + "（" + label + "）", {"ratio", "abs_mm", "creep"})) break;
          number(one, "ratio", where + "（" + label + "）", 1, 10000, true);
          number(one, "abs_mm", where + "（" + label + "）", 0.1, 1000, false);
          if (name == "long" && one.contains("creep")) fail(where + "（長期・常時）の変形増大係数は、告示第1459号の 2 を使います（入れません）");
          number(one, "creep", where + "（" + label + "）", 1, 10, name != "long");
          if (name == "long" && std::string(role) == "floor" && numberIn(one, "ratio").value_or(250) < 250) fail(where + "（床・長期）は、告示第1459号の 1/250 より緩くできません");
        }
      }
    }
    all[whole] = j;
  }
  if (!wrong.empty()) return R::failure(wrong);
  return all.dump();
}

// ---- the check

namespace {
class BeamDetail {
 public:
  BeamDetail(const Document& document, const BeamDetailSources& sources)
      : d_(document), sources_(sources), in_(inputOf(document)), snow_(memberSnow(document)), spans_(beamSpanForces(document, snow_.load)) {
    for (const auto& o : d_.objects()) {
      const std::string kind = attr(o, d_, "kind");
      const bool post = kind == "column" || kind == "through_column" || kind == "roof_post", light = kind == "joist" || kind == "rafter";
      if ((!post && !light && !isBeamKind(kind)) || o.shape.IsNull()) continue;
      const Bnd_Box box = construction::lineBounds(d_, o);
      if (box.IsVoid()) continue;
      Body b{o.id, kind, o.name, 0, 0, 0, 0, 0, 0};
      box.Get(b.x0, b.y0, b.z0, b.x1, b.y1, b.z1);
      if (post) posts_.push_back(b);
      else if (light) small_.push_back(b);
      else beams_[b.id] = b;
    }
    for (std::size_t i = 0; i < spans_.size(); ++i)
      if (runs_.empty() || spans_[runs_.back()].id != spans_[i].id) runs_.push_back(i);
    {
      SBR_PROBE("beam_details: walls");
      readWalls();
    }
    for (auto& e : effects_) e.resize(spans_.size());
  }
  std::string report();

 private:
  void readWalls();
  std::string nameOf(const BeamSpanForces& b) const { return b.name + " " + num(b.widthMm, 0) + "×" + num(b.depthMm, 0); }
  std::vector<std::string> keysOf(const BeamSpanForces& b) const {
    std::vector<std::string> names;
    for (const auto& id : b.pieces)
      if (const Object* o = d_.find(id))
        if (const auto it = o->attributes.find("frame_key"); it != o->attributes.end() && !it->second.empty()) names.push_back("member:" + it->second);
    for (const auto& id : b.pieces) names.push_back("member:" + id);
    return names;
  }
  const std::vector<Lying>& lyingOn(const BeamSpanForces& b) const;
  // The factor of Fb a person says the 並列材 has (告示第1452号ただし書), and its words.
  double parallelOf(const BeamSpanForces& b, const std::vector<std::string>& keys, std::string& text, std::string& warning) const;
  std::vector<Place> placesOf(const BeamSpanForces& b, const std::vector<std::string>& keys, std::optional<std::size_t> support = {}) const;
  // Lane structfig1: a 登り梁 that stops at a level beam's side, its foot well under that one's top.
  static bool liesBeside(const BeamSpanForces& sloped, const BeamSpanForces& b) {
    if (sloped.runStartMm > b.lineMm + b.widthMm / 2 + kSamePlace || sloped.runEndMm < b.lineMm - b.widthMm / 2 - kSamePlace) return false;
    const double foot = sloped.topAt(std::clamp(b.lineMm, sloped.runStartMm, sloped.runEndMm)) - sloped.depthMm / sloped.cosine();
    return foot < b.topMm - b.depthMm / 3 && foot > b.topMm - b.depthMm - sloped.depthMm && !(sloped.runStartMm < b.lineMm - kSamePlace && sloped.runEndMm > b.lineMm + kSamePlace);
  }
  Joint jointFrom(const json& given, const std::string& kind, const BeamSpanForces& b) const;
  Joint endOf(const BeamSpanForces& b, const std::vector<std::string>& keys, std::size_t index, bool atEnd) const;
  std::vector<double> splicesIn(const BeamSpanForces& b) const;
  const WallEffect& effect(std::size_t span, int push);
  bool postInside(const BeamSpanForces& b) const {
    for (const auto& p : posts_)
      if (std::abs(p.line(b.alongX) - b.lineMm) <= kBeamLine && std::abs(p.z0 - b.topMm) <= 80) {
        const double at = (p.from(b.alongX) + p.to(b.alongX)) / 2;
        if (at > b.fromMm + kAtSupport && at < b.toMm - kAtSupport) return true;
      }
    return false;
  }

  const Document& d_;
  const BeamDetailSources& sources_;
  json in_;
  MemberSnow snow_;
  std::vector<BeamSpanForces> spans_;
  std::vector<std::size_t> runs_;  // each run's first span
  std::map<std::string, Body> beams_;
  std::vector<Body> posts_, small_;          // small_: the 根太 and 垂木
  mutable std::map<std::string, std::vector<Lying>> lying_;  // by the run's id
  std::vector<Wall> walls_;
  std::map<std::string, double> levels_;  // the wall calculation's storey -> its floor's height
  std::string noWalls_;                   // why the walls on the beams cannot be read
  std::vector<std::string> wallMissing_;
  std::array<std::vector<WallEffect>, 4> effects_;
};

void BeamDetail::readWalls() {
  if (d_.settings().wallCalculation.empty() || d_.settings().wallCalculation == "{}") {
    noWalls_ = "梁の上に柱が立っていますが、壁量計算の入力が無いので、梁に載る耐力壁があるか分かりません（建築 › 木造の壁量）";
    return;
  }
  const auto made = construction::checkWallQuantity(d_, "{}");
  if (!made) {
    noWalls_ = "梁に載る耐力壁：壁量計算が読めません（" + made.error() + "）";
    return;
  }
  const json report = json::parse(*made), calc = json::parse(construction::normalizeWallInputs(d_.settings().wallCalculation));
  const json floors = calc.value("floors", json::array()), table = calc.value("table_snapshot", json());
  const json entries = table.is_object() ? table.value("entries", json::object()) : json::object();
  std::map<std::string, json> inputs;
  for (const auto& w : calc.value("walls", json::array())) inputs[w.at("id").get<std::string>()] = w;
  for (std::size_t f = 1; f < floors.size(); ++f) {
    const std::string floor = floors[f].at("id");
    for (const auto& l : d_.settings().levels)
      if (levelNameOfFloor(l.name, floor) && (!levels_.count(floor) || l.elevation < levels_[floor])) levels_[floor] = l.elevation;
    if (!levels_.count(floor) && std::any_of(inputs.begin(), inputs.end(), [&](const auto& w) { return w.second.value("floor", std::string()) == floor; }))
      noWalls_ = floors[f].value("name", floor) + " の床の高さ（レベル「" + floor + "FL」など）が無いので、上の階の耐力壁を受ける梁を探せません", add(wallMissing_, noWalls_);
  }
  for (std::size_t f = 1; f < floors.size(); ++f)
    if (!floors[f].value("walls_complete", false)) add(wallMissing_, "壁量計算の " + floors[f].value("name", floors[f].at("id").get<std::string>()) + " の耐力壁が「全部入れた」になっていないので、梁に載る耐力壁が全部か分かりません");
  const json own = in_.value("walls", json::object());
  for (const auto& r : report.value("walls", json::array())) {
    Wall w;
    w.id = r.at("id"), w.floor = r.at("floor"), w.direction = r.at("direction");
    if (!levels_.count(w.floor) || !r.contains("start") || !r.contains("end")) {
      if (levels_.count(w.floor)) add(wallMissing_, "壁 " + w.id + "：位置が読めないので、どの梁に載るか分かりません");
      continue;
    }
    const std::size_t along = w.direction == "X" ? 0 : 1;
    const double a = r.at("start").at(along), b = r.at("end").at(along);
    w.from = std::min(a, b), w.to = std::max(a, b), w.line = r.at("start").at(1 - along);
    const json input = inputs.count(w.id) ? inputs.at(w.id) : json::object();
    w.height = numberIn(input, "height_mm").value_or(0);
    if (w.height <= 0) w.missing.push_back("壁 " + w.id + "：横架材の上端の間の高さ（壁量計算の壁の高さ）が未入力です");
    if (own.contains(w.id)) {
      w.plus = own.at(w.id).at("plus_kn_m"), w.minus = own.at(w.id).at("minus_kn_m");
      w.text = "入力（" + sourceWords(own.at(w.id)) + "）";
    } else if (const auto it = sources_.walls.find(w.id); it != sources_.walls.end()) {
      w.plus = it->second.plusKnM, w.minus = it->second.minusKnM;
      w.text = sources_.wallSource;
    } else if (sources_.linked) {
      w.missing.push_back("壁 " + w.id + "の短期許容せん断耐力（鉛直構面の検討）" + (sources_.wallWhy.empty() ? std::string() : "：" + sources_.wallWhy));
    } else if (r.value("status", std::string()) != "evaluated") {
      std::string why;
      for (const auto& s : r.value("reasons", json::array())) why += (why.empty() ? "" : "／") + s.get<std::string>();
      w.missing.push_back("壁 " + w.id + "：壁量計算で未評価です（" + why + "）");
    } else {
      bool single = false;
      std::string name;
      for (const char* key : {"spec", "spec2"}) {
        const std::string spec = stringIn(input, key);
        if (r.value("kind", std::string()) == "semi" || !entries.contains(spec) || !entries.at(spec).value("brace", false)) continue;
        name = entries.at(spec).value("name", spec);
        single = spec.find("cross") == std::string::npos && name.find("たすき") == std::string::npos;
      }
      if (single)
        w.missing.push_back("壁 " + w.id + "（" + name + "）：片掛けの筋かいは押す向きで強さが違い、壁倍率はその平均の 1 つの値です。向きごとの短期許容せん断耐力 kN/m と出典を入れます（耐力壁の表）");
      else
        w.plus = w.minus = r.at("ratio").get<double>() * kUnitShear, w.text = "倍率 " + num(r.at("ratio"), 2) + " × " + num(kUnitShear, 2) + " kN/m";
    }
    walls_.push_back(std::move(w));
  }
}

// What the walls put on a span for one push (0 X+, 1 X-, 2 Y+, 3 Y-): those that stand on it, and those on the beams it carries,
// whose reaction (with its way, up or down) comes as a point load.
const WallEffect& BeamDetail::effect(std::size_t s, int push) {
  WallEffect& out = effects_[static_cast<std::size_t>(push)][s];
  if (out.done) return out;
  out.done = true;  // (a loop of beams holding each other up adds nothing)
  const BeamSpanForces& b = spans_[s];
  const double span = b.toMm - b.fromMm;
  if (b.spanMm <= 0 || span <= 0) return out;
  const bool reverse = push % 2 == 1;
  const bool firstSpan = s == 0 || spans_[s - 1].id != b.id, lastSpan = s + 1 == spans_.size() || spans_[s + 1].id != b.id;
  const char* const past = "支えの外へ持ち出した所に載る耐力壁の力は、見ていません（別に計算します）";
  std::vector<std::pair<double, double>> loads;
  // A post stands on it and the walls are not all known: one of those may be on it (told to the beams that carry this one too).
  if (b.floorBeam && postInside(b)) {
    if (!noWalls_.empty()) add(out.missing, noWalls_);
    addAll(out.missing, wallMissing_);
  }
  if (b.alongX == (push < 2)) {
    std::vector<BeamPanel> panels;
    for (const auto& w : walls_) {
      if ((w.direction == "X") != b.alongX || std::abs(w.line - b.lineMm) > kBeamLine || std::abs(b.topMm - levels_.at(w.floor)) > 400) continue;
      if ((firstSpan && std::min(w.to, b.fromMm) - std::max(w.from, b.runStartMm) > kAtSupport) || (lastSpan && std::min(w.to, b.runEndMm) - std::max(w.from, b.toMm) > kAtSupport)) add(out.missing, past);
      if (std::min(w.to, b.toMm) - std::max(w.from, b.fromMm) <= kAtSupport) continue;
      addAll(out.missing, w.missing);
      // An end this near a support stands on it.
      const auto on = [&](double x) { return std::abs(x - b.fromMm) <= kAtSupport ? 0.0 : std::abs(x - b.toMm) <= kAtSupport ? span : x - b.fromMm; };
      panels.push_back({on(w.from), on(w.to), reverse ? -w.minus : w.plus, w.height});
      out.panels.push_back({{"id", w.id}, {"from_mm", cut(std::max(w.from, b.fromMm), 0)}, {"to_mm", cut(std::min(w.to, b.toMm), 0)}, {"plus_kn_m", cut(w.plus, 3)},
                            {"minus_kn_m", cut(w.minus, 3)}, {"height_mm", cut(w.height, 0)}, {"text", w.text}});
    }
    loads = pairsOf(span, panels);
  }
  for (std::size_t t = 0; t < spans_.size(); ++t)
    for (const std::size_t e : {std::size_t{0}, std::size_t{1}}) {
      if (spans_[t].onRun[e] != b.id) continue;
      const double at = spans_[t].onRunMm[e] - b.fromMm;
      // Over a support shared by two spans: the span that starts there passes it on down.
      const bool outside = (at < -kAtSupport && firstSpan) || (at > span + kAtSupport && lastSpan);
      if (!outside && (at < -kAtSupport || at > span + kAtSupport || (at >= span - kAtSupport && !lastSpan))) continue;
      const WallEffect& u = effect(t, push);
      if (outside && std::abs(e == 0 ? u.sum.onStartKn : u.sum.onEndKn) > 1e-9) add(out.missing, past);
      if (outside) {
        addAll(out.missing, u.missing);
        continue;
      }
      addAll(out.missing, u.missing);
      const double p = e == 0 ? u.sum.onStartKn : u.sum.onEndKn;
      if (std::abs(p) <= 1e-9) continue;
      const double x = at <= kAtSupport ? 0 : at >= span - kAtSupport ? span : at;
      loads.emplace_back(x, p);
      if (x > 0 && x < span) out.carried.push_back({{"from", nameOf(spans_[t])}, {"id", spans_[t].id}, {"at_mm", cut(spans_[t].onRunMm[e], 0)}, {"kn", cut(p, 3)}});
    }
  out.sum = pushOnBeam(span, loads);
  return out;
}

double BeamDetail::parallelOf(const BeamSpanForces& b, const std::vector<std::string>& keys, std::string& text, std::string& warning) const {
  const json given = in_.value("parallel", json::object());
  for (const auto& key : keys) {
    if (!given.contains(key)) continue;
    const bool panel = given.at(key).value("panel", false);
    const std::string kind = beamStrengthOf(d_, b.kind).rowKind, name = panel ? "面材を張る" : "面材なし";
    const double k = parallelFactor(kind, panel);
    if (k > 1) text = "並列材 Fb ×" + num(k, 2) + "（" + name + "。" + (kind.empty() ? "" : kind + "。") + "人が示した根拠：" + stringIn(given.at(key), "source") + "）";
    else warning = "並列材と入れてありますが、" + (kind.empty() ? std::string("Fb を値で入れた材") : kind) + "（" + name + "）には、告示第1452号のただし書の割増しがありません（1 倍のまま）";
    return k;
  }
  return 1;
}

// What lies on the run's beams (根太・垂木, a beam that passes over or under: 渡りあご) and what is cut out of them, as the model has it.
// Two bodies that overlap: the box round the common part is what is cut. Two that only touch: the size cannot be read.
const std::vector<Lying>& BeamDetail::lyingOn(const BeamSpanForces& b) const {
  if (const auto it = lying_.find(b.id); it != lying_.end()) return it->second;
  std::vector<Lying>& out = lying_[b.id];
  const double width = b.widthMm, depth = b.depthMm, lo = b.lineMm - width / 2, hi = b.lineMm + width / 2, foot = b.topMm - depth;
  constexpr double kTouch = 5, kLeast = 0.5;
  const auto cutOf = [&](double t0, double t1, double z0, double z1) {
    return SectionCut{std::clamp(t0 - lo, 0.0, width), std::clamp(t1 - lo, 0.0, width), std::clamp(b.topMm - z1, 0.0, depth), std::clamp(b.topMm - z0, 0.0, depth)};
  };
  const auto put = [&](const std::string& rule, const std::string& name, const Body& o, std::optional<SectionCut> cut, bool under, std::optional<std::pair<double, double>> along = {}) {
    const double a = along ? along->first : o.from(b.alongX), z = along ? along->second : o.to(b.alongX);
    for (auto& l : out)
      if (l.rule == rule && std::abs(l.at - (a + z) / 2) < 1 && l.under == under) {  // the next piece of the same line
        if (l.cut && cut) l.cut = SectionCut{std::min(l.cut->left, cut->left), std::max(l.cut->right, cut->right), std::min(l.cut->top, cut->top), std::max(l.cut->bottom, cut->bottom)};
        else l.cut.reset();
        return;
      }
    out.push_back({rule, name, (a + z) / 2, (z - a) / 2, cut, under});
  };
  // level members across the beam: by their boxes
  const auto level = [&](const Body& o, const std::string& rule, const std::string& name) {
    const double t0 = o.from(!b.alongX), t1 = o.to(!b.alongX);
    if (t1 < lo + kLeast || t0 > hi - kLeast || o.to(b.alongX) < b.runStartMm || o.from(b.alongX) > b.runEndMm) return;
    if (o.z1 > b.topMm + kLeast && o.z0 > foot && o.z0 <= b.topMm + kTouch) {
      std::optional<SectionCut> cut;
      if (o.z0 < b.topMm - kLeast) cut = cutOf(t0, t1, o.z0, b.topMm);
      put(rule, name, o, cut, false);
    } else if (rule == "crossing" && o.z0 < foot - kLeast && o.z1 < b.topMm && o.z1 >= foot - kTouch) {
      std::optional<SectionCut> cut;
      if (o.z1 > foot + kLeast) cut = cutOf(t0, t1, foot, o.z1);
      put(rule, name, o, cut, true);
    }
  };
  for (const auto& [id, o] : beams_) {
    if (o.kind == "sloped_beam" || b.rise != 0) continue;  // lane structfig1: below, by the bodies; what is on a 登り梁 is the roof
    if (std::find(b.pieces.begin(), b.pieces.end(), id) != b.pieces.end()) continue;
    const bool across = o.to(!b.alongX) - o.from(!b.alongX) > o.to(b.alongX) - o.from(b.alongX);
    // (at the same height it butts in: 仕口, not 渡りあご; one that stops at the beam's face butts in too)
    if (!across || std::abs(o.z1 - b.topMm) <= 80 || o.from(!b.alongX) > hi - kSamePlace / 2 || o.to(!b.alongX) < lo + kSamePlace / 2) continue;
    level(o, "crossing", o.name.empty() ? "梁" : o.name);
  }
  std::vector<const Body*> lying;
  if (b.rise == 0) {
    for (const Body& o : small_) lying.push_back(&o);
    for (const std::size_t r : runs_) {  // lane structfig1: a 登り梁 that lies on it (one that stops at its side is a 仕口: placesOf)
      const BeamSpanForces& s = spans_[r];
      if (s.rise == 0 || s.alongX == b.alongX || liesBeside(s, b)) continue;
      for (const auto& id : s.pieces)
        if (const auto it = beams_.find(id); it != beams_.end()) lying.push_back(&it->second);
    }
  }
  for (const Body* each : lying) {
    const Body& o = *each;
    const bool sloped = o.kind == "sloped_beam";
    if (o.to(b.alongX) - o.from(b.alongX) > o.to(!b.alongX) - o.from(!b.alongX)) continue;  // it runs along the beam
    if (o.kind == "joist") {
      level(o, "joist", "根太");
      continue;
    }
    // 垂木: sloped, by the common part of the two bodies
    if (o.from(!b.alongX) > hi || o.to(!b.alongX) < lo || o.to(b.alongX) < b.runStartMm || o.from(b.alongX) > b.runEndMm || o.z0 > b.topMm + kTouch || o.z1 < foot) continue;
    const Object* rafter = d_.find(o.id);
    for (const auto& id : b.pieces) {
      const Object* piece = d_.find(id);
      if (!rafter || !piece || !beams_.count(id)) continue;
      const Body& mine = beams_.at(id);
      if (o.to(b.alongX) < mine.from(b.alongX) || o.from(b.alongX) > mine.to(b.alongX)) continue;
      try {
        const TopoDS_Shape one = d_.worldShape(*rafter), two = d_.worldShape(*piece);
        // Lane structfig1: kept by the two bodies' exact content and place (CheckMemo.h): the same answer, asked of OCCT once. A house tried with one wall more
        // asked for all of it again.
        namespace memo = construction::checkmemo;
        const std::string left = memo::shapeKey(one), right = memo::shapeKey(two), key = left.empty() || right.empty() ? std::string() : left + right;
        const memo::Shared shared = memo::remember("lying_common", key, std::function<memo::Shared()>([&] {
          memo::Shared s;
          TopTools_ListOfShape first, second;
          first.Append(one), second.Append(two);
          BRepAlgoAPI_Common common;
          common.SetArguments(first), common.SetTools(second), common.SetNonDestructive(true);
          common.Build();
          if (common.IsDone() && TopExp_Explorer(common.Shape(), TopAbs_SOLID).More()) BRepBndLib::AddOptimal(common.Shape(), s.box, false, false);
          return s;
        }));
        if (!shared.box.IsVoid()) {
          double x0, y0, z0, x1, y1, z1;
          shared.box.Get(x0, y0, z0, x1, y1, z1);
          if (z1 - z0 > kLeast && b.topMm - z0 > kLeast) {
            put(sloped ? "crossing" : "rafter", sloped ? "登り梁" : "垂木", o, cutOf(b.alongX ? y0 : x0, b.alongX ? y1 : x1, z0, b.topMm), false);
            break;
          }
        }
        const double apart = memo::remember("lying_apart", key, std::function<double()>([&] {
          BRepExtrema_DistShapeShape between(one, two);
          return between.IsDone() ? between.Value() : 1e300;
        }));
        if (apart <= kTouch) {
          put(sloped ? "crossing" : "rafter", sloped ? "登り梁" : "垂木", o, std::nullopt, false);
          break;
        }
      } catch (const Standard_Failure&) {  // the two could not be put together: as if they touched (the size is asked for)
        put(sloped ? "crossing" : "rafter", sloped ? "登り梁" : "垂木", o, std::nullopt, false);
        break;
      }
    }
  }
  // cut out of the beam itself (Recipe.h LinearMember::cuts: the whole width, in its own (along, up) plane)
  for (const auto& id : b.pieces) {
    const Object* piece = d_.find(id);
    if (!piece) continue;
    const auto expanded = construction::frameMemberObject(d_, *piece);
    const Object& own = expanded ? *expanded : *piece;
    const auto* m = std::get_if<LinearMember>(&own.recipe.base);
    if (!m || m->cuts.empty() || m->start.Distance(m->end) < 1) continue;
    const gp_Trsf world = d_.parentTransform(*piece) * own.transform;
    const gp_Pnt start = m->start.Transformed(world), end = m->end.Transformed(world);
    const double way = (b.alongX ? end.X() - start.X() : end.Y() - start.Y()) / start.Distance(end);
    for (const auto& c : m->cuts) {
      double a0 = 1e300, a1 = -1e300, u0 = 1e300, u1 = -1e300;
      for (const auto& p : c) a0 = std::min(a0, p[0]), a1 = std::max(a1, p[0]), u0 = std::min(u0, p[1]), u1 = std::max(u1, p[1]);
      const double origin = b.alongX ? start.X() : start.Y(), p0 = origin + way * a0, p1 = origin + way * a1;
      if (b.rise != 0) {  // lane structfig1: a 登り梁's cuts are larger than what they take: section by section, square to the slope
        const double top = depth / 2, length = start.Distance(end);  // (up from the section's middle)
        SectionCut most{0, width, 0, 0};
        double first = 1e300, last = -1e300;
        bool trims = false;  // its plumb end
        for (double a = std::max(a0, 0.0) + 0.5; a < std::min(a1, length); a += 1) {
          double lowest = 1e300, highest = -1e300;
          for (std::size_t n = 0; n < c.size(); ++n) {
            const auto &p = c[n], &q = c[(n + 1) % c.size()];
            if ((p[0] < a) == (q[0] < a)) continue;
            const double u = p[1] + (q[1] - p[1]) * (a - p[0]) / (q[0] - p[0]);
            lowest = std::min(lowest, u), highest = std::max(highest, u);
          }
          const double from = std::clamp(top - highest, 0.0, depth), to = std::clamp(top - lowest, 0.0, depth);
          if (highest < lowest || to - from <= kLeast) continue;
          trims = trims || to - from > depth - kLeast;
          first = std::min(first, a), last = std::max(last, a);
          if (to - from > most.bottom - most.top) most.top = from, most.bottom = to;
        }
        if (!trims && first <= last) {
          // What is under the top line stands that much up the slope in plan (the axis is the top line: a 登り梁's anchor).
          const double over = (m->anchor.up > 0 ? 0 : m->anchor.up == 0 ? -depth / 2 : -depth) + (most.top + most.bottom) / 2;
          const double shift = (b.rise > 0 ? 1 : -1) * over * std::abs(b.rise) * b.cosine(), p0 = origin + way * first + shift, p1 = origin + way * last + shift;
          put("own", "材そのものの欠き取り", Body{}, most, false, std::pair{std::min(p0, p1), std::max(p0, p1)});
        }
        continue;
      }
      const SectionCut cut = cutOf(lo, hi, start.Z() + u0, start.Z() + u1);
      if (cut.bottom - cut.top > kLeast) put("own", "材そのものの欠き取り", Body{}, cut, false, std::pair{std::min(p0, p1), std::max(p0, p1)});
    }
  }
  std::sort(out.begin(), out.end(), [](const Lying& x, const Lying& y) { return x.at < y.at; });
  return out;
}

// Where the span's section is cut: the beams butting in, the posts standing on it, what lies on it, the bolts there, and the places given.
// Lane structfig1: with `support`, only what is at that support (an end goes on past it: the bending is there, with the top pulled).
std::vector<Place> BeamDetail::placesOf(const BeamSpanForces& b, const std::vector<std::string>& keys, std::optional<std::size_t> support) const {
  std::vector<Place> out;
  const auto placeAt = [&](double at) -> Place& {
    for (auto& p : out)
      if (support || std::abs(p.at - at) <= kAtSupport) return p;
    out.emplace_back();
    out.back().at = at;
    return out.back();
  };
  const double foot = support ? (*support == 0 ? b.fromMm : b.toMm) : 0;
  const auto inside = [&](double x) { return support ? std::abs(x - foot) <= kAtSupport : x > b.fromMm + kAtSupport && x < b.toMm - kAtSupport; };
  if (support && b.heldBy[*support] == "post") {
    Place& p = placeAt(foot - b.fromMm);
    p.below = true;
  }
  std::vector<std::pair<double, double>> lower;  // at, how far a side beam's top is under this beam's
  for (const std::size_t r : runs_) {
    const BeamSpanForces& o = spans_[r];
    if (o.alongX == b.alongX || !inside(o.lineMm)) continue;
    if (o.rise != 0) {  // lane structfig1
      if (!liesBeside(o, b) || o.lineMm < b.runStartMm || o.lineMm > b.runEndMm) continue;  // (what lies on it: lyingOn)
      Place& p = placeAt(o.lineMm - b.fromMm);
      p.half = std::max(p.half, o.widthMm / 2);
      (std::abs(o.runStartMm - b.lineMm) < std::abs(o.runEndMm - b.lineMm) ? p.right : p.left) = nameOf(o);
      continue;
    }
    if (o.kind == "sloped_beam") {  // lane structaudit2: its box is not where it meets this beam
      if (o.runStartMm <= b.lineMm + b.widthMm / 2 && o.runEndMm >= b.lineMm - b.widthMm / 2 && o.topMm > b.topMm - b.depthMm && o.topMm - o.depthMm < b.topMm) {
        Place& p = placeAt(o.lineMm - b.fromMm);
        add(p.missing, "欠き取り：登り梁の掛かる所の欠き取りは、モデルから読めません（この梁の、この場所の寸法を入れます。無ければ割合 0）");
      }
      continue;
    }
    const double from = o.runStartMm, to = o.runEndMm, side = b.widthMm / 2, down = b.topMm - o.topMm;
    if (from > b.lineMm + side + kAtSupport || to < b.lineMm - side - kAtSupport) continue;
    const bool below = from < b.lineMm - side - kSamePlace, above = to > b.lineMm + side + kSamePlace;
    if (std::abs(down) > 80) {  // at another height: one that stops at this beam's face, against its side
      const bool stops = from > b.lineMm - side + kSamePlace / 2 || to < b.lineMm + side - kSamePlace / 2;
      if (!stops || down >= b.depthMm || o.topMm - o.depthMm >= b.topMm) continue;
      lower.emplace_back(o.lineMm - b.fromMm, std::max(0.0, down));
    }
    Place& p = placeAt(o.lineMm - b.fromMm);
    p.half = std::max(p.half, o.widthMm / 2);
    if (below) p.left = nameOf(o);
    if (above) p.right = nameOf(o);
  }
  for (const auto& q : posts_) {
    const double at = (q.from(b.alongX) + q.to(b.alongX)) / 2;
    if (std::abs(q.line(b.alongX) - b.lineMm) > kBeamLine || std::abs(q.z0 - b.topMm) > 80 || !inside(at)) continue;
    Place& p = placeAt(at - b.fromMm);
    p.half = std::max(p.half, (q.to(b.alongX) - q.from(b.alongX)) / 2);
    p.post = q.kind == "roof_post" ? "束" : "柱";
  }
  const double w = b.widthMm, h = b.depthMm;
  const auto cutOf = [&](const std::string& face, double across, double down, double offset = 0) {
    if (face == "left") return SectionCut{0, across, offset, offset + down};
    if (face == "right") return SectionCut{w - across, w, offset, offset + down};
    return SectionCut{(w - across) / 2, (w + across) / 2, face == "bottom" ? h - down : 0, face == "bottom" ? h : down};
  };
  const json rules = in_.value("notches", json::object());
  // A share of Z taken away (a 本's or a maker's): what it leaves sideways and of the area is told beside it, or is not known.
  const auto takeLoss = [&](Place& p, const json& r, const std::string& words, bool fromTop) {
    if (const auto least = numberIn(r, "least_depth_mm"); least && b.depthMm < *least - 0.5) {
      add(p.missing, "欠き取り：入力の割合は梁せい " + num(*least, 0) + " mm 以上の物です（この梁は " + num(b.depthMm, 0) + " mm。寸法で入れるか、場所ごとに入れます）");
      return;
    }
    const double loss = r.at("loss");
    p.loss += loss, p.byLoss = p.byLoss || loss > 0, p.shareTold = true;
    if (loss > 0) {
      if (const auto v = numberIn(r, "weak_loss")) p.weakLoss += *v;
      else p.weakOpen = true;
      // a cut from the top takes at least as large a share of Z as of the area
      if (const auto v = numberIn(r, "area_loss")) p.areaLoss += *v;
      else if (fromTop) p.areaLoss += loss;
      else p.areaOpen = true;
    }
    p.how.push_back(words + (loss > 0 ? " −" + num(loss, 2) + "（" + sourceWords(r) + "）" : "：欠き取り無し（" + sourceWords(r) + "）"));
  };
  for (auto& p : out) {
    double offset = 0;
    for (const auto& [at, down] : lower)
      if (std::abs(at - p.at) <= kAtSupport) offset = std::max(offset, down);
    const auto take = [&](const char* rule, const std::string& face, const std::string& words) {
      const json r = part(rules, rule);
      if (!r.is_object()) {
        add(p.missing, std::string(rule) == "beam_side" ? "欠き取り：横から掛かる梁の仕口が、梁の断面をどれだけ欠くか（寸法、または出典つきの割合）が未入力です"
                                                        : "欠き取り：梁の上に立つ柱・束のほぞ穴の大きさ（寸法、または出典つきの割合）が未入力です");
        return;
      }
      if (r.contains("loss")) return takeLoss(p, r, words, true);
      p.cuts.push_back(cutOf(face, r.at("across_mm"), r.at("down_mm"), face == "top" ? 0 : offset));
      p.how.push_back(words + " 幅 " + num(r.at("across_mm"), 0) + " × 深さ " + num(r.at("down_mm"), 0) + " mm" + (offset > 0 && face != "top" ? "（上端より " + num(offset, 0) + " mm 下から）" : ""));
    };
    if (!p.left.empty()) take("beam_side", "left", "片側の梁（" + p.left + "）");
    if (!p.right.empty()) take("beam_side", "right", std::string(p.left.empty() ? "片側" : "反対側") + "の梁（" + p.right + "）");
    if (!p.post.empty()) take("post_top", "top", "上の" + p.post + "のほぞ");
    if (p.below) take("post_top", "bottom", "下の柱・束のほぞ（上に立つ物と同じ大きさと見る）");
    // ---- the bolts of the 仕口 and of the 柱脚: no body in the model. (A share from a paper or a maker is of the whole 仕口.)
    if (p.shareTold || (p.left.empty() && p.right.empty() && p.post != "柱" && !p.below)) continue;
    const json bolt = part(rules, "bolt");
    if (!bolt.is_object()) add(p.missing, "欠き取り：仕口・柱脚のボルトの穴（径と、上端からの位置。無い時は径 0）が、モデルから読めず、未入力です");
    else if (const double across = bolt.at("diameter_mm"); across > 0) {
      const auto from = numberIn(bolt, "from_top_mm");
      p.cuts.push_back(from ? SectionCut{0, w, *from - across / 2, *from + across / 2} : SectionCut{(w - across) / 2, (w + across) / 2, 0, h});
      p.how.push_back("ボルトの穴 径 " + num(across, 0) + " mm（" + (from ? "横に貫く。上端から " + num(*from, 0) + " mm" : std::string("上下に貫く。梁幅の中央")) + "）");
    }
  }
  // ---- what lies on it
  const auto sizeOf = [&](const Lying& l, Place& p, const std::string& words) {
    const json r = l.rule == "own" ? json() : part(rules, l.rule.c_str());
    if (r.is_object() && r.contains("loss")) return takeLoss(p, r, words, !l.under);
    if (r.is_object()) {
      const double down = r.at("down_mm"), across = std::min(w, numberIn(r, "across_mm").value_or(w));
      if (down > 0) p.cuts.push_back(cutOf(l.under ? "bottom" : "top", across, down));
      p.how.push_back(words + (down > 0 ? " 幅 " + num(across, 0) + " × 深さ " + num(down, 0) + " mm（入力）" : "：載せるだけ（入力。掘り込み無し）"));
    } else if (l.cut) {
      p.cuts.push_back(*l.cut);
      p.how.push_back(words + " 幅 " + num(l.cut->right - l.cut->left, 0) + " × 深さ " + num(l.cut->bottom - l.cut->top, 1) + " mm（モデルの重なりから）");
    } else
      add(p.missing, "欠き取り：" + std::string(l.rule == "joist" ? "根太の掘り込み" : l.rule == "rafter" ? "垂木の掘り込み" : "上下に渡る梁の渡りあごの掘り込み") +
                         "（深さ mm。載せるだけなら 0）が未入力です（モデルでは触れているだけで、大きさが読めません）");
  };
  std::vector<std::vector<const Lying*>> rows;  // the 根太・垂木 with the same cut
  for (const Lying& l : lyingOn(b)) {
    const double at = l.at - b.fromMm;
    if (l.rule == "crossing" || l.rule == "own") {
      if (!inside(l.at)) continue;
      Place& p = placeAt(at);
      p.half = std::max(p.half, l.half);
      sizeOf(l, p, l.rule == "own" ? l.name : std::string(l.under ? "下を" : "上を") + "渡る梁（" + l.name + "）の渡りあご");
      continue;
    }
    if (!inside(l.at)) continue;
    bool found = false;
    for (auto& row : rows) {
      const Lying& f = *row.front();
      const bool same = f.rule == l.rule && f.cut.has_value() == l.cut.has_value() &&
                        (!l.cut || (std::abs(f.cut->left - l.cut->left) < 1 && std::abs(f.cut->right - l.cut->right) < 1 && std::abs(f.cut->bottom - l.cut->bottom) < 1));
      if (same && !found) row.push_back(&l), found = true;
    }
    if (!found) rows.push_back({&l});
  }
  const std::size_t alone = out.size();
  for (const auto& row : rows) {
    if (support) {  // all that is at the support is one section
      for (const Lying* l : row) sizeOf(*l, placeAt(l->at - b.fromMm), l->name);
      continue;
    }
    const Lying &first = *row.front(), &last = *row.back();
    for (std::size_t i = 0; i < alone; ++i)  // one that lies where the beam is cut already: both together
      for (const Lying* l : row)
        if (std::abs(l->at - b.fromMm - out[i].at) < out[i].half + l->half) {
          sizeOf(*l, out[i], l->name);
          break;
        }
    Place p;
    p.row = true;
    const double from = first.at - first.half - b.fromMm, to = last.at + last.half - b.fromMm;
    p.at = (from + to) / 2, p.half = (to - from) / 2;
    p.label = std::string(b.alongX ? "X " : "Y ") + num(first.at, 0) + (row.size() > 1 ? "〜" + num(last.at, 0) : std::string()) + "（" + first.name + "）";
    sizeOf(first, p, first.name + (row.size() > 1 ? " " + std::to_string(row.size()) + " 本" : std::string()));
    out.push_back(std::move(p));
  }
  const json places = in_.value("places", json::object());
  for (const auto& key : keys) {
    if (!places.contains(key)) continue;
    for (const auto& g : places.at(key)) {
      const double at = g.at("at_mm").get<double>();
      if (support ? std::abs(at - foot) > kSamePlace : at <= b.fromMm || at >= b.toMm) continue;
      Place p;
      p.at = at - b.fromMm, p.given = true;
      for (auto it = out.begin(); it != out.end();)
        if (!it->given && !it->row && (support || std::abs(it->at - p.at) <= kSamePlace)) {
          p.left = it->left, p.right = it->right, p.post = it->post, p.half = std::max(p.half, it->half);
          it = out.erase(it);
        } else ++it;
      if (const auto along = numberIn(g, "along_mm")) p.half = *along / 2;
      if (g.contains("loss")) takeLoss(p, g, "入力", false);
      else
        for (const auto& c : g.at("cuts")) {
          const std::string face = c.at("face");
          p.cuts.push_back(cutOf(face, c.at("across_mm"), c.at("down_mm")));
          p.how.push_back(std::string("入力：") + (face == "top" ? "上" : face == "bottom" ? "下" : "横") + "から 幅 " + num(c.at("across_mm"), 0) + " × 深さ " + num(c.at("down_mm"), 0) + " mm");
        }
      out.push_back(std::move(p));
    }
    break;
  }
  const NetSection whole = netSection(w, h, {}), wholeSide = netSection(h, w, {});
  for (auto& p : out) {
    const NetSection left = netSection(w, h, p.cuts);
    std::vector<SectionCut> turned;  // the same cuts, the section on its side
    for (const auto& c : p.cuts) turned.push_back({c.top, c.bottom, c.left, c.right});
    p.factor = left.modulus / whole.modulus - p.loss;
    p.inertia = left.inertia / whole.inertia;
    p.weak = p.weakOpen ? std::nullopt : std::optional<double>(netSection(h, w, turned).modulus / wholeSide.modulus - p.weakLoss);
    p.weakInertia = netSection(h, w, turned).inertia / wholeSide.inertia;
    p.area = p.areaOpen ? std::nullopt : std::optional<double>(left.area / whole.area - p.areaLoss);
    if (p.missing.empty() && (p.factor <= 1e-6 || p.weak.value_or(1) <= 1e-6 || p.area.value_or(1) <= 1e-6)) add(p.missing, "欠き取りの入力を足すと、断面が残りません（入力を確かめます）");
    const double span = b.toMm - b.fromMm;
    for (const auto& c : p.cuts)
      if (!support && c.bottom >= h - 1e-6 && c.top > 1e-6 && p.at + p.half > span / 4 && p.at - p.half < span * 3 / 4)
        add(p.warnings, "梁の下側の欠き取りが、支えの間の中ほどにあります（令第44条：中央部附近の下側に、耐力上支障のある欠込みをしてはならない）。支障が無い事は人が確かめます");
    if (p.label.empty()) p.label = std::string(b.alongX ? "X " : "Y ") + num(b.fromMm + p.at, 0);
  }
  std::sort(out.begin(), out.end(), [](const Place& x, const Place& y) { return x.at < y.at; });
  return out;
}

Joint BeamDetail::jointFrom(const json& given, const std::string& kind, const BeamSpanForces& b) const {
  Joint out;
  out.kind = kind;
  if (kind == "section") {
    out.area = b.widthMm * b.depthMm;
    out.text = jointName(kind);
    return out;
  }
  if (!given.is_object()) {
    out.missing.push_back("せん断：「" + jointName(kind) + "」の寸法（荷重を受ける部分の幅と高さ）か、金物の短期許容せん断耐力が未入力です");
    out.text = jointName(kind) + "（未入力）";
    return out;
  }
  if (const auto kn = numberIn(given, "hardware_kn")) {
    out.hardwareKn = kn;
    out.area = b.widthMm * b.depthMm;  // the beam's own section is looked at too
    out.text = jointName(kind) + "：金物の短期許容せん断耐力 " + num(*kn, 2) + " kN（" + sourceWords(given) + "）";
    return out;
  }
  if (given.value("round", false)) out.shape = 4.0 / 3;
  const json* found = nullptr;
  for (const bool any : {false, true})  // a size for this depth first, then one for every depth
    for (const auto& s : given.at("sizes")) {
      if (found || s.contains("depth_mm") == any) continue;
      if (const auto h = numberIn(s, "depth_mm"); h && std::abs(*h - b.depthMm) > 0.5) continue;
      if (const auto w = numberIn(s, "width_mm"); w && std::abs(*w - b.widthMm) > 0.5) continue;
      found = &s;
    }
  const std::string size = num(b.widthMm, 0) + "×" + num(b.depthMm, 0);
  if (!found) {
    out.missing.push_back("せん断：「" + jointName(kind) + "」の寸法に、梁 " + size + " の行がありません");
    out.text = jointName(kind) + "（この梁せいの寸法が無い）";
    return out;
  }
  if (const auto ae = numberIn(*found, "ae_mm2")) {
    out.area = *ae;
    out.text = jointName(kind) + "：有効断面積 Ae " + num(*ae, 0) + " mm²（" + sourceWords(given) + "）";
  } else {
    const double bj = found->at("b_mm"), dj = found->at("d_mm"), a0 = numberIn(*found, "a0_mm2").value_or(bj * dj);
    if (bj > b.widthMm + 0.5 || dj > b.depthMm + 0.5) {
      out.missing.push_back("せん断：「" + jointName(kind) + "」の寸法 " + num(bj, 0) + "×" + num(dj, 0) + " が、梁 " + size + " より大きいです");
      out.text = jointName(kind) + "（寸法が梁より大きい）";
      return out;
    }
    out.area = jointArea(a0, dj, b.depthMm);
    out.text = jointName(kind) + "：Ae ＝ A0 " + num(a0, 0) + " × " + num(dj, 0) + "/" + num(b.depthMm, 0) + " ＝ " + num(out.area, 0) + " mm²（" + sourceWords(given) + "）";
  }
  if (out.area > b.widthMm * b.depthMm + 0.5) {
    out.missing.push_back("せん断：「" + jointName(kind) + "」の有効断面積が、梁 " + size + " の断面より大きいです");
    out.area = 0;
  }
  return out;
}

// What an end of a span is: read from the model, or as the person said.
Joint BeamDetail::endOf(const BeamSpanForces& b, const std::vector<std::string>& keys, std::size_t index, bool atEnd) const {
  const json ends = in_.value("ends", json::object());
  const std::string tail = "/" + std::to_string(index) + (atEnd ? "/end" : "/start");
  const double at = atEnd ? b.toMm : b.fromMm;
  std::string kind = "section";
  if (b.rise != 0) {  // lane structfig1: a 登り梁 lies on what holds it where it goes on past it; the end that stops there is a 仕口
    if ((atEnd ? b.runEndMm - at : at - b.runStartMm) <= kSamePlace) kind = "beam";
    for (const auto& key : keys)
      if (ends.contains(key + tail)) return jointFrom(ends.at(key + tail), ends.at(key + tail).contains("section") ? "section" : "beam", b);
    Joint out = jointFrom(part(in_.value("joints", json::object()), kind.c_str()), kind, b);
    if (kind == "section")  // what is cut out of it over the support (渡りあご): the depth left, as a 仕口's
      for (const auto& l : lyingOn(b))
        if (l.rule == "own" && std::abs(l.at - at) <= l.half + kAtSupport && l.cut) {
          const double left = b.depthMm - (l.cut->bottom - l.cut->top);
          if (jointArea(b.widthMm * left, left, b.depthMm) >= out.area) continue;  // (the deepest of them)
          out.area = jointArea(b.widthMm * left, left, b.depthMm);
          out.text = "支えの上の欠き取りの残り：せい " + num(left, 0) + " / " + num(b.depthMm, 0) + " mm";
        }
    return out;
  }
  const Body* through = nullptr;
  bool post = false;
  for (const auto& p : posts_) {
    if (std::abs(p.line(b.alongX) - b.lineMm) > kBeamLine || std::abs((p.from(b.alongX) + p.to(b.alongX)) / 2 - at) > kSamePlace) continue;
    if (p.z0 < b.topMm - b.depthMm - 20 && p.z1 > b.topMm + 20) through = &p;
    else if (p.z0 < b.topMm - b.depthMm - 20) post = true;
  }
  bool passes = false, before = false, after = false;
  for (const auto& [id, o] : beams_) {  // its own pieces, and one of another section that goes on from it
    const double from = o.from(b.alongX), to = o.to(b.alongX);
    if (o.kind == "sloped_beam") continue;
    if (to - from < o.to(!b.alongX) - o.from(!b.alongX) || std::abs(o.line(b.alongX) - b.lineMm) > 20 || std::abs(o.z1 - b.topMm) > 80) continue;
    passes = passes || (from < at - kSamePlace && to > at + kSamePlace);
    before = before || (from < at - kSamePlace && std::abs(to - at) <= kSamePlace + b.widthMm);
    after = after || (to > at + kSamePlace && std::abs(from - at) <= kSamePlace + b.widthMm);
  }
  const std::string& on = b.onRun[atEnd ? 1 : 0];
  const BeamSpanForces* bearer = nullptr;
  bool crossing = false;
  for (const std::size_t r : runs_) {
    const BeamSpanForces& o = spans_[r];
    if (!on.empty() && o.id == on) bearer = &o;
    if (o.alongX != b.alongX && std::abs(o.topMm - b.topMm) <= 80 && std::abs(o.lineMm - at) <= kSamePlace && o.runStartMm < b.lineMm + kSamePlace && o.runEndMm > b.lineMm - kSamePlace) crossing = true;
  }
  if (through) kind = "through_column";
  else if (passes) kind = "section";
  else if (before && after) kind = !crossing ? "splice" : post ? "corner" : "beam";
  else if (bearer && !post && bearer->alongX == b.alongX) kind = "splice";  // hangs on the next piece's end
  else if (crossing) kind = post ? "corner" : "beam";
  for (const auto& key : keys)
    if (ends.contains(key + tail)) {
      const json& g = ends.at(key + tail);
      return jointFrom(g, g.contains("section") ? "section" : kind == "section" ? "beam" : kind, b);
    }
  return jointFrom(part(in_.value("joints", json::object()), kind.c_str()), kind, b);
}

// The joints between two pieces of the run inside the span (a 継手 past its support).
std::vector<double> BeamDetail::splicesIn(const BeamSpanForces& b) const {
  std::vector<double> out;
  for (const auto& id : b.pieces)
    if (const auto it = beams_.find(id); it != beams_.end()) {
      const double to = it->second.to(b.alongX);
      if (to > b.fromMm + kSamePlace && to < b.toMm - kSamePlace && to < b.runEndMm - 20) out.push_back(to);
    }
  return out;
}

// base505 (docs/lanes/base505.md): the shares the prefectures' published span tables take off for the 仕口, as set_beam_detail's input.
// They are put in only when a person or the AI says so; a depth that both sides and a post share is summed (30 %, the table: under 240 mm).
static json publishedCuts(const std::vector<BeamSpanForces>& spans) {
  const std::string table = "群馬県林業試験場・群馬県木材組合連合会「群馬県産横架材スパン表（第２版）」平成27年10月 ";
  const std::string side = table + "7頁 断面欠損（側面）", end = table + "8頁 断面欠損（仕口）。大入れ蟻掛け";
  json sizes = json::array();
  std::set<std::pair<int, int>> seen;
  for (const auto& b : spans) {
    const double share = b.widthMm >= 120 - 0.5 ? 0.6 : b.widthMm >= 105 - 0.5 ? 0.4 : 0.0;  // 105 mm: the lower end of 40〜50 %
    if (share <= 0 || !seen.insert({static_cast<int>(std::lround(b.widthMm)), static_cast<int>(std::lround(b.depthMm))}).second) continue;
    sizes.push_back({{"depth_mm", b.depthMm}, {"width_mm", b.widthMm}, {"ae_mm2", std::round(share * b.widthMm * b.depthMm)}});
  }
  json out = {{"notches", {{"beam_side", {{"loss", 0.1}, {"area_loss", 0.1}, {"source", side}}}, {"post_top", {{"loss", 0.1}, {"area_loss", 0.1}, {"source", side}}}}},
              {"sag_section", {{"other", 0.8}, {"both_and_post", {{"shallow", 0.7}, {"deep", 0.8}, {"depth_mm", 240}}}, {"source", side}}}};
  if (!sizes.empty()) out["joints"] = {{"beam", {{"sizes", sizes}, {"source", end}}}};
  return out;
}

std::string BeamDetail::report() {
  const std::vector<Case> cases = casesFor(snow_.region);
  const std::string regionMissing = snow_.region.empty() ? "多雪区域かどうかが未入力です（柱と梁の検定の「積雪」で選びます）" : "";
  const json sagSection = in_.value("sag_section", json::object()), limits = in_.value("sag_limits", json::object());
  std::map<std::string, int> counts;
  json rows = json::array();
  for (std::size_t r = 0; r < runs_.size(); ++r) {
    const std::size_t begin = runs_[r], end = r + 1 < runs_.size() ? runs_[r + 1] : spans_.size();
    const BeamSpanForces& b = spans_[begin];
    const auto keys = keysOf(b);
    const bool wet = memberIsWet(d_, b.pieces, b.kind, b.storey);
    const std::string place = std::string(b.alongX ? "Y " : "X ") + num(b.lineMm, 0) + (b.alongX ? "（X " : "（Y ") + num(b.fromMm, 0) + "〜" + num(spans_[end - 1].toMm, 0) + "）";
    json row = {{"id", b.id}, {"ids", b.pieces}, {"key", keys.front()}, {"kind", b.kind}, {"name", b.name}, {"storey", b.storey}, {"place", place},
                {"section", {{"width_mm", b.widthMm}, {"depth_mm", b.depthMm}}}, {"timber", nullptr}, {"wet", wet}, {"spans", json::array()}, {"worst", nullptr}};
    std::vector<std::string> missing, warnings;
    bool over = false, longOver = false, shortOver = false, longOpen = false, shortOpen = false;
    double worst = -1;
    for (std::size_t s = begin; s < end; ++s) {
      const BeamSpanForces& w = spans_[s];
      const std::size_t index = s - begin + 1;
      const double span = w.toMm - w.fromMm, Z = w.widthMm * w.depthMm * w.depthMm / 6, I = Z * w.depthMm / 2, A = w.widthMm * w.depthMm;
      json one = {{"index", index}, {"from_mm", cut(w.fromMm, 0)}, {"to_mm", cut(w.toMm, 0)}, {"span_mm", cut(span, 0)}, {"places", json::array()}, {"walls", nullptr},
                  {"ends", nullptr}, {"checks", json::array()}};
      std::vector<std::string> lacksLong, lacksShort, warn;
      bool spanOver = false;
      const auto close = [&] {
        std::vector<std::string> all = lacksLong;
        addAll(all, lacksShort);
        one["missing"] = all, one["warnings"] = warn;
        one["status"] = spanOver ? "over" : all.empty() ? "within" : "not_evaluated";
        over = over || spanOver;
        longOpen = longOpen || !lacksLong.empty(), shortOpen = shortOpen || !lacksShort.empty();
        addAll(missing, all), addAll(warnings, warn);
        row["spans"].push_back(one);
      };
      if (!w.known) {
        addAll(lacksLong, w.missing), addAll(lacksShort, w.missing);
        if (lacksLong.empty()) lacksLong = lacksShort = {"梁に載る荷重が出せません"};
        close();
        continue;
      }
      if (row["timber"].is_null()) row["timber"] = w.timber;
      add(lacksShort, regionMissing), add(lacksLong, regionMissing);  // 多雪区域 has a long-term case more
      // One check's line. `lacks`: it stays open though its ratio is told.
      const auto check = [&](const char* what, const Case& c, const std::string& where, double value, double allowable, const char* unit, const std::string& text, const char* name = "") {
        const double ratio = allowable > 0 ? value / allowable : 0;
        const bool bad = value > allowable + kHair * std::max(1.0, allowable);
        one["checks"].push_back({{"what", what}, {"case", c.id}, {"label", c.label}, {"formula", c.formula}, {"term", c.shortTerm ? "short" : "long"}, {"where", where},
                                 {"value", cut(value, 3)}, {"allowable", cut(allowable, 3)}, {"unit", unit}, {"ratio", cut(ratio, 3)}, {"status", bad ? "over" : "within"}, {"text", text}});
        if (*name) one["checks"].back()["name"] = name;
        spanOver = spanOver || bad;
        (c.shortTerm ? shortOver : longOver) |= bad;
        if (ratio > worst) {
          worst = ratio;
          row["worst"] = {{"label", c.label}, {"what", std::string(what) == "bending" ? "曲げ" : std::string(what) == "shear" ? name : "たわみ"}, {"where", where}, {"ratio", cut(ratio, 3)}, {"span", index}};
        }
      };
      // ---- the section left
      const auto places = placesOf(w, keys);
      // A place given off the beam (a distance from its end written for the model's X or Y, or a beam moved since) would be dropped.
      if (const json given = in_.value("places", json::object()); index == 1)
        for (const auto& key : keys) {
          if (!given.contains(key)) continue;
          double first = w.fromMm, last = w.toMm;
          for (const auto& o : spans_)
            if (o.id == w.id) first = std::min(first, o.fromMm), last = std::max(last, o.toMm);
          for (const auto& g : given.at(key)) {
            const double at = g.at("at_mm").get<double>();
            if (at >= first - kAtSupport && at <= last + kAtSupport) continue;
            const std::string words = std::string("欠き取り：入力の場所 ") + (w.alongX ? "X " : "Y ") + num(at, 0) + " が、支えの間（" + num(first, 0) + "〜" + num(last, 0) + "）の外です。見ていません（場所は、モデルの X か Y の座標です）";
            add(lacksLong, words), add(lacksShort, words);
          }
          break;
        }
      for (const auto& p : places) {
        addAll(lacksLong, p.missing), addAll(lacksShort, p.missing), addAll(warn, p.warnings);
        const std::string& at = p.label;
        const auto share = [&](const std::optional<double>& v) { return p.missing.empty() && v ? json(cut(*v, 4)) : json(nullptr); };
        one["places"].push_back({{"at_mm", cut(w.fromMm + p.at, 0)}, {"from_mm", cut(w.fromMm + p.at - p.half, 0)}, {"to_mm", cut(w.fromMm + p.at + p.half, 0)}, {"left", p.left}, {"right", p.right}, {"post", p.post},
                                 {"given", p.given}, {"weak_factor", share(p.weak)}, {"area_factor", share(p.area)},
                                 {"factor", p.missing.empty() ? json(cut(p.factor, 4)) : json(nullptr)}, {"z_mm3", p.missing.empty() ? json(cut(Z * p.factor, 0)) : json(nullptr)},
                                 {"text", at + "：" + (p.how.empty() ? joined(p.missing) : joined(p.how, "、")) +
                                              (p.missing.empty() ? "。残る断面係数 Ze ＝ " + num(p.factor, 3) + " × Z ＝ " + num(Z * p.factor, 0) + " mm³" : std::string("。未評価"))}});
      }
      std::string parallelText, parallelWarning;
      const double parallel = parallelOf(w, keys, parallelText, parallelWarning);
      add(warn, parallelWarning);
      if (parallel != 1) one["parallel"] = {{"factor", parallel}, {"text", parallelText}};
      // Lane structfig1: the beam over a support past which an end goes on: what is cut there, where it goes on in one piece.
      std::array<std::optional<Place>, 2> roots;
      std::array<std::string, 2> rootMissing;
      for (const std::size_t e : {std::size_t{0}, std::size_t{1}}) {
        if (w.pastMomentNmm[e] + w.pastSnowMomentNmm[e] <= 0) continue;
        const double at = e == 0 ? w.fromMm : w.toMm;
        Place all;  // everything at the support together
        all.label = std::string(w.alongX ? "X " : "Y ") + num(at, 0) + "（持ち出しの付け根）";
        const auto there = placesOf(w, keys, e);
        if (endOf(w, keys, index, e == 1).kind != "section") rootMissing[e] = "支えの外へ持ち出した所の曲げが大きい支え（" + all.label + "）で、梁が 1 本で通っていません。仕口・継手は曲げを受けないと見るので、別に計算します";
        for (const auto& p : there) {
          all.factor = std::min(all.factor, p.factor), all.weakInertia = std::min(all.weakInertia, p.weakInertia);
          all.weak = all.weak && p.weak ? std::optional<double>(std::min(*all.weak, *p.weak)) : std::nullopt;
          all.area = all.area && p.area ? std::optional<double>(std::min(*all.area, *p.area)) : std::nullopt;
          addAll(all.how, p.how), addAll(all.missing, p.missing);
        }
        if (there.size() > 1 && all.factor < 1 - 1e-9) add(all.missing, "欠き取り：" + all.label + " で、欠き取りが 2 か所以上に分かれて重なるので、残る断面が読めません（この場所の寸法を 1 つで入れます）");
        roots[e] = std::move(all);
      }
      // Lane structverify3: may the root be the one that rules? What is left of it and the Fb of 負の曲げ say so where they are known (it was always
      // left out under 0.3 of the span's moment: a deep cut, or a 集成材 whose Fb is lower that way, was within while it was over). Not known: it may,
      // but for a hair of moment (an end that stops over its support).
      const auto rootRules = [&](std::size_t e, double out, double most, double wall) {
        if (!roots[e] || out <= 0) return false;
        const Place& p = *roots[e];
        if (!rootMissing[e].empty() || !p.missing.empty() || w.fbUpward <= 0) return out > 0.02 * most;
        return (out + wall) / (std::max(1e-6, p.factor) * w.fbUpward) > 0.3 * (most + wall) / w.fb;
      };
      // ---- the walls on it
      double wallM = 0, wallQ = 0;  // the largest of each over the four pushes
      std::array<double, 2> wallEnd{};
      std::vector<std::string> wallLacks;
      json panels = json::array(), carried = json::array();
      for (int push = 0; push < 4; ++push) {
        const WallEffect& f = effect(s, push);
        wallM = std::max(wallM, f.sum.momentKnm), wallQ = std::max(wallQ, f.sum.shearKn);
        wallEnd = {std::max(wallEnd[0], f.sum.startKn), std::max(wallEnd[1], f.sum.endKn)};
        addAll(wallLacks, f.missing);
        if (push % 2 == 0)
          for (const auto& p : f.panels) panels.push_back(p);
        for (const auto& p : f.carried) {
          json from = p;
          from["push"] = push == 0 ? "X+" : push == 1 ? "X-" : push == 2 ? "Y+" : "Y-";
          carried.push_back(std::move(from));
        }
      }
      addAll(lacksShort, wallLacks);
      const bool hasWall = wallM > 1e-6 || wallQ > 1e-6;
      if (hasWall || !panels.empty() || !wallLacks.empty()) {
        std::string words;
        for (const auto& p : panels)
          words += "壁 " + p.at("id").get<std::string>() + "（" + num(p.at("from_mm"), 0) + "〜" + num(p.at("to_mm"), 0) + "、" +
                   (p.at("plus_kn_m") == p.at("minus_kn_m") ? num(p.at("plus_kn_m"), 2) : "＋へ " + num(p.at("plus_kn_m"), 2) + "・−へ " + num(p.at("minus_kn_m"), 2)) + " kN/m、高さ " +
                   num(p.at("height_mm"), 0) + "。" + p.at("text").get<std::string>() + "）";
        for (const auto& p : carried) words += "受ける梁 " + p.at("from").get<std::string>() + " の端から " + num(p.at("kn"), 2) + " kN（" + num(p.at("at_mm"), 0) + "、" + p.at("push").get<std::string>() + "）";
        words += "：足す曲げ " + num(wallM, 3) + " kN·m、足すせん断 " + num(wallQ, 3) + " kN（端 " + num(wallEnd[0], 3) + "・" + num(wallEnd[1], 3) + "）";
        one["walls"] = {{"panels", panels}, {"carried", carried}, {"moment_knm", cut(wallM, 4)}, {"shear_kn", cut(wallQ, 4)}, {"start_kn", cut(wallEnd[0], 4)}, {"end_kn", cut(wallEnd[1], 4)}, {"text", words}};
      }
      // ---- the ends
      const std::array<Joint, 2> joints = {endOf(w, keys, index, false), endOf(w, keys, index, true)};
      const auto endRow = [&](std::size_t e) { return json{{"joint", joints[e].kind}, {"text", joints[e].text}, {"held_by", w.heldBy[e].empty() ? json(nullptr) : json(w.heldBy[e])}, {"takes", w.heldBy[e] == "post" ? "side" : "reaction"}}; };
      one["ends"] = {{"start", endRow(0)}, {"end", endRow(1)}};
      for (const auto& j : joints) addAll(lacksLong, j.missing), addAll(lacksShort, j.missing);
      const auto splices = splicesIn(w);
      const Joint splice = splices.empty() ? Joint{} : jointFrom(part(in_.value("joints", json::object()), "splice"), "splice", w);
      addAll(lacksLong, splice.missing), addAll(lacksShort, splice.missing);

      for (const Case& c : cases) {
        if (c.wall && !hasWall) continue;
        auto& lacks = c.shortTerm ? lacksShort : lacksLong;
        if (c.s > 0 && !snow_.load) {
          add(lacks, snow_.missing);
          if (c.s >= 0.5) continue;  // (0.35 S: told without it, open)
        }
        const SimpleBeam beam(together(w.stressLoads, w.snowLoads, snow_.load ? c.s : 0), span);
        const double factor = allowableFactor(c.shortTerm, c.snowTime, wet), fb = factor * (c.wall ? w.fbUpward : w.fb) * parallel, fs = factor * w.fs;  // lane struct1: a wall's pair can bend it upward
        const double addM = c.wall ? wallM * 1e6 : 0;
        const double slopeQ = w.rise == 0 ? 0 : std::max({beam.left(), beam.right(), w.sideShearN(snow_.load ? c.s : 0)[0], w.sideShearN(snow_.load ? c.s : 0)[1]});
        const auto bending = [&](const std::string& where, double m, double left, const std::string& leftText) {
          const double slope = w.slopeStress(slopeQ), stress = (m + addM) / (Z * left) + slope / left;
          check("bending", c, where, stress, fb, "N/mm²",
                "曲げ（" + where + "）：σ ＝ " + (c.wall ? "（" + num(m / 1e6, 3) + " ＋ 壁 " + num(addM / 1e6, 3) + "）" : num(m / 1e6, 3)) + " kN·m ÷ " + leftText + (slope > 0 ? " ＋ 勾配の向きの軸の力 " + num(slope / left, 2) : std::string()) + " ＝ " + num(stress, 2) + " / fb " + num(fb, 2) +
                    " ＝ " + num(stress / fb, 2) + (parallel != 1 ? "（" + parallelText + "）" : std::string()));
        };
        // BeamCheck's moment has the ends past the last supports in it (a cantilever's, at the support); the loads here are the span's.
        const double told = c.s <= 0 || !snow_.load ? w.momentNmm : w.snowMomentNmm[c.s < 0.5 ? 0 : c.s < 0.9 ? 1 : 2];
        // Lane structfig1: at the support past which an end goes on, the top is pulled: Fb of 負の曲げ, with what is cut there.
        for (const std::size_t e : {std::size_t{0}, std::size_t{1}}) {
          const double out = w.pastMomentNmm[e] + (snow_.load ? c.s * w.pastSnowMomentNmm[e] : 0);
          if (!rootRules(e, out, std::max(told, beam.most()), addM)) continue;
          const Place& p = *roots[e];
          add(lacks, rootMissing[e]), addAll(lacks, p.missing);
          if (!rootMissing[e].empty() || !p.missing.empty()) continue;
          const double allow = factor * w.fbUpward * parallel, stress = (out + addM) / (Z * p.factor) + w.slopeStress(slopeQ) / p.factor;
          check("bending", c, p.label, stress, allow, "N/mm²",
                "曲げ（" + p.label + "。上側が引張）：σ ＝ " + num((out + addM) / 1e6, 3) + " kN·m ÷ Ze " + num(Z * p.factor, 0) + (p.how.empty() ? std::string("（欠き取り無し）") : "（" + joined(p.how, "、") + "）") + " ＝ " + num(stress, 2) +
                    " / fb " + num(allow, 2) + " ＝ " + num(stress / allow, 2));
        }
        bending("欠き取りの無い断面", std::max(told, beam.most()), 1, "Z " + num(Z, 0));
        // Lane structaudit2: a 継手 inside the span carries no bending. One of them, and the piece going on over the support near it: the
        // beam hangs there, and that support takes M(継手) x L / (the rest of the span), upward. Otherwise the span does not stand by itself.
        double hook = 0;
        bool hookEnd = false;
        if (!splices.empty()) {
          const double x = splices.front() - w.fromMm;
          hookEnd = x > span / 2;
          const bool goesOn = hookEnd ? s + 1 < end && splicesIn(spans_[s + 1]).empty() : s > begin && splicesIn(spans_[s - 1]).empty();
          if (splices.size() > 1 || !goesOn)
            add(lacks, "支えの間の途中に継手があり、継手は曲げを受けないと見ると、この支えの間だけでは力が釣り合いません（継手の位置を見直すか、別に計算します）");
          else {
            hook = beam.momentAt(x) * span / (hookEnd ? x : span - x);
            const double most = hook + addM * span / (hookEnd ? x : span - x), stress = most / Z, allow = factor * w.fbUpward * parallel;
            check("bending", c, "継手の近くの支え", stress, allow, "N/mm²",
                  "曲げ（継手 " + num(splices.front(), 0) + " の近くの支えの上。継手は曲げを受けないと見る）：σ ＝ " + num(most / 1e6, 3) + " kN·m ÷ Z " + num(Z, 0) + " ＝ " + num(stress, 2) + " / fb " + num(allow, 2) + " ＝ " + num(stress / allow, 2));
          }
        }
        for (const auto& p : places) {
          if (!p.missing.empty() || p.factor >= 1 - 1e-9) continue;
          bending(p.label, beam.mostIn(std::max(0.0, p.at - p.half), std::min(span, p.at + p.half)), p.factor, "Ze " + num(Z * p.factor, 0));
        }
        // Lane structbase2: the beam's own shear is one side of a support, the larger (as 「横架材の検討」 has it). What stands right over
        // the support goes down its post without the joint; where no post is known to be right under it, the joint takes the whole reaction.
        const auto side = w.sideShearN(snow_.load ? c.s : 0);
        const std::array<double, 2> own = {(side[0] + (hookEnd ? 0 : hook) / span) / 1000, (side[1] + (hookEnd ? hook : 0) / span) / 1000};
        const std::array<double, 2> whole = {(beam.left() + (hookEnd ? 0 : hook) / span) / 1000, (beam.right() + (hookEnd ? hook : 0) / span) / 1000};
        const auto shear = [&](const Joint& j, const std::string& where, double q, double extra, const char* name, const std::string& why = "", std::optional<double> member = std::nullopt) {
          if (!j.missing.empty()) return;
          const auto told = [&] {
            if (why.empty()) return;
            one["checks"].back()["why"] = why;
            one["checks"].back()["member_kn"] = cut(*member + (c.wall ? extra : 0), 3);
          };
          const double total = q + (c.wall ? extra : 0);
          const std::string force = c.wall ? "（" + num(q, 3) + " ＋ 壁 " + num(extra, 3) + "）" : num(q, 3);
          const double qa = fs * j.area / j.shape / 1000;
          check("shear", c, where, total, qa, "kN",
                std::string(name) + "（" + where + "）：Q " + force + " kN / Qa ＝ fs " + num(fs, 3) + " × " + num(j.area, 0) + " ÷ " + num(j.shape, 2) + " ＝ " + num(qa, 2) + " kN ＝ " + num(qa > 0 ? total / qa : 0, 2) + (why.empty() ? "" : "。" + why), name);
          told();
          if (j.hardwareKn) {
            const double kn = *j.hardwareKn * allowableFactor(c.shortTerm, c.snowTime) / allowableFactor(true, false);
            check("shear", c, where + "・金物", total, kn, "kN", std::string(name) + "（" + where + "・金物）：Q " + force + " kN / Qa " + num(kn, 2) + " kN ＝ " + num(total / kn, 2) + (why.empty() ? "" : "。" + why), name);
            told();
          }
        };
        for (const std::size_t e : {std::size_t{0}, std::size_t{1}}) {
          const bool post = w.heldBy[e] == "post";
          const double q = post ? own[e] : whole[e];
          std::string why;
          if (!post && whole[e] > own[e] + 0.005)
            why = "梁のせん断 " + num(own[e] + (c.wall ? wallEnd[e] : 0), 3) + " kN より大きいのは、" +
                  (w.heldBy[e] == "beam" ? "下が柱でなく梁" : w.heldBy[e] == "through" ? "通し柱の横に付く端" : "下が柱かどうかモデルから決められない端") + "なので、支えの真上と支えの外の荷重も仕口が受けると見るため";
          shear(joints[e], e == 0 ? "始端" : "終端", q, wallEnd[e], "仕口が受ける力", why, own[e]);
        }
        const double ownMost = std::max(own[0], own[1]);
        for (const double at : splices) shear(splice, "途中の継手 " + num(at, 0), ownMost, wallQ, "仕口が受ける力");  // (inside the span: the beam's own)
        if (c.wall) {
          Joint middle;
          middle.kind = "section", middle.area = A;
          shear(middle, "中間部", ownMost, wallQ, "梁のせん断");
        }
      }
      // Lane structaudit2: the 継手 inside the span (as in the cases above): does the piece go on over the support near it?
      const bool spliced = !splices.empty(), nearEnd = spliced && splices.front() - w.fromMm > span / 2;
      const bool hung = splices.size() == 1 && (nearEnd ? s + 1 < end && splicesIn(spans_[s + 1]).empty() : s > begin && splicesIn(spans_[s - 1]).empty());
      // ---- lane windbeam1: the vertical bending while the wind or the earthquake pushes (令第82条第二号: G＋P, in a 多雪区域 ＋0.35S), at each
      // place, for the bending sideways and the axial force that come together with it (WindBeamCheck.h)
      {
        const double s = snow_.region == "heavy" ? 0.35 : 0;
        std::vector<std::string> lacks = wallLacks;
        add(lacks, regionMissing);
        if (s > 0 && !snow_.load) add(lacks, snow_.missing);
        const SimpleBeam beam(together(w.stressLoads, w.snowLoads, snow_.load ? s : 0), span);
        // Lane structmerge1 (as the bending above): the moment of the ends past the last supports is in it.
        const double told = s > 0 && snow_.load ? w.snowMomentNmm[0] : w.momentNmm;
        json at = json::array({{{"where", "欠き取りの無い断面"}, {"from_mm", cut(w.fromMm, 1)}, {"to_mm", cut(w.toMm, 1)}, {"moment_knm", cut(std::max(told, beam.most()) / 1e6, 5)}, {"factor", 1}, {"weak_factor", 1}, {"area_factor", 1}, {"weak_inertia", 1}, {"missing", json::array()}}});
        for (const auto& p : places) {
          if (p.missing.empty() && p.factor >= 1 - 1e-9 && p.weak.value_or(0) >= 1 - 1e-9 && p.area.value_or(0) >= 1 - 1e-9) continue;
          const double a = std::max(0.0, p.at - p.half), b2 = std::min(span, p.at + p.half);
          at.push_back({{"where", p.label}, {"from_mm", cut(w.fromMm + a, 1)}, {"to_mm", cut(w.fromMm + b2, 1)}, {"moment_knm", cut(beam.mostIn(a, b2) / 1e6, 5)}, {"factor", cut(p.factor, 5)},
                        {"weak_factor", p.weak ? json(cut(*p.weak, 5)) : json(nullptr)}, {"area_factor", p.area ? json(cut(*p.area, 5)) : json(nullptr)}, {"weak_inertia", p.weak ? json(cut(p.weakInertia, 5)) : json(nullptr)}, {"missing", p.missing}});
        }
        for (const std::size_t e : {std::size_t{0}, std::size_t{1}}) {  // lane structfig1: as the bending above
          const double out = w.pastMomentNmm[e] + (s > 0 && snow_.load ? s * w.pastSnowMomentNmm[e] : 0), foot = e == 0 ? w.fromMm : w.toMm;
          if (!rootRules(e, out, std::max(told, beam.most()), wallM * 1e6)) continue;
          const Place& p = *roots[e];
          std::vector<std::string> open = p.missing;
          add(open, rootMissing[e]);
          at.push_back({{"where", p.label}, {"from_mm", cut(foot, 1)}, {"to_mm", cut(foot, 1)}, {"moment_knm", cut(out / 1e6, 5)}, {"upward", true}, {"factor", cut(p.factor, 5)},
                        {"weak_factor", p.weak ? json(cut(*p.weak, 5)) : json(nullptr)}, {"area_factor", p.area ? json(cut(*p.area, 5)) : json(nullptr)}, {"weak_inertia", p.weak ? json(cut(p.weakInertia, 5)) : json(nullptr)}, {"missing", open}});
        }
        // Lane structaudit2: what the support near the 継手 takes, with the sideways bending and the axial force there too.
        double hookQ = 0;  // kN
        if (spliced && !hung) add(lacks, "支えの間の途中に継手があり、継手は曲げを受けないと見ると、この支えの間だけでは力が釣り合いません（継手の位置を見直すか、別に計算します）");
        if (hung) {
          const double x = splices.front() - w.fromMm, times = span / (nearEnd ? x : span - x), hook = beam.momentAt(x) * times / 1e6, wallHook = wallM * times, foot = nearEnd ? w.toMm : w.fromMm;
          hookQ = (hook + wallHook) * 1000 / span;
          at.push_back({{"where", "継手の近くの支え"}, {"from_mm", cut(foot, 1)}, {"to_mm", cut(foot, 1)}, {"moment_knm", cut(hook, 5)}, {"wall_moment_knm", cut(wallHook, 5)}, {"upward", true},
                        {"factor", 1}, {"weak_factor", 1}, {"area_factor", 1}, {"weak_inertia", 1}, {"missing", json::array()}});
        }
        // Lane structbase2: the 耐風梁 is checked as a member: the beam's own shear, not the reaction.
        const auto side = w.sideShearN(snow_.load ? s : 0);
        const double startQ = side[0] / 1000 + (nearEnd ? 0 : hookQ), endQ = side[1] / 1000 + (nearEnd ? hookQ : 0);
        one["level_time"] = {{"formula", s > 0 ? "G＋P＋0.35S" : "G＋P"}, {"wet", wet}, {"parallel", parallel}, {"parallel_text", parallelText}, {"wall_moment_knm", cut(wallM, 5)}, {"shear_start_kn", cut(startQ + wallEnd[0], 5)},
                             {"shear_end_kn", cut(endQ + wallEnd[1], 5)}, {"shear_kn", cut(std::max(startQ, endQ) + wallQ, 5)}, {"places", at}, {"missing", lacks}};
      }
      // ---- たわみ
      {
        const bool exempt = w.depthMm / span > 1.0 / 12 + 1e-12;  // 告示第1459号 第一
        const bool byLaw = w.floorBeam && !exempt;
        const json own = part(limits, w.floorBeam ? "floor" : "roof");
        double left = 1;
        std::string leftText = "欠き取り無し", leftMissing;
        std::vector<const Place*> cuts;
        for (const auto& p : places)
          if (!p.missing.empty() || p.factor < 1 - 1e-9) cuts.push_back(&p);
        if (!cuts.empty()) {
          if (sagSection.contains("other")) {
            const bool both = std::any_of(cuts.begin(), cuts.end(), [](const Place* p) { return !p->left.empty() && !p->right.empty() && !p->post.empty(); });
            left = sagSection.at("other");
            if (both && sagSection.contains("both_and_post")) {
              const json& t = sagSection.at("both_and_post");
              left = t.at(w.depthMm >= t.at("depth_mm").get<double>() - 0.5 ? "deep" : "shallow");
            } else if (both) leftMissing = "たわみ：両側の梁と上の柱が重なる所の、断面二次モーメントの残り（both_and_post）が未入力です";
            leftText = "入力の残り " + num(left, 2) + "（" + sourceWords(sagSection) + "）";
          } else if (std::all_of(cuts.begin(), cuts.end(), [](const Place* p) { return p->missing.empty() && !p->byLoss; })) {
            for (const auto* p : cuts) left = std::min(left, p->inertia);
            leftText = "いちばん欠けた所の断面二次モーメントが全長に続くと見て " + num(left, 3);
          } else leftMissing = "たわみ：欠き取りの後に残る断面二次モーメントの割合（出典つき）か、欠き取りの寸法が未入力です";
        }
        one["sag_exempt"] = w.floorBeam && exempt;
        const std::array<Case, 3> sagCase = {Case{"long_always", "長期・常時", "G＋P（たわみ用）", false, false, 0, false}, Case{"long_snow", "長期・積雪時", "G＋P（たわみ用）＋0.7S", false, true, 0.7, false},
                                             Case{"short_snow", "短期・積雪時", "G＋P（たわみ用）＋S", true, true, 1, false}};
        for (std::size_t k = 0; k < sagCase.size(); ++k) {
          const Case& c = sagCase[k];
          const json limit = part(own, sagCases()[k].first.c_str());
          if (k == 1 && snow_.region != "heavy") continue;
          if (k > 0 && !limit.is_object()) continue;  // no law's limit: only against the person's
          auto& lacks = c.shortTerm ? lacksShort : lacksLong;
          const bool needed = limit.is_object() || (k == 0 && byLaw);
          if (w.youngs <= 0) {
            if (needed) add(lacks, "たわみ：ヤング係数が未入力です（梁の材に値と出典を入れます）");
            continue;
          }
          if (!leftMissing.empty()) {
            if (needed) add(lacks, leftMissing);
            continue;
          }
          if (c.s > 0 && !snow_.load) {
            add(lacks, snow_.missing);
            continue;
          }
          const double creep = k == 0 ? 2 : limit.at("creep").get<double>();
          const double sag = SimpleBeam(together(w.sagLoads, w.snowLoads, c.s), span).sag(w.youngs * I * left * w.cosine() * w.cosine()), whole = sag * creep;
          const std::string words = "たわみ δ ＝ " + num(sag, 2) + " mm（E " + num(w.youngs, 0) + "、I " + num(I, 0) + " × " + num(left, 3) + "。" + leftText + "）× 変形増大係数 " + num(creep, 1) + " ＝ " +
                                    num(whole, 2) + " mm ＝ 支えの間の 1/" + (whole > 0 ? num(span / whole, 0) : std::string("∞"));
          if (k == 0) one["deflection"] = {{"mm", cut(sag, 3)}, {"creep", creep}, {"with_creep_mm", cut(whole, 3)}, {"span_over", whole > 0 ? json(cut(span / whole, 0)) : json(nullptr)}, {"inertia_factor", cut(left, 4)},
                                           {"text", words + (needed ? "" : exempt && w.floorBeam ? "（梁せいが支えの間の 1/12 を超えるので、告示第1459号の検証は要りません）" : "（床の梁ではないので告示第1459号の対象外。限度を入れると比べます）")}};
          if (k == 0 && byLaw) check("deflection", c, "告示第1459号 1/250", whole, span / 250, "mm", words + " / 1/250");
          if (limit.is_object()) {
            const double ratio = limit.at("ratio");
            check("deflection", c, "入力の限度 1/" + num(ratio, 0), whole, span / ratio, "mm", words + " / 1/" + num(ratio, 0) + "（" + sourceWords(limits) + "）");
            if (const auto most = numberIn(limit, "abs_mm")) check("deflection", c, "入力の限度 " + num(*most, 0) + " mm", whole, *most, "mm", words + " / " + num(*most, 0) + " mm（" + sourceWords(limits) + "）");
          }
        }
      }
      close();
    }
    const auto word = [](bool bad, bool open) { return bad ? "over" : open ? "not_evaluated" : "within"; };
    const std::string status = word(over, longOpen || shortOpen);
    row["status"] = status, row["long_status"] = word(longOver, longOpen), row["short_status"] = word(shortOver, shortOpen);
    row["missing"] = missing, row["warnings"] = warnings, row["reason"] = joined(missing);
    row["text"] = b.storey + " " + nameOf(b) + "（" + place + "）：" + (status == "within" ? "参考値内" : status == "over" ? "参考値を外れる" : "未評価") +
                  (row["worst"].is_null() ? std::string()
                                          : "。計算できた中でいちばん大きい検定比 " + num(worst, 2) + "（" + row["worst"].at("label").get<std::string>() + "・" + row["worst"].at("what").get<std::string>() + "・" +
                                                row["worst"].at("where").get<std::string>() + "）") +
                  (missing.empty() ? std::string() : "。未評価の所：" + joined(missing)) + (warnings.empty() ? std::string() : "。注意：" + joined(warnings));
    ++counts[status];
    rows.push_back(std::move(row));
  }
  json known = json::array();  // the upper storeys' walls, for the input
  for (const auto& w : walls_)
    known.push_back({{"id", w.id}, {"floor", w.floor}, {"direction", w.direction}, {"line_mm", cut(w.line, 0)}, {"from_mm", cut(w.from, 0)}, {"to_mm", cut(w.to, 0)}, {"plus_kn_m", cut(w.plus, 3)},
                     {"minus_kn_m", cut(w.minus, 3)}, {"height_mm", cut(w.height, 0)}, {"missing", w.missing}});
  json assumptions = json::array({
      "支えの間・荷重の拾い方・材は「横架材の検討」と同じです。どの支えの間も、両端を支えた単純梁と見ます（連続梁は見ない。支えの外への持ち出しは、付け根の曲げだけを欠き取りの無い断面で見て、付け根の欠き取り・仕口は見ない）",
      "欠き取り：同じ高さで横から突き付く梁と、梁の上に立つ柱・束を、モデルから場所として拾います。大きさは人の入力です。寸法を入れた時は残った断面そのものの断面係数（上端・下端の小さい方）、"
      "割合を入れた時は足し算で減らします",
      "根太・垂木の掘り込みと、上下に渡る梁の渡りあごは、モデルで材どうしが重なっていれば、その重なりを囲む四角をそのまま欠き取りの大きさと見ます（渡りあごは、重なりの全部を両方の梁から引きます＝大きめ）。触れているだけなら大きさが読めないので、"
      "入力が無い間は未評価です。入力があれば入力が先です。同じ掘り込みの根太・垂木は、最初から最後まで続いていると見て、その範囲のいちばん大きい曲げで見ます",
      "ボルトの穴はモデルに形が無いので拾えません。寸法で入れた仕口と柱脚の所には、ボルトの穴の入力（無い時は径 0）が要ります。割合（出典つき）で入れた仕口は、その割合に仕口の全部が入っていると見ます",
      "並列材の割増し（告示第1452号のただし書）は、条件を満たす事と根拠を人が入れた梁の、曲げの基準強度だけに掛けます。床の根太・屋根の垂木は、この表の対象ではありません",
      "曲げは、欠き取りの無い断面をいちばん大きい曲げで、欠き取りの場所をその場所（材の幅の範囲）の曲げで見ます。耐力壁が足す曲げは、場所に関わらずいちばん大きい値を足します（安全側）",
      "梁に載る耐力壁：壁量計算の 2 階から上の耐力壁・準耐力壁等を、短期許容せん断耐力まで働くと見ます（地震・風の実際の力はそれより小さい事があります）。壁の両端の一対の力 ＝ 1 m あたりの耐力 × 高さ。"
      "支えを越えて続く壁は、支えの間に載る長さの分だけ数えます。ほかの梁が載る時は、その梁の端の力を点の力（上向き・下向きのまま）として足します。どの壁も同時に短期許容せん断耐力まで働くと見ます。X 方向と Y 方向は同時には足しません",
      "多雪区域の水平力時は、令第82条の表のとおり 0.35S を足します",
      "端の見方：梁が通り抜ける所と、柱の上に載るだけの端は横架材の断面で、梁・通し柱に突き付く端と継手は、入力した寸法で見ます。柱の上でほかの梁と出会う端は、どちらが勝つか読めないので「隅の仕口」とします（端ごとに変えられます）",
      "継手が支えの間の途中にある時は、両端の「梁のせん断」の大きい方で見ます。継手は曲げを受けないと見て、近い方の支えの上の上向きの曲げと、そこのせん断の増えた分を見ます（隣の支えの間へ渡る力と、支えの上の欠き取りは見ていません）。継手が 2 つある時や、材が支えを越えて続いていない時は未評価です",
      "「仕口が受ける力」と「梁のせん断」は別の力です。梁のせん断は、支えの左右それぞれのせん断のうち大きい方です（「横架材の検討」「柱と梁の検定」と同じ）。仕口が受ける力は、支えの真下に柱・束がある端では同じ値です（真上の荷重は仕口を通らず"
      "柱へ行くため）。下が梁の端、通し柱の横に付く端、下が柱かどうかモデルから決められない端では、支えの真上と支えの外の荷重も入れた、支えの反力の全部です（安全側）",
      "金物の耐力は短期の値を入れ、長期 1.1/2 倍・長期の積雪時 1.43/2 倍・短期の積雪時 1.6/2 倍で使います（令第89条の比）。金物の時は、梁の断面のせん断も並べて見ます",
      "たわみの荷重は、積載を令第85条の表（一）（は）の値（梁・柱を伝って来る分も）で計算し、応力の荷重と分けます。変形増大係数は長期 2（告示第1459号）、積雪時は入力の値です",
      "見ていない物：引抜き、めり込み、火打の仕口の欠き取り。耐風梁（面外の風との 2 軸の曲げ）と梁の軸力は「耐風梁・外周の柱・横架材の軸力」の表です",
  });
  return json{{"beams", rows},
              {"counts", {{"within", counts["within"]}, {"over", counts["over"]}, {"not_evaluated", counts["not_evaluated"]}}},
              {"upper_walls", known},
              {"wall_missing", wallMissing_},
              {"snow", snow_.text},
              {"input", in_}, {"published", publishedCuts(spans_)},
              {"assumptions", assumptions},
              {"basis",
               "力の組合せ：建築基準法施行令 第82条第二号の表。許容応力度：同 第89条。たわみ：平成12年建設省告示第1459号（床面に用いるはり。梁せい ÷ 支えの間 が 1/12 を超えれば検証不要、たわみ × 2 ÷ 支えの間 ≦ 1/250）、"
               "積載荷重 令第85条第1項の表。中央部附近の下側の欠込み：同 第44条。壁倍率 1 あたり 1.96 kN/m：国住指第1335号（平成19年6月20日、改正 国住指第1856号 平成19年8月10日）別表1 木造。"
               "曲げ・せん断・たわみ・残った断面の式は材料力学で、令・告示に式はありません。仕口の有効断面積 Ae ＝ A0 × d'/d（＝ A0²÷A。下側の欠き取りが端の断面を弱める分）は " + std::string(kNotchedEnd) + "。欠き取りの割合・金物の耐力・1/250 以外の限度は、法令の本文に無いので人の入力です"},
              {"notice", "参考値です（構造計算書ではありません。適合の判定ではありません）。入力が足りない所は「未評価」のままです"}}
      .dump();
}
}  // namespace

std::string beamDetailChecks(const Document& document, const BeamDetailSources& sources) {
  const construction::checkmemo::Pass pass;  // lane structfig1
  return BeamDetail(document, sources).report();
}

}  // namespace sbr::doc
