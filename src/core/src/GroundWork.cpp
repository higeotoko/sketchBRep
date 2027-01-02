// Lane refcompare3: the foundation under the ground on the construction set's drawings (GroundWork.h).
#include "GroundWork.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/FoundationDeep.h"  // lane refbuild6
#include "sbr/doc/Document.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/SpecInputs.h"
#include "sbr/doc/StandardSpecs.h"  // lane basestd1

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using nlohmann::json;

const char* const kGravel = "ground_base";
const char* const kBlinding = "ground_blinding";
const char* const kDamp = "ground_damp";

struct Plan {
  json inputs;
  double top = 0;
};
std::vector<Plan> plansOf(const Document& document) {
  std::vector<Plan> out;
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    const json plan = json::parse(stored->second, nullptr, false);
    if (!plan.is_object() || !plan.contains("inputs") || !plan.at("inputs").is_object()) continue;
    if (plan.at("inputs").value("type", std::string("strip")) == "pads") continue;
    out.push_back({plan.at("inputs"), plan.value("top_z", 0.0)});
  }
  return out;
}
json planInputs(const Document& document, double* top) {
  const std::vector<Plan> plans = plansOf(document);
  if (plans.empty()) return {};
  if (top) *top = plans.front().top;
  return plans.front().inputs;
}
std::string mm(double v) {
  std::string d = std::to_string(std::llround(std::abs(v)));
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}
std::string given(const SpecInputs& inputs, const char* key) {
  const auto it = inputs.items.find(key);
  return it == inputs.items.end() ? std::string() : it->second;
}
// An upright view's height of a world z.
std::optional<double> heightOn(const draw::View& view, double z) {
  if (std::abs(view.spec.frame.YDirection().Z() - 1.0) > 1e-6) return std::nullopt;
  return z - view.spec.frame.Location().Z();
}
}  // namespace

namespace {
std::optional<double> groundLineOf(const Document& document) {
  std::optional<double> ground = groundLevelStudy(document).glZ;
  if (!ground)
    for (const FloorLevel& l : document.settings().levels)
      if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) ground = l.elevation;
  return ground;
}
}  // namespace

std::string dampProofUnderGround(const Document& document, double top) {
  const auto ground = groundLineOf(document);
  if (!ground || top > *ground - 1.0) return {};
  return "防湿コンクリート（土間）の上端が GL より " + mm(std::round(*ground - top)) + " mm 低く、床下が地面より低くなります（要確認：上端の高さを決めます）。";
}

double dampProofThickness(const Document& document) {
  const json plan = planInputs(document, nullptr);
  if (!plan.is_object() || plan.value("type", std::string("strip")) != "strip" || !plan.contains("damp_proof_thickness") ||
      !plan.at("damp_proof_thickness").is_number())
    return 0.0;
  return std::max(0.0, plan.at("damp_proof_thickness").get<double>());
}

std::vector<FoundationDepth> foundationDepths(const Document& document) {
  std::vector<FoundationDepth> all;
  const std::vector<Plan> plans = plansOf(document);
  if (plans.empty()) return all;
  const std::optional<double> ground = groundLineOf(document);
  for (const Plan& plan : plans) {
  const json& in = plan.inputs;
  FoundationDepth out;
  out.top = plan.top;
  out.ground = ground;
  out.mat = in.value("type", std::string("strip")) == "mat";
  out.base = out.top - in.value("stem_height", out.mat ? 400.0 : 600.0);
  out.bottom = out.base - (out.mat ? in.value("slab_thickness", 150.0) + std::max(0.0, in.value("edge_depth", 150.0)) : in.value("footing_thickness", 150.0));
  all.push_back(out);
  }
  return all;
}
std::optional<FoundationDepth> foundationDepth(const Document& document) {
  const auto all = foundationDepths(document);
  return all.empty() ? std::nullopt : std::optional<FoundationDepth>(all.front());
}
bool foundationDepthsDiffer(const Document& document) {
  const auto all = foundationDepths(document);
  return std::any_of(all.begin(), all.end(), [&](const FoundationDepth& d) { return d.mat != all.front().mat || std::abs(d.bottom - all.front().bottom) > 0.5; });
}

std::vector<SurfaceTop> foundationTops(const Document& document) {
  std::vector<SurfaceTop> out;
  const auto add = [&](SurfaceTop t) {
    if (std::none_of(out.begin(), out.end(), [&](const SurfaceTop& o) { return o.name == t.name && std::abs(o.z - t.z) < 0.5; })) out.push_back(std::move(t));
  };
  double damp = 0;
  for (const Plan& plan : plansOf(document)) {
    const json& in = plan.inputs;
    const bool mat = in.value("type", std::string("strip")) == "mat";
    const double base = plan.top - in.value("stem_height", mat ? 400.0 : 600.0);
    if (mat) {
      add({"耐圧盤", {}, base});
      continue;
    }
    damp = in.value("damp_proof_thickness", 0.0);
    if (damp > 0) add({"防湿コンクリート", {}, in.value("damp_proof_top_z", base + damp)});
  }
  for (const DeepFoundation& d : deepFoundations(document))
    if (d.mat || (d.damp && damp > 0)) add({d.mat ? "耐圧盤" : "防湿コンクリート", d.roomName.empty() ? "掘り下げた所" : "掘り下げた所・" + d.roomName, d.baseZ + (d.mat ? 0.0 : damp)});
  return out;
}

std::optional<double> thicknessIn(const std::string& words) {
  const auto figure = [&](std::size_t at) -> std::optional<double> {
    for (;;) {
      if (at < words.size() && (words[at] == ' ' || words[at] == '=' || words[at] == ':')) ++at;
      else if (words.compare(at, 3, "　") == 0 || words.compare(at, 3, "さ") == 0 || words.compare(at, 3, "み") == 0) at += 3;
      else break;
    }
    if (at >= words.size() || words[at] < '0' || words[at] > '9') return std::nullopt;
    const double v = std::strtod(words.c_str() + at, nullptr);
    return v > 0.0 && v <= 1000.0 ? std::optional<double>(v) : std::nullopt;
  };
  for (std::size_t at = words.find("厚"); at != std::string::npos; at = words.find("厚", at + 3))
    if (const auto v = figure(at + 3)) return v;
  for (std::size_t at = 0; at < words.size(); ++at)
    if ((words[at] == 't' || words[at] == 'T') && (at == 0 || !std::isalpha(static_cast<unsigned char>(words[at - 1]))))
      if (const auto v = figure(at + 1)) return v;
  if (const auto unit = words.find("mm"); unit != std::string::npos) {
    std::size_t from = unit;
    while (from > 0 && words[from - 1] == ' ') --from;
    while (from > 0 && ((words[from - 1] >= '0' && words[from - 1] <= '9') || words[from - 1] == '.')) --from;
    return figure(from);
  }
  return std::nullopt;
}

namespace {
const StandardRow* usualRow(const std::string& key) {
  const std::string id = key == kGravel ? "ground-base-kokyo-r7" : key == kBlinding ? "ground-blinding-kokyo-r7" : "damp-film-kokyo-r7";
  const auto& rows = standardSpecs().rows;
  const auto it = std::find_if(rows.begin(), rows.end(), [&](const StandardRow& r) { return r.id == id; });
  return it == rows.end() ? nullptr : &*it;
}
}  // namespace

std::vector<LaidLayer> laidLayers(const Document& document) {
  const SpecInputs inputs = specInputsOf(document);
  std::vector<LaidLayer> out;
  for (const auto& [key, name] : {std::make_pair(kBlinding, "捨てコンクリート"), std::make_pair(kDamp, "防湿シート"), std::make_pair(kGravel, "砕石など")}) {
    LaidLayer l;
    l.key = key, l.name = name, l.words = given(inputs, key);
    for (const std::string& no : {std::string("なし"), std::string("無し"), l.name + "なし", l.name + "無し"}) l.none = l.none || l.words.rfind(no, 0) == 0;
    l.standard = l.words.empty();
    if (l.none) l.thickness = 0.0;
    else if (l.key != kDamp) {
      if (!l.standard) l.thickness = thicknessIn(l.words);
      if (!l.thickness)
        if (const StandardRow* usual = usualRow(l.key)) l.thickness = thicknessIn(usual->value), l.usualThickness = l.thickness.has_value();
    }
    out.push_back(std::move(l));
  }
  return out;
}
std::string laidLayersSource() {
  const StandardRow* usual = usualRow(kGravel);
  return usual ? usual->origin() : std::string();
}
std::string LaidLayer::value() const {
  if (standard) return thickness ? "厚 " + mm(*thickness) + "（標準）" : "（標準）";
  return words + (usualThickness ? "（厚さは標準の " + mm(*thickness) + "）" : "");
}
std::string LaidLayer::text() const {
  const std::string bare = standard && key == kGravel ? "砕石" : name, v = value();
  return v.rfind("（", 0) == 0 ? bare + v : v.rfind(bare, 0) == 0 && none ? v : bare + " " + v;
}
std::string LaidLayer::label() const {
  if (standard) return (key == kGravel ? "砕石" : name) + "（標準）";
  return std::string(key == kGravel ? "地業" : name) + " " + value();  // (given, the 地業 says its own material: 「地業 砕石 厚 120」)
}

std::string groundWorkWords(const Document& document) {
  const std::vector<LaidLayer> layers = laidLayers(document);
  std::string out;
  for (const char* key : {kGravel, kBlinding, kDamp})
    for (const LaidLayer& l : layers)
      if (l.key == key) out += (out.empty() ? "" : "、") + l.text();
  return out;
}
std::string groundWorkNote(const Document& document) {
  const json plan = planInputs(document, nullptr);
  if (!plan.is_object()) return {};
  const std::string words = groundWorkWords(document);
  // Lane drawreview5: the thin slab under the floor by name (a strip's, on its footing).
  std::string damp;
  if (plan.value("type", std::string("strip")) == "strip" && plan.contains("damp_proof_thickness") && plan.at("damp_proof_thickness").is_number() &&
      plan.at("damp_proof_thickness").get<double>() > 0) {
    const double thick = plan.at("damp_proof_thickness").get<double>();
    // Lane houses6b (C-4): where it lies: on the footings, or higher on a fill (damp_proof_top_z).
    const auto depth = foundationDepth(document);
    const bool raised = plan.contains("damp_proof_top_z") && plan.at("damp_proof_top_z").is_number();
    const double top = raised ? plan.at("damp_proof_top_z").get<double>() : depth ? depth->base + thick : 0.0;
    std::string where = "底盤の上";
    if (raised && depth && top - thick > depth->base + 1.0) {
      where = "埋め戻しの上";
      if (depth->ground) where += "、上端 GL" + std::string(top < *depth->ground - 0.5 ? "-" : "+") + mm(std::round(std::abs(top - *depth->ground)));
    }
    damp = "床下の防湿コンクリート（土間）：厚さ " + mm(thick) + " mm（" + where + "）。" + (depth ? dampProofUnderGround(document, top) : std::string());
    // Lane sameid1: where it is dug down it lies lower still.
    if (depth && depth->ground)
      for (const DeepFoundation& deep : deepFoundations(document)) {
        const double there = deep.baseZ + thick;
        if (!deep.damp || there > *depth->ground - 1.0) continue;
        damp += "掘り下げた所（" + (deep.roomName.empty() ? std::to_string(deep.no) : deep.roomName) + "）の防湿コンクリートの上端は GL より " +
                mm(std::round(*depth->ground - there)) + " mm 低い。";
      }
  }
  return "基礎の下（地業）：" + words + (words.find("標準") == std::string::npos ? "" : "。標準の出所は特記仕様書の注") + "。" + damp;
}

void addFoundationDepth(const Document& document, draw::View& view, std::optional<double> side, double away, const DeepFoundation* here) {
  auto depth = foundationDepth(document);
  if (depth && foundationDepthsDiffer(document)) {  // lane codereview4: which of them this drawing cuts is not read here
    view.calculationNotes.push_back("根入れ深さ・基礎の下端：深さか種類の違う基礎が 2 つ以上あるので、この図には書いていません（基礎の詳細図・基礎伏図）。");
    return;
  }
  for (std::string& note : deepFoundationNotes(document)) view.calculationNotes.push_back(std::move(note));  // lane refbuild6
  if (depth && here) depth->bottom = here->bottomZ;  // lane drawsmall4 (掘り下げた例題Nの矩計図: the depth of the place beside it)
  if (!depth || !depth->ground || depth->bottom > *depth->ground - 1.0) return;
  const auto bottom = heightOn(view, depth->bottom), ground = heightOn(view, *depth->ground);
  if (!bottom || !ground) return;
  gp_Vec2d offset(away, 0);
  if (!side) {  // beside the nearest chain of heights there is
    for (const draw::DimensionMark& d : view.dimensions) {
      if (std::abs(d.a.X() - d.b.X()) > 0.5 || std::abs(d.offset.Y()) > 0.5 || std::abs(std::min(d.a.Y(), d.b.Y()) - *ground) > 200.0) continue;
      if (side && std::abs(d.offset.X()) >= std::abs(offset.X())) continue;
      side = d.a.X(), offset = d.offset;
    }
    if (!side) return;
  }
  // A chain that ends under the GL (at the 平均地盤面) is not gone on with: the depth is from the GL, in a line of its own.
  if (std::any_of(view.dimensions.begin(), view.dimensions.end(), [&](const draw::DimensionMark& d) {
        return std::abs(d.a.X() - d.b.X()) < 0.5 && std::abs(d.a.X() + d.offset.X() - *side - offset.X()) < 0.5 &&
               std::min(d.a.Y(), d.b.Y()) < *ground - 1.0 && std::max(d.a.Y(), d.b.Y()) > *ground - 1.0;
      }))
    offset *= 0.45;
  view.dimensions.push_back({gp_Pnt2d(*side, *bottom), gp_Pnt2d(*side, *ground), offset, "根入れ深さ " + mm(*depth->ground - depth->bottom)});
  // From the ±0 of the levels the view has.
  if (!view.levels.empty()) {
    draw::LevelMark mark;
    mark.v = *bottom;
    mark.name = here ? "基礎の下端（掘り下げた所）" : deepFoundations(document).empty() ? "基礎の下端" : "基礎の下端（掘り下げの外）";  // lane refbuild6
    mark.elevation = view.levels.front().elevation + (*bottom - view.levels.front().v);
    view.levels.push_back(mark);
  }
}

void keepFrameGrids(draw::View& view) {
  double left = 1e300, right = -1e300;
  const auto add = [&](const gp_Pnt2d& p) { left = std::min(left, p.X()), right = std::max(right, p.X()); };
  for (const draw::View::MemberMark& m : view.parts.empty() ? view.members : view.parts)  // lane plainframe1: the sections beside are `members`
    for (const gp_Pnt2d& p : m.body) add(p);
  if (left > right) return;
  for (const draw::Item& i : view.items)  // and what is cut there with no name of its own (the foundation)
    if (i.pen == draw::Pen::Cut && i.kind != draw::Item::Kind::Text)
      for (const gp_Pnt2d& p : i.points) add(p);
  const auto past = [&](const draw::GridMark& g) { return !g.inPlan && (g.point.X() < left - 300.0 || g.point.X() > right + 300.0); };
  if (std::count_if(view.grids.begin(), view.grids.end(), [&](const draw::GridMark& g) { return !past(g); }) < 2) return;
  view.grids.erase(std::remove_if(view.grids.begin(), view.grids.end(), past), view.grids.end());
}

void addFrameHeights(const Document& document, draw::View& view) {
  double right = -1e300;
  for (const draw::View::MemberMark& m : view.parts.empty() ? view.members : view.parts)  // lane plainframe1: the sections beside are `members`
    for (const gp_Pnt2d& p : m.body) right = std::max(right, p.X());
  if (right < -1e299) return;
  const double sp = view.spec.paperScale > 0 ? view.spec.paperScale : 100.0, away = 9.0 * sp;
  std::vector<double> chain;
  std::optional<double> ground;
  if (const auto depth = foundationDepth(document); depth && depth->ground) ground = heightOn(view, *depth->ground);
  for (const draw::LevelMark& l : view.levels)
    if (l.name.find("天端") != std::string::npos) chain.push_back(l.v);
  if (chain.empty()) return;
  if (ground) chain.push_back(*ground);
  std::sort(chain.begin(), chain.end());
  chain.erase(std::unique(chain.begin(), chain.end(), [](double a, double b) { return b - a < 1.0; }), chain.end());
  for (std::size_t k = 0; k + 1 < chain.size(); ++k)
    view.dimensions.push_back({gp_Pnt2d(right, chain[k]), gp_Pnt2d(right, chain[k + 1]), gp_Vec2d(away, 0), mm(chain[k + 1] - chain[k])});
  addFoundationDepth(document, view, right, away);
}
}  // namespace sbr::doc
