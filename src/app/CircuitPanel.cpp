// Lane refcompare5 (docs/lanes/refcompare5.md): the 分電盤's circuits (Switchboard.h) as a table beside the view: what is on
// each, its use, voltage and breaker to write in the cells, the selected lights and outlets put on one, and the start (案).
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>

#include "MainWindow.h"
#include "PanelDock.h"
#include "RightColumn.h"
#include "sbr/doc/Switchboard.h"

namespace sbr::app {
namespace {
const QString kDock = QStringLiteral("circuitsDock");
enum Column { kName, kWhat, kUse, kVoltage, kBreaker, kNote };
QString q(const std::string& s) { return QString::fromStdString(s); }
}  // namespace

void MainWindow::changeCircuits(const std::vector<doc::CircuitChange>& changes, const std::optional<std::string>& main,
                                const std::optional<std::string>& spare, const QString& said) {
  const Status ok = doc::changeSwitchboard(modeler_, changes, main, spare);
  if (!ok) reportError(q(ok.message()));
  else setStatus(said + tr("（Ctrl+Z で戻せます）"));
  QTimer::singleShot(0, this, [this] {  // not while a cell of it is still being left
    refreshPanels();
    // Lane uilayout1: behind another tab, it is read again when it comes to the front (it would have jumped in front).
    if (auto* dock = findChild<PanelDock*>(kDock); dock && dock->isVisible()) {
      if (dock->inFront()) showCircuitsPanel();
      else dock->setProperty("sbrStale", true);
    }
  });
}

void MainWindow::showCircuitsPanel() {
  auto* dock = findChild<PanelDock*>(kDock);
  if (!dock) {
    dock = new PanelDock(tr("分電盤の回路"), this);
    dock->setObjectName(kDock);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable | QDockWidget::DockWidgetClosable);
    rightColumn_->add(dock, tr("回路"), 70, RightColumn::Role::Work);  // lane uilayout1
    connect(dock, &QDockWidget::visibilityChanged, this, [this, dock](bool shown) {
      if (shown && dock->property("sbrStale").toBool()) QTimer::singleShot(0, this, [this] { showCircuitsPanel(); });
    });
  }
  const doc::SwitchboardInfo info = doc::switchboardOf(modeler_.document());
  auto* panel = new QWidget(dock);
  auto* layout = new QVBoxLayout(panel);
  int proposed = 0;
  for (const auto& r : info.rows) proposed += r.circuit.proposed;
  auto* title = new QLabel(info.rows.empty()
                               ? tr("回路はまだありません。<b>「案を作る」</b>で用途と階から分けるか、図で照明・コンセントを選んで「選んだ器具を新しい回路に」")
                               : tr("行を選ぶと、つながる器具が図で光ります。用途から右の欄はそのまま書き込めます。回路の決まっていない器具：<b>%1 個</b>").arg(info.without.size()), panel);
  title->setObjectName(QStringLiteral("circuitsTitle"));
  title->setWordWrap(true);
  layout->addWidget(title);
  auto* table = new QTableWidget(static_cast<int>(info.rows.size()), 6, panel);
  table->setObjectName(QStringLiteral("circuitsTable"));
  table->setHorizontalHeaderLabels({tr("回路"), tr("つながる器具"), tr("用途"), tr("電圧"), tr("ブレーカー"), tr("備考")});
  table->verticalHeader()->hide();
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  for (int i = 0; i < table->rowCount(); ++i) {
    const doc::CircuitRow& r = info.rows[static_cast<std::size_t>(i)];
    const auto put = [&](int column, const QString& text, bool editable) {
      auto* item = new QTableWidgetItem(text);
      if (!editable) item->setFlags(item->flags() & ~Qt::ItemIsEditable);
      else if (text.isEmpty()) item->setToolTip(tr("未入力"));
      table->setItem(i, column, item);
      return item;
    };
    put(kName, q(doc::circuitMark(r.circuit.name)) + (r.circuit.proposed ? tr("（案）") : QString()), false);
    QStringList rooms;
    for (const std::string& w : r.rooms) rooms << q(w);
    put(kWhat, q(r.what), false)->setToolTip(rooms.join(QStringLiteral("、")));
    put(kUse, q(r.circuit.use), true);
    put(kVoltage, q(r.circuit.voltage), true);
    put(kBreaker, q(r.circuit.breaker), true);
    put(kNote, q(r.circuit.note), true);
  }
  table->resizeColumnsToContents();
  table->horizontalHeader()->setSectionResizeMode(kUse, QHeaderView::Stretch);
  table->setMinimumHeight(200);
  layout->addWidget(table, 1);

  auto* row = new QHBoxLayout;
  const auto field = [&](const QString& label, const std::string& value, const char* name, const QString& hint) {
    auto* line = new QLineEdit(q(value), panel);
    line->setObjectName(QLatin1String(name));
    line->setPlaceholderText(hint);
    row->addWidget(new QLabel(label, panel));
    row->addWidget(line);
    return line;
  };
  auto* main = field(tr("主幹"), info.given.main, "circuitsMain", tr("未入力（例：60A）"));
  auto* spare = field(tr("予備回路"), info.given.spare, "circuitsSpare", tr("未入力（例：2）"));
  layout->addLayout(row);

  auto* buttons = new QHBoxLayout;
  const auto button = [&](const QString& text, const char* name) {
    auto* b = new QPushButton(text, panel);
    b->setObjectName(QLatin1String(name));
    buttons->addWidget(b);
    return b;
  };
  auto* fresh = button(tr("選んだ器具を新しい回路に"), "circuitsNew");
  auto* join = button(tr("選んだ器具をこの回路に"), "circuitsJoin");
  join->setToolTip(tr("表で回路の行を選び、図で照明・コンセントを選んでから押します"));
  join->setEnabled(false);
  auto* remove = button(tr("回路を消す"), "circuitsRemove");
  remove->setEnabled(false);
  buttons->addStretch(1);
  layout->addLayout(buttons);
  buttons = new QHBoxLayout;
  auto* propose = button(tr("案を作る（残りの %1 個）").arg(info.without.size()), "circuitsPropose");
  propose->setEnabled(!info.without.empty());
  propose->setToolTip(q(doc::kCircuitProposalBasis));
  auto* confirm = button(tr("案を確かめた（%1 回路）").arg(proposed), "circuitsConfirm");
  confirm->setEnabled(proposed > 0);
  buttons->addStretch(1);
  layout->addLayout(buttons);

  std::vector<doc::CircuitRow> rows = info.rows;
  // What a row of this table lit up on the drawing: not what the person selected there.
  const auto lit = std::make_shared<std::vector<doc::ObjectId>>();
  const auto chosen = [this, lit] {
    std::vector<doc::ObjectId> ids;
    for (const doc::LightDevice& d : doc::lightDevicesIn(modeler_.document()))
      if (doc::takesCircuit(d) && std::find(selection_.begin(), selection_.end(), d.id) != selection_.end()) ids.push_back(d.id);
    return ids == *lit ? std::vector<doc::ObjectId>() : ids;
  };
  const auto current = [table, rows]() -> const doc::CircuitRow* {
    const auto picks = table->selectionModel()->selectedRows();
    return picks.isEmpty() ? nullptr : &rows[static_cast<std::size_t>(picks.front().row())];
  };
  connect(table, &QTableWidget::itemSelectionChanged, panel, [this, join, remove, table, rows, lit, chosen] {
    const auto picks = table->selectionModel()->selectedRows();
    join->setEnabled(!picks.isEmpty());
    remove->setEnabled(!picks.isEmpty());
    if (picks.isEmpty()) return;
    // Lights or outlets selected on the drawing stay selected, for 「この回路に」; else the row's own light up.
    if (const auto now = chosen(); !now.empty()) {
      join->setText(tr("選んだ器具（%1）をこの回路に").arg(now.size()));
      return;
    }
    lit->clear();
    for (const doc::LightDevice& d : doc::lightDevicesIn(modeler_.document()))  // in chosen()'s order
      if (doc::takesCircuit(d) && d.circuit == rows[static_cast<std::size_t>(picks.front().row())].circuit.name) lit->push_back(d.id);
    setSelection(*lit);
  });
  connect(table, &QTableWidget::itemChanged, panel, [this, rows](QTableWidgetItem* item) {
    const auto i = static_cast<std::size_t>(item->row());
    if (i >= rows.size() || item->column() < kUse) return;
    doc::CircuitChange change;
    change.name = rows[i].circuit.name;
    change.proposed = false;  // the person's now
    const std::string value = item->text().trimmed().toStdString();
    (item->column() == kUse ? change.use : item->column() == kVoltage ? change.voltage : item->column() == kBreaker ? change.breaker : change.note) = value;
    changeCircuits({change}, std::nullopt, std::nullopt, tr("回路 %1 を書き換えました").arg(q(change.name)));
  });
  connect(main, &QLineEdit::editingFinished, panel, [this, main, was = info.given.main] {
    if (const std::string v = main->text().trimmed().toStdString(); v != was) changeCircuits({}, v, std::nullopt, tr("主幹を書き換えました"));
  });
  connect(spare, &QLineEdit::editingFinished, panel, [this, spare, was = info.given.spare] {
    if (const std::string v = spare->text().trimmed().toStdString(); v != was) changeCircuits({}, std::nullopt, v, tr("予備回路を書き換えました"));
  });
  connect(join, &QPushButton::clicked, panel, [this, current, chosen] {
    const doc::CircuitRow* r = current();
    doc::CircuitChange change;
    change.add = chosen();
    if (!r || change.add.empty()) {
      reportError(tr("図で照明・コンセントを選んでから、表で回路の行を選んで押します"));
      return;
    }
    change.name = r->circuit.name;
    changeCircuits({change}, std::nullopt, std::nullopt, tr("%1 個を回路 %2 に入れました").arg(change.add.size()).arg(q(change.name)));
  });
  connect(fresh, &QPushButton::clicked, panel, [this, rows, chosen] {
    doc::CircuitChange change;
    change.add = chosen();
    if (change.add.empty()) {
      reportError(tr("図で照明・コンセントを（Ctrl を押しながら何個でも）選んでから押します"));
      return;
    }
    int n = 1;
    const auto taken = [&] { return std::any_of(rows.begin(), rows.end(), [&](const auto& r) { return r.circuit.name == std::to_string(n); }); };
    while (taken()) ++n;
    change.name = std::to_string(n);
    changeCircuits({change}, std::nullopt, std::nullopt, tr("%1 個を新しい回路 %2 にしました").arg(change.add.size()).arg(n));
  });
  connect(remove, &QPushButton::clicked, panel, [this, current] {
    const doc::CircuitRow* r = current();
    if (!r) return;
    doc::CircuitChange change;
    change.name = r->circuit.name;
    change.remove = true;
    changeCircuits({change}, std::nullopt, std::nullopt, tr("回路 %1 を消しました（器具は残ります）").arg(q(change.name)));
  });
  connect(propose, &QPushButton::clicked, panel, [this] {
    const auto changes = doc::proposeCircuits(modeler_.document());
    changeCircuits(changes, std::nullopt, std::nullopt, tr("%1 回路を案として分けました。電圧・ブレーカーは未入力のままです").arg(changes.size()));
  });
  connect(confirm, &QPushButton::clicked, panel, [this] {
    const auto n = doc::confirmCircuits(modeler_);
    if (!n) reportError(q(n.error()));
    else setStatus(tr("%1 回路を確かめた物にしました").arg(n.value()));
    QTimer::singleShot(0, this, [this] { showCircuitsPanel(); });
  });
  QWidget* old = dock->widget();
  dock->setWidget(panel);
  if (old) old->deleteLater();
  dock->setProperty("sbrStale", false);
  rightColumn_->open(dock);
}

}  // namespace sbr::app
