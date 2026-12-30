// See ExteriorTool.h.
#include "ExteriorTool.h"

#include <algorithm>
#include <cmath>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Compound.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Ax2.hxx>
#include <gp_Circ.hxx>

#include "Cursors.h"
#include "NumberFields.h"
#include "Viewport.h"
#include "sbr/doc/ExteriorDevices.h"
#include "sbr/doc/ExteriorWorks.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;
constexpr const char* kMarks = "exterior";

QString words(const std::string& s) { return QString::fromStdString(s); }
json pointsOf(const std::vector<gp_Pnt>& points) {
  json out = json::array();
  for (const gp_Pnt& p : points) {
    const double x = std::round(p.X()), y = std::round(p.Y());
    if (out.empty() || std::hypot(out.back()[0].get<double>() - x, out.back()[1].get<double>() - y) >= 1.0) out.push_back({x, y});
  }
  return out;
}
bool stands(const std::string& item) {  // a number typed after it is its height
  return item == "gate" || item == "gate_post" || item == "tree" || doc::exteriorKindIsStructure(item);
}
}  // namespace

bool ExteriorTool::byClick() const { return item_ == "tree" || item_ == "height" || doc::isSiteDeviceKind(item_); }

double ExteriorTool::groundZ() const { return doc::lightModel(host_.modeler().document()).groundZ; }

std::optional<gp_Pnt> ExteriorTool::groundPoint(const ToolEvent& e) const {
  const double ground = groundZ();
  const snap::Ray ray = host_.viewport().rayAt(e.pos);
  if (std::abs(ray.direction.Z()) < 1e-6) return std::nullopt;
  const double t = (ground - ray.origin.Z()) / ray.direction.Z();
  return gp_Pnt(ray.origin.X() + ray.direction.X() * t, ray.origin.Y() + ray.direction.Y() * t, ground);
}

QString ExteriorTool::name() const {
  if (item_ == "height") return QObject::tr("地面の高さ");
  if (const doc::SiteDeviceKind* k = doc::siteDeviceKind(item_)) return words(k->label);
  return words(doc::exteriorKindName(item_));
}
QCursor ExteriorTool::cursor() const { return toolCursor(byClick() ? CursorKind::Text : CursorKind::Pencil); }
QString ExteriorTool::settingsText() const { return QObject::tr("実施図の外構図に出ます"); }

QString ExteriorTool::startText() const {
  if (item_ == "height") return QObject::tr("地面の高さ：点をクリックし、±0 からの高さ（mm）と Enter");
  if (const doc::SiteDeviceKind* k = doc::siteDeviceKind(item_))
    return k->height > 0 ? QObject::tr("%1：門柱・塀の近くをクリック（その面に付きます。無い所は地面に立てます）").arg(name())
                         : QObject::tr("%1：地面の置く所をクリック").arg(name());
  if (item_ == "tree") return QObject::tr("樹木：植える所をクリック");
  if (item_ == "apron") return QObject::tr("犬走り：壁に沿って、建物を左に見て点をクリック　Enter・2 回：終わり");
  if (doc::exteriorKindIsArea(item_)) return QObject::tr("%1：角から角へドラッグ（四角）　斜めの形は角を順にクリック").arg(name());
  return QObject::tr("%1：両端をクリック　Enter・2 回：終わり").arg(name());
}

QString ExteriorTool::finishedText(std::size_t) const { return said_; }

bool ExteriorTool::canFinishHere() const {
  return points_.size() >= (doc::exteriorKindIsArea(item_) && item_ != "apron" ? 3u : 2u);
}

void ExteriorTool::activate() {
  row_.reset(), deviceAt_.reset(), dragged_.reset(), pressedAt_.reset();
  waiting_ = false;
  PlanPolylineTool::activate();
  host_.viewport().setSnapCeiling(groundZ() + 2500.0);  // as the 塀's: not a roof or an upper floor
  showMarks();
}

void ExteriorTool::deactivate() {
  // Unlike a line, an unfinished one is let go: what is put here needs its whole outline.
  cancel();
  PlanPolylineTool::deactivate();
  host_.viewport().setSnapCeiling(std::nullopt);
  host_.viewport().setMarks(kMarks, {});
}

void ExteriorTool::cancel() {
  pressedAt_.reset(), dragged_.reset();
  if (waiting_) row_.reset(), waiting_ = false;
  PlanPolylineTool::cancel();
}

std::vector<gp_Pnt> ExteriorTool::rectangle(const gp_Pnt& from, const gp_Pnt& to) const {
  // Along the work plane's axes, so that a turned grid's rectangle is turned too.
  gp_Dir x = host_.viewport().constructionPlane().XAxis().Direction();
  const gp_Vec flat(x.X(), x.Y(), 0);
  const gp_Vec ex = flat.Magnitude() > 0.1 ? flat.Normalized() : gp_Vec(1, 0, 0), ey(-ex.Y(), ex.X(), 0);
  const gp_Vec d(from, gp_Pnt(to.X(), to.Y(), from.Z()));
  return {from, from.Translated(ex * d.Dot(ex)), from.Translated(d), from.Translated(ey * d.Dot(ey))};
}

void ExteriorTool::mousePress(const ToolEvent& e) {
  if (waiting_) row_.reset(), waiting_ = false;
  if (!byClick()) {
    if (points_.empty()) pressedAt_ = e.pos;
    PlanPolylineTool::mousePress(e);
    return;
  }
  rectangle_ = false;
  if (doc::isSiteDeviceKind(item_)) {
    deviceAt_ = groundPoint(e);
    if (deviceAt_) placeDevice(std::nullopt, false);
    return;
  }
  const snap::SnapResult snapped = snapAt(e, std::nullopt, std::nullopt);
  const auto at = snapped.valid() ? std::optional<gp_Pnt>(snapped.point) : groundPoint(e);
  if (!at) return;
  if (item_ == "height") {
    row_ = json{{"at", {std::round(at->X()), std::round(at->Y())}}};
    waiting_ = true;
    showMarks();
    host_.setMeasurement(QObject::tr("高さ（±0 から）"), QString());
    host_.setStatus(QObject::tr("この点の計画の高さを、±0 からの mm で入れて Enter（下は -450 のように）"));
    return;
  }
  row_ = json{{"kind", item_}, {"points", pointsOf({*at})}};
  if (put(false)) host_.setStatus(QObject::tr("樹木を置きました。数字と Enter で高さ。続けてクリックで次の木（Ctrl+Z で戻せます）"));
}

void ExteriorTool::mouseMove(const ToolEvent& e) {
  if (waiting_) return;
  if (doc::isSiteDeviceKind(item_)) {
    const auto at = groundPoint(e);
    if (!at) return;
    const auto fit = doc::fitSiteDevice(doc::standFaces(host_.modeler().document()), at->Z(), item_, *at);
    if (!fit) return;
    const gp_Pnt p = fit.value().position;
    BRep_Builder builder;
    TopoDS_Compound shape;
    builder.MakeCompound(shape);
    builder.Add(shape, BRepBuilderAPI_MakeEdge(gp_Circ(gp_Ax2(p, gp::DZ()), 120.0)).Edge());
    if (fit.value().front) builder.Add(shape, BRepBuilderAPI_MakeEdge(p, p.Translated(gp_Vec(*fit.value().front) * 300.0)).Edge());
    host_.viewport().setPreview(shape, false, true);
    host_.setStatus(QObject::tr("%1：%2").arg(name(), words(fit.value().said)));
    return;
  }
  if (byClick()) {
    (void)snapAt(e, std::nullopt, std::nullopt);
    return;
  }
  PlanPolylineTool::mouseMove(e);
  if (pressedAt_ && points_.size() == 1 && doc::exteriorKindIsArea(item_) && item_ != "apron" && last_.valid() && (e.pos - *pressedAt_).manhattanLength() > 12) {
    dragged_ = {points_.front(), gp_Pnt(last_.point.X(), last_.point.Y(), points_.front().Z())};
    const auto r = rectangle(dragged_->first, dragged_->second);
    const double wide = r[0].Distance(r[1]), deep = r[0].Distance(r[3]);
    host_.viewport().setPreview(previewShape(r), true);
    host_.setMeasurement(QObject::tr("幅,奥行き"), QStringLiteral("%1,%2").arg(wide, 0, 'f', 0).arg(deep, 0, 'f', 0));
    host_.setStatus(QObject::tr("離すと %1 を入れます：%2 × %3").arg(name()).arg(wide, 0, 'f', 0).arg(deep, 0, 'f', 0));
  } else {
    dragged_.reset();
  }
}

void ExteriorTool::mouseRelease(const ToolEvent&) {
  const auto drag = dragged_;
  pressedAt_.reset(), dragged_.reset();
  if (!drag || points_.size() != 1) return;
  const auto r = rectangle(drag->first, drag->second);
  const bool wide = r[0].Distance(r[1]) >= 50.0 && r[0].Distance(r[3]) >= 50.0;
  PlanPolylineTool::cancel();
  if (!wide) return host_.reportError(QObject::tr("角から角へ、幅のある四角にドラッグします"));
  const auto made = commit(r, true);
  if (!made) return host_.reportError(words(made.error()));
  rectangle_ = true;
  host_.setStatus(said_ + QObject::tr("。幅,奥行き（例 2500,5500）も数字で直せます"));
}

Result<std::size_t> ExteriorTool::commit(const std::vector<gp_Pnt>& points, bool closed) {
  using R = Result<std::size_t>;
  rectangle_ = false;
  std::vector<gp_Pnt> line = points;
  if (closed && !doc::exteriorKindIsArea(item_)) {
    if (item_ == "gate") return R::failure("門扉は両端の 2 点で入れます");
    line.push_back(points.front());
  }
  if (closed && item_ == "apron") line.push_back(points.front());  // all round: along its walls
  row_ = json{{"kind", item_}, {"points", pointsOf(line)}};
  if (item_ == "apron") {
    waiting_ = true;
    host_.setMeasurement(QObject::tr("犬走りの幅"), QString());
    said_ = QObject::tr("犬走りの幅を mm で入れて Enter（線の右側へ広がります）");
    return std::size_t{1};
  }
  if (item_ == "gate" && (*row_)["points"].size() != 2) return R::failure("門扉は両端の 2 点で入れます");
  if (doc::exteriorKindIsArea(item_) && (*row_)["points"].size() < 3) return R::failure(doc::exteriorKindName(item_) + "は、角を 3 点以上クリックします（四角はドラッグ）");
  if (!put(false)) return R::failure(said_.toStdString());
  said_ = QObject::tr("%1を入れました（Ctrl+Z で戻せます）。数字と Enter で%2。仕上げなどは 外構 ▸ 一覧・くわしく")
              .arg(name(), stands(item_) ? QObject::tr("高さ") : item_ == "planting" ? QObject::tr("広さ") : QObject::tr("表層の厚さ"));
  return std::size_t{1};
}

bool ExteriorTool::put(bool again) {
  doc::Modeler& m = host_.modeler();
  const auto make = [&]() -> Status {
    json works = json::parse(m.document().settings().exteriorWorks, nullptr, false);
    if (!works.is_object()) works = json::object();
    works[item_ == "height" ? "heights" : "works"].push_back(*row_);
    if (works.contains("none")) {  // 「なし」 was said of it before
      json none = json::array();
      for (const json& k : works["none"])
        if (k != json(item_)) none.push_back(k);
      if (none.empty()) works.erase("none");
      else works["none"] = none;
    }
    const auto done = m.setExteriorWorks(works.dump());
    return done ? Status::success() : Status::failure(done.message());
  };
  const Status ok = again ? recent_.replace(m, make) : make();
  if (!ok) {
    said_ = words(ok.message());
    if (byClick() || again) host_.reportError(said_);
    return false;
  }
  if (!again) recent_.mark(m);
  waiting_ = false;
  host_.viewport().clearPreview();
  showMarks();
  return true;
}

void ExteriorTool::placeDevice(std::optional<double> height, bool again) {
  doc::Modeler& m = host_.modeler();
  const auto fit = doc::fitSiteDevice(doc::standFaces(m.document()), groundZ(), item_, *deviceAt_, height);
  if (!fit) return host_.reportError(words(fit.error()));
  doc::ObjectId id;
  const auto make = [&]() -> Status {
    doc::SiteDeviceInput in;
    in.kind = item_;
    in.position = fit.value().position;
    in.front = fit.value().front;
    in.guide = !height && fit.value().height > 1.0;
    const auto made = doc::placeSiteDevice(m, in);
    if (!made) return Status::failure(made.error());
    id = made.value();
    return Status::success();
  };
  const Status ok = again ? recent_.replace(m, make) : make();
  host_.viewport().clearPreview();
  if (!ok) return host_.reportError(words(ok.message()));
  if (!again) recent_.mark(m);
  host_.setSelection({id});
  const bool high = doc::siteDeviceKind(item_)->height > 0;
  host_.setStatus(QObject::tr("%1 を置きました：%2。%3品番はプロパティで。Ctrl+Z で戻せます")
                      .arg(name(), words(fit.value().said), high ? QObject::tr("数字と Enter で高さ%1、").arg(height ? QString() : QObject::tr("（今は目安）")) : QString()));
}

void ExteriorTool::applyMeasurement(const QString& text) {
  const bool recent = recent_.fresh(host_.modeler());
  if (text.trimmed().isEmpty() || !points_.empty() || (!waiting_ && !(recent && (row_ || deviceAt_)))) {
    if (text.trimmed().isEmpty() && points_.empty()) return;
    if (byClick()) return host_.reportError(QObject::tr("先に置いてから、続けて数字を入れます"));
    PlanPolylineTool::applyMeasurement(text);
    return;
  }
  if (rectangle_ && row_ && (text.contains(QLatin1Char(',')) || text.contains(QStringLiteral("，")))) {
    const QStringList parts = QString(text).replace(QStringLiteral("，"), QStringLiteral(",")).split(QLatin1Char(','));
    const auto wide = lengthFromText(parts.value(0)), deep = lengthFromText(parts.value(1));
    if (parts.size() != 2 || !wide || !deep || *wide < 50 || *deep < 50) return host_.reportError(QObject::tr("大きさは 幅,奥行き の形で入れます（例 2500,5500）"));
    // From the corner the drag began at, the way it went.
    const json was = *row_;
    json& p = (*row_)["points"];
    const auto along = [&](const json& to, double length) {
      const double dx = to[0].get<double>() - was["points"][0][0].get<double>(), dy = to[1].get<double>() - was["points"][0][1].get<double>(), l = std::hypot(dx, dy);
      return std::pair{dx / l * length, dy / l * length};
    };
    const auto [ax, ay] = along(was["points"][1], *wide);
    const auto [bx, by] = along(was["points"][3], *deep);
    const double x = p[0][0].get<double>(), y = p[0][1].get<double>();
    p = json::array({{x, y}, {x + ax, y + ay}, {x + ax + bx, y + ay + by}, {x + bx, y + by}});
    if (!put(true)) *row_ = was;
    else host_.setStatus(QObject::tr("%1の大きさを %2 × %3 にしました").arg(name()).arg(*wide, 0, 'f', 0).arg(*deep, 0, 'f', 0));
    return;
  }
  const auto value = lengthFromText(text);
  if (!value) return host_.reportError(QObject::tr("数字（mm）で入れます: %1").arg(text));
  if (deviceAt_ && doc::isSiteDeviceKind(item_)) {
    if (doc::siteDeviceKind(item_)->height <= 0) return host_.reportError(QObject::tr("%1 は地面に置く物です").arg(name()));
    placeDevice(*value, true);
    return;
  }
  const json was = *row_;
  const bool again = !waiting_;
  const char* key = item_ == "height" ? "height_mm" : item_ == "apron" ? "width_mm" : stands(item_) ? "height_mm" : "thickness_mm";
  if (item_ == "planting") return host_.reportError(QObject::tr("植栽帯の大きさは 幅,奥行き の形で入れます（例 1000,3000）"));
  if (item_ == "apron" && again) return host_.reportError(QObject::tr("犬走りの幅を変える時は、Ctrl+Z で戻して引き直します"));
  (*row_)[key] = *value;
  if (!put(again)) {
    *row_ = was;
    if (!again && !byClick()) host_.reportError(said_);
    return;
  }
  host_.setStatus(item_ == "height"  ? QObject::tr("地面の高さ %1 を入れました（Ctrl+Z で戻せます）。続けて次の点をクリック。点と点の勾配は表に出ます").arg(*value, 0, 'f', 0)
                  : item_ == "apron" ? QObject::tr("犬走りを幅 %1 で入れました（Ctrl+Z で戻せます）").arg(*value, 0, 'f', 0)
                  : stands(item_)    ? QObject::tr("%1の高さを %2 にしました").arg(name()).arg(*value, 0, 'f', 0)
                                     : QObject::tr("%1の表層の厚さを %2 にしました").arg(name()).arg(*value, 0, 'f', 0));
}

TopoDS_Shape ExteriorTool::previewShape(const std::vector<gp_Pnt>& points) const {
  BRepBuilderAPI_MakePolygon polygon;
  for (const gp_Pnt& p : points) polygon.Add(p);
  if (points.size() >= 3 && doc::exteriorKindIsArea(item_) && item_ != "apron") polygon.Close();
  return polygon.IsDone() ? TopoDS_Shape(polygon.Wire()) : TopoDS_Shape();
}

// What is there, on the ground: the works are the document's input, not objects of the model.
void ExteriorTool::showMarks() {
  const double z = groundZ() + 10.0;
  const doc::ExteriorWorks works = doc::exteriorWorksOf(host_.modeler().document());
  BRep_Builder builder;
  TopoDS_Compound shapes, points;
  builder.MakeCompound(shapes), builder.MakeCompound(points);
  int n = 0, h = 0;
  for (const doc::ExteriorWork& w : works.works) {
    if (w.kind == "tree") {
      for (const auto& p : w.points)
        builder.Add(shapes, BRepBuilderAPI_MakeEdge(gp_Circ(gp_Ax2(gp_Pnt(p[0], p[1], z), gp::DZ()), w.spreadMm > 0 ? w.spreadMm / 2 : 400.0)).Edge()), ++n;
      continue;
    }
    BRepBuilderAPI_MakePolygon polygon;
    for (const auto& p : w.points) polygon.Add(gp_Pnt(p[0], p[1], z));
    if (doc::exteriorKindIsArea(w.kind) && w.points.size() > 2) polygon.Close();
    if (polygon.IsDone()) builder.Add(shapes, polygon.Wire()), ++n;
  }
  const auto cross = [&](double x, double y) {
    builder.Add(points, BRepBuilderAPI_MakeEdge(gp_Pnt(x - 150, y, z), gp_Pnt(x + 150, y, z)).Edge());
    builder.Add(points, BRepBuilderAPI_MakeEdge(gp_Pnt(x, y - 150, z), gp_Pnt(x, y + 150, z)).Edge());
    ++h;
  };
  for (const doc::ExteriorHeight& height : works.heights) cross(height.at[0], height.at[1]);
  if (waiting_ && item_ == "height") cross((*row_)["at"][0].get<double>(), (*row_)["at"][1].get<double>());
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> marks;
  if (n) marks.push_back({shapes, Quantity_Color(0.10, 0.45, 0.20, Quantity_TOC_sRGB)});
  if (h) marks.push_back({points, Quantity_Color(0.75, 0.30, 0.05, Quantity_TOC_sRGB)});
  host_.viewport().setMarks(kMarks, marks);
}

}  // namespace sbr::app
