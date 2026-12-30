// Lane finishspec1 (docs/lanes/finishspec1.md): 仕上材の一覧 on the screen: every finish material the house has, one row each, with the maker,
// the product number, the colour ... to fill as in a spreadsheet. What is given here is on every sheet that has the material (its symbol
// is the sheets' own). OK keeps it with the project (doc::setFinishEntries, one undo step).
#include "MainWindow.h"
#include "MeaningColors.h"
#include "SheetTable.h"
#include "StatusGuide.h"

#include <algorithm>

#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

#include "sbr/doc/FinishMaterials.h"

namespace sbr::app {
namespace {
constexpr int kFixed = 4;  // 記号・材の名前・使う所・厚さ
QString q(const std::string& s) { return QString::fromStdString(s); }
}  // namespace

void MainWindow::showFinishMaterialsDialog() {
  const auto before = doc::finishEntriesOf(modeler_.document());
  std::vector<doc::FinishEntry> entries = before;
  std::vector<doc::FinishRow> rows;           // the table's, then:
  std::vector<doc::FinishEntry> unused;       // the entries whose material the house has no more
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("finishMaterialsDialog"));
  dialog.setWindowTitle(tr("仕上材の一覧（メーカー・品番・色）"));
  auto* layout = new QVBoxLayout(&dialog);
  layout->addWidget(new DetailNote(tr("この家で使っている仕上材だけが並びます。メーカー・品番・色などを入れると、実施図の「仕上材の一覧」に出ます。空の欄は「未入力」と出ます（薄い色の欄は、その材では選ばない欄なので、空のままで構いません）。"),
                                   tr("材の名前は、室の仕上げと壁・屋根の種類で入れた言葉です（ここでは変えません）。同じ材は 1 行なので、入れるのは 1 回だけです。"
                                      "文字を打つとそのまま欄に入り、Enter で下、Tab で右へ進みます。表計算からコピーした表は Ctrl+V でまとめて貼れます。"
                                      "ホルムアルデヒドの区分と防火の種類は「構造・材料の入力 › 内装材の区分」で入れます。")));
  QStringList headers{tr("記号"), tr("材の名前"), tr("使う所"), tr("厚さ")};
  for (const doc::FinishField& f : doc::finishFields()) headers << q(f.words);
  auto* table = new SheetTable(headers);
  table->setObjectName(QStringLiteral("finishMaterialsTable"));
  table->setKeyColumn(1);
  table->verticalHeader()->hide();
  layout->addWidget(table, 1);
  auto* count = new QLabel;
  count->setObjectName(QStringLiteral("finishMaterialsCount"));
  auto* error = new QLabel;
  error->setObjectName(QStringLiteral("finishMaterialsError"));
  error->setWordWrap(true);
  showMeaning(error, Meaning::Bad);
  error->hide();
  auto* told = new QLabel;
  told->setObjectName(QStringLiteral("finishMaterialsTold"));
  told->setWordWrap(true);
  table->said = [told](const QString& words) { told->setText(words); };

  auto* split = new QPushButton(tr("記号ごとに分ける"));
  split->setObjectName(QStringLiteral("finishMaterialsSplit"));
  split->setToolTip(tr("同じ材でも、ある所だけ色や品番が違う時に、その所を別の行にします。"));
  auto* splitMenu = new QMenu(split);
  split->setMenu(splitMenu);
  auto* join = new QPushButton(tr("分けた行を戻す"));
  join->setObjectName(QStringLiteral("finishMaterialsJoin"));
  auto* drop = new QPushButton(tr("使っていない行を消す"));
  drop->setObjectName(QStringLiteral("finishMaterialsDrop"));
  auto* bar = new QHBoxLayout;
  for (auto* b : {split, join, drop}) b->setAutoDefault(false), bar->addWidget(b);
  bar->addStretch();
  bar->addWidget(count);
  layout->addLayout(bar);
  layout->addWidget(told);
  layout->addWidget(error);

  // What the table says now, as entries.
  const auto collect = [&] {
    entries.clear();
    for (int r = 0; r < table->rowCount(); ++r) {
      const auto at = static_cast<std::size_t>(r);
      doc::FinishEntry e = at < rows.size() ? doc::FinishEntry{rows[at].material, rows[at].use, {}} : doc::FinishEntry{unused[at - rows.size()].material, unused[at - rows.size()].use, {}};
      int c = kFixed;
      for (const doc::FinishField& f : doc::finishFields()) e.product.*(f.of) = table->item(r, c++)->text().trimmed().toStdString();
      if (!e.product.empty() || !e.use.empty()) entries.push_back(std::move(e));
    }
  };
  const auto tellCount = [&] {
    int open = 0;
    for (int r = 0; r < static_cast<int>(rows.size()) && r < table->rowCount(); ++r)
      open += table->item(r, kFixed)->text().trimmed().isEmpty() || table->item(r, kFixed + 1)->text().trimmed().isEmpty() || table->item(r, kFixed + 2)->text().trimmed().isEmpty();
    count->setText(tr("メーカー・品番・色のどれかが未入力の材：%1（全 %2）").arg(open).arg(rows.size()));
  };
  const auto tellButtons = [&] {
    const int r = table->currentRow(), n = static_cast<int>(rows.size());
    split->setEnabled(r >= 0 && r < n && rows[static_cast<std::size_t>(r)].uses.size() > 1);
    join->setEnabled(r >= 0 && r < n && !rows[static_cast<std::size_t>(r)].use.empty());
    drop->setEnabled(r >= n);
  };
  const auto fill = [&] {
    const QSignalBlocker quiet(table);
    const doc::FinishList list = doc::finishList(modeler_.document(), entries);
    rows = list.rows;
    unused = list.unused;
    table->forgetSteps();
    table->clearSelection();
    table->setRowCount(static_cast<int>(rows.size() + unused.size()));
    const auto put = [&](int r, const QStringList& fixed, const doc::FinishProduct& p, const std::string& material) {
      for (int c = 0; c < kFixed; ++c) {
        auto* i = new QTableWidgetItem(fixed[c]);
        i->setFlags(i->flags() & ~Qt::ItemIsEditable);
        i->setToolTip(fixed[c]);
        i->setForeground(table->palette().brush(QPalette::PlaceholderText));
        if (c == 1) i->setForeground(table->palette().brush(QPalette::Text));
        table->setItem(r, c, i);
      }
      int c = kFixed;
      for (const doc::FinishField& f : doc::finishFields()) {
        auto* i = new QTableWidgetItem(q(p.*(f.of)));
        if (f.of != &doc::FinishProduct::note && !doc::finishAsks(material, f)) {  // lane workset3: it may be typed all the same
          i->setBackground(table->palette().brush(QPalette::AlternateBase));
          i->setToolTip(tr("この材では選ばない欄です。空のままなら、図の表は「―」になります。"));
        }
        table->setItem(r, c++, i);
      }
    };
    int r = 0;
    for (const doc::FinishRow& row : rows) {
      QStringList thick;
      for (const double t : row.thickness) thick << QString::number(t, 'g', 6);
      put(r++, {q(row.codes()), q(row.material), q(row.places()), thick.join(QStringLiteral("・"))}, row.product, row.material);
    }
    for (const doc::FinishEntry& e : unused) put(r++, {QStringLiteral("―"), q(e.material), tr("今は使っていない%1").arg(e.use.empty() ? QString() : QStringLiteral("（%1）").arg(q(e.use.substr(0, e.use.find('|'))))), QString()}, e.product, e.material);
    tellCount();
  };
  fill();
  table->resizeColumnsToContents();
  for (const auto& [column, most] : std::vector<std::pair<int, int>>{{0, 110}, {1, 230}, {2, 220}}) table->setColumnWidth(column, std::min(table->columnWidth(column), most));
  for (int c = kFixed; c < table->columnCount(); ++c) table->setColumnWidth(c, std::clamp(table->columnWidth(c), 110, 220));
  table->horizontalHeader()->setStretchLastSection(true);
  if (table->rowCount()) table->setCurrentCell(0, kFixed);
  tellButtons();
  connect(table, &QTableWidget::itemChanged, &dialog, [&] { tellCount(); });
  connect(table, &QTableWidget::currentCellChanged, &dialog, [&] { tellButtons(); });
  connect(splitMenu, &QMenu::aboutToShow, &dialog, [&] {
    splitMenu->clear();
    const int r = table->currentRow();
    if (r < 0 || r >= static_cast<int>(rows.size())) return;
    const doc::FinishRow row = rows[static_cast<std::size_t>(r)];
    if (row.uses.size() < 2) return;
    for (const doc::FinishUse& u : row.uses) {
      auto* a = splitMenu->addAction(tr("%1 だけ別の製品にする").arg(q(u.label())));
      a->setToolTip(q(u.key));
      connect(a, &QAction::triggered, &dialog, [&, row, u, r] {
        collect();
        doc::FinishEntry e{row.material, u.key, {}};
        for (const doc::FinishEntry& g : entries)
          if (g.material == row.material && g.use == row.use) e.product = g.product;  // it starts as the rest is
        entries.push_back(std::move(e));
        fill();
        table->setCurrentCell(r + 1, kFixed + 2);
        tellButtons();
        table->setFocus();
      });
    }
  });
  const auto without = [&] {
    const int r = table->currentRow();
    if (r < 0) return;
    const auto at = static_cast<std::size_t>(r);
    const std::string material = at < rows.size() ? rows[at].material : unused[at - rows.size()].material, use = at < rows.size() ? rows[at].use : unused[at - rows.size()].use;
    collect();
    entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const doc::FinishEntry& e) { return e.material == material && e.use == use; }), entries.end());
    fill();
    if (table->rowCount()) table->setCurrentCell(std::min(r, table->rowCount() - 1), kFixed);
    tellButtons();
  };
  connect(join, &QPushButton::clicked, &dialog, without);
  connect(drop, &QPushButton::clicked, &dialog, without);

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("仕上材を決める"));
  buttons->button(QDialogButtonBox::Ok)->setAutoDefault(false);
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  bool changed = false;
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    if (auto* on = dialog.focusWidget()) on->clearFocus();  // a cell still being written
    collect();
    const auto same = [](std::vector<doc::FinishEntry> a, std::vector<doc::FinishEntry> b) {
      const auto order = [](const doc::FinishEntry& x, const doc::FinishEntry& y) { return std::pair(x.material, x.use) < std::pair(y.material, y.use); };
      std::sort(a.begin(), a.end(), order), std::sort(b.begin(), b.end(), order);
      return a == b;
    };
    if (!same(entries, before)) {
      if (const Status done = doc::setFinishEntries(modeler_, entries); !done) {  // said here: what was typed stays
        error->setText(q(done.message()));
        error->show();
        return;
      }
      changed = true;
    }
    dialog.accept();
  });
  if (rows.empty() && unused.empty()) told->setText(tr("仕上材がまだありません。室を作って床・壁・天井の仕上げを入れるか、壁・屋根の種類に層を入れると、ここに並びます。"));
  dialog.resize(1180, 620);
  if (dialog.exec() != QDialog::Accepted || !changed) return;
  setStatus(tr("仕上材の製品を決めました（Ctrl+Z で戻せます）"));
  refreshPanels();
}
}  // namespace sbr::app
