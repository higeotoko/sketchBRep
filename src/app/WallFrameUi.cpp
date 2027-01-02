// Lane wallframe (M-6, docs/lanes/wallframe.md): 壁から架構を作る on the screen. Select a wall (or several) and press
// 「壁から架構を作る」 in the properties panel, or 木造 › 壁から架構を作る: the same command as the AI's (generate_frame
// {from_walls: true}, through the AI bridge: previewed, then applied as one undo step). A frame already there is made
// again from the walls (replace, hand edits kept). What cannot be made is told with the reason and how to put it right;
// nothing is changed then.
#include <QMessageBox>
#include <QScopedValueRollback>
#include <QPushButton>
#include <QStatusBar>
#include <QString>
#include <nlohmann/json.hpp>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <Standard_Failure.hxx>
#include <TopoDS_Face.hxx>

#include <QGuiApplication>

#include "AiBridge.h"
#include "MeaningColors.h"
#include "MainWindow.h"
#include "sbr/ConstructionFoundation.h"  // lane sameid1
#include "sbr/ConstructionRoofParts.h"  // lane roofux1fix
#include "sbr/FrameMemberNotes.h"  // lane gui2
#include "sbr/WallSupport.h"  // lane wallmove1

namespace sbr::app {
using json = nlohmann::json;

bool MainWindow::makeFrameFromWalls(const QString& options) {
  json args = {{"from_walls", true}, {"preview", true}};
  std::string frame;
  int frames = 0;
  json made = json::object();  // lane wallframe2: the options the frame there was made with (kept from the menu)
  for (const auto& o : modeler_.document().objects())
    if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) {
      frame = o.id, ++frames;
      const json manifest = json::parse(g->constructionFrame, nullptr, false);
      if (manifest.is_object() && manifest.contains("inputs") && manifest.at("inputs").contains("from_walls") &&
          manifest.at("inputs").at("from_walls").is_object())
        made = manifest.at("inputs").at("from_walls").value("options", json::object());
    }
  // Lane wallframe2: the panel's choices, else those the frame was made with.
  json chosen = options.isEmpty() ? made : json::parse(options.toStdString(), nullptr, false);
  if (chosen.is_object() && !chosen.empty()) args["from_walls"] = chosen;
  if (frames > 1) {
    reportError(tr("木造架構が %1 つあります。作り直す架構を 1 つにしてから使います（AI なら generate_frame の replace）").arg(frames));
    return false;
  }
  if (frames == 1) args["replace"] = frame, args["on_modified"] = "preserve";
  const json preview = json::parse(aiBridge_->executeForPerson(json{{"command", "generate_frame"}, {"args", args}}.dump()));
  if (!preview.value("ok", false)) {
    reportError(QString::fromStdString(preview.value("error", std::string("架構を作れません"))));
    return false;
  }
  // Lane frame5 (N3-01): previewed as the menu's 木造架構を作成・作り直し is (a proposal drawn in blue, 「適用」/「却下」), with
  // what it keeps of the hand-made parts, the foundation that is to be made again and the warnings told before it is applied.
  const json& r = preview.at("result");
  const json walls = r.value("from_walls", json::object());
  int columns = 0, asked = 0;
  for (const auto& w : walls.value("members", json::array())) {
    const json counts = w.value("members", json::object());
    columns += counts.value("column", 0) + counts.value("through_column", 0);
  }
  for (const auto& b : walls.value("beams", json::array()))
    if (b.value("status", std::string()) == "要確認") ++asked;
  json command = {{"command", "generate_frame"}, {"args", args}};
  command["args"]["preview"] = false;
  const json request = {{"command", "propose"},
                        {"args", {{"commands", json::array({command})},
                                  {"description", frames == 1 ? "壁から架構を作り直すプレビュー" : "壁から架構を作るプレビュー"}}}};
  const QScopedValueRollback<bool> person(personAsks_, true);  // docs/lanes/uxreview1.md: not 「AI の提案」
  const json response = json::parse(aiBridge_->executeForPerson(request.dump()));
  if (!response.value("ok", false)) {
    reportError(QString::fromStdString(response.value("error", std::string("架構をプレビューできません"))));
    return false;
  }
  QString text = tr("壁 %1 枚から架構を%2プレビュー（%3 階建て、壁の上の柱 %5 本、通り芯は%4）")
                     .arg(walls.value("walls", json::array()).size())
                     .arg(frames == 1 ? tr("作り直す") : tr("作る"))
                     .arg(walls.value("storeys", 1))
                     .arg(walls.value("grid", json::object()).value("from", std::string()) == "grid" ? tr("今の通り芯") : tr("壁から読んだ物"))
                     .arg(columns);
  QStringList extras, details;
  // the hand-made parts of the frame there: kept, with how many and which
  const json edited = r.value("hand_edited", json::array());
  if (frames == 1) {
    QStringList names;
    for (const auto& e : edited) {
      const QString n = QString::fromStdString(e.value("name", std::string()));
      if (!n.isEmpty() && !names.contains(n) && names.size() < 4) names << n;
    }
    if (edited.empty())
      extras << tr("手で直した部材はありません。今の架構の部材は全部、壁から作った物に置き換わります");
    else
      extras << tr("手で直した部材 %1 本（%2）は残します。それ以外は壁から作った物に置き換わります")
                    .arg(static_cast<qulonglong>(edited.size()))
                    .arg(names.join(QStringLiteral("・")) + (edited.size() > static_cast<std::size_t>(names.size()) ? tr(" ほか") : QString()));
  }
  // the foundation made from the frame's old sills: asked to be made again, said here too
  for (const auto& f : r.value("foundations", json::array()))
    if (f.value("status", std::string()) != "current") {
      extras << tr("基礎「%1」も作り直します（ツール › 基礎 › 木造架構から作り直す。基礎は自動では作り直しません）")
                    .arg(QString::fromStdString(f.value("name", std::string("基礎"))));
      break;
    }
  for (const auto& o : r.value("stair_openings", json::array()))
    if (o.value("status", std::string()) == "made") {
      extras << tr("階段の上の 2 階の床を開けます（%1 か所）").arg(static_cast<qulonglong>(r.at("stair_openings").size()));
      break;
    }
  if (r.contains("foundation_rise"))
    extras << tr("基礎の立上りが地上 30 cm に足りません（告示1347号。案は警告に）");
  if (asked > 0) extras << tr("2 階の柱を受ける梁 %1 本は要確認（申請 › 構造・材料の入力... の「梁の材」）").arg(asked);
  if (!walls.value("skipped", json::array()).empty()) extras << tr("読まなかった壁 %1 枚").arg(walls.at("skipped").size());
  const json warnings = r.value("warnings", json::array());
  for (const auto& w : warnings)
    if (w.is_string()) details << QString::fromStdString(w.get<std::string>());
  // lane bugfix1: a frame made before the defaults changed is told which it took; lane persona4 (U-05): in words, no JSON or keys
  if (r.contains("defaults_changed")) {
    const std::string said = r.at("defaults_changed").value("text", std::string());
    if (!said.empty()) extras << QString::fromStdString(said);
  }
  proposalLabel_->setText(text + (extras.isEmpty() ? QString() : QStringLiteral(" — ") + extras.join(QStringLiteral("。"))) +
                          tr(" — 「適用」で確定、「却下」で取り消し"));
  proposalLabel_->setToolTip((extras + details).join(QStringLiteral("\n")));
  // Lane uxwalk1: asked in a plan (the roof's, drawn just before), the blue frame lay under the roof with nothing to look at.
  if (viewport_->planCut()) viewport_->unlockView();
  QString status = tr("壁から作る架構を青色でプレビューしています。寸法・接合は概略値です");
  if (!extras.isEmpty()) status += QStringLiteral("。") + extras.join(QStringLiteral("。"));
  setStatus(status + tr("。確認して「適用」を押します。耐力壁は壁を選んで「耐力壁を入れる」"));
  refreshPanels();
  return true;
}

// Lane gui2 (docs/453 §2.3): a frame made from walls that the walls changed since is told in the status bar, wherever
// the person is looking, with the way to make it again (the same as the panel's 「壁から架構を作り直す」 and the AI's
// generate_frame {from_walls, replace}). Read 0.7 s after the last edit (frame_from_walls' stale, kept while the
// document stays the same), only when a frame was made from walls.
void MainWindow::setUpWallFrameStaleChip() {
  wallFrameStaleChip_ = new QPushButton(this);
  wallFrameStaleChip_->setObjectName(QStringLiteral("wallFrameStaleChip"));
  wallFrameStaleChip_->setFlat(true);
  wallFrameStaleChip_->setCursor(Qt::PointingHandCursor);
  wallFrameStaleChip_->setStyleSheet(QStringLiteral("QPushButton { color: %1; font-weight: bold; padding: 0 6px; }").arg(meaningText(Meaning::Attention).name()));
  wallFrameStaleChip_->setText(tr("⚠ 架構を壁に合わせる"));
  wallFrameStaleChip_->hide();
  statusBar()->addPermanentWidget(wallFrameStaleChip_);
  connect(wallFrameStaleChip_, &QPushButton::clicked, this, [this] { makeFrameFromWalls(); });
  wallFrameStaleTimer_ = new QTimer(this);
  wallFrameStaleTimer_->setSingleShot(true);
  wallFrameStaleTimer_->setInterval(700);
  connect(wallFrameStaleTimer_, &QTimer::timeout, this, &MainWindow::checkWallFrameStale);
  // Lane roofux1fix: the roof changed since the frame was made (the walls' words do not say it).
  roofFrameStaleChip_ = new QPushButton(tr("⚠ 架構を屋根に合わせる"), this);
  roofFrameStaleChip_->setObjectName(QStringLiteral("roofFrameStaleChip"));
  roofFrameStaleChip_->setFlat(true);
  roofFrameStaleChip_->setCursor(Qt::PointingHandCursor);
  roofFrameStaleChip_->setStyleSheet(wallFrameStaleChip_->styleSheet());
  roofFrameStaleChip_->hide();
  statusBar()->addPermanentWidget(roofFrameStaleChip_);
  connect(roofFrameStaleChip_, &QPushButton::clicked, this, &MainWindow::remakeFrameOffRoof);
  connect(wallFrameStaleTimer_, &QTimer::timeout, this, &MainWindow::checkRoofFrameStale);
  // Lane wallmove1: the wall under a 筋かい was moved, deleted or cut.
  bearingWallsOffChip_ = new QPushButton(tr("⚠ 耐力壁を壁に合わせる"), this);
  bearingWallsOffChip_->setObjectName(QStringLiteral("bearingWallsOffChip"));
  bearingWallsOffChip_->setFlat(true);
  bearingWallsOffChip_->setCursor(Qt::PointingHandCursor);
  bearingWallsOffChip_->setStyleSheet(wallFrameStaleChip_->styleSheet());
  bearingWallsOffChip_->hide();
  statusBar()->addPermanentWidget(bearingWallsOffChip_);
  connect(bearingWallsOffChip_, &QPushButton::clicked, this, [this] { fitBearingWalls(); });
  connect(wallFrameStaleTimer_, &QTimer::timeout, this, &MainWindow::checkBearingWallsOff);
  connect(wallFrameStaleTimer_, &QTimer::timeout, this, &MainWindow::showWallsAndWhatIsOff);
  connect(viewport_, &Viewport::storeyShownChanged, this, [this] { QTimer::singleShot(0, this, &MainWindow::showWallsAndWhatIsOff); });
  connect(viewport_, &Viewport::viewLockChanged, this, [this] { QTimer::singleShot(0, this, &MainWindow::showWallsAndWhatIsOff); });
  // Lane sameid1: a foundation made from sills picked one by one, and more sills since.
  foundationSillsChip_ = new QPushButton(tr("⚠ 基礎を土台に合わせる"), this);
  foundationSillsChip_->setObjectName(QStringLiteral("foundationSillsChip"));
  foundationSillsChip_->setFlat(true);
  foundationSillsChip_->setCursor(Qt::PointingHandCursor);
  foundationSillsChip_->setStyleSheet(wallFrameStaleChip_->styleSheet());
  foundationSillsChip_->hide();
  statusBar()->addPermanentWidget(foundationSillsChip_);
  connect(foundationSillsChip_, &QPushButton::clicked, this, [this] {
    const auto all = construction::foundationSillsAdded(modeler_.document());
    if (all.empty() || !addSillsToFoundation(all.front().foundation)) setStatus(tr("基礎は今の土台に合っています"));
  });
  connect(wallFrameStaleTimer_, &QTimer::timeout, this, &MainWindow::checkFoundationSills);
}

// docs/lanes/uiwin2.md: what the walls left behind in the colour of 「要確認」 where it stands (the bar at the bottom said it in
// words alone), and the bearing walls' places for the colours of a plan.
void MainWindow::showWallsAndWhatIsOff() {
  const doc::Document& d = modeler_.document();
  std::vector<Viewport::BearingFace> faces;
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> off;
  const Quantity_Color orange = meaningShape(Meaning::Attention);
  const auto cut = viewport_->planCut();
  // Lane codereview14: only where it is shown itself: not on another storey, nor with the frame hidden.
  const auto seen = [&](const doc::Object& o) { return d.isVisible(o.id) && !viewport_->hiddenInView(o); };
  const auto storey = viewport_->shownStorey();
  const auto onStorey = [&](double z0) { return !storey || (z0 >= storey->floor - 300.0 && (!storey->ceiling || z0 < *storey->ceiling - 300.0)); };
  const bool frameShown = std::any_of(d.objects().begin(), d.objects().end(), [&](const doc::Object& o) {
    const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base);
    return g && !g->constructionFrame.empty() && d.isVisible(o.id);
  });
  try {
    const auto bands = construction::bearingBands(d);
    const auto walls = bands.empty() ? std::vector<construction::DrawnWall>() : construction::drawnWalls(d);
    for (const auto& b : bands) {
      if (b.b - b.a < 1 || b.z1 - b.z0 < 1) continue;
      const auto at = [&](double along, double across, double z) { return b.alongX ? gp_Pnt(along, across, z) : gp_Pnt(across, along, z); };
      if (b.off) {
        if (!frameShown || !onStorey(b.z0)) continue;
        if (cut && (*cut < b.z0 || *cut > b.z1)) continue;
        const gp_Pnt p = at(b.a, b.line - 52.5, b.z0), q = at(b.b, b.line + 52.5, b.z1);
        off.emplace_back(BRepPrimAPI_MakeBox(p, q).Shape(), orange);
        continue;
      }
      for (const auto& w : walls) {
        if (w.alongX != b.alongX || b.line < w.across0 - 1 || b.line > w.across1 + 1 || w.z1 < b.z0 + 300 || w.z0 > (b.z0 + b.z1) / 2) continue;
        const double from = std::max(w.a, b.a), to = std::min(w.b, b.b), z = w.z0 + 2.0;
        if (to - from < 1) continue;
        BRepBuilderAPI_MakePolygon line(at(from, w.across0, z), at(to, w.across0, z), at(to, w.across1, z), at(from, w.across1, z), true);
        faces.push_back({BRepBuilderAPI_MakeFace(line.Wire(), true).Face(), b.z0, b.z1});
      }
    }
    for (const auto& id : construction::membersOutsideWalls(d)) {
      const doc::Object* o = d.find(id);
      if (!o || !seen(*o)) continue;
      const Bnd_Box box = d.worldBounds(*o);
      if (cut && (box.CornerMin().Z() > *cut || box.CornerMax().Z() < *cut)) continue;
      off.emplace_back(d.worldShape(*o), orange);
    }
  } catch (const std::exception&) {
    faces.clear(), off.clear();
  } catch (const Standard_Failure&) {
    faces.clear(), off.clear();
  }
  viewport_->setBearingFaces(std::move(faces));
  viewport_->setMarks("offwalls", off);
}

void MainWindow::checkBearingWallsOff() {
  const auto told = construction::bearingWallsOff(modeler_.document());
  bearingWallsOffChip_->setVisible(!told.empty());
  QStringList lines;
  for (const auto& w : told) lines << QString::fromStdString(w);
  bearingWallsOffChip_->setToolTip(lines.join(QStringLiteral("\n")) +
                                   tr("\n壁量には数えていません。押すと、耐力壁（筋かい・面材）を今の壁に合わせる案を見せます（Ctrl+Z で 1 回で戻せます）"));
}

void MainWindow::checkFoundationSills() {
  QStringList told;
  for (const auto& more : construction::foundationSillsAdded(modeler_.document()))
    told << tr("基礎「%1」：選びに入っていない土台が %2 本増えました（下に基礎がありません）。").arg(QString::fromStdString(more.name)).arg(more.sills.size());
  foundationSillsChip_->setVisible(!told.isEmpty());
  foundationSillsChip_->setToolTip(told.join(QStringLiteral("\n")) + tr("\n押すと、その土台を足した基礎をプレビューします（「適用」で確定、Ctrl+Z で 1 回で戻せます）。"));
}

bool MainWindow::addSillsToFoundation(const std::string& foundation) {
  for (const auto& more : construction::foundationSillsAdded(modeler_.document())) {
    if (more.foundation != foundation) continue;
    if (!previewFoundation(json::parse(more.args).at("inputs").dump(), more.foundation)) reportError(lastError_);
    return true;
  }
  return false;
}

void MainWindow::checkRoofFrameStale() {
  QStringList told;
  for (const auto& off : construction::framesOffTheirRoofs(modeler_.document()))
    told << QStringLiteral("%1：%2").arg(QString::fromStdString(off.name), QString::fromStdString(off.text));
  roofFrameStaleChip_->setVisible(!told.isEmpty());
  roofFrameStaleChip_->setToolTip(told.join(QStringLiteral("\n")) +
                                  tr("\n押すと、架構を作った時と同じ入力で、今の屋根に合わせた架構をプレビューします（手で直した部材は残せます。Ctrl+Z で 1 回で戻せます）"));
}

void MainWindow::remakeFrameOffRoof() {
  const auto offs = construction::framesOffTheirRoofs(modeler_.document());
  if (offs.empty()) {
    setStatus(tr("架構は今の屋根に合っています"));
    return;
  }
  const std::string frame = offs.front().frame;
  int frames = 0;
  bool fromWalls = false;
  for (const auto& o : modeler_.document().objects())
    if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) {
      ++frames;
      if (o.id == frame) {
        const json manifest = json::parse(g->constructionFrame, nullptr, false);
        fromWalls = manifest.is_object() && manifest.value("inputs", json::object()).contains("from_walls");
      }
    }
  if (frames == 1 && fromWalls) {  // the walls are read again too, as its own button does
    makeFrameFromWalls();
    return;
  }
  if (previewTimberFrame("{}", frame)) return;
  if (lastError_.contains(QStringLiteral("requires_decision"))) {
    const auto keep = QMessageBox::question(this, tr("手で編集した部材があります"),
                                            tr("手で編集・追加・削除した部材を保持して、残りを作り直しますか？"),
                                            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    if (keep != QMessageBox::Yes || previewTimberFrame("{}", frame, true)) return;
  }
  reportError(lastError_);
}

bool MainWindow::frameCanFollowRoof() const {
  if (!construction::framesOffTheirRoofs(modeler_.document()).empty()) return false;
  try {
    for (const auto& f : construction::wallFramesStale(modeler_).value("frames", json::array()))
      if (f.value("stale", false)) return false;  // it would take the walls' changes too: asked for by its own button
  } catch (const std::exception&) {
    return false;
  }
  return true;
}

void MainWindow::followRoofWithFrame() {
  const auto offs = construction::framesOffTheirRoofs(modeler_.document());
  if (offs.size() != 1) return;
  const doc::Object* frame = modeler_.document().find(offs.front().frame);
  const auto* group = frame ? std::get_if<doc::GroupNode>(&frame->recipe.base) : nullptr;
  if (!group) return;
  const json manifest = json::parse(group->constructionFrame, nullptr, false);
  // 登り梁 ask for the roof's height, which is the person's to answer.
  if (!manifest.is_object() || !manifest.value("inputs", json::object()).value("noboribari", json::array()).empty()) return;
  const json command = {{"command", "generate_frame"},
                        {"args", {{"system", "timber"}, {"recipe", "post_beam_2storey"}, {"inputs", json::object()},
                                  {"replace", offs.front().frame}, {"preview", false},
                                  {"expected_revision", modeler_.history().revision()}}}};
  const bool waiting = QGuiApplication::overrideCursor() == nullptr;
  if (waiting) QGuiApplication::setOverrideCursor(Qt::WaitCursor);
  modeler_.history().beginAmend();  // the roof and its frame: one step to take back
  std::string answer;
  try {
    answer = aiBridge_->executeForPerson(command.dump());
  } catch (const std::exception&) {
  }
  modeler_.history().endAmend();
  if (waiting) QGuiApplication::restoreOverrideCursor();
  const json response = json::parse(answer, nullptr, false);
  // Refused (a member changed by hand...): the roof is changed and the notice with its button is there, as before.
  if (!response.is_object() || !response.value("ok", false)) return;
  // Of what it tells only what is to be done next: the foundation is not made again by itself.
  QString foundation;
  for (const auto& w : response.value("result", json::object()).value("warnings", json::array()))
    if (w.is_string() && w.get<std::string>().find("作り直す前の土台から作られています") != std::string::npos)
      foundation = tr("基礎は前の土台のままです：工程 8 の「基礎を同じ入力で作り直す」で合わせます");  // (its own words name the AI's command)
  setStatus(tr("屋根を変え、小屋組も合わせて作り直しました（Ctrl+Z 1 回で両方戻ります）") + (foundation.isEmpty() ? QString() : tr("。") + foundation));
}

void MainWindow::checkWallFrameStale() {
  if (!wallFrameStaleChip_) return;
  json state;
  try {
    state = construction::wallFramesStale(modeler_);
  } catch (const std::exception&) {
    wallFrameStaleChip_->hide();
    return;
  }
  QStringList told;
  for (const auto& f : state.value("frames", json::array()))
    if (f.value("stale", false)) {
      QStringList parts;
      for (const auto& k : f.value("changed", json::array()))
        if (const auto p = QString::fromStdString(construction::frameInputPartName(k.get<std::string>())); !parts.contains(p)) parts << p;
      told << tr("%1：壁が架構を作った時から変わっています（%2）")
                  .arg(QString::fromStdString(f.value("name", std::string())))
                  .arg(parts.isEmpty() ? QString::fromStdString(f.value("text", std::string())) : parts.join(QStringLiteral("・")));
    }
  wallFrameStaleChip_->setVisible(!told.isEmpty());
  wallFrameStaleChip_->setToolTip(told.join(QStringLiteral("\n")) +
                                  tr("\n押すと、架構を作った時と同じ選び方で今の壁から作り直します（手で直した部材は残します。Ctrl+Z で 1 回で戻せます）"));
}
}  // namespace sbr::app
