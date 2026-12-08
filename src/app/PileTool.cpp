// Lane pile3 (docs/lanes/pile3.md): the piles put, moved and taken away on the view (PileTool.h).
#include "PileTool.h"

#include <algorithm>
#include <cmath>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <Bnd_Box.hxx>
#include <BRep_Builder.hxx>
#include <QKeyEvent>
#include <QRegularExpression>
#include <Quantity_Color.hxx>
#include <TopoDS_Compound.hxx>
#include <gp_Ax2.hxx>
#include <gp_Circ.hxx>
#include <gp_Pln.hxx>

#include "Cursors.h"
#include "Viewport.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/doc/Modeler.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;
constexpr double kPickPixels = 14.0;  // how near (logical px) the cursor must be to a pile or a candidate

QString number(double v) { return QString::number(std::lround(v)); }
// A ring (and a cross when `cross`) of radius r round p, flat.
void ring(BRep_Builder& b, TopoDS_Compound& into, const gp_Pnt& p, double r, bool cross) {
  b.Add(into, BRepBuilderAPI_MakeEdge(gp_Circ(gp_Ax2(p, gp::DZ()), r)).Edge());
  if (!cross) return;
  b.Add(into, BRepBuilderAPI_MakeEdge(p.Translated(gp_Vec(-r * 1.4, 0, 0)), p.Translated(gp_Vec(r * 1.4, 0, 0))).Edge());
  b.Add(into, BRepBuilderAPI_MakeEdge(p.Translated(gp_Vec(0, -r * 1.4, 0)), p.Translated(gp_Vec(0, r * 1.4, 0))).Edge());
}
}  // namespace

QString PileTool::name() const { return QObject::tr("杭を置く"); }
QCursor PileTool::cursor() const { return toolCursor(CursorKind::Pencil); }

void PileTool::setPlan(const std::string& plan) {
  if (plan_ == plan) return;
  plan_ = plan;
  current_ = -1;
}

void PileTool::setShowCandidates(bool show) {
  showCandidates_ = show;
  draw();
}

void PileTool::setShowGridCandidates(bool show) {  // lane ifix
  if (showGridCandidates_ == show) return;
  showGridCandidates_ = show;
  reload();
}

void PileTool::choose(int index) {
  current_ = index >= 0 && index < static_cast<int>(piles_.size()) ? index : -1;
  draw();
}

double PileTool::ringRadius() const { return std::max(pipeD_ > 0 ? pipeD_ / 2 : 0.0, 90.0); }

void PileTool::reload() {
  piles_.clear();
  pileNames_.clear();
  candidates_.clear();
  candidateWhy_.clear();
  pipeD_ = 0;
  const doc::Document& d = host_.modeler().document();
  const doc::Object* root = plan_.empty() ? nullptr : d.find(plan_);
  if (!root || !root->attributes.count("foundation_plan")) {
    draw();
    return;
  }
  // The marks stand on the plan's top (seen over the concrete from above and in 3D).
  const Bnd_Box box = d.worldBounds(*root);
  top_ = box.IsVoid() ? 0.0 : box.CornerMax().Z() + 1.0;
  const auto read = construction::foundationPiles(
      d, json{{"foundation", plan_}, {"candidates", true}, {"grid_candidates", showGridCandidates_}}.dump());
  if (!read) {
    draw();
    return;
  }
  const json entry = json::parse(*read).at("plans").at(0);
  if (entry.at("spec").contains("pipe_d")) pipeD_ = entry.at("spec").at("pipe_d").get<double>();
  for (const auto& p : entry.at("piles")) {
    piles_.emplace_back(p["at"][0].get<double>(), p["at"][1].get<double>(), top_);
    const std::string grid = p.value("grid", std::string());
    pileNames_.push_back(QString::fromStdString(p.at("n").get<std::string>()) +
                         (grid.empty() ? QString() : QStringLiteral("（%1）").arg(QString::fromStdString(grid))));
  }
  for (const auto& c : entry.value("candidates", json::array())) {
    candidates_.emplace_back(c["at"][0].get<double>(), c["at"][1].get<double>(), top_);
    const std::string grid = c.value("grid", std::string());
    candidateWhy_.push_back(QString::fromStdString(c.at("why").get<std::string>()) +
                            (grid.empty() ? QString() : QStringLiteral("（%1）").arg(QString::fromStdString(grid))));
  }
  if (current_ >= static_cast<int>(piles_.size())) current_ = -1;
  draw();
}

void PileTool::draw(std::optional<gp_Pnt> ghost) {
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> shapes;
  BRep_Builder b;
  const double r = ringRadius();
  if (showCandidates_ && !candidates_.empty()) {
    TopoDS_Compound c;
    b.MakeCompound(c);
    for (const auto& p : candidates_) ring(b, c, p, r * 0.6, false);
    shapes.emplace_back(c, Quantity_Color(0.62, 0.74, 0.66, Quantity_TOC_RGB));  // light: offered, not put
  }
  if (!piles_.empty()) {
    TopoDS_Compound c;
    b.MakeCompound(c);
    for (std::size_t i = 0; i < piles_.size(); ++i)
      if (static_cast<int>(i) != current_) ring(b, c, piles_[i], r, true);
    shapes.emplace_back(c, Quantity_Color(0.10, 0.25, 0.65, Quantity_TOC_RGB));
  }
  if (current_ >= 0) {
    TopoDS_Compound c;
    b.MakeCompound(c);
    ring(b, c, piles_[static_cast<std::size_t>(current_)], r * 1.25, true);
    shapes.emplace_back(c, Quantity_Color(0.95, 0.45, 0.05, Quantity_TOC_RGB));
  }
  if (ghost) {
    TopoDS_Compound c;
    b.MakeCompound(c);
    ring(b, c, gp_Pnt(ghost->X(), ghost->Y(), top_), r, true);
    shapes.emplace_back(c, Quantity_Color(0.95, 0.45, 0.05, Quantity_TOC_RGB));
  }
  host_.viewport().setRoleShapes(shapes);
}

void PileTool::activate() {
  resetTracking();
  // No plan chosen yet: the one selected (its root, or a part of it such as a pile), else the document's first.
  const doc::Document& d = host_.modeler().document();
  if (plan_.empty() || !d.find(plan_)) {
    plan_.clear();
    for (const auto& id : host_.selection())
      for (const doc::Object* o = d.find(id); o && plan_.empty(); o = o->parent.empty() ? nullptr : d.find(o->parent))
        if (o->attributes.count("foundation_plan")) plan_ = o->id;
    for (const doc::Object& o : d.objects())
      if (plan_.empty() && o.attributes.count("foundation_plan")) plan_ = o.id;
    current_ = -1;
  }
  host_.viewport().setPickMode(PickMode::None);
  host_.setSelection({});  // Delete takes the chosen pile, never the plan
  dragging_.reset();
  pressedAt_.reset();
  reload();
  host_.setMeasurement(QObject::tr("位置"), QString());
  if (active_) active_(true);
  if (plan_.empty() || !host_.modeler().document().find(plan_)) {
    host_.setStatus(QObject::tr("杭：基礎の計画がありません。ツール › 基礎 › 杭（基礎ぐい）で基礎を選んでください"));
    return;
  }
  host_.setStatus(QObject::tr("杭：クリックで置く（薄い丸は候補：立上りの角・交点。通り芯の交点はパネルの切り替えで）。"
                              "杭をドラッグで動かす、選んで Delete で消す。どれも Ctrl+Z で 1 回で戻ります"));
}

void PileTool::deactivate() {
  cancel();
  host_.viewport().setRoleShapes({});
  if (active_) active_(false);
}

void PileTool::applyMeasurement(const QString& text) {
  QString t = text.trimmed();
  t.replace(QChar(0x3001), QLatin1Char(','));  // 、
  const QStringList xy = t.split(QRegularExpression(QStringLiteral("[,\\s]+")), Qt::SkipEmptyParts);
  bool okX = false, okY = false;
  const double x = xy.value(0).toDouble(&okX), y = xy.value(1).toDouble(&okY);
  if (xy.size() != 2 || !okX || !okY || plan_.empty()) {
    host_.reportError(QObject::tr("杭の位置は「X, Y」（mm）で入れてください: %1").arg(text));
    return;
  }
  const int before = static_cast<int>(piles_.size());
  if (apply({{"add", json::array({{x, y}})}}, QObject::tr("杭 P%1 を (%2, %3) に置きました").arg(before + 1).arg(number(x), number(y)))) {
    choose(before);
    if (chosen_) chosen_(before);
  }
}

void PileTool::cancel() {
  dragging_.reset();
  pressedAt_.reset();
  pressedSpot_.reset();
  moved_ = false;
  resetLock();
  host_.viewport().hideSnap();
  draw();
}

int PileTool::pileAt(const QPoint& pos) const {
  int best = -1;
  double bestDistance = kPickPixels;
  for (std::size_t i = 0; i < piles_.size(); ++i) {
    const auto s = host_.viewport().project(piles_[i]);
    const double distance = std::hypot(s.x - pos.x(), s.y - pos.y());
    if (distance <= bestDistance) {
      bestDistance = distance;
      best = static_cast<int>(i);
    }
  }
  return best;
}

std::optional<PileTool::Spot> PileTool::spotAt(const ToolEvent& e) {
  // A candidate near the cursor first (the places a pile usually goes), then the view's snaps on the plan's top.
  if (showCandidates_) {
    int best = -1;
    double bestDistance = kPickPixels;
    for (std::size_t i = 0; i < candidates_.size(); ++i) {
      const auto s = host_.viewport().project(candidates_[i]);
      const double distance = std::hypot(s.x - e.pos.x(), s.y - e.pos.y());
      if (distance <= bestDistance) {
        bestDistance = distance;
        best = static_cast<int>(i);
      }
    }
    if (best >= 0) {
      snap::SnapResult shown;
      shown.kind = snap::SnapKind::Intersection;
      shown.point = candidates_[static_cast<std::size_t>(best)];
      host_.viewport().showSnap(shown, std::nullopt);
      return Spot{shown.point, QObject::tr("候補：%1").arg(candidateWhy_[static_cast<std::size_t>(best)])};
    }
  }
  const auto s = snapAt(e, std::nullopt, gp_Pln(gp_Pnt(0, 0, top_), gp::DZ()));
  if (!s.valid()) return std::nullopt;
  return Spot{gp_Pnt(s.point.X(), s.point.Y(), top_), snapLabel(s.kind)};
}

void PileTool::mousePress(const ToolEvent& e) {
  if (plan_.empty()) return;
  pressedAt_ = e.pos;
  moved_ = false;
  const int hit = pileAt(e.pos);
  if (hit >= 0) {
    dragging_ = hit;
    current_ = hit;
    if (chosen_) chosen_(hit);
    draw();
    host_.setStatus(QObject::tr("杭 %1：ドラッグで動かす、Delete で消す").arg(pileNames_[static_cast<std::size_t>(hit)]));
    return;
  }
  pressedSpot_ = spotAt(e);
}

void PileTool::mouseMove(const ToolEvent& e) {
  if (plan_.empty()) return;
  if (pressedAt_ && (e.pos - *pressedAt_).manhattanLength() > 4) moved_ = true;
  if (dragging_) {
    if (!moved_) return;
    const auto spot = spotAt(e);
    if (!spot) return;
    draw(spot->point);
    host_.setMeasurement(QObject::tr("位置"), number(spot->point.X()) + QStringLiteral(", ") + number(spot->point.Y()));
    host_.setStatus(QObject::tr("杭 %1 を動かす：%2　離した所に動きます").arg(pileNames_[static_cast<std::size_t>(*dragging_)], spot->why));
    return;
  }
  const int hover = pileAt(e.pos);
  if (hover >= 0) {
    host_.viewport().hideSnap();
    draw();
    host_.setStatus(QObject::tr("杭 %1：クリックで選ぶ、ドラッグで動かす").arg(pileNames_[static_cast<std::size_t>(hover)]));
    return;
  }
  const auto spot = spotAt(e);
  if (!spot) return;
  draw(spot->point);
  host_.setMeasurement(QObject::tr("位置"), number(spot->point.X()) + QStringLiteral(", ") + number(spot->point.Y()));
  host_.setStatus(QObject::tr("杭を置く：%1　クリックで置きます").arg(spot->why));
}

void PileTool::mouseRelease(const ToolEvent& e) {
  if (plan_.empty() || !pressedAt_) return;
  const bool moved = moved_;
  pressedAt_.reset();
  if (dragging_) {
    const int n = *dragging_;
    dragging_.reset();
    if (!moved) return;  // a click on a pile chose it
    const auto spot = spotAt(e);
    if (!spot) {
      draw();
      return;
    }
    if (apply({{"move", json::array({{{"n", n + 1}, {"to", {spot->point.X(), spot->point.Y()}}}})}},
              QObject::tr("杭 P%1 を (%2, %3) に動かしました").arg(n + 1).arg(number(spot->point.X()), number(spot->point.Y()))))
      choose(n);
    return;
  }
  const auto spot = pressedSpot_;
  pressedSpot_.reset();
  if (!spot) return;
  const int before = static_cast<int>(piles_.size());
  if (apply({{"add", json::array({{spot->point.X(), spot->point.Y()}})}},
            QObject::tr("杭 P%1 を置きました（%2）").arg(before + 1).arg(spot->why))) {
    choose(before);
    if (chosen_) chosen_(before);
  }
}

bool PileTool::keyPress(QKeyEvent* event) {
  if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) return removeChosen();
  return DrawingTool::keyPress(event);
}

bool PileTool::removeChosen() {
  if (current_ < 0 || current_ >= static_cast<int>(piles_.size())) return false;
  const int n = current_;
  if (apply({{"remove", json::array({n + 1})}}, QObject::tr("杭 P%1 を消しました（後の杭の番号が 1 つずつ詰まります）").arg(n + 1))) {
    current_ = -1;
    if (chosen_) chosen_(-1);
    draw();
  }
  return true;
}

bool PileTool::apply(const json& change, const QString& done) {
  json args = change;
  args["foundation"] = plan_;
  const auto result = host_.modeler().setFoundationPiles(args.dump());
  host_.viewport().hideSnap();
  if (!result) {
    host_.reportError(QString::fromStdString(result.error()));
    draw();
    return false;
  }
  reload();
  host_.setStatus(done + QObject::tr("。Ctrl+Z で戻せます"));
  if (changed_) changed_();
  return true;
}

}  // namespace sbr::app
