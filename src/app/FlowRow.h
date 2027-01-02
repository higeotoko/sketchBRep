#pragma once
#include <algorithm>
#include <vector>

#include <QLayout>
#include <QLayoutItem>
#include <QRect>
#include <QSize>

namespace sbr::app {
// Lane uxwalk1 (docs/lanes/uxwalk1.md): a row of fields that goes on in the next line where the panel is narrower than the
// row, as words do. Each line's fields share its width. (An opening's row asked for 580 px of a panel of 330.)
class FlowRow : public QLayout {
 public:
  explicit FlowRow(QWidget* parent, int gap = 6) : QLayout(parent), gap_(gap) { setContentsMargins(0, 0, 0, 0); }
  ~FlowRow() override {
    while (QLayoutItem* item = takeAt(0)) delete item;
  }
  void addItem(QLayoutItem* item) override { items_.push_back(item); }
  int count() const override { return static_cast<int>(items_.size()); }
  QLayoutItem* itemAt(int i) const override { return i >= 0 && i < count() ? items_[static_cast<std::size_t>(i)] : nullptr; }
  QLayoutItem* takeAt(int i) override {
    if (i < 0 || i >= count()) return nullptr;
    QLayoutItem* item = items_[static_cast<std::size_t>(i)];
    items_.erase(items_.begin() + i);
    return item;
  }
  Qt::Orientations expandingDirections() const override { return Qt::Horizontal; }
  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override { return arrange(QRect(0, 0, width, 0), false); }
  void setGeometry(const QRect& rect) override {
    QLayout::setGeometry(rect);
    arrange(rect, true);
  }
  QSize sizeHint() const override { return minimumSize(); }
  QSize minimumSize() const override {
    QSize size;
    for (const QLayoutItem* item : items_)
      if (!item->isEmpty()) size = size.expandedTo(item->minimumSize());
    return size;
  }

 private:
  int arrange(const QRect& rect, bool place) const {
    int y = rect.y();
    std::size_t i = 0;
    while (i < items_.size()) {
      // the fields of this line: as many as their least widths allow, one at the least
      std::vector<QLayoutItem*> line;
      int used = 0, height = 0;
      for (; i < items_.size(); ++i) {
        QLayoutItem* item = items_[i];
        if (item->isEmpty()) continue;
        const int least = item->minimumSize().width();
        if (!line.empty() && used + gap_ + least > rect.width()) break;
        used += least + (line.empty() ? 0 : gap_);
        height = std::max(height, item->sizeHint().height());
        line.push_back(item);
      }
      if (line.empty()) break;
      if (y > rect.y()) y += gap_;
      if (place) {
        const int count = static_cast<int>(line.size());
        const int spare = std::max(0, rect.width() - used);
        int x = rect.x();
        for (int k = 0; k < count; ++k) {
          const int width = std::min(rect.width(), line[static_cast<std::size_t>(k)]->minimumSize().width() + spare / count);
          line[static_cast<std::size_t>(k)]->setGeometry(QRect(x, y, width, height));
          x += width + gap_;
        }
      }
      y += height;
    }
    return y - rect.y();
  }
  std::vector<QLayoutItem*> items_;
  int gap_;
};
}  // namespace sbr::app
