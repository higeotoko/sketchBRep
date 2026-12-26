// Lane visual1 (docs/lanes/visual1.md): 表示 › 重ねて見せる.
#include "NumberFields.h"  // lane persona1b (G-06)
#include "OverlayPanel.h"
#include "MeaningColors.h"

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cstdio>

#include "CheckTable.h"  // lane uilayout1
#include "FlowRow.h"
#include "MainWindow.h"
#include "Viewport.h"

#include <QKeySequence>
#include <QShortcut>

namespace sbr::app {
namespace {
QString text(const std::string& s) { return QString::fromStdString(s); }
QColor qcolor(const std::array<int, 3>& c) { return QColor(c[0], c[1], c[2]); }
Quantity_Color occ(const std::array<int, 3>& c) { return Quantity_Color(c[0] / 255.0, c[1] / 255.0, c[2] / 255.0, Quantity_TOC_sRGB); }  // as the legend shows it
QString gradeWords(const std::string& grade) {
  if (grade == "ample") return QStringLiteral("余裕あり");
  if (grade == "low") return QStringLiteral("少ない");
  if (grade == "short") return QStringLiteral("足りない");
  if (grade == "unknown") return QStringLiteral("入力不足");
  if (grade == "surface") return QStringLiteral("面");
  return text(grade);  // 未入力 / 要確認 / 規定外
}
// The mark in the legend's patch and before the words of the list: never the colour alone.
QString gradeMark(const std::string& grade) {
  if (grade == "ample") return meaningMark(Meaning::Good);
  if (grade == "short" || grade == "規定外") return meaningMark(Meaning::Bad);
  if (grade == "unknown") return meaningMark(Meaning::Unrated);
  return grade == "surface" ? QStringLiteral("&nbsp;") : meaningMark(Meaning::Attention);
}
}  // namespace

OverlayPanel::OverlayPanel(MainWindow* window)
    : PanelDock(tr("重ねて見せる"), window), window_(window), viewport_(&window->viewport()) {
  setObjectName(QStringLiteral("overlayPanel"));
  setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);  // lane uilayout1: the 点検 tab
  auto* content = new QWidget(this);
  auto* layout = new QVBoxLayout(content);
  auto* topRow = new QWidget(content);  // lane uilayout1: it goes on in the next line in the column
  auto* top = new FlowRow(topRow);
  top->addWidget(new QLabel(tr("見せる物"), content));
  kind_ = new QComboBox(content);
  kind_->setObjectName(QStringLiteral("overlayKind"));
  for (const auto& [key, name] : doc::overlayKinds()) kind_->addItem(text(name), text(key));
  top->addWidget(kind_);
  top->addWidget(new QLabel(tr("「少ない」は 必要÷存在 が"), content));
  lowFrom_ = new NumberSpinBox(NumberSpinBox::Kind::Plain, content);
  lowFrom_->setObjectName(QStringLiteral("overlayLowFrom"));
  lowFrom_->setRange(0.5, 1.0);
  lowFrom_->setSingleStep(0.05);
  lowFrom_->setDecimals(2);
  lowFrom_->setValue(0.9);
  lowFrom_->setToolTip(tr("この値を超えて 1.00 以下を「少ない」（橙）にします。計算は変わりません"));
  top->addWidget(lowFrom_);
  top->addWidget(new QLabel(tr("を超える時"), content));
  layout->addWidget(topRow);
  auto* nearLine = new QWidget(content);
  auto* nearRow = new FlowRow(nearLine);
  nearRow->addWidget(new QLabel(tr("高さ制限・延焼：「近い」は"), content));
  nearMm_ = new NumberSpinBox(NumberSpinBox::Kind::Plain, content);
  nearMm_->setObjectName(QStringLiteral("overlayNearMm"));
  nearMm_->setRange(100, 5000);
  nearMm_->setSingleStep(100);
  nearMm_->setDecimals(0);
  nearMm_->setSuffix(QStringLiteral(" mm"));
  nearMm_->setValue(1000);
  nearMm_->setToolTip(tr("制限面・延焼の帯までがこの距離以内を「近い」（橙）にします。計算は変わりません"));
  nearRow->addWidget(nearMm_);
  nearRow->addWidget(new QLabel(tr("以内"), content));
  layout->addWidget(nearLine);
  guide_ = new QLabel(content);
  guide_->setObjectName(QStringLiteral("overlayGuide"));
  guide_->setStyleSheet(QStringLiteral("font-weight: bold;"));
  guide_->setWordWrap(true);
  layout->addWidget(guide_);
  thresholds_ = new QLabel(content);
  thresholds_->setObjectName(QStringLiteral("overlayThresholds"));
  thresholds_->setWordWrap(true);
  layout->addWidget(thresholds_);
  auto* legendBox = new QWidget(content);
  legendBox->setObjectName(QStringLiteral("overlayLegend"));
  legend_ = new QVBoxLayout(legendBox);
  legend_->setContentsMargins(0, 0, 0, 0);
  legend_->setSpacing(2);
  layout->addWidget(legendBox);
  status_ = new QLabel(content);
  status_->setObjectName(QStringLiteral("overlayStatus"));
  status_->setWordWrap(true);
  layout->addWidget(status_);
  notes_ = new QLabel(content);
  notes_->setObjectName(QStringLiteral("overlayNotes"));
  notes_->setWordWrap(true);
  layout->addWidget(notes_);
  auto* how = new QLabel(tr("一覧（押すと 3D・平面で光る。ダブルクリックで選んで寄せる）"), content);
  how->setWordWrap(true);
  layout->addWidget(how);
  table_ = new CheckTable(content);
  table_->setObjectName(QStringLiteral("overlayTable"));
  table_->setColumnCount(5);
  table_->setHorizontalHeaderLabels({tr("目安"), tr("区分"), tr("名前"), tr("必要÷存在"), tr("内容")});
  table_->horizontalHeader()->setStretchLastSection(true);
  table_->setWordWrap(false);
  layout->addWidget(table_, 1);
  auto* rest = new QLabel(content);
  rest->setObjectName(QStringLiteral("overlayRow"));
  layout->addWidget(rest);
  table_->setNarrow(560, {0, 3, 2}, rest);
  auto* update = new QPushButton(tr("モデルから更新"), content);
  update->setObjectName(QStringLiteral("overlayRefresh"));
  layout->addWidget(update);
  connect(update, &QPushButton::clicked, this, &OverlayPanel::recompute);
  connect(kind_, &QComboBox::currentIndexChanged, this, [this] { recompute(); });
  // The bounds only sort the figures into grades: recolour what is there (lane perfoverlay; it took 20 s per step).
  connect(lowFrom_, &QDoubleSpinBox::valueChanged, this, [this] { regrade(); });
  connect(nearMm_, &QDoubleSpinBox::valueChanged, this, [this] { regrade(); });
  connect(table_, &QTableWidget::currentCellChanged, this, [this](int row, int) { light(row); });
  connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
    if (row < 0 || row >= static_cast<int>(overlay_.items.size())) return;
    std::vector<doc::ObjectId> targets;
    for (const auto& id : overlay_.items[static_cast<std::size_t>(row)].targets)
      if (window_->modeler().document().find(id)) targets.push_back(id);
    if (targets.empty()) return;
    window_->setSelection(targets);
    if (viewport_) viewport_->fitObjects(targets);
  });
  connect(this, &QDockWidget::visibilityChanged, this, [this](bool visible) {
    // Lane uilayout1: behind another tab the colours stay; closed, they go.
    if (!visible && isHidden()) clearDrawing();
    else if (visible) draw();
  });
  setWidget(content);
  // Lane persona1b (U-14): closed with Esc, as the windows are.
  auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), content);
  escape->setContext(Qt::WidgetWithChildrenShortcut);
  connect(escape, &QShortcut::activated, this, &QWidget::hide);
  setFloatSize(QSize(820, 620));
}

OverlayPanel::~OverlayPanel() { clearDrawing(); }

void OverlayPanel::clearDrawing() {
  if (!viewport_) return;
  viewport_->setOverlayShapes({});
  viewport_->setCheckHighlight({});
}

void OverlayPanel::setKind(const std::string& kind) {
  const int index = kind_->findData(text(kind));
  if (index >= 0) kind_->setCurrentIndex(index);
}

// Lane perfoverlay: the window opened again over an unchanged model shows the colours it has (the walls were worked out
// again on each opening, 11 s on 例題H); a changed model, or another kind, works them out.
void OverlayPanel::refresh() {
  if (sequence_ >= 0 && sequence_ == static_cast<long long>(window_->modeler().document().sequence()) &&
      overlay_.kind == kind_->currentData().toString().toStdString()) {
    populate();
    return;
  }
  recompute();
}

void OverlayPanel::recompute() {
  overlay_ = doc::overlayOf(window_->modeler().document(), kind_->currentData().toString().toStdString(), lowFrom_->value(),
                          nearMm_->value());
  sequence_ = window_->modeler().document().sequence();
  status_->setText(tr("%1 件").arg(overlay_.items.size()));
  populate();
}

void OverlayPanel::regrade() {
  doc::regradeOverlay(overlay_, lowFrom_->value(), nearMm_->value());
  populate();
}

void OverlayPanel::invalidate() {
  if (sequence_ < 0 || sequence_ == window_->modeler().document().sequence()) return;
  // Never leave old colours over a changed model.
  sequence_ = -1;
  overlay_.items.clear();
  overlay_.notes.clear();
  status_->setText(tr("モデルが変わりました。「モデルから更新」で色を出し直します。"));
  populate();
}

void OverlayPanel::populate() {
  guide_->setText(text(overlay_.guide));
  thresholds_->setText(text(overlay_.thresholds));
  const bool nearKind = overlay_.kind == "height" || overlay_.kind == "fire";
  lowFrom_->setEnabled(overlay_.kind != "permit" && !nearKind);
  nearMm_->setEnabled(nearKind);
  while (QLayoutItem* item = legend_->takeAt(0)) {
    delete item->widget();
    delete item;
  }
  for (const auto& row : overlay_.legend) {
    const QColor patch = qcolor(row.rgb);
    auto* line = new QLabel(QStringLiteral("<span style=\"background:%1; color:%2;\">&nbsp;&nbsp;%3&nbsp;&nbsp;</span>&nbsp;%4")
                                .arg(patch.name(), inkOn(patch).name(), gradeMark(row.grade), text(row.words).toHtmlEscaped()));
    line->setObjectName(QStringLiteral("overlayLegend_") + text(row.grade));
    legend_->addWidget(line);
  }
  QString notes;
  for (const auto& n : overlay_.notes) notes += (notes.isEmpty() ? QString() : QStringLiteral("\n")) + text(n);
  notes_->setText(notes);
  notes_->setVisible(!notes.isEmpty());
  table_->setRowCount(static_cast<int>(overlay_.items.size()));
  for (std::size_t k = 0; k < overlay_.items.size(); ++k) {
    const auto& i = overlay_.items[k];
    const int r = static_cast<int>(k);
    char usage[32] = "—";
    if (i.usage) std::snprintf(usage, sizeof usage, "%.2f", *i.usage);
    QString detail = text(i.detail);
    detail.replace(QLatin1Char('\n'), QStringLiteral("　"));
    // The grade in the kind's own words (its legend row's, up to 「（」): 余裕あり / 近い / 延焼のおそれのある部分の中 …
    QString words = gradeWords(i.grade);
    for (const auto& row : overlay_.legend)
      if (row.grade == i.grade) words = text(row.words).section(QChar(0xFF08), 0, 0);
    const QStringList cells{words, text(i.group), text(i.label), QString::fromUtf8(usage), detail};
    for (int c = 0; c < cells.size(); ++c) {
      auto* cell = new QTableWidgetItem(cells[c]);
      if (c == 0) {  // the grade's colour, its words in the black or white that reads on it
        cell->setBackground(qcolor(doc::overlayColor(i.grade)));
        cell->setForeground(inkOn(qcolor(doc::overlayColor(i.grade))));
      }
      cell->setToolTip(text(i.detail));
      table_->setItem(r, c, cell);
    }
  }
  table_->resizeColumnsToContents();
  table_->setReasons({});  // each row has figures of its own: none is folded
  draw();
}

void OverlayPanel::draw() {
  if (!viewport_) return;
  viewport_->setCheckHighlight({});
  if (!isVisible() || sequence_ < 0) {
    viewport_->setOverlayShapes({});
    return;
  }
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> shapes;
  const auto& d = window_->modeler().document();
  // The limit surfaces and the 延焼 bands, half transparent, in their own colours (as 高さ制限の確認 and the 延焼 panel).
  for (const auto& s : overlay_.surfaces)
    if (!s.shape.IsNull()) shapes.emplace_back(s.shape, occ(s.rgb));
  for (const auto& i : overlay_.items) {
    const Quantity_Color color = occ(doc::overlayColor(i.grade));
    for (const auto& shape : i.shapes) shapes.emplace_back(shape, color);
    for (const auto& id : i.targets)
      if (d.find(id)) shapes.emplace_back(d.worldShape(id), color);
    for (const auto& l : i.lines)
      if (l[0].Distance(l[1]) > 1.0) shapes.emplace_back(BRepBuilderAPI_MakeEdge(l[0], l[1]).Edge(), color);
    for (const auto& area : i.areas) {
      BRepBuilderAPI_MakePolygon polygon;
      for (const gp_Pnt& p : area) polygon.Add(p);
      polygon.Close();
      if (!polygon.IsDone()) continue;
      BRepBuilderAPI_MakeFace face(polygon.Wire(), true);
      if (face.IsDone()) shapes.emplace_back(face.Face(), color);
    }
  }
  viewport_->setOverlayShapes(shapes);
  light(table_->currentRow());  // the row chosen stays lit over the new colours
}

void OverlayPanel::light(int row) {
  if (!viewport_) return;
  if (row < 0 || row >= static_cast<int>(overlay_.items.size()) || sequence_ < 0) {
    viewport_->setCheckHighlight({});
    return;
  }
  // As a check's row lights its members (lane nobori2): in a strong colour of its own, so a white (余裕あり) one shows.
  const auto& i = overlay_.items[static_cast<std::size_t>(row)];
  const Quantity_Color lit = meaningShape(Meaning::Guide);
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> shapes;
  const auto& d = window_->modeler().document();
  for (const auto& id : i.targets)
    if (d.find(id)) shapes.emplace_back(d.worldShape(id), lit);
  for (const auto& shape : i.shapes) shapes.emplace_back(shape, lit);
  for (const auto& l : i.lines)
    if (l[0].Distance(l[1]) > 1.0) shapes.emplace_back(BRepBuilderAPI_MakeEdge(l[0], l[1]).Edge(), lit);
  for (const auto& area : i.areas) {
    BRepBuilderAPI_MakePolygon polygon;
    for (const gp_Pnt& p : area) polygon.Add(p);
    polygon.Close();
    if (polygon.IsDone()) shapes.emplace_back(polygon.Wire(), lit);
  }
  viewport_->setCheckHighlight(shapes);
}
}  // namespace sbr::app
