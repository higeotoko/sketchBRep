#include "OpeningFollowUi.h"

#include <chrono>

#include <BRepPrimAPI_MakeBox.hxx>
#include <BRep_Builder.hxx>
#include <QMenu>
#include <QPushButton>
#include <QStatusBar>
#include <QTimer>
#include <gp.hxx>

#include "ElidedLabel.h"
#include "LeftJobs.h"
#include "MainWindow.h"
#include "MeaningColors.h"
#include "StatusGuide.h"
#include "Viewport.h"
#include "sbr/doc/EditEffects.h"

namespace sbr::app {
namespace {
// The part as a box round its centre line.
TopoDS_Shape boxOf(const doc::FollowChange& c, const gp_Dir& along) {
  const gp_Vec line(c.from, c.to);
  if (line.Magnitude() < 1.0 || c.width < 1.0 || c.depth < 1.0) return {};
  const gp_Dir axis(line);
  const bool upright = std::abs(axis.Z()) > 0.9;
  const gp_Dir x = upright ? along : gp::DZ();
  const gp_Dir across = axis.Crossed(x);
  const gp_Pnt corner = c.from.Translated(gp_Vec(x) * (-c.width / 2) + gp_Vec(across) * (-c.depth / 2));
  return BRepPrimAPI_MakeBox(gp_Ax2(corner, axis, x), c.width, c.depth, line.Magnitude()).Shape();
}
bool column(const std::string& kind) { return kind == "column" || kind == "through_column"; }
}  // namespace

QString OpeningGhost::show(Viewport& viewport, doc::Modeler& modeler, const doc::ObjectId& host, std::size_t index, bool added,
                          const std::function<void(doc::Modeler::OpeningInfo&)>& change) {
  if (!modeler.frameFollows()) return {};
  try {
    if (!frame_ || host_ != host || revision_ != modeler.history().revision()) {
      host_ = host, revision_ = modeler.history().revision();
      const auto list = modeler.openings(host);
      before_ = list ? *list : std::vector<doc::Modeler::OpeningInfo>{};
      frame_.emplace(modeler.document(), host);
    }
    if (!frame_->any()) return {};
    auto after = before_;
    gp_Dir along = gp::DX();
    for (std::size_t i = 0; i < before_.size(); ++i) {
      if (before_[i].index != index) continue;
      along = gp::DZ().Crossed(before_[i].normal);
      doc::Modeler::OpeningInfo one = before_[i];
      change(one);
      if (added) one.id = "(new)", one.index = before_.size() + 1, after.push_back(one);
      else after[i] = one;
    }
    const doc::FollowPlan plan = frame_->plan(before_, after);
    std::vector<std::pair<TopoDS_Shape, Quantity_Color>> marks;
    TopoDS_Compound going;
    BRep_Builder builder;
    builder.MakeCompound(going);
    int columns = 0, others = 0;
    for (const auto& c : plan.changes) {
      if (c.what == doc::FollowChange::What::Removed || c.kind == "column_connection") continue;
      const TopoDS_Shape box = boxOf(c, along);
      if (box.IsNull()) continue;
      builder.Add(going, box);
      ++(column(c.kind) ? columns : others);
    }
    if (columns + others > 0) marks.emplace_back(going, meaningShape(Meaning::Guide));
    QStringList blocked;
    for (const auto& s : plan.stays) {
      if (!s.inTheWay) continue;
      if (const doc::Object* o = modeler.document().find(s.id)) marks.emplace_back(modeler.document().worldShape(*o), meaningShape(Meaning::Bad));
      if (blocked.size() < 2) blocked << QObject::tr("%1（%2）").arg(QString::fromStdString(s.label), QString::fromStdString(s.reasons.empty() ? std::string() : s.reasons.front()));
    }
    viewport.setMarks("follow", marks);
    QString words;
    if (columns + others > 0) words = QObject::tr("。青い所が付いて動く木：柱 %1・ほか %2").arg(columns).arg(others);
    if (!blocked.isEmpty()) words += QObject::tr("。赤い%1は動かせず、窓・戸に当たります").arg(blocked.join(QStringLiteral("・")));
    if (!blocked.isEmpty() && !plan.proposals.empty()) words += QObject::tr("。案：") + QString::fromStdString(plan.proposals.front());
    return words;
  } catch (const std::exception&) {
  } catch (const Standard_Failure&) {
  }
  viewport.setMarks("follow", {});
  return {};
}

void OpeningGhost::clear(Viewport& viewport) {
  viewport.setMarks("follow", {});
  frame_.reset();
}

// --- after the edit ------------------------------------------------------------------------------------------------------

void MainWindow::setUpFrameFollowChip() {
  frameFollowChip_ = new QPushButton(this);
  frameFollowChip_->setObjectName(QStringLiteral("frameFollowChip"));
  frameFollowChip_->setFlat(true);
  frameFollowChip_->setCursor(Qt::PointingHandCursor);
  frameFollowChip_->setMenu(new QMenu(frameFollowChip_));
  frameFollowChip_->hide();
  statusBar()->addPermanentWidget(frameFollowChip_);
  frameFollowTimer_ = new QTimer(this);
  frameFollowTimer_->setInterval(60);
  connect(frameFollowTimer_, &QTimer::timeout, this, &MainWindow::frameChecksRead);
}

// The document changed: what of the frame went along with an opening, said at once; what that did to its checks a moment
// later (read on another thread, from copies). Taken back, or another edit made: the words of before go.
void MainWindow::frameFollowed() {
  auto told = modeler_.takeFrameFollowed();
  const long long revision = modeler_.history().revision();
  if (told.empty()) {
    if (revision != frameFollowRevision_) {
      frameFollowChip_->hide();
      frameFollowRevision_ = revision;
    }
    return;
  }
  frameFollowRevision_ = revision;
  frameFollowLast_ = std::move(told);
  frameFollowEffects_.reset();
  std::string words;
  bool changed = false;
  for (const auto& f : frameFollowLast_) {
    const std::string one = doc::followWords(*f.plan);
    if (!one.empty()) words += (words.empty() ? "" : "。") + one;
    changed |= !f.plan->changes.empty() || std::any_of(f.plan->stays.begin(), f.plan->stays.end(), [](const doc::FollowStay& s) { return s.inTheWay; });
  }
  frameFollowSaid_ = QString::fromStdString(words) + tr("（Ctrl+Z 1 回で、窓・戸ごと戻ります）");
  setStatus(frameFollowSaid_);
  fillFrameFollowChip();
  if (!changed) return;
  stopFrameChecks();
  frameFollowStop_ = std::make_shared<std::atomic<bool>>(false);
  frameFollowCopy_ = std::make_shared<const doc::Document>(modeler_.document());
  frameFollowJob_ = std::async(std::launch::async, [before = frameFollowLast_.front().before, after = frameFollowCopy_, stop = frameFollowStop_] {
    return doc::compareFrameChecks(*before, *after, stop.get());
  });
  frameFollowTimer_->start();
}

void MainWindow::stopFrameChecks() {
  if (frameFollowStop_) *frameFollowStop_ = true;
  leaveJob(std::move(frameFollowJob_));
}

void MainWindow::frameChecksRead() {
  if (!frameFollowJob_.valid()) {
    frameFollowTimer_->stop();
    return;
  }
  if (frameFollowJob_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
  frameFollowTimer_->stop();
  std::string words;
  try {
    frameFollowEffects_ = frameFollowJob_.get();
    words = doc::frameCheckWords(*frameFollowEffects_, 2);
  } catch (const doc::KeptStopped&) {
    return;
  } catch (const std::exception&) {
    words = "壁量・筋かい・柱の上下の金物・梁の点検は読めませんでした（未評価）";
  } catch (const Standard_Failure&) {
    words = "壁量・筋かい・柱の上下の金物・梁の点検は読めませんでした（未評価）";
  }
  if (frameFollowRevision_ != modeler_.history().revision()) return;  // edited or taken back meanwhile
  doc::carryFrameChecks(*frameFollowCopy_, modeler_.document());
  // Beside what was said, unless something else has been since.
  if (status_->text() == frameFollowSaid_) {
    frameFollowSaid_ = QString::fromStdString(words) + QStringLiteral("。") + frameFollowSaid_;
    setStatus(frameFollowSaid_);
  }
  fillFrameFollowChip();
}

void MainWindow::fillFrameFollowChip() {
  QMenu* menu = frameFollowChip_->menu();
  menu->clear();
  const auto say = [&](const QString& text) {
    QString line = text;
    line.replace(QLatin1Char('&'), QStringLiteral("&&"));
    menu->addAction(line)->setEnabled(false);
  };
  int stays = 0, inTheWay = 0, went = 0;
  for (const auto& f : frameFollowLast_) {
    for (const auto& c : f.plan->changes) went += c.kind != "column_connection";
    for (const auto& line : QString::fromStdString(doc::followWords(*f.plan)).split(QStringLiteral("。"), Qt::SkipEmptyParts)) say(line);
    std::vector<doc::ObjectId> held;
    for (const auto& s : f.plan->stays) {
      ++stays;
      inTheWay += s.inTheWay;
      if (!s.id.empty()) held.push_back(s.id);
    }
    if (!held.empty())
      connect(menu->addAction(tr("動かしていない材を選ぶ")), &QAction::triggered, this, [this, held] {
        std::vector<doc::ObjectId> there;
        for (const auto& id : held) if (modeler_.document().find(id)) there.push_back(id);
        setSelection(there);
        viewport_->fitObjects(there);
      });
    if (f.plan->moveBy) {
      const double by = *f.plan->moveBy;
      QAction* act = menu->addAction(by > 0 ? tr("案のとおり、右へ %1 mm 寄せる").arg(by) : tr("案のとおり、左へ %1 mm 寄せる").arg(-by));
      act->setObjectName(QStringLiteral("frameFollowMove"));
      connect(act, &QAction::triggered, this, [this, host = f.host, id = f.plan->opening, by] {
        const auto list = modeler_.openings(host);
        if (!list) return;
        for (const auto& o : *list)
          if (o.id == id)
            if (const Status s = modeler_.moveOpening(host, o.index, gp_Vec(gp::DZ().Crossed(o.normal)) * by); !s) reportError(QString::fromStdString(s.message()));
      });
    }
  }
  std::size_t worse = 0;
  if (frameFollowEffects_) {
    menu->addSeparator();
    worse = frameFollowEffects_->more();
    for (const auto& line : QString::fromStdString(doc::frameCheckWords(*frameFollowEffects_, 6)).split(QStringLiteral("。"), Qt::SkipEmptyParts)) say(line);
    if (permitWorkflow_) connect(menu->addAction(tr("壁量・筋かい・金物の点検（工程 7）を開く")), &QAction::triggered, this, [this] { showPermitStage(7); });
  }
  const bool attention = inTheWay > 0 || worse > 0;
  frameFollowChip_->setText(inTheWay > 0 ? tr("⚠ 窓・戸に当たる材 %1").arg(inTheWay)
                            : worse > 0  ? tr("⚠ 点検で見る所 +%1").arg(worse)
                            : stays > 0  ? tr("窓・戸に付いて来た材 %1・残した材 %2").arg(went).arg(stays)
                                         : tr("窓・戸に付いて来た材 %1").arg(went));
  frameFollowChip_->setStyleSheet(QStringLiteral("QPushButton { color: %1; %2padding: 0 6px; }")
                                      .arg(meaningText(attention ? Meaning::Attention : Meaning::Guide).name(), attention ? QStringLiteral("font-weight: bold; ") : QString()));
  frameFollowChip_->setToolTip(tr("窓・戸と一緒に動いた柱・まぐさなどと、動かせない訳・案・点検の変化。押すと一覧が出ます"));
  frameFollowChip_->show();
}

}  // namespace sbr::app
