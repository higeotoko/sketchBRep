// Lane partdetail2: see DetailInputsDialog.h.
#include "DetailInputsDialog.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <vector>

#include <nlohmann/json.hpp>

#include "Messages.h"
#include "sbr/doc/DetailInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StandardSpecs.h"

namespace sbr::app {
namespace {
QString tr(const char* text) { return QCoreApplication::translate("DetailInputsDialog", text); }
using Kind = doc::DetailField::Kind;
bool figure(const doc::DetailField& f) { return f.kind == Kind::Millimetres || f.kind == Kind::Ratio; }
QString shown(const doc::DetailValues& values, const doc::DetailField& f) {
  if (!figure(f)) return QString::fromStdString(values.words(f.key));
  const auto v = values.number(f.key);
  return v ? QString::number(*v, 'g', 10) : QString();
}
}  // namespace

void addDetailInputsRow(QFormLayout* form, const doc::Document& document, const doc::Object& object, std::function<void()> ask) {
  const auto fields = doc::detailFields(document, object);
  if (fields.empty()) return;
  const doc::DetailValues values = doc::detailValuesOf(object);
  const auto missing = std::count_if(fields.begin(), fields.end(), [&](const doc::DetailField& f) { return shown(values, f).isEmpty(); });
  auto* button = new QPushButton(missing ? tr("材・厚さ・留め方...（未入力 %1）").arg(missing) : tr("材・厚さ・留め方..."));
  button->setObjectName(QStringLiteral("detailInputs"));
  button->setEnabled(!object.locked);
  button->setToolTip(tr("%1：実施図の「部分詳細図」に出る材・厚さ・留め方を入れます。空の所は、図に「未入力」と出ます")
                         .arg(QString::fromStdString(doc::detailPartLabel(doc::detailPartOf(document, object)))));
  QObject::connect(button, &QPushButton::clicked, button, std::move(ask));
  form->addRow(tr("納まり"), button);
}

QString askDetailInputs(QWidget* parent, doc::Modeler& modeler, const doc::ObjectId& id) {
  const doc::Object* object = modeler.document().find(id);
  if (!object) return {};
  const auto fields = doc::detailFields(modeler.document(), *object);
  if (fields.empty()) return {};
  const doc::DetailValues values = doc::detailValuesOf(*object);
  const QString what = QString::fromStdString(doc::detailPartLabel(doc::detailPartOf(modeler.document(), *object)));

  QDialog dialog(parent);
  dialog.setObjectName(QStringLiteral("detailInputsDialog"));
  dialog.setWindowTitle(what);
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(tr("実施図の「部分詳細図」に出ます。長さは mm。決まっていない所は空のままにします（図に「未入力」と出ます）。"));
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* inside = new QWidget;
  auto* form = new QFormLayout(inside);
  QString known;
  for (const auto& [label, value] : doc::detailModelValues(modeler.document(), *object))
    known += (known.isEmpty() ? QString() : QStringLiteral("、")) + QString::fromStdString(label + " " + value);
  if (!known.isEmpty()) {
    auto* model = new QLabel(tr("モデルの値：%1（右の欄で変えます）").arg(known));
    model->setObjectName(QStringLiteral("detailModelValues"));
    model->setWordWrap(true);
    form->addRow(model);
  }
  struct Row {
    const doc::DetailField* field;
    QLineEdit* edit = nullptr;
    QComboBox* box = nullptr;
    QString before, standard, row = {};  // standard: the value put there from a row of the 標準の仕様, and that row
    QString now() const { return edit ? edit->text().trimmed() : box->currentData().toString(); }
  };
  std::vector<Row> rows;
  rows.reserve(fields.size());  // (the buttons keep their row's place)
  const std::string family = "detail." + doc::detailPartName(doc::detailPartOf(modeler.document(), *object)) + ".";
  // Lane stdspec2: the field with 「標準...」 beside it where the table of standards has a row: it only fills the field; it goes in,
  // with its source, by 「納まりを決める」.
  const auto withStandards = [&](QWidget* field, const doc::DetailField& f, std::size_t at) -> QWidget* {
    const auto choices = doc::standardChoices(modeler.document(), family + f.key + "#" + id);
    if (choices.empty()) return field;
    auto* both = new QWidget;
    auto* line = new QHBoxLayout(both);
    line->setContentsMargins(0, 0, 0, 0);
    line->addWidget(field, 1);
    auto* button = new QToolButton;
    button->setObjectName(QStringLiteral("detailStandard_") + QString::fromStdString(f.key));
    button->setText(tr("標準..."));
    button->setToolTip(tr("標準の仕様の候補から選びます。出所が残り、図の注に出ます"));
    button->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(button);
    menu->setToolTipsVisible(true);
    for (const doc::StandardChoice& c : choices) {
      const QString value = QString::fromStdString(c.row.value), unit = QString::fromStdString(c.row.unit), confirm = QString::fromStdString(c.row.confirm);
      auto* action = menu->addAction(value + (unit.isEmpty() ? QString() : QStringLiteral(" ") + unit) + (confirm.isEmpty() ? QString() : QStringLiteral("　― ") + confirm) +
                                     QStringLiteral("　［%1 %2］").arg(QString::fromStdString(doc::standardStandingWords(c.row.standing)), QString::fromStdString(c.row.origin())));
      action->setToolTip(QString::fromStdString(c.problem.empty() ? c.row.note : c.problem));
      action->setEnabled(c.problem.empty());
      QObject::connect(action, &QAction::triggered, &dialog, [&rows, at, value, row = QString::fromStdString(c.row.id)] {
        Row& r = rows[at];
        if (r.edit) r.edit->setText(value);
        else r.box->setCurrentIndex(std::max(0, r.box->findData(value)));
        r.standard = value, r.row = row;
      });
    }
    button->setMenu(menu);
    line->addWidget(button);
    return both;
  };
  std::string group;
  for (const doc::DetailField& f : fields) {
    if (f.group != group) {
      group = f.group;
      form->addRow(new QLabel(QStringLiteral("<b>%1</b>").arg(QString::fromStdString(group).toHtmlEscaped())));
    }
    Row row{&f};
    row.before = shown(values, f);
    const QString name = QStringLiteral("detail_") + QString::fromStdString(f.key), hint = QString::fromStdString(f.hint);
    if (f.kind == Kind::Choice) {
      row.box = new QComboBox;
      row.box->setObjectName(name);
      row.box->addItem(tr("未入力"), QString());
      for (const auto& [value, label] : f.choices) row.box->addItem(QString::fromStdString(label), QString::fromStdString(value));
      row.box->setCurrentIndex(std::max(0, row.box->findData(row.before)));
      row.box->setToolTip(hint);
      form->addRow(QString::fromStdString(f.label), withStandards(row.box, f, rows.size()));
    } else {
      row.edit = new QLineEdit(row.before);
      row.edit->setObjectName(name);
      row.edit->setPlaceholderText(hint.isEmpty() ? tr("未入力") : hint);
      row.edit->setToolTip(figure(f) ? tr("%1〜%2。%3").arg(f.least).arg(f.most).arg(hint) : hint);
      row.edit->setMinimumWidth(300);
      form->addRow(QString::fromStdString(f.label), withStandards(row.edit, f, rows.size()));
    }
    rows.push_back(row);
  }
  auto* scroll = new QScrollArea;
  scroll->setWidget(inside);
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  scroll->setMinimumWidth(inside->sizeHint().width() + 30);
  layout->addWidget(scroll, 1);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("納まりを決める"));
  layout->addWidget(buttons);
  dialog.resize(dialog.sizeHint().width(), std::min(720, inside->sizeHint().height() + 130));
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  int changed = 0;
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    nlohmann::json change = nlohmann::json::object();
    std::vector<doc::StandardPick> picks;
    for (const Row& r : rows) {
      const QString now = r.now();
      if (!r.row.isEmpty() && now == r.standard) {  // as the row has it: with its source (over one there was: that goes first)
        if (!r.before.isEmpty()) change[r.field->key] = nullptr;
        picks.push_back({family + r.field->key + "#" + id, r.row.toStdString()});
        continue;
      }
      if (now == r.before) continue;
      if (now.isEmpty()) {
        change[r.field->key] = nullptr;
      } else if (figure(*r.field)) {
        bool okay = false;
        const double v = now.toDouble(&okay);
        if (!okay) {
          QMessageBox::warning(&dialog, dialog.windowTitle(), tr("%1は数で入れます：%2").arg(QString::fromStdString(r.field->label), now));
          r.edit->setFocus();
          return;
        }
        change[r.field->key] = v;
      } else {
        change[r.field->key] = now.toStdString();
      }
    }
    if (!change.empty() || !picks.empty()) {
      auto& history = modeler.history();
      const int before = history.groupDepth();
      history.beginGroup("Detail Inputs");
      Status s = change.empty() ? Status::success() : doc::setDetailInputs(modeler, id, change.dump());
      if (s && !picks.empty()) s = doc::applyStandards(modeler, picks);
      if (!s) {
        history.abortTo(before);
        QMessageBox::warning(&dialog, dialog.windowTitle(), userMessage(QString::fromStdString(s.message())));
        return;
      }
      history.endGroup();
      changed = static_cast<int>(change.size() + picks.size());
      for (const doc::StandardPick& p : picks)
        if (change.contains(p.field.substr(family.size(), p.field.find('#') - family.size()))) --changed;  // one field, not two
    }
    dialog.accept();
  });
  dialog.exec();
  return changed ? tr("%1を %2 項目入れました（Ctrl+Z で戻せます）").arg(what).arg(changed) : QString();
}
}  // namespace sbr::app
