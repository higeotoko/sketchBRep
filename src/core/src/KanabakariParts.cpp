// Lane plainelev1: KanabakariParts.h.
#include "KanabakariParts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "BuildingParts.h"
#include "FoundationSectionDraw.h"
#include "GroundWork.h"
#include "sbr/ConstructionRoofParts.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofBoards.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SpecInputs.h"

namespace sbr::doc::detail {
namespace {
namespace bp = draw::parts;
using draw::Item;
using draw::Pen;
using draw::SectionInk;
using Mark = SectionInk::Material;

std::string figure(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", std::round(v * 10) / 10);
  return b;
}
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
Item stroke(const gp_Pnt2d& a, const gp_Pnt2d& b, double width = 0.13) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = Pen::Text;
  i.width = width;
  i.points = {a, b};
  return i;
}
Item words(const gp_Pnt2d& at, const std::string& text) {
  Item i;
  i.kind = Item::Kind::Text;
  i.pen = Pen::Text;
  i.text = text;
  i.height = 2.5;
  i.vAlign = 1;
  i.points = {at};
  return i;
}
}  // namespace

void LayerLists::add(const gp_Pnt2d& at, std::string title, std::vector<std::string> lines) { lists_.push_back({at, std::move(title), std::move(lines)}); }

void LayerLists::draw() {
  const double row = 4.0 * sp_, gap = 2.5 * sp_;
  std::stable_sort(lists_.begin(), lists_.end(), [](const List& a, const List& b) { return a.at.Y() > b.at.Y(); });
  // Each at its own height; those that would run into the one above go down, and a run of them back up by half of what it went.
  std::vector<double> top(lists_.size());
  for (std::size_t i = 0; i < lists_.size(); ++i) {
    top[i] = lists_[i].at.Y();
    if (i > 0) top[i] = std::min(top[i], top[i - 1] - row * static_cast<double>(lists_[i - 1].lines.size() + 1) - gap);
  }
  for (std::size_t i = 0; i < lists_.size();) {
    std::size_t j = i + 1;
    while (j < lists_.size() && top[j] < lists_[j].at.Y() - 1.0) ++j;
    if (j > i + 1) {
      double up = (lists_[j - 1].at.Y() - top[j - 1]) / 2;
      if (i > 0) up = std::min(up, top[i - 1] - row * static_cast<double>(lists_[i - 1].lines.size() + 1) - gap - top[i]);
      for (std::size_t k = i; k < j && up > 0; ++k) top[k] += up;
    }
    i = j;
  }
  for (std::size_t i = 0; i < lists_.size(); ++i) {
    const List& l = lists_[i];
    Item dot;
    dot.kind = Item::Kind::Fill;
    dot.pen = Pen::Text;
    dot.closed = true;
    for (int k = 0; k < 8; ++k) dot.points.emplace_back(l.at.X() + 0.45 * sp_ * std::cos(M_PI * k / 4), l.at.Y() + 0.45 * sp_ * std::sin(M_PI * k / 4));
    view_.items.push_back(std::move(dot));
    const gp_Pnt2d end(x_ - 1.2 * sp_, top[i]), knee(x_ - 5.0 * sp_ - std::min(8.0 * sp_, std::abs(top[i] - l.at.Y())), l.at.Y());
    if (std::abs(top[i] - l.at.Y()) < 0.5) {
      view_.items.push_back(stroke(l.at, end));
    } else {
      if (knee.X() > l.at.X()) view_.items.push_back(stroke(l.at, knee));
      view_.items.push_back(stroke(knee.X() > l.at.X() ? knee : l.at, gp_Pnt2d(x_ - 4.0 * sp_, top[i])));
      view_.items.push_back(stroke(gp_Pnt2d(x_ - 4.0 * sp_, top[i]), end));
    }
    view_.items.push_back(words(gp_Pnt2d(x_, top[i]), l.title));
    for (std::size_t k = 0; k < l.lines.size(); ++k) view_.items.push_back(words(gp_Pnt2d(x_ + 2.0 * sp_, top[i] - row * static_cast<double>(k + 1)), l.lines[k]));
    if (!l.lines.empty()) view_.items.push_back(stroke(gp_Pnt2d(x_ + 0.5 * sp_, top[i] - 0.55 * row), gp_Pnt2d(x_ + 0.5 * sp_, top[i] - row * (static_cast<double>(l.lines.size()) + 0.4))));
  }
}

std::vector<std::string> layerLines(const Document& document, const Object& body) {
  std::vector<std::string> out;
  const auto usage = writtenLayers(document, body);
  const std::string insulation = Modeler::insulationText(body);
  const auto in = insulatedLayers(document, body);
  bool told = insulation.empty();
  if (usage)
    for (std::size_t i = 0; i < usage->layers.size(); ++i) {
      const auto& l = usage->layers[i];
      std::string line = l.name + (l.thickness > 0.05 ? " " + figure(l.thickness) : std::string());
      if (!told && !in.empty() && i == in.front()) {
        if (has(l.name, "断熱") || insulation.find(l.name) != std::string::npos) line = insulation;
        else line += "（間に " + insulation + "）";
        told = true;
      }
      out.push_back(std::move(line));
    }
  if (!told) out.push_back("断熱：" + insulation);
  return out;
}

std::vector<std::string> drawEaveEdge(const Document& document, const EaveEdge& e, draw::View& view, double scale) {
  std::vector<std::string> names;
  SectionInk ink(scale);
  const SpecInputs inputs = specInputsOf(document);
  const auto given = [&](const char* key) { const auto it = inputs.items.find(key); return it == inputs.items.end() ? std::string() : it->second; };
  // the shapes of the 部分詳細図（軒先） (EaveFigure.cpp), at this scale only their outlines
  const double in = e.fasciaLow ? e.fasciaIn : e.edge, out = e.fasciaLow ? e.edge : e.edge - 39.0;
  const double low = e.fasciaLow ? *e.fasciaLow : std::min(e.low - 26.0, e.high - 120.0), top = e.high - 4.0;
  if (!e.gutterDrawn) {
    std::optional<double> width, height;
    bool half = true;
    for (const PlacedRoofPart& p : roofParts(document))
      if (p.spec.kind == "roof_gutter") width = p.spec.width, height = p.spec.height, half = p.spec.shape != "box";
    const auto g = bp::gutter(ink, out, top - 30.0, width.value_or(105.0), height.value_or(60.0), half);
    const std::string name = given("ext_gutter");
    names.push_back("軒樋");
    view.members.push_back({g.trough, name.empty() ? std::string("軒樋") : has(name, "軒樋") ? name : "軒樋 " + name});
  }
  if (!e.fasciaLow) {
    std::string name = given("ext_fascia");
    names.push_back("鼻隠し");
    if (name.empty()) name = construction::fasciaFinishWords(document);
    ink.body({{out, low}, {in, low}, {in, e.high - 2.0}, {out, top}}, Mark::None, {}, 0.35);
    ink.line(Pen::Visible, {out + 15.0, low}, {out + 15.0, e.high - 3.0}, 0.13);
    view.members.push_back({gp_Pnt2d(out + 2.0, low + (top - low) * 0.3), name.empty() ? std::string("鼻隠し") : has(name, "鼻隠し") ? name : "鼻隠し " + name});
  }
  const std::string soffit = soffitWords(document);
  const double face = low + 14.0, span = e.wallFace - in;
  const bool open = has(soffit, "現し") || has(soffit, "あらわし") || has(soffit, "露し");
  if (!open && span > 160.0) {
    ink.body({{in, face}, {e.wallFace, face}, {e.wallFace, face + 12.0}, {in, face + 12.0}}, Mark::None, {}, 0.35);
    names.push_back("軒天と下地");
    const int n = std::max(1, static_cast<int>(std::ceil((span - 42.0) / 455.0)));
    for (int k = 0; k <= n; ++k) {
      const double u = in + 1.0 + (span - 42.0) * k / n, under = e.low + e.slope * (u - e.edge);
      const double h = std::min(40.0, under - face - 12.0);
      if (h > 12.0) ink.body({{u, face + 12.0}, {u + 40.0, face + 12.0}, {u + 40.0, face + 12.0 + h}, {u, face + 12.0 + h}}, Mark::TimberMinor, {}, 0.25);
    }
    view.members.push_back({gp_Pnt2d(in + span * 0.45, face), soffit.empty() ? std::string("軒天") : has(soffit, "軒天") ? soffit : "軒天 " + soffit});
  }
  for (Item& i : ink.take()) view.items.push_back(std::move(i));
  return names;
}

std::vector<std::string> drawLaidLayers(const Document& document, const std::vector<gp_Pnt2d>& bottom, draw::View& view, double scale) {
  std::vector<std::string> names;
  if (bottom.size() < 2) return names;
  SectionInk ink(scale);
  std::vector<gp_Pnt2d> top = bottom;
  for (const GroundLayer& l : groundLayers(document, scale)) {
    if (l.thickness <= 0) {  // a sheet
      ink.path(Pen::Cut, top, false, 0.3);
      names.push_back(l.name);
      continue;
    }
    ink.layers(top, l.thickness, l.material, 0.18);
    names.push_back(l.name);
    if (const int pattern = draw::patternOf(l.material); pattern != 0) view.hatchPatterns.insert(pattern);
    for (gp_Pnt2d& p : top) p.SetY(p.Y() - l.thickness);
  }
  for (Item& i : ink.take()) view.items.push_back(std::move(i));
  return names;
}
}  // namespace sbr::doc::detail
