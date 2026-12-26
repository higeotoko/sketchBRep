// Lane uifix (docs/lanes/uifix.md): see TableColumns.h.
#include "TableColumns.h"

#include <QAbstractItemModel>
#include <QComboBox>
#include <QEvent>
#include <QHeaderView>
#include <QPointer>
#include <QSet>
#include <QStyleOptionViewItem>
#include <QStyle>
#include <QTableView>
#include <QTimer>

#include <algorithm>

namespace sbr::app {
namespace {

// Lane uifix2 (docs/lanes/uifix2.md): a combo box in a cell needs the width of the choice it shows, not of its longest
// choice (the longest made the 梁の材 tab's 基準強度 column push the columns on its right out of sight). Its list is
// made to open as wide as its longest choice (openWide; the style did not widen it), so every choice reads whole there.
// Measured as Qt measures a combo box: one holding only the shown choice, with the same font, style and frame.
int comboWidth(const QComboBox* combo) {
  QComboBox probe;
  probe.setFont(combo->font());
  probe.setFrame(combo->hasFrame());
  probe.setEditable(combo->isEditable());
  probe.setIconSize(combo->iconSize());
  const int at = combo->currentIndex();
  probe.addItem(at >= 0 ? combo->itemIcon(at) : QIcon(), combo->currentText());
  probe.setSizeAdjustPolicy(QComboBox::AdjustToContents);
  probe.setMinimumContentsLength(0);
  return probe.sizeHint().width();
}

// The combo box's list at least as wide as its longest choice (and the scroll bar), whatever the cell's width.
void openWide(QComboBox* combo) {
  QAbstractItemView* view = combo->view();
  const int frame = 2 * view->style()->pixelMetric(QStyle::PM_DefaultFrameWidth, nullptr, view);
  view->setMinimumWidth(view->sizeHintForColumn(0) + frame + view->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, view));
}

// The width a cell's widget needs: a combo box its shown choice, another widget its size hint.
int widgetWidth(const QWidget* w) {
  if (const auto* combo = qobject_cast<const QComboBox*>(w)) return comboWidth(combo);
  return w->sizeHint().width();
}

// The larger of the header's hint and the cells'. QTableView's sizeHintForColumn would count a cell's widget at its
// sizeHint (a combo box: its longest choice), so a column with widgets is measured here, cell by cell.
int needed(QTableView* table, int column) {
  const QAbstractItemView* view = table;  // sizeHintForColumn is public here
  // The header's words with the margin on both sides, as the style paints them: Qt's own hint came out 2 px short of
  // that at a fractional scale (QT_SCALE_FACTOR 0.5714), and the long 基準強度 header was cut at 1x.
  const QHeaderView* head = table->horizontalHeader();
  const QString title = table->model()->headerData(column, Qt::Horizontal).toString();
  const int header = std::max(head->sectionSizeHint(column),
                              head->fontMetrics().horizontalAdvance(title) + 2 * head->style()->pixelMetric(QStyle::PM_HeaderMargin, nullptr, head));
  const QAbstractItemModel* model = table->model();
  bool widgets = false;
  for (int r = 0; r < model->rowCount() && !widgets; ++r) widgets = table->indexWidget(model->index(r, column)) != nullptr;
  if (!widgets) return std::max(view->sizeHintForColumn(column), header);
  const int grid = table->showGrid() ? 1 : 0;
  QStyleOptionViewItem option;
  option.initFrom(table);
  option.font = table->font();
  option.widget = table;
  int width = 0;
  for (int r = 0; r < model->rowCount(); ++r) {
    const QModelIndex index = model->index(r, column);
    if (const QWidget* w = table->indexWidget(index))
      width = std::max(width, widgetWidth(w));
    else if (const QAbstractItemDelegate* delegate = table->itemDelegateForIndex(index))
      width = std::max(width, delegate->sizeHint(option, index).width());
  }
  return std::max(width + grid, header);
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
    followCombos();
    busy_ = true;
    QHeaderView* header = table_->horizontalHeader();
    for (int c = 0; c < header->count(); ++c)
      if (!header->isSectionHidden(c)) header->resizeSection(c, needed(table_, c));
    busy_ = false;
    roomToType();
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

  // A combo box choosing a longer choice makes its column grow (each combo is followed once).
  void followCombos() {
    const QAbstractItemModel* model = table_->model();
    for (int r = 0; r < model->rowCount(); ++r)
      for (int c = 0; c < model->columnCount(); ++c)
        if (auto* combo = qobject_cast<QComboBox*>(table_->indexWidget(model->index(r, c))); combo && !followed_.contains(combo)) {
          followed_.insert(combo);
          openWide(combo);
          connect(combo, &QComboBox::currentIndexChanged, this, &ColumnFitter::growLater);
          connect(combo, &QObject::destroyed, this, [this, combo] { followed_.remove(combo); });
        }
  }

  // A cell's widget is set after its row is inserted, so the width is looked at once the event loop runs.
  void growLater() {
    if (pending_) return;
    pending_ = true;
    QTimer::singleShot(0, this, [this] {
      pending_ = false;
      if (!table_) return;
      followCombos();
      QHeaderView* header = table_->horizontalHeader();
      busy_ = true;
      for (int c = 0; c < header->count(); ++c)
        if (!header->isSectionHidden(c))
          if (const int w = needed(table_, c); w > header->sectionSize(c)) header->resizeSection(c, w);
      busy_ = false;
      roomToType();
      fillLast();
    });
  }

  // Lane uxwalk1: an empty cell's column was as wide as its heading (資料: 30 px), so nothing typed there was seen while the
  // last column held the rest of the table. The columns typed into take their share of the rest first (ten letters).
  void roomToType() {
    if (!stretch_ || table_->model()->rowCount() == 0) return;
    const int last = lastColumn();
    QHeaderView* header = table_->horizontalHeader();
    const int wide = table_->fontMetrics().horizontalAdvance(QStringLiteral("字")) * 10;
    int spare = table_->viewport()->width() - header->length() + header->sectionSize(std::max(0, last)) - std::max(wide, needed(table_, std::max(0, last)));
    busy_ = true;
    for (int c = 0; c < header->count() && spare > 0; ++c) {
      const QModelIndex cell = table_->model()->index(0, c);
      if (c == last || header->isSectionHidden(c) || header->sectionSize(c) >= wide || table_->indexWidget(cell) || !(cell.flags() & Qt::ItemIsEditable)) continue;
      const int more = std::min(spare, wide - header->sectionSize(c));
      header->resizeSection(c, header->sectionSize(c) + more);
      spare -= more;
    }
    busy_ = false;
  }

  QPointer<QTableView> table_;
  bool stretch_ = false;
  bool shown_ = false;
  bool pending_ = false;
  bool busy_ = false;
  QSet<QObject*> followed_;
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
