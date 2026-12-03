// Lane uifix (docs/lanes/uifix.md): see TableColumns.h.
#include "TableColumns.h"

#include <QAbstractItemModel>
#include <QEvent>
#include <QHeaderView>
#include <QPointer>
#include <QStyle>
#include <QTableView>
#include <QTimer>

#include <algorithm>

namespace sbr::app {
namespace {

// QTableView::resizeColumnToContents takes the larger of the header's hint and the cells' (QTableView's
// sizeHintForColumn counts a cell's widget's sizeHint, so a combo box is as wide as its longest choice).
int needed(QTableView* table, int column) {
  const QAbstractItemView* view = table;  // sizeHintForColumn is public here
  return std::max(view->sizeHintForColumn(column), table->horizontalHeader()->sectionSizeHint(column));
}

class ColumnFitter : public QObject {
 public:
  explicit ColumnFitter(QTableView* table) : QObject(table), table_(table) {
    QHeaderView* header = table->horizontalHeader();
    // The header's own stretch of the last column was not redone for a table on a tab opened later (the right of
    // the table stayed empty), so the last column is sized here: the rest of the width, or its words if wider.
    stretch_ = header->stretchLastSection();
    header->setStretchLastSection(false);
    table->installEventFilter(this);
    table->viewport()->installEventFilter(this);
    connect(table->model(), &QAbstractItemModel::rowsInserted, this, &ColumnFitter::growLater);
    connect(table->model(), &QAbstractItemModel::dataChanged, this, &ColumnFitter::growLater);
    connect(table->model(), &QAbstractItemModel::modelReset, this, &ColumnFitter::growLater);
    connect(header, &QHeaderView::sectionResized, this, [this](int column) {
      if (!busy_ && column != lastColumn()) fillLater();  // the person dragged a column: the last one follows
    });
  }

  void fit() {
    if (!table_) return;
    busy_ = true;
    table_->resizeColumnsToContents();
    busy_ = false;
    fillLast();
  }

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override {
    if (!table_) return false;
    if (watched == table_ && event->type() == QEvent::Show && !shown_) {
      shown_ = true;
      fit();  // the style and the fonts are final once shown
    } else if (watched == table_->viewport() && event->type() == QEvent::Resize) {
      fillLater();
    }
    return QObject::eventFilter(watched, event);
  }

 private:
  int lastColumn() const {
    const QHeaderView* header = table_->horizontalHeader();
    for (int v = header->count() - 1; v >= 0; --v)
      if (const int c = header->logicalIndex(v); !header->isSectionHidden(c)) return c;
    return -1;
  }

  void fillLast() {
    if (!table_ || !stretch_) return;
    const int last = lastColumn();
    if (last < 0) return;
    QHeaderView* header = table_->horizontalHeader();
    const int others = header->length() - header->sectionSize(last);
    const int want = std::max(needed(table_, last), table_->viewport()->width() - others);
    if (want != header->sectionSize(last)) {
      busy_ = true;
      header->resizeSection(last, want);
      busy_ = false;
    }
  }

  void fillLater() {
    QTimer::singleShot(0, this, [this] { fillLast(); });
  }

  // A cell's widget is set after its row is inserted, so the width is looked at once the event loop runs.
  void growLater() {
    if (pending_) return;
    pending_ = true;
    QTimer::singleShot(0, this, [this] {
      pending_ = false;
      if (!table_) return;
      QHeaderView* header = table_->horizontalHeader();
      busy_ = true;
      for (int c = 0; c < header->count(); ++c)
        if (!header->isSectionHidden(c))
          if (const int w = needed(table_, c); w > header->sectionSize(c)) header->resizeSection(c, w);
      busy_ = false;
      fillLast();
    });
  }

  QPointer<QTableView> table_;
  bool stretch_ = false;
  bool shown_ = false;
  bool pending_ = false;
  bool busy_ = false;
};

}  // namespace

void fitColumnsToContents(QTableView* table) {
  if (!table || !table->model()) return;
  for (QObject* child : table->children())
    if (auto* fitter = dynamic_cast<ColumnFitter*>(child)) {
      fitter->fit();
      return;
    }
  auto* fitter = new ColumnFitter(table);
  fitter->fit();
}

int tableWidthNeeded(const QTableView* table) {
  if (!table) return 0;
  const QHeaderView* header = table->horizontalHeader();
  int columns = 0;
  for (int c = 0; c < header->count(); ++c)
    if (!header->isSectionHidden(c)) columns += header->sectionSize(c);
  const QHeaderView* rows = table->verticalHeader();
  const int rowNumbers = rows->isHidden() ? 0 : std::max(rows->width(), rows->sizeHint().width());
  return columns + rowNumbers + 2 * table->frameWidth() + table->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, table);
}

}  // namespace sbr::app
