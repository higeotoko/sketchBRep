// A4-4 (docs/lanes/basement.md): 地階の判定 — per storey the numbers the basement is judged on (令1条2号・法52条3項:
// the ceiling height, the floor's depth under the ground, the ceiling over the ground), the designer's word on it
// (worked out / a basement / not one) and the part of the ground it is judged against (A4-1's parts), the main use
// the 1/3 limit comes from, and the dwelling's rooms in such a basement not yet marked 地階の住宅等.
// Every change is made at once, one undo step each, and the table shows the result.
#include <algorithm>

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "MainWindow.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "MeaningColors.h"
#include "sbr/doc/Basement.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionalRules.h"  // docs/lanes/rules-fire.md
#include "sbr/doc/Schedules.h"

namespace sbr::app {
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
QString mm(double v) { return QString::number(std::llround(v)); }
QString signedMm(double v) {
  const long long r = std::llround(v);
  return (r > 0 ? QStringLiteral("+") : QString()) + QString::number(r);
}
}  // namespace

void MainWindow::showBasementDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("basementDialog"));
  dialog.setWindowTitle(tr("地階の判定（令1条2号・法52条3項）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* ground = new QLabel(&dialog);
  ground->setObjectName(QStringLiteral("basementGround"));
  ground->setWordWrap(true);
  layout->addWidget(ground);
  auto* useRow = new QHBoxLayout;
  auto* use = new QLabel(&dialog);
  use->setObjectName(QStringLiteral("basementMainUse"));
  use->setWordWrap(true);
  auto* outline = new QPushButton(tr("主要用途を入れる…"), &dialog);
  outline->setObjectName(QStringLiteral("basementOutline"));
  useRow->addWidget(use, 1);
  useRow->addWidget(outline);
  layout->addLayout(useRow);
  auto* table = new QTableWidget(0, 8, &dialog);
  table->setObjectName(QStringLiteral("basementTable"));
  table->setHorizontalHeaderLabels({tr("階"), tr("天井高"), tr("地盤面"), tr("床から地盤面まで"), tr("天井の地盤面からの高さ"),
                                    tr("判定"), tr("地階の指定"), tr("測る地盤面の区分")});
  table->verticalHeader()->hide();
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  layout->addWidget(table, 1);
  auto* details = new QLabel(&dialog);
  details->setObjectName(QStringLiteral("basementDetails"));
  details->setWordWrap(true);
  details->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(details);
  auto* mark = new QPushButton(&dialog);
  mark->setObjectName(QStringLiteral("basementMarkRooms"));
  layout->addWidget(mark, 0, Qt::AlignLeft);
  for (auto* b : {outline, mark}) b->setAutoDefault(false);  // lane uiwin5: Enter opened another window
  layout->addWidget(new DetailNote(tr("区分を選ばない階は、いちばん低い区分で判定します（地階と判定されにくい側）。"),
                             tr("地盤面は、地盤面算出表の区分ごとの地盤面（基準点のモデル高さ Z がある時）、無ければ算出した地盤面、それも無ければレベル「GL」。\n変えるとすぐ反映します（1 回ずつ Ctrl+Z で戻せます）。"), &dialog));
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);

  std::function<void()> refresh;
  auto later = [&dialog, &refresh] { QTimer::singleShot(0, &dialog, [&refresh] { refresh(); }); };
  refresh = [&, later] {
    const doc::Document& document = modeler_.document();
    const doc::AreaTable areas = doc::areaTable(document);
    QString groundText = areas.grounds.grounds.empty()
                             ? tr("地盤面：分からない（「GL」という名前のレベルも、区分ごとの地盤面も無い）。地階の判定は未評価です。")
                             : tr("地盤面：%1").arg(q(areas.grounds.source));
    for (const auto& g : areas.grounds.grounds) groundText += QStringLiteral("　%1 Z %2").arg(q(g.name), mm(g.z));
    if (!areas.grounds.problem.empty()) groundText += tr("\n地盤面の区分：%1").arg(q(areas.grounds.problem));
    ground->setText(groundText);
    const std::string kind = doc::dwellingUseKind(areas.dwelling.mainUse);
    use->setText(areas.dwelling.mainUse.empty()
                     ? tr("主要用途：未入力（法52条3項の限度＝住宅等の部分の床面積の 1/3 を出せません）")
                     : tr("主要用途：%1（%2）。住宅等の部分 %3 ㎡、地階の住宅等の限度 %4 ㎡")
                           .arg(q(areas.dwelling.mainUse),
                                kind == "住宅" || kind == "老人ホーム等" ? q(kind) : kind == "類する" ? tr("類するものか要確認") : tr("住宅等でない"))
                           .arg(areas.dwelling.area / 1e6, 0, 'f', 2)
                           .arg(areas.dwelling.limit / 1e6, 0, 'f', 2));
    std::vector<std::string> zones;
    if (const auto& site = document.settings().siteBoundary; site && site->ground)
      for (const auto& z : site->ground->zones) zones.push_back(z.name);
    table->setRowCount(0);
    QString lines;
    for (const doc::AreaRow& r : areas.rows) {
      if (!r.enclosedKnown) continue;
      const auto level = std::find_if(modeler_.levels().begin(), modeler_.levels().end(),
                                      [&](const doc::FloorLevel& l) { return l.name == r.level; });
      if (level == modeler_.levels().end()) continue;
      const int row = table->rowCount();
      table->insertRow(row);
      const auto& j = r.judgement;
      table->setItem(row, 0, new QTableWidgetItem(q(r.level)));
      table->setItem(row, 1, new QTableWidgetItem(r.ceiling > 0 ? mm(r.ceiling) : tr("不明")));
      table->setItem(row, 2, new QTableWidgetItem(j.used ? QStringLiteral("%1 Z %2").arg(q(j.used->ground), mm(j.used->groundZ)) : tr("—")));
      table->setItem(row, 3, new QTableWidgetItem(j.used ? mm(j.used->depth) : tr("—")));
      table->setItem(row, 4, new QTableWidgetItem(j.used && r.ceiling > 0 ? signedMm(j.used->ceilingAbove) : tr("—")));
      auto* state = new QTableWidgetItem(q(j.state));
      if (j.attention()) showMeaning(state, Meaning::Attention);
      table->setItem(row, 5, state);
      auto* word = new QComboBox(table);
      word->setObjectName(QStringLiteral("basementWord_%1").arg(q(r.level)));
      word->addItem(tr("数字から"), QString());
      word->addItem(tr("地階とする"), QStringLiteral("yes"));
      word->addItem(tr("地階としない"), QStringLiteral("no"));
      word->setCurrentIndex(std::max(0, word->findData(q(level->basement))));
      table->setCellWidget(row, 6, word);
      auto* zone = new QComboBox(table);
      zone->setObjectName(QStringLiteral("basementZone_%1").arg(q(r.level)));
      zone->addItem(zones.empty() ? tr("（区分なし）") : tr("全部（いちばん低い）"), QString());
      for (const std::string& z : zones) zone->addItem(q(z), q(z));
      if (!level->groundZone.empty() && zone->findData(q(level->groundZone)) < 0) zone->addItem(q(level->groundZone), q(level->groundZone));
      zone->setCurrentIndex(std::max(0, zone->findData(q(level->groundZone))));
      zone->setEnabled(!zones.empty() || !level->groundZone.empty());
      table->setCellWidget(row, 7, zone);
      const std::string id = level->id;
      auto apply = [this, id, word, zone, later] {
        if (report(doc::setLevelBasement(modeler_, id, word->currentData().toString().toStdString(),
                                         zone->currentData().toString().toStdString()))) {
          setStatus(tr("地階の判定の入力を変えました（Ctrl+Z で戻せます）"));
          refreshPanels();
        }
        later();
      };
      connect(word, &QComboBox::currentIndexChanged, &dialog, apply);
      connect(zone, &QComboBox::currentIndexChanged, &dialog, apply);
      bool under = !j.designation.empty();
      for (const auto& a : j.against) under |= a.depth > 1e-6;
      if (under) lines += (lines.isEmpty() ? QString() : QStringLiteral("\n")) + q(doc::basementNumbers(r.level, r.ceiling, j));
    }
    table->resizeColumnsToContents();
    details->setText((lines.isEmpty() ? tr("床が地盤面より下にある階はありません。") : lines) + QStringLiteral("\n") +
                     q(doc::basementOrdinance(document).text));  // docs/lanes/rules-fire.md (A4-4)
    const auto unmarked = doc::unmarkedBasementDwellings(document);
    mark->setText(tr("地階で天井が地盤面から 1 m 以下の住宅等の室 %1 室に「地階の住宅等」を付ける").arg(unmarked.size()));
    mark->setEnabled(!unmarked.empty());
  };
  connect(mark, &QPushButton::clicked, &dialog, [this, later] {
    const auto unmarked = doc::unmarkedBasementDwellings(modeler_.document());
    if (unmarked.empty()) return;
    modeler_.history().beginGroup("Mark Basement Dwellings");
    for (const doc::ObjectId& id : unmarked) {
      const doc::Object* marker = modeler_.document().find(id);
      if (!marker) continue;
      doc::RoomFinish finish = doc::roomFinishOf(*marker);
      finish.ratioPart = "basement_dwelling";
      if (!report(modeler_.setRoomFinish(id, finish))) {
        modeler_.history().abortGroup();
        later();
        return;
      }
    }
    modeler_.history().endGroup();
    setStatus(tr("%1 室に「地階の住宅等」を付けました（Ctrl+Z で戻せます）").arg(unmarked.size()));
    refreshPanels();
    later();
  });
  connect(outline, &QPushButton::clicked, &dialog, [this, later] {
    showProjectOutlineDialog(QStringLiteral("main_use"));
    later();
  });
  refresh();
  dialog.resize(900, 520);
  dialog.exec();
}

}  // namespace sbr::app
