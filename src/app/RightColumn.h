#pragma once
// Lane uilayout1 (docs/lanes/uilayout1.md, 案 1): the panels on the right. At first one column with tabs (工程・属性・タグ・
// 素材, and the ones opened: 点検, 延焼...), so that the house has the rest of the window. A window 1500 or wider may be
// split in two (the work lists beside the attributes); the form chosen and the widths dragged are kept. What a closed or a
// narrower column leaves always goes to the 3D view (Qt gave it to the column beside).

#include <utility>
#include <vector>

#include <QObject>
#include <QPointer>
#include <QString>

class QDockWidget;
class QLabel;
class QMainWindow;
class QToolButton;
class QWidget;

namespace sbr::app {

class PanelDock;

class RightColumn : public QObject {
  Q_OBJECT
 public:
  // About: what is picked in the model (属性・タグ・素材): a selection brings the attributes to the front of these.
  // Work: a list worked through (工程・点検・延焼...): a selection leaves it in front; a line at its foot says what is picked.
  // Check: a Work panel sharing the one 点検 tab (one of them at a time in the column).
  enum class Role { About, Work, Check };
  static constexpr int kTwoFrom = 1500;  // the width of the window from which two columns are offered

  explicit RightColumn(QMainWindow* window);
  static RightColumn* of(QMainWindow* window);

  // Told of a panel (once): its tab's word, its place among the tabs. It is not shown yet.
  void add(PanelDock* dock, const QString& tab, int order, Role role);
  // Shown in the column, in front. A panel left floating stays so.
  void open(PanelDock* dock);
  bool has(const PanelDock* dock) const;

  bool two() const { return two_; }                // chosen
  bool twoShown() const;                           // and the window is wide enough
  bool twoOffered() const;
  void setTwo(bool on);                            // kept in the settings
  void reset();                                    // one column, the first width, every panel shown docked again

  // Is a list worked through in front of the attributes (one column)? Then a selection leaves it there.
  bool workInFront() const;
  // The attributes in front.
  void showAttributes();
  // What is picked, said at the foot of the lists worked through.
  void setPicked(const QString& words);

 signals:
  void formChanged();

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  struct Member {
    QPointer<PanelDock> dock;
    int order = 0;
    Role role = Role::About;
    QPointer<QWidget> strip;
    QPointer<PanelDock> from;  // lane guide2: in front when this one was opened: back in front when it closes
    bool left = false;  // lane panelfix2: hidden when the column was last arranged: not a tab of it yet
  };
  Member* memberOf(const PanelDock* dock);
  std::vector<PanelDock*> docked(bool work) const;
  void arrange(PanelDock* front);
  void giveWidths();
  QDockWidget* leftDock() const;
  void settle();        // later, once: the widths given again (a column closed)
  void keepWidths();    // the ones just dragged
  void updateStrips();
  void backTo(PanelDock* from);
  void wrap(Member& m);

  QMainWindow* window_;
  std::vector<Member> members_;
  bool two_ = false, shownTwo_ = false;
  int leftWidth_ = 0;  // while the column is arranged
  int aboutWidth_ = 0, workWidth_ = 0;  // dragged; 0: the first ones
  std::vector<std::pair<QPointer<PanelDock>, int>> pressed_;  // lane panelfix1: the widths when the button went down
  bool settling_ = false, arranging_ = false, dragged_ = false;
  QString picked_;
  QPointer<PanelDock> back_;        // comes back in front as soon as nothing else is opened
  const QObject* front_ = nullptr;  // the panel that came in front last (compared only)
};

}  // namespace sbr::app
