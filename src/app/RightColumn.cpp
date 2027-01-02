#include "RightColumn.h"

#include <algorithm>

#include <QAction>
#include <QEvent>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QLayout>
#include <QSettings>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "ElidedLabel.h"
#include "PanelDock.h"
#include "WindowFit.h"

namespace sbr::app {
namespace {
constexpr int kFirstAbout = 360, kFirstWork = 400;  // the attributes' width as it was; the lists' in a column of their own
}  // namespace

RightColumn::RightColumn(QMainWindow* window) : QObject(window), window_(window) {
  setObjectName(QStringLiteral("rightColumn"));
  const QSettings settings;
  two_ = settings.value(QStringLiteral("rightColumn/two"), false).toBool();
  aboutWidth_ = settings.value(QStringLiteral("rightColumn/width"), 0).toInt();
  workWidth_ = settings.value(QStringLiteral("rightColumn/workWidth"), 0).toInt();
  window_->setTabPosition(Qt::RightDockWidgetArea, QTabWidget::North);
  window_->installEventFilter(this);
}

RightColumn* RightColumn::of(QMainWindow* window) {
  return window ? window->findChild<RightColumn*>(QStringLiteral("rightColumn"), Qt::FindDirectChildrenOnly) : nullptr;
}

RightColumn::Member* RightColumn::memberOf(const PanelDock* dock) {
  for (Member& m : members_)
    if (m.dock == dock) return &m;
  return nullptr;
}

bool RightColumn::has(const PanelDock* dock) const {
  return std::any_of(members_.begin(), members_.end(), [&](const Member& m) { return m.dock == dock; });
}

bool RightColumn::twoOffered() const { return window_->width() >= kTwoFrom; }
bool RightColumn::twoShown() const { return two_ && twoOffered(); }

void RightColumn::add(PanelDock* dock, const QString& tab, int order, Role role) {
  if (!dock || has(dock)) return;
  dock->setTabTitle(tab);
  members_.erase(std::remove_if(members_.begin(), members_.end(), [](const Member& m) { return !m.dock; }), members_.end());
  members_.push_back({dock, order, role, nullptr, nullptr});
  dock->installEventFilter(this);
  connect(dock, &PanelDock::placed, this, [this, dock = QPointer<PanelDock>(dock)](Qt::DockWidgetArea area) {
    if (dock && area == Qt::RightDockWidgetArea) arrange(dock);
  });
  connect(dock, &QDockWidget::topLevelChanged, this, [this] { settle(); });
  // Lane guide2: a panel opened for one piece of work (器具の案, 重ねて見せる) gives its place back to what was read before it;
  // the tab beside it (素材) came in front, and the attributes or the checks had to be looked for.
  connect(dock, &QDockWidget::visibilityChanged, this, [this, dock](bool shown) {
    if (shown) front_ = dock;
    else if (dock->isHidden() && front_ == dock && !arranging_)
      if (const Member* m = memberOf(dock)) backTo(m->from);
    updateStrips();
  });
  if (role == Role::Check)  // kept for the next time, as a panel on another screen is wanted there again
    connect(dock, &PanelDock::floatChosen, this, [name = dock->objectName()](bool floating) {
      QSettings().setValue(QStringLiteral("rightColumn/floating/") + name, floating);
    });
}

// The panel's content scrolls inside it (the window does not grow for it); a list worked through has the line of what is
// picked at its foot, always there, so that a click in the model moves nothing.
void RightColumn::wrap(Member& m) {
  if (m.role == Role::About || !m.dock->widget() || (m.strip && m.dock->widget()->isAncestorOf(m.strip))) return;
  QWidget* content = m.dock->widget();
  if (!qobject_cast<QScrollArea*>(content)) {
    auto* scroll = new QScrollArea;
    scroll->setObjectName(m.dock->objectName() + QStringLiteral("Scroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    content = scroll;
  }
  auto* outer = new QWidget;
  auto* layout = new QVBoxLayout(outer);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  if (m.role == Role::Check) {
    // Lane uilayout1 (案 4): the three checks share the 点検 tab: one press goes to another.
    auto* checks = new QWidget;
    checks->setObjectName(QStringLiteral("checkSwitch"));
    auto* line = new QHBoxLayout(checks);
    line->setContentsMargins(6, 4, 6, 0);
    line->setSpacing(4);
    const struct { const char* dock; const char* action; QString word, tip; } list[] = {
        {"frameCheckPanel", "frameCheckAction", tr("架構"), tr("架構チェック：部材の長さ・受け・接合・重なり")},
        {"overlayPanel", "overlayAction", tr("余裕・残り"), tr("重ねて見せる：余裕の目安・工程の残りを、色で 3D に重ねる")},
        {"structureDiagnosticsPanel", "structureDiagnosticsAction", tr("構造の診断"), tr("構造の診断：壁量・四分割法・基礎までの支持先")}};
    for (const auto& one : list) {
      const bool here = m.dock->objectName() == QLatin1String(one.dock);
      auto* button = new QToolButton;
      button->setObjectName(QStringLiteral("checkSwitch_") + QLatin1String(one.dock));
      button->setText(one.word);
      button->setToolTip(one.tip);
      button->setCheckable(true);
      button->setChecked(here);
      connect(button, &QToolButton::clicked, this, [this, button, here, action = QLatin1String(one.action)] {
        button->setChecked(here);
        if (auto* a = here ? nullptr : window_->findChild<QAction*>(action)) a->trigger();
      });
      line->addWidget(button);
    }
    line->addStretch(1);
    layout->addWidget(checks);
  }
  layout->addWidget(content, 1);
  auto* strip = new QWidget;
  strip->setObjectName(QStringLiteral("pickedStrip"));
  auto* row = new QHBoxLayout(strip);
  row->setContentsMargins(8, 2, 4, 2);
  auto* words = new ElidedLabel;
  words->setObjectName(QStringLiteral("pickedWords"));
  words->setMinimumWidth(40);
  words->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  row->addWidget(words, 1);
  auto* see = new QToolButton;
  see->setObjectName(QStringLiteral("pickedAttributes"));
  see->setText(tr("属性を見る"));
  see->setToolTip(tr("選んだ物の寸法と設定（「属性」のタブ）を前に出します"));
  see->setFocusPolicy(Qt::NoFocus);
  connect(see, &QToolButton::clicked, this, &RightColumn::showAttributes);
  row->addWidget(see);
  if (m.dock->objectName() != QStringLiteral("permitWorkflowDock")) {
    // Lane blankwalk2 (S34): 延焼 (or a check) opened from a stage's row stood over the stages, and the way back was a tab to know.
    auto* back = new QToolButton;
    back->setObjectName(QStringLiteral("backToStages"));
    back->setText(tr("工程へ戻る"));
    back->setToolTip(tr("「工程」のタブを前に出します（この列は閉じません）"));
    back->setFocusPolicy(Qt::NoFocus);
    connect(back, &QToolButton::clicked, this, [this] {
      for (const Member& other : members_)
        if (other.dock && other.dock->objectName() == QStringLiteral("permitWorkflowDock") && !other.dock->isHidden()) other.dock->raise();
    });
    row->addWidget(back);
  }
  layout->addWidget(strip);
  m.strip = strip;
  m.dock->setWidget(outer);
}

std::vector<PanelDock*> RightColumn::docked(bool work) const {
  std::vector<const Member*> found;
  for (const Member& m : members_)
    if (m.dock && !m.dock->isHidden() && !m.dock->isFloating() && window_->dockWidgetArea(m.dock) == Qt::RightDockWidgetArea &&
        (m.role != Role::About) == work)
      found.push_back(&m);
  std::stable_sort(found.begin(), found.end(), [](const Member* a, const Member* b) { return a->order < b->order; });
  std::vector<PanelDock*> out;
  for (const Member* m : found) out.push_back(m->dock);
  return out;
}

void RightColumn::open(PanelDock* dock) {
  Member* m = memberOf(dock);
  if (!m) return;
  wrap(*m);
  const bool fresh = window_->dockWidgetArea(dock) == Qt::NoDockWidgetArea;
  if (m->role == Role::Check && fresh) {
    // Left floating the last time (another screen): again so.
    if (QSettings().value(QStringLiteral("rightColumn/floating/") + dock->objectName(), false).toBool()) {
      window_->addDockWidget(Qt::RightDockWidgetArea, dock);
      dock->setFloating(true);
      if (dock->floatSize().isValid()) dock->resize(dock->floatSize());
      dock->show();
      dock->raise();
      fitWindowToScreen(dock);
      return;
    }
  }
  if (fresh || dock->isHidden()) {
    m->from = back_;  // closed only to be opened anew (the next room's 器具の案)
    back_ = nullptr;
    for (const Member& other : members_)
      if (!m->from && other.dock && other.dock != dock && !other.dock->isHidden() && !other.dock->isFloating() && other.dock->inFront()) {
        // From one check to the next: back to what was before the first.
        m->from = other.role == Role::Check && other.from ? other.from : other.dock;
        break;
      }
  }
  const bool inPlace = !fresh && !dock->isHidden() && !dock->isFloating();
  if (fresh) {
    window_->addDockWidget(Qt::RightDockWidgetArea, dock);
    dock->setFloating(false);
  }
  dock->show();
  if (dock->isFloating() || window_->dockWidgetArea(dock) != Qt::RightDockWidgetArea || inPlace) {
    dock->raise();
    fitWindowToScreen(window_);
    return;
  }
  arrange(dock);
}

void RightColumn::backTo(PanelDock* from) {
  if (!from || shownTwo_) return;
  back_ = from;
  QTimer::singleShot(0, this, [this] {
    if (back_ && !back_->isHidden() && !back_->isFloating()) back_->raise();
    back_ = nullptr;
  });
}

// Every docked panel in its place, `front` in front of its column.
void RightColumn::arrange(PanelDock* front) {
  if (arranging_) return;
  const QScopedValueRollback<bool> guard(arranging_, true);
  // One 点検 tab: the check opened now takes the place of the one before.
  if (const Member* m = front ? memberOf(front) : nullptr; m && m->role == Role::Check)
    for (const Member& other : members_)
      if (other.dock && other.dock != front && other.role == Role::Check && !other.dock->isFloating() && !other.dock->isHidden())
        other.dock->hide();
  for (Member& m : members_) m.left = m.dock && m.dock->isHidden();
  std::vector<PanelDock*> about = docked(false), work = docked(true);
  if (about.empty() && work.empty()) return;
  shownTwo_ = twoShown();
  // Who was in front of each column before stays there, but for `front`.
  PanelDock* aboutFront = nullptr;
  PanelDock* workFront = nullptr;
  for (PanelDock* d : about)
    if (d->inFront()) aboutFront = d;
  for (PanelDock* d : work)
    if (d->inFront()) workFront = d;
  // Split just now: the attributes in front of theirs, the first list of its.
  for (PanelDock* d : about)
    if (!aboutFront && shownTwo_ && d->objectName() == QStringLiteral("propertiesDock")) aboutFront = d;
  if (!workFront && shownTwo_ && !work.empty()) workFront = work.front();
  if (const QDockWidget* left = leftDock(); left && leftWidth_ == 0) leftWidth_ = window_->isVisible() ? left->width() : left->sizeHint().width();
  window_->setUpdatesEnabled(false);
  const auto tabs = [&](const std::vector<PanelDock*>& list) {
    if (list.empty()) return;
    // Out of their places first: Qt 6.12 (Windows) leaves a panel that is a tab already where it is (tabifyDockWidget did
    // nothing, and the list stood in a column beside); the older one moved it.
    if (QLayout* places = window_->layout())
      for (PanelDock* d : list) places->removeWidget(d);
    window_->addDockWidget(Qt::RightDockWidgetArea, list.front(), Qt::Horizontal);
    for (std::size_t i = 1; i < list.size(); ++i) window_->tabifyDockWidget(list.front(), list[i]);
  };
  if (shownTwo_) {
    tabs(about);
    tabs(work);
  } else {
    std::vector<PanelDock*> all = about;
    all.insert(all.end(), work.begin(), work.end());
    std::stable_sort(all.begin(), all.end(), [this](const PanelDock* a, const PanelDock* b) { return memberOf(a)->order < memberOf(b)->order; });
    tabs(all);
  }
  if (aboutFront) aboutFront->raise();
  if (workFront) workFront->raise();
  if (front) front->raise();
  window_->setUpdatesEnabled(true);
  giveWidths();
  // The tab bars and the first layout exist once the window is shown.
  QTimer::singleShot(0, this, [this, front = QPointer<PanelDock>(front)] {
    if (front && !front->isHidden() && !front->isFloating()) front->raise();
    giveWidths();
    leftWidth_ = 0;
    updateStrips();
    fitWindowToScreen(window_);
  });
  updateStrips();
}

QDockWidget* RightColumn::leftDock() const {
  for (QDockWidget* d : window_->findChildren<QDockWidget*>(QString(), Qt::FindDirectChildrenOnly))
    if (window_->dockWidgetArea(d) == Qt::LeftDockWidgetArea && !d->isHidden() && !d->isFloating()) return d;
  return nullptr;
}

void RightColumn::giveWidths() {
  const std::vector<PanelDock*> about = docked(false), work = docked(true);
  QList<QDockWidget*> docks;
  QList<int> widths;
  const int aboutWidth = aboutWidth_ > 0 ? aboutWidth_ : kFirstAbout, workWidth = workWidth_ > 0 ? workWidth_ : kFirstWork;
  // A column dragged wide on a big screen leaves the house half of a small one.
  const int most = std::max(kFirstAbout, window_->width() / (shownTwo_ ? 3 : 2));
  if (!about.empty()) docks << about.front(), widths << std::min(aboutWidth, most);
  if (!work.empty() && (shownTwo_ || about.empty())) docks << work.front(), widths << std::min(shownTwo_ ? workWidth : aboutWidth, most);
  // The left side keeps its columns of tools (leftWidth_: from before this arrangement): the new column pressed them into one.
  if (!docks.isEmpty())
    if (QDockWidget* d = leftDock()) docks << d, widths << std::max(d->width(), leftWidth_);
  if (!docks.isEmpty()) window_->resizeDocks(docks, widths, Qt::Horizontal);
  for (QTabBar* bar : window_->findChildren<QTabBar*>(QString(), Qt::FindDirectChildrenOnly)) {
    bar->setElideMode(Qt::ElideNone);
    bar->setUsesScrollButtons(true);
  }
}

void RightColumn::settle() {
  if (settling_ || arranging_) return;
  settling_ = true;
  QTimer::singleShot(0, this, [this] {
    settling_ = false;
    giveWidths();
    updateStrips();
  });
}

void RightColumn::keepWidths() {
  const std::vector<PanelDock*> about = docked(false), work = docked(true);
  QSettings settings;
  const auto keep = [&](const std::vector<PanelDock*>& list, int& width, int first, const char* key) {
    for (const PanelDock* d : list) {
      // Lane panelfix1: a small window holds the column narrower than the width chosen (giveWidths): only what the hand
      // changed is the hand's. A press on the line, or another line dragged, leaves the width as it was.
      const auto at = std::find_if(pressed_.begin(), pressed_.end(), [&](const auto& p) { return p.first == d; });
      if (at == pressed_.end() || std::abs(d->width() - at->second) <= 2) continue;
      if (d->inFront() && std::abs(d->width() - (width > 0 ? width : first)) > 2) {
        width = d->width();
        settings.setValue(QLatin1String(key), width);
      }
    }
  };
  keep(about, aboutWidth_, kFirstAbout, "rightColumn/width");
  if (shownTwo_) keep(work, workWidth_, kFirstWork, "rightColumn/workWidth");
  else keep(work, aboutWidth_, kFirstAbout, "rightColumn/width");
}

void RightColumn::setTwo(bool on) {
  if (two_ == on) return;
  two_ = on;
  QSettings().setValue(QStringLiteral("rightColumn/two"), on);
  arrange(nullptr);
  emit formChanged();
}

void RightColumn::reset() {
  two_ = false;
  aboutWidth_ = workWidth_ = 0;
  QSettings().remove(QStringLiteral("rightColumn"));
  PanelDock* attributes = nullptr;
  for (Member& m : members_) {
    if (!m.dock || (m.dock->isHidden() && m.role != Role::About)) continue;
    window_->addDockWidget(Qt::RightDockWidgetArea, m.dock);
    m.dock->setFloating(false);
    m.dock->show();
    if (m.dock->objectName() == QStringLiteral("propertiesDock")) attributes = m.dock;
  }
  arrange(attributes);
  emit formChanged();
}

bool RightColumn::workInFront() const {
  if (shownTwo_) return false;
  for (const PanelDock* d : docked(true))
    if (d->inFront()) return true;
  return false;
}

void RightColumn::showAttributes() {
  for (const Member& m : members_)
    if (m.dock && m.dock->objectName() == QStringLiteral("propertiesDock")) {
      m.dock->show();
      m.dock->raise();
    }
}

void RightColumn::setPicked(const QString& words) {
  picked_ = words;
  updateStrips();
}

void RightColumn::updateStrips() {
  const PanelDock* attributes = nullptr;
  const PanelDock* stages = nullptr;
  for (const Member& m : members_) {
    if (m.dock && m.dock->objectName() == QStringLiteral("propertiesDock")) attributes = m.dock;
    if (m.dock && m.dock->objectName() == QStringLiteral("permitWorkflowDock")) stages = m.dock;
  }
  for (const Member& m : members_) {
    if (!m.dock || !m.strip) continue;
    // With the attributes in sight beside it, the line would say the same twice.
    m.strip->setVisible(attributes && !m.dock->isFloating() && !shownTwo_ && !attributes->isFloating());
    if (auto* back = m.strip->findChild<QToolButton*>(QStringLiteral("backToStages"))) {
      back->setVisible(stages && !stages->isHidden() && !stages->isFloating());
      // Two columns: the strip hides with the attributes in sight, but the lists still share one column.
      if (shownTwo_ && back->isVisibleTo(m.strip)) m.strip->setVisible(!m.dock->isFloating());
    }
    if (auto* label = m.strip->findChild<QLabel*>(QStringLiteral("pickedWords")))
      label->setText(picked_.isEmpty() ? tr("何も選んでいません") : tr("選んだ物：%1").arg(picked_));
    if (auto* see = m.strip->findChild<QToolButton*>(QStringLiteral("pickedAttributes"))) see->setEnabled(!picked_.isEmpty());
  }
}

bool RightColumn::eventFilter(QObject* watched, QEvent* event) {
  if (watched == window_) {
    if (event->type() == QEvent::Resize) {
      if (twoShown() != shownTwo_)
        QTimer::singleShot(200, this, [this] {
          if (twoShown() != shownTwo_) arrange(nullptr);
        });
      emit formChanged();
    }
    // The line between the view and the column is the window's own: dragged with the button down on the window itself.
    if (event->type() == QEvent::MouseButtonPress) {
      dragged_ = true;
      pressed_.clear();
      for (const Member& m : members_)
        if (m.dock && m.dock->inFront()) pressed_.push_back({m.dock, m.dock->width()});
    }
    if (event->type() == QEvent::MouseButtonRelease && dragged_) {
      dragged_ = false;
      QTimer::singleShot(0, this, &RightColumn::keepWidths);
    }
    return false;
  }
  // Lane panelfix2 (codereview12): a panel left out of the last arrangement stands in its old place when shown (a column beside,
  // the 3D view narrower), whoever shows it: the 素材 with ペイント, the window's menu of panels.
  if (event->type() == QEvent::ShowToParent && !arranging_)
    if (Member* m = memberOf(qobject_cast<PanelDock*>(watched)); m && m->left)
      QTimer::singleShot(0, this, [this, dock = m->dock] {
        const Member* now = dock ? memberOf(dock) : nullptr;
        if (now && now->left && !dock->isHidden() && !dock->isFloating() && window_->dockWidgetArea(dock) == Qt::RightDockWidgetArea) arrange(dock);
      });
  if (event->type() == QEvent::HideToParent || event->type() == QEvent::ShowToParent) settle();
  return QObject::eventFilter(watched, event);
}

}  // namespace sbr::app
