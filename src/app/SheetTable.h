// Lane finishspec1 (docs/lanes/finishspec1.md): a table one types into as in a spreadsheet: a key starts the cell, Enter goes down, Tab goes to the
// next cell to fill (the fixed ones are passed over), Ctrl+C and Ctrl+V take and put a block of cells (a spreadsheet's), Delete empties
// the chosen cells, Ctrl+Z takes back the last of these while the window is open.
#pragma once
#include <functional>
#include <vector>

#include <QTableWidget>

namespace sbr::app {
class SheetTable : public QTableWidget {
 public:
  explicit SheetTable(const QStringList& headers, QWidget* parent = nullptr);
  // A pasted block that covers this column fills only the rows whose words there are the same: a block copied from here, filled in
  // elsewhere and sorted, does not go to another row's material.
  void setKeyColumn(int column) { keyColumn_ = column; }
  std::function<void(const QString&)> said;  // what a paste left out, or how to go back
  void forgetSteps() { steps_.clear(); }     // the rows are others now

 protected:
  void keyPressEvent(QKeyEvent* event) override;
  bool eventFilter(QObject* of, QEvent* event) override;
  void closeEditor(QWidget* editor, QAbstractItemDelegate::EndEditHint hint) override;
  void commitData(QWidget* editor) override;
  QModelIndex moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers) override;

 private:
  bool open(int row, int column) const;  // to be written in
  void remember();
  void copy();
  bool paste();
  void clearChosen();
  void back();
  int keyColumn_ = -1;
  std::vector<std::vector<QStringList>> steps_;
};
}  // namespace sbr::app
