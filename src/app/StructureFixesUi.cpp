// Lane fix1 (docs/lanes/fix1.md): 木造 › 直し案（構造の NG）... The structural fails (NG) of check_structure, each with its
// proposals (a bearing wall in a named bay of a named kind, a column of the frame at a crossing), every one tried on a copy
// with its effect (壁量 before → after, NG before → after, the end columns' 接合方法). The person ticks the ones to put in,
// 「効果を確かめる」 tries them together on a copy, 「青いプレビューで見る」 shows them in blue with 「適用」/「却下」 (one undo
// step), the same commands as the AI's (propose_structure_fixes / apply_structure_fixes). Nothing changes before 適用.
#include <QScopedValueRollback>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>

#include "AiBridge.h"
#include "InputLinks.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "MeaningColors.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/ConstructionWall.h"  // lane wallpart1
#include "sbr/StructureFixes.h"

namespace sbr::app {
using json = nlohmann::json;

namespace {
QString text(const json& j, const char* key) { return QString::fromStdString(j.value(key, std::string())); }
QString m2(const json& v) { return v.is_number() ? QString::number(v.get<double>(), 'f', 2) : QStringLiteral("―"); }

// One proposal's effect in a line: the row before → after, the NG count, the end columns' joints.
QString effectLine(const json& p) {
  const json e = p.value("effect", json::object());
  QStringList parts;
  if (e.contains("row")) {
    const json r = e.at("row");
    parts << QObject::tr("%1階 %2 方向の壁量 %3 → %4 m（必要 %5 m%6）")
                 .arg(text(r, "floor"), text(r, "direction"), m2(r.value("existing_before_m", json())), m2(r.value("existing_after_m", json())),
                      m2(r.value("required_m", json())), r.value("status_after", std::string()) == "pass" ? QObject::tr("、満たす") : QString());
  }
  parts << QObject::tr("NG %1 → %2 件").arg(e.value("ng_before", 0)).arg(e.value("ng_after", 0));
  if (p.value("kind", std::string()) == "joint")
    parts << QObject::tr("金物 %1 → %2").arg(text(p, "from_mark"), text(p, "to_mark"));
  QStringList joints;
  if (e.contains("hardware") && e.at("hardware").is_array())
    for (const json& h : e.at("hardware")) {
      const QString j = text(h, "joint");
      if (!j.isEmpty() && !joints.contains(j)) joints << j;
    }
  if (!joints.isEmpty()) parts << QObject::tr("端の柱の接合方法 %1（告示1460号）").arg(joints.join(QStringLiteral("・")));
  return parts.join(QStringLiteral("、"));
}
}  // namespace

void MainWindow::showStructureFixesDialog() {
  // Lane guidefix1 (不具合 17): one window, not a second beside it (the first keeps what was chosen in it).
  if (auto* open = findChild<QDialog*>(QStringLiteral("structureFixesDialog")); open && open->isVisible()) {
    open->raise();
    open->activateWindow();
    return;
  }
  auto* dialog = new QDialog(this);
  dialog->setObjectName(QStringLiteral("structureFixesDialog"));
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setWindowTitle(tr("直し案（構造の NG）"));
  auto* layout = new QVBoxLayout(dialog);
  auto* intro = new DetailNote(tr("満たさない所（NG）ごとの直し案です。「適用」するまで、モデルは変わりません。"),
                             tr("直し案は写しのモデルで試して、効果と一緒に並べます。\n入れる案にチェックを付けて「効果を確かめる」、良ければ「青いプレビューで見る」→ 上の「適用」。\n柱・梁を太くする案は出しません（壁・柱・接合の案だけ）。"), dialog);
  layout->addWidget(intro);
  auto* tree = new QTreeWidget(dialog);
  tree->setObjectName(QStringLiteral("structureFixesTree"));
  tree->setColumnCount(2);
  tree->setHeaderLabels({tr("NG と直し案"), tr("効果（写しで試した値）")});
  tree->header()->setSectionResizeMode(0, QHeaderView::Interactive);
  tree->setColumnWidth(0, 520);
  layout->addWidget(tree, 1);
  // Lane fix2: what is being done, as a bar with the step's name (the core says each step).
  auto* bar = new QProgressBar(dialog);
  bar->setObjectName(QStringLiteral("structureFixesProgress"));
  bar->setRange(0, 100);
  bar->setValue(0);
  bar->setFormat(QStringLiteral("%p%"));
  auto* stepName = new QLabel(dialog);
  stepName->setObjectName(QStringLiteral("structureFixesStep"));
  layout->addWidget(bar);
  layout->addWidget(stepName);
  auto* message = new QLabel(dialog);
  message->setObjectName(QStringLiteral("structureFixesMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QHBoxLayout;
  auto* again = new QPushButton(tr("案を出し直す"), dialog);
  again->setObjectName(QStringLiteral("structureFixesPropose"));
  auto* check = new QPushButton(tr("効果を確かめる"), dialog);
  check->setObjectName(QStringLiteral("structureFixesCheck"));
  auto* show = new QPushButton(tr("青いプレビューで見る"), dialog);
  show->setObjectName(QStringLiteral("structureFixesShow"));
  auto* close = new QPushButton(tr("閉じる"), dialog);
  buttons->addWidget(again);
  buttons->addStretch(1);
  buttons->addWidget(check);
  buttons->addWidget(show);
  buttons->addWidget(close);
  layout->addLayout(buttons);
  connect(close, &QPushButton::clicked, dialog, &QDialog::reject);

  auto proposals = std::make_shared<json>(json::array());
  // docs/lanes/uxreview1.md: the window may be closed (by the AI connection, whose requests are served while a step is
  // told) and deleted while the proposals are worked out: nothing is written to it then (it crashed).
  const QPointer<QDialog> open(dialog);
  const construction::Progress progress = [open, bar, stepName](int percent, const std::string& what) {
    if (!open) return;
    bar->setValue(percent);
    stepName->setText(QString::fromStdString(what));
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
  };
  const auto propose = [this, open, tree, message, proposals, progress] {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    message->setText(tr("案を数えています…"));
    json res;
    QString failed;
    try {
      res = construction::proposeStructureFixes(modeler_, json::object(), progress);
    } catch (const std::exception& e) {
      failed = QString::fromStdString(e.what());
    }
    QApplication::restoreOverrideCursor();
    if (!open) return;
    tree->clear();
    *proposals = json::array();
    if (!failed.isEmpty()) {
      message->setText(failed);
      return;
    }
    *proposals = res.value("proposals", json::array());
    std::map<std::string, QTreeWidgetItem*> ngs;
    for (const json& n : res.value("ngs", json::array())) {
      auto* item = new QTreeWidgetItem(tree, {QStringLiteral("NG：") + text(n, "text")});
      item->setData(0, Qt::UserRole, QString());
      if (n.contains("column")) {  // lane fix3: an N値 row: its column, selected and shown when the row is clicked
        item->setData(0, Qt::UserRole + 1, text(n, "column"));
        item->setText(0, item->text(0) + tr("　［クリックで柱を選んで見る］"));
        item->setToolTip(0, tr("クリックすると、この柱を選んで画面に映します。プロパティの「柱頭・柱脚の金物」で付けた金物を直せます"));
      }
      item->setFirstColumnSpanned(true);
      item->setExpanded(true);
      ngs[n.value("id", std::string())] = item;
    }
    for (const json& p : *proposals) {
      const json ids = p.value("ngs", json::array());
      if (ids.empty() || !ngs.count(ids.at(0).get<std::string>())) continue;
      QString title = text(p, "title");
      if (ids.size() > 1) title += tr("（ほかの NG にも効く）");
      auto* item = new QTreeWidgetItem(ngs.at(ids.at(0).get<std::string>()), {title, effectLine(p)});
      item->setData(0, Qt::UserRole, text(p, "id"));
      item->setCheckState(0, Qt::Unchecked);
      if (p.contains("column")) item->setData(0, Qt::UserRole + 1, text(p, "column"));  // lane fix3
      if (p.contains("spec") && p.at("spec").contains("conditions"))
        item->setToolTip(0, tr("壁の仕様の条件（壁量の表の行）：%1").arg(text(p.at("spec"), "conditions")));
    }
    for (const json& n : res.value("not_proposed", json::array()))
      if (ngs.count(n.value("ng", std::string()))) {
        auto* item = new QTreeWidgetItem(ngs.at(n.value("ng", std::string())), {tr("案なし：%1").arg(text(n, "why")), text(n, "fix")});
        showMeaning(item, 0, Meaning::Aside);
        item->setData(0, Qt::UserRole, QString());
      }
    QStringList notes;
    for (const json& t : res.value("notes", json::array())) notes << withoutAiWords(QString::fromStdString(t.get<std::string>()));
    message->setText(res.value("ngs", json::array()).empty()
                         ? tr("満たさない所（NG）はありません（未評価の所は「架構チェック」で見ます）。")
                         : tr("NG %1 件、直し案 %2。%3").arg(res.value("fails_before", 0)).arg(proposals->size()).arg(notes.join(QStringLiteral(" "))));
  };
  const auto ticked = [tree] {
    json ids = json::array();
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
      if (!(*it)->data(0, Qt::UserRole).toString().isEmpty() && (*it)->checkState(0) == Qt::Checked)
        ids.push_back((*it)->data(0, Qt::UserRole).toString().toStdString());
    return ids;
  };
  connect(again, &QPushButton::clicked, dialog, propose);
  // Lane fix3 (docs/lanes/fix3.md): an N値 row (or its proposal) clicked: its column selected and shown in the view (the
  // properties panel then has its 柱頭・柱脚 金物).
  connect(tree, &QTreeWidget::currentItemChanged, dialog, [this](QTreeWidgetItem* item) {
    if (!item) return;
    const QString column = item->data(0, Qt::UserRole + 1).toString();
    if (column.isEmpty()) return;
    const std::vector<doc::ObjectId> ids{column.toStdString()};
    setSelection(ids);
    viewport_->fitObjects(ids);
    setStatus(tr("N値の柱を選びました（プロパティの「柱頭・柱脚の金物」で付けた金物を直せます）"));
  });
  connect(check, &QPushButton::clicked, dialog, [this, open, ticked, message, progress] {
    const json ids = ticked();
    if (ids.empty()) {
      message->setText(tr("入れる案にチェックを付けます"));
      return;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    json res;
    QString failed;
    try {
      res = construction::applyStructureFixes(modeler_, json{{"ids", ids}, {"preview", true}}, progress);
    } catch (const std::exception& e) {
      failed = QString::fromStdString(e.what());
    }
    QApplication::restoreOverrideCursor();
    if (!open) return;
    if (!failed.isEmpty()) {
      message->setText(failed);
      return;
    }
    QStringList rows;
    for (const json& w : res.value("wall_quantity", json::array()))
      rows << tr("%1階 %2 %3/%4 m%5").arg(text(w, "floor"), text(w, "direction"), m2(w.value("existing_m", json())), m2(w.value("required_m", json())),
                                         !construction::leftOutWords(w).empty() ? tr("：%1").arg(QString::fromStdString(construction::leftOutWords(w)))  // lane wallpart1
                                         : w.value("status", std::string()) == "pass" ? QStringLiteral("○") : QStringLiteral("×"));
    QStringList joints;
    for (const json& w : res.value("hardware", json::array()))
      for (const json& h : w.value("joints", json::array()))
        if (!text(h, "joint").isEmpty()) joints << text(h, "joint");
    joints.removeDuplicates();
    message->setText(tr("選んだ %1 案を入れると：NG %2 → %3 件。壁量 %4%5（写しで架構を 1 回作り直して確かめた値。まだ何も変えていません）")
                         .arg(ids.size()).arg(res.value("fails_before", 0)).arg(res.value("fails_after", 0)).arg(rows.join(QStringLiteral("、")))
                         .arg(joints.isEmpty() ? QString() : tr("。新しい耐力壁の端の柱の接合方法 %1").arg(joints.join(QStringLiteral("・")))));
  });
  connect(show, &QPushButton::clicked, dialog, [this, dialog, ticked, message, proposals] {
    const json ids = ticked();
    if (ids.empty()) {
      message->setText(tr("入れる案にチェックを付けます"));
      return;
    }
    // Lane fix2: every wall of the chosen ones in one add_bearing_walls (the frame made again once), then the columns
    // and the 金物.
    json commands = json::array(), walls = json::array(), joints = json::array();
    std::set<std::string> takenOut;  // lane blankwalk6: the 片筋かい a たすき掛け comes in the place of: out first
    std::vector<json> rest;
    for (const json& id : ids)
      for (const json& p : *proposals)
        if (p.value("id", std::string()) == id.get<std::string>()) {
          const json parts = p.contains("commands") ? p.at("commands") : json::array({p.at("command")});
          for (json c : parts) {
            const std::string command = c.value("command", std::string());
            if (command == "add_bearing_wall") {
              if (std::find(walls.begin(), walls.end(), c.at("args")) == walls.end()) walls.push_back(c.at("args"));
            } else if (command == "remove_bearing_wall") takenOut.insert(c.at("args").at("id").get<std::string>());
            else if (command == "set_column_joints")
              for (const json& it : c.at("args").at("items")) joints.push_back(it);
            else {
              c["args"]["preview"] = false;
              rest.push_back(c);
            }
          }
        }
    for (const std::string& id : takenOut)
      commands.push_back({{"command", "remove_bearing_wall"}, {"args", {{"id", id}, {"preview", false}, {"on_modified", "preserve"}}}});
    if (!walls.empty())
      commands.push_back({{"command", "add_bearing_walls"}, {"args", {{"walls", walls}, {"preview", false}, {"on_modified", "preserve"}}}});
    for (const json& c : rest) commands.push_back(c);
    if (!joints.empty()) commands.push_back({{"command", "set_column_joints"}, {"args", {{"items", joints}}}});
    const json request = {{"command", "propose"}, {"args", {{"commands", commands}, {"description", "構造の直し案のプレビュー"}}}};
    const QScopedValueRollback<bool> person(personAsks_, true);  // docs/lanes/uxreview1.md: not 「AI の提案」
    const json response = json::parse(aiBridge_->executeForPerson(request.dump()));
    if (!response.value("ok", false)) {
      message->setText(QString::fromStdString(response.value("error", std::string("プレビューできません"))));
      return;
    }
    proposalLabel_->setText(tr("構造の直し案 %1 つを入れるプレビュー — 「適用」で確定（Ctrl+Z で 1 回で戻せます）、「却下」で取り消し").arg(ids.size()));
    setStatus(tr("直し案を青色でプレビューしています。確かめて「適用」を押します"));
    dialog->accept();
  });
  dialog->resize(1100, 600);
  dialog->show();
  propose();
}
}  // namespace sbr::app
