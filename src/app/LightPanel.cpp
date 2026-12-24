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
  std::string group;
  for (const doc::LightDeviceKind& k : doc::lightDeviceKinds()) {
    if (k.group != group)
      menu->addSection(k.group == "light" ? tr("照明") : k.group == "switch" ? tr("スイッチ") : k.group == "outlet" ? tr("コンセント") : tr("エアコン"));
    group = k.group;
    const std::string kind = k.key;
    menu->addAction(QString::fromStdString(k.label), this, [choose, kind] { choose(kind); })
        ->setObjectName(QStringLiteral("lightKind_") + QString::fromStdString(kind));
  }
  menu->addSection(tr("つながり・図面"));
  auto* link = menu->addAction(tr("選んだ照明とスイッチをつなぐ"), this, [this] { linkSelectedLights(); });
  link->setObjectName(QStringLiteral("lightLinkAction"));
  auto* sheets = menu->addAction(tr("電灯・コンセント図を図面一式（全部）に入れる"));
  sheets->setObjectName(QStringLiteral("lightSheetsAction"));
  sheets->setCheckable(true);
  sheets->setToolTip(tr("図面一式の「全部」の最後に、階ごとの電灯・コンセント図と器具表を足します。提出用・保存用には入りません"));
  connect(sheets, &QAction::triggered, this, [this](bool on) {
    const Status ok = modeler_.setDrawingChoices({{"electrical_plans", on ? "on" : "off"}});
    if (!ok) reportError(QString::fromStdString(ok.message()));
    else setStatus(on ? tr("電灯・コンセント図を図面一式（全部）の最後に入れます（提出用・保存用には入りません）") : tr("電灯・コンセント図を図面一式から外しました"));
  });
  connect(menu, &QMenu::aboutToShow, this, [this, sheets, link] {
    sheets->setChecked(doc::drawingChoices(modeler_.document()).electricalPlans == "on");
    bool light = false;
    for (const doc::LightDevice& d : doc::lightDevicesIn(modeler_.document()))
      if (std::find(selection_.begin(), selection_.end(), d.id) != selection_.end() && doc::lightDeviceKind(d.kind)->group == "light") light = true;
    link->setEnabled(light);
  });
  button->setMenu(menu);
  bar->addWidget(button);

  lightTool_->setOnProposal([this](const doc::RoomDeviceProposal& p) { showRoomDevicesPanel(p); });
  lightTool_->setOnLeft([this] {
    if (auto* dock = findChild<QDockWidget*>(kDock)) dock->hide();
  });
  connect(panel_, &PropertiesPanel::lightDeviceEdited, this,
          [this](const doc::ObjectId& id, double height, int count, bool earth, bool weatherproof, const QString& product, const QString& note) {
            QTimer::singleShot(0, this, [=] {
              const doc::LightModel model = doc::lightModel(modeler_.document());
              for (const doc::LightDevice& d : doc::lightDevicesIn(modeler_.document())) {
                if (d.id != id) continue;
                doc::LightDeviceInput in;
                const doc::LightDeviceKind* kind = doc::lightDeviceKind(d.kind);
                if (kind->place == "wall" && std::abs(height - model.heightOf(d)) > 0.05)
                  in.position = gp_Pnt(d.position.X(), d.position.Y(), d.position.Z() + height - model.heightOf(d)), in.guide = false;
                if (count != d.count) in.count = count, in.guide = false;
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
    put(kHeight, kind->place == "wall" ? QString::number(std::lround(r.height)) : kind->place == "ceiling" ? tr("天井") : tr("地面"), kind->place == "wall");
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
  addDockWidget(Qt::RightDockWidgetArea, dock);
  dock->setFloating(false);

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
  dock->show();
  dock->raise();
  resizeDocks({dock}, {460}, Qt::Vertical);  // most rows seen at once, and their 目安
  resizeDocks({dock}, {560}, Qt::Horizontal);
  setStatus(proposal.rows.empty() ? tr("%1：案はありません").arg(QString::fromStdString(proposal.name))
                                  : tr("%1 の案を図に重ねました（まだ置いていません）。右のパネルで選んで「置く」").arg(QString::fromStdString(proposal.name)));
}

}  // namespace sbr::app
