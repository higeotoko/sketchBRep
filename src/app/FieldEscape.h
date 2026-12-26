#pragma once
// Lane panelfix1 (docs/lanes/panelfix1.md): Esc in a field of a panel gives up what is being typed. The panels take a value
// when its field is left (editingFinished), and Esc leaves the field for the view: the value half typed went into the model.
// The field worked in is remembered as it was when it was entered (or last taken: Enter, a pick), put back on Esc, and says
// nothing while it is left. A field left in any other way is taken as before.
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QWidget>
#include <vector>

namespace sbr::app {

class FieldEscape : public QObject {
 public:
  // The fields within `window`, but `other` (the measurement box has its own way with Esc).
  FieldEscape(QWidget* window, QWidget* other);

  // Esc: the field with the cursor as it was, the cursor then in `next`. True when there was something to give up.
  bool giveUp(QWidget* next);
  // The model changed under the field (an undo): what it shows now is what it goes back to, unless something is being typed.
  void again();

 private:
  void entered(QWidget* now);
  void remember();

  QWidget* window_;
  QPointer<QWidget> other_;
  QPointer<QWidget> field_;
  QString text_;
  double number_ = 0;
  std::vector<QMetaObject::Connection> taken_;
};

}  // namespace sbr::app
