#include "NumberFields.h"  // lane persona1b (G-06)
#include "SiteInputDialogs.h"

#include <algorithm>
#include <functional>

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

namespace sbr::app {
namespace {

// The window with `field` (may be null) and the source line; OK only with a source when `needSource`.
std::optional<SourcedValue> run(QWidget* parent, const QString& title, const QString& what, const QString& valueLabel, QWidget* field,
                                const QString& sourceLabel, const QString& previousSource, bool needSource,
                                const std::function<void(SourcedValue&)>& read, int noSourceFor = -1,
                                const std::optional<SameAs>& same = std::nullopt) {
  QDialog dialog(parent);
  dialog.setObjectName(QStringLiteral("sourcedValueDialog"));
  dialog.setWindowTitle(title);
  auto* form = new QFormLayout(&dialog);
  if (!what.isEmpty()) {
    auto* words = new QLabel(what);
    words->setWordWrap(true);
    form->addRow(words);
  }
  if (field) form->addRow(valueLabel, field);
  QPushButton* take = nullptr;
  if (same) {
    take = new QPushButton(same->words);
    take->setObjectName(QStringLiteral("sourcedValueSame"));
    take->setAutoDefault(false);
    form->addRow(QString(), take);
  }
  auto* source = new QLineEdit(previousSource);
  source->setObjectName(QStringLiteral("sourcedValueSource"));
  source->setPlaceholderText(QObject::tr("例：測量図（令和8年1月）・都市計画図"));
  form->addRow(sourceLabel, source);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(QObject::tr("これに決める"));
  auto* ok = buttons->button(QDialogButtonBox::Ok);
  // docs/lanes/uxreview1.md: OK was grey without a word of why.
  auto* why = new QLabel(QObject::tr("確認に使った資料を書くと「これに決める」を押せます"));
  why->setObjectName(QStringLiteral("sourcedValueWhy"));
  why->setWordWrap(true);
  form->addRow(why);
  auto* choice = qobject_cast<QComboBox*>(field);
  if (take && choice)
    QObject::connect(take, &QPushButton::clicked, &dialog, [choice, source, given = *same] {
      choice->setCurrentIndex(given.choice);
      if (source->text().trimmed().isEmpty()) source->setText(given.source);
    });
  const auto enable = [ok, why, needSource, source, choice, noSourceFor] {
    const bool ready = !needSource || !source->text().trimmed().isEmpty() || (choice && choice->currentIndex() == noSourceFor);
    ok->setEnabled(ready);
    why->setVisible(!ready);
  };
  enable();
  if (choice) QObject::connect(choice, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, enable);
  QObject::connect(source, &QLineEdit::textChanged, &dialog, enable);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  form->addRow(buttons);
  if (dialog.exec() != QDialog::Accepted) return std::nullopt;
  SourcedValue out;
  out.source = source->text().trimmed();
  if (read) read(out);
  return out;
}

}  // namespace

std::optional<SourcedValue> askSource(QWidget* parent, const QString& title, const QString& what, const QString& sourceLabel,
                                      const QString& previousSource, bool needSource) {
  return run(parent, title, what, QString(), nullptr, sourceLabel, previousSource, needSource, {});
}

std::optional<SourcedValue> askChoiceWithSource(QWidget* parent, const QString& title, const QString& what, const QString& valueLabel,
                                                const QStringList& labels, int current, const QString& sourceLabel,
                                                const QString& previousSource, bool needSource, int noSourceFor,
                                                const std::optional<SameAs>& same) {
  auto* box = new QComboBox;
  box->setObjectName(QStringLiteral("sourcedValueChoice"));
  box->addItems(labels);
  box->setCurrentIndex(std::clamp(current, 0, static_cast<int>(labels.size()) - 1));
  return run(parent, title, what, valueLabel, box, sourceLabel, previousSource, needSource,
             [box](SourcedValue& out) { out.choice = box->currentIndex(); }, noSourceFor, same);
}

std::optional<SourcedValue> askNumberWithSource(QWidget* parent, const QString& title, const QString& what, const QString& valueLabel,
                                                double value, double min, double max, int decimals, const QString& suffix,
                                                const QString& sourceLabel, const QString& previousSource, bool needSource,
                                                bool bearing) {
  auto* spin = new NumberSpinBox(bearing ? NumberSpinBox::Kind::Bearing : NumberSpinBox::Kind::Plain);
  spin->setObjectName(QStringLiteral("sourcedValueNumber"));
  spin->setRange(min, max);
  if (!bearing) spin->setDecimals(decimals);
  spin->setSuffix(suffix);
  spin->setValue(value);
  return run(parent, title, what, valueLabel, spin, sourceLabel, previousSource, needSource,
             [spin](SourcedValue& out) { out.number = spin->value(); });
}

QStringList roadKinds() {
  // 建築基準法 第42条（e-Gov 325AC0000000201、2026-11-24 施行の版、2026-12-18 読んだ）の項・号と、その道の要点.
  return {QObject::tr("法42条1項1号（道路法による道路）"),
          QObject::tr("法42条1項2号（都市計画法・土地区画整理法などによる道路）"),
          QObject::tr("法42条1項3号（この章の規定が適用された際に現に存在した道）"),
          QObject::tr("法42条1項4号（事業計画のある道路で特定行政庁が指定したもの）"),
          QObject::tr("法42条1項5号（位置の指定を受けた道：位置指定道路）"),
          QObject::tr("法42条2項（幅員 4 m 未満で特定行政庁が指定した道：2項道路）")};
}

QComboBox* roadKindBox(const QString& current, QWidget* parent) {
  auto* box = new QComboBox(parent);
  box->setEditable(true);  // words of one's own (法42条4項 など) stay possible
  box->addItems(roadKinds());
  box->setCurrentIndex(-1);
  box->setEditText(current);
  box->lineEdit()->setObjectName(QStringLiteral("siteRoadKindText"));
  box->lineEdit()->setPlaceholderText(QObject::tr("選ぶか書く（例：法42条1項1号）"));
  return box;
}

}  // namespace sbr::app
