// Lane pile3 (docs/lanes/pile3.md): the piles (基礎ぐい) of a foundation plan on screen. A panel beside the view
// (ツール › 基礎 › 杭（基礎ぐい）, the 杭 row of the foundation dialog, the right-click menu on a foundation or a pile):
// 配置 (the list of piles, typed places and lengths, the tool that puts / moves / takes them away on the view, the
// candidates), 仕様 (every field of piles::specFields, 未入力 where not given) and 照合 (the rows foundation_piles gives).
// Every change is one Modeler::setFoundationPiles, the AI's set_foundation_piles: one undo step.
#include <QCheckBox>
#include <QComboBox>
#include <QDockWidget>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QToolBar>
#include <QActionGroup>
#include <QVBoxLayout>
#include <cmath>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "PanelDock.h"
#include "PileTool.h"
#include "Viewport.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/FoundationPiles.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;
const QString kDock = QStringLiteral("foundationPilesDock");
// The foundation plans of the document: id, name.
std::vector<std::pair<doc::ObjectId, std::string>> foundationPlans(const doc::Document& d) {
  std::vector<std::pair<doc::ObjectId, std::string>> out;
  for (const doc::Object& o : d.objects())
    if (o.attributes.count("foundation_plan")) out.emplace_back(o.id, o.name);
  return out;
}
// The plan a selection points at: a plan's root, or what is inside one (a pile, a stem).
doc::ObjectId planOf(const doc::Document& d, const doc::ObjectId& id) {
  for (const doc::Object* o = d.find(id); o; o = o->parent.empty() ? nullptr : d.find(o->parent))
    if (o->attributes.count("foundation_plan")) return o->id;
  return {};
}
QString number(double v) {
  return std::abs(v - std::round(v)) < 1e-6 ? QString::number(std::llround(v)) : QString::number(v, 'f', 1);
}
QString valueText(const json& v) {
  if (v.is_string()) return QString::fromStdString(v.get<std::string>());
  if (v.is_number()) return number(v.get<double>());
  if (v.is_null()) return QString();
  return QString::fromStdString(v.dump());
}
QString unitOf(const std::string& type) {
  if (type == "mm") return QStringLiteral("mm");
  if (type == "kn") return QStringLiteral("kN/本");
  if (type == "int") return QStringLiteral("本・個");
  return {};
}
QColor stateColor(const std::string& state) {
  if (state == "要確認") return QColor(200, 90, 0);
  if (state == "未入力" || state == "未評価") return QColor(120, 120, 120);
  if (state == "一致" || state == "入力済み") return QColor(20, 120, 50);
  return {};
}
}  // namespace

PileTool* MainWindow::pileTool() const { return pileTool_.get(); }

QString MainWindow::pileSummary(const doc::ObjectId& plan) const {
  const auto read = construction::foundationPiles(modeler_.document(), json{{"foundation", plan}}.dump());
  if (!read) return tr("杭：読めません");
  const json entry = json::parse(*read).at("plans").at(0);
  const std::size_t count = entry.at("piles").size();
  if (count == 0 && entry.at("spec").empty()) return tr("杭なし（杭の画面で置けます）");
  QString text = tr("杭 %1 本").arg(count);
  if (entry.at("count_spec").is_number()) text += tr("（図書 %1 本）").arg(entry.at("count_spec").get<int>());
  if (entry.at("spec").contains("pipe_d")) text += tr("・鋼管 φ%1").arg(number(entry.at("spec").at("pipe_d").get<double>()));
  return text;
}

void MainWindow::addPileMenuActions(QMenu* menu, const doc::Object* single) {
  if (!single) return;
  const doc::ObjectId plan = planOf(modeler_.document(), single->id);
  if (plan.empty()) return;
  menu->addAction(tr("杭（基礎ぐい）を置く・直す..."), this, [this, plan] {
        showFoundationPilesPanel(plan);
        startPilePlacing(plan);
      })
      ->setObjectName(QStringLiteral("contextFoundationPilesAction"));
  menu->addSeparator();
}

bool MainWindow::deleteChosenPile() {
  return active_ && active_ == pileTool_.get() && pileTool_->removeChosen();
}

void MainWindow::startPilePlacing(const doc::ObjectId& plan) {
  if (!plan.empty()) pileTool_->setPlan(plan);
  activateTool(ToolId::Pile);
}

// Lane ifix (pile3 の聞く事 5, 直感操作が第一): a 杭 button on the architecture toolbar beside 塀: the panel and the tool in
// one press (as ツール › 基礎 › 杭), checked while the tool is on.
void MainWindow::addPileToolbarButton(QToolBar* bar) {
  auto* pile = new QAction(tr("杭"), this);
  pile->setObjectName(QStringLiteral("architecturePileAction"));
  pile->setCheckable(true);
  pile->setToolTip(tr("杭（基礎ぐい）: 杭のパネルを開き、図でクリックして置く・ドラッグで動かす・Delete で消す。"
                      "薄い丸は立上りの角・交点の候補（通り芯の交点はパネルの切り替えで）"));
  connect(pile, &QAction::triggered, this, [this, pile] {
    showFoundationPilesPanel();  // without a plan: says to make one first
    if (foundationPlans(modeler_.document()).empty()) {
      pile->setChecked(false);
      activateTool(ToolId::Select);
      return;
    }
    startPilePlacing();
  });
  toolGroup_->addAction(pile);
  toolActions_[static_cast<int>(ToolId::Pile)] = pile;
  bar->addAction(pile);
}

void MainWindow::showFoundationPilesPanel(const doc::ObjectId& chosen) {
  const auto plans = foundationPlans(modeler_.document());
  if (plans.empty()) {
    reportError(tr("基礎の計画がありません。先に ツール › 基礎 で布基礎・べた基礎・独立基礎を作ってから杭を置きます"));
    return;
  }
  doc::ObjectId want = chosen;
  if (want.empty() && selection_.size() == 1) want = planOf(modeler_.document(), selection_.front());
  if (want.empty() && !pileTool_->plan().empty()) want = pileTool_->plan();
  if (auto* existing = findChild<QDockWidget*>(kDock)) {
    if (auto* box = existing->findChild<QComboBox*>(QStringLiteral("foundationPilesPlan")); box && !want.empty()) {
      const int i = box->findData(QString::fromStdString(want));
      if (i >= 0) box->setCurrentIndex(i);
    }
    existing->show();
    existing->raise();
    return;
  }
  auto* dock = new PanelDock(tr("杭（基礎ぐい）"), this);
  dock->setObjectName(kDock);
  dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable | QDockWidget::DockWidgetClosable);
  auto* panel = new QWidget(dock);
  auto* layout = new QVBoxLayout(panel);
  auto* planBox = new QComboBox(panel);
  planBox->setObjectName(QStringLiteral("foundationPilesPlan"));
  auto* top = new QFormLayout;
  top->addRow(tr("基礎計画"), planBox);
  layout->addLayout(top);
  auto* notice = new QLabel(tr("杭は入力の位置と値のまま描きます。支持力・支持層・杭頭の接合は照合していません（未評価）。"
                               "値は図書・設計者の値を入れ、分からない所は空（未入力）のままにします。"),
                            panel);
  notice->setWordWrap(true);
  layout->addWidget(notice);
  auto* count = new QLabel(panel);
  count->setObjectName(QStringLiteral("foundationPilesCount"));
  count->setWordWrap(true);
  layout->addWidget(count);
  auto* tabs = new QTabWidget(panel);
  tabs->setObjectName(QStringLiteral("foundationPilesTabs"));
  layout->addWidget(tabs, 1);

  // --- 配置 ---
  auto* placing = new QWidget(tabs);
  auto* placingLayout = new QVBoxLayout(placing);
  auto* toolRow = new QHBoxLayout;
  auto* place = new QPushButton(tr("図で置く・動かす"), placing);
  place->setObjectName(QStringLiteral("foundationPilesPlace"));
  place->setCheckable(true);
  place->setToolTip(tr("図でクリックして杭を置き、杭をドラッグで動かし、選んで Delete で消します。"
                       "近くの候補（立上りの角・交点、切り替えで通り芯の交点）や端点・中点・グリッドに吸い付きます"));
  auto* candidates = new QCheckBox(tr("候補を表示"), placing);
  candidates->setObjectName(QStringLiteral("foundationPilesCandidates"));
  candidates->setChecked(pileTool_->showCandidates());
  candidates->setToolTip(tr("薄い丸：杭を置くことの多い所（自動では置きません。間隔の決まりは持っていません）"));
  toolRow->addWidget(place);
  toolRow->addWidget(candidates);
  // Lane ifix (pile3 の聞く事 2): the grid's crossings as a second check (off at first: the stems' crossings only).
  auto* gridCandidates = new QCheckBox(tr("通り芯の交点も"), placing);
  gridCandidates->setObjectName(QStringLiteral("foundationPilesGridCandidates"));
  gridCandidates->setChecked(pileTool_->showGridCandidates());
  gridCandidates->setToolTip(tr("候補に通り芯の交点（基礎のコンクリートの上の所）も出します"));
  toolRow->addWidget(gridCandidates);
  toolRow->addStretch(1);
  placingLayout->addLayout(toolRow);
  auto* table = new QTableWidget(0, 7, placing);
  table->setObjectName(QStringLiteral("foundationPilesTable"));
  table->setHorizontalHeaderLabels({tr("番号"), tr("通り芯から"), tr("X mm"), tr("Y mm"), tr("長さ mm"), tr("上のコンクリート"), tr("形")});
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->horizontalHeader()->setStretchLastSection(true);
  table->setToolTip(tr("X・Y を書き換えると杭が動きます。長さを空にすると仕様の杭の長さになります"));
  table->setMinimumHeight(170);  // a few rows always seen, under the other panels too
  placingLayout->addWidget(table, 1);
  auto* addRow = new QHBoxLayout;
  auto* addX = new QLineEdit(placing);
  addX->setObjectName(QStringLiteral("foundationPilesAddX"));
  addX->setPlaceholderText(QStringLiteral("X mm"));
  auto* addY = new QLineEdit(placing);
  addY->setObjectName(QStringLiteral("foundationPilesAddY"));
  addY->setPlaceholderText(QStringLiteral("Y mm"));
  auto* add = new QPushButton(tr("座標で足す"), placing);
  add->setObjectName(QStringLiteral("foundationPilesAdd"));
  auto* remove = new QPushButton(tr("選んだ杭を消す"), placing);
  remove->setObjectName(QStringLiteral("foundationPilesRemove"));
  addRow->addWidget(addX);
  addRow->addWidget(addY);
  addRow->addWidget(add);
  addRow->addStretch(1);
  addRow->addWidget(remove);
  placingLayout->addLayout(addRow);
  auto* candidateText = new QLabel(placing);
  candidateText->setObjectName(QStringLiteral("foundationPilesCandidateText"));
  candidateText->setWordWrap(true);
  placingLayout->addWidget(candidateText);
  tabs->addTab(placing, tr("配置"));

  // --- 仕様 ---
  auto* specPage = new QWidget(tabs);
  auto* specLayout = new QVBoxLayout(specPage);
  auto* scroll = new QScrollArea(specPage);
  scroll->setWidgetResizable(true);
  auto* specForm = new QWidget(scroll);
  auto* form = new QFormLayout(specForm);
  struct Field {
    std::string key, type;
    QComboBox* choice = nullptr;
    QLineEdit* line = nullptr;
  };
  auto fields = std::make_shared<std::vector<Field>>();
  for (const auto& f : construction::piles::specFields()) {
    Field field{f.key, f.type};
    QWidget* widget = nullptr;
    if (field.type == "enum") {
      field.choice = new QComboBox(specForm);
      field.choice->addItem(tr("未入力"), QString());
      for (const auto& [code, label] : f.choices) field.choice->addItem(QString::fromStdString(label), QString::fromStdString(code));
      widget = field.choice;
    } else {
      field.line = new QLineEdit(specForm);
      field.line->setPlaceholderText(tr("未入力"));
      widget = field.line;
    }
    widget->setObjectName(QStringLiteral("pileSpec_") + QString::fromStdString(field.key));
    const QString unit = unitOf(field.type);
    form->addRow(QString::fromStdString(f.label) + (unit.isEmpty() ? QString() : QStringLiteral("（%1）").arg(unit)), widget);
    fields->push_back(field);
  }
  scroll->setWidget(specForm);
  specLayout->addWidget(scroll, 1);
  auto* specNote = new QLabel(tr("出典（図書の名前・番号）は、ほかの値を入れる時に必要です。空にした欄は「未入力」に戻ります。"), specPage);
  specNote->setWordWrap(true);
  specLayout->addWidget(specNote);
  auto* applySpec = new QPushButton(tr("仕様を適用"), specPage);
  applySpec->setObjectName(QStringLiteral("foundationPilesApplySpec"));
  specLayout->addWidget(applySpec);
  tabs->addTab(specPage, tr("仕様"));

  // --- 照合 ---
  auto* checkPage = new QWidget(tabs);
  auto* checkLayout = new QVBoxLayout(checkPage);
  auto* checks = new QTableWidget(0, 5, checkPage);
  checks->setObjectName(QStringLiteral("foundationPilesChecks"));
  checks->setHorizontalHeaderLabels({tr("項目"), tr("値"), tr("状態"), tr("根拠"), tr("注")});
  checks->setEditTriggers(QAbstractItemView::NoEditTriggers);
  checks->horizontalHeader()->setStretchLastSection(true);
  checkLayout->addWidget(checks, 1);
  auto* sources = new QLabel(checkPage);
  sources->setWordWrap(true);
  sources->setTextInteractionFlags(Qt::TextSelectableByMouse);
  checkLayout->addWidget(sources);
  tabs->addTab(checkPage, tr("照合"));

  // Lane handfix (handson-pre §3 の 5): in a scroll area. Squeezed under the other panels (175 %), the layout drew the
  // add-by-coordinates row over the table's rows; now the panel keeps its size and scrolls instead.
  auto* panelScroll = new QScrollArea(dock);
  panelScroll->setObjectName(QStringLiteral("foundationPilesScroll"));
  panelScroll->setWidgetResizable(true);
  panelScroll->setFrameShape(QFrame::NoFrame);
  panelScroll->setWidget(panel);
  dock->setWidget(panelScroll);
  addDockWidget(Qt::RightDockWidgetArea, dock);
  // Opened under the other panels on the right: given most of the height (the list and the tabs read at once).
  resizeDocks({dock}, {std::max(560, height() * 3 / 5)}, Qt::Vertical);

  // What the panel shows, read again from the model (after any change, an undo, the AI's).
  auto stored = std::make_shared<json>(json::array());  // inputs.piles.at as stored (each pile's own length kept)
  auto refresh = [=] {
    const doc::ObjectId plan = planBox->currentData().toString().toStdString();
    {
      const QSignalBlocker block(table);
      table->setRowCount(0);
    }
    checks->setRowCount(0);
    *stored = json::array();
    if (plan.empty() || !modeler_.document().find(plan)) {
      count->setText(tr("基礎の計画を選びます"));
      return;
    }
    if (pileTool_->plan() == plan && active_ == pileTool_.get()) pileTool_->reload();
    const auto read = construction::foundationPiles(
        modeler_.document(),
        json{{"foundation", plan}, {"candidates", true}, {"grid_candidates", pileTool_->showGridCandidates()}}.dump());
    if (!read) {
      count->setText(QString::fromStdString(read.error()));
      return;
    }
    const json all = json::parse(*read);
    const json entry = all.at("plans").at(0);
    const json manifest = json::parse(modeler_.document().find(plan)->attributes.at("foundation_plan"), nullptr, false);
    if (manifest.is_object() && manifest.contains("inputs") && manifest["inputs"].contains("piles"))
      *stored = manifest["inputs"]["piles"].value("at", json::array());
    // The count: the model's against the drawings'.
    const std::size_t n = entry.at("piles").size();
    QString text = tr("本数：モデル %1 本").arg(n);
    QString color;
    if (entry.at("count_spec").is_number()) {
      const auto spec = entry.at("count_spec").get<std::size_t>();
      text += tr("／図書 %1 本").arg(spec);
      if (spec == n) {
        text += tr("　一致");
        color = QStringLiteral("#147832");
      } else {
        text += tr("　要確認（%1 本違います。図書の本数か杭の数を確かめます）").arg(spec > n ? spec - n : n - spec);
        color = QStringLiteral("#c85a00");
      }
    } else {
      text += tr("／図書の本数：未入力（仕様のタブで入れると照合します）");
    }
    if (entry.at("total_length_mm").get<double>() > 0) text += tr("　長さの計 %1 m").arg(entry.at("total_length_mm").get<double>() / 1000.0, 0, 'f', 2);
    if (entry.at("length_unknown").get<int>() > 0) text += tr("（長さ未入力 %1 本）").arg(entry.at("length_unknown").get<int>());
    for (const auto& reason : entry.value("reasons", json::array())) text += QStringLiteral("\n") + QString::fromStdString(reason.get<std::string>());
    count->setText(text);
    count->setStyleSheet(color.isEmpty() ? QString() : QStringLiteral("color: %1; font-weight: bold;").arg(color));
    // The piles.
    {
      const QSignalBlocker block(table);
      const auto& list = entry.at("piles");
      table->setRowCount(static_cast<int>(list.size()));
      for (std::size_t i = 0; i < list.size(); ++i) {
        const json& p = list[i];
        const int row = static_cast<int>(i);
        auto cell = [&](int column, const QString& value, bool editable) {
          auto* item = new QTableWidgetItem(value);
          if (!editable) item->setFlags(item->flags() & ~Qt::ItemIsEditable);
          table->setItem(row, column, item);
          return item;
        };
        cell(0, QString::fromStdString(p.at("n").get<std::string>()), false);
        cell(1, QString::fromStdString(p.value("grid", std::string())), false);
        cell(2, number(p["at"][0].get<double>()), true);
        cell(3, number(p["at"][1].get<double>()), true);
        const bool own = i < stored->size() && (*stored)[i].is_object() && (*stored)[i].contains("length");
        auto* length = cell(4, own ? number((*stored)[i]["length"].get<double>()) : QString(), true);
        if (!own) length->setToolTip(p.at("length").is_number() ? tr("仕様の杭の長さ %1 mm").arg(number(p.at("length").get<double>()))
                                                                : tr("未入力（仕様の杭の長さも未入力）"));
        QStringList under;
        for (const auto& k : p.value("under", json::array())) {
          const std::string kind = k.get<std::string>();
          under << (kind == "foundation_stem" ? tr("立上り") : kind == "foundation_slab" ? tr("耐圧盤")
                    : kind == "foundation_footing" ? tr("底盤") : kind == "foundation_pad" ? tr("束石・独立基礎")
                    : kind == "foundation_edge_footing" ? tr("根入れ部") : kind == "foundation_ground_beam" ? tr("地中梁")
                    : kind == "foundation_step" ? tr("基礎の段差")  // lane refbuild6
                    : kind == "foundation_post_footing" ? tr("独立柱の基礎") : kind == "foundation_terrace" ? tr("テラス基礎")  // lane porch2
                    : QString::fromStdString(kind));
        }
        auto* over = cell(5, p.value("off_foundation", false) ? tr("無い（要確認）") : under.join(QStringLiteral("・")), false);
        if (p.value("off_foundation", false)) over->setForeground(QColor(200, 90, 0));
        cell(6, p.value("shape", false) ? tr("あり") : tr("未作成（径か長さが未入力）"), false);
      }
      table->resizeColumnsToContents();
      const int chosen = pileTool_->plan() == plan ? pileTool_->chosen() : -1;
      if (chosen >= 0 && chosen < table->rowCount()) table->selectRow(chosen);
    }
    const auto offered = entry.value("candidates", json::array());
    std::map<std::string, int> kinds;
    for (const auto& c : offered) ++kinds[c.at("why").get<std::string>()];
    QStringList parts;
    for (const auto& [why, k] : kinds) parts << QStringLiteral("%1 %2").arg(QString::fromStdString(why)).arg(k);
    candidateText->setText(offered.empty() ? tr("候補：なし（基礎の下で、まだ杭の無い立上りの角・交点がありません。通り芯の交点は「通り芯の交点も」で出します）")
                                           : tr("候補 %1 か所（%2）。図の薄い丸をクリックで置けます").arg(offered.size()).arg(parts.join(QStringLiteral("、"))));
    // The spec (codes as given; empty: 未入力).
    const json spec = entry.at("spec");
    for (const Field& f : *fields) {
      const QSignalBlocker blockChoice(f.choice), blockLine(f.line);
      if (f.choice) {
        const int i = spec.contains(f.key) ? f.choice->findData(QString::fromStdString(spec.at(f.key).get<std::string>())) : 0;
        f.choice->setCurrentIndex(std::max(0, i));
      } else {
        f.line->setText(spec.contains(f.key) ? valueText(spec.at(f.key)) : QString());
      }
    }
    // The rows to compare with the law.
    const auto& rows = entry.value("checks", json::array());
    checks->setRowCount(static_cast<int>(rows.size()));
    for (std::size_t i = 0; i < rows.size(); ++i) {
      const json& r = rows[i];
      int column = 0;
      for (const char* key : {"item", "value", "state", "basis", "note"}) {
        auto* item = new QTableWidgetItem(r.contains(key) ? valueText(r.at(key)) : QString());
        if (std::string(key) == "state") {
          const QColor c = stateColor(r.value("state", std::string()));
          if (c.isValid()) item->setForeground(c);
        }
        checks->setItem(static_cast<int>(i), column++, item);
      }
    }
    checks->resizeColumnsToContents();
    QStringList cited;
    for (const auto& s : all.value("sources", json::array()))
      cited << QStringLiteral("%1（%2）").arg(QString::fromStdString(s.value("name", std::string())), QString::fromStdString(s.value("version", std::string())));
    sources->setText(tr("出典：%1\n%2").arg(cited.join(QStringLiteral("、")), QString::fromStdString(all.value("notice", std::string()))));
  };
  // One change through the same core as set_foundation_piles: one undo step; refused: nothing changed, told.
  auto change = [=](json args, const QString& done) {
    const doc::ObjectId plan = planBox->currentData().toString().toStdString();
    if (plan.empty()) return false;
    args["foundation"] = plan;
    const auto result = modeler_.setFoundationPiles(args.dump());
    if (!result) {
      reportError(QString::fromStdString(result.error()));
      refresh();
      return false;
    }
    setStatus(done + tr("。Ctrl+Z で戻せます"));
    refresh();
    refreshPanels();
    return true;
  };

  {
    const QSignalBlocker block(planBox);
    for (const auto& [id, name] : plans) planBox->addItem(QString::fromStdString(name), QString::fromStdString(id));
    const int i = planBox->findData(QString::fromStdString(want));
    if (i >= 0) planBox->setCurrentIndex(i);
  }
  pileTool_->setPlan(planBox->currentData().toString().toStdString());
  connect(planBox, qOverload<int>(&QComboBox::currentIndexChanged), panel, [=] {
    pileTool_->setPlan(planBox->currentData().toString().toStdString());
    if (active_ == pileTool_.get()) pileTool_->activate();
    refresh();
  });
  connect(place, &QPushButton::toggled, panel, [=](bool on) {
    if (on && active_ != pileTool_.get()) startPilePlacing(planBox->currentData().toString().toStdString());
    if (!on && active_ == pileTool_.get()) activateTool(ToolId::Select);
  });
  place->setChecked(active_ == pileTool_.get());
  pileTool_->setOnActive([place = QPointer<QPushButton>(place)](bool on) {
    if (!place) return;
    const QSignalBlocker block(place);
    place->setChecked(on);
  });
  connect(candidates, &QCheckBox::toggled, panel, [this](bool on) { pileTool_->setShowCandidates(on); });
  connect(gridCandidates, &QCheckBox::toggled, panel, [=](bool on) {  // lane ifix
    pileTool_->setShowGridCandidates(on);
    refresh();
  });
  connect(table, &QTableWidget::itemSelectionChanged, panel, [=] {
    const auto rows = table->selectionModel()->selectedRows();
    pileTool_->choose(rows.isEmpty() ? -1 : rows.front().row());
  });
  pileTool_->setOnChosen([table = QPointer<QTableWidget>(table)](int index) {
    if (!table) return;
    const QSignalBlocker block(table);
    if (index < 0) table->clearSelection();
    else if (index < table->rowCount()) table->selectRow(index);
  });
  pileTool_->setOnChanged([this] { refreshPanels(); });
  connect(table, &QTableWidget::itemChanged, panel, [=](QTableWidgetItem* item) {
    const int row = item->row(), column = item->column();
    if (column < 2 || column > 4) return;
    auto value = [&](int c, bool* ok) { return table->item(row, c) ? table->item(row, c)->text().trimmed().toDouble(ok) : 0.0; };
    if (column == 2 || column == 3) {
      bool okX = false, okY = false;
      const double x = value(2, &okX), y = value(3, &okY);
      if (!okX || !okY) {
        reportError(tr("X・Y は mm の数で入れます"));
        refresh();
        return;
      }
      change({{"move", json::array({{{"n", row + 1}, {"to", {x, y}}}})}}, tr("杭 P%1 を (%2, %3) に動かしました").arg(row + 1).arg(number(x), number(y)));
      return;
    }
    // A pile's own length (empty: the spec's): the whole list again, each pile as stored.
    json at = *stored;
    if (row >= static_cast<int>(at.size())) return;
    const json point = at[static_cast<std::size_t>(row)].is_object() ? at[static_cast<std::size_t>(row)]["at"] : at[static_cast<std::size_t>(row)];
    const QString t = item->text().trimmed();
    if (t.isEmpty()) {
      at[static_cast<std::size_t>(row)] = point;
    } else {
      bool ok = false;
      const double length = t.toDouble(&ok);
      if (!ok || length <= 0) {
        reportError(tr("長さは mm の正の数で入れます（空にすると仕様の長さ）"));
        refresh();
        return;
      }
      at[static_cast<std::size_t>(row)] = {{"at", point}, {"length", length}};
    }
    change({{"at", at}}, tr("杭 P%1 の長さを直しました").arg(row + 1));
  });
  connect(add, &QPushButton::clicked, panel, [=] {
    bool okX = false, okY = false;
    const double x = addX->text().trimmed().toDouble(&okX), y = addY->text().trimmed().toDouble(&okY);
    if (!okX || !okY) {
      reportError(tr("足す杭の X・Y を mm の数で入れます"));
      return;
    }
    const int before = table->rowCount();
    if (change({{"add", json::array({{x, y}})}}, tr("杭 P%1 を (%2, %3) に置きました").arg(before + 1).arg(number(x), number(y)))) {
      addX->clear();
      addY->clear();
    }
  });
  connect(remove, &QPushButton::clicked, panel, [=] {
    const auto rows = table->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
      reportError(tr("消す杭を表か図で選びます"));
      return;
    }
    const int row = rows.front().row();
    pileTool_->choose(-1);
    change({{"remove", json::array({row + 1})}}, tr("杭 P%1 を消しました（後の杭の番号が 1 つずつ詰まります）").arg(row + 1));
  });
  connect(applySpec, &QPushButton::clicked, panel, [=] {
    json patch = json::object();
    for (const Field& f : *fields) {
      if (f.choice) {
        const QString code = f.choice->currentData().toString();
        patch[f.key] = code.isEmpty() ? json() : json(code.toStdString());
        continue;
      }
      const QString t = f.line->text().trimmed();
      if (t.isEmpty()) {
        patch[f.key] = nullptr;
        continue;
      }
      if (f.type == "text") {
        patch[f.key] = t.toStdString();
        continue;
      }
      bool ok = false;
      const double v = t.toDouble(&ok);
      if (!ok) {
        reportError(tr("「%1」は数で入れます: %2").arg(f.line->objectName().mid(9), t));
        return;
      }
      patch[f.key] = f.type == "int" ? json(std::llround(v)) : json(v);
    }
    change({{"spec", patch}}, tr("杭の仕様を入れました"));
  });
  // The model changed (an undo, the AI, another window): read again while the panel is shown.
  auto pending = std::make_shared<bool>(false);
  modeler_.document().addListener([this, guard = QPointer<QWidget>(panel), dock = QPointer<QDockWidget>(dock), refresh, pending, planBox] {
    if (!guard || !dock || !dock->isVisible() || *pending) return;
    *pending = true;
    QTimer::singleShot(0, guard, [this, guard, refresh, pending, planBox] {
      *pending = false;
      if (!guard) return;
      // Plans made or taken away.
      const auto now = foundationPlans(modeler_.document());
      bool same = static_cast<int>(now.size()) == planBox->count();
      for (std::size_t i = 0; same && i < now.size(); ++i) same = planBox->itemData(static_cast<int>(i)).toString().toStdString() == now[i].first;
      if (!same) {
        const QString was = planBox->currentData().toString();
        const QSignalBlocker block(planBox);
        planBox->clear();
        for (const auto& [id, name] : now) planBox->addItem(QString::fromStdString(name), QString::fromStdString(id));
        planBox->setCurrentIndex(std::max(0, planBox->findData(was)));
        pileTool_->setPlan(planBox->currentData().toString().toStdString());
      }
      refresh();
    });
  });
  connect(dock, &QDockWidget::visibilityChanged, panel, [refresh](bool visible) {
    if (visible) refresh();
  });
  dock->show();
  dock->raise();
  refresh();
}

}  // namespace sbr::app
