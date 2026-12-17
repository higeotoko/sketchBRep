#pragma once
// Lane persona1b (docs/lanes/persona1b.md, the persona check G-06・G-08・G-13): the number fields' one rule.
// 「1.69m」 typed in an opening's width became a width of 1 mm with nothing said (the field took 1.69 as mm and the least
// width 1 for it); full-width 「４００」 stayed as words. Every number field now:
// - takes full-width digits and signs (１６９０、４１．４１、－５), as typed with the Japanese input method on;
// - a length field takes the unit: mm (as without one), cm, m (1.69m = 1690), as the levels' and grids' windows did;
// - takes nothing it cannot read, and nothing out of its range: the value stays as it was, the field turns red and says
//   why under the field (a tooltip there), and nothing in the model changes.

#include <optional>

#include <QDoubleSpinBox>
#include <QString>

namespace sbr::app {

// Full-width digits, point, comma, signs, percent and letters to ASCII (NFKC); spaces trimmed.
QString normalizedNumberText(const QString& text);
// A length in mm from what was typed: 「1690」「1690mm」「169cm」「1.69m」「１．６９ｍ」; none when it is not one.
std::optional<double> lengthFromText(const QString& text);
// A plain number: 「400」「400%」「４００」「-5.25」「45°」; none when it is not one.
std::optional<double> numberFromText(const QString& text);

class NumberSpinBox : public QDoubleSpinBox {
  Q_OBJECT
 public:
  // Bearing (G-18): degrees clockwise from the drawing's up, as a survey gives them: 「5°15′」「西へ 5°15′」「-5.25」; shown
  // as 「東へ 5°15′」 / 「西へ 5°15′」.
  enum class Kind { Length, Plain, Bearing };
  explicit NumberSpinBox(Kind kind, QWidget* parent = nullptr);
  Kind kind() const { return kind_; }
  // Why the last text was not taken (empty when it was).
  QString refusal() const { return refusal_; }

 protected:
  QValidator::State validate(QString& input, int& pos) const override;
  double valueFromText(const QString& text) const override;
  QString textFromValue(double value) const override;
  void fixup(QString& input) const override;
  void focusInEvent(QFocusEvent* event) override;
  // G-17: Ctrl+Z / Ctrl+Y with nothing typed since the value was taken go to the model's undo, not the field's.
  bool event(QEvent* event) override;

 private:
  std::optional<double> read(const QString& text) const;  // the text less the prefix / suffix
  void refuse(const QString& why) const;
  Kind kind_;
  mutable QString refusal_;
  bool typed_ = false;  // typed since the value was last taken
};

// The fields made before (a QDoubleSpinBox with " mm"): what a length field of the properties is made with.
NumberSpinBox* makeLengthField(double value, QWidget* parent = nullptr);

}  // namespace sbr::app
