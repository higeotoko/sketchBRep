// Lane stdspec1 (docs/lanes/stdspec1.md): 未入力と標準の仕様 on the screen. What the drawings say 未入力 of, by the kinds of
// drawings, each with the standard specifications that can fill it and where they were read; what a person decides says why.
// The checked ones go in together in one undo step (doc::applyStandards). Nothing is checked until the person does.
#include "MainWindow.h"
#include "DetailInputsDialog.h"
#include "DrawingSetWait.h"
#include "MeaningColors.h"
#include "StatusGuide.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <functional>
#include <map>
#include <iterator>
#include <set>

#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StandardSpecs.h"

namespace sbr::app {
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
QString joined(const std::vector<std::string>& all, int most) {
  QStringList out;
  for (int i = 0; i < static_cast<int>(all.size()) && i < most; ++i) out << q(all[static_cast<std::size_t>(i)]);
  return out.join(QStringLiteral("・")) + (static_cast<int>(all.size()) > most ? QObject::tr(" ほか %1").arg(static_cast<int>(all.size()) - most) : QString());
}
QString valueOf(const doc::StandardRow& r) { return q(r.value) + (r.unit.empty() ? QString() : QStringLiteral(" ") + q(r.unit)); }
QString paperOf(const doc::StandardRow& r) { return q(r.origin()) + QStringLiteral("［") + q(doc::standardStandingWords(r.standing)) + QStringLiteral("］"); }
// 構造の仕様's field of a key: "wall_base" -> "specWallBase".
QString specFieldName(const QString& key) {
  if (key == QStringLiteral("packing_cm2_per_m")) return QStringLiteral("specPackingArea");
  QString out = QStringLiteral("spec");
  for (const QString& part : key.split(QLatin1Char('_')))
    if (part != QStringLiteral("mm") && part != QStringLiteral("cm2")) out += part.left(1).toUpper() + part.mid(1);
  return out;
}
enum Column { What, Sheets, Value, Source, Go };
}  // namespace

void MainWindow::showStandardSpecsDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("standardSpecsDialog"));
  dialog.setWindowTitle(tr("未入力と標準の仕様"));
  auto* layout = new QVBoxLayout(&dialog);
  layout->addWidget(new DetailNote(tr("図に「未入力」と出ている物の一覧です。標準の仕様がある物は、選んで、まとめて入れられます。"),
                                   tr("選んでいない物は入りません。「確かめる」と付いた候補は、モデルから分からない条件（フックの角度など）がある物で、まとめてのチェックには入りません。\n"
                                      "入れた値には「標準（出所）」の印が残り、図の注に出ます。打ち直すと印は消えます。\n"
                                      "構造計算・敷地・製品の選定で決まる物は、標準では埋めず「人が決める」と出します。\n"
                                      "「要確認」は、標準から入れた後で、鉄筋の種類や径などの条件が変わった値です。今の条件の標準を選んで、入れ直せます。人が打った値は変えません。\n"
                                      "標準の値が、この建物に合うか・法令に適合するかの判定ではありません。")));
  auto* top = new QHBoxLayout;
  auto* purpose = new QComboBox;
  purpose->setObjectName(QStringLiteral("standardSpecsPurpose"));
  purpose->addItem(tr("実施図の一式"), QString::fromLatin1(doc::kConstructionPurpose));
  purpose->addItem(tr("確認申請の提出用"), QStringLiteral("submit"));
  auto* count = new QLabel;
  count->setObjectName(QStringLiteral("standardSpecsCount"));
  auto* remake = new QPushButton(tr("図を作り直して数える"));
  remake->setObjectName(QStringLiteral("standardSpecsRemake"));
  top->addWidget(purpose);
  top->addWidget(count, 1);
  top->addWidget(remake);
  layout->addLayout(top);
  auto* tree = new QTreeWidget;
  tree->setObjectName(QStringLiteral("standardSpecsTree"));
  tree->setHeaderLabels({tr("項目"), tr("出る紙"), tr("標準の値"), tr("出所／人が決める理由"), tr("入れる所")});
  tree->setSelectionMode(QAbstractItemView::SingleSelection);
  tree->setUniformRowHeights(false);
  layout->addWidget(tree, 1);
  auto* detail = new QLabel;
  detail->setObjectName(QStringLiteral("standardSpecsDetail"));
  detail->setWordWrap(true);
  detail->setMinimumHeight(72);
  detail->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(detail);
  auto* error = new QLabel;
  error->setObjectName(QStringLiteral("standardSpecsError"));
  error->setWordWrap(true);
  showMeaning(error, Meaning::Bad);
  error->hide();
  layout->addWidget(error);
  auto* bottom = new QHBoxLayout;
  auto* all = new QPushButton(tr("候補が 1 つの物に全部チェック"));
  all->setObjectName(QStringLiteral("standardSpecsCheckAll"));
  auto* put = new QPushButton;
  put->setObjectName(QStringLiteral("standardSpecsApply"));
  auto* close = new QPushButton(tr("閉じる"));
  for (QPushButton* b : {remake, all, put, close}) b->setAutoDefault(false);
  bottom->addWidget(all);
  bottom->addStretch();
  bottom->addWidget(put);
  bottom->addWidget(close);
  layout->addLayout(bottom);
  connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);

  doc::DrawingSet set;
  std::vector<doc::StandardOpen> rows;  // as shown; a tree item keeps its place in it
  bool filling = false;
  const auto itemsOf = [tree] {
    std::vector<QTreeWidgetItem*> out;
    for (int g = 0; g < tree->topLevelItemCount(); ++g)
      for (int i = 0; i < tree->topLevelItem(g)->childCount(); ++i) out.push_back(tree->topLevelItem(g)->child(i));
    return out;
  };
  const auto rowOf = [&](const QTreeWidgetItem* item) -> const doc::StandardOpen* {
    const QVariant at = item ? item->data(What, Qt::UserRole) : QVariant();
    return at.isValid() ? &rows[static_cast<std::size_t>(at.toInt())] : nullptr;
  };
  // The row picked for an item: its only one, or the one chosen in its list (one with something to confirm is chosen there too).
  const auto pickOf = [&](QTreeWidgetItem* item) -> const doc::StandardRow* {
    const doc::StandardOpen* o = rowOf(item);
    if (!o || o->usable() == 0) return nullptr;
    if (o->state == "standard") return &o->choices.front().row;
    const auto* box = qobject_cast<QComboBox*>(tree->itemWidget(item, Value));
    return box && box->currentIndex() > 0 ? &o->choices[static_cast<std::size_t>(box->currentIndex() - 1)].row : nullptr;
  };
  const auto tell = [&] {
    int checked = 0;
    for (QTreeWidgetItem* i : itemsOf()) checked += i->checkState(What) == Qt::Checked && pickOf(i);
    put->setText(tr("チェックした %1 件を入れる").arg(checked));
    put->setEnabled(checked > 0);
    const doc::StandardOpen* o = rowOf(tree->currentItem());
    if (!o && tree->currentItem() && tree->currentItem()->data(What, Qt::UserRole + 1).isValid()) {  // (a usual shape: nothing to put in)
      const QTreeWidgetItem* i = tree->currentItem();
      const QString assumed = i->data(What, Qt::UserRole + 1).toString();
      return detail->setText(QStringLiteral("<b>%1</b><br>%2<br>%3%4").arg(i->text(What).toHtmlEscaped(), i->text(Value).toHtmlEscaped(), i->text(Source).toHtmlEscaped(),
                                                                          assumed.isEmpty() ? QString() : tr("<br>形は標準的な例（寸法の字は図に書かない）：%1").arg(assumed.toHtmlEscaped())));
    }
    if (!o) return detail->setText(tr("行を選ぶと、ここに候補の全文・使えない候補の理由・法令の最低の値が出ます。"));
    QStringList lines{QStringLiteral("<b>") + q(o->what).toHtmlEscaped() + QStringLiteral("</b>") +
                      (o->where.empty() ? QString() : QStringLiteral("　") + joined(o->where, 12).toHtmlEscaped())};
    if (!o->now.empty()) lines << tr("要確認：今の値は %1。%2").arg(q(o->now), q(o->why)).toHtmlEscaped();
    else if (!o->why.empty()) lines << tr("人が決める：%1").arg(q(o->why)).toHtmlEscaped();
    for (const doc::StandardChoice& c : o->choices)
      lines << ((c.problem.empty() ? tr("候補：") : c.row.standing == "law_minimum" ? tr("参考：") : tr("今は使えない：")) + valueOf(c.row) + QStringLiteral("　") +
                (c.row.confirm.empty() ? QString() : tr("［確かめる：%1］　").arg(q(c.row.confirm))) + paperOf(c.row) + tr("　%1 に読んだ").arg(q(c.row.read)) + (c.problem.empty() ? QString() : QStringLiteral("　― ") + q(c.problem)) +
                (c.row.note.empty() ? QString() : QStringLiteral("　※") + q(c.row.note)))
                   .toHtmlEscaped();
    detail->setText(lines.join(QStringLiteral("<br>")));
  };
  std::function<void()> refill;
  // To where the input is typed: its own field when the window can be opened at it.
  const auto open = [&](const doc::StandardOpen o) {
    const QString screen = q(o.screen);
    if (screen == QStringLiteral("spec_inputs")) showSpecInputsDialog(o.field.empty() ? QString() : q(o.item));
    else if (screen == QStringLiteral("outline")) showProjectOutlineDialog(o.field.empty() ? QString() : q(o.item));
    else if (screen.startsWith(QStringLiteral("structure:"))) showStructureInputsDialog(screen.mid(10).toInt(), o.field.empty() ? QString() : specFieldName(q(o.item)));
    else if (screen == QStringLiteral("foundation_rebar")) showFoundationRebarDialog();
    else if (screen == QStringLiteral("foundation_deep")) showFoundationRebarDialog({}, true);
    else if (screen == QStringLiteral("detail")) {  // the 納まり of the very stair, balcony ...
      const doc::Object* object = modeler_.document().find(o.item);
      if (object && object->locked) return detail->setText(tr("「%1」はロックされています。ロックを外すと入れられます。").arg(q(object->name)).toHtmlEscaped());
      if (const QString done = askDetailInputs(&dialog, modeler_, o.item); !done.isEmpty()) refreshPanels(), setStatus(done);
    }
    else if (screen == QStringLiteral("equipment")) showEquipmentDialog();
    else if (screen == QStringLiteral("plumbing")) showPlumbingDialog();
    else if (screen == QStringLiteral("types")) showElementTypesDialog();
    else if (screen == QStringLiteral("insulation")) showInsulationDialog();
    else if (screen == QStringLiteral("rooms")) showRoomsDialog();
    else if (screen == QStringLiteral("roof_members")) showRoofMembersDialog();
    else if (screen == QStringLiteral("schedules")) showSchedulesDialog();
    else if (screen == QStringLiteral("drainage")) showSiteDrainageDialog();
    else {
      detail->setText(tr("この物は、モデルの側で入れます：%1").arg(q(o.window)).toHtmlEscaped());
      return;
    }
    refill();
  };
  refill = [&] {
    // What was filled since the set was made is not open any more (the set itself is made again only when asked: a minute).
    std::set<std::string> had, picked;
    for (const doc::StandardOpen& o : rows) had.insert(o.field);
    std::map<std::string, std::string> chosen;
    for (QTreeWidgetItem* i : itemsOf())
      if (const doc::StandardRow* r = pickOf(i)) {
        if (const auto* o = rowOf(i); i->checkState(What) == Qt::Checked) picked.insert(o->field);
        chosen[rowOf(i)->field] = r->id;
      }
    const doc::Document& document = modeler_.document();
    std::vector<doc::StandardOpen> now = doc::standardOpenInputs(document, set);
    if (!rows.empty())
      now.erase(std::remove_if(now.begin(), now.end(), [&](const doc::StandardOpen& o) { return had.count(o.field) && !o.field.empty() && !doc::standardFieldValue(document, o.field).empty(); }), now.end());
    const int still = static_cast<int>(now.size());
    int standard = 0;
    for (const doc::StandardOpen& o : now) standard += o.usable() > 0;
    for (doc::StandardOpen& o : doc::standardExtras(document, now)) now.push_back(std::move(o));
    std::vector<doc::StandardOpen> again = doc::standardAgain(document);  // docs/lanes/codereview17.md: first, they are on the drawings now
    const int asked = static_cast<int>(again.size());
    now.insert(now.begin(), std::make_move_iterator(again.begin()), std::make_move_iterator(again.end()));
    filling = true;
    tree->clear();
    rows = std::move(now);
    QTreeWidgetItem* group = nullptr;
    for (std::size_t k = 0; k < rows.size(); ++k) {
      const doc::StandardOpen& o = rows[k];
      if (!group || group->text(What) != q(o.drawing)) {
        group = new QTreeWidgetItem(tree, {q(o.drawing)});
        group->setFirstColumnSpanned(true);
        group->setFlags(Qt::ItemIsEnabled);
        QFont bold = group->font(What);
        bold.setBold(true);
        group->setFont(What, bold);
      }
      const int usable = o.usable();
      auto* item = new QTreeWidgetItem(group);
      item->setData(What, Qt::UserRole, static_cast<int>(k));
      item->setText(What, q(o.what) + (o.where.empty() ? QString() : QStringLiteral("（") + joined(o.where, 3) + QStringLiteral("）")));
      item->setText(Sheets, joined(o.sheets, 4));
      item->setToolTip(Sheets, joined(o.sheets, 100));
      if (usable > 0) {
        item->setCheckState(What, picked.count(o.field) ? Qt::Checked : Qt::Unchecked);
      } else {
        item->setText(Value, tr("人が決める"));
        showMeaning(item, Value, Meaning::Attention);
        item->setText(Source, q(o.why));
      }
      const QString was = o.now.empty() ? QString() : tr("今 %1 → ").arg(q(o.now)), changed = o.now.empty() ? QString() : q(o.why) + QStringLiteral("　");
      if (!was.isEmpty()) {
        if (o.state != "standard") item->setText(What, item->text(What) + tr("　今 %1").arg(q(o.now)));  // (a row to choose from has no place for it in Value)
        showMeaning(item, What, Meaning::Attention);
      }
      if (o.state == "standard") {
        item->setText(Value, was + valueOf(o.choices.front().row));
        item->setText(Source, changed + paperOf(o.choices.front().row));
      } else if (usable > 0) {
        auto* box = new QComboBox;
        box->setObjectName(QStringLiteral("standardChoice_") + q(o.field));
        box->addItem(tr("選んでください（候補 %1 つ）").arg(usable));
        for (int c = 0; c < usable; ++c) {
          const doc::StandardRow& r = o.choices[static_cast<std::size_t>(c)].row;
          box->addItem(valueOf(r) + (r.confirm.empty() ? QString() : QStringLiteral("　― ") + q(r.confirm)));
          box->setItemData(c + 1, box->itemText(c + 1), Qt::ToolTipRole);
        }
        box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        box->setMinimumContentsLength(20);
        tree->setItemWidget(item, Value, box);
        const auto write = [item, box, changed, &o] { item->setText(Source, changed + (box->currentIndex() > 0 ? paperOf(o.choices[static_cast<std::size_t>(box->currentIndex() - 1)].row) : QString())); };
        for (int c = 0; c < usable; ++c)
          if (const auto was = chosen.find(o.field); was != chosen.end() && was->second == o.choices[static_cast<std::size_t>(c)].row.id) box->setCurrentIndex(c + 1);
        write();
        connect(box, &QComboBox::currentIndexChanged, &dialog, [&, item, write](int at) {
          write();
          item->setCheckState(What, at > 0 ? Qt::Checked : Qt::Unchecked);  // chosen: that is the person's word for it
          tree->setCurrentItem(item);
          tell();
        });
      }
      for (const int c : {static_cast<int>(What), static_cast<int>(Value), static_cast<int>(Source)}) item->setToolTip(c, item->text(c));
      if (!o.window.empty()) {
        auto* go = new QToolButton;
        go->setObjectName(QStringLiteral("standardGo_") + q(o.field.empty() ? o.what : o.field));
        go->setText(q(o.window));
        go->setToolButtonStyle(Qt::ToolButtonTextOnly);
        go->setAutoRaise(true);
        go->setToolTip(tr("「%1」を開く").arg(q(o.window)));
        tree->setItemWidget(item, Go, go);
        // (after the click is over: the window opened from it fills this list again, the button with it)
        connect(go, &QToolButton::clicked, &dialog, [&, k] { QTimer::singleShot(0, &dialog, [&, k] { if (k < rows.size()) open(rows[k]); }); });
      }
    }
    tree->expandAll();
    // Lane partshape1: what is drawn in its usual shape without an input, and where its sizes were read. Closed until asked for.
    auto* shapes = new QTreeWidgetItem(tree, {tr("入れなくても標準の形で描く部品と、寸法の出所（%1）").arg(doc::standardShapes().size())});
    shapes->setFirstColumnSpanned(true);
    shapes->setFlags(Qt::ItemIsEnabled);
    for (const doc::StandardShape& s : doc::standardShapes()) {
      auto* item = new QTreeWidgetItem(shapes, {q(s.part), q(s.sheets), q(s.sizes), q(s.url) + tr("（%1 に読んだ）").arg(q(s.read))});
      item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
      item->setData(What, Qt::UserRole + 1, q(s.assumed));
      for (const int c : {static_cast<int>(What), static_cast<int>(Value), static_cast<int>(Source)}) item->setToolTip(c, item->text(c));
    }
    filling = false;
    count->setText(tr("未入力 %1 件（標準で入れられる物 %2・人が決める物 %3）").arg(still).arg(standard).arg(still - standard) + (asked ? tr("・要確認 %1 件").arg(asked) : QString()));
    tell();
  };
  const auto make = [&] {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose->currentData().toString().toStdString();
    spec.cache = doc::sharedDrawingSetCache();
    const auto made = drawingSetWithWait(&dialog, modeler_.document(), spec);
    if (!made) return false;  // 中止
    error->setVisible(!*made);
    if (!*made) error->setText(tr("図面一式を作れませんでした：%1").arg(q(made->error())));
    set = *made ? std::move(**made) : doc::DrawingSet{};
    rows.clear();
    tree->clear();
    refill();
    return true;
  };
  connect(remake, &QPushButton::clicked, &dialog, [&] { make(); });
  connect(purpose, &QComboBox::activated, &dialog, [&] { make(); });
  connect(tree, &QTreeWidget::currentItemChanged, &dialog, [&] { if (!filling) tell(); });
  connect(tree, &QTreeWidget::itemChanged, &dialog, [&](QTreeWidgetItem*, int) { if (!filling) tell(); });
  connect(tree, &QTreeWidget::itemDoubleClicked, &dialog, [&](QTreeWidgetItem* item, int) {
    if (const doc::StandardOpen* o = rowOf(item)) QTimer::singleShot(0, &dialog, [&, one = *o] { open(one); });
  });
  connect(all, &QPushButton::clicked, &dialog, [&] {
    for (QTreeWidgetItem* i : itemsOf())
      if (const doc::StandardOpen* o = rowOf(i); o && o->state == "standard" && !o->sheets.empty()) i->setCheckState(What, Qt::Checked);
  });
  connect(put, &QPushButton::clicked, &dialog, [&] {
    std::vector<doc::StandardPick> picks;
    for (QTreeWidgetItem* i : itemsOf())
      if (const doc::StandardRow* r = i->checkState(What) == Qt::Checked ? pickOf(i) : nullptr) picks.push_back({rowOf(i)->field, r->id, !rowOf(i)->now.empty()});
    const Status done = doc::applyStandards(modeler_, picks);
    error->setVisible(!done);
    if (!done) return error->setText(q(done.message()));
    refreshPanels();
    refill();
    setStatus(tr("標準の仕様を %1 件入れました（Ctrl+Z で戻せます）").arg(static_cast<int>(picks.size())));
    detail->setText(tr("%1 件入れました。Ctrl+Z の 1 回で全部戻ります。図の注には「標準の仕様による値」と出所が出ます。").arg(static_cast<int>(picks.size())));
  });
  tree->header()->setStretchLastSection(false);
  tree->setColumnWidth(What, 290);
  tree->setColumnWidth(Sheets, 110);
  tree->setColumnWidth(Value, 330);
  tree->setColumnWidth(Source, 330);
  tree->setColumnWidth(Go, 230);
  dialog.resize(1320, 760);
  if (!make()) return;
  dialog.exec();
}
}  // namespace sbr::app
