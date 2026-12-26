#include "NumberFields.h"
#include "MeaningColors.h"

#include <cmath>

#include <QKeyEvent>
#include <QKeySequence>
#include <QLineEdit>
#include <QLocale>
#include <QTimer>
#include <QToolTip>

#include "sbr/Units.h"

namespace sbr::app {

QString normalizedNumberText(const QString& text) {
  QString s = text.normalized(QString::NormalizationForm_KC).trimmed();
  s.replace(QChar(0x2212), QLatin1Char('-'));  // − (minus sign)
  s.replace(QChar(0x30FC), QLatin1Char('-'));  // ー typed for a minus
  // Lane bugfix3 (review 28): 「1,690」 is a thousands comma where the point is the decimal point (Japan, the C locale), but in
  // a place whose decimal point is 「,」 (German...) the field shows 「1690,000 mm」 and 「1,5」 is one and a half: removing it
  // read 1690,000 as 1,690,000.
  if (QLocale().decimalPoint() == QLatin1Char(','))
    s.replace(QLatin1Char(','), QLatin1Char('.'));
  else
    s.remove(QLatin1Char(','));  // 1,690
  return s;
}

std::optional<double> lengthFromText(const QString& text) {
  const QString s = normalizedNumberText(text);
  if (s.isEmpty()) return std::nullopt;
  return units::parseLength(s.toStdString());
}

std::optional<double> numberFromText(const QString& text) {
  QString s = normalizedNumberText(text);
  for (const QString& unit : {QStringLiteral("%"), QStringLiteral("°"), QStringLiteral("度")})
    if (s.endsWith(unit)) s.chop(unit.size());
  s = s.trimmed();
  if (s.isEmpty()) return std::nullopt;
  bool ok = false;
  const double v = QLocale::c().toDouble(s, &ok);
  if (!ok || !std::isfinite(v)) return std::nullopt;
  return v;
}

NumberSpinBox::NumberSpinBox(Kind kind, QWidget* parent) : QDoubleSpinBox(parent), kind_(kind) {
  setCorrectionMode(QAbstractSpinBox::CorrectToPreviousValue);
  connect(lineEdit(), &QLineEdit::textEdited, this, [this] { typed_ = true; });
  connect(this, &QAbstractSpinBox::editingFinished, this, [this] { typed_ = false; });
  setToolTip(kind == Kind::Length    ? tr("mm で入れます。「1.69m」「169cm」のように単位を付けても、全角の数字でも入ります")
             : kind == Kind::Bearing ? tr("度分秒（5°15′30″、5度15分）でも、10 進の度（5.25）でも入ります。"
                                          "向きは「東へ」「西へ」か符号（＋が東へ）で")
                                     : tr("全角の数字でも入ります"));
  if (kind == Kind::Bearing) setDecimals(6);  // a second is 0.00028°
}

std::optional<double> NumberSpinBox::read(const QString& text) const {
  QString s = text;
  if (!prefix().isEmpty() && s.startsWith(prefix())) s.remove(0, prefix().size());
  const QString suffixWords = suffix().trimmed();
  QString n = normalizedNumberText(s);
  if (kind_ == Kind::Bearing) return units::parseBearing(n.toStdString());
  if (kind_ == Kind::Length || suffixWords == QStringLiteral("mm")) {
    // The field's own suffix (" mm") is the default unit: 「1650 mm」 is 1650. A unit typed before it (「1.69m mm」, the
    // suffix left in the field) is the one meant.
    if (!suffixWords.isEmpty() && n.endsWith(suffixWords)) {
      const QString rest = n.left(n.size() - suffixWords.size()).trimmed();
      if (const auto v = lengthFromText(rest)) return v;
    }
    return lengthFromText(n);
  }
  if (!suffixWords.isEmpty() && n.endsWith(normalizedNumberText(suffixWords))) n.chop(normalizedNumberText(suffixWords).size());
  return numberFromText(n);
}

QValidator::State NumberSpinBox::validate(QString& input, int& pos) const {
  Q_UNUSED(pos)
  // Lane bugfix3 (review 21): the text a field shows for its smallest value (setSpecialValueText: 「未入力」「自動」「なし」)
  // is a whole answer the spin box itself takes; judged as a number it was refused (red frame and 「…は数値として読めません」
  // on Enter in a field that had not been touched).
  if (!specialValueText().isEmpty() && input == specialValueText()) return QValidator::Acceptable;
  const auto v = read(input);
  // Anything may be typed on the way (「1.」「1.69m」 before the m): it is judged when the field is left (fixup).
  if (!v) return QValidator::Intermediate;
  if (*v < minimum() - 1e-9 || *v > maximum() + 1e-9) return QValidator::Intermediate;
  return QValidator::Acceptable;
}

QString NumberSpinBox::textFromValue(double value) const {
  if (kind_ == Kind::Bearing) return QString::fromStdString(units::formatBearing(value));
  return QDoubleSpinBox::textFromValue(value);
}

double NumberSpinBox::valueFromText(const QString& text) const {
  const auto v = read(text);
  return v ? *v : value();
}

void NumberSpinBox::fixup(QString& input) const {
  const auto v = read(input);
  const QString unit = kind_ == Kind::Length    ? tr("（例：1690、1.69m）")
                       : kind_ == Kind::Bearing ? tr("（例：西へ 5°15′、5°15′30″、-5.25）")
                                                : QString();
  if (!v) refuse(tr("「%1」は数値として読めません%2。元の値 %3 のままです").arg(input.trimmed(), unit, textFromValue(value())));
  else
    refuse(tr("%1 は、この欄の範囲（%2〜%3）の外です。元の値 %4 のままです")
               .arg(textFromValue(*v), textFromValue(minimum()), textFromValue(maximum()), textFromValue(value())));
  QDoubleSpinBox::fixup(input);
}

void NumberSpinBox::refuse(const QString& why) const {
  refusal_ = why;
  auto* self = const_cast<NumberSpinBox*>(this);
  // Shown after the spin box has finished with the text (a style change inside fixup made it read the text again, and
  // fixup again, without end).
  QTimer::singleShot(0, self, [self, why] {
    self->setStyleSheet(QStringLiteral("QDoubleSpinBox { border: 2px solid %1; }").arg(meaningFill(Meaning::Bad).name()));
    // Said at the field: which one is meant is where the words are.
    QToolTip::showText(self->mapToGlobal(QPoint(0, self->height())), why, self, QRect(), 6000);
    QTimer::singleShot(4000, self, [self] { self->setStyleSheet(QString()); });
  });
}

bool NumberSpinBox::event(QEvent* event) {
  if (event->type() == QEvent::ShortcutOverride && !typed_) {
    auto* key = static_cast<QKeyEvent*>(event);
    if (key->matches(QKeySequence::Undo) || key->matches(QKeySequence::Redo)) {
      event->ignore();  // not taken here: the window's 「元に戻す」 / 「やり直す」 gets it
      return false;
    }
  }
  return QDoubleSpinBox::event(event);
}

void NumberSpinBox::focusInEvent(QFocusEvent* event) {
  refusal_.clear();
  typed_ = false;  // lane panelfix1: what was typed before was taken, or given up with Esc
  QDoubleSpinBox::focusInEvent(event);
}

NumberSpinBox* makeLengthField(double value, QWidget* parent) {
  auto* spin = new NumberSpinBox(NumberSpinBox::Kind::Length, parent);
  spin->setRange(-1e9, 1e9);
  spin->setDecimals(3);
  spin->setSuffix(QObject::tr(" mm"));
  spin->setKeyboardTracking(false);
  spin->setValue(value);
  return spin;
}

}  // namespace sbr::app
