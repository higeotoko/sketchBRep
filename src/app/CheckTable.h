#pragma once
// Lane uilayout1 (docs/lanes/uilayout1.md, 案 4): a check's list as it reads in the column on the right: the rows with the
// same reason are one line with their number (「▸ 12 件」 at its left; pressed, every place is listed), a narrow table shows
// the columns that say what it is and the rest of the chosen row under it. Every row stays in the table (rowCount, the CSV,
// the AI): the ones folded are only hidden.
#include <set>
#include <vector>

#include <QStringList>
#include <QTableWidget>

class QLabel;

namespace sbr::app {

class CheckTable : public QTableWidget {
  Q_OBJECT
 public:
  explicit CheckTable(QWidget* parent = nullptr);

  // Below `wideFrom` only `columns` are shown (the last one wraps), and `rest` says the whole of the chosen row.
  void setNarrow(int wideFrom, const std::vector<int>& columns, QLabel* rest);
  // The reason of each row, rows of one reason one after another; empty keys: never folded.
  void setReasons(const QStringList& reasons);
  // The rows a row stands for: itself, or all of its reason's while they are folded under it.
  std::vector<int> rowsFor(int row) const;
  int shownRows() const;
  void fit();

 signals:
  void folded();  // a reason opened or folded: what the chosen row stands for changed

 protected:
  void resizeEvent(QResizeEvent* event) override;

 private:
  int headOf(int row) const;  // the first row of its reason
  void toggle(int row);
  void showGroups();
  void sayRest();
  QStringList reasons_;
  std::set<QString> open_;
  int wideFrom_ = 0;
  std::vector<int> narrow_;
  QLabel* rest_ = nullptr;
  int fitted_ = -1;
  bool wasNarrow_ = false;
};

}  // namespace sbr::app
