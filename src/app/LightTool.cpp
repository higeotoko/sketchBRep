#include "LightTool.h"

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Compound.hxx>
#include <TopoDS_Edge.hxx>
#include <cmath>
#include <gp_Ax2.hxx>
#include <gp_Circ.hxx>
#include <gp_Vec.hxx>

#include "Cursors.h"
#include "NumberFields.h"
#include "Viewport.h"

namespace sbr::app {
namespace {
constexpr double kRowEvery = 1820.0;  // a drag's first count: one about every ken; a number typed changes it

QString labelOf(const std::string& kind) {
  const doc::LightDeviceKind* k = doc::lightDeviceKind(kind);
  return k ? QString::fromStdString(k->label) : QString();
}
bool onWall(const std::string& kind) {
  const doc::LightDeviceKind* k = doc::lightDeviceKind(kind);
  return k && k->place == "wall";
}
bool onSite(const std::string& kind) {  // lane exterior3
  const doc::LightDeviceKind* k = doc::lightDeviceKind(kind);
  return k && k->place == "site";
}

void addOutline(BRep_Builder& builder, TopoDS_Compound& shape, const std::string& kind, const gp_Pnt& at, const std::optional<gp_Dir>& front) {
  const auto loop = [&](const std::vector<gp_Pnt>& p) {
    for (std::size_t i = 0; i < p.size(); ++i) builder.Add(shape, BRepBuilderAPI_MakeEdge(p[i], p[(i + 1) % p.size()]).Edge());
  };
  if (!front) {
    builder.Add(shape, BRepBuilderAPI_MakeEdge(gp_Circ(gp_Ax2(at, gp::DZ()), kind == "downlight" ? 90.0 : 250.0)).Edge());
    return;
  }
  const gp_Vec f(*front), s(-front->Y(), front->X(), 0), up(0, 0, 1);
  const double half = kind == "ac_indoor" || kind == "ac_outdoor" ? 400.0 : kind == "wall_light" ? 90.0 : 60.0;
  const double deep = kind == "ac_indoor" ? 250.0 : kind == "ac_outdoor" ? 300.0 : 120.0;
  const double tall = kind == "ac_indoor" ? 300.0 : kind == "ac_outdoor" ? 700.0 : 120.0;
  const double from = kind == "ac_outdoor" ? -deep / 2 : 0.0;
  for (const double z : {kind == "ac_outdoor" ? 0.0 : -tall / 2, kind == "ac_outdoor" ? tall : tall / 2})
    loop({at.Translated(s * -half + f * from + up * z), at.Translated(s * half + f * from + up * z),
          at.Translated(s * half + f * (from + deep) + up * z), at.Translated(s * -half + f * (from + deep) + up * z)});
  // The way it faces.
  builder.Add(shape, BRepBuilderAPI_MakeEdge(at, at.Translated(f * (from + deep + 200.0))).Edge());
}
}  // namespace

TopoDS_Shape LightTool::outlineOf(const std::vector<doc::RoomDeviceRow>& rows) {
  BRep_Builder builder;
  TopoDS_Compound shape;
  builder.MakeCompound(shape);
  for (const doc::RoomDeviceRow& r : rows)
    if (r.on) addOutline(builder, shape, r.kind, r.position, r.front);
  return shape;
}

QString LightTool::name() const { return QObject::tr("照明・電気"); }
QCursor LightTool::cursor() const { return toolCursor(CursorKind::Text); }

void LightTool::activate() {
  pressed_.reset();
  lastFrom_.reset();
  host_.viewport().setPickMode(PickMode::None);
  host_.viewport().clearPreview();
  if (kind_.empty()) {
    host_.setStatus(QObject::tr("室に合わせて置く：室の中をクリック（まだ置きません）\n照明・スイッチ・コンセント・エアコンの案を出します"));
    return;
  }
  host_.setStatus(onSite(kind_)
                      ? QObject::tr("%1：敷地の置く所をクリック　ドラッグ：並べる\n門柱・塀の近くはその面に、ほかは地面に立ちます").arg(labelOf(kind_))
                  : onWall(kind_)
                      ? QObject::tr("%1：付けたい壁の近くをクリック　ドラッグ：並べる\n壁の面に付きます。壁に沿ってドラッグすると、並べて置けます").arg(labelOf(kind_))
                  : kind_ == "floor_outlet" ? QObject::tr("%1：室の中をクリック　ドラッグ：並べる\n床の面に付きます").arg(labelOf(kind_))  // lane fitout1
                  : kind_ == "ac_outdoor" ? QObject::tr("%1：外壁の外側をクリック（壁に背を向けて地面に置きます）").arg(labelOf(kind_))
                                          : QObject::tr("%1：室の中をクリック　ドラッグ：並べる\n天井に付きます").arg(labelOf(kind_)));
}

void LightTool::cancel() {
  pressed_.reset();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
  if (kind_.empty() && onLeft_) onLeft_();
}

void LightTool::deactivate() { cancel(); }

const doc::LightModel& LightTool::model() {
  const long long now = host_.modeler().history().revision();
  if (!model_ || revision_ != now) model_ = doc::lightModel(host_.modeler().document()), revision_ = now;
  return *model_;
}

std::optional<gp_Pnt> LightTool::floorPoint(const ToolEvent& e) {
  const doc::LightModel& m = model();
  const double floor = onSite(kind_) ? m.groundZ : m.storeys[static_cast<std::size_t>(std::max(0, m.storeyAt(host_.viewport().workOffset() + 50.0)))].second;
  const snap::Ray ray = host_.viewport().rayAt(e.pos);
  if (std::abs(ray.direction.Z()) < 1e-6) return std::nullopt;
  const double t = (floor - ray.origin.Z()) / ray.direction.Z();
  return gp_Pnt(ray.origin.X() + ray.direction.X() * t, ray.origin.Y() + ray.direction.Y() * t, floor);
}

int LightTool::rowCount(const gp_Pnt& to) const {
  return std::max(2, static_cast<int>(std::lround(pressed_->Distance(to) / kRowEvery)) + 1);
}

void LightTool::show(const std::vector<doc::LightFit>& fits) {
  BRep_Builder builder;
  TopoDS_Compound shape;
  builder.MakeCompound(shape);
  for (const doc::LightFit& f : fits) addOutline(builder, shape, kind_, f.position, f.front);
  host_.viewport().setPreview(shape, false, true);
}

void LightTool::mouseMove(const ToolEvent& e) {
  if (kind_.empty()) {
    if (const auto at = floorPoint(e))
      if (const doc::LightRoom* r = model().roomAt(*at))
        host_.setStatus(QObject::tr("%1（%2 ㎡）：クリックで案を出します").arg(QString::fromStdString(r->name)).arg(r->areaM2, 0, 'f', 1));
    return;
  }
  const auto at = floorPoint(e);
  if (!at) return;
  if (pressed_ && (e.pos - pressedAt_).manhattanLength() > 12) {
    const int n = rowCount(*at);
    if (const auto fits = doc::fitLightRow(model(), kind_, *pressed_, *at, n)) {
      show(fits.value());
      host_.setStatus(QObject::tr("離すと %1 を %2 個並べて置きます（置いた後に数字と Enter で個数を変えられます）").arg(labelOf(kind_)).arg(fits.value().size()));
      return;
    }
  }
  const auto fit = doc::fitLightDevice(model(), kind_, *at);
  if (!fit) {
    host_.viewport().clearPreview();
    host_.setStatus(QObject::tr("%1：%2").arg(labelOf(kind_), QString::fromStdString(fit.error())));
    return;
  }
  show({fit.value()});
  host_.setStatus(QObject::tr("%1：%2").arg(labelOf(kind_), QString::fromStdString(fit.value().said)));
}

void LightTool::mousePress(const ToolEvent& e) {
  pressed_ = floorPoint(e);
  pressedAt_ = e.pos;
}

void LightTool::mouseRelease(const ToolEvent& e) {
  if (!pressed_) return;
  const auto to = floorPoint(e);
  const gp_Pnt from = *pressed_;
  const bool dragged = to && (e.pos - pressedAt_).manhattanLength() > 12;
  const int n = dragged ? rowCount(*to) : 1;
  pressed_.reset();
  if (kind_.empty()) {
    const doc::LightRoom* room = model().roomAt(from);
    if (!room) {
      host_.reportError(QObject::tr("壁で囲まれた室の中をクリックします（室は「室」の道具で置きます）"));
      return;
    }
    const auto proposal = doc::proposeRoomDevices(host_.modeler().document(), room->id);
    if (!proposal) host_.reportError(QString::fromStdString(proposal.error()));
    else if (onProposal_) onProposal_(proposal.value());
    return;
  }
  std::vector<doc::LightFit> fits;
  if (dragged) {
    const auto row = doc::fitLightRow(model(), kind_, from, *to, n);
    if (!row) return host_.reportError(QString::fromStdString(row.error()));
    fits = row.value();
  } else {
    const auto fit = doc::fitLightDevice(model(), kind_, from);
    if (!fit) return host_.reportError(QString::fromStdString(fit.error()));
    fits = {fit.value()};
  }
  lastFrom_ = from;
  lastTo_ = dragged ? to : std::nullopt;
  place(fits, false, false);
}

void LightTool::place(const std::vector<doc::LightFit>& fits, bool own, bool again) {
  doc::Modeler& m = host_.modeler();
  std::vector<doc::ObjectId> ids;
  const auto put = [&]() -> Status {
    ids.clear();
    m.history().beginGroup("Place light device");
    for (const doc::LightFit& f : fits) {
      doc::LightDeviceInput in;
      in.kind = kind_;
      in.position = f.position;
      in.front = f.front;
      in.guide = !own && (onWall(kind_) || (onSite(kind_) && f.height > 1.0));
      const auto id = doc::placeLightDevice(m, in);
      if (!id) {
        m.history().abortGroup();
        return Status::failure(id.error());
      }
      ids.push_back(id.value());
    }
    m.history().endGroup();
    return Status::success();
  };
  host_.viewport().clearPreview();
  const Status ok = again ? recent_.replace(m, put) : put();
  if (!ok) {
    host_.reportError(QString::fromStdString(ok.message()));
    return;
  }
  if (!again) recent_.mark(m);
  host_.setSelection(ids);
  QString next;
  if (lastTo_) next = QObject::tr("数字と Enter で個数");
  else if (onWall(kind_) || onSite(kind_)) next = QObject::tr("数字と Enter で高さ%1").arg(own ? QString() : QObject::tr("（今は目安）"));
  host_.setStatus(QObject::tr("%1 を置きました：%2%3。%4プロパティで品番・口数など。Ctrl+Z で戻せます")
                      .arg(labelOf(kind_), QString::fromStdString(fits.front().said),
                           fits.size() > 1 ? QObject::tr("　ほか計 %1 個").arg(fits.size()) : QString(),
                           next.isEmpty() ? QString() : next + QObject::tr("、")));
}

void LightTool::applyMeasurement(const QString& text) {
  if (kind_.empty() || !lastFrom_ || !recent_.fresh(host_.modeler())) {
    host_.reportError(QObject::tr("先に置いてから、続けて数字を入れます"));
    return;
  }
  // The rooms as they were before the devices put last: the same (devices are not walls).
  if (lastTo_) {
    const auto n = numberFromText(text);
    if (!n || *n < 1 || *n > 100 || std::abs(*n - std::round(*n)) > 1e-9) return host_.reportError(QObject::tr("個数は 1〜100 の整数です"));
    const auto row = doc::fitLightRow(model(), kind_, *lastFrom_, *lastTo_, static_cast<int>(*n));
    if (!row) return host_.reportError(QString::fromStdString(row.error()));
    place(row.value(), false, true);
    return;
  }
  if (!onWall(kind_) && !onSite(kind_)) return host_.reportError(QObject::tr("%1 の高さは天井・床・地面で決まります").arg(labelOf(kind_)));
  const auto height = lengthFromText(text);
  if (!height) return host_.reportError(onSite(kind_) ? QObject::tr("高さは地面からの mm です（例：1800）") : QObject::tr("高さは床からの mm です（例：1100）"));
  const auto fit = doc::fitLightDevice(model(), kind_, *lastFrom_, *height);
  if (!fit) return host_.reportError(QString::fromStdString(fit.error()));
  place({fit.value()}, true, true);
}

}  // namespace sbr::app
