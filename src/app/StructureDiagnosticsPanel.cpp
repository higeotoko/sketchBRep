#include "StructureDiagnosticsPanel.h"
#include "WindowsAhead.h"  // lane guispeed1
#include "MeaningColors.h"

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <gp_Pln.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRep_Builder.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS_Compound.hxx>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <map>
#include <tuple>
#include <nlohmann/json.hpp>

#include "CheckTable.h"  // lane uilayout1
#include "FlowRow.h"
#include "MainWindow.h"
#include "MemberResultsView.h"
#include "Viewport.h"
#include "InputLinks.h"
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionWall.h"  // lane wallpart1
#include "sbr/LimitText.h"  // lane wallsafe1

namespace sbr::app {
namespace {
using json = nlohmann::json;
QString text(const std::string& s) { return withoutAiWords(QString::fromStdString(s)); }
QString verdict(const std::string& s) {
  if (s == "pass") return QStringLiteral("足りている（壁量の比較のみ）");
  if (s == "fail") return QStringLiteral("不足");
  if (s == "missing") return QStringLiteral("支えなし");
  if (s == "gap") return QStringLiteral("隙間");
  if (s == "interference") return QStringLiteral("食い込み");
  if (s == "partial") return QStringLiteral("一部だけ");
  if (s == "ambiguous") return QStringLiteral("候補が複数");
  if (s == "reference") return QStringLiteral("参考（判定しない）");  // lane otherlaw2: off the 壁量の道
  return QStringLiteral("未評価");
}
// The edges of a box only: a marker outline, not a shaded block over the model.
TopoDS_Shape outline(const gp_Pnt& lo, const gp_Pnt& hi) {
  BRep_Builder builder; TopoDS_Compound edges; builder.MakeCompound(edges);
  for (TopExp_Explorer e(BRepPrimAPI_MakeBox(lo, hi).Shape(), TopAbs_EDGE); e.More(); e.Next()) builder.Add(edges, e.Current());
  return edges;
}
// Lane uifix3: 未評価 is grey (not orange): nothing is asked of the shape there, the calculation is not made yet.
Meaning meaningOf(const std::string& status) {
  if (status == "pass") return Meaning::Good;
  if (status == "reference") return Meaning::Aside;  // lane otherlaw2: 参考 (neither green nor red)
  if (status == "fail" || status == "missing" || status == "interference") return Meaning::Bad;
  if (status == "gap" || status == "partial" || status == "ambiguous" || status == "confirm") return Meaning::Attention;
  return Meaning::Unrated;
}
Quantity_Color tone(const std::string& status) { return meaningShape(meaningOf(status)); }
// A row of the wall quantity as the panel says it: 要確認 apart from 未評価.
std::string rowStatus(const json& row) {
  const std::string status = row.value("status", std::string("not_evaluated"));
  return status != "pass" && status != "fail" && status != "reference" && construction::wallRowToConfirm(row) ? "confirm" : status;
}
}  // namespace

StructureDiagnosticsPanel::StructureDiagnosticsPanel(MainWindow* window)
    : PanelDock(tr("構造の診断"), window), window_(window), viewport_(&window->viewport()) {
  setObjectName(QStringLiteral("structureDiagnosticsPanel"));
  setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);  // lane uilayout1: the 点検 tab
  auto* content = new QWidget(this);
  auto* layout = new QVBoxLayout(content);
  auto* notice = new QLabel(tr("今ある計算（壁量・架構チェック・基礎までの支持先）の結果を、モデルを変えずに画面へ重ねます。\n"
                               "「足りている」は壁量の比較だけの結果で、建物全体の安全・法令適合の判定ではありません。"),
                            content);
  notice->setWordWrap(true);
  layout->addWidget(notice);
  status_ = new QLabel(content);
  status_->setObjectName(QStringLiteral("structureStatus"));
  status_->setWordWrap(true);
  layout->addWidget(status_);
  overlay_ = new QCheckBox(tr("画面に重ねて表示"), content);
  overlay_->setObjectName(QStringLiteral("structureOverlay"));
  overlay_->setChecked(true);
  layout->addWidget(overlay_);
  auto* colours = new QLabel(tr("✓ 緑：足りている／✕ 赤：不足・支えなし／! 橙：要確認／? 灰：未評価"), content);  // (on its own: it wraps in the column)
  colours->setWordWrap(true);
  layout->addWidget(colours);
  // Large models can have many frame-check rows: each source's outlines can be hidden
  // on screen while the list keeps every row.
  auto* sourcesRow = new QWidget(content);
  auto* sources = new FlowRow(sourcesRow);
  frameMarks_ = new QCheckBox(tr("架構チェックの印"), content);
  frameMarks_->setObjectName(QStringLiteral("structureFrameMarks"));
  frameMarks_->setChecked(true);
  supportMarks_ = new QCheckBox(tr("基礎までの支持先の印"), content);
  supportMarks_->setObjectName(QStringLiteral("structureSupportMarks"));
  supportMarks_->setChecked(true);
  quarterBands_ = new QCheckBox(tr("四分割の帯"), content);
  quarterBands_->setObjectName(QStringLiteral("structureQuarterBands"));
  quarterBands_->setChecked(true);
  sources->addWidget(quarterBands_);
  sources->addWidget(frameMarks_);
  sources->addWidget(supportMarks_);
  layout->addWidget(sourcesRow);
  layout->addWidget(new QLabel(tr("壁量（階・方向ごと、存在壁量／必要壁量）"), content));
  walls_ = new QTableWidget(content);
  walls_->setObjectName(QStringLiteral("structureWallTable"));
  walls_->setColumnCount(4);
  walls_->setHorizontalHeaderLabels({tr("階"), tr("方向"), tr("存在／必要"), tr("判定")});
  walls_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  // Lane uilayout1: within the column's width.
  walls_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  walls_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
  walls_->setColumnWidth(2, 148);
  walls_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
  walls_->verticalHeader()->hide();
  walls_->setMaximumHeight(170);
  layout->addWidget(walls_);
  layout->addWidget(new QLabel(tr("四分割法（側端部分の壁量充足率と壁率比）"), content));
  quarter_ = new QTableWidget(content);
  quarter_->setObjectName(QStringLiteral("structureQuarterTable"));
  quarter_->setColumnCount(5);
  quarter_->setHorizontalHeaderLabels({tr("階"), tr("方向"), tr("充足率（低い側／高い側）"), tr("壁率比"), tr("判定")});
  quarter_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  for (const int c : {0, 1, 3}) quarter_->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
  quarter_->setColumnWidth(2, 110);
  quarter_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
  quarter_->verticalHeader()->hide();
  quarter_->setMaximumHeight(150);
  layout->addWidget(quarter_);
  wallNotice_ = new QLabel(content);
  wallNotice_->setObjectName(QStringLiteral("structureWallNotice"));
  wallNotice_->setWordWrap(true);
  layout->addWidget(wallNotice_);
  layout->addWidget(new QLabel(tr("印（ダブルクリックで対象を選択）"), content));
  markers_ = new CheckTable(content);
  markers_->setObjectName(QStringLiteral("structureMarkers"));
  markers_->setColumnCount(4);
  markers_->setHorizontalHeaderLabels({tr("判定"), tr("元の確認"), tr("ルール・役割"), tr("内容")});
  markers_->horizontalHeader()->setStretchLastSection(true);
  layout->addWidget(markers_, 1);
  auto* rest = new QLabel(content);
  rest->setObjectName(QStringLiteral("structureMarkerRow"));
  layout->addWidget(rest);
  markers_->setNarrow(560, {0, 3}, rest);
  unassessed_ = new QLabel(content);
  unassessed_->setObjectName(QStringLiteral("structureUnassessed"));
  unassessed_->setWordWrap(true);
  layout->addWidget(unassessed_);
  auto* update = new QPushButton(tr("モデルから更新"), content);
  update->setObjectName(QStringLiteral("structureRefresh"));
  layout->addWidget(update);
  connect(update, &QPushButton::clicked, this, &StructureDiagnosticsPanel::refresh);
  connect(overlay_, &QCheckBox::toggled, this, [this] { drawOverlay(); });
  connect(frameMarks_, &QCheckBox::toggled, this, [this] { drawOverlay(); });
  connect(supportMarks_, &QCheckBox::toggled, this, [this] { drawOverlay(); });
  connect(quarterBands_, &QCheckBox::toggled, this, [this] { drawOverlay(); });
  connect(markers_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
    std::vector<doc::ObjectId> targets;
    for (const int k : markers_->rowsFor(row))
      for (const auto& id : markers_->item(k, 0)->data(Qt::UserRole).toStringList())
        if (window_->modeler().document().find(id.toStdString())) targets.push_back(id.toStdString());
    if (targets.empty()) return;
    window_->setSelection(targets);
    if (viewport_) viewport_->fitObjects(targets);
  });
  connect(this, &QDockWidget::visibilityChanged, this, [this](bool visible) {
    // Lane uilayout1: behind another tab the marks stay (to mend what they show); closed, they go.
    if (visible || isHidden()) turned(visible);
  });
  // Lane structview1: a page beside, not a window more.
  pages_ = new QTabWidget(this);
  pages_->setObjectName(QStringLiteral("structurePages"));
  members_ = new MemberResultsView(window_, pages_);
  pages_->addTab(content, tr("壁量・架構"));
  pages_->addTab(members_, tr("部材の検定（参考）"));
  pages_->setTabToolTip(1, tr("梁・柱・壁・基礎の検定（前の名前：梁の検定）"));
  connect(pages_, &QTabWidget::currentChanged, this, [this] {
    if (isVisible() && ownPage() && sequence_ < 0) refresh();  // opened at the other page first
    turned(isVisible());
  });
  setWidget(pages_);
  setFloatSize(QSize(760, 640));
}

StructureDiagnosticsPanel::~StructureDiagnosticsPanel() { clearDrawing(); }

void StructureDiagnosticsPanel::clearDrawing() {
  if (!viewport_) return;
  viewport_->setDiagnosticLabels({});
  viewport_->setDiagnosticShapes({});
}

bool StructureDiagnosticsPanel::ownPage() const { return !pages_ || pages_->currentWidget() != members_; }

void StructureDiagnosticsPanel::turned(bool shown) {
  members_->setActive(shown && !ownPage());  // (it takes its own colours away)
  if (!shown) return clearDrawing();
  drawOverlay();
}

void StructureDiagnosticsPanel::showMembers(bool members) { pages_->setCurrentIndex(members ? 1 : 0); }

void StructureDiagnosticsPanel::selectionChanged(const std::vector<std::string>& ids) { members_->selectionChanged(ids); }

void StructureDiagnosticsPanel::refresh() {
  const auto ahead = diagnosticsAhead(window_, window_->modeler().document());  // lane guispeed1
  if (!ahead) {
    result_.clear();
    status_->setText(tr("診断を中止しました。「モデルから更新」で診断し直します。"));
    populate();
    return;
  }
  const auto r = keptDiagnostics(*ahead);
  if (!r) {
    result_.clear();
    status_->setText(tr("診断できません: %1").arg(text(r.error())));
    populate();
    return;
  }
  result_ = *r;
  sequence_ = window_->modeler().document().sequence();
  populate();
}

void StructureDiagnosticsPanel::invalidate() {
  members_->modelChanged();
  if (result_.empty() || sequence_ == window_->modeler().document().sequence()) return;
  // An edit makes the drawing stale: never leave old marks over a changed model.
  result_.clear();
  status_->setText(tr("モデルが変わりました。「モデルから更新」で診断し直します。"));
  populate();
}

void StructureDiagnosticsPanel::populate() {
  walls_->setRowCount(0);
  quarter_->setRowCount(0);
  markers_->setRowCount(0);
  wallNotice_->clear();
  unassessed_->clear();
  if (result_.empty()) { drawOverlay(); return; }
  const auto r = json::parse(result_);
  const auto& wall = r.at("wall_quantity");
  if (!wall.value("entered", false)) {
    wallNotice_->setText(tr("壁量の入力がありません（「木造の壁量...」で耐力壁・荷重を入力すると表示します）。"));
  } else {
    for (const auto& row : wall.value("rows", json::array())) {
      const int i = walls_->rowCount();
      walls_->insertRow(i);
      walls_->setItem(i, 0, new QTableWidgetItem(text(row.value("floor", std::string()))));
      walls_->setItem(i, 1, new QTableWidgetItem(text(row.value("direction", std::string()))));
      auto* bar = new QProgressBar(walls_);
      const std::string status = row.value("status", std::string("not_evaluated"));
      if (row["existing_m"].is_number() && row["required_m"].is_number() && row["required_m"].get<double>() > 0) {
        const double existing = row["existing_m"].get<double>(), required = row["required_m"].get<double>();
        const bool lacking = existing + 1e-10 < required;  // lane wallsafe1: short, and not written as 100%
        bar->setRange(0, 1000);
        bar->setValue(int(std::min(1.0, existing / required) * 1000));
        bar->setFormat(tr("%1／%2 m（%3%）").arg(QString::fromStdString(besideLimit(existing, required, 2, lacking)), QString::fromStdString(besideLimit(required, existing, 2, lacking)),
                               QString::fromStdString(besideLimit(existing / required * 100, 100, 0, lacking))));
      } else {
        bar->setRange(0, 1);
        bar->setValue(0);
        bar->setFormat(tr("未評価（入力不足）"));
      }
      // Lane uifix3: the pale ground, so that the theme's own words read on it (white on a light green on a dark theme did not).
      bar->setStyleSheet(QStringLiteral("QProgressBar::chunk{background:%1;}").arg(meaningGround(meaningOf(rowStatus(row))).name()));
      walls_->setCellWidget(i, 2, bar);
      // lane wallpart1: 要確認, or enough with the walls left out told
      auto* judged = new QTableWidgetItem(construction::wallRowToConfirm(row) ? tr("要確認")
                                          : row.contains("uncounted_walls") ? tr("%1（数えていない壁を除いて）").arg(verdict(status))
                                                                                                : verdict(status));
      QStringList reasons;
      for (const auto& reason : row.value("reasons", json::array())) reasons << text(reason.get<std::string>());
      if (row.contains("uncounted_walls")) reasons << text(row.at("uncounted_walls").value("text", std::string()));
      judged->setToolTip((QStringList(judged->text()) + reasons).join(QStringLiteral("\n")));  // (its words may be cut in the column)
      showMeaning(judged, meaningOf(rowStatus(row)));
      walls_->setItem(i, 3, judged);
    }
    for (const auto& row : wall.value("quarter", json::array())) {
      const int i = quarter_->rowCount();
      quarter_->insertRow(i);
      quarter_->setItem(i, 0, new QTableWidgetItem(text(row.value("floor", std::string()))));
      quarter_->setItem(i, 1, new QTableWidgetItem(text(row.value("direction", std::string()))));
      QStringList ratios;
      for (const auto& s : row.value("strips", json::array()))
        ratios << (s["ratio"].is_number() ? QString::fromStdString(besideLimit(s["ratio"].get<double>(), 1, 2, s["ratio"].get<double>() < 1 - 1e-10)) : tr("未評価"));
      quarter_->setItem(i, 2, new QTableWidgetItem(ratios.isEmpty() ? tr("未評価") : ratios.join(QStringLiteral(" ／ "))));
      quarter_->setItem(i, 3, new QTableWidgetItem(row["wall_ratio"].is_number()
                                                       ? QString::fromStdString(besideLimit(row["wall_ratio"].get<double>(), 0.5, 2, row["wall_ratio"].get<double>() < 0.5 - 1e-10))
                                                       : tr("未評価")));
      const std::string status = row.value("status", std::string("not_evaluated"));
      auto* judged = new QTableWidgetItem(status == "pass"   ? tr("つり合いOK（四分割法のみ）")
                                          : status == "fail" ? tr("つり合い不足")
                                          : construction::wallRowToConfirm(row) ? tr("要確認")
                                                             : tr("未評価"));
      QStringList reasons;
      for (const auto& reason : row.value("reasons", json::array())) reasons << text(reason.get<std::string>());
      if (row.contains("uncounted_walls")) reasons << text(row.at("uncounted_walls").value("text", std::string()));
      judged->setToolTip((QStringList(judged->text()) + reasons).join(QStringLiteral("\n")));  // (its words may be cut in the column)
      showMeaning(judged, meaningOf(rowStatus(row)));
      quarter_->setItem(i, 4, judged);
    }
    QString note = text(wall.value("notice", std::string()));
    if (wall.value("stale_table", false)) note += tr("\n係数表の確認から1年以上たっています。最新の基準を確認します。");
    if (wall.contains("display_note")) note += QStringLiteral("\n") + text(wall["display_note"].get<std::string>());
    if (const std::string off = construction::wallsOffNote(wall); !off.empty()) note = text(off) + QStringLiteral("\n") + note;  // lane wallmove1
    if (const std::string off = construction::panelContactNote(wall); !off.empty()) note = text(off) + QStringLiteral("\n") + note;  // lane outerface1
    if (const std::string braces = construction::braceNote(wall, ""); !braces.empty()) note = text(braces) + QStringLiteral("\n") + note;  // lane gable1
    wallNotice_->setText(note);
  }
  // Lane uilayout1 (案 4): the marks of one reason one after another.
  std::map<std::string, std::size_t> firstAt;
  std::vector<std::tuple<std::size_t, std::string, const json*>> ordered;
  for (const auto& m : r.at("markers")) {
    const std::string key = m.value("source", std::string()) + "|" + m.value("status", std::string()) + "|" + m.value("rule", std::string()) + "|" +
                            m.value("message", std::string());
    ordered.push_back({firstAt.emplace(key, firstAt.size()).first->second, key, &m});
  }
  std::stable_sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) { return std::get<0>(a) < std::get<0>(b); });
  QStringList reasonsOf;
  for (const auto& [at, key, marker] : ordered) {
    const json& m = *marker;
    reasonsOf << text(key);
    const int i = markers_->rowCount();
    markers_->insertRow(i);
    const bool frameRow = m["source"] == "frame_check";
    const std::string status = m.value("status", std::string());
    auto* first = new QTableWidgetItem(frameRow && status == "fail" ? tr("不適合") : verdict(status));
    QStringList ids;
    for (const auto& id : m.value("targets", json::array())) ids << text(id.get<std::string>());
    first->setData(Qt::UserRole, ids);
    showMeaning(first, meaningOf(status));
    markers_->setItem(i, 0, first);
    markers_->setItem(i, 1, new QTableWidgetItem(frameRow ? tr("架構チェック") : tr("基礎までの支持先")));
    markers_->setItem(i, 2, new QTableWidgetItem(text(m.value("rule", std::string()))));
    markers_->setItem(i, 3, new QTableWidgetItem(text(m.value("message", std::string()))));
  }
  markers_->setReasons(reasonsOf);
  QStringList open;
  for (const auto& item : r.at("unassessed")) open << text(item.get<std::string>());
  unassessed_->setText(tr("まだ計算しない項目（未評価・満たした扱いにしません）：%1").arg(open.join(QStringLiteral("、"))));
  const auto& counts = r.at("counts");
  status_->setText(tr("壁 %1 本／架構チェック 不適合 %2・未評価 %3／支持先の要確認 %4")
                       .arg(counts.value("walls", 0)).arg(counts.value("frame_fail", 0))
                       .arg(counts.value("frame_not_evaluated", 0)).arg(counts.value("support_issues", 0)));
  drawOverlay();
}

void StructureDiagnosticsPanel::drawOverlay() {
  if (!ownPage()) return;  // lane structview1: the other page's colours are there
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> shapes;
  if (!result_.empty() && overlay_->isChecked() && isVisible()) {
    const auto r = json::parse(result_);
    for (const auto& w : r.at("walls")) {
      const gp_Pnt a(w["start"][0].get<double>(), w["start"][1].get<double>(), w["start"][2].get<double>() + 5);
      const gp_Pnt b(w["end"][0].get<double>(), w["end"][1].get<double>(), w["end"][2].get<double>() + 5);
      if (a.Distance(b) < 1) continue;
      const std::string status = w.value("wall_status", std::string()) == "evaluated" ? w.value("row_status", std::string()) : "not_evaluated";
      shapes.push_back({BRepBuilderAPI_MakeEdge(a, b).Edge(), tone(status)});
    }
    // 四分割の帯: each side part as a translucent band on its storey level, in its row's colour.
    if (quarterBands_->isChecked())
      for (const auto& row : r.at("wall_quantity").value("quarter", json::array()))
        for (const auto& s : row.value("strips", json::array())) {
          const double x0 = s["rect"][0][0].get<double>(), y0 = s["rect"][0][1].get<double>();
          const double x1 = s["rect"][1][0].get<double>(), y1 = s["rect"][1][1].get<double>();
          const double z = s.value("z", 0.0) + 2;
          if (x1 - x0 < 1 || y1 - y0 < 1) continue;
          const auto band = BRepBuilderAPI_MakeFace(gp_Pln(gp_Pnt(0, 0, z), gp::DZ()), x0, x1, y0, y1).Face();
          shapes.push_back({band, tone(rowStatus(row))});
        }
    const auto& d = window_->modeler().document();
    for (const auto& m : r.at("markers")) {
      const bool frameRow = m.value("source", std::string()) == "frame_check";
      if (!(frameRow ? frameMarks_ : supportMarks_)->isChecked()) continue;
      for (const auto& id : m.value("targets", json::array())) {
        const auto* o = d.find(id.get<std::string>());
        if (!o) continue;
        Bnd_Box box = d.worldBounds(*o);
        if (box.IsVoid()) continue;
        box.Enlarge(25);
        const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
        if (hi.X() - lo.X() < 1 || hi.Y() - lo.Y() < 1 || hi.Z() - lo.Z() < 1) continue;
        shapes.push_back({outline(lo, hi), tone(m.value("status", std::string()))});
      }
    }
  }
  if (viewport_) viewport_->setDiagnosticShapes(shapes);
}
}  // namespace sbr::app
