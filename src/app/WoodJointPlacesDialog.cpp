// Lane jointsize1 (docs/lanes/jointsize1.md): 継手の寸法を場所ごとに: every splice of the sills and beams with how it is cut now, by the building's
// values or its own; another kind or size goes in at the checked ones alone. As the window of the standards (StandardSpecsDialog.cpp): nothing
// is checked but what was picked in the view, a standard's row is chosen with where it was read, all go in together in one undo step.
#include "MainWindow.h"
#include "DetailInputsDialog.h"
#include "MeaningColors.h"
#include "StatusGuide.h"

#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <map>
#include <set>

#include "sbr/doc/StandardSpecs.h"
#include "sbr/doc/WoodJointPlaces.h"

namespace sbr::app {
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
QString trimmedMm(double v) { return QString::number(v, 'g', 6); }
enum Column { Where, Section, Cut, From };
}  // namespace

void MainWindow::showWoodJointPlacesDialog(const std::vector<doc::ObjectId>& picked) {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("woodJointPlacesDialog"));
  dialog.setWindowTitle(tr("継手の寸法を場所ごとに"));
  auto* layout = new QVBoxLayout(&dialog);
  layout->addWidget(new DetailNote(tr("土台・梁・桁の継手を 1 か所ずつ並べています。違う所だけチェックして、形か寸法を入れます。ほかは建物の値のままです。"),
                                   tr("建物の値は「構造・材料の入力」の「継手・仕口」で決めます。ここで入れた値は、その場所だけ、建物の値より先に使います。\n"
                                      "形（種類）を変えた所には、建物の寸法を使いません。その形の寸法を入れるまで「未入力」と出ます。\n"
                                      "人の値には根拠（だれが決めたか、加工図の名前と版）が要ります。候補にある標準の値を選ぶと、その出所が付きます。\n"
                                      "金物・緊結は、部材を選んで属性パネルの「継手の形・緊結」で決めます。このソフトは強さを確かめません。")));
  auto* tree = new QTreeWidget;
  tree->setObjectName(QStringLiteral("woodJointPlacesTree"));
  tree->setHeaderLabels({tr("場所"), tr("部材の幅×せい"), tr("今の形と寸法"), tr("どこの値")});
  tree->setUniformRowHeights(false);
  layout->addWidget(tree, 3);
  auto* box = new QGroupBox(tr("チェックした所に入れる値（空の欄は変えません）"));
  auto* boxLayout = new QVBoxLayout(box);
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  boxLayout->addWidget(scroll);
  layout->addWidget(box, 2);
  auto* error = new QLabel;
  error->setObjectName(QStringLiteral("woodJointPlacesError"));
  error->setWordWrap(true);
  showMeaning(error, Meaning::Bad);
  error->hide();
  layout->addWidget(error);
  auto* bottom = new QHBoxLayout;
  auto* gone = new QPushButton;
  gone->setObjectName(QStringLiteral("woodJointPlacesDropGone"));
  auto* back = new QPushButton;
  back->setObjectName(QStringLiteral("woodJointPlacesBuilding"));
  auto* put = new QPushButton;
  put->setObjectName(QStringLiteral("woodJointPlacesApply"));
  auto* close = new QPushButton(tr("閉じる"));
  for (QPushButton* b : {gone, back, put, close}) b->setAutoDefault(false);
  bottom->addWidget(gone);
  bottom->addStretch();
  bottom->addWidget(back);
  bottom->addWidget(put);
  bottom->addWidget(close);
  layout->addLayout(bottom);
  connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);

  std::vector<doc::WoodJointPlace> places;
  std::map<std::string, QComboBox*> fields;  // of the checked ones' group
  QLineEdit* source = nullptr;
  QFormLayout* form = nullptr;
  QString shown;  // the group the fields are of
  bool filling = false;
  std::set<std::string> checked;  // the marks
  for (const doc::ObjectId& id : picked) checked.insert(id);
  const auto rows = [&] {
    std::vector<QTreeWidgetItem*> out;
    for (int g = 0; g < tree->topLevelItemCount(); ++g)
      for (int i = 0; i < tree->topLevelItem(g)->childCount(); ++i) out.push_back(tree->topLevelItem(g)->child(i));
    return out;
  };
  const auto placeOf = [&](const QTreeWidgetItem* i) -> const doc::WoodJointPlace& { return places[static_cast<std::size_t>(i->data(Where, Qt::UserRole).toInt())]; };
  const auto chosen = [&] {
    std::vector<const doc::WoodJointPlace*> out;
    for (const QTreeWidgetItem* i : rows())
      if (i->checkState(Where) == Qt::Checked) out.push_back(&placeOf(i));
    return out;
  };
  // The fields the kind there has: the one typed now, else theirs.
  const auto fit = [&] {
    if (!form) return;
    const auto at = chosen();
    const auto kindBox = fields.find(shown.toStdString() + "_kind");
    std::string kind = kindBox == fields.end() ? std::string() : kindBox->second->currentText().trimmed().toStdString();
    if (kind.empty() && !at.empty()) kind = at.front()->kind.words;
    for (const auto& [key, field] : fields)
      if (const doc::WoodJointField* f = doc::woodJointField(key)) form->setRowVisible(field, key == shown.toStdString() + "_kind" || kind.empty() || doc::woodJointFieldOf(*f, kind));
  };
  const auto fieldsOf = [&](const std::string& group) {
    shown = q(group);
    fields.clear();
    source = nullptr, form = nullptr;
    auto* page = new QWidget;
    if (group.empty()) {
      auto* none = new QVBoxLayout(page);
      none->addWidget(new QLabel(tr("上の表で、変える継手にチェックします（土台と梁は別々に）。")));
      none->addStretch(1);
      scroll->setWidget(page);
      return;
    }
    form = new QFormLayout(page);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    const doc::WoodJoints building = doc::woodJointsOf(modeler_.document());
    for (const doc::WoodJointField& f : doc::woodJointFields()) {
      if (f.group != group) continue;
      auto* combo = new QComboBox;
      combo->setObjectName(QStringLiteral("place_") + q(f.key));
      combo->setEditable(true);
      combo->addItem(QString());
      for (const std::string& c : f.choices) combo->addItem(q(c));
      for (const doc::StandardChoice& c : doc::standardChoices(modeler_.document(), "wood_joints." + f.key)) {
        if (!c.problem.empty() || c.row.standing == "law_minimum") continue;
        combo->addItem(q(c.row.value) + (c.row.unit.empty() ? QString() : QStringLiteral(" ") + q(c.row.unit)) + tr("［標準：%1］").arg(q(c.row.origin())), q(c.row.id));
        combo->setItemData(combo->count() - 1, (c.row.confirm.empty() ? QString() : tr("確かめる：%1\n").arg(q(c.row.confirm))) + q(c.row.origin()) + QStringLiteral("［") + q(doc::standardStandingWords(c.row.standing)) + QStringLiteral("］"), Qt::ToolTipRole);
      }
      combo->setCurrentIndex(0);
      const QString now = q(building.words(f.key));
      combo->lineEdit()->setPlaceholderText((now.isEmpty() ? tr("建物の値は 未入力") : tr("建物の値：%1").arg(now)) + (f.hint.empty() ? QString() : QStringLiteral("　") + q(f.hint)));
      combo->setToolTip(q(f.hint));
      form->addRow(q(f.label) + (f.number ? tr("（mm）") : QString()), combo);
      fields[f.key] = combo;
      if (f.key == group + "_kind") connect(combo, &QComboBox::currentTextChanged, &dialog, [&] { fit(); });
    }
    source = new QLineEdit;
    source->setObjectName(QStringLiteral("place_source"));
    source->setMaxLength(100);
    source->setPlaceholderText(tr("だれが決めたか、プレカット工場の加工図・仕様書の名前と版など"));
    form->addRow(tr("根拠"), source);
    scroll->setWidget(page);
    fit();
  };
  const auto tell = [&] {
    const auto at = chosen();
    std::set<std::string> groups;
    int own = 0;
    for (const doc::WoodJointPlace* p : at) groups.insert(p->group), own += !p->own.values.empty();
    const std::string group = groups.size() == 1 ? *groups.begin() : std::string();
    if (!scroll->widget() || shown != q(group)) fieldsOf(group);
    else fit();
    put->setText(tr("チェックした %1 か所に入れる").arg(static_cast<int>(at.size())));
    put->setEnabled(groups.size() == 1);
    back->setText(tr("チェックした所を建物の値に戻す（%1 か所）").arg(own));
    back->setEnabled(own > 0);
  };
  const auto refill = [&] {
    places = doc::woodJointPlaces(modeler_.document());
    filling = true;
    tree->clear();
    std::map<std::string, QTreeWidgetItem*> groups;
    for (std::size_t k = 0; k < places.size(); ++k) {
      const doc::WoodJointPlace& p = places[k];
      auto& group = groups[p.group];
      if (!group) {
        group = new QTreeWidgetItem(tree, {QString::fromUtf8(doc::woodJointGroupLabel(p.group))});
        group->setFlags(Qt::ItemIsEnabled);
        QFont bold = group->font(Where);
        bold.setBold(true);
        group->setFont(Where, bold);
      }
      auto* item = new QTreeWidgetItem(group);
      item->setData(Where, Qt::UserRole, static_cast<int>(k));
      item->setText(Where, q(p.where));
      item->setCheckState(Where, checked.count(p.joint) || checked.count(p.member) ? Qt::Checked : Qt::Unchecked);
      item->setText(Section, trimmedMm(p.w) + QStringLiteral("×") + trimmedMm(p.d));
      QString open;
      for (const std::string& l : p.open) open += (open.isEmpty() ? QString() : QStringLiteral("・")) + q(l);
      const QString words = p.kind.from == "specs" ? tr("構造の仕様の言葉による") + (p.words().empty() ? QString() : QStringLiteral("・") + q(p.words())) : q(p.words());
      item->setText(Cut, (words.isEmpty() ? tr("未入力") : words) + (open.isEmpty() ? QString() : tr("　未入力：%1").arg(open)));
      if (words.isEmpty() || !open.isEmpty()) showMeaning(item, Cut, Meaning::Attention);
      QString from = p.own.values.empty() ? (words.isEmpty() ? QString() : p.kind.from == "member" ? tr("形はこの部材の選び、寸法は建物の値") : tr("建物の値")) : tr("この場所だけ");
      if (!p.own.source.empty()) from += QStringLiteral("：") + q(p.own.source);
      for (const auto& [field, mark] : p.own.marks) from += tr("　%1＝標準（%2 %3）").arg(q(doc::woodJointField(field)->label), q(mark.value("source", std::string())), q(mark.value("at", std::string())));
      if (!p.kind.conflict.empty()) from += tr("　要確認：%1").arg(q(p.kind.conflict)), showMeaning(item, From, Meaning::Attention);
      item->setText(From, from);
      for (const int c : {static_cast<int>(Where), static_cast<int>(Cut), static_cast<int>(From)}) item->setToolTip(c, item->text(c));
    }
    tree->expandAll();
    filling = false;
    const int left = static_cast<int>(doc::woodJointPlacesGone(modeler_.document()).size());
    gone->setVisible(left > 0);
    gone->setText(tr("モデルに無くなった継手の値 %1 件を消す").arg(left));
    if (places.empty()) error->setText(tr("継手の印（▽）がありません。架構を作ると、定尺より長い土台・梁に付きます。")), error->show();
    tell();
  };
  const auto apply = [&](const doc::WoodJointPlacesEdit& edit, const QString& done) {
    const Status s = doc::setWoodJointPlaces(modeler_, edit);
    error->setVisible(!s);
    if (!s) return error->setText(q(s.message()));
    refreshPanels();
    shown = QStringLiteral("-");  // the fields empty again
    refill();
    setStatus(done);
  };
  connect(tree, &QTreeWidget::itemChanged, &dialog, [&](QTreeWidgetItem* item, int column) {
    if (filling || column != Where || !item->parent()) return;
    const doc::WoodJointPlace& p = placeOf(item);
    if (item->checkState(Where) == Qt::Checked) checked.insert(p.joint);
    else checked.erase(p.joint);
    tell();
  });
  const auto marks = [&](bool own) {
    std::vector<std::string> out;
    for (const doc::WoodJointPlace* p : chosen())
      if (!own || !p->own.values.empty()) out.push_back(p->joint);
    return out;
  };
  connect(put, &QPushButton::clicked, &dialog, [&] {
    doc::WoodJointPlacesEdit edit;
    edit.ids = marks(false);
    for (const auto& [key, combo] : fields) {
      if (!form->isRowVisible(combo)) continue;
      const QString text = combo->currentText().trimmed();
      if (text.isEmpty()) continue;
      const int at = combo->findText(combo->currentText());
      if (const QString row = at >= 0 ? combo->itemData(at).toString() : QString(); !row.isEmpty()) edit.rows[key] = row.toStdString();
      else edit.values[key] = text.toStdString();
    }
    if (source && !source->text().trimmed().isEmpty()) edit.source = source->text().trimmed().toStdString();
    apply(edit, tr("継手 %1 か所の形・寸法を変えました（Ctrl+Z で戻せます）").arg(static_cast<int>(edit.ids.size())));
  });
  connect(back, &QPushButton::clicked, &dialog, [&] {
    doc::WoodJointPlacesEdit edit;
    edit.ids = marks(true), edit.building = true;
    apply(edit, tr("継手 %1 か所を建物の値に戻しました（Ctrl+Z で戻せます）").arg(static_cast<int>(edit.ids.size())));
  });
  connect(gone, &QPushButton::clicked, &dialog, [&] {
    doc::WoodJointPlacesEdit edit;
    edit.dropGone = true;
    apply(edit, tr("無くなった継手の値を消しました（Ctrl+Z で戻せます）"));
  });
  tree->setColumnWidth(Where, 300);
  tree->setColumnWidth(Section, 120);
  tree->setColumnWidth(Cut, 420);
  dialog.resize(1160, 760);
  refill();
  // (a member picked: its marks are what is checked from here on)
  std::set<std::string> now;
  for (const doc::WoodJointPlace* p : chosen()) now.insert(p->joint);
  checked = std::move(now);
  for (QTreeWidgetItem* i : rows())
    if (i->checkState(Where) == Qt::Checked) {
      tree->scrollToItem(i, QAbstractItemView::PositionAtCenter);
      break;
    }
  dialog.exec();
}
}  // namespace sbr::app
