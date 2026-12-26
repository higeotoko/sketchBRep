#include "CheckTable.h"

#include <algorithm>

#include <QHeaderView>
#include <QStyle>
#include <QLabel>
#include <QResizeEvent>

namespace sbr::app {

CheckTable::CheckTable(QWidget* parent) : QTableWidget(parent) {
  setEditTriggers(QAbstractItemView::NoEditTriggers);
  setSelectionBehavior(QAbstractItemView::SelectRows);
  setSelectionMode(QAbstractItemView::SingleSelection);
  setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
  setMinimumHeight(180);
  verticalHeader()->setSectionsClickable(true);
  verticalHeader()->setToolTip(tr("▸ を押すと、同じ理由の場所をすべて並べます。もう一度押すと 1 行に戻ります"));
  connect(verticalHeader(), &QHeaderView::sectionClicked, this, &CheckTable::toggle);
  connect(this, &QTableWidget::currentCellChanged, this, [this] { sayRest(); });
}

void CheckTable::setNarrow(int wideFrom, const std::vector<int>& columns, QLabel* rest) {
  wideFrom_ = wideFrom;
  narrow_ = columns;
  rest_ = rest;
  rest_->setWordWrap(true);
  rest_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  // Its height is kept: choosing a row does not move the list (案 10 の約束と同じ).
  rest_->setMinimumHeight(rest_->fontMetrics().lineSpacing() * 4);
  rest_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
}

void CheckTable::setReasons(const QStringList& reasons) {
  reasons_ = reasons;
  showGroups();
  fitted_ = -1;
  fit();
}

int CheckTable::headOf(int row) const {
  if (row < 0 || row >= reasons_.size() || reasons_[row].isEmpty()) return row;
  while (row > 0 && reasons_[row - 1] == reasons_[row]) --row;
  return row;
}

std::vector<int> CheckTable::rowsFor(int row) const {
  std::vector<int> out{row};
  if (row < 0 || row >= reasons_.size() || headOf(row) != row || reasons_[row].isEmpty() || open_.count(reasons_[row])) return out;
  for (int next = row + 1; next < reasons_.size() && reasons_[next] == reasons_[row]; ++next) out.push_back(next);
  return out;
}

int CheckTable::shownRows() const {
  int n = 0;
  for (int row = 0; row < rowCount(); ++row) n += !isRowHidden(row);
  return n;
}

void CheckTable::toggle(int row) {
  const int head = headOf(row);
  if (head < 0 || head >= reasons_.size() || reasons_[head].isEmpty()) return;
  if (!open_.erase(reasons_[head])) open_.insert(reasons_[head]);
  showGroups();
  fitted_ = -1;
  fit();
  setCurrentCell(head, narrow_.empty() ? 0 : narrow_.back());
  emit folded();
}

void CheckTable::showGroups() {
  QStringList labels;
  for (int row = 0; row < rowCount(); ++row) {
    const int head = headOf(row);
    const bool listed = row < reasons_.size() && !reasons_[row].isEmpty();
    int n = 1;
    if (listed && head == row)
      while (row + n < reasons_.size() && reasons_[row + n] == reasons_[row]) ++n;
    const bool open = listed && open_.count(reasons_[row]);
    setRowHidden(row, head != row && !open);
    labels << (n > 1 ? (open ? tr("▾ %1 件") : tr("▸ %1 件")).arg(n) : head != row ? QStringLiteral("・") : QString());
  }
  setVerticalHeaderLabels(labels);
}

void CheckTable::fit() {
  if (wideFrom_ <= 0) return;
  const bool narrow = width() < wideFrom_;
  if (fitted_ == viewport()->width()) return;  // (a scroll bar come or gone too)
  const bool turned = fitted_ < 0 || wasNarrow_ != narrow;
  wasNarrow_ = narrow;
  fitted_ = viewport()->width();
  if (turned) {
    for (int c = 0; c < columnCount(); ++c) setColumnHidden(c, narrow && std::find(narrow_.begin(), narrow_.end(), c) == narrow_.end());
    setWordWrap(narrow);
    setHorizontalScrollBarPolicy(narrow ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    rest_->setVisible(narrow);
    if (!narrow)
      for (int row = 0; row < rowCount(); ++row) setRowHeight(row, verticalHeader()->defaultSectionSize());
  }
  if (!narrow || narrow_.empty()) return;
  int left = viewport()->width();
  for (std::size_t i = 0; i + 1 < narrow_.size(); ++i) {
    const int column = narrow_[i];
    int want = horizontalHeaderItem(column) ? horizontalHeader()->fontMetrics().horizontalAdvance(horizontalHeaderItem(column)->text()) + 14 : 40;
    for (int row = 0; row < rowCount(); ++row)
      if (!isRowHidden(row) && item(row, column)) want = std::max(want, QFontMetrics(font()).horizontalAdvance(item(row, column)->text()) + 12 + (item(row, column)->icon().isNull() ? 0 : style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, this) + 8));
    want = std::min(want, left * 2 / 5);
    setColumnWidth(column, want);
    left -= want;
  }
  setColumnWidth(narrow_.back(), std::max(80, left));
  for (int row = 0; row < rowCount(); ++row)
    if (!isRowHidden(row)) resizeRowToContents(row);
  sayRest();
}

void CheckTable::sayRest() {
  if (!rest_) return;
  const int row = currentRow();
  if (row < 0 || row >= rowCount()) {
    rest_->setText(tr("行を選ぶと、3D で光り、ここに場所と数値が出ます。ダブルクリックでそこへ寄せます"));
    return;
  }
  QStringList parts;
  const int n = static_cast<int>(rowsFor(row).size());
  if (n > 1) parts << tr("同じ理由が %1 件（左の ▸ で場所を並べる）").arg(n);
  for (int c = 0; c < columnCount(); ++c)
    if (std::find(narrow_.begin(), narrow_.end(), c) == narrow_.end() && item(row, c) && !item(row, c)->text().isEmpty())
      parts << tr("%1：%2").arg(horizontalHeaderItem(c) ? horizontalHeaderItem(c)->text() : QString(), item(row, c)->text());
  rest_->setText(parts.join(QStringLiteral("\n")));
}

void CheckTable::resizeEvent(QResizeEvent* event) {
  QTableWidget::resizeEvent(event);
  fit();
}

}  // namespace sbr::app
