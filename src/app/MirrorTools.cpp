// Lane mirror (G-E, docs/lanes/mirror.md): the 鏡像 and 配列 tools (MirrorTools.h).
#include "MirrorTools.h"

#include <cmath>

#include <QKeyEvent>
#include <QSettings>

#include <BRepAdaptor_Surface.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRep_Builder.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <gp_Ax2.hxx>

#include "Cursors.h"
#include "Messages.h"
#include "Viewport.h"

namespace sbr::app {
namespace {

// The reasons of the new commands, in Japanese (the rest through userMessage).
QString mirrorMessage(const std::string& error) {
  static const std::vector<std::pair<const char*, const char*>> table = {
      {"across an upright plane only", "壁・床・階段・器具は、縦の面（平面図の線）でだけ鏡に映せます"},
      {"pinned to the grid", "通り芯に留めた壁です。先に「通り芯から外す」をしてください"},
      {"is no longer the wall its tool made", "形を直接変えた壁なので、壁のまま鏡に映せません"},
      {"has a section with a left and a right", "左右のある断面（山形鋼・溝形鋼など）は、鏡に映すと別の断面になるので映しません"},
      {"was edited after it was made", "作った後に形を変えた部材なので、寸法が読めなくなります。映しません"},
      {"was reshaped by hand", "形を直接変えた階段なので、階段の寸法が読めなくなります。映しません"},
      {"its sizes are kept by its own tool", "屋根・バルコニーなどは寸法で形を作っているので、鏡に映すと寸法が壊れます。映しません"},
      {"is a grid line", "通り芯は、通り芯の設定で反転してください"},
      {"is an image", "画像は鏡に映しません"},
      {"must not be upright", "鏡の線は、平面で長さのある線にしてください（真上に引いた線では面が決まりません）"},
      {"The mirror face must be flat", "鏡の面は平らな面にしてください"},
      {"is locked", "ロックしてある物があります"},
  };
  for (const auto& [core, user] : table)
    if (error.find(core) != std::string::npos) return QObject::tr(user);
  return userMessage(QString::fromStdString(error));
}

constexpr int kMaxPreviewObjects = 300;

// The selection's shapes (world) mirrored, for the preview; null when there are too many.
TopoDS_Shape mirroredPreview(const doc::Document& document, const std::vector<doc::ObjectId>& ids, const gp_Trsf& across) {
  BRep_Builder builder;
  TopoDS_Compound all;
  builder.MakeCompound(all);
  int n = 0;
  for (const doc::ObjectId& root : ids) {
    for (const doc::ObjectId& id : document.subtree(root)) {
      const doc::Object* o = document.find(id);
      if (!o || o->isContainer() || o->shape.IsNull()) continue;
      if (++n > kMaxPreviewObjects) return {};
      try {
        builder.Add(all, BRepBuilderAPI_Transform(document.worldShape(*o), across, Standard_True).Shape());
      } catch (...) {
      }
    }
  }
  return all;
}

}  // namespace

// --- 鏡像 ------------------------------------------------------------------------------------

bool MirrorTool::flipHands() { return QSettings().value("tools/mirrorFlipHands", true).toBool(); }
void MirrorTool::setFlipHands(bool on) { QSettings().setValue("tools/mirrorFlipHands", on); }

QString MirrorTool::name() const { return QObject::tr("鏡像"); }
QCursor MirrorTool::cursor() const { return toolCursor(CursorKind::Mirror); }

void MirrorTool::activate() {
  resetTracking();
  first_.reset();
  copy_ = false;
  targets_ = host_.selection();
  host_.viewport().setPickMode(PickMode::Objects);
  host_.setMeasurement(QString(), QString());
  showStatus();
}

void MirrorTool::cancel() {
  first_.reset();
  host_.viewport().clearPreview();
}

bool MirrorTool::stepBack() {
  if (!first_) return false;
  first_.reset();
  host_.viewport().clearPreview();
  showStatus();
  return true;
}

void MirrorTool::showStatus() {
  if (targets_.empty()) {
    host_.setStatus(QObject::tr("先に鏡に映す物を選んでから、この道具を使ってください"));
    return;
  }
  const QString mode = copy_ ? QObject::tr("コピーして映す") : QObject::tr("映す（元は残らない）");
  const QString hands = flipHands() ? QObject::tr("建具の左右も反転") : QObject::tr("建具の左右はそのまま");
  host_.setStatus(first_ ? QObject::tr("鏡の線の 2 点目をクリック（%1 個・%2・%3）。Ctrl でコピーと切り替え")
                               .arg(targets_.size()).arg(mode, hands)
                         : QObject::tr("鏡の線の 1 点目をクリック（%1 個・%2・%3）。Alt+クリックで平らな面を鏡に。Ctrl でコピーと切り替え")
                               .arg(targets_.size()).arg(mode, hands));
}

bool MirrorTool::keyPress(QKeyEvent* event) {
  if (event->key() == Qt::Key_Control && !event->isAutoRepeat()) {
    copy_ = !copy_;
    showStatus();
    return true;
  }
  return DrawingTool::keyPress(event);
}

void MirrorTool::mouseMove(const ToolEvent& e) {
  if (targets_.empty()) return;
  const snap::SnapResult r = snapAt(e, first_, std::nullopt);
  if (!first_ || !r.valid()) return;
  const auto plane = doc::Modeler::mirrorPlaneOfLine(*first_, r.point);
  Viewport& vp = host_.viewport();
  if (!plane) {
    vp.clearPreview();
    return;
  }
  gp_Trsf across;
  across.SetMirror(gp_Ax2(plane->first, plane->second));
  BRep_Builder builder;
  TopoDS_Compound shown;
  builder.MakeCompound(shown);
  // The mirror line, drawn long through both points.
  const gp_Vec along(*first_, gp_Pnt(r.point.X(), r.point.Y(), first_->Z()));
  if (along.Magnitude() > 1e-6) {
    const gp_Vec reach = along.Normalized() * std::max(along.Magnitude() * 2.0, 3000.0);
    builder.Add(shown, BRepBuilderAPI_MakeEdge(first_->Translated(-reach), first_->Translated(reach)).Edge());
  }
  const TopoDS_Shape image = mirroredPreview(host_.modeler().document(), targets_, across);
  if (!image.IsNull()) builder.Add(shown, image);
  vp.setPreview(shown);
  showStatus();
}

void MirrorTool::mousePress(const ToolEvent& e) {
  if (targets_.empty()) {
    targets_ = host_.selection();
    if (targets_.empty()) {
      host_.reportError(QObject::tr("先に鏡に映す物を選んでください"));
      return;
    }
  }
  if (e.modifiers & Qt::AltModifier) {
    // A flat face under the cursor: the mirror is that face.
    Viewport& vp = host_.viewport();
    vp.setPickMode(PickMode::Elements);
    const auto element = vp.pickElement(e.pos);
    vp.setPickMode(PickMode::Objects);
    const TopoDS_Shape shape = element && element->type == TopAbs_FACE ? vp.elementShape(*element) : TopoDS_Shape();
    if (shape.IsNull() || shape.ShapeType() != TopAbs_FACE) {
      host_.reportError(QObject::tr("Alt+クリックは、鏡にする平らな面の上で"));
      return;
    }
    const BRepAdaptor_Surface surface(TopoDS::Face(shape));
    if (surface.GetType() != GeomAbs_Plane) {
      host_.reportError(mirrorMessage("The mirror face must be flat"));
      return;
    }
    gp_Dir n = surface.Plane().Axis().Direction();
    run(surface.Plane().Location(), n);
    return;
  }
  const snap::SnapResult r = snapAt(e, first_, std::nullopt);
  if (!r.valid()) return;
  if (!first_) {
    first_ = r.point;
    showStatus();
    return;
  }
  const auto plane = doc::Modeler::mirrorPlaneOfLine(*first_, r.point);
  if (!plane) {
    host_.reportError(mirrorMessage(plane.error()));
    return;
  }
  run(plane->first, plane->second);
}

void MirrorTool::run(const gp_Pnt& point, const gp_Dir& normal) {
  doc::Modeler& m = host_.modeler();
  host_.viewport().clearPreview();
  recent_.begin(m);
  const auto done = m.mirror(targets_, point, normal, copy_, flipHands());
  first_.reset();
  if (!done) {
    host_.reportError(QObject::tr("鏡に映せませんでした: %1").arg(mirrorMessage(done.error())));
    showStatus();
    return;
  }
  recent_.mark(m);
  targets_ = done->ids;
  host_.setSelection(targets_);
  QString said = copy_ ? QObject::tr("鏡に映したコピーを作りました（%1 個）").arg(done->ids.size())
                       : QObject::tr("鏡に映しました（%1 個）").arg(done->ids.size());
  if (done->handsFlipped > 0) said += QObject::tr("。建具 %1 か所の左右（吊元・引き）を反転").arg(done->handsFlipped);
  if (done->fixturesFlipped > 0) said += QObject::tr("。器具 %1 個の左右を反転").arg(done->fixturesFlipped);
  host_.setStatus(said);
}

// --- 配列 ------------------------------------------------------------------------------------

QString ArrayTool::name() const { return QObject::tr("配列"); }
QCursor ArrayTool::cursor() const { return toolCursor(CursorKind::Array); }

void ArrayTool::activate() {
  resetTracking();
  base_.reset();
  x_.reset();
  y_.reset();
  nx_ = ny_ = 1;
  divideX_ = divideY_ = false;
  targets_ = host_.selection();
  host_.viewport().setPickMode(PickMode::Objects);
  host_.setMeasurement(QObject::tr("数（5・/5）"), QString());
  host_.setStatus(targets_.empty() ? QObject::tr("先に並べる物を選んでから、この道具を使ってください")
                                   : QObject::tr("基点をクリック（%1 個を並べる）").arg(targets_.size()));
}

void ArrayTool::cancel() {
  base_.reset();
  x_.reset();
  y_.reset();
  host_.viewport().clearPreview();
}

bool ArrayTool::stepBack() {
  if (!base_ || x_) return false;
  base_.reset();
  host_.viewport().clearPreview();
  return true;
}

void ArrayTool::mouseMove(const ToolEvent& e) {
  if (targets_.empty()) return;
  const snap::SnapResult r = snapAt(e, base_, std::nullopt);
  if (!base_ || !r.valid()) return;
  gp_Trsf delta;
  delta.SetTranslation(gp_Vec(*base_, r.point));
  if (!x_) {
    host_.viewport().setGhost(targets_, delta);
    host_.setStatus(QObject::tr("2 点目をクリック：そこに 1 つ。続けて「5」で 5 個、「/5」で 5 等分（分布）"));
  } else if (!y_) {
    host_.viewport().setGhost(targets_, delta);
    host_.setStatus(QObject::tr("3 点目をクリックで 2 方向目（2 次元配列）。数を打てば 1 方向目の数が変わります"));
  }
}

void ArrayTool::mousePress(const ToolEvent& e) {
  if (targets_.empty()) {
    targets_ = host_.selection();
    if (targets_.empty()) {
      host_.reportError(QObject::tr("先に並べる物を選んでください"));
      return;
    }
  }
  const snap::SnapResult r = snapAt(e, base_, std::nullopt);
  if (!r.valid()) return;
  if (!base_) {
    base_ = r.point;
    return;
  }
  const gp_Vec v(*base_, r.point);
  if (v.Magnitude() < 1e-3) return;
  host_.viewport().clearPreview();
  if (!x_) {
    x_ = v;
    nx_ = 1;
    divideX_ = false;
    make(false);
    return;
  }
  if (!y_) {
    if (x_->Crossed(v).Magnitude() < 1e-6 * x_->Magnitude() * v.Magnitude()) {
      host_.reportError(QObject::tr("2 方向目は 1 方向目と違う向きにしてください"));
      return;
    }
    y_ = v;
    ny_ = 1;
    divideY_ = false;
    make(recent_.fresh(host_.modeler()));
    return;
  }
  // A fourth click starts again from there.
  base_ = r.point;
  x_.reset();
  y_.reset();
  recent_.clear();
}

void ArrayTool::applyMeasurement(const QString& text) {
  if (!x_) {
    host_.reportError(QObject::tr("先に基点と 2 点目をクリックしてください"));
    return;
  }
  QString typed = text.trimmed();
  bool plain = false;
  const int n = typed.toInt(&plain);
  std::optional<ArrayRequest> request = plain ? std::optional<ArrayRequest>(ArrayRequest{false, n}) : parseArrayRequest(typed);
  if (!request || request->count < 1 || request->count > 1000) {
    host_.reportError(QObject::tr("「5」（その間隔で 5 個）か「/5」（5 等分）を入れてください（1〜1000）"));
    return;
  }
  if (y_) {
    ny_ = request->count;
    divideY_ = request->divide;
  } else {
    nx_ = request->count;
    divideX_ = request->divide;
  }
  make(recent_.fresh(host_.modeler()));
}

void ArrayTool::make(bool revise) {
  doc::Modeler& m = host_.modeler();
  const gp_Vec xs = divideX_ ? *x_ / nx_ : *x_;
  const gp_Vec ys = y_ ? (divideY_ ? *y_ / ny_ : *y_) : gp_Vec(0, 0, 0);
  const int ny = y_ ? ny_ + 1 : 1;
  std::vector<doc::ObjectId> made;
  const auto run = [&]() -> Status {
    auto r = m.arrayGrid(targets_, xs, nx_ + 1, ys, ny);
    if (!r) return Status::failure(r.error());
    made = *r;
    return Status::success();
  };
  Status s = Status::success();
  if (revise) {
    s = recent_.replace(m, run);
  } else {
    recent_.begin(m);
    s = run();
    if (s) recent_.mark(m);
  }
  if (!s) {
    host_.reportError(QObject::tr("並べられませんでした: %1").arg(userMessage(QString::fromStdString(s.message()))));
    return;
  }
  const int total = (nx_ + 1) * ny;
  host_.setStatus(y_ ? QObject::tr("%1 × %2 に並べました（%3 個）。「3」「/3」で 2 方向目の数を変えます")
                           .arg(nx_ + 1).arg(ny).arg(total)
                     : QObject::tr("%1 個並べました（%2）。「5」「/5」で数を変える・3 点目で 2 方向目")
                           .arg(total)
                           .arg(divideX_ ? QObject::tr("等分") : QObject::tr("同じ間隔")));
}

}  // namespace sbr::app
