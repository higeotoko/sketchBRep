#include "FieldEscape.h"

#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QTextEdit>

namespace sbr::app {
namespace {

// The line a number field or an editable list is typed in; a line itself; none for the others.
QLineEdit* lineOf(QWidget* field) {
  if (auto* line = qobject_cast<QLineEdit*>(field)) return line;
  if (auto* box = qobject_cast<QComboBox*>(field)) return box->lineEdit();
  if (qobject_cast<QAbstractSpinBox*>(field)) return field->findChild<QLineEdit*>();
  return nullptr;
}

QString textOf(QWidget* field) {
  if (const auto* line = lineOf(field)) return line->text();
  if (const auto* plain = qobject_cast<QPlainTextEdit*>(field)) return plain->toPlainText();
  if (const auto* rich = qobject_cast<QTextEdit*>(field)) return rich->toPlainText();
  return {};
}

double numberOf(QWidget* field) {
  if (const auto* spin = qobject_cast<QDoubleSpinBox*>(field)) return spin->value();
  if (const auto* spin = qobject_cast<QSpinBox*>(field)) return spin->value();
  return 0;
}

}  // namespace

FieldEscape::FieldEscape(QWidget* window, QWidget* other) : QObject(window), window_(window), other_(other) {
  connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* now) { entered(now); });
}

void FieldEscape::entered(QWidget* now) {
  for (const auto& c : taken_) disconnect(c);
  taken_.clear();
  field_ = nullptr;
  if (!now || now == other_ || !window_->isAncestorOf(now)) return;
  if (auto* parent = now->parentWidget(); qobject_cast<QLineEdit*>(now) && parent &&
                                          (qobject_cast<QAbstractSpinBox*>(parent) || qobject_cast<QComboBox*>(parent)))
    now = parent;
  auto* line = lineOf(now);
  // A list that is only picked from has nothing half done: a pick is taken at once.
  if (!line && !qobject_cast<QPlainTextEdit*>(now) && !qobject_cast<QTextEdit*>(now)) return;
  field_ = now;
  remember();
  if (auto* spin = qobject_cast<QAbstractSpinBox*>(now))
    taken_.push_back(connect(spin, &QAbstractSpinBox::editingFinished, this, [this] { remember(); }));
  else if (line)
    taken_.push_back(connect(line, &QLineEdit::editingFinished, this, [this] { remember(); }));
  if (auto* box = qobject_cast<QComboBox*>(now)) taken_.push_back(connect(box, &QComboBox::activated, this, [this] { remember(); }));
}

void FieldEscape::remember() {
  if (!field_) return;
  text_ = textOf(field_);
  number_ = numberOf(field_);
}

void FieldEscape::again() {
  if (!field_) return;
  if (const auto* line = lineOf(field_); line && !line->isModified()) remember();
}

bool FieldEscape::giveUp(QWidget* next) {
  const QPointer<QWidget> field = field_;
  if (!field || !field->hasFocus()) {
    next->setFocus();
    return false;
  }
  const QString was = text_;
  const double number = number_;
  const bool typed = textOf(field) != was || numberOf(field) != number;
  if (typed) {  // told as any change of the field: what follows its text or its value goes back with it
    if (auto* spin = qobject_cast<QDoubleSpinBox*>(field)) spin->setValue(number);
    else if (auto* whole = qobject_cast<QSpinBox*>(field)) whole->setValue(static_cast<int>(number));
    else if (auto* plain = qobject_cast<QPlainTextEdit*>(field)) plain->setPlainText(was);
    else if (auto* rich = qobject_cast<QTextEdit*>(field)) rich->setPlainText(was);
    if (auto* line = field ? lineOf(field) : nullptr; line && line->text() != was) line->setText(was);
  }
  // Left without a word: nothing is to be taken.
  const QPointer<QLineEdit> line = field ? lineOf(field) : nullptr;
  const bool fieldQuiet = field && field->blockSignals(true);
  const bool lineQuiet = line && line->blockSignals(true);
  next->setFocus();
  if (line) line->blockSignals(lineQuiet);
  if (field) field->blockSignals(fieldQuiet);
  return typed;
}

}  // namespace sbr::app
