// See SheetTable.h.
#include "SheetTable.h"

#include <algorithm>

#include <QApplication>
#include <QChildEvent>
#include <QClipboard>
#include <QHeaderView>
#include <QKeyEvent>

namespace sbr::app {
namespace {
// A spreadsheet's clipboard: tabs and lines; a cell with a line or a quote in it is in quotes. A line inside a cell becomes a space.
std::vector<QStringList> cellsOf(const QString& text) {
  std::vector<QStringList> out;
  QStringList row;
  QString cell;
  bool quoted = false, begun = false;
  const auto endCell = [&] { row << cell.trimmed(), cell.clear(), begun = false; };
  for (int i = 0; i < text.size(); ++i) {
    const QChar c = text[i];
    if (quoted) {
      if (c == QLatin1Char('"')) {
        if (i + 1 < text.size() && text[i + 1] == c) cell += c, ++i;
        else quoted = false;
      } else if (c != QLatin1Char('\r')) {
        cell += c == QLatin1Char('\n') ? QChar(QLatin1Char(' ')) : c;
      }
    } else if (c == QLatin1Char('"') && !begun) {
      quoted = begun = true;
    } else if (c == QLatin1Char('\t')) {
      endCell();
    } else if (c == QLatin1Char('\n')) {
      endCell();
      out.push_back(row), row.clear();
    } else if (c != QLatin1Char('\r')) {
      cell += c, begun = true;
    }
  }
  if (!cell.isEmpty() || !row.isEmpty()) endCell(), out.push_back(row);
  return out;
}
}  // namespace

SheetTable::SheetTable(const QStringList& headers, QWidget* parent) : QTableWidget(0, static_cast<int>(headers.size()), parent) {
  setHorizontalHeaderLabels(headers);
  setSelectionMode(QAbstractItemView::ExtendedSelection);
  setSelectionBehavior(QAbstractItemView::SelectItems);
  setEditTriggers(QAbstractItemView::AnyKeyPressed | QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
  setAlternatingRowColors(true);
  setTabKeyNavigation(true);
  viewport()->installEventFilter(this);  // the editors are its children
}

bool SheetTable::open(int row, int column) const {
  const QTableWidgetItem* i = item(row, column);
  return i && (i->flags() & Qt::ItemIsEditable);
}

void SheetTable::remember() {
  std::vector<QStringList> now;
  for (int r = 0; r < rowCount(); ++r) {
    QStringList row;
    for (int c = 0; c < columnCount(); ++c) row << (item(r, c) ? item(r, c)->text() : QString());
    now.push_back(row);
  }
  if (!steps_.empty() && steps_.back() == now) return;
  steps_.push_back(std::move(now));
  if (steps_.size() > 50) steps_.erase(steps_.begin());
}

void SheetTable::back() {
  while (!steps_.empty()) {
    const auto then = std::move(steps_.back());
    steps_.pop_back();
    bool changed = false;
    for (int r = 0; r < rowCount() && r < static_cast<int>(then.size()); ++r)
      for (int c = 0; c < columnCount(); ++c)
        if (open(r, c) && item(r, c)->text() != then[static_cast<std::size_t>(r)][c]) item(r, c)->setText(then[static_cast<std::size_t>(r)][c]), changed = true;
    if (changed) return;
  }
}

void SheetTable::copy() {
  const auto ranges = selectedRanges();
  if (ranges.isEmpty()) return;
  int top = rowCount(), left = columnCount(), bottom = -1, right = -1;
  for (const auto& r : ranges) top = std::min(top, r.topRow()), left = std::min(left, r.leftColumn()), bottom = std::max(bottom, r.bottomRow()), right = std::max(right, r.rightColumn());
  QStringList lines;
  for (int r = top; r <= bottom; ++r) {
    QStringList cells;
    for (int c = left; c <= right; ++c) cells << (item(r, c) && item(r, c)->isSelected() ? item(r, c)->text() : QString());
    lines << cells.join(QLatin1Char('\t'));
  }
  QApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
}

bool SheetTable::paste() {
  std::vector<QStringList> cells = cellsOf(QApplication::clipboard()->text());
  if (cells.empty() || currentRow() < 0) return false;
  int top = currentRow(), left = currentColumn();
  if (const auto ranges = selectedRanges(); ranges.size() == 1) top = ranges.front().topRow(), left = ranges.front().leftColumn();
  if (cells.front().front() == horizontalHeaderItem(left)->text()) cells.erase(cells.begin());  // the headings copied with them
  if (cells.empty()) return false;
  remember();
  int filled = 0, over = 0, others = 0;
  if (cells.size() == 1 && cells.front().size() == 1) {  // one value: into every cell chosen
    for (QTableWidgetItem* i : selectedItems())
      if (i->flags() & Qt::ItemIsEditable) i->setText(cells.front().front()), ++filled;
  } else {
    const int key = keyColumn_ - left;
    for (int r = 0; r < static_cast<int>(cells.size()); ++r) {
      const QStringList& row = cells[static_cast<std::size_t>(r)];
      if (top + r >= rowCount()) {
        ++over;
        continue;
      }
      if (key >= 0 && key < row.size() && item(top + r, keyColumn_) && row[key] != item(top + r, keyColumn_)->text()) {
        ++others;
        continue;
      }
      for (int c = 0; c < row.size() && left + c < columnCount(); ++c)
        if (open(top + r, left + c)) item(top + r, left + c)->setText(row[c]), ++filled;
    }
  }
  if (said) {
    QString words = tr("%1 個の欄に貼りました（Ctrl+Z で戻せます）。").arg(filled);
    if (others) words += tr("%1 行は、%2が違うので貼っていません。").arg(others).arg(horizontalHeaderItem(keyColumn_)->text());
    if (over) words += tr("%1 行は、表の下にはみ出したので貼っていません。").arg(over);
    said(words);
  }
  return true;
}

void SheetTable::clearChosen() {
  remember();
  for (QTableWidgetItem* i : selectedItems())
    if (i->flags() & Qt::ItemIsEditable) i->setText(QString());
}

void SheetTable::keyPressEvent(QKeyEvent* event) {
  if (event->matches(QKeySequence::Copy)) return copy();
  if (event->matches(QKeySequence::Paste)) return void(paste());
  if (event->matches(QKeySequence::Undo)) return back();
  if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) return clearChosen();
  if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {  // and not the window's OK
    if (state() == QAbstractItemView::EditingState) return event->accept();  // the editor's own: closeEditor goes down
    if (currentRow() + 1 < rowCount()) setCurrentCell(currentRow() + 1, currentColumn());
    return event->accept();
  }
  QTableWidget::keyPressEvent(event);
}

bool SheetTable::eventFilter(QObject* of, QEvent* event) {
  if (of == viewport()) {
    if (event->type() == QEvent::ChildAdded)
      if (QObject* child = static_cast<QChildEvent*>(event)->child(); child->isWidgetType()) child->installEventFilter(this);
  } else if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->matches(QKeySequence::Paste)) {
    // A block pasted while a cell is being written goes to the cells; a word goes into the one.
    const QString text = QApplication::clipboard()->text();
    const auto cells = cellsOf(text);
    if (cells.size() > 1 || (cells.size() == 1 && cells.front().size() > 1)) {
      QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
      QApplication::sendEvent(of, &escape);
      paste();
      return true;
    }
  }
  return QTableWidget::eventFilter(of, event);
}

void SheetTable::commitData(QWidget* editor) {
  remember();
  QTableWidget::commitData(editor);
}

void SheetTable::closeEditor(QWidget* editor, QAbstractItemDelegate::EndEditHint hint) {
  QTableWidget::closeEditor(editor, hint);
  if (hint == QAbstractItemDelegate::SubmitModelCache && currentRow() + 1 < rowCount()) setCurrentCell(currentRow() + 1, currentColumn());  // Enter
}

QModelIndex SheetTable::moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers) {
  if (action != MoveNext && action != MovePrevious) return QTableWidget::moveCursor(action, modifiers);
  const int step = action == MoveNext ? 1 : -1, all = rowCount() * columnCount();
  for (int at = currentRow() * columnCount() + currentColumn() + step; at >= 0 && at < all; at += step)
    if (open(at / columnCount(), at % columnCount())) return model()->index(at / columnCount(), at % columnCount());
  return currentIndex();
}
}  // namespace sbr::app
