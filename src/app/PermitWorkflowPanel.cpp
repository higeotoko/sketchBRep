#include "PermitWorkflowPanel.h"
#include "MeaningColors.h"

#include <algorithm>
#include <iterator>
#include <chrono>
#include <future>
#include <memory>
#include <string>
#include <set>
#include <vector>
#include <utility>

#include <Bnd_Box.hxx>
#include <Standard_Failure.hxx>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFont>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QStringList>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QApplication>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QMenu>

#include "CrashLog.h"
#include "InputLinks.h"
#include "LeftJobs.h"
#include "Messages.h"
#include <nlohmann/json.hpp>

#include "sbr/KernelError.h"
#include "sbr/FrameBraces.h"  // lane uxwalk1: is there a frame
#include "sbr/doc/Document.h"
#include "sbr/doc/DistrictPlan.h"  // lane district
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/RoadZones.h"  // docs/lanes/height2.md
#include "sbr/doc/PlanPlaces.h"  // docs/lanes/houses5.md
#include "sbr/doc/ShadowRegulation.h"  // docs/lanes/height2.md
#include "sbr/doc/VentilationCalc.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SiteFence.h"  // docs/lanes/fence.md
#include "sbr/doc/Porch.h"  // docs/lanes/porch.md
#include "sbr/doc/BayWindow.h"  // docs/lanes/baywindow.md
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionalRules.h"  // docs/lanes/smallfix.md
#include "sbr/doc/RegionOrdinances.h"  // docs/lanes/region2.md

namespace sbr::app {
namespace {

QString translated(const char* text) { return QCoreApplication::translate("PermitWorkflowPanel", text); }
// Lane effects1: a row's name; what the model's checks find has none for a person: the beginning of what it says.
QString effectTitle(const doc::EffectRow& r) {
  if (r.stage > 0) return QString::fromStdString(r.title);
  const QString text = QString::fromStdString(r.text).section(QLatin1Char('\n'), 0, 0).section(QStringLiteral("。"), 0, 0);
  return text.size() > 44 ? text.left(43) + QStringLiteral("…") : text;
}

QString metres(double mm) { return QString::number(mm / 1000.0, 'f', 3) + QStringLiteral(" m"); }

// Lane uxwalk3: the opening `m` is in the way of: of those of that wall's name and mark, the nearest to it.
const doc::OpeningRow* openingOf(const doc::Document& document, const std::vector<doc::OpeningRow>& openings, const doc::OpeningMember& m) {
  const doc::Object* o = document.find(m.id);
  const Bnd_Box box = o ? document.worldBounds(*o) : Bnd_Box();
  if (box.IsVoid()) return nullptr;
  const doc::OpeningRow* best = nullptr;
  double nearest = 1e300;
  for (const doc::OpeningRow& r : openings) {
    if (r.hostName != m.hostName || (r.mark.empty() ? "開口" + std::to_string(r.index) : r.mark) != m.opening) continue;
    const gp_Pnt lo = r.center.Translated(gp_Vec(-1, -1, -1)), hi = r.center.Translated(gp_Vec(1, 1, 1));
    if (const double d = box.Distance(Bnd_Box(lo, hi)); d < nearest) nearest = d, best = &r;
  }
  return best;
}

// Lane panelfix1: why a stage could not be read, in the exception being handled; the kernel's own words to the log.
QString whyNotRead(int phase) {
  QString said;
  try {
    throw;
  } catch (const Standard_Failure& e) {
    said = QString::fromStdString(sbr::kernelMessage(e));
  } catch (const std::exception& e) {
    said = QString::fromUtf8(e.what());
  } catch (...) {
  }
  noteActivity(QStringLiteral("permit workflow stage %1 not read: %2").arg(phase + 1).arg(said));
  const QString reason = kernelReason(said);  // "： ..." or nothing to say
  return reason.isEmpty() ? translated("計算の途中でエラーが起きました") : reason.mid(2);
}
}  // namespace

// Lane uilayout1 (案 3): what a row asks for, from its state's word. Only words that say it is done count as done; one
// not known here is 「未評価」, never 「済み」.
PermitWorkflowPanel::Group PermitWorkflowPanel::groupOf(const Check& row) {
  if (row.attention) return Group::Need;
  // Lane effects1: the words are the core's (EditEffects.h): the effects of an edit count the rows the same way.
  static const auto words = [](const std::vector<std::string>& states) {
    std::set<QString> out;
    for (const std::string& s : states) out.insert(translated(s.c_str()));
    return out;
  };
  static const std::set<QString> aside = words(doc::permitAsideStates()), done = words(doc::permitDoneStates());
  if (aside.count(row.state)) return Group::Aside;
  if (done.count(row.state) || row.state.endsWith(translated("済み"))) return Group::Done;
  return Group::Open;
}

PermitWorkflowPanel::Tally PermitWorkflowPanel::tallyOf(const std::vector<Check>& rows) {
  Tally t;
  for (const Check& row : rows) ++t.n[static_cast<std::size_t>(groupOf(row))];
  return t;
}

namespace {
constexpr int kTallyRole = Qt::UserRole + 41;       // the mark's words (「! 残り 3」); the item's own text stays as it was
constexpr int kTallyKindRole = Qt::UserRole + 42;   // 0 need, 1 not evaluated, 2 done
constexpr int kTallyOldRole = Qt::UserRole + 43;    // read before the last change

// A stage of the list: its name, a person's mark, and at the right what is left in it.
class PhaseDelegate : public QStyledItemDelegate {
 public:
  using QStyledItemDelegate::QStyledItemDelegate;
  void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
    QStyleOptionViewItem o = option;
    initStyleOption(&o, index);
    const QString whole = o.text;
    o.text.clear();
    const QStyle* style = o.widget ? o.widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &o, painter, o.widget);
    const int cut = whole.indexOf(QStringLiteral("　"));
    const QString name = cut > 0 ? whole.left(cut) : whole;
    QString person = cut > 0 ? whole.mid(cut + 1) : QString();
    if (person == QStringLiteral("✓")) person = translated("確認済");
    else if (!person.isEmpty()) person = translated("再確認");
    QString left = index.data(kTallyRole).toString();
    const bool selected = o.state & QStyle::State_Selected;
    const QColor plain = o.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
    painter->save();
    QRect rest = o.rect.adjusted(5, 0, -8, 0);
    if (!left.isEmpty()) {
      const int kind = index.data(kTallyKindRole).toInt();
      QFont font = o.font;
      font.setBold(kind == 0);
      // Two columns side by side: the stage's name whole before the mark's word (「! 残り 3」 → 「! 3」; the tooltip says it).
      if (QFontMetrics(font).horizontalAdvance(left) + 6 + o.fontMetrics.horizontalAdvance(name) > rest.width())
        left = left.section(QLatin1Char(' '), 0, 0) + (left.contains(QLatin1Char(' ')) ? QLatin1Char(' ') + left.section(QLatin1Char(' '), -1) : QString());
      painter->setFont(font);
      QColor colour = selected ? plain : meaningText(kind == 0 ? Meaning::Attention : kind == 1 ? Meaning::Unrated : Meaning::Good);
      if (index.data(kTallyOldRole).toBool()) colour.setAlpha(110);
      painter->setPen(colour);
      painter->drawText(rest, Qt::AlignRight | Qt::AlignVCenter, left);
      rest.setRight(rest.right() - QFontMetrics(font).horizontalAdvance(left) - 6);
    }
    painter->setFont(o.font);
    painter->setPen(plain);
    if (!person.isEmpty()) {
      painter->drawText(rest, Qt::AlignRight | Qt::AlignVCenter, person);
      rest.setRight(rest.right() - o.fontMetrics.horizontalAdvance(person) - 6);
    }
    painter->drawText(rest, Qt::AlignLeft | Qt::AlignVCenter, o.fontMetrics.elidedText(name, Qt::ElideRight, rest.width()));
    painter->restore();
  }
  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
    // As wide as its place in the grid (it was as wide as the words: the mark had no room).
    const auto* list = qobject_cast<const QListView*>(option.widget);
    return list && list->gridSize().isValid() ? list->gridSize() : QStyledItemDelegate::sizeHint(option, index);
  }
};
}  // namespace

PermitWorkflowPanel::PermitWorkflowPanel(doc::Document& document, std::function<void(Action, const QString&)> open,
                                         QWidget* parent)
    : QWidget(parent), document_(document), phases_(new QListWidget(this)), next_(new QLabel(this)),
      goNext_(new QPushButton(translated("この項目へ"), this)),
      checks_(new QTreeWidget(this)), details_(new QLabel(this)), edit_(new QPushButton(this)),
      fix_(new QPushButton(translated("直す..."), this)),
      preview_(new QPushButton(translated("検討用の配置図"), this)), confirmation_(new QLabel(this)),
      confirm_(new QPushButton(this)), refreshTimer_(new QTimer(this)) {
  setMinimumHeight(350);
  const QStringList names{translated("敷地・配置図"), translated("通り芯"), translated("平面"),
      translated("居室・採光・換気"), translated("階段"), translated("屋根・庇・バルコニー"),
      translated("耐力壁"), translated("基礎"), translated("省エネ・設備"), translated("立面・断面"),
      translated("一式の突合せ"), translated("申請用出力")};
  for (int i = 0; i < names.size(); ++i)
    phases_->addItem(QStringLiteral("%1  %2").arg(i + 1).arg(names[i]));
  phases_->setObjectName(QStringLiteral("permitWorkflowPhases"));
  // Lane uilayout1 (案 1・3): over the stage's rows, in two columns: the panel fits a column of 360 (it was beside them, 560).
  phases_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  phases_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  phases_->setFlow(QListView::LeftToRight);
  phases_->setWrapping(true);
  phases_->setResizeMode(QListView::Adjust);
  phases_->setUniformItemSizes(true);
  phases_->setItemDelegate(new PhaseDelegate(phases_));
  phases_->setAccessibleName(translated("申請図の工程"));

  QFont emphasis = font();
  emphasis.setBold(true);
  next_->setFont(emphasis);
  for (auto* label : {next_, details_}) {
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
  }
  next_->setObjectName(QStringLiteral("permitWorkflowNext"));
  details_->setObjectName(QStringLiteral("permitWorkflowDetails"));
  checks_->setObjectName(QStringLiteral("permitWorkflowChecks"));
  checks_->setHeaderLabels({translated("項目"), translated("状態")});
  checks_->setRootIsDecorated(false);
  checks_->setUniformRowHeights(true);
  checks_->setIconSize(QSize(14, 14));  // lane uifix3: the state's mark
  // Lane uxwalk1: 7 of 16 rows showed over an empty half of the panel; the list takes the free height, no more than its rows.
  checks_->setMinimumHeight(120);
  checks_->header()->setStretchLastSection(false);
  checks_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
  checks_->header()->setSectionResizeMode(1, QHeaderView::Fixed);  // fitColumns
  checks_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  checks_->viewport()->installEventFilter(this);
  edit_->setObjectName(QStringLiteral("permitWorkflowEdit"));
  fix_->setObjectName(QStringLiteral("permitWorkflowFix"));
  fix_->setToolTip(translated("直す案を写しで試して、青い影で見せます。「適用」を押すまで何も変わりません"));
  preview_->setObjectName(QStringLiteral("permitWorkflowPreview"));
  confirmation_->setObjectName(QStringLiteral("permitWorkflowConfirmation"));
  confirmation_->setWordWrap(true);
  confirmation_->setTextFormat(Qt::PlainText);
  confirm_->setObjectName(QStringLiteral("permitWorkflowConfirm"));

  auto* right = new QVBoxLayout;
  open_ = open;  // lane effects1
  effects_ = new QToolButton(this);
  effects_->setObjectName(QStringLiteral("permitWorkflowEffects"));
  effects_->setAutoRaise(true);
  effects_->setToolButtonStyle(Qt::ToolButtonTextOnly);
  effects_->setPopupMode(QToolButton::InstantPopup);
  effects_->setMenu(new QMenu(effects_));
  effects_->menu()->setToolTipsVisible(true);
  effects_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);  // its words never widen the column
  effects_->hide();
  right->addWidget(effects_);
  right->addWidget(next_);
  // Lane uxwalk3: the words named the next row, and with another row selected nothing led there.
  goNext_->setObjectName(QStringLiteral("permitWorkflowGoNext"));
  goNext_->hide();
  connect(goNext_, &QPushButton::clicked, this, [this] {
    if (nextRow_ < 0 && phases_->currentRow() + 1 < phases_->count()) {  // lane blankwalk4
      phases_->setCurrentRow(phases_->currentRow() + 1);
      return;
    }
    if (nextRow_ < 0 || nextRow_ >= checks_->topLevelItemCount()) return;
    checks_->setCurrentItem(checks_->topLevelItem(nextRow_));
    checks_->scrollToItem(checks_->currentItem());
    checks_->setFocus(Qt::OtherFocusReason);
  });
  right->addWidget(goNext_, 0, Qt::AlignLeft);
  readAgain_ = new QPushButton(translated("もう一度読む"), this);  // lane panelfix1
  readAgain_->setObjectName(QStringLiteral("permitWorkflowReadAgain"));
  readAgain_->hide();
  connect(readAgain_, &QPushButton::clicked, this, [this] { stageChosen(); });
  right->addWidget(readAgain_, 0, Qt::AlignLeft);
  right->addWidget(checks_, 100);
  // Lane uilayout1 (案 3): what is done, and what is not asked of this house, folded under its number.
  const auto fold = [this, right](const char* name, Group group) {
    auto* head = new QToolButton(this);
    head->setObjectName(QLatin1String(name));
    head->setAutoRaise(true);
    head->setCheckable(true);
    head->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    right->addWidget(head, 0, Qt::AlignLeft);
    connect(head, &QToolButton::toggled, this, [this, group](bool on) { showGroup(group, on); });
    connect(head, &QToolButton::clicked, this, [this, group](bool on) { (group == Group::Done ? doneWanted_ : asideWanted_) = on; });
    return head;
  };
  done_ = fold("permitWorkflowDone", Group::Done);
  aside_ = fold("permitWorkflowAside", Group::Aside);
  brief_ = new QLabel(this);
  brief_->setObjectName(QStringLiteral("permitWorkflowBrief"));
  brief_->setWordWrap(true);
  brief_->setTextFormat(Qt::PlainText);
  brief_->hide();
  more_ = new QToolButton(this);
  more_->setObjectName(QStringLiteral("permitWorkflowMore"));
  more_->setAutoRaise(true);
  more_->setCheckable(true);
  more_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  more_->hide();
  connect(more_, &QToolButton::clicked, this, [this](bool on) {
    const int index = checks_->indexOfTopLevelItem(checks_->currentItem());
    openedItem_ = on && index >= 0 ? rows_[static_cast<std::size_t>(index)].item : QString();
    showSelectedCheck();
  });
  right->addWidget(brief_);
  right->addWidget(details_);
  right->addWidget(more_, 0, Qt::AlignLeft);
  auto* buttons = new QHBoxLayout;
  buttons->addWidget(edit_);
  buttons->addWidget(fix_);
  buttons->addStretch(1);
  right->addLayout(buttons);
  right->addWidget(confirmation_);
  // Lane panelfix1: on one line; a line more for the list (stage 1's last row was cut on a screen at 175 %).
  auto* marks = new QHBoxLayout;
  marks->addWidget(confirm_);
  noted_ = new QPushButton(translated("記録を書く..."), this);  // lane mcpaudit2: confirm_permit_stage's by, note, on
  noted_->setObjectName(QStringLiteral("permitWorkflowNote"));
  noted_->setToolTip(translated("確認した人・メモ・日を書いて、この工程に確認の印を付けます"));
  noted_->setAutoDefault(false);
  marks->addWidget(noted_);
  marks->addStretch(1);
  marks->addWidget(preview_);
  right->addLayout(marks);
  right->addStretch(1);
  auto* gate = new QLabel(translated("申請用出力は保留。申請先・適用法令・必要図書の確認が残っています。"), this);
  gate->setObjectName(QStringLiteral("permitWorkflowGate"));
  gate->setWordWrap(true);
  right->addWidget(gate);
  auto* layout = new QGridLayout(this);
  layout->setContentsMargins(6, 6, 6, 6);
  layout->addWidget(phases_, 0, 0);
  layout->addLayout(right, 1, 0);
  layout->setRowStretch(1, 1);

  connect(phases_, &QListWidget::currentRowChanged, this, [this] { stageChosen(); });
  connect(checks_, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item) {
    // A row folded away, chosen by its name (the AI, 「この項目へ」): its group opens.
    if (const int at = checks_->indexOfTopLevelItem(item); at >= 0 && item->isHidden())
      (groupOf(rows_[static_cast<std::size_t>(at)]) == Group::Done ? done_ : aside_)->setChecked(true);
    showSelectedCheck();
  });
  countTimer_ = new QTimer(this);
  countTimer_->setSingleShot(true);
  connect(countTimer_, &QTimer::timeout, this, &PermitWorkflowPanel::countStages);
  connect(edit_, &QPushButton::clicked, this, [this, open] {
    const int index = checks_->indexOfTopLevelItem(checks_->currentItem());
    if (index < 0 || rows_[index].action == Action::None) return;
    // docs/371 (U2): a summary row shows the stage that has the rows left.
    if (rows_[index].action == Action::GoToStage) {
      const int stage = rows_[index].target.toInt();
      if (stage >= 1 && stage <= phases_->count()) phases_->setCurrentRow(stage - 1);
      return;
    }
    open(rows_[index].action, rows_[index].target);
  });
  connect(fix_, &QPushButton::clicked, this, [this, open] {  // lane sitefix1b
    const int index = checks_->indexOfTopLevelItem(checks_->currentItem());
    if (index >= 0 && !rows_[index].fix.isEmpty()) open(Action::FixSiteFit, rows_[index].fix);
  });
  connect(confirm_, &QPushButton::clicked, this, [this, open] {
    const int phase = phases_->currentRow();
    // A mark changes no row but stage 12's (kept with the document): shown on the spot, as before (lane perfviewport).
    const auto before = document_.sequence();
    if (phase >= 0) open(confirmed_ ? Action::ClearConfirmation : Action::ConfirmStage, QString::number(phase + 1));
    markGiven_ = document_.sequence() != before;  // taken by modelChanged, which runs next
  });
  connect(noted_, &QPushButton::clicked, this, [this, open] {
    const auto before = document_.sequence();
    if (const int phase = phases_->currentRow(); phase >= 0) open(Action::NoteStage, QString::number(phase + 1));
    markGiven_ = document_.sequence() != before;
  });
  connect(preview_, &QPushButton::clicked, this, [open = std::move(open)] { open(Action::Preview, {}); });
  refreshTimer_->setSingleShot(true);
  connect(refreshTimer_, &QTimer::timeout, this, [this] { modelChanged(); });
  jobPoll_ = new QTimer(this);
  jobPoll_->setInterval(30);
  connect(jobPoll_, &QTimer::timeout, this, [this] {
    if (job_.valid() && job_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) jobDone();
  });
  document_.addListener([panel = QPointer<PermitWorkflowPanel>(this)] {
    if (panel) panel->markCountsOld();
    if (panel && panel->inSight() && !panel->refreshTimer_->isActive()) panel->refreshTimer_->start(0);
  });
  phases_->setCurrentRow(0);
}

PermitWorkflowPanel::~PermitWorkflowPanel() { leaveJobs(); }

// Lane panelfix1: the list's own width changes without the panel's: its scroll bar comes and goes with the rows, after they
// were put in. Its columns are given for the width it has.
bool PermitWorkflowPanel::eventFilter(QObject* watched, QEvent* event) {
  if (watched == checks_->viewport() && event->type() == QEvent::Resize) fitColumns();
  return QWidget::eventFilter(watched, event);
}

// Lane panelfix1: closing waited for the stage being read (8-14 s on a whole house). What reads has a copy of the model of
// its own; it stops at the next result it asks for, and the main window waits for that much when the program ends.
void PermitWorkflowPanel::leaveJobs() {
  *stop_ = true;
  jobPoll_->stop();
  countTimer_->stop();
  refreshTimer_->stop();
  leaveJob(std::move(job_));
  leaveJob(std::move(count_));
  leaveJob(std::move(effectsJob_));
}

std::shared_ptr<const PermitWorkflowPanel::Made> PermitWorkflowPanel::keptRows(int phase) const {
  // Stage 12 (11 here) shows the marks of stages 1-11 (人の確認).
  const auto kept = document_.keptAlready<std::shared_ptr<const Made>>("permit_workflow_panel:" + std::to_string(phase), phase == 11);
  return kept ? *kept : nullptr;
}

std::shared_ptr<const PermitWorkflowPanel::Made> PermitWorkflowPanel::keepRows(
    int phase, const std::function<std::shared_ptr<const Made>()>& make) {
  return document_.kept<std::shared_ptr<const Made>>("permit_workflow_panel:" + std::to_string(phase), make, phase == 11);
}

void PermitWorkflowPanel::bringCopy(std::shared_ptr<doc::Document>& copy, doc::KeptState& state, const doc::Document& now) {
  auto current = now.keptState(false);
  if (copy && state == current) {
    copy->settings().permitConfirmations = now.settings().permitConfirmations;
    copy->settings().labelPlacements = now.settings().labelPlacements;
    return;
  }
  // Lane blankwalk2: with what does not read the devices, from the document and from the copy before (only devices put since then).
  const auto fresh = std::make_shared<doc::Document>(now);
  fresh->takeKept(now);
  if (copy) fresh->takeKept(*copy);
  copy = fresh;
  state = std::move(current);
}

// The document changed: the numbers of the stages whose rows are not kept any more are of the model before (lane panelfix1:
// a mark, or a word moved on a drawing, leaves the others).
void PermitWorkflowPanel::markCountsOld() {
  changedAt_.restart();
  if (effects_->isVisibleTo(this) && !(effectsState_ == document_.keptState(false))) effects_->setEnabled(false);  // of the model before
  for (const auto& [phase, tally] : tallies_) {
    auto* item = phases_->item(phase);
    if (item->data(kTallyOldRole).toBool() || keptRows(phase)) continue;
    item->setData(kTallyOldRole, true);
    countsOld_ = true;
  }
}

void PermitWorkflowPanel::countFailed(int phase) {
  failedAt_[phase] = document_.sequence();
  tallies_.erase(phase);
  auto* item = phases_->item(phase);
  const QSignalBlocker block(phases_);
  item->setData(kTallyRole, QStringLiteral("?"));
  item->setData(kTallyKindRole, 1);
  item->setData(kTallyOldRole, false);
  item->setToolTip(translated("この工程は読めませんでした。選ぶと、もう一度読みます"));
}

void PermitWorkflowPanel::setTally(int phase, const Tally& tally) {
  auto* item = phases_->item(phase);
  if (!item) return;
  const QSignalBlocker block(phases_);
  const int need = tally.n[0], open = tally.n[1], done = tally.n[2], aside = tally.n[3];
  tallies_[phase] = tally;
  item->setData(kTallyRole, need > 0   ? translated("! 残り %1").arg(need)
                            : open > 0 ? translated("? 未評価 %1").arg(open)
                                       : QStringLiteral("✓"));
  item->setData(kTallyKindRole, need > 0 ? 0 : open > 0 ? 1 : 2);
  item->setData(kTallyOldRole, false);
  item->setToolTip(translated("確かめる・入れる項目 %1、未評価 %2、済み %3、対象外・参考 %4\n「✓」は残りの項目が無いという意味で、審査の合格ではありません").arg(need).arg(open).arg(done).arg(aside));
}

// Lane uilayout1 (案 3): what is left in each of the twelve stages, read on another thread from a copy of the document
// once the model has rested for a while, and only with the panel in front; never while the stage shown is being read. The rows
// are kept with the document, so a stage opened next is there at once.
void PermitWorkflowPanel::countStages() {
  if (!inSight()) return;
  // Lane effects1: the copy is being read for the effects: not touched until that ends.
  if (effectsJob_.valid() || counted()) {
    readEffects();
    return;
  }
  if (job_.valid() || refreshTimer_->isActive()) {
    countTimer_->start(500);
    return;
  }
  // A stage at a time: its mark comes as soon as it is read, and an edit waits for one stage at most.
  if (count_.valid()) {
    if (count_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
      countTimer_->start(60);
      return;
    }
    const bool same = countState_ == document_.keptState(countPhase_ == 11);
    try {
      const auto one = count_.get();
      if (same) keepRows(countPhase_, [one] { return one; });  // opened next: there at once (openStage)
    } catch (...) {  // lane panelfix1: the stages after it are counted all the same
      whyNotRead(countPhase_);
      if (same) countFailed(countPhase_);
    }
  }
  // Lane panelfix1: only the stages with no rows kept are read; a person's mark leaves the rows of stages 1-11.
  int next = 0;
  for (; next < phases_->count(); ++next) {
    if (const auto kept = keptRows(next)) {
      setTally(next, tallyOf(kept->rows));
      continue;
    }
    const auto failed = failedAt_.find(next);
    if (failed == failedAt_.end() || failed->second != document_.sequence()) break;
  }
  if (next >= phases_->count()) {
    countSequence_ = document_.sequence();
    countsOld_ = false;
    countTimer_->start(60);  // lane effects1
    return;
  }
  // Lane panelfix1: not while the person goes on editing.
  if (changedAt_.isValid() && changedAt_.elapsed() < countAfterMs_) {
    countTimer_->start(countAfterMs_ - static_cast<int>(changedAt_.elapsed()));
    return;
  }
  bringCopy(countDocument_, countDocumentState_, document_);
  if (snapshot_) countDocument_->takeKept(*snapshot_);  // lane blankwalk2
  countPhase_ = next;
  countState_ = document_.keptState(next == 11);
  ++countsStarted_;
  count_ = std::async(std::launch::async, [snapshot = std::shared_ptr<const doc::Document>(countDocument_), next, stop = stop_, hook = readHook_] {
    const doc::KeptStopScope scope(stop.get());
    if (hook) hook(next);
    return read(*snapshot, next);
  });
  countTimer_->start(60);
}

// Lane effects1 (docs/lanes/effects1.md): once every stage is counted, the rows the AI's 'effects' gives are read from the same
// copy (what the stages worked out is kept with it) and compared with the ones of the time before.
void PermitWorkflowPanel::readEffects() {
  if (effectsJob_.valid()) {
    if (effectsJob_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
      countTimer_->start(60);
      return;
    }
    std::shared_ptr<const doc::EffectReading> read;
    try {
      read = effectsJob_.get();
    } catch (...) {  // told to stop, or the kernel: nothing is said of this edit
    }
    if (effectsJobState_ == document_.keptState(false)) {
      effectsSequence_ = document_.sequence();
      effectsState_ = effectsJobState_;
      if (read && effectsRead_) effectsShown_ = doc::compareEffects(*effectsRead_, *read);
      else effectsShown_ = {};
      effectsRead_ = read;
      showEffects();
    }
    if (!counted() || effectsSequence_ != document_.sequence()) countTimer_->start(60);  // edited meanwhile
    return;
  }
  if (effectsSequence_ == document_.sequence()) return;
  // Another file: nothing of the one before to compare with.
  if (!effectsAnchor_.empty() && !document_.find(effectsAnchor_)) {
    const auto& rows = effectsRead_ ? effectsRead_->rows : std::vector<doc::EffectRow>{};
    if (std::none_of(rows.begin(), rows.end(), [&](const doc::EffectRow& r) {
          return std::any_of(r.ids.begin(), r.ids.end(), [&](const doc::ObjectId& id) { return document_.find(id) != nullptr; });
        }))
      effectsRead_.reset();
  }
  effectsAnchor_ = document_.objects().empty() ? doc::ObjectId() : document_.objects().front().id;
  auto now = document_.keptState(false);
  if (effectsRead_ && effectsState_ == now) {  // a mark, a word moved on a drawing, or an edit taken back
    effectsSequence_ = document_.sequence();
    effects_->setEnabled(true);
    return;
  }
  if (job_.valid() || refreshTimer_->isActive() || (changedAt_.isValid() && changedAt_.elapsed() < countAfterMs_)) {
    countTimer_->start(500);
    return;
  }
  bringCopy(countDocument_, countDocumentState_, document_);
  effectsJobState_ = std::move(now);
  effectsJob_ = std::async(std::launch::async, [snapshot = std::shared_ptr<const doc::Document>(countDocument_), stop = stop_] {
    const doc::KeptStopScope scope(stop.get());
    return doc::readEffects(*snapshot, doc::EffectLevel::Stages);
  });
  countTimer_->start(60);
}

void PermitWorkflowPanel::forgetEffects() {
  effectsRead_.reset();
  effectsShown_ = {};
  effectsState_ = {};
  effectsSequence_ = ~std::uint64_t{0};
  effectsAnchor_.clear();
  showEffects();
}

void PermitWorkflowPanel::showEffects() {
  const doc::EditEffects& e = effectsShown_;
  QMenu* menu = effects_->menu();
  menu->clear();
  effects_->setEnabled(true);
  if (e.none()) {
    effects_->hide();
    return;
  }
  QStringList words;
  if (e.more()) words << translated("増えた %1").arg(e.more());
  if (e.less()) words << translated("消えた %1").arg(e.less());
  if (!e.changed.empty()) words << translated("変わった %1").arg(e.changed.size());
  effects_->setText(translated("さっきの変更で　%1").arg(words.join(QStringLiteral("・"))));
  effects_->setToolTip(translated("前に数えた時のモデルと、工程 1〜10 の項目とモデルの点検を比べた違いです。押すと一覧が出て、選んだ物の場所へ行きます。"
                                  "\n見ていない物：図面一式の紙の点検。法令の適否の判断ではありません"));
  QFont font = effects_->font();
  font.setBold(e.more() > 0);
  effects_->setFont(font);
  constexpr int kMost = 12;  // of each, in the menu
  const auto section = [&](const QString& title, std::size_t count) {
    if (!count) return;
    if (!menu->isEmpty()) menu->addSeparator();
    auto* head = menu->addAction(title + QStringLiteral("　%1").arg(count));  // (addSection's words are not drawn on Windows)
    QFont bold = menu->font();
    bold.setBold(true);
    head->setFont(bold);
    head->setEnabled(false);
  };
  int put = 0;
  const auto line = [&](const doc::EffectRow& r, const QString& states, const QString& tip) {
    if (++put > kMost) return;
    QString text = r.stage > 0 ? translated("工程 %1　").arg(r.stage) : QString();
    text += effectTitle(r);
    if (!r.where.empty()) text += QStringLiteral("（%1）").arg(QString::fromStdString(r.where));
    text += QStringLiteral("　") + states;
    text = QFontMetrics(menu->font()).elidedText(text, Qt::ElideMiddle, 520);
    auto* action = menu->addAction(text.replace(QLatin1Char('&'), QStringLiteral("&&")));
    action->setToolTip(tip.left(700));
    connect(action, &QAction::triggered, this, [this, r] { goToEffect(r); });
  };
  const auto rest = [&](std::size_t count) {
    if (count > kMost) menu->addAction(translated("ほか %1").arg(count - kMost))->setEnabled(false);
    put = 0;
  };
  const auto change = [&](const doc::EffectChange& c) {
    QStringList tip;
    for (const auto& l : c.was) tip << translated("前：") + QString::fromStdString(l);
    for (const auto& l : c.is) tip << translated("今：") + QString::fromStdString(l);
    const QString before = QString::fromStdString(c.before.state), after = QString::fromStdString(c.after.state);
    line(c.after, before == after ? after : before + QStringLiteral(" → ") + after, tip.join(QLatin1Char('\n')));
  };
  const auto row = [&](const doc::EffectRow& r) { line(r, QString::fromStdString(r.state), QString::fromStdString(r.text)); };
  section(translated("増えた"), e.more());
  for (const auto& c : e.worse) change(c);
  for (const auto& r : e.added) row(r);
  rest(e.more());
  section(translated("消えた"), e.less());
  for (const auto& r : e.gone) row(r);
  for (const auto& c : e.better) change(c);
  rest(e.less());
  section(translated("値や状態が変わった"), e.changed.size());
  for (const auto& c : e.changed) change(c);
  rest(e.changed.size());
  effects_->show();
}

// To its stage and its row, and its things selected and brought into view.
void PermitWorkflowPanel::goToEffect(const doc::EffectRow& row) {
  if (row.stage > 0) {
    phases_->setCurrentRow(row.stage - 1);
    QString item = QString::fromStdString(row.title);
    const auto find = [&](const QString& name) {
      return std::find_if(rows_.begin(), rows_.end(), [&](const Check& c) { return c.item == name || c.item.startsWith(name); });
    };
    auto at = find(item);
    if (at == rows_.end() && item.contains(QStringLiteral("："))) {  // a place of a row of several: shown by its own name
      at = find(item.section(QStringLiteral("："), 1));
      if (at == rows_.end()) at = find(item.section(QStringLiteral("："), 0, 0));
    }
    if (at != rows_.end())
      if (auto* shown = checks_->topLevelItem(static_cast<int>(std::distance(rows_.begin(), at)))) {
        checks_->setCurrentItem(shown);
        checks_->scrollToItem(shown);
      }
  }
  QStringList ids;
  for (const doc::ObjectId& id : row.ids)
    if (document_.find(id)) ids << QString::fromStdString(id);
  if (!ids.isEmpty()) open_(Action::ShowObjects, ids.join(QLatin1Char('\n')));
}

// The rows of a group shown or folded, and its head's words.
void PermitWorkflowPanel::showGroup(Group group, bool on) {
  for (int i = 0; i < checks_->topLevelItemCount(); ++i)
    if (groupOf(rows_[static_cast<std::size_t>(i)]) == group) checks_->topLevelItem(i)->setHidden(!on);
  (group == Group::Done ? done_ : aside_)->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
  fitColumns();
}

void PermitWorkflowPanel::showEvent(QShowEvent* event) {
  QWidget::showEvent(event);
  openStage(true);  // lane panelfix1: edited while it was closed, a whole house is read on the side
}

void PermitWorkflowPanel::broughtToFront() {
  if (!counted() || !effectsKnown()) countTimer_->start(countAfterMs_);
  if ((readSequence_ == document_.sequence() && !stale_) || job_.valid() || refreshTimer_->isActive()) return;
  refreshTimer_->start(0);  // once it is laid out in front
}

void PermitWorkflowPanel::Reading::readSiteChecks() {
  const auto& settings = document_.settings();
  const auto& site = settings.siteBoundary;
  const auto missing = translated("未入力");
  const auto review = translated("要再照合");
  const auto entered = translated("入力済み");
  const auto boundaryHelp = translated("敷地の閉じた折れ線か水平面を1つ選んで登録します。まだ無い時は、下のボタンで矩形を描き始められます（四角でない敷地は、線（L）で描いて閉じ、選んでからこのボタン）。");
  const auto boundaryEdit = translated("選んだ輪郭を敷地境界にする");
  const auto geometry = site ? document_.siteBoundaryGeometry(site->outline) :
      Result<doc::SiteBoundaryGeometry>::failure({});
  canPreview_ = geometry.ok();
  if (site) {
    if (geometry) {
      rows_.push_back({translated("敷地境界"), entered,
          translated("敷地境界 %1 m²\n確認資料 %2")
              .arg(QString::number(geometry->areaMm2 / 1e6, 'f', 3), QString::fromStdString(site->source)),
          boundaryEdit, Action::Boundary});
    } else {
      rows_.push_back({translated("敷地境界"), review, QString::fromStdString(geometry.error()),
                       boundaryEdit, Action::Boundary, true});
    }
  } else {
    // Lane blankwalk4: what the button does now: draws, or takes the outline that was drawn (said, with its area).
    std::optional<double> drawn;
    for (const auto& o : document_.objects())
      if (!o.attributes.count("kind") && o.parent.empty() && (o.kind() == doc::ObjectKind::Curve || o.kind() == doc::ObjectKind::Face))
        if (const auto outline = document_.siteBoundaryGeometry(o.id)) drawn = std::max(drawn.value_or(0.0), outline->areaMm2);
    rows_.push_back({translated("敷地境界"), missing,
                     drawn ? translated("描いた輪郭（%1 m²）があります。下のボタンで敷地境界にします（輪郭が 2 つ以上ある時は、先に敷地の輪郭をクリックします）。")
                                 .arg(QString::number(*drawn / 1e6, 'f', 2))
                           : boundaryHelp,
                     drawn ? translated("描いた輪郭を敷地境界にする") : translated("敷地の形を描く"), Action::Boundary, true});
  }

  const auto northEdit = translated("真北の角度を入力");
  if (const auto& north = settings.siteNorth) {
    rows_.push_back({translated("真北"), entered,
        translated("モデルの +Y から時計回り %1°\n確認資料 %2\n確認日 %3")
            .arg(QString::number(north->angle, 'g', 8), QString::fromStdString(north->source),
                 QString::fromStdString(north->checkedOn)),
        northEdit, Action::North});
  } else {
    rows_.push_back({translated("真北"), missing, translated("真北の角度と確認資料・日付を入力します。"),
                     northEdit, Action::North, true});
  }

  const auto roadLabel = translated("道路・接道");
  const auto groundLabel = translated("接地外周・高さ");
  if (!canPreview_) {
    const auto prerequisite = translated("敷地境界を登録すると入力できます。");
    rows_.push_back({roadLabel, translated("敷地境界待ち"), prerequisite, {}});
    rows_.push_back({groundLabel, translated("敷地境界待ち"), prerequisite, {}});
  } else {
    const auto& road = site->road;
    const auto roadEdit = translated("道路・接道情報を入力");
    const auto roadHelp = translated("道路側にある敷地外周の辺を1本選び、確認資料と寸法を入力します。");
    if (!road) {
      rows_.push_back({roadLabel, missing, roadHelp, roadEdit, Action::Road, true});
    } else if (!document_.siteRoadsOnOutline(*geometry)) {
      rows_.push_back({roadLabel, review, translated("道路側の辺が変わりました。") + roadHelp,
                       roadEdit, Action::Road, true});
    } else {
      // docs/369: every road of the site (a corner site has more than one).
      QStringList lines;
      bool partial = false;
      const auto roads = document_.siteRoadEdges(*geometry);
      for (const auto& r : roads) {
        const auto& one = *r.road;
        const auto kind = one.kind.empty() ? missing : QString::fromStdString(one.kind);
        const auto width = one.widthMm > 0 ? metres(one.widthMm) : missing;
        const auto frontage = one.frontageMm > 0 ? metres(one.frontageMm) : missing;
        partial = partial || one.kind.empty() || one.widthMm <= 0 || one.frontageMm <= 0;
        lines << (roads.size() > 1 ? translated("道路 %1：").arg(lines.size() + 1) : QString()) +
                     translated("種別 %1\n幅員 %2　接道長 %3\n確認資料 %4")
                         .arg(kind, width, frontage, QString::fromStdString(one.source));
        if (const auto issue = doc::roadSurfaceIssue(document_, one); !issue.empty()) {  // lane auditfix1
          lines.back() += QStringLiteral("\n") + QString::fromStdString(issue);
          partial = true;
        }
      }
      const std::string touching = doc::roadContactIssue(roads);  // lane lawsafe1
      if (!touching.empty()) lines << QString::fromStdString(touching);
      rows_.push_back({roadLabel, partial ? translated("入力不足") : !touching.empty() ? translated("要確認") : entered, lines.join(QStringLiteral("\n")),
                       roadEdit, Action::SavedRoad, partial || !touching.empty()});
    }

    const auto& ground = site->ground;
    const auto groundEdit = translated("接地外周・高さを開く");
    if (!ground) {
      // Lane blankwalk4: asked for before there was a building: it can wait (its button draws the outline all the same).
      const bool house = std::any_of(document_.objects().begin(), document_.objects().end(), [](const auto& o) {
        const auto kind = o.attributes.find("kind");
        return kind != o.attributes.end() && kind->second == "wall";
      });
      if (house)
        rows_.push_back({groundLabel, missing, translated("建物の接地外周を選び、基準点と測点の高さを入力します。"),
                         groundEdit, Action::Ground, true});
      else
        rows_.push_back({groundLabel, translated("建物の後で"), translated("工程 3 で壁を作ると、外壁の形から自動で決まります（その後で、ここで高さを入れます）。壁を作る前に決める時は、建物の接地外周を地面に描いて選びます。"),
                         groundEdit, Action::Ground, false});
    } else {
      const auto placement = document_.checkSiteGroundPlacement(*ground);
      const auto report = document_.siteGroundReport(*ground);
      if (!placement || !report) {
        rows_.push_back({groundLabel, review, translated("旧参考平均は保留。\n") +
                            QString::fromStdString(!placement ? placement.message() : report.error()),
                        report ? groundEdit : translated("選択した接地外周を開く"),
                        report ? Action::SavedGround : Action::Ground, true});
      } else {
        const bool linked = ground->placement.has_value();
        QString details = translated("参考平均 %1（基準点 %2）\n確認資料 %3")
            .arg(metres(report->averageMm()), QString::fromStdString(ground->datum), QString::fromStdString(ground->source));
        if (!linked) details += translated("\n参考平均はこのまま使えます。右のボタンの「関連する建物」で建物を選ぶと、建物を動かした時に測点の照合をやり直すよう知らせます（木造架構を作ると、その架構に自動で関連付けます）。");
        rows_.push_back({groundLabel, linked ? translated("参考値あり") : translated("建物未関連"),
                         details, groundEdit, Action::SavedGround, !linked});
      }
    }
  }
  // docs/206: the group of use zones (for the daylight factor, docs/205).
  {
    const auto zoneLabel = translated("用途地域の区分");
    const auto zoneEdit = translated("用途地域の区分を入力");
    const doc::Object* outline = site ? document_.find(site->outline) : nullptr;
    const auto value = [&](const char* key) {
      if (!outline) return std::string();
      const auto it = outline->attributes.find(key);
      return it == outline->attributes.end() ? std::string() : it->second;
    };
    const std::string zone = value("use_zone");
    if (!canPreview_) {
      rows_.push_back({zoneLabel, translated("敷地境界待ち"), translated("敷地境界を登録すると入力できます。"), {}});
    } else if (zone.empty()) {
      rows_.push_back({zoneLabel, missing,
                       translated("住居系・工業系・商業系（指定なしを含む）のどれかと確認資料を入れます。採光補正係数の式（施行令 第 20 条 2 項）を選ぶのに使います。"),
                       zoneEdit, Action::Zone, true});
    } else {
      const auto name = zone == "residential" ? translated("住居系") : zone == "industrial" ? translated("工業系") : translated("商業系・指定なし");
      rows_.push_back({zoneLabel, entered,
                       translated("%1\n確認資料 %2\n用途地域そのもの（どの地域か）の確認は申請先で行います。")
                           .arg(name, QString::fromStdString(value("use_zone_source"))),
                       zoneEdit, Action::Zone});
    }
  }

  // docs/369 (A8-4): the site plan's drainage and retaining walls.
  {
    const auto label = translated("配置図の排水・擁壁");
    if (!canPreview_) {
      rows_.push_back({label, translated("敷地境界待ち"), translated("敷地境界を登録すると入力できます。"), {}});
    } else {
      const auto drainage = doc::siteDrainageCheck(document_);
      rows_.push_back({label, QString::fromStdString(drainage.state), QString::fromStdString(drainage.details),
                       translated("排水・擁壁を入力"), Action::SiteDrainage, drainage.attention});
    }
  }
  // docs/lanes/fence.md: the fences (a row each, and the rows to look at), each to the fences' screen.
  const bool fences = !doc::siteFencesOf(document_).fences.empty();
  if (canPreview_)
    for (const auto& c : doc::siteFenceChecks(document_))
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       fences ? translated("塀を直す") : translated("塀を描く・塀なし"), Action::SiteFence, c.attention});
  // docs/lanes/porch.md: the porches and outside steps (a row each), each to its window; none: how to add one.
  for (const auto& c : doc::porchSiteChecks(document_))
    rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                     c.targets.empty() ? translated("付け方") : translated("ポーチを直す"), Action::Porch, c.attention,
                     c.targets.empty() ? QString() : QString::fromStdString(c.targets.front())});
  // docs/lanes/region2.md: the region's rules on the site (路地状・がけ・角敷地) and its fire areas, each to where it is
  // given: the site's conditions at its part, or the project outline at 防火地域 / 地名地番.
  for (const auto& c : doc::siteOrdinanceChecks(document_)) {
    const bool fire = c.item == doc::kFireAreaItem;
    const bool unknownRegion = c.state == "未確認";
    const QString part = c.item == doc::kFlagLotItem ? QStringLiteral("flag_lot")
                         : c.item == doc::kCliffItem ? QStringLiteral("cliff")
                         : c.item == doc::kSubAreaItem ? QStringLiteral("area")  // docs/lanes/kanto2.md
                                                     : QStringLiteral("corner");
    // docs/lanes/regionhiro.md: the 省エネ 地域の区分 (to the part of the city when it is not found, else to where the
    // 地域の区分 is given) and the 垂直積雪量 (to the part, or the site's height above sea level).
    if (c.item == doc::kEnergyZoneItem || c.item == doc::kSnowItem) {
      const bool needArea = c.details.find("区域がまだ決まっていません") != std::string::npos;
      const bool zone = c.item == doc::kEnergyZoneItem;
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       needArea ? translated("区域を選ぶ") : zone ? translated("地域の区分を入れる") : c.details.find("標高") != std::string::npos ? translated("敷地の標高を入れる") : translated("敷地の条件を入れる"),
                       needArea || !zone ? Action::SiteOrdinance : Action::EnergyRoute, c.attention,
                       needArea ? QStringLiteral("area") : zone ? QString() : QStringLiteral("snow")});
      continue;
    }
    if (fire) {
      const auto outline = doc::projectOutline(document_);
      const bool noAddress = !outline.count("address") || outline.at("address").empty();
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       noAddress ? translated("地名地番を入れる") : translated("防火地域を入れる"), Action::Outline, c.attention,
                       noAddress ? QStringLiteral("address") : QStringLiteral("fire_zone")});
    } else if (unknownRegion) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("地域を選ぶ"), Action::Outline, c.attention, QStringLiteral("region")});
    } else {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       c.item == doc::kCornerItem && !canPreview_ ? translated("敷地境界を登録") : translated("敷地の条件を入れる"),
                       c.item == doc::kCornerItem && !canPreview_ ? Action::Boundary : Action::SiteOrdinance, c.attention, part});
    }
  }
  // Lane district: 地区計画・建築協定, each to their screen.
  for (const auto& c : doc::districtSiteChecks(document_)) {
    const bool agreement = c.item == doc::kAgreementItem;
    const bool area = c.item == doc::kDistrictAreaItem;
    rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                     agreement ? translated("建築協定を入れる") : translated("地区計画を入れる"), Action::DistrictPlan, c.attention,
                     agreement ? QStringLiteral("agreement") : area ? QStringLiteral("area") : QStringLiteral("items")});
  }
  // docs/390 (A10-2): the site's region: the button opens the project outline at 地域のデータ.
  {
    const auto c = doc::regionCheck(document_);
    rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                     translated("地域を選ぶ"), Action::Outline, c.attention, QStringLiteral("region")});
  }
  // docs/214: the project's items that are not in the model.
  {
    const auto checks = doc::permitSiteChecks(document_);
    const auto& c = checks.back();
    rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                     translated("計画概要の項目を入力"), Action::Outline, c.attention});
  }

  rows_.push_back({translated("確認申請のWord様式"), translated("下書き"),
      translated("確認申請書・建築計画概要書（国の様式）に転記します。転記元と記入が残る欄を確認できます。"),
      translated("Word様式を開く"), Action::WordForms});
  rows_.push_back({translated("提出図書（地域の受付書式）"), translated("照合"),
      translated("受付書類と、現在のモデル・提出フォルダにある図書の候補を確認します。"),
      translated("提出図書を照合"), Action::Submission});

  rows_.push_back({translated("申請条件"), translated("未評価"),
      translated("申請先・適用ルートと最新の法令を確認します。道路・接道と、高低差が3mを超える時の地盤面の区分の確認が残っています（地盤面算出表は図面一式に入ります）。"),
      translated("申請先を入れる"), Action::Outline, false, QStringLiteral("form_application_to")});
}

void PermitWorkflowPanel::Reading::readRoomOpeningChecks() {
  const auto data = doc::roomOpeningInputs(document_);
  const auto missing = translated("未入力");
  const auto unevaluated = translated("未評価");
  int daylightOff = 0, daylightOpen = 0, ventilationOff = 0, ventilationOpen = 0;  // docs/203
  int mechanicalOff = 0, mechanicalOpen = 0;                                        // docs/211
  // docs/371 (U2): what the summary rows select: the walls of the openings with no factor (no area)
  // given, or the room when all its openings have one; for the mechanical ventilation the rooms.
  QStringList daylightTargets, ventilationTargets, mechanicalTargets;
  double mechanicalNeed = 0;  // lane base522: of the rooms its row selects
  const auto add = [](QStringList& list, const std::string& id) {
    const auto q = QString::fromStdString(id);
    if (!q.isEmpty() && !list.contains(q)) list << q;
  };
  if (data.rooms.empty()) {
    rows_.push_back({translated("室"), missing, translated("平面で閉じた壁の内側に室を置き、用途・天井高を設定します。"),
                     translated("室の一覧を開く"), Action::Rooms, true});
  }
  for (const auto& entry : data.rooms) {
    const auto& room = entry.room;
    const auto area = room.counted && room.innerKnown
        ? QString::number(room.innerArea / 1e6, 'f', 3) + QStringLiteral(" m²") : unevaluated;
    QString details = translated("用途 %1　内法 %2\n天井高 %3")
        .arg(room.use.empty() ? missing : QString::fromStdString(room.use), area,
             room.ceilingHeight > 0 ? metres(room.ceilingHeight) : missing);
    if (room.use.empty() || room.ceilingHeight <= 0)
      details += translated("\n室を選び、プロパティで用途・天井高を入力します。");
    if (!room.closed) details += translated("\n室の輪郭が閉じていません。");
    else if (!room.counted) details += translated("\n同じ範囲に別の室があります。");
    details += translated("\n開口候補 %1件").arg(entry.openingIndices.size());
    for (std::size_t i = 0; i < std::min<std::size_t>(entry.openingIndices.size(), 3); ++i) {
      const auto& opening = data.openings[entry.openingIndices[i]];
      details += QStringLiteral("\n%1　%2 × %3 mm")
          .arg(QString::fromStdString(opening.mark), QString::number(opening.width, 'g', 8),
               QString::number(opening.height, 'g', 8));
    }
    if (entry.openingIndices.size() > 3) details += translated("\n残り %1件").arg(entry.openingIndices.size() - 3);
    // docs/lanes/permit-gaps.md: the doors to the next room or the hall face no outside air: shown apart, not counted.
    if (!entry.innerIndices.empty()) {
      QStringList marks;
      for (const std::size_t i : entry.innerIndices) marks << QString::fromStdString(data.openings[i].mark);
      details += translated("\n外気に面しない（数えない）%1件：%2").arg(entry.innerIndices.size()).arg(marks.join(QStringLiteral("・")));
    }
    // docs/203: daylight and ventilation from the factors and areas given for the candidates.
    const doc::RoomDaylightCheck check = doc::roomDaylightCheck(entry);
    details += translated("\n採光：%1　%2").arg(QString::fromStdString(check.daylightState), QString::fromStdString(check.daylightText));
    details += translated("\n換気：%1　%2").arg(QString::fromStdString(check.ventilationState), QString::fromStdString(check.ventilationText));
    details += translated("\n機械換気：%1　%2").arg(QString::fromStdString(check.mechanicalState), QString::fromStdString(check.mechanicalText));
    if (check.mechanicalState == "参考値を外れる") ++mechanicalOff;
    else if (check.mechanicalState != "参考値内" && check.mechanicalState != "対象外") ++mechanicalOpen;
    if (check.daylightState == "参考値を外れる") ++daylightOff;
    else if (check.daylightState != "参考値内" && check.daylightState != "対象外") ++daylightOpen;
    if (check.ventilationState == "参考値を外れる") ++ventilationOff;
    else if (check.ventilationState != "参考値内" && check.ventilationState != "対象外") ++ventilationOpen;
    const auto targetsFor = [&](QStringList& list, const std::string& state, bool daylight) {
      if (state == "参考値内" || state == "対象外") return;
      bool wall = false;
      for (const std::size_t i : entry.openingIndices) {
        const auto& opening = data.openings[i];
        if (daylight && !opening.noDaylight.empty()) continue;  // smallfix5: a door without glass
        if ((daylight ? opening.daylightFactor : opening.ventilationM2) < 0) {
          add(list, opening.host);
          wall = true;
        }
      }
      if (!wall) add(list, room.id);
    };
    targetsFor(daylightTargets, check.daylightState, true);
    targetsFor(ventilationTargets, check.ventilationState, false);
    if (check.mechanicalState != "参考値内" && check.mechanicalState != "対象外") add(mechanicalTargets, room.id), mechanicalNeed += check.mechanicalRequiredM3h;
    QString name = QString::fromStdString(room.name);
    if (!room.level.empty()) name = QString::fromStdString(room.level) + QStringLiteral("　") + name;
    // Lane blankwalk6: a room named 吹抜け has its use in its name.
    const bool incomplete = !room.counted || !room.innerKnown || (room.use.empty() && !doc::isVoidRoom(room.name, room.use)) || room.ceilingHeight <= 0;
    rows_.push_back({name, incomplete ? translated("入力不足") : translated("室データあり"), details,
                     translated("モデルで室を選択"), Action::SelectRoom, incomplete, QString::fromStdString(room.id)});
  }
  // Lane blankwalk5: it was 「要照合」 for good and only opened the schedule. What it asks is the kind of each opening's fitting (the air and
  // the light go by it) and that every opening is some room's: both told, the walls selected, and done when they are.
  {
    QStringList noFitting, noRoom, hosts;
    for (const auto& o : data.openings)
      if (o.fitting.empty() && !o.noFitting && !o.forStair) noFitting << QString::fromStdString(o.mark + "（" + o.hostName + "）"), add(hosts, o.host);
    for (const std::size_t i : data.unmatched) {
      const auto& o = data.openings[i];
      if (o.forStair || o.inner) continue;
      noRoom << QString::fromStdString(o.mark + "（" + o.hostName + "）");
      add(hosts, o.host);
    }
    const auto few = [](const QStringList& names) {
      return names.mid(0, 6).join(QStringLiteral("・")) + (names.size() > 6 ? translated(" ほか %1件").arg(names.size() - 6) : QString());
    };
    QString words = translated("壁の開口 %1件。").arg(data.openings.size());
    if (data.openings.empty()) words += translated("窓・戸をまだ置いていません（工程 3 で置きます）。");
    if (!noFitting.isEmpty())
      words += translated("\n建具の種類が未入力 %1件：%2\nすること：下のボタンで壁を選び、属性の開口の「建具」で、引違い・片開きなどを選びます（建具を付けない所は「建具なし」）。").arg(noFitting.size()).arg(few(noFitting));
    if (!noRoom.isEmpty())
      words += translated("\nどの室の窓か分からない外壁の開口 %1件：%2\nすること：その内側に室を置くか、室の輪郭を閉じます。").arg(noRoom.size()).arg(few(noRoom));
    if (!data.openings.empty() && hosts.isEmpty()) words += translated("どの開口にも建具の種類が入り、外壁の開口はどれも室の窓です。ここでする事はありません。");
    const bool open = data.openings.empty() || !hosts.isEmpty();
    rows_.push_back({translated("開口候補"), data.openings.empty() ? missing : open ? translated("要照合") : translated("入力済み"), words,
                     hosts.isEmpty() ? translated("建具表を開く") : translated("その壁を選ぶ（%1 枚）").arg(hosts.size()),
                     hosts.isEmpty() ? Action::Openings : Action::ShowObjects, open, hosts.join(QLatin1Char('\n'))});
  }
  // docs/203: the rooms' comparisons summed up; the factors and areas are given per opening.
  const auto selectButton = [](const QStringList& ids) {
    return ids.isEmpty() ? QString() : translated("モデルで %1 個を選択").arg(ids.size());
  };
  const auto summary = [&](int off, int open) {
    return off > 0 ? translated("要確認") : open > 0 ? unevaluated : data.rooms.empty() ? missing : translated("参考値内");
  };
  const auto basis = translated("\n開口ごとの採光補正係数・換気に有効な面積は、壁を選んでプロパティの開口の「採光係数」「換気」で入れます"
                                "。室の区分は室のプロパティの「居室の区分」。"
                                "ボタンで、入力の無い開口の壁（どの開口にも入っている時は室）を選びます。"
                                "\n根拠：建築基準法 第 28 条 1・2・4 項、施行令 第 19 条 3 項（表（三）住宅の居住のための居室 1/7）・第 20 条"
                                "（e-Gov、2026-11-20 確認）。合否の判定ではありません。");
  rows_.push_back({translated("採光"), summary(daylightOff, daylightOpen),
      translated("参考値を外れる室 %1、未入力・未評価の室 %2。採光補正係数は、この下の「採光補正係数（モデルから）」の行のボタンで、敷地と建物の形から求めて入れられます。")
              .arg(daylightOff).arg(daylightOpen) + basis, selectButton(daylightTargets),
      daylightTargets.isEmpty() ? Action::None : Action::SelectObjects, daylightOff + daylightOpen > 0,
      daylightTargets.join(QLatin1Char('\n'))});
  // Lane blankwalk5: the row only selected the walls. What can be told by the fitting is given with one press; the rest by name.
  QStringList byHand;
  int byFitting = 0;
  for (const auto& one : doc::ventilationAreasToGive(document_)) {
    if (one.m2 >= 0.0) ++byFitting;
    else byHand << QString::fromStdString(one.name);
  }
  QString way;
  if (ventilationOpen > 0 && byFitting > 0)
    way = translated("すること：下のボタンで、引違い・片引き（片側）と開き戸・開き窓（全面）の %1 個に、換気に有効な面積を入れます。\n").arg(byFitting);
  else if (ventilationOpen > 0 && !byHand.isEmpty())
    way = translated("すること：下のボタンで壁を選び、属性の開口の「換気」に、開けられる部分の面積を入れます。\n");
  else if (ventilationOff > 0)
    way = translated("すること：外れる室の窓を大きくするか足します。無理な時は、室の属性の「機械換気」で換気設備を入れます。\n");
  if (ventilationOpen > 0 && !byHand.isEmpty())
    way += translated("建具の開き方だけでは決まらない開口 %1 個（製品の資料で確かめて手で入れます）：%2%3\n").arg(byHand.size()).arg(byHand.mid(0, 6).join(QStringLiteral("・")), byHand.size() > 6 ? translated(" ほか") : QString());
  if (ventilationOpen > 0 && byFitting > 0)
    rows_.push_back({translated("自然換気"), summary(ventilationOff, ventilationOpen),
        way + translated("参考値を外れる室 %1、未入力・未評価の室 %2。").arg(ventilationOff).arg(ventilationOpen) + basis,
        translated("換気の面積を建具から入れる（%1 個）").arg(byFitting), Action::ApplyVentilation, true});
  else
  rows_.push_back({translated("自然換気"), summary(ventilationOff, ventilationOpen),
      way + translated("参考値を外れる室 %1、未入力・未評価の室 %2。ふすま・障子などで仕切った二室を一室とみなす扱い（法 28 条 4 項）は、まだ見ていません。")
              .arg(ventilationOff).arg(ventilationOpen) + basis, selectButton(ventilationTargets),
      ventilationTargets.isEmpty() ? Action::None : Action::SelectObjects, ventilationOff + ventilationOpen > 0,
      ventilationTargets.join(QLatin1Char('\n'))});
  {
    // docs/205: the daylight factors worked out from the site and the building (令 20 条 2 項).
    const auto estimates = doc::daylightFactorEstimates(document_);
    int worked = 0;
    QString lines;
    std::set<std::string> problems;
    for (const auto& e : estimates) {
      if (e.factor >= 0) {
        ++worked;
        if (worked <= 5)
          lines += translated("\n%1（%2）　係数 %3　D/H = %4/%5%6")
                       .arg(QString::fromStdString(e.mark), QString::fromStdString(e.over))
                       .arg(e.factor, 0, 'f', 2)
                       .arg(e.horizontal, 0, 'f', 0)
                       .arg(e.vertical, 0, 'f', 0)
                       .arg(e.facesRoad ? translated("（道の反対側まで）") : QString());
      } else {
        problems.insert(e.problem);
      }
    }
    QString details = estimates.empty() ? translated("壁の開口がありません。")
                                        : translated("求められた開口 %1／%2。").arg(worked).arg(estimates.size()) + lines;
    for (const auto& p : problems) details += translated("\n求められない理由：%1").arg(QString::fromStdString(p));
    details += translated("\n敷地境界・道路と建物の形から、開口の上にある部分ごとに 水平距離÷垂直距離 の最小を採光関係比率にして、"
                          "用途地域の区分の式で求めます。天窓・縁側・公園や川に面する場合、採光上支障のない庇は見ていません。"
                          "ボタンで開口の「採光係数」に入れます（根拠つき、Ctrl+Z 1 回で戻せます）。");
    rows_.push_back({translated("採光補正係数（モデルから）"), worked > 0 ? translated("計算値あり") : unevaluated, details,
                     worked > 0 ? translated("計算した係数を開口に入れる") : QString(),
                     worked > 0 ? Action::ApplyDaylightFactors : Action::None, worked == 0 && !estimates.empty()});
  }
  // Lane base522: the button only selected the rooms; where the fan's airflow goes, and what one fan for all of them is, was not told.
  QString fanWay;
  if (!mechanicalTargets.isEmpty())
    fanWay = translated("すること：下のボタンで室を選びます。属性の「24 時間換気」に、①換気設備の名前（1 台で家中なら、全部の室に同じ名前）、②機械換気の量（その 1 台の有効換気量）を入れます。\n") +
             (mechanicalNeed > 0 ? translated("選ぶ %1 室の必要有効換気量の合計は %2 m³/h です。\n").arg(mechanicalTargets.size()).arg(mechanicalNeed, 0, 'f', 1) : QString());
  rows_.push_back({translated("機械換気"), summary(mechanicalOff, mechanicalOpen),
      fanWay + translated("参考値を外れる室 %1、未入力・未評価の室 %2。室ごとに 回数（住宅等の居室 0.5、その他 0.3）×床面積×天井高 を、"
                 "入れた有効換気量（室のプロパティの「機械換気の量」）と比べます（施行令 第 20 条の 8、e-Gov 2026-11-21 確認）。"
                 "同じ名前の換気設備の室は、必要量の合計と比べます。機器の資料は見ていません。")
          .arg(mechanicalOff).arg(mechanicalOpen), mechanicalTargets.isEmpty() ? QString() : translated("換気扇の風量を入れる（%1 室）").arg(mechanicalTargets.size()),
      mechanicalTargets.isEmpty() ? Action::None : Action::RoomFan, mechanicalOff + mechanicalOpen > 0,
      mechanicalTargets.join(QLatin1Char('\n'))});
  // docs/368 (A7): the Order's rows for the rooms (令21条 天井の高さ、内装制限、令117条 避難施設の規定).
  for (const doc::PermitCheck& c : doc::permitRoomLawChecks(document_)) {
    QStringList ids;
    for (const auto& id : c.targets) ids << QString::fromStdString(id);
    // docs/lanes/fire.md (A7-1): to the materials' fire class (内装材の区分) when one is missing, else the kitchens' method.
    if (c.item == "内装制限（火を使用する室）" && c.state != "対象外" && c.state != "未評価") {
      const bool missing = c.details.find("防火の性能 未入力") != std::string::npos;
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       missing ? translated("内装材の防火の性能を入力") : translated("台所の内装の方法を入力"),
                       Action::StructureInputs, c.attention, missing ? QStringLiteral("1") : QStringLiteral("5")});
      continue;
    }
    rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                     ids.isEmpty() ? QString() : translated("モデルで %1 室を選択").arg(ids.size()),
                     ids.isEmpty() ? Action::None : Action::SelectObjects, c.attention, ids.join(QLatin1Char('\n'))});
  }
  // docs/lanes/baywindow.md: the bay windows' daylight (the window counted, where D is measured): each selects its bay.
  for (const doc::PermitCheck& c : doc::bayWindowDaylightChecks(document_)) {
    QStringList ids;
    for (const auto& id : c.targets) ids << QString::fromStdString(id);
    rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                     translated("出窓を選択"), Action::SelectObjects, c.attention, ids.join(QLatin1Char('\n'))});
  }
  {
    // docs/367 (U2): the interior materials' formaldehyde class (令20条の7), given on the structure inputs' tab.
    auto given = doc::Modeler::interiorMaterialsOf(document_);
    given.erase(std::remove_if(given.begin(), given.end(), [](const auto& m) { return m.cls.empty(); }), given.end());  // lane codereview3: one with its fire class alone has no 区分
    // Lane blankwalk6: the table there has a line for each material written as a room's finish: with none written it is empty, and
    // nothing said where they are written.
    QStringList bare;
    bool written = false;
    for (const auto& room : doc::roomSchedule(document_).rows) {
      if (doc::isVoidRoom(room.name, room.use)) continue;
      if (room.floor.empty() && room.wall.empty() && room.ceiling.empty()) bare << QString::fromStdString(room.id);
      else written = true;
    }
    if (given.empty() && !written && !bare.isEmpty())
      rows_.push_back({translated("内装材のホルムアルデヒドの区分"), translated("未入力"),
                       translated("すること：1. 下のボタンで仕上げの無い室を選び、属性の「仕上げ」で床・壁・天井の材料を書きます。2. 書いた材料ごとに、第一種〜第三種・規制対象外を入れます（使用建築材料表。このボタンが「内装材の区分を入力」に変わります）。"),
                       translated("仕上げの無い室を選ぶ（%1 室）").arg(bare.size()), Action::SelectObjects, true, bare.join(QLatin1Char('\n'))});
    else
    rows_.push_back({translated("内装材のホルムアルデヒドの区分"), given.empty() ? translated("未入力") : translated("入力済み"),
                     given.empty() ? translated("室の仕上げに書いた材料ごとに、第一種〜第三種・規制対象外を入れます（使用建築材料表）。")
                                   : translated("区分を入れた材料 %1。使用建築材料表に出ます。").arg(given.size()),
                     translated("内装材の区分を入力"), Action::StructureInputs, given.empty(), QStringLiteral("1")});
  }
}

// docs/194, 197-201: stages 2 (通り芯), 3 (平面), 5 (階段), 6 (屋根・庇・バルコニー), 7 (耐力壁), 8 (基礎), 9 (省エネ・設備) and 10 (立面・断面) from the model (doc::permit*Checks).
void PermitWorkflowPanel::Reading::readModelChecks(int stage) {
  // Lane permitspeed: permitGridChecks ... permitOutputChecks by stage, kept with the document (stages 11 and 12 and the
  // marks ask for the same rows again).
  const auto checks = doc::permitStageRows(document_, stage);
  // Lane uxwalk1: between the walls and the 壁量 stands the frame, and none of the 12 stages spoke of it. Timber walls (with
  // their layers) and no post yet: the first row of stage 7, with the way to make it.
  const bool frameMissing =
      (stage == 7 || stage == 8) && !sbr::construction::hasTimberFrame(document_) &&
      std::any_of(document_.objects().begin(), document_.objects().end(), [](const doc::Object& o) { return o.attributes.count("wall_layers") != 0; });
  if (stage == 7 && frameMissing)
    rows_.push_back({translated("架構（骨組み）"), translated("未入力"),
                     translated("木造の壁はありますが、土台・柱・梁がまだありません。「壁から架構を作る」は、壁と階の高さを読んで骨組みを"
                                "青いプレビューで出します（「適用」で入り、1 回で取り消せます）。屋根と軒の高さを決めた後に作ると、桁の高さが合います。"
                                "\n断面は目安で、構造の計算ではありません。"),
                     translated("壁から架構を作る"), Action::MenuCommand, true, QStringLiteral("wallFrameAction")});
  for (const auto& c : checks) {
    QStringList ids;
    for (const auto& id : c.targets) ids << QString::fromStdString(id);
    const bool select = !ids.isEmpty();
    // Lane district: 地区計画の壁面の位置・高さ・垣さく open its screen at the values.
    if (stage == 10 && c.item.rfind(doc::kDistrictItemPrefix, 0) == 0) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("地区計画の値を開く"), Action::DistrictPlan, c.attention, QStringLiteral("items")});
      continue;
    }
    if (stage == 10 && c.item == "防火区画・開口部") {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("防火区画を開く"), Action::FireCompartment, c.attention});
      continue;
    }
    // docs/lanes/fire.md (A8-7): the outer walls', eaves' and roof's fire construction: to its tab.
    if (stage == 10 && c.state != "対象外" && c.state != "未評価" &&
        (c.item == "外壁の防火（延焼のおそれのある部分）" || c.item == "軒裏の防火（延焼のおそれのある部分）" ||
         c.item == "屋根の構造（法22条・法62条）")) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("防火の仕様を入力"), Action::StructureInputs, c.attention, QStringLiteral("5")});
      continue;
    }
    if (stage == 10 && c.item == "延焼ライン・外壁開口部") {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("延焼ラインを開く"), Action::FireSpread, c.attention});
      continue;
    }
    if (stage == 10 && c.item == "高さ制限の条件") {
      const bool hasBoundary = document_.settings().siteBoundary.has_value();
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       hasBoundary ? translated("高さ制限の条件を編集") : translated("敷地境界を登録"),
                       hasBoundary ? Action::HeightConditions : Action::Boundary, c.attention});
      rows_.push_back({translated("道路側の斜線試算"), translated("参考"),
                       translated("部材を選び、道路に接する敷地辺での高さと勾配を入力すると、斜線からの余裕・超過が分かります。"),
                       translated("斜線を試算"), Action::RoadHeightPlane});
      rows_.push_back({translated("隣地斜線"), translated("参考"),
                       translated("確認した隣地辺を選び、敷地内の制限面を3Dで見られます。"),
                       hasBoundary ? translated("隣地斜線を表示") : translated("敷地境界を登録"),
                       hasBoundary ? Action::NeighborHeight : Action::Boundary});
      const bool hasNorth = document_.settings().siteNorth.has_value();
      rows_.push_back({translated("北側斜線"), translated("参考"),
                       translated("真北方向の出口ごとに、敷地内の制限面を3Dで見られます。"),
                       !hasBoundary ? translated("敷地境界を登録") : !hasNorth ? translated("真北を登録") : translated("北側斜線を表示"),
                       !hasBoundary ? Action::Boundary : !hasNorth ? Action::North : Action::NorthHeight});
      rows_.push_back({translated("高さ制限の合成"), translated("試算"),
                       translated("道路・隣地・北側斜線と高度地区を重ね、敷地の各位置で最も低い制限面を3Dで表示します。"),
                       hasBoundary ? translated("合成する条件を選ぶ") : translated("敷地境界を登録"),
                       hasBoundary ? Action::CombinedHeight : Action::Boundary});
      continue;
    }
    // docs/389・docs/lanes/region-layers.md: "<region>の<label>" (最高限高度地区 / 高度地区: the region data's names).
    const auto districtRow = doc::heightDistrictRule(doc::siteHeightConditions(document_).district);
    if (stage == 10 && districtRow && c.item == districtRow->regionName + "の" + districtRow->label) {
      const auto& rule = districtRow;
      const bool needsNorth = rule && rule->northRiseMm && !document_.settings().siteNorth;
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       needsNorth ? translated("真北を登録") : translated("高度地区の制限面を表示"),
                       needsNorth ? Action::North : Action::HeightDistrict});
      continue;
    }
    // docs/lanes/height2.md: the zones of 令132条 (the picture and the figures per road) and the 日影規制 (its inputs, or
    // the zone and height district first when they are missing).
    if (stage == 10 && c.item == doc::kRoadZonesCheckItem) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("区域を見る"), Action::RoadZones, c.attention});
      continue;
    }
    // Lane sitedraw: 法54条's row: the zone first, then the limit in the project outline (the city plan's value).
    if (stage == 10 && c.item == "外壁の後退距離（法54条）" &&
        (doc::siteHeightConditions(document_).zone.empty() || c.state == "未入力")) {
      const bool zoneMissing = doc::siteHeightConditions(document_).zone.empty();
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       zoneMissing ? translated("高さ制限の条件を編集") : translated("後退距離の限度を入れる"),
                       zoneMissing ? Action::HeightConditions : Action::Outline, c.attention,
                       zoneMissing ? QString()
                       : c.details.rfind("もう一つの", 0) == 0 ? QStringLiteral("zone2_wall_setback")  // lane blankwalk4
                                                               : QStringLiteral("wall_setback")});
      continue;
    }
    if (stage == 10 && c.item == doc::kShadowCheckItem) {
      const bool zoneMissing = doc::siteHeightConditions(document_).zone.empty() && c.state != "対象外";
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       zoneMissing ? translated("高さ制限の条件を編集") : translated("日影規制の条件を開く"),
                       zoneMissing ? Action::HeightConditions : Action::ShadowConditions, c.attention});
      continue;
    }
    // docs/lanes/smallfix4.md: a foundation plan whose sills changed (the frame made again): made again with its own
    // inputs in one press (a preview, then 適用); one whose sills are gone: its dialog, to pick them again.
    if (stage == 8 && c.targets.size() == 1 && c.state == "要確認" &&
        (c.details.rfind("土台が変わりました。", 0) == 0 || c.details.rfind("土台が増えました。", 0) == 0 || c.details.rfind("基礎の元の土台を読めません。", 0) == 0)) {
      const bool more = c.details.rfind("土台が増えました。", 0) == 0;  // lane sameid1
      const bool same = more || c.details.rfind("土台が変わりました。", 0) == 0;
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                       QString::fromStdString(c.details) +
                           (more ? translated("\n「土台を足して作り直す」で、増えた土台を足した基礎をプレビューします（「適用」で確定）。")
                                 : same ? translated("\n「基礎を同じ入力で作り直す」で、前と同じ寸法・入力の基礎をプレビューします（「適用」で確定）。")
                                 : translated("\n「基礎の画面で作り直す」で、土台（床束）を選び直して作り直します。")),
                       more ? translated("土台を足して作り直す") : same ? translated("基礎を同じ入力で作り直す") : translated("基礎の画面で作り直す"),
                       same ? Action::RegenerateFoundation : Action::FoundationPlan, c.attention,
                       QString::fromStdString(c.targets.front())});
      continue;
    }
    // docs/397 (A7-2): the lowest floor's height and the underfloor ventilation: the structure inputs' 構造の仕様 tab.
    if (stage == 8 && c.item == "最下階の居室の床の高さ・防湿" && c.state != "対象外") {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("床下の換気を入力"), Action::StructureInputs, c.attention, QStringLiteral("3")});
      continue;
    }
    // docs/lanes/region2.md: the basement dwelling's rooms (区市の条例) open 地階の判定 too; the minimum height its input.
    if (stage == 3 && c.item == doc::kBasementDwellingItem) {
      QStringList ids;
      for (const auto& t : c.targets) ids << QString::fromStdString(t);
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       ids.isEmpty() ? translated("地階の判定を開く") : translated("地階の居室を選ぶ"),
                       ids.isEmpty() ? Action::Basement : Action::SelectObjects, c.attention, ids.join(QLatin1Char('\n'))});
      continue;
    }
    if (stage == 10 && c.item == doc::kMinimumHeightItem) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("敷地の条件を入れる"), Action::SiteOrdinance, c.attention, QStringLiteral("height")});
      continue;
    }
    // Lane loads: the lean-to's weight and the steel posts' loads: to the structure inputs' 荷重 / 鋼製束 tabs.
    if (stage == 7 && QString::fromStdString(c.item).endsWith(QStringLiteral(" 下屋の重さ"))) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("荷重を入れる"), Action::StructureInputs, c.attention, QStringLiteral("7")});
      continue;
    }
    if (stage == 8 && c.item == "鋼製束の耐力") {
      // Lane blankwalk5: no product chosen yet: that first (the button led to the floor's load).
      const bool noProduct = c.details.find("製品が未選定") != std::string::npos || c.details.find("製品が選ばれていない") != std::string::npos;
      const bool noValue = noProduct || c.details.find("製品の許容荷重が資料に無い") != std::string::npos;
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       noProduct ? translated("鋼製束の製品を選ぶ") : noValue ? translated("製品の耐力を入れる") : translated("床の荷重を入れる"), Action::StructureInputs, c.attention,
                       noValue ? QStringLiteral("6") : QStringLiteral("7")});
      continue;
    }
    // Lane beamcheck: the beams under the upper columns: to the structure inputs' 梁の材 / 荷重 tabs.
    if (stage == 8 && (c.item == "上の階の柱を受ける梁（参考）" || c.item == "横架材の検討（全部・参考）")) {  // lane beams3: the row of every 横架材 too
      const bool noLoad = c.details.find("令第84条の行が決まっていません") != std::string::npos ||
                          c.details.find("令第84条の表（4 m 以下まで）に行がありません") != std::string::npos;
      // Lane blankwalk5: what the button did was never what was lacking when it was the balcony's weight, and the beams that are over had
      // nothing to press at all: those are shown, and where their size is changed is said.
      if (c.details.find("床と手すりの重さが入っていません") != std::string::npos) {
        rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                         translated("すること：バルコニーの床と手すりの重さを、「建物の重さと地震力」の「足りない値の入力」に入れます（令第84条の表に行が無いので、仕様から出した値を入れます）。\n") + QString::fromStdString(c.details),
                         translated("バルコニーの重さを入れる..."), Action::SeismicInputs, c.attention});
        continue;
      }
      if (c.state == "参考値を外れる" && c.details.find("未評価 0") != std::string::npos && !ids.isEmpty()) {
        rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                         translated("すること：下のボタンで超える梁を選び、属性の「断面を変える...」でせいを大きくします。柱を足して梁を短くするなら、木造 › 木造架構... の窓のいちばん下「足す柱」で足します（柱の道具で描いた柱は架構に入りません）。「梁の材」で強い材にしても直せます。\n") + QString::fromStdString(c.details),
                         (c.details.find("本が未評価") != std::string::npos || c.details.find("か所が未評価") != std::string::npos
                              ? translated("超える・未評価の梁を見る（%1 本）") : translated("超える梁を見る（%1 本）")).arg(ids.size()), Action::ShowObjects, c.attention, ids.join(QLatin1Char('\n'))});
        continue;
      }
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       noLoad ? translated("荷重を入れる") : translated("梁の材を入れる"), Action::StructureInputs, c.attention,
                       noLoad ? QStringLiteral("7\nloadInputsTable") : QStringLiteral("8")});  // lane loadsets1: the loads first, at the part without one
      continue;
    }
    // docs/lanes/permit-gaps.md: the 鋼製束 products: to the structure inputs' 鋼製束 tab.
    if (stage == 8 && c.item == "鋼製束の製品") {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("鋼製束の製品を選ぶ"), Action::StructureInputs, c.attention, QStringLiteral("6")});
      continue;
    }
    // A4-4: the basements' row opens 地階の判定 (the designer's word, the part of the ground, the rooms to mark).
    if (stage == 3 && c.item == doc::kBasementCheckItem) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("地階の判定を開く"), Action::Basement, c.attention});
      continue;
    }
    // docs/395 (A2-1): the room using fire with inputs missing or short: its appliances, hoods and fans selected, their
    // fuel, heat, hood form and airflow in the properties.
    if (stage == 3 && c.item == "火を使用する設備器具" && !c.targets.empty()) {
      QStringList ids;
      for (const auto& t : c.targets) ids << QString::fromStdString(t);
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("こんろ・フードを選ぶ"), Action::SelectObjects, c.attention, ids.join(QLatin1Char('\n'))});
      continue;
    }
    // Lane sitefix1b: what does not fit, a line for each place: shown there, and put right where the program can.
    if (stage == 3 && !c.parts.empty()) {
      for (const auto& part : c.parts) {
        QStringList there;
        for (const auto& id : part.ids) there << QString::fromStdString(id);
        there.removeDuplicates();
        // Lane uxwalk1: no 床下点検口 yet: put one (base522: lost when each place got a line of its own; eight rooms were lit instead).
        if (part.details.find("床下点検口が 1 か所も入力されていない") != std::string::npos) {
          rows_.push_back({QString::fromStdString(part.title), QString::fromStdString(c.state), QString::fromStdString(part.details),
                           translated("床下点検口を置く"), Action::Device, c.attention, QStringLiteral("floor_hatch")});
          continue;
        }
        rows_.push_back({QString::fromStdString(part.title), QString::fromStdString(c.state), QString::fromStdString(part.details),
                         there.isEmpty() ? QString() : translated("その場所を見る（%1 個）").arg(there.size()),
                         there.isEmpty() ? Action::None : Action::ShowSiteFit, c.attention, QString::fromStdString(part.key),
                         part.fixable ? QString::fromStdString(part.key) : QString()});
      }
      continue;
    }
    // Lane uxwalk3: posts and braces in an opening's way. The row selected the member; what is put right is the opening (or the
    // brace), so there is a line for each opening, and its button picks that opening, with the member lit.
    const bool through = c.item == "開口を通る柱・間柱・筋かい";
    if (stage == 3 && c.attention && (through || c.item == "開口の縁がかかる柱")) {
      std::vector<std::pair<const doc::OpeningRow*, std::vector<doc::OpeningMember>>> places;
      int unknown = 0;
      const auto openings = doc::openingSchedule(document_).rows;
      const auto members = doc::membersThroughOpenings(document_).members;
      for (const doc::OpeningMember& m : members) {
        if (m.edge == through) continue;
        const doc::OpeningRow* of = openingOf(document_, openings, m);
        if (!of) {
          ++unknown;
          continue;
        }
        const auto at = std::find_if(places.begin(), places.end(), [&](const auto& p) { return p.first == of; });
        if (at == places.end()) places.push_back({of, {m}});
        else at->second.push_back(m);
      }
      for (const auto& [opening, there] : places) {
        const bool brace = std::any_of(there.begin(), there.end(), [](const auto& m) { return m.kind == "brace"; });
        QString details = QString::fromStdString(c.details);
        if (through && brace)
          details = translated("筋かいがこの開口の中を通っています。架構を作り直しても、決めた筋かいは残ります。開口を動かすか、"
                               "「木造架構を作成・作り直し」の筋かいの表でこの筋かいを消して作り直します。\n") + details;
        std::string target = opening->host + "\n" + opening->openingId;
        for (const auto& m : there) target += "\n" + m.id;
        const QString name = translated("%1 の %2").arg(QString::fromStdString(opening->hostName),
                                                         QString::fromStdString(there.front().opening));
        rows_.push_back({places.size() > 1 ? translated("%1（%2）").arg(QString::fromStdString(c.item), name) : QString::fromStdString(c.item),
                         QString::fromStdString(c.state), details, translated("当たっている開口を選ぶ"), Action::ShowOpening, true,
                         QString::fromStdString(target)});
      }
      if (!places.empty() && unknown == 0) continue;
    }
    // Lane uxwalk3: 柱頭・柱脚の留め方 of the columns the N値 does not ask of is given in 構造の仕様, not in the 壁量's window.
    if (stage == 7 && c.attention && c.item == "柱頭・柱脚の接合（N値計算）" && c.details.find("計算した柱") == 0 &&
        c.details.find("、未評価の柱 0\n") != std::string::npos && c.details.find("留め方（令第47条第1項）：未入力") != std::string::npos) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                       translated("計算は済んでいます。残りは、耐力壁の付かない柱の柱頭・柱脚の留め方です。\n") + QString::fromStdString(c.details),
                       translated("留め方を入力..."), Action::StructureInputs, true, QStringLiteral("3\nspecOtherColumnJoint")});
      continue;
    }
    // Lane blankwalk5: the row sent one to the wall quantity's window, while 構造の仕様 has a field of this very name.
    if (stage == 7 && c.item == "柱の欠き取り（令第43条第4項）") {
      const std::string told = doc::structuralSpecsOf(document_).columnNotch;
      rows_.push_back({QString::fromStdString(c.item), told.empty() ? QString::fromStdString(c.state) : translated("入力済み"),
                       (told.empty() ? translated("すること：欠き取りが下の「1/3」より小さいか（大きい時は補強）を仕口の寸法で確かめ、「構造の仕様」の「柱の欠き取り」に書きます。図面の仕様に出ます。\n")
                                     : translated("「構造の仕様」に書いた事：%1\n").arg(QString::fromStdString(told))) + QString::fromStdString(c.details),
                       translated("柱の欠き取りを書く..."), Action::StructureInputs, c.attention, QStringLiteral("3\nspecColumnNotch")});
      continue;
    }
    // Lane blankwalk5: 鋼製束 with no product: 「製品が未選定」 stands in this row's words, and its button selected every post and sill.
    if (stage == 8 && c.attention && c.item == "土台・柱の支え" && c.details.find("製品が未選定") != std::string::npos) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), translated("すること：鋼製束の製品を選ぶと、高さの範囲が照らせます。\n") + QString::fromStdString(c.details),
                       translated("鋼製束の製品を選ぶ"), Action::StructureInputs, true, QStringLiteral("6")});
      continue;
    }
    // Lane blankwalk6: a post put in at the frame's window stands on nothing until the 土台 under it and its foundation are made.
    if (stage == 8 && c.attention && c.item == "土台・柱の支え" && c.details.find("下の土台・基礎との間があいている") != std::string::npos) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                       translated("すること：架構に足した柱なら、真下に土台と基礎が要ります。下のボタンで架構の窓を開き、「内部の土台」で柱を通る線を足し、「基礎…も同じ入力で作り直す」に印を付けて「プレビュー」→「適用」します。\n") + QString::fromStdString(c.details),
                       translated("内部の土台を足す（架構の窓）..."), Action::InteriorSill, true});
      continue;
    }
    if (stage == 6 && c.item.rfind("壁と屋根のすき間（", 0) == 0 && !ids.isEmpty()) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("壁を屋根まで伸ばす"), Action::CloseRoofGaps, true, ids.front()});
      continue;
    }
    // Lane blankwalk1 (S23): 柱の小径 had nothing to press: its Wd is in the wall quantity's window, a thicker post in the frame's.
    if (stage == 7 && c.attention && c.item == "柱の小径（令第43条第1項）") {
      const bool thin = c.state == "規定外";
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       thin ? translated("柱を太くする（架構の窓）...") : translated("木造の壁量を開く..."), thin ? Action::ColumnSize : Action::MenuCommand, true,
                       thin ? QString() : QStringLiteral("wallQuantityAction")});
      continue;
    }
    if (stage == 9 && c.attention && c.item == "換気設備の品番") {  // lane blankwalk1 (S29)
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("設備の機器を入力"), Action::Equipment, true});
      continue;
    }
    // Lane uxwalk3: 仕様基準の照合 had nothing to press. What a floor or a foundation stem lacks is 「外気に接するか」, in its
    // insulation's window: those with the very same insulation at once (the window gives one to all it is opened for).
    if (stage == 9 && c.attention && c.item == "仕様基準の照合（チェックリスト）") {
      // Why each is 要確認 stands only in the 断熱仕様表's last column: said here, with where it is put right.
      QString why;
      for (const auto& line : doc::insulationSpecificationTable(document_).rows)
        if (line.size() >= 7 && line[6].rfind("満たす", 0) != 0 && line[6] != "対象外" && line[6] != "基準なし")
          why += translated("\n理由　%1 %2：%3").arg(QString::fromStdString(line[0]), QString::fromStdString(line[1]), QString::fromStdString(line[6])) +
                 (line[6] == "不足" ? translated("（今 %1、必要 %2）").arg(QString::fromStdString(line[3]), QString::fromStdString(line[5])) : QString());
      bool stemInsulated = false;
      for (const doc::Object& o : document_.objects())
        if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "foundation_stem")
          stemInsulated = stemInsulated || o.attributes.count("insulation");
      if (!stemInsulated && !doc::earthFloorsIn(document_).empty())
        why += translated("\n理由　土間の周りの基礎の立上りに断熱が入っていません：その立上りを選び、属性の「断熱を入れる...」で入れます");
      std::string same;
      QStringList first;
      int floors = 0, stems = 0;
      for (const doc::Object& o : document_.objects()) {
        const auto kind = o.attributes.find("kind"), insulation = o.attributes.find("insulation");
        if (kind == o.attributes.end() || (kind->second != "slab" && kind->second != "foundation_stem")) continue;
        if (insulation == o.attributes.end() || insulation->second.find("\"material\"") == std::string::npos) continue;
        if (o.locked || o.attributes.count("insulation_exposure")) continue;
        ++(kind->second == "slab" ? floors : stems);
        const std::string key = kind->second + insulation->second;
        if (first.isEmpty()) same = key;
        if (key == same) first << QString::fromStdString(o.id);
      }
      if (!first.isEmpty()) {
        rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                         QString::fromStdString(c.details) + why +
                             translated("\n「外気に接するか」が未入力：床 %1・基礎の立上り %2。断熱の窓の「外気に接するか」で選びます。").arg(floors).arg(stems),
                         translated("外気に接するかを入れる..."), Action::MenuCommand, true,
                         QStringLiteral("insulationAction\n") + first.join(QLatin1Char('\n'))});
        continue;
      }
      // Lane blankwalk5: the insulation done with, the openings' sun or the machines left: no button.
      if (why.isEmpty()) {
        const bool machine = c.details.find("未入力（機器表）") != std::string::npos;
        const bool opening = c.details.find("・窓：") != std::string::npos || c.details.find("・ドア：") != std::string::npos;
        if (machine || opening) {
          rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                           (opening && !machine ? translated("すること：窓は、熱貫流率 U のほかに日射の遮り方（窓の η・ガラスの η・付属部材・ひさしのどれか）が要ります。下のボタンでまだの窓を開きます。\n") : QString()) +
                               QString::fromStdString(c.details),
                           machine ? translated("設備の機器を入力") : translated("窓の日射を入れる..."), machine ? Action::Equipment : Action::OpeningPerformance, true,
                           machine ? QString() : QStringLiteral("sun")});
          continue;
        }
      }
      if (!why.isEmpty()) {
        // Lane blankwalk1 (S26): the parts that fall short, in their insulation's window (one build-up at a time: it gives one to all).
        const auto shortOnes = doc::insulationShort(document_);
        QStringList on;
        for (const auto& id : shortOnes) on << QString::fromStdString(id);
        rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details) + why,
                         on.isEmpty() ? QString() : translated("断熱を直す（%1 個）...").arg(on.size()), on.isEmpty() ? Action::None : Action::MenuCommand, true,
                         on.isEmpty() ? QString() : QStringLiteral("insulationAction\n") + on.join(QLatin1Char('\n'))});
        continue;
      }
    }
    // Lane uxwalk3: one part whose insulation does not go in: its window at once (several may differ: selected, as before).
    if (stage == 9 && c.attention && c.item == "充填断熱の厚さと層" && !ids.isEmpty() && [&] {  // lane blankwalk5: several with the very same one too
          std::set<std::string> kinds;
          for (const auto& id : c.targets)
            if (const doc::Object* o = document_.find(id)) {
              const auto kind = o->attributes.find("kind"), insulation = o->attributes.find("insulation");
              kinds.insert((kind == o->attributes.end() ? std::string() : kind->second) + "|" + (insulation == o->attributes.end() ? std::string() : insulation->second));
            }
          return kinds.size() == 1;
        }()) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("この断熱を直す..."), Action::MenuCommand, true, QStringLiteral("insulationAction\n") + ids.join(QLatin1Char('\n'))});
      continue;
    }
    // Lane houses5: a post in the middle of a room, a device off the house: selected and brought into view.
    if (stage == 3 && (c.item == doc::kRoomColumnsItem || c.item == doc::kStrayDevicesItem)) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("その場所を見る（%1 個）").arg(ids.size()), Action::ShowObjects, c.attention, ids.join(QLatin1Char('\n'))});
      continue;
    }
    // docs/lanes/energy1.md (A3-2 段1): the envelope's input table and the floor areas open their tables.
    // docs/lanes/energy2b.md (段2): the reference calculation opens its table (19), the parts by heat loss.
    if (stage == 9 && (c.item == "外皮の入力表" || c.item == "床面積の区分（一次エネ）" || c.item == "外皮の参考計算（UA・ηAC）")) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("表を開く"), Action::EnvelopeTable, c.attention,
                       c.item == "外皮の入力表" ? QStringLiteral("17") : c.item == "床面積の区分（一次エネ）" ? QStringLiteral("18")
                                                                                              : QStringLiteral("19")});
      continue;
    }
    // A2-6 (docs/lanes/vent3.md): the calculation's row opens its screen for the first unit to look at (or the first one).
    if (stage == 3 && c.item == "給気・排気能力の計算書") {
      std::string room = c.targets.empty() ? std::string() : c.targets.front();
      if (room.empty())
        for (const auto& u : doc::ventilationCapacityCalcs(document_))
          if (room.empty() && !u.rooms.empty()) room = u.rooms.front();
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("計算書を開く"), room.empty() ? Action::None : Action::VentilationCalc, c.attention,
                       QString::fromStdString(room)});
      continue;
    }
    // docs/367 (U2): the devices' rows put the device tool in hand, with their kind.
    if (stage == 3 && (c.item == "住宅用防災機器" || c.item == "給気口・排気機の位置" || c.item == "火を使用する設備器具")) {
      QString kind = c.item == "住宅用防災機器"       ? QStringLiteral("smoke_detector")
                     : c.item == "給気口・排気機の位置" ? QStringLiteral("supply_vent")
                                                          : QStringLiteral("cooking_appliance");
      // docs/lanes/rules-fire.md: the alarms' row also selects the rooms and stairs still short of one.
      // docs/lanes/smallfix.md (A2-4): with none short, the detectors whose place is to be looked at (their mount not
      // given, too near a wall or a beam, ...) are selected, their properties (付け方・高さ) shown.
      std::vector<doc::ObjectId> misplaced;
      if (c.item == "住宅用防災機器") misplaced = doc::homeFireAlarms(document_).misplaced;
      QStringList places, detectors;
      for (const auto& t : c.targets)
        (std::find(misplaced.begin(), misplaced.end(), t) != misplaced.end() ? detectors : places) << QString::fromStdString(t);
      if (c.item == "住宅用防災機器" && places.isEmpty() && !detectors.isEmpty()) {
        detectors.removeDuplicates();
        rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                         translated("位置を見る感知器を選ぶ（%1 個）").arg(detectors.size()), Action::SelectObjects, c.attention,
                         detectors.join(QLatin1Char('\n'))});
        continue;
      }
      const bool short_ = c.item == "住宅用防災機器" && !places.isEmpty();
      if (short_)
        for (const auto& t : places) kind += QLatin1Char('\n') + t;
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       short_ ? translated("足りない所を選んで機器を置く") : translated("機器を置く"), Action::Device, c.attention,
                       kind});
      continue;
    }
    // Lane blankwalk5: what the row asks (the designer's 資格・登録) is in the 計画概要; it had no button.
    if (stage == 12 && QString::fromStdString(c.item).startsWith(QStringLiteral("設計・工事監理ができる建築士"))) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("設計者・工事監理者を入れる"), Action::Outline, c.attention, QStringLiteral("form_designer_name")});
      continue;
    }
    // docs/371 (U2): stage 11's line per stage and stage 12's held output and marks show the stage
    // with the rows left (the first one).
    if (c.attention && (stage == 11 || stage == 12)) {
      int to = 0;
      const QString item = QString::fromStdString(c.item);
      if (stage == 11) {
        const auto m = QRegularExpression(QStringLiteral("^(\\d+) ")).match(item);
        if (m.hasMatch()) to = m.captured(1).toInt();
      } else if (c.item == "人の確認") {
        for (int s = 1; s <= 11 && to == 0; ++s)
          if (doc::permitConfirmation(document_, s).state != "確認済み") to = s;
      } else {
        const auto m = QRegularExpression(QStringLiteral("・(\\d+) ")).match(QString::fromStdString(c.details));
        if (m.hasMatch()) to = m.captured(1).toInt();
      }
      if (to >= 1 && to <= 12 && to != stage) {
        rows_.push_back({item, QString::fromStdString(c.state), QString::fromStdString(c.details),
                         translated("工程 %1 を開く").arg(to), Action::GoToStage, c.attention, QString::number(to)});
        continue;
      }
    }
    if (stage == 9 && c.item == "適用ルート・地域") {  // docs/215: opens its dialog
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("適用ルート・地域を入力"), Action::EnergyRoute, c.attention});
      continue;
    }
    if (stage == 9 && (c.item == "国の Web プログラム（一次エネ）" ||  // docs/lanes/energy5.md
                       c.item == "一次エネの設備と機器表")) {  // docs/lanes/energy6.md
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("一次エネの設備と計算…"), Action::EnergyHouse, c.attention});
      continue;
    }
    if (stage == 9 && c.item == "国の Web プログラム（外皮）") {  // docs/lanes/energy4.md
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("Web プログラムで計算する…"), Action::EnergyWeb, c.attention});
      continue;
    }
    if (stage == 9 && c.item == "省エネ適判の図書（規則第3条）") {  // docs/lanes/energy3.md
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("照合を開く"), Action::EnergyDocuments, c.attention});
      continue;
    }
    if (stage == 9 && c.item == "設備") {  // docs/226: opens the equipment dialog
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("設備の機器を入力"), Action::Equipment, c.attention});
      continue;
    }
    // docs/lanes/uxreview1.md: the empty rows of stages 2 and 3 said what to make, with nothing to press.
    if (!select && c.state == "未入力" && ((stage == 2 && (c.item == "階（レベル）" || c.item == "通り芯" || c.item == "壁と階")) || (stage == 3 && (c.item == "平面" || QString::fromStdString(c.item).endsWith(QStringLiteral(" の平面")))))) {
      const bool grid = c.item == "通り芯";
      // Lane uxwalk1: with the storeys decided, stage 3 went on offering to decide them; the way on is the table of rooms.
      if (!document_.settings().levels.empty() && (stage == 3 || c.item == "壁と階")) {
        rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                         translated("間取りの表から作る..."), Action::LayoutStorey, c.attention});
        continue;
      }
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       grid ? translated("通り芯を作る...") : translated("階（レベル）を決める..."), grid ? Action::Grid : Action::Levels,
                       c.attention});
      continue;
    }
    // Lane uxwalk1: the walls are in and only 「壁入力完了」 is not ticked: the row said so, but not where the tick is.
    // Whether the storey has any is read from the input itself (the check names no wall while it is not evaluated).
    const bool quantityRow = stage == 7 && c.attention && QString::fromStdString(c.item).endsWith(QStringLiteral("方向の壁量"));
    bool wallsIn = false;
    if (quantityRow) {
      const auto saved = nlohmann::json::parse(document_.settings().wallCalculation, nullptr, false);
      const int storey = doc::floorLevelStorey(c.item.substr(0, c.item.find(' ')));
      if (saved.is_object() && saved.contains("walls") && saved.contains("floors") && saved.at("floors").is_array() && storey >= 1 &&
          static_cast<std::size_t>(storey) <= saved.at("floors").size()) {
        const auto floor = saved.at("floors").at(static_cast<std::size_t>(storey - 1)).value("id", nlohmann::json());
        for (const auto& wall : saved.at("walls")) wallsIn = wallsIn || (wall.is_object() && wall.value("floor", nlohmann::json()) == floor);
      }
    }
    if ((select || wallsIn) && stage == 7 && c.attention && c.details.find("入力完了が未確認") != std::string::npos) {
      // Lane blankwalk5: with the loads not told the tick alone gives no result: what is wanted first is said first.
      const bool noLoads = std::any_of(checks.begin(), checks.end(), [](const auto& r) {
        return r.attention && r.details.find("構造・材料の入力 › 荷重 で、表の行か") != std::string::npos;
      }) || c.details.find("モデルの荷重に足りない物") != std::string::npos;  // lane blankwalk6: a house with no lower roof says it so
      if (noLoads) {
        rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                         translated("すること：1. 下のボタンで、屋根・壁・天井などの荷重を入れます（要る壁の長さは、建物の重さから出ます）。2. この階の耐力壁を入れ終えたら、「木造の壁量」の窓の「壁入力完了」に印を付けて保存します。\n") + QString::fromStdString(c.details),
                         translated("荷重を入れる"), Action::StructureInputs, c.attention, QStringLiteral("7")});
        continue;
      }
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                       translated("この階の耐力壁を入れ終えたら、「木造の壁量」の窓の「壁入力完了」に印を付けて保存します。それで比べた結果が出ます。\n") + QString::fromStdString(c.details),
                       translated("木造の壁量を開く..."), Action::MenuCommand, c.attention, QStringLiteral("wallQuantityAction")});
      continue;
    }
    // Lane blankwalk5: the walls in and the tick on, a storey that is short (or off its balance) had no button at all.
    if (stage == 7 && c.attention && (wallsIn || QString::fromStdString(c.item).endsWith(QStringLiteral("の四分割"))) && c.state != "未入力" && c.state != "未評価") {
      const bool balance = !quantityRow;
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                       (balance ? translated("すること：つり合いの悪い側に耐力壁を足すか、強い側から弱い側へ移します。下のボタンで、どこへ何を入れるとどうなるかの案を見て選べます。\n")
                                : translated("すること：この方向の耐力壁を足すか、倍率の大きい物に替えます。下のボタンで、どこへ何を入れるとどうなるかの案を見て選べます。\n")) +
                           QString::fromStdString(c.details),
                       translated("直し案を見る..."), Action::MenuCommand, true, QStringLiteral("structureFixesAction")});
      continue;
    }
    if (stage == 7 && c.item == "描いた壁と合わない耐力壁") {  // lane wallmove1
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("耐力壁を今の壁に合わせる..."), Action::MenuCommand, c.attention, QStringLiteral("fitBearingWallsAction")});
      continue;
    }
    // Lane uxwalk1: a storey's 壁量 with no bearing wall yet: the walls they go into are selected (the storey's outer walls,
    // on its floor), and the properties beside show 「選んだ壁へまとめて入れる...」.
    if (!select && quantityRow && !wallsIn) {
      const int storey = doc::floorLevelStorey(c.item.substr(0, c.item.find(' ')));
      QStringList outer;
      for (const doc::FloorLevel& level : document_.settings().levels) {
        if (storey == 0 || doc::floorLevelStorey(level.name) != storey) continue;
        for (const auto& o : document_.objects()) {
          const auto type = o.attributes.find("wall_type");
          if (type == o.attributes.end() || type->second.rfind("exterior", 0) != 0) continue;
          const Bnd_Box box = document_.worldBounds(o);
          if (box.IsVoid()) continue;
          double x0, y0, z0, x1, y1, z1;
          box.Get(x0, y0, z0, x1, y1, z1);
          if (z0 < level.elevation + 100 && z1 > level.elevation + 1000 && z0 > level.elevation - 1000) outer << QString::fromStdString(o.id);
        }
        break;
      }
      if (!outer.isEmpty()) {
        rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                         // Lane blankwalk1 (S19): their window at once (the walls were chosen, and the button looked for in the attributes).
                         translated("耐力壁がまだありません。下のボタンで、この階の外壁の区間に印を付けて入れます（内壁に入れる時は、その壁を選んで属性の「耐力壁を入れる」）。\n") + QString::fromStdString(c.details),
                         translated("耐力壁を入れる（外壁 %1 枚）...").arg(outer.size()), Action::MenuCommand, c.attention,
                         QStringLiteral("bearingWallAction\n") + outer.join(QLatin1Char('\n'))});
        continue;
      }
    }
    // Lane blankwalk4: a storey with its walls and no floor; rooms with nothing over them (the plan to draw in is that storey's).
    if (stage == 3 && c.attention && QString::fromStdString(c.item).endsWith(QStringLiteral(" の床"))) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("外壁の内側に床を作る"), Action::FloorFromWalls, c.attention, QString::fromStdString(c.item).chopped(3)});
      continue;
    }
    if (stage == 6 && c.item.rfind("屋根の無い所（", 0) == 0) {
      const QString item = QString::fromStdString(c.item);
      rows_.push_back({item, QString::fromStdString(c.state), QString::fromStdString(c.details), translated("その上に屋根を描く"), Action::DrawInPlan,
                       c.attention, QStringLiteral("roof\n") + item.mid(7).chopped(1)});
      continue;
    }
    // Lane blankwalk2 (S9, S10): the storey's row told what is left to do in words alone: the tool of the first of them, in its plan.
    if (!select && stage == 3 && c.attention && QString::fromStdString(c.item).endsWith(QStringLiteral(" の平面"))) {
      const QString level = QString::fromStdString(c.item).chopped(4);
      struct Way { const char* words; const char* button; const char* tool; };
      static const Way ways[] = {{"壁は立っているが閉じていない", "壁を描いて閉じる", "wall"},
                                 {"室を置いていない範囲", "室を置く", "room"},
                                 {"床（スラブ）の無い室", "床を描く", "slab"}};
      const auto way = std::find_if(std::begin(ways), std::end(ways), [&](const Way& w) { return c.details.find(w.words) != std::string::npos; });
      if (way != std::end(ways)) {
        rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                         translated(way->button), Action::DrawInPlan, c.attention, QString::fromUtf8(way->tool) + QLatin1Char('\n') + level});
        continue;
      }
    }
    // Lane uxwalk1: a room whose air has no way to the exhaust: its door's アンダーカット (the row had no button).
    if (!select && stage == 3 && c.item == "換気経路" && c.attention && c.details.find("アンダーカット等でつながっていません") != std::string::npos) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("戸のアンダーカットを置く"), Action::Device, c.attention, QStringLiteral("undercut")});
      continue;
    }
    // Lane uxwalk1: it selected eight walls, and the field it names is not there for several: the first one's window, which
    // gives the others the same.
    if (select && stage == 9 && c.item == "建具の性能" && c.attention) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("性能を入れる（まだの建具から）..."), Action::OpeningPerformance, c.attention});
      continue;
    }
    // Lane uxwalk1: 「…付ける」で付けられます, and its button only selected them.
    if (select && stage == 2 && c.attention && c.details.find("通り芯に付ける") != std::string::npos) {
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("この %1 個を通り芯に付ける").arg(ids.size()), Action::MenuCommand, c.attention,
                       QStringLiteral("pinToGridAction\n") + ids.join(QLatin1Char('\n'))});
      continue;
    }
    // Lane uxwalk1: walls, floors and roofs with no insulation: selected and their window opened (it was three menus down).
    if (select && stage == 9 && c.attention &&
        (c.item == "床・屋根の断熱" || c.details.find("断熱の入っていない壁") != std::string::npos)) {
      // Lane blankwalk5: the floors and the roofs want different insulation, and the window gives one to all: a kind at a time.
      if (c.item == "床・屋根の断熱") {
        QStringList floors, others;
        for (const auto& id : c.targets)
          if (const doc::Object* o = document_.find(id)) {
            const auto kind = o->attributes.find("kind");
            (kind != o->attributes.end() && kind->second == "slab" ? floors : others) << QString::fromStdString(id);
          }
        const QStringList& on = floors.isEmpty() ? others : floors;
        if (!floors.isEmpty() && !others.isEmpty()) {
          rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state),
                           translated("まだ：床 %1・屋根や天井 %2。床から先に、種類ごとに入れます。\n").arg(floors.size()).arg(others.size()) + QString::fromStdString(c.details),
                           translated("床 %1 個に断熱を入れる...").arg(on.size()), Action::MenuCommand, c.attention, QStringLiteral("insulationAction\n") + on.join(QLatin1Char('\n'))});
          continue;
        }
      }
      rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                       translated("%1 個に断熱を入れる...").arg(ids.size()), Action::MenuCommand, c.attention,
                       QStringLiteral("insulationAction\n") + ids.join(QLatin1Char('\n'))});
      continue;
    }
    // Lane uxwalk1: so did the empty rows of stages 4 to 8 and 10: each opens what its words name.
    if (!select) {
      struct Way { int stage; const char* item; const char* button; Action action; const char* target; };
      static const Way ways[] = {
          {12, "検討用の出力", "図面一式を開く...", Action::MenuCommand, "sheetLayoutAction"},
          {4, "敷地内の通路（令第128条）", "敷地内の通路を入れる...", Action::MenuCommand, "sitePassageAction"},
          {5, "階段", "階段を描く", Action::DrawInPlan, "stair"},
          {6, "屋根", "屋根を描く", Action::DrawInPlan, "roof"},
          {7, "壁量の入力", "木造の壁量を開く...", Action::MenuCommand, "wallQuantityAction"},
          {7, "柱頭・柱脚の接合（N値計算）", "木造の壁量を開く...", Action::MenuCommand, "wallQuantityAction"},
          {8, "基礎", "べた基礎を作る...", Action::MenuCommand, "foundationMatAction"},
          {8, " 配筋（告示1347号 第一）", "配筋・人通口を開く...", Action::MenuCommand, "foundationRebarAction"},  // of each plan
          {8, " 配筋（令73・74・79条、参考）", "配筋・人通口を開く...", Action::MenuCommand, "foundationRebarAction"},
          {10, "高さ制限との照合", "高さ制限の合成を開く...", Action::CombinedHeight, ""},
      };
      const auto way = std::find_if(std::begin(ways), std::end(ways), [&](const Way& w) { return w.stage == stage && (c.item == w.item || (w.item[0] == ' ' && QString::fromStdString(c.item).endsWith(QString::fromUtf8(w.item)))); });
      if (way != std::end(ways) && (c.attention || c.state == "未入力" || stage == 12)) {
        const bool frameFirst = stage == 8 && frameMissing;  // the foundation stands under the frame's sills
        rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                         frameFirst ? translated("先に壁から架構を作る") : translated(way->button), way->action, c.attention,
                         frameFirst ? QStringLiteral("wallFrameAction") : QString::fromUtf8(way->target)});
        continue;
      }
    }
    rows_.push_back({QString::fromStdString(c.item), QString::fromStdString(c.state), QString::fromStdString(c.details),
                     select ? translated("モデルで %1 個を選択").arg(ids.size()) : QString(),
                     select ? Action::SelectObjects : Action::None, c.attention, ids.join(QLatin1Char('\n'))});
  }
  for (const auto& c : checks)  // lane comparefix1
    if (!c.summary.empty())
      for (Check& row : rows_)
        if (row.item == QString::fromStdString(c.item)) row.summary = QString::fromStdString(c.summary);
  // docs/367 (U2): the structure's inputs on the screen: materials and specifications at stage 7, the ground at 8.
  if (stage == 7) {
    const auto materials = doc::Modeler::structuralMaterialsOf(document_);
    const auto specs = doc::structuralSpecsOf(document_);
    rows_.push_back({translated("使用構造材料"), materials.empty() ? translated("未入力") : translated("入力済み"),
                     translated("部材ごとの樹種・等級・規格（使用構造材料一覧表）。"), translated("使用構造材料を入力"),
                     Action::StructureInputs, materials.empty(), QStringLiteral("0")});
    rows_.push_back({translated("構造の仕様（屋根ふき材・軸組・継手仕口・防腐防蟻）"),
                     specs.empty() ? translated("未入力") : translated("入力済み"),
                     translated("構造詳細図（仕様）に書く事（令39・46・47・49条）。"), translated("構造の仕様を入力"),
                     Action::StructureInputs, specs.empty(), QStringLiteral("3")});
  }
  if (stage == 8) {
    const auto ground = doc::foundationGroundOf(document_);
    rows_.push_back({translated("地盤調査の結果"), ground.empty() ? translated("未入力") : translated("入力済み"),
                     translated("調査の方法・長期許容応力度・地盤改良など（基礎・地盤説明書）。"), translated("地盤の資料を入力"),
                     Action::StructureInputs, ground.empty(), QStringLiteral("2")});
  }
  if (stage == 10 && std::none_of(checks.begin(), checks.end(), [](const auto& c) { return c.item == "延焼ライン・外壁開口部"; }))
    rows_.push_back({translated("延焼ライン・外壁開口部"), translated("確認"),
                     translated("配置図と階別のラインを確認し、建具符号から防火設備を照合する窓・扉を探します。"),
                     translated("延焼ラインを開く"), Action::FireSpread});
  if (stage == 10 && std::none_of(checks.begin(), checks.end(), [](const auto& c) { return c.item == "防火区画・開口部"; }))
    rows_.push_back({translated("防火区画・開口部"), translated("未登録"),
                     translated("区画の壁・床を登録し、開口や防火設備を確認します。"), translated("防火区画を開く"),
                     Action::FireCompartment});
  // Lane blankwalk4: the stage's name has 「バルコニー」, and none of its rows did until one was there.
  if (stage == 6 && std::none_of(checks.begin(), checks.end(), [](const auto& c) { return c.item.find("バルコニー") != std::string::npos; }))
    rows_.push_back({translated("バルコニー（ある家だけ）"), translated("なし"),
                     translated("バルコニーのある家では、下のボタンを押して、付ける外壁か掃き出し窓をクリックします。無い家では、このままで済みです。"),
                     translated("バルコニーを付ける"), Action::Balcony});
  if (stage == 3)
    rows_.push_back({translated("面積の根拠"), translated("確認材料あり"),
                     translated("床面積・建築面積の算入範囲と寸法・算式を求積図で確認します。"),
                     translated("求積図を開く"), Action::AreaEvidence});
}

// Lane uxwalk1: one long state (「地域データ無し（未確認）」) took the width from every item's name (「敷地…」「道路…」). A state
// has at most 45 % of the list; cut, its tooltip has the whole, as the name's.
void PermitWorkflowPanel::fitColumns() {
  int height = checks_->header()->sizeHint().height() + 2 * checks_->frameWidth();
  for (int i = 0; i < checks_->topLevelItemCount(); ++i) height += checks_->visualItemRect(checks_->topLevelItem(i)).height();
  checks_->setMaximumHeight(std::max(120, height + 2));
  int state = 60;
  for (int i = 0; i < checks_->topLevelItemCount(); ++i) {
    const auto* item = checks_->topLevelItem(i);
    state = std::max(state, QFontMetrics(item->font(1)).horizontalAdvance(item->text(1)) + checks_->iconSize().width() + 16);
  }
  checks_->header()->resizeSection(1, std::min(state, checks_->viewport()->width() * 45 / 100));
}

// The stages in two columns, down to 260 wide; one below that. As high as its rows: nothing to scroll in it.
void PermitWorkflowPanel::fitPhases() {
  const int inner = width() - layout()->contentsMargins().left() - layout()->contentsMargins().right() - 2 * phases_->frameWidth();
  const int columns = inner >= 260 ? 2 : 1, rowHeight = phases_->fontMetrics().height() + 8;
  phases_->setGridSize(QSize(std::max(60, (inner - 4) / columns), rowHeight));
  phases_->setFixedHeight((phases_->count() + columns - 1) / columns * rowHeight + 2 * phases_->frameWidth());
}

void PermitWorkflowPanel::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  fitPhases();
  fitColumns();
}

void PermitWorkflowPanel::refresh() {
  const int phase = phases_->currentRow();
  if (phase < 0) return;
  // Lane permitspeed (docs/lanes/permitspeed.md): the stage's rows are read from the document alone: kept with it while it
  // is the same (Document::kept), so going back to a stage, a mark shown again or a refresh with nothing changed does not
  // work them out again (seconds on a whole house).
  std::shared_ptr<const Made> made;
  try {
    made = keepRows(phase, [this, phase] {
      if (readHook_) readHook_(phase);
      return read(document_, phase);
    });
    marks();
  } catch (...) {
    showReadFailure(phase, whyNotRead(phase));
    return;
  }
  readAgain_->hide();
  failedAt_.erase(phase);
  int selected = phase == previousPhase_ ? checks_->indexOfTopLevelItem(checks_->currentItem()) : -1;
  const QString selectedRoom = selected >= 0 ? rows_[static_cast<std::size_t>(selected)].target : QString();
  // Lane persona1b (F-05): the row selected was the one still open; once it is done the selection goes on to the next
  // open one (the words 「次に確認する項目」 and the buttons below agree), as a person reading 「次」 expects.
  const QString selectedItem = selected >= 0 ? rows_[static_cast<std::size_t>(selected)].item : QString();
  const bool selectedOpen = selected >= 0 && rows_[static_cast<std::size_t>(selected)].attention;
  previousPhase_ = phase;
  rows_ = made->rows;
  // Lane uilayout1 (案 3): what is asked for first, then what is not evaluated, done, not asked; in each as it was.
  std::stable_sort(rows_.begin(), rows_.end(), [](const Check& a, const Check& b) {
    // Lane uiwin5: of the rows still open, those truly 未評価 before those that only tell something (塀の「既存」「撤去」…).
    const auto rank = [](const Check& row) {
      const Group group = groupOf(row);
      return static_cast<int>(group) * 2 + (group == Group::Open && meaningOfState(row.state) != Meaning::Unrated ? 1 : 0);
    };
    return rank(a) < rank(b);
  });
  setTally(phase, tallyOf(rows_));
  canPreview_ = made->canPreview;
  stale_ = false;
  confirm_->setEnabled(true);
  noted_->setEnabled(true);
  openedMeanwhile_ = false;
  readSequence_ = document_.sequence();
  checks_->setEnabled(true);
  edit_->setEnabled(true);
  fix_->setEnabled(true);
  if (!selectedRoom.isEmpty()) {
    // (lane uilayout1: the very row first; several rows may be of one room)
    auto found = std::find_if(rows_.begin(), rows_.end(), [&](const Check& row) { return row.target == selectedRoom && row.item == selectedItem; });
    if (found == rows_.end()) found = std::find_if(rows_.begin(), rows_.end(), [&](const Check& row) { return row.target == selectedRoom; });
    selected = found != rows_.end() ? static_cast<int>(std::distance(rows_.begin(), found)) : -1;
  } else if (selected >= 0) {  // lane uilayout1: a row done moves down: the same row by its name
    const auto found = std::find_if(rows_.begin(), rows_.end(), [&](const Check& row) { return row.item == selectedItem; });
    if (found != rows_.end()) selected = static_cast<int>(std::distance(rows_.begin(), found));
    else if (selected >= static_cast<int>(rows_.size())) selected = -1;
  }

  const QSignalBlocker block(checks_);
  checks_->clear();
  for (const auto& row : rows_) {
    auto* item = new QTreeWidgetItem(checks_, {row.item, row.state});
    item->setToolTip(0, row.item);  // docs/lanes/uxreview1.md: 「道路…」「敷地…」 were told apart only by opening them
    item->setToolTip(1, row.state);
    if (const auto meaning = meaningOfState(row.state)) showMeaning(item, 1, *meaning);
    else if (row.attention) showMeaning(item, 1, Meaning::Attention);
    if (row.attention) {
      QFont weight = checks_->font();
      weight.setBold(true);
      item->setFont(1, weight);
    }
  }
  {
    const Tally tally = tallyOf(rows_);
    const int done = tally.n[2], aside = tally.n[3];
    // With nothing else in the stage, the rows done are what there is to see.
    const QSignalBlocker blockDone(done_), blockAside(aside_);
    const bool alone = tally.n[0] + tally.n[1] == 0;
    done_->setChecked(doneWanted_ || (alone && done > 0));
    // Lane blankwalk4: a row 「ある家だけ」 is an offer: seen without opening the fold.
    aside_->setChecked(asideWanted_ || (alone && done == 0) ||
                       std::any_of(rows_.begin(), rows_.end(), [](const Check& row) { return row.action == Action::Balcony; }));
    done_->setText(translated("済んだ項目　✓ %1").arg(done));
    aside_->setText(translated("対象外・参考　%1").arg(aside));
    done_->setVisible(done > 0);
    aside_->setVisible(aside > 0);
    showGroup(Group::Done, done_->isChecked());
    showGroup(Group::Aside, aside_->isChecked());
  }
  fitColumns();
  const auto next = std::find_if(rows_.begin(), rows_.end(), [](const Check& row) { return row.attention; });
  int defaultRow = 0;
  nextRow_ = next != rows_.end() ? static_cast<int>(std::distance(rows_.begin(), next)) : -1;
  if (next != rows_.end()) {
    defaultRow = static_cast<int>(std::distance(rows_.begin(), next));
    next_->setText(translated("次に確認する項目  %1").arg(next->item));
  } else {
    next_->setText(phase == 0 ? translated("申請条件を確認") : phases_->currentItem()->text());
  }
  if (selected >= 0 && selectedOpen && next != rows_.end() && !rows_[static_cast<std::size_t>(selected)].attention &&
      rows_[static_cast<std::size_t>(selected)].item == selectedItem)
    selected = defaultRow;  // lane persona1b (F-05)
  checks_->setCurrentItem(checks_->topLevelItem(selected >= 0 ? selected : defaultRow));
  if (auto* current = checks_->currentItem(); current && current->isHidden())  // the row being read was done just now
    (groupOf(rows_[static_cast<std::size_t>(checks_->indexOfTopLevelItem(current))]) == Group::Done ? done_ : aside_)->setChecked(true);
  preview_->setVisible(phase == 0);
  preview_->setEnabled(canPreview_);
  showConfirmations(phase);
  showSelectedCheck();
  // What reading it again costs (lane perfviewport): kept with the rows, so a panel opened afresh on rows read before
  // (another panel, the AI) knows it too.
  readCost_[phase] = made->readMs;
  if (countSequence_ != document_.sequence() || countsOld_) countTimer_->start(count_.valid() ? 60 : countAfterMs_);
}

// docs/212: the person's marks. The list shows ✓ / 要再確認 after a stage; the current stage's mark
// with what changed, and the button to give, renew or take it away.
std::shared_ptr<const PermitWorkflowPanel::Made> PermitWorkflowPanel::read(const doc::Document& document, int phase) {
  QElapsedTimer clock;
  clock.start();
  Reading reading{document};
  if (phase == 0) {
    reading.readSiteChecks();
  } else if (phase == 3) {
    reading.readRoomOpeningChecks();
  } else {
    reading.readModelChecks(phase + 1);  // docs/194, 197-202: stages 2, 3 and 5-12 from the model
  }
  return std::make_shared<const Made>(Made{std::move(reading.rows_), reading.canPreview_, clock.elapsed()});
}

std::shared_ptr<const PermitWorkflowPanel::Marks> PermitWorkflowPanel::readMarks(const doc::Document& document) {
  auto marks = std::make_shared<Marks>();
  marks->sequence = document.sequence();
  for (int stage = 1; stage <= 12; ++stage) marks->stages.push_back(doc::permitConfirmation(document, stage));
  return marks;
}

std::shared_ptr<const PermitWorkflowPanel::Marks> PermitWorkflowPanel::marks() {
  // A marked stage reads its rows again to tell whether they changed since: kept for the document's sequence.
  if (!marks_ || marks_->sequence != document_.sequence()) marks_ = readMarks(document_);
  return marks_;
}

// Lane perfviewport (docs/lanes/perfviewport.md): an edit while the panel is shown no longer stops the screen while the
// stage shown is read again (5.6-7.9 s per edit on 例題H with stage 12 shown). The rows and the marks are read on another
// thread from a copy of the document; until then the rows shown stay, greyed, under 「モデルが変わりました。読み直しています」.
// Edits coming in while it reads are taken by one more reading when it ends. Opening a stage (or the panel) still reads
// it on the spot, as before: the rows are there when it shows (kept with the document, permitspeed).
void PermitWorkflowPanel::modelChanged() {
  const int phase = phases_->currentRow();
  if (phase < 0 || !inSight()) return;
  // A stage read quickly last time (a small model, or a stage with little to read) is read on the spot, as before:
  // no greyed rows for a moment. Only a slow one goes to the other thread. Lane panelfix1: and one whose rows are kept (a
  // mark, or a word moved on a drawing) is there.
  const auto cost = readCost_.find(phase);
  if (!job_.valid() && (markGiven_ || (cost != readCost_.end() && cost->second < backgroundFromMs_) || keptRows(phase))) {
    markGiven_ = false;
    refresh();
    return;
  }
  markGiven_ = false;
  if (job_.valid()) {
    jobAgain_ = true;
  } else {
    startJob(phase);
  }
  greyRows();
}

void PermitWorkflowPanel::greyRows() {
  readAgain_->hide();
  if (stale_ && !rows_.empty()) return;
  stale_ = true;
  checks_->setEnabled(false);
  edit_->setEnabled(false);
  fix_->setEnabled(false);
  next_->setText(rows_.empty() ? translated("この工程を読んでいます…（続けて操作できます）")
                               : translated("読み直しています…（変わる前の表示）"));  // lane uxwalk1: one line (two were cut)
}

// No rows to show (yet): nothing of the stage or the model before is left.
void PermitWorkflowPanel::clearRows() {
  stale_ = true;
  previousPhase_ = -1;
  rows_.clear();
  nextRow_ = -1;
  {
    const QSignalBlocker block(checks_);
    checks_->clear();
  }
  showSelectedCheck();
  checks_->setEnabled(false);
  edit_->setEnabled(false);
  fix_->setEnabled(false);
  confirm_->setEnabled(false);
  noted_->setEnabled(false);
  done_->hide();
  aside_->hide();
  preview_->hide();
  confirmation_->clear();
}

// Lane panelfix1: a stage that could not be read said 「読んでいます…」 for ever.
void PermitWorkflowPanel::showReadFailure(int phase, const QString& why) {
  clearRows();
  countFailed(phase);
  next_->setText(translated("この工程を読めませんでした（%1）").arg(why));
  readAgain_->show();
}

// Lane uifuzz1 (docs/lanes/uifuzz1.md): on a whole house opening stage 11 took 8-14 s on the screen's thread, and nothing
// answered meanwhile. It is read on the side as after an edit; what is ready within `openWaitMs_` shows at once, as before,
// and else the list says it is being read and the person goes on (another stage, the model).
void PermitWorkflowPanel::stageChosen() { openStage(false); }

void PermitWorkflowPanel::openStage(bool again) {
  const int phase = phases_->currentRow();
  if (phase < 0) return;
  // Lane panelfix1: known by its rows being kept, not by the document's sequence: a mark counts there and changes no row.
  if (!isVisible() || document_.objects().size() < smallModel_ || keptRows(phase)) {
    refresh();
    return;
  }
  if (job_.valid()) {
    openedMeanwhile_ = jobPhase_ != phase;
  } else {
    startJob(phase);
    if (job_.wait_for(std::chrono::milliseconds(openWaitMs_)) == std::future_status::ready) {
      jobDone();
      return;
    }
  }
  if (again && previousPhase_ == phase && !rows_.empty()) {
    greyRows();
    return;
  }
  // The rows of the stage before are not this one's: none until it is read.
  clearRows();
  readAgain_->hide();
  next_->setText(translated("この工程を読んでいます…（続けて操作できます）"));
}

void PermitWorkflowPanel::startJob(int phase) {
  // The same model as the job before: the same copy, with what was worked out of it (stages share the checks).
  bringCopy(snapshot_, snapshotState_, document_);
  if (countDocument_) snapshot_->takeKept(*countDocument_);  // lane blankwalk2
  jobPhase_ = phase;
  jobSequence_ = document_.sequence();
  jobAgain_ = openedMeanwhile_ = false;
  ++jobsStarted_;
  job_ = std::async(std::launch::async, [snapshot = std::shared_ptr<const doc::Document>(snapshot_), phase, stop = stop_, hook = readHook_] {
    const doc::KeptStopScope scope(stop.get());
    if (hook) hook(phase);
    return Job{read(*snapshot, phase), readMarks(*snapshot)};
  });
  jobPoll_->start();
}

void PermitWorkflowPanel::jobDone() {
  jobPoll_->stop();
  Job done;
  QString why;
  try {
    done = job_.get();
  } catch (...) {
    why = whyNotRead(jobPhase_);
  }
  const bool same = !jobAgain_ && document_.sequence() == jobSequence_;
  if (done.made) readCost_[jobPhase_] = done.made->readMs;
  if (snapshot_) document_.takeKept(*snapshot_);  // lane blankwalk2: the screen's own thread has the rooms and areas too
  if (!done.made || !(snapshotState_ == document_.keptState(false))) snapshot_.reset();
  if (same && done.made) {
    // Still the model it read: kept with the document, as if read here.
    keepRows(jobPhase_, [made = done.made] { return made; });
    auto marks = std::make_shared<Marks>(*done.marks);
    marks->sequence = jobSequence_;
    marks_ = marks;
  }
  const int phase = phases_->currentRow();
  if (phase < 0 || !isVisible()) return;
  if (!same || (openedMeanwhile_ && phase != jobPhase_)) {
    // Changed again (or another stage chosen) meanwhile: read the latest; behind another tab only a stage just chosen.
    if (inSight() || openedMeanwhile_) startJob(phase);
    return;
  }
  if (!done.made) {
    if (phase == jobPhase_) showReadFailure(phase, why);
    else countFailed(jobPhase_);
    return;
  }
  if (phase == jobPhase_ || stale_) refresh();  // another stage chosen meanwhile was read on the spot
}

void PermitWorkflowPanel::showConfirmations(int phase) {
  const QSignalBlocker block(phases_);
  const auto read = marks();
  for (int i = 0; i < phases_->count(); ++i) {
    auto* item = phases_->item(i);
    QString text = item->text();
    const int cut = text.indexOf(QStringLiteral("　"));
    if (cut > 0) text.truncate(cut);
    const auto& mark = read->stages[static_cast<std::size_t>(i)];
    if (mark.state == "確認済み") text += QStringLiteral("　✓");
    else if (mark.state == "要再確認") text += QStringLiteral("　") + translated("要再確認");
    item->setText(text);
  }
  const auto& mark = read->stages[static_cast<std::size_t>(phase)];
  confirmed_ = mark.state == "確認済み";
  QString text;
  if (mark.state == "確認済み") {
    text = translated("人の確認：確認済み（%1%2）").arg(QString::fromStdString(mark.on),
        mark.by.empty() ? QString() : QStringLiteral("　") + QString::fromStdString(mark.by));
    confirm_->setText(translated("確認の印を外す"));
  } else if (mark.state == "要再確認") {
    QStringList changed;
    for (const auto& c : mark.changed) changed << QString::fromStdString(c);
    text = translated("人の確認：要再確認（%1 に確認した後、モデルが変わりました）\n変わった行：%2")
               .arg(QString::fromStdString(mark.on), changed.isEmpty() ? translated("（記録なし）") : changed.join(QStringLiteral("、")));
    confirm_->setText(translated("見直したので確認し直す"));
  } else {
    text = translated("人の確認：未確認");
    confirm_->setText(translated("この工程を確認した"));
  }
  if (!mark.note.empty()) text += translated("\nメモ：") + QString::fromStdString(mark.note);
  confirmation_->setText(text);
}

namespace {
// Lane comparefix1: the first words of a long row (empty: it is short, shown whole): its summary, or its first lines, and what
// to do.
QString briefOf(const QString& details, const QString& summary) {
  const QStringList lines = details.split(QLatin1Char('\n'));
  if (lines.size() <= 8 && details.size() <= 600) return {};
  QStringList out;
  if (!summary.isEmpty()) out << summary;
  else {
    qsizetype letters = 0;
    for (const QString& line : lines) {
      if (!out.isEmpty() && (out.size() >= 3 || letters + line.size() > 200)) break;
      out << line;
      letters += line.size();
    }
    if (out.front().size() > 260)  // one line that is long itself: its first sentence
      if (const auto stop = out.front().indexOf(QStringLiteral("。")); stop > 0) out.front().truncate(stop + 1);
  }
  for (const QString& line : lines)
    if (line.startsWith(QStringLiteral("すること：")) && !out.contains(line)) {
      const auto stop = line.indexOf(QStringLiteral("。"));
      out << (stop > 0 ? line.left(stop + 1) : line);
      break;
    }
  return out.join(QLatin1Char('\n'));
}
}  // namespace

void PermitWorkflowPanel::showSelectedCheck() {
  const int index = checks_->indexOfTopLevelItem(checks_->currentItem());
  // Lane blankwalk4: with nothing left in the stage, the way on to the next one.
  const int phase = phases_->currentRow();
  const bool onward = nextRow_ < 0 && !rows_.empty() && phase >= 0 && phase + 1 < phases_->count();
  goNext_->setText(onward ? translated("次の工程へ：%1").arg(phases_->item(phase + 1)->text().simplified()) : translated("この項目へ"));
  goNext_->setVisible(onward || (nextRow_ >= 0 && index != nextRow_));
  if (index < 0) {
    details_->clear();
    brief_->hide();
    more_->hide();
    edit_->hide();
    fix_->hide();
    return;
  }
  const auto& check = rows_[index];
  details_->setText(withoutAiWords(check.details));  // lane uxwalk1: 「（AI は set_district_plan）」 is not for a person
  const QString brief = briefOf(details_->text(), check.summary);
  const bool whole = brief.isEmpty() || openedItem_ == check.item;
  if (openedItem_ != check.item) openedItem_.clear();
  brief_->setText(brief);
  brief_->setVisible(!whole);
  details_->setVisible(whole);
  more_->setVisible(!brief.isEmpty());
  more_->setChecked(whole);
  more_->setArrowType(whole ? Qt::DownArrow : Qt::RightArrow);
  more_->setText(whole ? translated("畳む") : translated("くわしく（全部で %1 行）").arg(details_->text().count(QLatin1Char('\n')) + 1));
  edit_->setText(check.button);
  edit_->setVisible(check.action != Action::None);
  fix_->setVisible(!check.fix.isEmpty());
}

}  // namespace sbr::app
