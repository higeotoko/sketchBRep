// Lane light1 (docs/lanes/light1.md §2–3): the 照明・電気 button beside 設備 (the kinds, a room's proposal, a light joined to
// its switches, the sheets in the set) and the panel that shows a room's proposal: rows to tick and change, outlined on
// the view, put with 「置く」 in one undo step or left with 「やめる」.
#include <QActionGroup>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <memory>
#include <set>

#include "LightTool.h"
#include "MainWindow.h"
#include "NumberFields.h"
#include "PanelDock.h"
#include "RightColumn.h"
#include "PropertiesPanel.h"
#include "Viewport.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Lighting.h"

namespace sbr::app {
namespace {
const QString kDock = QStringLiteral("roomDevicesDock");
enum Column { kKind, kPurpose, kCount, kHeight, kBasis };
struct Shown {
  doc::RoomDeviceProposal proposal;
  std::set<std::string> edited;
  long long revision = 0;
};
}  // namespace

LightTool* MainWindow::lightTool() const { return lightTool_.get(); }

void MainWindow::addLightToolbarButton(QToolBar* bar) {
  auto* button = new QToolButton(bar);
  button->setObjectName(QStringLiteral("architectureLighting"));
  button->setText(tr("照明・電気"));
  button->setToolButtonStyle(Qt::ToolButtonTextOnly);
  button->setPopupMode(QToolButton::InstantPopup);
  button->setToolTip(tr("照明・電気：照明・スイッチ・コンセント・エアコンを置きます（電灯・コンセント図に出ます。申請図には出ません）。"
                        "室を選んで案から始めるか、種類を選んでクリック・ドラッグで置きます"));
  auto* menu = new QMenu(button);
  menu->setObjectName(QStringLiteral("lightingMenu"));
  const auto choose = [this](const std::string& kind) {
    lightTool_->setKind(kind);
    activateTool(ToolId::Light);
  };
  menu->addAction(tr("室に合わせて置く（案を出す）"), this, [choose] { choose({}); })->setObjectName(QStringLiteral("lightRoomProposalAction"));
  auto* house = menu->addAction(tr("家の全部の室に案を置く…"), this, [this] { showHouseDevicesPanel(); });
  house->setObjectName(QStringLiteral("lightHouseProposalAction"));
  house->setToolTip(tr("室の種類と広さから、どの室にも照明・スイッチ・コンセントの案を出します。置いた物には「案」の印が付き、図にも（案）と出ます"));
  std::string group;
  for (const doc::LightDeviceKind& k : doc::lightDeviceKinds()) {
    if (k.place == "site") {  // lane exterior3: last in the list
      if (group != k.place) menu->addSection(tr("外（門まわり・庭）"));
      group = k.place;
    } else if (k.group != group)
      menu->addSection(k.group == "light" ? tr("照明") : k.group == "switch" ? tr("スイッチ") : k.group == "outlet" ? tr("コンセント") : k.group == "air" ? tr("エアコン") : tr("インターホン・リモコン"));
    if (k.place != "site") group = k.group;
    const std::string kind = k.key;
    menu->addAction(QString::fromStdString(k.label), this, [choose, kind] { choose(kind); })
        ->setObjectName(QStringLiteral("lightKind_") + QString::fromStdString(kind));
  }
  menu->addSection(tr("つながり・図面"));
  auto* link = menu->addAction(tr("選んだ照明とスイッチをつなぐ"), this, [this] { linkSelectedLights(); });
  link->setObjectName(QStringLiteral("lightLinkAction"));
  auto* circuits = menu->addAction(tr("分電盤の回路…"), this, [this] { showCircuitsPanel(); });  // lane refcompare5
  circuits->setObjectName(QStringLiteral("lightCircuitsAction"));
  circuits->setToolTip(tr("照明・コンセントをどの回路につなぐか。実施図の電灯・コンセント図に番号、分電盤の回路表に一覧が出ます"));
  auto* confirm = menu->addAction(tr("選んだ器具の案を確かめた"), this, [this] { confirmLights(selection_); });
  confirm->setObjectName(QStringLiteral("lightConfirmAction"));
  auto* confirmAll = menu->addAction(tr("家の案を全部確かめた"), this, [this] {
    std::vector<doc::ObjectId> all;
    for (const doc::LightDevice& d : doc::lightDevicesIn(modeler_.document())) all.push_back(d.id);
    confirmLights(all);
  });
  confirmAll->setObjectName(QStringLiteral("lightConfirmAllAction"));
  auto* sheets = menu->addAction(tr("電灯・コンセント図を図面一式（全部）に入れる"));
  sheets->setObjectName(QStringLiteral("lightSheetsAction"));
  sheets->setCheckable(true);
  sheets->setToolTip(tr("図面一式の「全部」の最後に、階ごとの電灯・コンセント図と器具表を足します。提出用・保存用には入りません"));
  connect(sheets, &QAction::triggered, this, [this](bool on) {
    const Status ok = modeler_.setDrawingChoices({{"electrical_plans", on ? "on" : "off"}});
    if (!ok) reportError(QString::fromStdString(ok.message()));
    else setStatus(on ? tr("電灯・コンセント図を図面一式（全部）の最後に入れます（提出用・保存用には入りません）") : tr("電灯・コンセント図を図面一式から外しました"));
  });
  connect(menu, &QMenu::aboutToShow, this, [this, sheets, link, confirm, confirmAll] {
    sheets->setChecked(doc::drawingChoices(modeler_.document()).electricalPlans == "on");
    bool light = false, proposed = false, any = false;
    for (const doc::LightDevice& d : doc::lightDevicesIn(modeler_.document()))
      if (std::find(selection_.begin(), selection_.end(), d.id) != selection_.end() && doc::lightDeviceKind(d.kind)->group == "light") light = true;
    for (const doc::LightDevice& d : doc::lightDevicesIn(modeler_.document())) {
      any = any || d.proposed;
      proposed = proposed || (d.proposed && std::find(selection_.begin(), selection_.end(), d.id) != selection_.end());
    }
    confirm->setEnabled(proposed);
    confirmAll->setEnabled(any);
    link->setEnabled(light);
  });
  button->setMenu(menu);
  bar->addWidget(button);

  lightTool_->setOnProposal([this](const doc::RoomDeviceProposal& p) { showRoomDevicesPanel(p); });
  lightTool_->setOnLeft([this] {
    if (auto* dock = findChild<QDockWidget*>(kDock)) dock->hide();
  });
  connect(panel_, &PropertiesPanel::lightDeviceConfirmed, this,
          [this](const doc::ObjectId& id) { QTimer::singleShot(0, this, [this, id] { confirmLights({id}); }); });
  connect(panel_, &PropertiesPanel::lightDeviceCircuitEdited, this, [this](const doc::ObjectId& id, const QString& circuit, const QString& use) {
    QTimer::singleShot(0, this, [this, id, circuit, use] {  // lane refcompare5
      doc::LightDeviceInput in;
      in.circuit = circuit.toStdString();
      in.use = use.toStdString();
      if (const Status s = doc::changeLightDevice(modeler_, id, in); !s) reportError(tr("変えられません: %1").arg(QString::fromStdString(s.message())));
      else setStatus(tr("用途・回路を変えました（Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::lightDeviceEdited, this,
          [this](const doc::ObjectId& id, double height, int count, bool earth, bool weatherproof, const QString& product, const QString& note) {
            QTimer::singleShot(0, this, [=] {
              const doc::LightModel model = doc::lightModel(modeler_.document());
              for (const doc::LightDevice& d : doc::lightDevicesIn(modeler_.document())) {
                if (d.id != id) continue;
                doc::LightDeviceInput in;
                const doc::LightDeviceKind* kind = doc::lightDeviceKind(d.kind);
                if ((kind->place == "wall" || kind->place == "site") && std::abs(height - model.heightOf(d)) > 0.05)
                  in.position = gp_Pnt(d.position.X(), d.position.Y(), d.position.Z() + height - model.heightOf(d)), in.guide = false;
                if (count != d.count) in.count = count, in.guide = false;
                if (d.proposed && in.guide) in.proposed = false;  // lane refcompare4: the person's own height or number
                if (earth != d.earth) in.earth = earth;
                if (weatherproof != d.weatherproof) in.weatherproof = weatherproof;
                if (product.toStdString() != d.product) in.product = product.toStdString();
                if (note.toStdString() != d.note) in.note = note.toStdString();
                const Status s = doc::changeLightDevice(modeler_, id, in);
                if (!s) reportError(tr("変えられません: %1").arg(QString::fromStdString(s.message())));
                else setStatus(tr("%1 を変えました（Ctrl+Z で戻せます）").arg(QString::fromStdString(kind->label)));
              }
              refreshPanels();
            });
          });
}

void MainWindow::confirmLights(const std::vector<doc::ObjectId>& ids) {
  const auto n = doc::confirmLightDevices(modeler_, ids);
  if (!n) {
    reportError(QString::fromStdString(n.error()));
    return;
  }
  const int left = doc::proposedLightDevices(modeler_.document());
  setStatus(left > 0 ? tr("%1 個を確かめた物にしました（案のままは、あと %2 個）").arg(n.value()).arg(left)
                     : tr("%1 個を確かめた物にしました（案のままの器具はもうありません）").arg(n.value()));
  refreshPanels();
}

void MainWindow::showHouseDevicesPanel() {
  if (auto* old = findChild<QDockWidget*>(kDock)) {
    old->setObjectName(QString());
    old->hide();
    old->deleteLater();
  }
  auto proposals = std::make_shared<std::vector<doc::RoomDeviceProposal>>(doc::proposeHouseDevices(modeler_.document()));
  if (proposals->empty()) {
    reportError(tr("案のある室がありません（室が無いか、もう器具が置いてあります）"));
    return;
  }
  auto* dock = new PanelDock(tr("家の全部の室に案を置く"), this);
  dock->setObjectName(kDock);
  dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable | QDockWidget::DockWidgetClosable);
  auto* panel = new QWidget(dock);
  auto* layout = new QVBoxLayout(panel);
  auto* title = new QLabel(tr("室の種類と広さからの<b>案</b>です。印を付けた室に「案として置く」。置いた物には「案」の印が付き、図の室名にも（案）と出ます。"
                              "1 つずつ見て直し、よければ「確かめた」で印を外します。数と高さは目安です（決まりではありません）"), panel);
  title->setObjectName(QStringLiteral("houseDevicesTitle"));
  title->setWordWrap(true);
  layout->addWidget(title);
  auto* table = new QTableWidget(static_cast<int>(proposals->size()), 5, panel);
  table->setObjectName(QStringLiteral("houseDevicesTable"));
  table->setHorizontalHeaderLabels({tr("室"), tr("照明"), tr("スイッチ"), tr("コンセントなど"), tr("エアコン")});
  table->verticalHeader()->hide();
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  const doc::LightModel rooms = doc::lightModel(modeler_.document());
  for (int i = 0; i < table->rowCount(); ++i) {
    const doc::RoomDeviceProposal& p = (*proposals)[static_cast<std::size_t>(i)];
    int n[4] = {0, 0, 0, 0};
    for (const doc::RoomDeviceRow& r : p.rows) {
      if (!r.on) continue;
      const std::string& group = doc::lightDeviceKind(r.kind)->group;
      ++n[group == "light" ? 0 : group == "switch" ? 1 : group == "air" ? 3 : 2];
    }
    std::string level;
    for (const doc::LightRoom& r : rooms.rooms)
      if (r.id == p.room) level = r.level;
    auto* name = new QTableWidgetItem(QString::fromStdString(level.empty() ? p.name : level + " " + p.name));
    name->setFlags((name->flags() | Qt::ItemIsUserCheckable) & ~Qt::ItemIsEditable);
    name->setCheckState(Qt::Checked);
    table->setItem(i, 0, name);
    for (int k = 0; k < 4; ++k) {
      auto* item = new QTableWidgetItem(QString::number(n[k]));
      item->setFlags(item->flags() & ~Qt::ItemIsEditable);
      table->setItem(i, k + 1, item);
    }
  }
  table->resizeColumnsToContents();
  table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
  table->setMinimumHeight(200);
  layout->addWidget(table, 1);
  auto* buttons = new QHBoxLayout;
  auto* apply = new QPushButton(tr("案として置く"), panel);
  apply->setObjectName(QStringLiteral("houseDevicesApply"));
  auto* leave = new QPushButton(tr("やめる"), panel);
  leave->setObjectName(QStringLiteral("houseDevicesCancel"));
  buttons->addWidget(apply);
  buttons->addWidget(leave);
  buttons->addStretch(1);
  layout->addLayout(buttons);
  dock->setWidget(panel);
  rightColumn_->add(dock, tr("器具の案"), 80, RightColumn::Role::Work);  // lane uilayout1
  const auto outline = [this, proposals, table, apply] {
    std::vector<doc::RoomDeviceRow> rows;
    int chosen = 0;
    for (int i = 0; i < table->rowCount(); ++i) {
      if (table->item(i, 0)->checkState() != Qt::Checked) continue;
      ++chosen;
      const auto& p = (*proposals)[static_cast<std::size_t>(i)];
      rows.insert(rows.end(), p.rows.begin(), p.rows.end());
    }
    viewport_->setPreview(LightTool::outlineOf(rows), false, true);
    apply->setText(tr("案として置く（%1 室）").arg(chosen));
    apply->setEnabled(chosen > 0);
  };
  connect(table, &QTableWidget::itemChanged, panel, [outline](QTableWidgetItem*) { outline(); });
  connect(leave, &QPushButton::clicked, panel, [this, dock] {
    viewport_->clearPreview();
    dock->hide();
    setStatus(tr("案をやめました（何も置いていません）"));
  });
  connect(apply, &QPushButton::clicked, panel, [this, dock, proposals, table] {
    std::vector<doc::ObjectId> chosen;
    for (int i = 0; i < table->rowCount(); ++i)
      if (table->item(i, 0)->checkState() == Qt::Checked) chosen.push_back((*proposals)[static_cast<std::size_t>(i)].room);
    const auto ids = doc::applyHouseDevices(modeler_, chosen);
    if (!ids) {
      reportError(QString::fromStdString(ids.error()));
      return;
    }
    viewport_->clearPreview();
    dock->hide();
    setSelection({});
    setStatus(tr("%1 個を案として置きました（Ctrl+Z で全部戻せます）。1 つずつ見て、よければ「確かめた」で案の印を外します").arg(ids.value().size()));
    refreshPanels();
  });
  connect(dock, &QDockWidget::visibilityChanged, panel, [this, dock](bool visible) {
    if (!visible && dock->isHidden()) viewport_->clearPreview();
  });
  outline();
  rightColumn_->open(dock);
  setStatus(tr("%1 室の案を図に重ねました（まだ置いていません）。右のパネルで選んで「案として置く」").arg(proposals->size()));
}

void MainWindow::linkSelectedLights() {
  std::vector<doc::ObjectId> lights, switches;
  for (const doc::LightDevice& d : doc::lightDevicesIn(modeler_.document())) {
    if (std::find(selection_.begin(), selection_.end(), d.id) == selection_.end()) continue;
    const std::string group = doc::lightDeviceKind(d.kind)->group;
    if (group == "light") lights.push_back(d.id);
    if (group == "switch") switches.push_back(d.id);
  }
  if (lights.empty()) {
    reportError(tr("照明と、それを点けるスイッチを（Ctrl を押しながら）選んでから、もう一度選びます"));
    return;
  }
  const Status ok = doc::setLightSwitches(modeler_, lights, switches);
  if (!ok) {
    reportError(QString::fromStdString(ok.message()));
    return;
  }
  const auto letters = doc::lightCircuitLetters(modeler_.document());
  const auto it = letters.find(lights.front());
  setStatus(switches.empty() ? tr("照明 %1 台のスイッチのつながりを外しました").arg(lights.size())
                             : tr("照明 %1 台とスイッチ %2 個をつなぎました（図の記号「%3」）").arg(lights.size()).arg(switches.size())
                                   .arg(it == letters.end() ? QString() : QString::fromStdString(it->second)));
  refreshPanels();
}

void MainWindow::showRoomDevicesPanel(const doc::RoomDeviceProposal& proposal) {
  if (auto* old = findChild<QDockWidget*>(kDock)) {  // the one of the room before
    old->setObjectName(QString());
    old->hide();
    old->deleteLater();
  }
  auto shown = std::make_shared<Shown>();
  shown->proposal = proposal;
  shown->revision = modeler_.history().revision();
  auto* dock = new PanelDock(tr("室に合わせて置く"), this);
  dock->setObjectName(kDock);
  dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable | QDockWidget::DockWidgetClosable);
  auto* panel = new QWidget(dock);
  auto* layout = new QVBoxLayout(panel);
  auto* title = new QLabel(tr("<b>%1</b>（%2 ㎡）の案：要る物に印を付けて「置く」。数・高さはそのまま書き直せます")
                               .arg(QString::fromStdString(proposal.name).toHtmlEscaped()).arg(proposal.areaM2, 0, 'f', 1), panel);
  title->setObjectName(QStringLiteral("roomDevicesTitle"));
  title->setWordWrap(true);
  layout->addWidget(title);
  auto* table = new QTableWidget(static_cast<int>(proposal.rows.size()), 5, panel);
  table->setObjectName(QStringLiteral("roomDevicesTable"));
  table->setHorizontalHeaderLabels({tr("種類"), tr("何に"), tr("数"), tr("高さ"), tr("目安の出どころ")});
  table->verticalHeader()->hide();
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  for (int i = 0; i < table->rowCount(); ++i) {
    const doc::RoomDeviceRow& r = proposal.rows[static_cast<std::size_t>(i)];
    const doc::LightDeviceKind* kind = doc::lightDeviceKind(r.kind);
    const bool counted = kind->group == "outlet" || kind->group == "switch";
    QString label = QString::fromStdString(kind->label);
    if (r.earth) label += tr("（アース付き）");
    const auto put = [&](int column, const QString& text, bool editable) {
      auto* item = new QTableWidgetItem(text);
      item->setFlags(editable ? item->flags() | Qt::ItemIsEditable : item->flags() & ~Qt::ItemIsEditable);
      item->setToolTip(text);
      table->setItem(i, column, item);
      return item;
    };
    auto* first = put(kKind, label, false);
    first->setFlags(first->flags() | Qt::ItemIsUserCheckable);
    first->setCheckState(r.on ? Qt::Checked : Qt::Unchecked);
    put(kPurpose, QString::fromStdString(r.purpose), false);
    put(kCount, QString::number(r.count), counted);
    put(kHeight, kind->place == "wall" ? QString::number(std::lround(r.height)) : kind->place == "ceiling" ? tr("天井") : kind->place == "floor" ? tr("床") : tr("地面"), kind->place == "wall");
    put(kBasis, QString::fromStdString(r.basis), false);
  }
  table->resizeColumnsToContents();
  table->setColumnWidth(kKind, std::min(table->columnWidth(kKind), 190));
  table->horizontalHeader()->setSectionResizeMode(kBasis, QHeaderView::Stretch);
  table->setWordWrap(false);
  table->setMinimumHeight(200);
  layout->addWidget(table, 1);
  QString notes;
  for (const std::string& n : proposal.notes) notes += (notes.isEmpty() ? "" : "\n") + QStringLiteral("・") + QString::fromStdString(n);
  auto* said = new QLabel(notes, panel);
  said->setObjectName(QStringLiteral("roomDevicesNotes"));
  said->setWordWrap(true);
  layout->addWidget(said);
  auto* buttons = new QHBoxLayout;
  auto* apply = new QPushButton(tr("置く"), panel);
  apply->setObjectName(QStringLiteral("roomDevicesApply"));
  auto* leave = new QPushButton(tr("やめる"), panel);
  leave->setObjectName(QStringLiteral("roomDevicesCancel"));
  buttons->addWidget(apply);
  buttons->addWidget(leave);
  buttons->addStretch(1);
  layout->addLayout(buttons);
  dock->setWidget(panel);
  rightColumn_->add(dock, tr("器具の案"), 80, RightColumn::Role::Work);  // lane uilayout1

  const auto outline = [this, shown, apply] {
    viewport_->setPreview(LightTool::outlineOf(shown->proposal.rows), false, true);
    const auto n = std::count_if(shown->proposal.rows.begin(), shown->proposal.rows.end(), [](const auto& r) { return r.on; });
    apply->setText(tr("置く（%1）").arg(n));
    apply->setEnabled(n > 0);
  };
  connect(table, &QTableWidget::itemChanged, panel, [this, shown, table, outline](QTableWidgetItem* item) {
    const auto row = static_cast<std::size_t>(item->row());
    if (row >= shown->proposal.rows.size()) return;
    doc::RoomDeviceRow& r = shown->proposal.rows[row];
    const auto put = [&](double value) {
      const QSignalBlocker quiet(table);
      item->setText(QString::number(std::lround(value)));
    };
    if (item->column() == kKind) {
      r.on = item->checkState() == Qt::Checked;
    } else if (item->column() == kCount) {
      const auto n = numberFromText(item->text());
      if (!n || *n < 1 || *n > 10) reportError(tr("数は 1〜10 です"));
      else if (std::lround(*n) != r.count) r.count = static_cast<int>(std::lround(*n)), shown->edited.insert(r.key);
      put(r.count);
    } else if (item->column() == kHeight && doc::lightDeviceKind(r.kind)->place == "wall") {
      const auto h = lengthFromText(item->text());
      if (!h || *h < 0 || *h > 10000) reportError(tr("高さは床からの mm です（例：1100）"));
      else if (std::abs(*h - r.height) > 0.5) doc::setRowHeight(r, *h), shown->edited.insert(r.key);
      put(r.height);
    }
    outline();
  });
  connect(leave, &QPushButton::clicked, panel, [this, dock] {
    viewport_->clearPreview();
    dock->hide();
    setStatus(tr("案をやめました（何も置いていません）。別の室をクリックすると、その室の案を出します"));
  });
  connect(apply, &QPushButton::clicked, panel, [this, dock, shown] {
    if (modeler_.history().revision() != shown->revision) {  // a wall may have moved since
      const auto again = doc::proposeRoomDevices(modeler_.document(), shown->proposal.room);
      if (!again) {
        reportError(QString::fromStdString(again.error()));
        dock->hide();
        return;
      }
      QTimer::singleShot(0, this, [this, p = again.value()] {
        showRoomDevicesPanel(p);
        setStatus(tr("案を出した後でモデルが変わったので、案を作り直しました。もう一度確かめて「置く」を押します"));
      });
      return;
    }
    const auto ids = doc::applyRoomDevices(modeler_, shown->proposal, shown->edited);
    if (!ids) {
      reportError(QString::fromStdString(ids.error()));
      return;
    }
    viewport_->clearPreview();
    dock->hide();
    setSelection(ids.value());
    setStatus(tr("%1 に %2 個置きました（Ctrl+Z で全部戻せます）。続けて別の室をクリックできます")
                  .arg(QString::fromStdString(shown->proposal.name)).arg(ids.value().size()));
    refreshPanels();
  });
  connect(dock, &QDockWidget::visibilityChanged, panel, [this, dock](bool visible) {
    if (!visible && dock->isHidden()) viewport_->clearPreview();
  });
  outline();
  rightColumn_->open(dock);
  setStatus(proposal.rows.empty() ? tr("%1：案はありません").arg(QString::fromStdString(proposal.name))
                                  : tr("%1 の案を図に重ねました（まだ置いていません）。右のパネルで選んで「置く」").arg(QString::fromStdString(proposal.name)));
}

}  // namespace sbr::app
