#include "MemberResultsView.h"
#include "sbr/doc/StructuralReport.h"

#include <BRep_Builder.hxx>
#include <Bnd_Box.hxx>
#include <BRepBndLib.hxx>
#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <TopoDS_Compound.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <QFontMetrics>
#include <QMouseEvent>
#include <ShapeFix_Face.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>
#include <Standard_Failure.hxx>
#include <gp.hxx>
#include <gp_Pln.hxx>
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <set>
#include <cstdio>
#include <chrono>
#include <exception>
#include <functional>
#include <stdexcept>
#include <map>
#include <nlohmann/json.hpp>
#include <utility>

#include "FlowRow.h"
#include "InputLinks.h"
#include "MainWindow.h"
#include "TableColumns.h"
#include "MeaningColors.h"
#include "StructuralDoors.h"
#include "Viewport.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/MemberFixes.h"
#include "sbr/WallPlan.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralFigures.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
QColor colourOf(const std::string& status) {
  return status == "over" ? QColor(217, 48, 37) : status == "within" ? QColor(24, 112, 50) : QColor(176, 96, 0);  // (white on each of them: 4.5 : 1 and more)
}
// Lane structux1: the same state in words on the panel: a colour that reads on it, light or dark (the patches above stay as in 3D and on paper).
QColor wordsColourOf(const std::string& status) { return meaningText(status == "over" ? Meaning::Bad : status == "within" ? Meaning::Good : Meaning::Attention); }
QString ratioOf(const doc::MemberResult& m) { return m.ratio ? QString::number(*m.ratio, 'f', 2) : QStringLiteral("—"); }
QString markOf(const doc::MemberResult& m) { return q(doc::memberStatusMark(m.status)); }
// 未評価 is told by its mark first: the ratio known so far is not the answer.
QString labelOf(const doc::MemberResult& m) { return m.status == "not_evaluated" ? markOf(m) : markOf(m) + QStringLiteral(" ") + ratioOf(m); }
// Lane structfig1: a part of a member as its member is written.
QString wordsOf(const std::string& status, const std::optional<double>& ratio) { return q(doc::memberStatusMark(status)) + (status == "not_evaluated" ? QString() : QStringLiteral(" ") + (ratio ? QString::number(*ratio, 'f', 2) : QStringLiteral("—"))); }
TopoDS_Shape solidOf(const doc::MemberPart::Prism& p) {
  const auto wire = [&](const std::vector<std::array<double, 2>>& loop) {
    BRepBuilderAPI_MakePolygon line;
    for (const auto& at : loop) line.Add(gp_Pnt(at[0], at[1], p.low));
    line.Close();
    return line.Wire();
  };
  try {
    BRepBuilderAPI_MakeFace face(gp_Pln(gp_Pnt(0, 0, p.low), gp::DZ()), wire(p.loops.front()), Standard_True);
    for (std::size_t k = 1; k < p.loops.size(); ++k) face.Add(wire(p.loops[k]));
    if (!face.IsDone()) return {};
    ShapeFix_Face right(face.Face());  // (which way round the loops go is not told)
    right.FixOrientation();
    return BRepPrimAPI_MakePrism(right.Face(), gp_Vec(0, 0, p.high - p.low)).Shape();
  } catch (const Standard_Failure&) {
    return {};
  }
}
bool holds(const doc::MemberPart::Prism& p, double x, double y) {
  bool in = false;
  for (const auto& loop : p.loops)
    for (std::size_t k = 0, j = loop.size() - 1; k < loop.size(); j = k++)
      if ((loop[k][1] > y) != (loop[j][1] > y) && x < (loop[j][0] - loop[k][0]) * (y - loop[k][1]) / (loop[j][1] - loop[k][1]) + loop[k][0]) in = !in;
  return in;
}
QString doorOf(const std::string& chapter) { return structuralChapterAction(chapter); }
Viewport::DiagnosticLine lineOf(const std::string& status) {  // as the papers' figures: 超える thick, 未評価 dashed
  return status == "over" ? Viewport::DiagnosticLine::Thick : status == "within" ? Viewport::DiagnosticLine::Thin : Viewport::DiagnosticLine::Dashed;
}
QString person(const std::string& text) { return withoutAiWords(q(text)); }
QString numberOf(const std::optional<double>& ratio) { return ratio ? QString::number(*ratio, 'f', 2) : QStringLiteral("—"); }
QString stateOf(const doc::MemberState& s) { return q(doc::memberStatusMark(s.status)) + (s.status == "not_evaluated" ? QString() : QStringLiteral(" ") + numberOf(s.ratio)); }
QString span(const std::string& status, const QString& text) { return QStringLiteral("<span style=\"color:%1;\"><b>%2</b></span>").arg(wordsColourOf(status).name(), text); }
// Still 未評価 before and after, the ratio known so far alone moved: a change, but no answer yet.
bool stillOpen(const doc::MemberChange& c) { return c.before && c.after && c.before->status == "not_evaluated" && c.after->status == "not_evaluated"; }
QString changeOfText(const doc::MemberState& s) { return s.status == "not_evaluated" && s.ratio ? QStringLiteral("？ (%1)").arg(numberOf(s.ratio)) : stateOf(s); }
// The same reading said for several lengths is said once: 「（間 1.82〜5.46 m）」.
QStringList oncePerReading(const QStringList& said) {
  static const QRegularExpression length(QStringLiteral("（間 ([0-9.]+) m）"));
  struct Reading { QString text; double least = 0, most = 0; bool has = false; };
  std::vector<Reading> readings;
  for (const QString& one : said) {
    const auto found = length.match(one);
    if (!found.hasMatch()) {
      readings.push_back({one});
      continue;
    }
    const double m = found.captured(1).toDouble();
    const QString text = QString(one).replace(found.capturedStart(), found.capturedLength(), QStringLiteral("（間 %1 m）"));
    const auto same = std::find_if(readings.begin(), readings.end(), [&](const Reading& r) { return r.has && r.text == text; });
    if (same == readings.end()) readings.push_back({text, m, m, true});
    else same->least = std::min(same->least, m), same->most = std::max(same->most, m);
  }
  QStringList out;
  for (const Reading& r : readings) {
    const QString least = QString::number(r.least), most = QString::number(r.most);
    out << (!r.has ? r.text : QString(r.text).replace(QStringLiteral("%1"), least == most ? least : least + QStringLiteral("〜") + most));
  }
  return out;
}
// Words that go on over several lines: as high as they need at the width they have (in a scrolled panel the last lines were cut off).
class Words : public QLabel {
 public:
  using QLabel::QLabel;
  QSize minimumSizeHint() const override { return wordWrap() && width() > 0 ? QSize(120, heightForWidth(width())) : QLabel::minimumSizeHint(); }

 protected:
  void resizeEvent(QResizeEvent* e) override {
    QLabel::resizeEvent(e);
    if (e->oldSize().width() != e->size().width()) updateGeometry();
  }
};
// 曲げ（短期・積雪時）: what of the member and under which load.
QString whatOf(const doc::MemberFinding& f) { return person(f.what) + (f.load.empty() ? QString() : QStringLiteral("（") + person(f.load) + QStringLiteral("）")); }
// Lane structview2: how each group is spoken of; the beams' words are as they were.
struct Spoken {
  const char *id, *name, *counted, *none;  // 梁, 本の梁 (「3 本の梁」), when the model has none
};
const Spoken& spokenOf(const std::string& group) {
  static const Spoken all[] = {{"beam", "梁", "本の梁", "支えを読める梁がモデルにありません。"},
                               {"column", "柱", "本の柱", "柱がモデルにありません。"},
                               {"wall", "壁", "枚の壁", "耐力壁がまだありません。"},
                               {"foundation", "基礎", "か所の基礎", "基礎と土台がモデルにありません。"}};
  for (const auto& s : all)
    if (group == s.id) return s;
  return all[0];
}
}  // namespace

struct MemberResultsView::Worked {
  explicit Worked(const doc::Modeler& from) { copy.copyFrom(from), chain = std::make_unique<doc::StructuralChain>(copy.document()); }
  doc::Modeler copy;
  std::unique_ptr<doc::StructuralChain> chain;
  long long sequence = -1;
};

MemberResultsView::MemberResultsView(MainWindow* window, QWidget* parent) : QWidget(parent), window_(window), viewport_(&window->viewport()) {
  setObjectName(QStringLiteral("memberResultsView"));
  auto* layout = new QVBoxLayout(this);
  // Lane structgui3: over every page: how it stands, and the one thing to do next.
  auto* roadRow = new QHBoxLayout;
  road_ = new Words(this);
  road_->setObjectName(QStringLiteral("memberResultsRoad"));
  road_->setWordWrap(true);
  road_->setTextFormat(Qt::RichText);
  roadRow->addWidget(road_, 1);
  roadDoor_ = new QPushButton(tr("入れる..."), this);
  roadDoor_->setObjectName(QStringLiteral("memberResultsRoadDoor"));
  auto* doors = new QVBoxLayout;
  doors->addWidget(roadDoor_);
  worst_ = new QPushButton(this);  // lane structux1: while inputs are left too
  worst_->setObjectName(QStringLiteral("memberResultsWorst"));
  worst_->setToolTip(tr("検定比のいちばん大きい部材へ、3D と表で飛びます"));
  worst_->hide();
  doors->addWidget(worst_);
  roadRow->addLayout(doors);
  connect(worst_, &QPushButton::clicked, this, &MemberResultsView::toTheWorst);
  layout->addLayout(roadRow);
  refused_ = new Words(this);  // why a window did not come up: said here, where it was asked for
  refused_->setObjectName(QStringLiteral("memberResultsRefused"));
  refused_->setWordWrap(true);
  refused_->setTextFormat(Qt::PlainText);
  refused_->setStyleSheet(QStringLiteral("border-left: 4px solid #b06000; padding: 4px;"));
  refused_->hide();
  layout->addWidget(refused_);
  connect(roadDoor_, &QPushButton::clicked, this, &MemberResultsView::next);
  given_ = new Words(this);  // lane structwalk1: whether what was typed is in
  given_->setObjectName(QStringLiteral("memberResultsGiven"));
  given_->setWordWrap(true);
  given_->setTextFormat(Qt::RichText);
  given_->hide();
  layout->addWidget(given_);

  auto* chosenRow = new QWidget(this);
  auto* chosen = new FlowRow(chosenRow, 2);
  groups_ = new QButtonGroup(this);
  groups_->setExclusive(true);
  for (const auto& g : doc::memberResultGroups()) {
    auto* one = new QPushButton(tr(spokenOf(g.id).name), this);
    one->setObjectName(QStringLiteral("memberResultsGroup_") + q(g.id));
    one->setCheckable(true);
    one->setChecked(g.id == group_);
    groups_->addButton(one);
    if (g.id == doc::memberResultGroups().front().id) {
      auto* all = new QPushButton(tr("入れる順"), this);
      all->setObjectName(QStringLiteral("memberResultsGroup_steps"));
      all->setCheckable(true);
      all->setToolTip(tr("足りない入力を、梁・柱・壁・基礎まとめて 1 本の順番で出します"));
      groups_->addButton(all);
      chosen->addWidget(all);
      connect(all, &QPushButton::clicked, this, &MemberResultsView::showSteps);
    }
    chosen->addWidget(one);
    connect(one, &QPushButton::clicked, this, [this, id = g.id] { showGroup(id); });
  }
  layout->addWidget(chosenRow);

  // What the last edit changed: kept or taken back in one press.
  compare_ = new QWidget(this);
  compare_->setObjectName(QStringLiteral("memberResultsCompare"));
  auto* compareLayout = new QVBoxLayout(compare_);
  compareLayout->setContentsMargins(0, 0, 0, 0);
  compareText_ = new Words(compare_);
  compareText_->setObjectName(QStringLiteral("memberResultsCompareText"));
  compareText_->setWordWrap(true);
  compareText_->setTextFormat(Qt::RichText);
  compareText_->setStyleSheet(QStringLiteral("border-left: 4px solid #1a73e8; padding: 4px;"));
  compareLayout->addWidget(compareText_);
  auto* choiceRow = new QWidget(compare_);
  auto* choice = new FlowRow(choiceRow);
  keep_ = new QPushButton(tr("このまま採る"), choiceRow);
  keep_->setObjectName(QStringLiteral("memberResultsKeep"));
  takeBack_ = new QPushButton(tr("戻す"), choiceRow);
  takeBack_->setObjectName(QStringLiteral("memberResultsTakeBack"));
  takeBack_->setToolTip(tr("入れた案を取り消します（Ctrl+Z 1 回と同じ）。計算は前の結果をそのまま出します"));
  changedOnly_ = new QCheckBox(tr("変わった部材だけ"), choiceRow);
  changedOnly_->setObjectName(QStringLiteral("memberResultsChangedOnly"));
  choice->addWidget(keep_);
  choice->addWidget(takeBack_);
  choice->addWidget(changedOnly_);
  compareLayout->addWidget(choiceRow);
  compare_->hide();
  layout->addWidget(compare_);
  connect(keep_, &QPushButton::clicked, this, &MemberResultsView::keep);
  connect(takeBack_, &QPushButton::clicked, this, &MemberResultsView::takeBack);
  connect(changedOnly_, &QCheckBox::toggled, this, [this] { populate(); });

  // 「入れる順」
  stepsPage_ = new QWidget(this);
  auto* stepsLayout = new QVBoxLayout(stepsPage_);
  stepsLayout->setContentsMargins(0, 0, 0, 0);
  stepsTable_ = new QTableWidget(0, 3, stepsPage_);
  stepsTable_->setObjectName(QStringLiteral("memberResultsSteps"));
  stepsTable_->setHorizontalHeaderLabels({tr("済"), tr("入れる物（上から順に）"), tr("待つ部材")});
  stepsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  stepsTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
  stepsTable_->setSelectionMode(QAbstractItemView::SingleSelection);
  stepsTable_->verticalHeader()->hide();
  stepsTable_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  stepsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  stepsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
  stepsTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
  stepsTable_->setToolTip(tr("押すと、それを待っている部材が 3D で分かります。2 回押すと、入れる欄が開きます"));
  stepsLayout->addWidget(stepsTable_, 3);
  stepText_ = new QLabel;
  stepText_->setObjectName(QStringLiteral("memberResultsStepText"));
  stepText_->setWordWrap(true);
  stepText_->setTextFormat(Qt::RichText);
  stepText_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  stepText_->setMargin(4);
  auto* stepScroll = new QScrollArea(stepsPage_);
  stepScroll->setWidgetResizable(true);
  stepScroll->setFrameShape(QFrame::NoFrame);
  stepScroll->setWidget(stepText_);
  stepsLayout->addWidget(stepScroll, 2);
  stepDoor_ = new QPushButton(tr("この欄を開く..."), stepsPage_);
  stepDoor_->setObjectName(QStringLiteral("memberResultsStepDoor"));
  stepsLayout->addWidget(stepDoor_, 0, Qt::AlignLeft);
  stepsPage_->hide();
  layout->addWidget(stepsPage_, 1);
  connect(stepsTable_, &QTableWidget::currentCellChanged, this, [this](int row, int, int before, int) {
    if (row != before && !moving_) picked_ = true, showStep(row);
  });
  connect(stepsTable_, &QTableWidget::cellDoubleClicked, this, [this](int, int) { stepDoor_->click(); });
  const auto ask = [this](int at) {
    for (const auto& one : steps_.steps)
      if (one.id == step_ && at >= 0 && at < static_cast<int>(one.texts.size())) {
        const auto t = one.texts[static_cast<std::size_t>(at)];
        return openAsk(t.text, t.chapter, t.members);
      }
  };
  connect(stepDoor_, &QPushButton::clicked, this, [ask] { ask(0); });
  connect(stepText_, &QLabel::linkActivated, this, [ask](const QString& link) { ask(link.mid(4).toInt()); });

  body_ = new QWidget(this);
  body_->installEventFilter(this);
  layout->addWidget(body_, 1);
  layout = new QVBoxLayout(body_);
  layout->setContentsMargins(0, 0, 0, 0);
  state_ = new Words(this);
  state_->setObjectName(QStringLiteral("memberResultsState"));
  state_->setWordWrap(true);
  state_->setTextFormat(Qt::RichText);
  layout->addWidget(state_);
  connect(state_, &QLabel::linkActivated, this, [this](const QString& link) { begin(link.mid(3)); });
  auto* shownRow = new QWidget(this);
  auto* shown = new FlowRow(shownRow);
  colours_ = new QCheckBox(tr("3D に色と検定比を出す"), this);
  colours_->setObjectName(QStringLiteral("memberResultsColours"));
  colours_->setChecked(true);
  within_ = new QCheckBox(this);
  within_->setObjectName(QStringLiteral("memberResultsWithin"));
  within_->setChecked(true);
  shown->addWidget(colours_);
  shown->addWidget(within_);
  auto* paper = new QPushButton(tr("図を紙で見る..."), this);  // lane structfig1
  paper->setObjectName(QStringLiteral("memberResultsFigures"));
  paper->setToolTip(tr("部材ごとの検定比を伏図と軸組図に書いた紙（検定比図・応力図・基礎反力図）を開きます。数字は 3D の色と同じです"));
  shown->addWidget(paper);
  connect(paper, &QPushButton::clicked, this, [this] { window_->showSheetLayoutDialog(0, doc::kStructureFiguresPurpose); });
  report_ = new QPushButton(tr("計算書を開く..."), this);  // lane structwalk1: the end of the road was in another menu
  report_->setObjectName(QStringLiteral("memberResultsReport"));
  report_->setToolTip(tr("今の計算の答えを章ごとに集めた計算書（参考値）を開きます。そこから PDF で書き出せます"));
  shown->addWidget(report_);
  connect(report_, &QPushButton::clicked, this, [this] { window_->showSheetLayoutDialog(0, doc::kStructurePurpose); });
  layout->addWidget(shownRow);
  legend_ = new Words(this);
  legend_->setObjectName(QStringLiteral("memberResultsLegend"));
  legend_->setWordWrap(true);
  layout->addWidget(legend_);

  auto* cardBox = new QWidget(this);
  cardBox->setObjectName(QStringLiteral("memberResultsCard"));
  auto* cardLayout = new QVBoxLayout(cardBox);
  cardLayout->setContentsMargins(0, 4, 0, 4);
  card_ = new Words(cardBox);
  card_->setObjectName(QStringLiteral("memberResultsCardText"));
  card_->setWordWrap(true);
  card_->setTextFormat(Qt::RichText);
  cardLayout->addWidget(card_);
  mend_ = new QPushButton(tr("直し案を出す"), cardBox);
  mend_->setObjectName(QStringLiteral("memberResultsMend"));
  auto* cardDoors = new QWidget(cardBox);
  auto* doorsRow = new FlowRow(cardDoors);
  doorsRow->addWidget(mend_);
  plan_ = new QPushButton(tr("伏図で見る"), cardDoors);  // lane structwalk1
  plan_->setObjectName(QStringLiteral("memberResultsPlan"));
  plan_->setCheckable(true);
  plan_->setToolTip(tr("その階を真上から見て、この部材の場所を示します。もう一度押すと 3D に戻ります"));
  doorsRow->addWidget(plan_);
  cardLayout->addWidget(cardDoors);
  planWalls_ = new QPushButton(tr("足りるまでまとめて足す案..."), cardBox);  // lane structfig1
  planWalls_->setObjectName(QStringLiteral("memberResultsPlanWalls"));
  planWalls_->setToolTip(tr("超えている通り全部について、足す壁・倍率を上げる壁を一度に決め、写しで全部を計算して前と後を出します。開口のある所は使いません。「入れる」を押すまでモデルは変わりません"));
  planWalls_->hide();
  doorsRow->addWidget(planWalls_);
  connect(planWalls_, &QPushButton::clicked, this, &MemberResultsView::proposeWalls);
  connect(plan_, &QPushButton::clicked, this, &MemberResultsView::seePlan);
  connect(viewport_, &Viewport::viewLockChanged, this, [this] {
    if (!planAt_ || viewport_->lockedView() == Viewport::StandardView::Top) return;
    planAt_.reset();  // (3D by any other way)
    plan_->setChecked(false);
    draw();
  });
  ownSection_ = new QWidget(cardBox);
  auto* own = new FlowRow(ownSection_);
  own->addWidget(new QLabel(tr("自分で選ぶ断面："), ownSection_));
  sections_ = new QComboBox(ownSection_);
  sections_->setObjectName(QStringLiteral("memberResultsSection"));
  own->addWidget(sections_);
  auto* trySection = new QPushButton(tr("写しで試す"), ownSection_);
  trySection->setObjectName(QStringLiteral("memberResultsSectionTry"));
  trySection->setToolTip(tr("モデルの写しで計算し直し、前と後の検定比を出します。モデルはまだ変わりません"));
  own->addWidget(trySection);
  ownSection_->hide();
  cardLayout->addWidget(ownSection_);
  connect(trySection, &QPushButton::clicked, this, [this] { propose(sections_->currentData().toString().toStdString()); });
  connect(card_, &QLabel::linkActivated, this, [this](const QString& link) {  // 「この欄へ」 of what the member waits for
    const auto* m = chosen_.empty() ? nullptr : results_.find(chosen_);
    const int at = link.mid(4).toInt();
    if (!m || at < 0 || at >= static_cast<int>(m->missing.size())) return;
    const std::string text = m->missing[static_cast<std::size_t>(at)];
    for (const auto& n : results_.needs)
      if (n.text == text) return openAsk(n.text, std::string(n.chapter), std::vector<doc::ObjectId>(n.members));
  });
  fixes_ = new QVBoxLayout;
  cardLayout->addLayout(fixes_);
  layout->addWidget(cardBox);

  table_ = new QTableWidget(0, 5, this);
  table_->setObjectName(QStringLiteral("memberResultsTable"));
  table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table_->setSelectionBehavior(QAbstractItemView::SelectRows);
  table_->setSelectionMode(QAbstractItemView::SingleSelection);
  table_->setWordWrap(true);  // lane structfig1: a long name goes on under itself (wrapNames)
  table_->viewport()->installEventFilter(this);
  table_->setMinimumHeight(150);
  table_->horizontalHeader()->setStretchLastSection(true);
  oneALine_ = new QCheckBox(tr("同じ通りは 1 行に"), this);  // lane structwalk1
  oneALine_->setObjectName(QStringLiteral("memberResultsOneALine"));
  oneALine_->setChecked(true);
  oneALine_->setToolTip(tr("通りのせん断の検定比は、その通りの壁全部で 1 つです。1 枚足すと、同じ通りの壁が一緒に変わります"));
  oneALine_->hide();
  layout->addWidget(oneALine_);
  connect(oneALine_, &QCheckBox::toggled, this, [this] { populate(); });
  layout->addWidget(table_, 2);

  needTitle_ = new Words(this);
  needTitle_->setObjectName(QStringLiteral("memberResultsNeedTitle"));
  needTitle_->setWordWrap(true);
  needTitle_->setStyleSheet(QStringLiteral("font-weight: bold;"));
  layout->addWidget(needTitle_);
  auto* first = new QHBoxLayout;
  needText_ = new Words(this);
  needText_->setObjectName(QStringLiteral("memberResultsNeedText"));
  needText_->setWordWrap(true);
  first->addWidget(needText_, 1);
  needDoor_ = new QPushButton(tr("入れる..."), this);
  needDoor_->setObjectName(QStringLiteral("memberResultsNeedDoor"));
  first->addWidget(needDoor_);
  layout->addLayout(first);
  needs_ = new QListWidget(this);
  needs_->setObjectName(QStringLiteral("memberResultsNeeds"));
  needs_->setWordWrap(true);
  layout->addWidget(needs_, 1);

  later_ = new QTimer(this);
  later_->setSingleShot(true);
  later_->setInterval(250);
  connect(later_, &QTimer::timeout, this, &MemberResultsView::launch);
  poll_ = new QTimer(this);
  poll_->setInterval(30);
  connect(poll_, &QTimer::timeout, this, &MemberResultsView::collect);
  connect(colours_, &QCheckBox::toggled, this, [this] { draw(); });
  connect(within_, &QCheckBox::toggled, this, [this] { draw(); });
  connect(table_, &QTableWidget::cellClicked, this, [this](int row, int) { goTo(row); });
  connect(table_, &QTableWidget::currentCellChanged, this, [this](int row, int, int before, int) {
    if (row != before && table_->hasFocus()) goTo(row);  // the arrow keys too
  });
  connect(mend_, &QPushButton::clicked, this, [this] { propose(); });
  connect(needs_, &QListWidget::currentRowChanged, this, [this](int row) {
    if (row < 0 || row >= static_cast<int>(results_.needs.size())) return;
    const auto& n = results_.needs[static_cast<std::size_t>(row)];
    needText_->setText(tr("%1\n（%2 %3が待っています。入れる所：%4）").arg(person(n.text)).arg(n.members.size()).arg(tr(spokenOf(group_).counted), q(n.chapterTitle)));
    const std::string step = doc::structuralStepOf(n.text, n.chapter);  // lane structux1: what is no input is not offered as one
    if (step == "follows") needText_->setText(person(n.text) + QStringLiteral("\n") + tr("（入れません。ほかの入力がそろうと自動で出ます）"));
    if (step == "beyond") needText_->setText(person(n.text) + QStringLiteral("\n") + tr("（このアプリはまだ計算しません。別に計算します）"));
    if (step == "model" && !n.own.empty() && n.own.size() < n.members.size())
      needText_->setText(person(n.text) + QStringLiteral("\n") + tr("（直す所：%1。これを %2 %3が待っています）").arg(n.own.size()).arg(n.members.size()).arg(tr(spokenOf(group_).counted)));
    needDoor_->setText(step == "model" || step == "beyond" ? tr("3D で見る") : step == "joint_marks" ? tr("その柱を選ぶ") : tr("入れる..."));
    // (beyond, said of no member of its own: nothing in the model to go to)
    needDoor_->setVisible(step != "follows" && (step != "beyond" || !n.own.empty()));
    needDoor_->setEnabled(structuralDoorOf(n.text, n.chapter).opens());
  });
  connect(needDoor_, &QPushButton::clicked, this, [this] {
    const int row = needs_->currentRow();
    if (row < 0 || row >= static_cast<int>(results_.needs.size())) return;
    const auto n = results_.needs[static_cast<std::size_t>(row)];
    openAsk(n.text, n.chapter, n.members);
  });
  room_ = new QTimer(this);
  room_->setSingleShot(true);
  room_->setInterval(120);
  connect(room_, &QTimer::timeout, this, &MemberResultsView::roomForLabels);
  viewport_->installEventFilter(this);
  words();
  populate();
}

bool MemberResultsView::eventFilter(QObject* watched, QEvent* event) {
  // As high as all of it needs: the page scrolls then, where the card's last lines (what to give) were squeezed away.
  if (watched == body_ && (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Resize) && body_->layout()) {
    // At the width it has: a row that goes on over two lines (the ticks and 「図を紙で見る...」) counts as one in the minimum size alone.
    const int needs = std::max(body_->layout()->totalMinimumSize().height(), body_->layout()->totalMinimumHeightForWidth(body_->width()));
    if (body_->minimumHeight() != needs) body_->setMinimumHeight(needs);
  }
  // Lane structfig1
  if (table_ && watched == table_->viewport() && event->type() == QEvent::Resize) QTimer::singleShot(0, this, &MemberResultsView::wrapNames);
  if (viewport_ && watched == viewport_) {
    if (event->type() == QEvent::Paint && !plates_.empty() && active_ && !room_->isActive()) room_->start();  // (the camera may have gone on)
    if (event->type() == QEvent::MouseButtonRelease && active_)
      if (const auto* m = static_cast<QMouseEvent*>(event); m->button() == Qt::LeftButton) QTimer::singleShot(0, this, [this, at = m->position().toPoint()] { pressedAt(at); });
  }
  return QWidget::eventFilter(watched, event);
}

const doc::MemberPart* MemberResultsView::chosenPart(const doc::MemberResult& m) const {
  for (const auto& p : m.parts)
    if (m.id == chosen_ && p.name == chosenPart_) return &p;
  return nullptr;
}

int MemberResultsView::rowOf(int member, const std::string& part) const {
  int first = -1;
  for (int r = 0; r < static_cast<int>(rows_.size()); ++r) {
    if (rows_[static_cast<std::size_t>(r)].member != member) continue;
    if (first < 0) first = r;
    const auto& parts = results_.members[static_cast<std::size_t>(member)].parts;
    if (const int p = rows_[static_cast<std::size_t>(r)].part; p >= 0 && parts[static_cast<std::size_t>(p)].name == part) return r;
  }
  return first;
}

// The name's column takes what the first two leave of the panel, and the name goes on over more lines there.
void MemberResultsView::wrapNames() {
  const int left = table_->viewport()->width() - table_->columnWidth(0) - table_->columnWidth(1);
  table_->setColumnWidth(2, std::max(110, left));
  table_->resizeRowsToContents();
}

void MemberResultsView::pressedAt(const QPoint& at) {
  if (!active_ || sequence_ < 0 || !viewport_ || !stepsPage_->isHidden()) return;
  const auto& ids = window_->selection();
  if (ids.size() != 1) return;
  const auto* m = results_.find(ids.front());
  if (!m || m->parts.empty()) return;
  const snap::Ray ray = viewport_->rayAt(at);
  const gp_XYZ from = ray.origin.XYZ(), way = ray.direction.XYZ();
  const doc::MemberPart* hit = nullptr;
  double nearest = 1e300;
  const auto look = [&](double slack) {
    for (const auto& p : m->parts) {
      if (p.wide) continue;
      for (const auto& prism : p.prisms) {
        // where the ray is within its heights, a few places along it (a prism is met at its top, its foot or its side)
        double t0 = 0, t1 = 1e9;
        if (std::abs(way.Z()) > 1e-9) {
          const double a = (prism.low - slack - from.Z()) / way.Z(), b = (prism.high + slack - from.Z()) / way.Z();
          t0 = std::max(t0, std::min(a, b)), t1 = std::min(t1, std::max(a, b));
        } else if (from.Z() < prism.low - slack || from.Z() > prism.high + slack) {
          continue;
        }
        Bnd_Box box;
        for (const auto& q : prism.loops.front()) box.Add(gp_Pnt(q[0], q[1], prism.low)), box.Add(gp_Pnt(q[0], q[1], prism.high));
        box.Enlarge(slack);
        double low[3], high[3];
        box.Get(low[0], low[1], low[2], high[0], high[1], high[2]);
        for (int k = 0; k < 2; ++k) {
          const double w = way.Coord(k + 1), o = from.Coord(k + 1);
          if (std::abs(w) < 1e-9) {
            if (o < low[k] || o > high[k]) t1 = -1;
            continue;
          }
          const double a = (low[k] - o) / w, b = (high[k] - o) / w;
          t0 = std::max(t0, std::min(a, b)), t1 = std::min(t1, std::max(a, b));
        }
        if (t1 < t0) continue;
        const bool square = prism.loops.size() == 1 && prism.loops.front().size() == 4;
        for (int k = 0; k <= 60; ++k) {
          const double t = t0 + (t1 - t0) * k / 60;
          if (t >= nearest) break;
          if (square || holds(prism, from.X() + way.X() * t, from.Y() + way.Y() * t)) {
            nearest = t, hit = &p;
            break;
          }
        }
      }
    }
  };
  look(5);
  if (!hit) look(100);  // the crossings and the seams between two of them
  if (!hit || (m->id == chosen_ && hit->name == chosenPart_)) return;
  chosen_ = m->id, chosenPart_ = hit->name;
  showMember(m);
  draw();
}

void MemberResultsView::roomForLabels() {
  if (!viewport_ || plates_.empty()) return;
  // As they are written: 14 high, the chosen one 22 (Viewport::setDiagnosticLabels), over their point.
  std::vector<std::size_t> order(plates_.size());
  std::iota(order.begin(), order.end(), std::size_t(0));
  std::stable_sort(order.begin(), order.end(), [&](std::size_t l, std::size_t r) {
    const Plate &a = plates_[l], &b = plates_[r];
    return a.rank != b.rank ? a.rank > b.rank : a.always != b.always ? a.always : a.worth > b.worth;
  });
  std::vector<QRect> taken;
  std::vector<bool> shown(plates_.size(), false);
  bool cut = false;  // lane structwalk1: the chosen one's words past the edge of the view: its number alone
  for (const std::size_t k : order) {
    const Plate& p = plates_[k];
    QFont font = this->font();
    font.setPixelSize(p.rank == 3 ? 22 : 14);
    const QSize size(QFontMetrics(font).horizontalAdvance(p.text) + 6, font.pixelSize() + 6);
    const QPoint at = viewport_->toWidget(p.at);
    const QRect box(at.x() - size.width() / 2, at.y() - size.height(), size.width(), size.height());
    if (!p.always && std::any_of(taken.begin(), taken.end(), [&](const QRect& o) { return o.intersects(box); })) continue;
    shown[k] = true;
    if (p.rank == 3 && (box.left() < 0 || box.right() > viewport_->width())) cut = true;
    taken.push_back(box);
  }
  if (shown == shownPlates_ && cut == cutPlate_) return;
  cutPlate_ = cut;
  shownPlates_ = shown;
  // Where the plates still lie over each other, what is over is read first, then what is not known; the chosen one over all.
  std::vector<Viewport::DiagnosticLabel> labels;
  for (auto k = order.rbegin(); k != order.rend(); ++k)
    if (shown[*k]) labels.push_back({plates_[*k].at, cut && plates_[*k].rank == 3 ? plates_[*k].text.section(QStringLiteral("  "), 0, 0) : plates_[*k].text, plates_[*k].colour, plates_[*k].rank == 3});
  viewport_->setDiagnosticLabels(labels);  // after the shapes: over them
}

void MemberResultsView::changeEvent(QEvent* event) {
  QWidget::changeEvent(event);
  if (event->type() != QEvent::PaletteChange || recolour_) return;
  recolour_ = true;
  QTimer::singleShot(0, this, [this] {
    recolour_ = false;
    words();
    populate();
  });
}

void MemberResultsView::words() {
  legend_->setText(span("over", tr("× 太い線：超える")) + QStringLiteral("　") + span("not_evaluated", tr("？ 破線：未評価")) + QStringLiteral("　") + span("within", tr("○ 細い線：以内")) +
                   tr("<br>数字は検定比（掛かる力 ÷ 持てる力）。1.00 を超えると ×"));
  const QString name = tr(spokenOf(group_).name);
  within_->setText(tr("以内の%1も").arg(name));
  table_->setHorizontalHeaderLabels({tr("結果"), tr("検定比"), name, tr("断面"), tr("ひとこと")});
  table_->setToolTip(tr("押すと、3D でその%1へ飛んで選びます").arg(name));
}

void MemberResultsView::showGroup(const std::string& group) {
  for (auto* b : groups_->buttons()) b->setChecked(b->objectName() == QStringLiteral("memberResultsGroup_") + q(group));
  if (group != spokenOf(group).id) return;
  stepsPage_->hide();
  body_->show();
  if (group == group_) return draw();
  group_ = group;
  chosen_.clear(), chosenKey_.clear(), chosenPart_.clear();
  words();
  sequence_ = -1;
  results_ = {};
  const auto now = static_cast<long long>(window_->modeler().document().modelStamp());
  if (const auto it = known_.find(group); it != known_.end() && worked_ && worked_->sequence == now) results_ = it->second, sequence_ = now;
  populate();
  if (sequence_ >= 0 || !active_) return;
  state_->setText(tr("計算中…"));
  if (!job_.valid()) launch();  // (collect() goes on to this one when the one before is done)
}

void MemberResultsView::setActive(bool active) {
  active_ = active;
  if (!active) {
    later_->stop();
    draw();
  } else if (sequence_ != static_cast<long long>(window_->modeler().document().modelStamp())) {
    modelChanged();
  } else {
    draw();
  }
}

void MemberResultsView::modelChanged() {
  if (putting_) return;  // (takeBack() has the results of then)
  if (sequence_ == static_cast<long long>(window_->modeler().document().modelStamp())) return;
  refused_->hide();
  if (sequence_ >= 0 && !chosen_.empty())
    if (const doc::MemberResult* was = results_.find(chosen_))
      card_->setText(tr("計算し直しています…（%1 %2。前は %3）").arg(q(was->storey).toHtmlEscaped(), q(was->name).toHtmlEscaped(), labelOf(*was)));
  QTimer::singleShot(0, this, [this] {  // (once the edit is a step of the history)
    const auto& steps = window_->modeler().history();
    if (steps.canUndo() || steps.canRedo() || steps.inGroup()) return;
    // Lane structux1: another model (nothing done to it yet): not to be compared with the one before.
    before_.clear(), changes_.clear(), put_ = {};
    if (sequence_ < 0) states_.clear(), known_.clear(), steps_ = {}, chosen_.clear(), chosenKey_.clear(), step_.clear(), picked_ = false;
    const QSignalBlocker quiet(changedOnly_);
    changedOnly_->setChecked(false);
    told();
  });
  if (sequence_ >= 0 || !states_.empty()) {  // lane structgui3: what the next calculation is compared with
    for (auto& [group, was] : states_) before_[group] = std::move(was);
    states_.clear();
    changes_.clear();
    known_.clear();  // (of the model before)
  }
  sequence_ = -1;
  results_ = {};
  populate();
  if (!active_) return;
  state_->setText(tr("計算中…"));
  later_->start();
}

bool MemberResultsView::computing() const { return job_.valid() || later_->isActive(); }

void MemberResultsView::launch() {
  if (!active_ || job_.valid()) return;  // (collect() starts again when the model went on)
  jobSequence_ = static_cast<long long>(window_->modeler().document().modelStamp());
  if (!worked_ || worked_->sequence != jobSequence_) {
    worked_ = std::make_shared<Worked>(window_->modeler());
    worked_->sequence = jobSequence_;
    known_.clear();
    failedGroup_.clear();
  }
  // The one in front first, then the others: the road is of all of them.
  jobGroup_ = known_.count(group_) ? std::string() : group_;
  for (const auto& g : doc::memberResultGroups())
    if (jobGroup_.empty() && !known_.count(g.id)) jobGroup_ = g.id;
  if (jobGroup_.empty()) return;
  job_ = std::async(std::launch::async, [worked = worked_, group = jobGroup_] {  // (one job at a time: the chain is its own)
    try {
      return std::pair<doc::MemberResults, QString>(doc::memberResults(*worked->chain, group), QString());
    } catch (const std::exception& e) {
      return std::pair<doc::MemberResults, QString>(doc::MemberResults(), QString::fromUtf8(e.what()));
    } catch (...) {
      return std::pair<doc::MemberResults, QString>(doc::MemberResults(), tr("計算が止まりました"));
    }
  });
  if (sequence_ < 0) state_->setText(tr("計算中…（その間も 3D を触れます）"));
  poll_->start();
}

void MemberResultsView::collect() {
  const auto ready = [](const auto& job) { return job.valid() && job.wait_for(std::chrono::seconds(0)) == std::future_status::ready; };
  const auto now = static_cast<long long>(window_->modeler().document().modelStamp());
  if (ready(job_)) {
    auto [results, failed] = job_.get();
    if (jobSequence_ == now && failed.isEmpty()) {
      known_[jobGroup_] = results;
      states_[jobGroup_] = doc::memberStates(worked_->copy.document(), results);
      // (from a model with no member at all everything is new: nothing to compare)
      const bool some = std::any_of(before_.begin(), before_.end(), [](const auto& b) { return !b.second.empty(); });
      if (const auto was = before_.find(jobGroup_); was != before_.end() && some) changes_[jobGroup_] = doc::memberChanges(was->second, states_[jobGroup_]);
    } else if (jobSequence_ == now) {
      failedGroup_ = jobGroup_;
    }
    if (jobSequence_ == now && jobGroup_ == group_) {
      results_ = std::move(results);
      sequence_ = now;
      populate();
      if (!failed.isEmpty()) state_->setText(tr("計算できません：%1").arg(failed));
    } else if (active_ && jobSequence_ != now) {
      later_->start();
    }
    told();
    if (jobSequence_ == now) {
      if (group_ != jobGroup_ && !changes().empty()) draw();
      if (failedGroup_.empty() && active_) launch();  // the next group, of the same copy
    }
  }
  if (ready(trial_)) {
    const Trial done = trial_.get();
    const bool walls = std::exchange(planning_, false);
    if (trialSequence_ == now && !*cancel_) {
      if (walls && done.failed.isEmpty()) planFound_ = done.found, planSequence_ = now;
      if (walls && group_ != "wall") clearFixes(), window_->setStatus(tr("耐力壁をまとめて足す案ができました（「壁」の頁で見られます）"));
      else if (done.failed.isEmpty()) showFixes(done.found), bringIntoView(QStringLiteral("memberResultsFixesText"), QStringLiteral("memberResultsFix_1"));
      else if (auto* told = findChild<QLabel*>(QStringLiteral("memberResultsFixesText"))) told->setText(done.failed);
    }
    mend_->setEnabled(true), planWalls_->setEnabled(true);
  } else if (trial_.valid() && !*cancel_) {
    if (auto* told = findChild<QLabel*>(QStringLiteral("memberResultsFixesText"))) told->setText(tr("写しで試しています… %1%（その間も 3D を触れます）").arg(percent_->load()));
  }
  if (!job_.valid() && !trial_.valid()) poll_->stop();
}

MemberResultsView::~MemberResultsView() {
  if (cancel_) *cancel_ = true;
  if (job_.valid()) job_.wait();
  if (trial_.valid()) trial_.wait();
}

std::string MemberResultsView::keyOf(const doc::MemberResult& m) const {
  const doc::Object* o = window_->modeler().document().find(m.id);
  if (!o) return {};
  const auto k = o->attributes.find("frame_key");
  return k == o->attributes.end() ? std::string() : k->second;
}

void MemberResultsView::populate() {
  const QScopedValueRollback<bool> moving(moving_, true);
  const auto part = [](const std::string& status, int n) {
    return QStringLiteral("<span style=\"color:%1; font-size:large;\"><b>%2 %3 %4</b></span>").arg((n ? wordsColourOf(status) : meaningText(Meaning::Aside)).name(), q(doc::memberStatusMark(status)), q(doc::memberStatusWord(status))).arg(n);
  };
  if (sequence_ >= 0)
    state_->setText(results_.members.empty() ? tr(spokenOf(group_).none) + (group_ == "wall"         ? QStringLiteral("<br><a href=\"go:bearingWallAction\">%1</a>").arg(tr("耐力壁を入れる..."))
                                                                            : group_ == "foundation" ? QStringLiteral("<br><a href=\"go:foundationMatAction\">%1</a>").arg(tr("べた基礎を作る..."))
                                                                                                     : QString())
                                             : part("over", results_.over) + QStringLiteral("　") + part("not_evaluated", results_.open) + QStringLiteral("　") + part("within", results_.within) +
                                                   QStringLiteral("<br><small>") + (q(results_.notice) + (results_.without.empty() ? QString() : QStringLiteral(" ※ ") + q(results_.without))).toHtmlEscaped() + QStringLiteral("</small>"));
  // The storeys' names without what they all begin with (the frame's name), for the table alone.
  std::size_t same = 0;
  if (!results_.members.empty()) {
    const std::string& first = results_.members.front().storey;
    for (std::size_t at = first.find(' '); at != std::string::npos; at = first.find(' ', at + 1))
      if (std::all_of(results_.members.begin(), results_.members.end(), [&](const auto& m) { return m.storey.size() > at + 1 && m.storey.compare(0, at + 1, first, 0, at + 1) == 0; })) same = at + 1;
  }
  // Lane structfig1: a member of several parts is a row a part; all of them in the one order.
  rows_.clear();
  for (int i = 0; i < static_cast<int>(results_.members.size()); ++i) {
    const auto& parts = results_.members[static_cast<std::size_t>(i)].parts;
    if (parts.empty()) rows_.push_back({i, -1});
    for (int p = 0; p < static_cast<int>(parts.size()); ++p) rows_.push_back({i, p});
  }
  const auto standing = [&](const Row& r) {
    const auto& m = results_.members[static_cast<std::size_t>(r.member)];
    const auto& status = r.part < 0 ? m.status : m.parts[static_cast<std::size_t>(r.part)].status;
    const auto& ratio = r.part < 0 ? m.ratio : m.parts[static_cast<std::size_t>(r.part)].ratio;
    return std::pair<int, double>(status == "over" ? 0 : status == "not_evaluated" ? 1 : 2, -ratio.value_or(-1));
  };
  if (rows_.size() > results_.members.size()) {
    std::stable_sort(rows_.begin(), rows_.end(), [&](const Row& l, const Row& r) { return standing(l) < standing(r); });
    int counts[3] = {0, 0, 0};
    for (const Row& r : rows_) ++counts[standing(r).first];
    // The big counts are the table's rows: a member that is over in one part hid what is not evaluated in another (「未評価 0」 over a
    // table with 「？」). The members' own counts (those of the tabs and of the whole) are said as such.
    if (sequence_ >= 0)
      state_->setText(part("over", counts[0]) + QStringLiteral("　") + part("not_evaluated", counts[1]) + QStringLiteral("　") + part("within", counts[2]) + QStringLiteral("<br><small>") +
                      tr("基礎梁は通りの間ごと、底盤は区画ごとの数。部材 1 つを悪い方で 1 と数えると：× %1　？ %2　○ %3").arg(results_.over).arg(results_.open).arg(results_.within) + QStringLiteral("<br>") +
                      (q(results_.notice) + (results_.without.empty() ? QString() : QStringLiteral(" ※ ") + q(results_.without))).toHtmlEscaped() + QStringLiteral("</small>"));
  }
  table_->setRowCount(static_cast<int>(rows_.size()));
  for (int r = 0; r < table_->rowCount(); ++r) {
    const Row at = rows_[static_cast<std::size_t>(r)];
    doc::MemberResult m = results_.members[static_cast<std::size_t>(at.member)];
    if (at.part >= 0) {
      const auto& p = m.parts[static_cast<std::size_t>(at.part)];
      m.status = p.status, m.ratio = p.ratio, m.says = p.says, m.place = p.name;
    }
    const QStringList cells{markOf(m) + QStringLiteral(" ") + q(doc::memberStatusWord(m.status)), m.status == "not_evaluated" && m.ratio ? tr("(%1)").arg(ratioOf(m)) : ratioOf(m),
                            q(m.storey.substr(same)) + QStringLiteral(" ") + q(m.name) + QStringLiteral("　") + q(m.place), q(m.section), q(m.says)};
    for (int c = 0; c < cells.size(); ++c) {
      auto* item = new QTableWidgetItem(cells[c]);
      if (c == 0) item->setBackground(colourOf(m.status)), item->setForeground(Qt::white);
      if (const auto* change = c == 1 && at.part < 0 ? changeOf(m) : nullptr) item->setText(changeOfText(*change->before) + QStringLiteral(" → ") + changeOfText(*change->after));
      if (c == 1) item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
      item->setToolTip(c == 2 ? cells[2] : q(m.says));
      table_->setItem(r, c, item);
    }
  }
  hideRows();
  table_->resizeColumnsToContents();
  wrapNames();
  needs_->clear();
  for (const auto& n : results_.needs) needs_->addItem(tr("%1（%2 %3）").arg(person(n.text)).arg(n.members.size()).arg(tr(spokenOf(group_).counted).section(QStringLiteral("の"), 0, 0)));
  const bool asks = !results_.needs.empty();
  needTitle_->setText(asks ? tr("この頁の%1が待つ物：%2 行（同じ物を 1 つにまとめた順番は「入れる順」）").arg(tr(spokenOf(group_).name)).arg(results_.needs.size()) : sequence_ >= 0 && !results_.members.empty() ? tr("足りない入力はありません") : QString());
  if (asks) needs_->setCurrentRow(0);
  // The same beam as before: by its object, or by its frame key when the frame was made again.
  const doc::MemberResult* again = chosen_.empty() ? nullptr : results_.find(chosen_);
  if (!again && !chosenKey_.empty())
    for (const auto& m : results_.members)
      if (keyOf(m) == chosenKey_) again = &m;
  if (again) chosen_ = again->id;
  told();  // (its order is the card's too)
  showMember(again);
  draw();
}

void MemberResultsView::showMember(const doc::MemberResult* m) {
  const QScopedValueRollback<bool> moving(moving_, true);
  const bool planRuns = planning_ && trial_.valid() && trialSequence_ == static_cast<long long>(window_->modeler().document().modelStamp());
  if (!planRuns) clearFixes();  // (the walls' plan is of the house, not of the one pressed meanwhile)
  const bool linesOver = group_ == "wall" && sequence_ >= 0 && std::any_of(results_.members.begin(), results_.members.end(), [](const auto& r) {
    return std::any_of(r.findings.begin(), r.findings.end(), [](const auto& f) { return f.chapter == "wall_lines" && f.status == "over"; });
  });
  planWalls_->setVisible(linesOver), planWalls_->setEnabled(!trial_.valid());
  mend_->setVisible(m && m->status == "over");
  plan_->setVisible(m || planAt_);
  // (one step at a time where no single proposal is enough: the way on is the same button)
  mend_->setText(put_.sequence >= 0 && put_.sequence == sequence_ ? tr("続けて直し案を出す") : tr("直し案を出す"));
  ownSection_->setVisible(m && (m->group == "beam" || m->group == "column") && !m->section.empty() && m->status != "not_evaluated");
  mend_->setEnabled(!trial_.valid());
  if (!m && sequence_ < 0 && !chosen_.empty()) return;  // being worked out: modelChanged() said so
  if (!m) {
    showNeeds(nullptr);
    if (sequence_ >= 0) chosen_.clear(), chosenKey_.clear();
    card_->setText(results_.members.empty() ? QString() : tr("%1を 3D で押すか、下の行を押すと、ここにひとことが出ます。").arg(tr(spokenOf(group_).name)));
    table_->clearSelection();
    return;
  }
  chosen_ = m->id, chosenKey_ = keyOf(*m);
  // Lane structfig1: of a member of several parts, the one in the hand (its worst where none is): its own word, its own lines.
  const doc::MemberResult* const member = m;
  const int row = rowOf(static_cast<int>(m - results_.members.data()), chosenPart_);
  doc::MemberResult own;
  if (const int part = row < 0 ? -1 : rows_[static_cast<std::size_t>(row)].part; part >= 0) {
    own = *m;
    const auto& p = m->parts[static_cast<std::size_t>(part)];
    chosenPart_ = p.name;
    own.status = p.status, own.ratio = p.ratio, own.says = p.says, own.missing = p.missing, own.place = p.name;
    own.findings.erase(std::remove_if(own.findings.begin(), own.findings.end(), [&](const auto& f) { return f.part != part; }), own.findings.end());
    for (auto& f : own.findings)
      if (f.where == p.name) f.where.clear();
    m = &own;
    mend_->setVisible(p.status == "over");
  } else {
    chosenPart_.clear();
  }
  // (what the worst stands on is told once, under the lines)
  QString says = q(m->says);
  if (!m->findings.empty() && !m->findings.front().why.empty())
    if (const QString why = QStringLiteral("（") + q(m->findings.front().why) + QStringLiteral("）"); says.endsWith(why)) says.chop(why.size());
  QString text = QStringLiteral("<span style=\"color:%1; font-size:large;\"><b>%2 %3</b></span>　<b>%4 %5</b>%6<br>%7")
                     .arg(wordsColourOf(m->status).name(), markOf(*m), m->status == "not_evaluated" ? q(doc::memberStatusWord(m->status)) : ratioOf(*m), q(m->storey).toHtmlEscaped(), q(m->name).toHtmlEscaped(),
                          // (a column, a wall and a 土台 are told apart by their place; the beams' line is as it was)
                          (group_ == "beam" || m->place.empty() ? QString() : QStringLiteral("　") + q(m->place).toHtmlEscaped()) +
                              (m->section.empty() && group_ != "beam" ? QString() : QStringLiteral("（") + q(m->section).toHtmlEscaped() + QStringLiteral("）")),
                          says.toHtmlEscaped());
  if (const auto* change = changeOf(*member); change && m == member) text += QStringLiteral("<br>") + tr("前の計算から：%1 → %2（%3）").arg(span(change->before->status, changeOfText(*change->before)), span(change->after->status, changeOfText(*change->after)), q(doc::memberChangeWord(change->kind)));
  // Every way it was looked at, the worst first: what, under which load, where, how much.
  int lines = 0;
  for (const auto& f : m->findings) {
    if (!f.ratio || ++lines > 5) continue;
    text += QStringLiteral("<br>") + span(f.status, q(doc::memberStatusMark(f.status)) + QStringLiteral(" ") + numberOf(f.ratio)) + QStringLiteral("　") + whatOf(f).toHtmlEscaped() +
            (f.where.empty() ? QString() : QStringLiteral("　") + person(f.where).toHtmlEscaped()) + QStringLiteral("　<small>") + q(f.chapterTitle).toHtmlEscaped() + QStringLiteral("</small>");
  }
  QStringList told;  // lane structfig1: what the ratios stand on (a reading the law's text does not give, a force not the other chapter's)
  for (const auto& f : m->findings)
    if (const QString why = person(f.why); !why.isEmpty() && !told.contains(why)) told << why;
  told = oncePerReading(told);
  for (const auto& why : told) text += QStringLiteral("<br><small>") + why.toHtmlEscaped() + QStringLiteral("</small>");
  if (lines > 5) text += QStringLiteral("<br><small>") + tr("ほか %1 件は、以上の比より小さいです").arg(lines - 5) + QStringLiteral("</small>");
  if (!m->missing.empty()) {
    text += QStringLiteral("<br><b>") + (m->status == "over" ? tr("ほかに、まだ見ていない事 %1 個：").arg(m->missing.size()) : tr("これを入れると評価できます（%1 個）：").arg(m->missing.size())) + QStringLiteral("</b>");
    // In the order of 「入れる順」: what the others lean on comes first here too.
    const auto needOf = [&](const std::string& t) { return std::find_if(results_.needs.begin(), results_.needs.end(), [&](const auto& n) { return n.text == t; }); };
    std::vector<std::pair<std::size_t, std::size_t>> order;  // the step's place, the text's
    for (std::size_t i = 0; i < m->missing.size(); ++i) {
      const auto need = needOf(m->missing[i]);
      const std::string step = doc::structuralStepOf(m->missing[i], need == results_.needs.end() ? std::string() : need->chapter);
      std::size_t place = 0;
      while (place < steps_.steps.size() && steps_.steps[place].id != step) ++place;
      order.push_back({place, i});
    }
    std::sort(order.begin(), order.end());
    int lines = 0;
    for (const auto& [place, at] : order) {
      if (lines == 5) {
        text += QStringLiteral("<br>") + tr("・ほか %1 個（「入れる順」に全部あります）").arg(m->missing.size() - 5);
        break;
      }
      const std::string& t = m->missing[at];
      const auto need = needOf(t);
      text += QStringLiteral("<br>・") + (lines == 0 ? tr("まず入れる物：") : QString()) + person(t).toHtmlEscaped();
      if (need != results_.needs.end()) {
        const std::string step = doc::structuralStepOf(t, need->chapter);
        if (step == "beyond") text += tr("　（このアプリはまだ計算しません）");
        else if (step == "follows") text += tr("　（ほかの入力がそろうと自動で出ます）");
        else if (structuralDoorOf(t, need->chapter).opens()) text += QStringLiteral("　<a href=\"ask:%1\">%2</a>").arg(at).arg(step == "model" ? tr("3D で見る") : tr("この欄へ"));
      }
      ++lines;
    }
  }
  if (!ownSection_->isHidden()) {  // the sections of the guide; the next deeper of the same width is offered
    sections_->clear();
    double width = 0, depth = 0;
    std::sscanf(QString(q(m->section)).replace(QChar(0x00d7), QLatin1Char('x')).toStdString().c_str(), "%lfx%lf", &width, &depth);
    std::vector<std::pair<double, double>> sizes;
    const json guide = json::parse(construction::guideData("timber"), nullptr, false);
    const json entries = guide.is_object() && guide.contains("sections") ? guide.at("sections").value("entries", json::object()) : json::object();
    for (const auto& [id, entry] : entries.items()) {
      double w = 0, h = 0;
      if (std::sscanf(id.c_str(), "TIMBER-%lfx%lf", &w, &h) == 2 && w >= 90 && h >= w && construction::findSection(id)) sizes.push_back({w, h});
    }
    std::sort(sizes.begin(), sizes.end());
    int offered = -1;
    for (const auto& [w, h] : sizes) {
      const bool same = std::abs(w - width) < 0.5 && std::abs(h - depth) < 0.5;
      if (offered < 0 && std::abs(w - width) < 0.5 && h > depth + 0.5) offered = sections_->count();
      sections_->addItem(QStringLiteral("%1×%2").arg(w).arg(h) + (same ? tr("（今）") : QString()), QStringLiteral("TIMBER-%1x%2").arg(w).arg(h));
    }
    if (offered >= 0) sections_->setCurrentIndex(offered);
    ownSection_->setVisible(!sizes.empty());
  }
  card_->setText(text);
  showNeeds(m);
  if (row < 0) return;
  if (table_->isRowHidden(row)) hideRows();  // (a wall of a line told by another of its walls: in the hand, it has its row)
  if (table_->currentRow() != row) table_->setCurrentCell(row, 0);
  table_->selectRow(row);
  table_->scrollToItem(table_->item(row, 0));
}

void MemberResultsView::showNeeds(const doc::MemberResult* card) {
  const auto& needs = results_.needs;
  const auto told = [&](const auto& n) { return std::find(card->missing.begin(), card->missing.end(), n.text) != card->missing.end(); };
  const bool once = card && !needs.empty() && card->missing.size() <= 5 && std::all_of(needs.begin(), needs.end(), told);
  needTitle_->setVisible(!once);
  needText_->setVisible(!once && !needs.empty());
  needs_->setVisible(!once && needs.size() > 1);  // (of one line the words beside the button are all of it)
  if (once || needs.empty()) needDoor_->hide();
  else emit needs_->currentRowChanged(needs_->currentRow());  // (whether there is a way to it is told there)
}

void MemberResultsView::goTo(int row) {
  if (moving_ || row < 0 || row >= static_cast<int>(rows_.size())) return;
  const Row to = rows_[static_cast<std::size_t>(row)];
  const doc::MemberResult m = results_.members[static_cast<std::size_t>(to.member)];
  chosenPart_ = to.part < 0 ? std::string() : m.parts[static_cast<std::size_t>(to.part)].name;
  std::vector<doc::ObjectId> ids;
  for (const auto& id : m.ids)
    if (window_->modeler().document().find(id)) ids.push_back(id);
  if (!ids.empty()) {
    const QScopedValueRollback<bool> moving(moving_, true);
    window_->setSelection(ids);
    Bnd_Box place;  // of a part: itself, and as much again round it
    if (to.part >= 0)
      for (const auto& prism : m.parts[static_cast<std::size_t>(to.part)].prisms)
        for (const auto& p : prism.loops.front()) place.Add(gp_Pnt(p[0], p[1], prism.low)), place.Add(gp_Pnt(p[0], p[1], prism.high));
    if (!place.IsVoid()) {
      const gp_Pnt lo = place.CornerMin(), hi = place.CornerMax();
      place.Enlarge(std::max(hi.X() - lo.X(), hi.Y() - lo.Y()) / 2);
    }
    if (viewport_ && place.IsVoid()) viewport_->fitObjects(ids);
    else if (viewport_) viewport_->fitBox(place);
  }
  showMember(results_.find(m.id));
  draw();
}

void MemberResultsView::selectionChanged(const std::vector<doc::ObjectId>& ids) {
  if (!active_ || moving_ || sequence_ < 0 || ids.empty()) return;
  const doc::MemberResult* m = nullptr;
  for (const auto& id : ids)
    if ((m = doc::memberOf(window_->modeler().document(), results_, id))) break;
  if (m && m->id == chosen_) return;
  if (!m) return;  // something else is in the hand: the beam's line stays
  chosenPart_.clear();  // (of several parts: the worst, or the one pressed: pressedAt)
  showMember(m);
  draw();
}

void MemberResultsView::clearFixes() {
  if (cancel_) *cancel_ = true;
  while (QLayoutItem* item = fixes_->takeAt(0)) {
    if (QWidget* w = item->widget()) w->setParent(nullptr), w->deleteLater();
    delete item;
  }
}

void MemberResultsView::propose(const std::string& askedSection) {
  if (sequence_ < 0 || chosen_.empty() || trial_.valid()) return;
  tryOnCopy(false, askedSection);
}

void MemberResultsView::proposeWalls() {
  if (sequence_ < 0 || trial_.valid()) return;
  if (planFound_.is_object() && planSequence_ == sequence_) return showFixes(planFound_), bringIntoView(QStringLiteral("memberResultsFixesText"), QStringLiteral("memberResultsFix_1"));
  tryOnCopy(true, {});
}

void MemberResultsView::tryOnCopy(bool walls, const std::string& askedSection) {
  clearFixes();
  planning_ = walls;
  mend_->setEnabled(false), planWalls_->setEnabled(false);
  auto* told = new QLabel(tr("写しで試しています…"), this);
  told->setObjectName(QStringLiteral("memberResultsFixesText"));
  told->setWordWrap(true);
  fixes_->addWidget(told);
  auto snapshot = std::make_shared<doc::Modeler>();
  snapshot->copyFrom(window_->modeler());
  cancel_ = std::make_shared<std::atomic<bool>>(false);
  percent_ = std::make_shared<std::atomic<int>>(0);
  trialSequence_ = sequence_;
  trial_ = std::async(std::launch::async, [snapshot, known = results_, member = chosen_, askedSection, walls, cancel = cancel_, percent = percent_] {
    Trial out;
    try {
      const auto step = [&](int done, const std::string&) {
        *percent = done;
        if (*cancel) throw std::runtime_error("やめました");
      };
      out.found = walls ? construction::wallPlan(*snapshot, json::object(), step) : construction::memberFixes(*snapshot, member, 3, step, &known, known.group, askedSection);
    } catch (const std::exception& e) {
      out.failed = QString::fromUtf8(e.what());
    } catch (...) {
      out.failed = tr("計算が止まりました");
    }
    return out;
  });
  poll_->start();
}

// Lane structwalk1: the page is longer than its frame: what was asked for came under its lower edge, and the comparison over its upper one.
void MemberResultsView::bringIntoView(const QString& top, const QString& bottom) {
  QTimer::singleShot(0, this, [this, top, bottom] {
    if (layout()) layout()->activate();
    QScrollArea* page = nullptr;
    for (QWidget* w = parentWidget(); w && !page; w = w->parentWidget()) page = qobject_cast<QScrollArea*>(w);
    if (!page) return;
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    for (const QString& name : {bottom, top})  // (the top last: where there is no room for both, it is read from there)
      if (auto* w = name.isEmpty() ? nullptr : findChild<QWidget*>(name); w && w->isVisible()) page->ensureWidgetVisible(w, 0, 6);
  });
}

void MemberResultsView::showFixes(const json& res) {
  clearFixes();
  const json proposals = res.value("proposals", json::array()), none = res.value("not_proposed", json::array());
  QStringList why;
  for (const auto& n : none) why << q(n.value("why", std::string()));
  const bool steps = !proposals.empty() && std::all_of(proposals.begin(), proposals.end(), [](const auto& p) { return p.value("partial", false); });  // lane structwalk1
  const bool walls = res.value("plan", std::string()) == "walls";  // lane structfig1
  if (steps && !walls) why.clear();  // (what the others came to: the nearest is the one shown)
  auto* told = new QLabel((proposals.empty() ? tr("足りるようになる案が見つかりませんでした。")
                           : steps && walls  ? tr("間取りを変えずに足せる所を使い切った案です。それでも足りない通りが残ります。写しで計算した結果で、「入れる」を押すまでモデルは変わりません。")
                           : walls           ? tr("写しにまとめて入れて、全部を計算した結果です。「入れる」を押すまでモデルは変わりません。入れた後も「戻す」1 回で取り消せます。")
                           : steps           ? tr("1 つで足りる案はありません。いちばん近づく案です。入れてから、もう一度直し案を出すと、次の 1 つが出ます（前と後を見て「戻す」1 回で取り消せます）。")
                                             : tr("写しで計算した結果です。入れた後も、前と後を見て「戻す」1 回で取り消せます。")) +
                              (why.isEmpty() ? QString() : QStringLiteral("\n") + why.join(QStringLiteral("\n"))),
                          this);
  told->setObjectName(QStringLiteral("memberResultsFixesText"));
  told->setWordWrap(true);
  fixes_->addWidget(told);
  int n = 0;
  for (const auto& p : proposals) {
    const json e = p.at("effect");
    const auto number = [&](const char* key) { return e.at(key).is_number() ? QString::number(e.at(key).get<double>(), 'f', 2) : QStringLiteral("—"); };
    const std::string after = e.at("status_after");
    // The numbers on the button, the words under it: a long title ran out of the panel, and the numbers with it.
    auto* title = new QLabel(QStringLiteral("<b>") + q(p.at("title").get<std::string>()).toHtmlEscaped() + QStringLiteral("</b>"), this);
    title->setWordWrap(true);
    title->setTextFormat(Qt::RichText);
    const bool mends = e.value("mends", true);
    QStringList also;
    if (const json changes = e.value("changes", json::object()); changes.is_object()) {
      const json counts = changes.value("counts", json::object());
      for (const auto& [kind, count] : counts.items()) also << tr("%1 %2").arg(q(doc::memberChangeWord(kind))).arg(count.get<int>());
    }
    if (!also.isEmpty()) title->setText(title->text() + QStringLiteral("<br><small>") + tr("建物全体で：%1").arg(also.join(tr("・"))).toHtmlEscaped() + QStringLiteral("</small>"));
    if (e.contains("why_not")) title->setText(title->text() + QStringLiteral("<br>") + span("over", person(e.at("why_not").get<std::string>()).toHtmlEscaped()));
    else if (after == "not_evaluated") title->setText(title->text() + QStringLiteral("<br>") + span("not_evaluated", tr("？ 超える所は無くなります。別の入力を待っているので、答えは「未評価」です（以内とは言えません）")));  // lane structwalk1
    fixes_->addWidget(title);
    if (p.contains("plan")) fixes_->addWidget(planCard(p.at("plan"), e));
    if (const QString note = walls ? q(p.value("note", std::string())) : QString(); !note.isEmpty()) {
      auto* said = new QLabel(note, this);
      said->setWordWrap(true);
      fixes_->addWidget(said);
    }
    const bool clears = mends || (after == "not_evaluated" && !e.contains("why_not")), step = p.value("partial", false);
    auto* button = new QPushButton(tr("%1　検定比 %2 → %3 %4").arg(clears ? tr("入れる") : walls ? tr("それでも入れる") : step ? tr("1 つ近づける") : tr("それでも入れる"), number("ratio_before"), number("ratio_after"), q(doc::memberStatusMark(after)) + q(doc::memberStatusWord(after))), this);
    button->setObjectName(QStringLiteral("memberResultsFix_%1").arg(++n));
    QString asks;
    for (const auto& t : e.value("asks_after", json::array())) asks += tr("\n入れた後に要る事：%1").arg(q(t.get<std::string>()));
    button->setToolTip(tr("%1\n足りない%2 %3 → %4 %5").arg(q(e.at("says_after").get<std::string>()), tr(spokenOf(group_).name)).arg(e.at("over_before").get<int>()).arg(e.at("over_after").get<int>()).arg(tr(spokenOf(group_).counted).section(QStringLiteral("の"), 0, 0)) + asks);
    connect(button, &QPushButton::clicked, this, [this, p] { QTimer::singleShot(0, this, [this, p] { put(p); }); });  // (the button goes away with the list)
    fixes_->addWidget(button, 0, Qt::AlignLeft);
  }
  // Nothing to put in by itself: the screen where it is changed by hand.
  if (!proposals.empty() && !steps) return;
  QStringList doors;
  // Lane structwalk1: a wall over by its line is mended by more walls, and its chapter's window has none to give.
  const auto* chosen = chosen_.empty() ? nullptr : results_.find(chosen_);
  if (chosen && chosen->group == "wall" && std::any_of(chosen->findings.begin(), chosen->findings.end(), [](const auto& f) { return f.status == "over" && f.chapter == "wall_lines"; })) {
    doors << doorOf("wall_lines");
    auto* walls = new QPushButton(tr("自分で耐力壁を足す..."), this);
    walls->setObjectName(QStringLiteral("memberResultsFixWalls"));
    walls->setToolTip(tr("同じ階・同じ向きの壁を選んだ状態で、耐力壁を入れる窓を開きます"));
    connect(walls, &QPushButton::clicked, this, [this] { QTimer::singleShot(0, this, &MemberResultsView::toWallsWindow); });
    fixes_->addWidget(walls, 0, Qt::AlignLeft);
  }
  if (chosen && chosen->group == "wall" && std::any_of(chosen->findings.begin(), chosen->findings.end(), [](const auto& f) { return f.status == "over" && f.chapter == "joints"; })) {
    doors << doorOf("joints");
    auto* columns = new QPushButton(tr("端の柱を見る"), this);
    columns->setObjectName(QStringLiteral("memberResultsFixColumns"));
    columns->setToolTip(tr("引抜きは柱の頁で直します。金物を上げる案もそこで出ます"));
    connect(columns, &QPushButton::clicked, this, [this] { QTimer::singleShot(0, this, [this] { toTheWorstOf("column"); }); });
    fixes_->addWidget(columns, 0, Qt::AlignLeft);
  }
  for (const auto& n : none) {
    const std::string chapter = n.value("chapter", std::string());
    const QString door = doorOf(chapter);
    if (door.isEmpty() || doors.contains(door)) continue;
    doors << door;
    auto* button = new QPushButton(tr("「%1」を開く...").arg(q(doc::structuralChapterTitle(chapter))), this);
    button->setObjectName(QStringLiteral("memberResultsFixDoor_%1").arg(doors.size()));
    connect(button, &QPushButton::clicked, this, [this, door] {
      if (auto* a = window_->findChild<QAction*>(door)) a->trigger();
    });
    fixes_->addWidget(button, 0, Qt::AlignLeft);
  }
}

// Lane structfig1: the plan on one page: each line before and after with what is put in there, then the 偏心, the pull and the foundation.
QWidget* MemberResultsView::planCard(const json& plan, const json& effect) {
  auto* card = new QWidget(this);
  auto* in = new QVBoxLayout(card);
  in->setContentsMargins(0, 0, 0, 0);
  const auto number = [](const json& v) { return v.is_number() ? QString::number(v.get<double>(), 'f', 2) : QStringLiteral("—"); };
  const auto mark = [](const std::string& status) { return q(doc::memberStatusMark(status)); };
  auto* table = new QTableWidget(0, 4, card);
  table->setObjectName(QStringLiteral("memberResultsPlanTable"));
  table->setHorizontalHeaderLabels({tr("通り"), tr("今"), tr("入れた後"), tr("入れる物")});
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionMode(QAbstractItemView::NoSelection);
  table->setWordWrap(true);
  table->verticalHeader()->hide();
  table->horizontalHeader()->setStretchLastSection(true);
  for (const auto& l : plan.at("lines")) {
    QStringList what, where;
    for (const auto& w : plan.at("walls")) {
      if (w.at("storey") != l.at("storey") || w.at("line") != l.at("line")) continue;
      QStringList places;
      for (const auto& p : w.at("places")) places << q(p.get<std::string>());
      const bool raise = w.at("act") == "raise";
      what << (raise ? tr("倍率を上げる %1 枚") : tr("足す %1 枚")).arg(w.at("count").get<int>());  // (the kind and the places are under the table: there they have room)
      where << (raise ? tr("倍率を上げる：耐力壁 %1（今は %2）").arg(places.join(tr("・")), q(w.value("was", std::string()))) : tr("足す：%1").arg(places.join(tr("・"))));
    }
    const int r = table->rowCount();
    table->insertRow(r);
    const std::string before = l.at("ratio_before").is_number() && l.at("ratio_before").get<double>() > 1 ? "over" : "within", after = l.at("status_after");
    const QStringList cells = {tr("%1階 %2").arg(l.at("storey").get<int>()).arg(q(l.at("line").get<std::string>())), (l.at("ratio_before").is_number() ? mark(before) + QStringLiteral(" ") : QString()) + number(l.at("ratio_before")),
                               mark(after) + QStringLiteral(" ") + number(l.at("ratio_after")), what.isEmpty() ? QStringLiteral("—") : what.join(QStringLiteral("\n"))};
    for (int c = 0; c < cells.size(); ++c) {
      auto* item = new QTableWidgetItem(cells[c]);
      item->setToolTip(where.join(QStringLiteral("\n")));
      table->setItem(r, c, item);
    }
  }
  fitColumnsToContents(table);
  table->resizeRowsToContents();
  int height = table->horizontalHeader()->sizeHint().height() + 2 * table->frameWidth();
  for (int r = 0; r < std::min(table->rowCount(), 8); ++r) height += table->rowHeight(r);
  table->setFixedHeight(height + 2);
  in->addWidget(table);
  QStringList said, twist;
  for (const auto& w : plan.at("walls")) {
    QStringList places;
    for (const auto& p : w.at("places")) places << q(p.get<std::string>());
    const QString line = tr("%1階 %2").arg(w.at("storey").get<int>()).arg(q(w.at("line").get<std::string>())), kind = q(w.at("kind_name").get<std::string>());
    said << (w.at("act") == "raise" ? tr("%1：倍率を上げる（%2 を張る）：耐力壁 %3") : tr("%1：足す（%2）：%3")).arg(line, kind, places.join(tr("・")));
  }
  for (const auto& e : plan.at("eccentricity"))
    if (e.at("before").is_number()) twist << tr("%1階 %2 %3 → %4").arg(e.at("storey").get<int>()).arg(q(e.at("direction").get<std::string>()), number(e.at("before")), number(e.at("after")));
  if (!twist.isEmpty()) said << tr("偏心率：%1").arg(twist.join(tr("・")));
  for (const auto& c : plan.at("checks")) said << tr("%1：検定比 %2 → %3、超える数 %4 → %5").arg(q(c.at("what").get<std::string>()), number(c.at("ratio_before")), number(c.at("ratio_after"))).arg(c.at("over_before").get<int>()).arg(c.at("over_after").get<int>());
  if (!plan.at("joints").empty()) {
    std::map<std::string, int> marks;
    for (const auto& j : plan.at("joints")) ++marks[j.at("was").get<std::string>() + " → " + j.at("mark").get<std::string>()];
    QStringList all;
    for (const auto& [m, n] : marks) all << tr("%1 %2 か所").arg(q(m)).arg(n);
    said << tr("一緒に上げる金物：%1").arg(all.join(tr("・")));
  }
  const int fresh = plan.value("newly_over_count", 0);
  for (const auto& f : plan.at("newly_over")) said << tr("新しく超える：%1").arg(person(f.get<std::string>()));
  if (const int more = fresh - static_cast<int>(plan.at("newly_over").size()); more > 0) said << tr("新しく超える物は、ほかに %1").arg(more);
  for (const auto& t : effect.value("asks_after", json::array())) said << tr("入れた後に要る事：%1").arg(person(t.get<std::string>()));
  auto* words = new QLabel(said.join(QStringLiteral("\n")), card);
  words->setObjectName(QStringLiteral("memberResultsPlanText"));
  words->setWordWrap(true);
  in->addWidget(words);
  return card;
}

void MemberResultsView::put(const json& proposal) {
  if (sequence_ < 0 || trialSequence_ != static_cast<long long>(window_->modeler().document().modelStamp())) return;  // the model went on: the proposal is an old one
  QString failed;
  Put was;
  was.title = proposal.at("title").get<std::string>(), was.worked = worked_, was.known = known_;
  before_.clear();  // (what is told after it is of this alone)
  QApplication::setOverrideCursor(Qt::WaitCursor);
  try {
    construction::putMemberFix(window_->modeler(), proposal);
  } catch (const std::exception& e) {
    failed = QString::fromUtf8(e.what());
  }
  QApplication::restoreOverrideCursor();
  if (!failed.isEmpty()) {
    card_->setText(failed.toHtmlEscaped());
    return;
  }
  was.sequence = static_cast<long long>(window_->modeler().document().modelStamp());
  put_ = std::move(was);
  told();
  window_->setStatus(tr("%1 を入れました。計算し直しています（Ctrl+Z 1 回で戻せます）").arg(q(proposal.at("title").get<std::string>())));
}

void MemberResultsView::openAsk(const std::string& text, const std::string& chapter, const std::vector<doc::ObjectId>& members) {
  // Lane structux1: every member that waits for it, of every group. What is to be put right in the model is where a chapter said it of, not the whole house
  // that waits for that.
  std::vector<doc::ObjectId> all = members, own;
  const auto put = [](std::vector<doc::ObjectId>& to, const std::vector<doc::ObjectId>& from) {
    for (const auto& id : from)
      if (std::find(to.begin(), to.end(), id) == to.end()) to.push_back(id);
  };
  for (const auto& step : steps_.steps)
    for (const auto& t : step.texts)
      if (t.text == text) put(all, t.members), put(own, t.own);
  if (const std::string step = doc::structuralStepOf(text, chapter); step == "model" || step == "beyond") {
    if (own.empty())  // (said of a wall by its name alone)
      if (const auto walls = known_.find("wall"); walls != known_.end())
        for (const auto& m : walls->second.members)
          if (const std::string name = m.name.substr(m.name.rfind(' ') + 1); text.find("壁「" + name + "」") != std::string::npos || text.find("壁 " + name + "：") != std::string::npos) put(own, {m.id});
    if (!own.empty()) all = own;
  }
  std::vector<doc::ObjectId> objects;  // (a wall's and a foundation part's own objects)
  for (const auto& id : all) {
    const doc::MemberResult* m = nullptr;
    for (const auto& [group, results] : known_)
      if (!m) m = results.find(id);
    put(objects, m && !m->ids.empty() ? m->ids : std::vector<doc::ObjectId>{id});
  }
  QString words = q(text);
  for (const auto& step : steps_.steps)  // (what the window is for, where the chapter's words name another way in)
    if ((step.id == "bearing_walls" || step.id == "foundation_shape") && step.id == doc::structuralStepOf(text, chapter)) words = q(step.title + "。" + step.how);
  // Lane structwalk1: what else this window is asked for, a field once; and whether it is in when the window is shut.
  const StructuralDoor door = structuralDoorOf(text, chapter);
  std::vector<StructuralAsk> also;
  Asked now{{}, {{text, door.field}}, static_cast<long long>(window_->modeler().document().modelStamp())};
  for (const auto& step : steps_.steps) {
    if (step.kind != "input") continue;
    for (const auto& t : step.texts) {
      if (t.text == text) now.title = step.title;
      const StructuralDoor other = structuralDoorOf(t.text, t.chapter);
      if (t.text == text || other.field.isEmpty() || !sameStructuralWindow(door, other)) continue;
      now.texts.emplace_back(t.text, other.field);
      if (other.field != door.field && std::none_of(also.begin(), also.end(), [&](const auto& a) { return a.field == other.field; })) also.push_back({q(t.text), other.field});
    }
  }
  asked_ = {};
  given_->hide();
  const QString why = openStructuralDoor(window_, door, words, objects, also);
  if (why.isEmpty() && !door.members) asked_ = now, asked();
  refused_->setText(why.isEmpty() ? QString() : tr("まだ開けません：%1").arg(why));
  refused_->setVisible(!why.isEmpty());
}

// Lane structwalk1: a window shut without its 「保存」, or a value refused, looked the same as one that was taken.
void MemberResultsView::asked() {
  if (asked_.texts.empty()) return;
  const auto now = static_cast<long long>(window_->modeler().document().modelStamp());
  const auto tell = [&](const QString& text, const std::string& status) {
    given_->setText(span(status, text));
    given_->show();
  };
  if (now == asked_.sequence) return tell(tr("？ まだ入っていません：%1（窓の中の「保存」「反映」を押すと入ります）").arg(q(asked_.title).toHtmlEscaped()), "not_evaluated");
  if (known_.size() != doc::memberResultGroups().size() || !worked_ || worked_->sequence != now) return given_->hide();  // being worked out
  // By the fields of the window: one field answers many of them (each material of the weights has its own line in the list).
  std::set<QString> all, left;
  QString still;
  for (const auto& [text, field] : asked_.texts) {
    all.insert(field);
    const bool asks = std::any_of(steps_.steps.begin(), steps_.steps.end(), [&, &text = text](const auto& s) { return std::any_of(s.texts.begin(), s.texts.end(), [&](const auto& t) { return t.text == text; }); });
    if (asks && left.insert(field).second && still.isEmpty()) still = withoutAiWords(q(text));
  }
  const QString title = q(asked_.title).toHtmlEscaped();
  asked_ = {};
  if (left.empty()) tell(tr("○ 入りました：%1").arg(title) + (all.size() > 1 ? tr("（この窓の %1 か所）").arg(all.size()) : QString()), "within");
  else tell(tr("？ %1 まだ残っています（この窓であと %2 か所）：%3").arg(left.size() < all.size() ? tr("入った物もありますが、") : QString()).arg(left.size()).arg((still.size() > 70 ? still.left(69) + QStringLiteral("…") : still).toHtmlEscaped()).simplified(), "not_evaluated");
}

std::string MemberResultsView::wallLineOf(const doc::MemberResult& m) const {
  if (m.group != "wall" || m.findings.empty() || m.findings.front().chapter != "wall_lines" || m.status != "over") return {};
  return m.storey + " " + m.place.substr(0, m.place.find(' '));
}

void MemberResultsView::hideRows() {
  const bool changedOnly = changedOnly_->isChecked() && !changes().empty();
  std::map<std::string, std::vector<int>> lines;  // the rows of a line that are shown, the first of them (the worst) first
  for (int r = 0; r < static_cast<int>(rows_.size()); ++r) {
    const auto& m = results_.members[static_cast<std::size_t>(rows_[static_cast<std::size_t>(r)].member)];
    const bool hidden = changedOnly && !changeOf(m) && m.id != chosen_;
    table_->setRowHidden(r, hidden);
    if (const std::string line = wallLineOf(m); !hidden && !line.empty()) lines[line].push_back(r);
  }
  const bool some = std::any_of(lines.begin(), lines.end(), [](const auto& l) { return l.second.size() > 1; });
  oneALine_->setVisible(some);
  for (const auto& [line, rows] : lines) {
    auto* name = table_->item(rows.front(), 2);
    if (!name || rows.size() < 2) continue;
    const QString own = name->toolTip();
    const bool one = oneALine_->isChecked();
    name->setText(one ? own + tr("（同じ通りの壁 ほか %1 枚）").arg(rows.size() - 1) : own);
    for (std::size_t k = 1; one && k < rows.size(); ++k)
      if (results_.members[static_cast<std::size_t>(rows_[static_cast<std::size_t>(rows[k])].member)].id != chosen_) table_->setRowHidden(rows[k], true);
  }
  if (some) oneALine_->setText(tr("同じ通りは 1 行に（%1 枚＝%2 本の通り）").arg(std::accumulate(lines.begin(), lines.end(), 0, [](int n, const auto& l) { return n + static_cast<int>(l.second.size()); })).arg(lines.size()));
}

void MemberResultsView::toWallsWindow() {
  const auto* m = chosen_.empty() ? nullptr : results_.find(chosen_);
  auto* action = window_->findChild<QAction*>(QStringLiteral("bearingWallAction"));
  if (!m || !action) return;
  const auto& d = window_->modeler().document();
  const auto boxOf = [&](const doc::ObjectId& id) {
    Bnd_Box box;
    if (const doc::Object* o = d.find(id); o && !o->shape.IsNull()) BRepBndLib::Add(d.worldShape(*o), box);
    return box;
  };
  Bnd_Box at;
  for (const auto& id : m->ids) at.Add(boxOf(id));
  if (at.IsVoid()) return action->trigger();
  const double middle = (at.CornerMin().Z() + at.CornerMax().Z()) / 2;
  const bool alongX = m->place.find("・X ") != std::string::npos;
  std::vector<doc::ObjectId> walls;
  for (const auto& o : d.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall") continue;
    const Bnd_Box box = boxOf(o.id);
    if (box.IsVoid() || middle < box.CornerMin().Z() || middle > box.CornerMax().Z()) continue;
    if ((box.CornerMax().X() - box.CornerMin().X() >= box.CornerMax().Y() - box.CornerMin().Y()) == alongX) walls.push_back(o.id);
  }
  const QScopedValueRollback<bool> moving(moving_, true);  // (the card stays on the wall it was about)
  if (!walls.empty()) window_->setSelection(walls);
  action->trigger();
}

// A column and a wall stand on the floor or go through it; a beam, a 土台 and a 基礎 have their top at it.
bool MemberResultsView::inPlan(const doc::MemberResult& m) const {
  const auto& d = window_->modeler().document();
  Bnd_Box box;
  for (const auto& id : m.ids)
    if (const doc::Object* o = d.find(id)) box.Add(d.worldBounds(*o));
  if (!planAt_ || box.IsVoid()) return false;
  const double low = box.CornerMin().Z(), high = box.CornerMax().Z(), middle = *planAt_ + 1000;
  if (m.group == "column" || m.group == "wall") return low < middle && high > middle;
  return std::abs(high - *planAt_) < 600;
}

void MemberResultsView::seePlan(bool on) {
  const auto* m = chosen_.empty() ? nullptr : results_.find(chosen_);
  if (!on || !m || !viewport_) {
    planAt_.reset();
    plan_->setChecked(false);
    if (viewport_) viewport_->unlockView();
    return draw();
  }
  const auto& d = window_->modeler().document();
  Bnd_Box at;
  std::vector<doc::ObjectId> ids = m->ids, storey;
  for (const auto& id : ids)
    if (const doc::Object* o = d.find(id); o && !o->shape.IsNull()) BRepBndLib::Add(d.worldShape(*o), at);
  if (at.IsVoid()) return plan_->setChecked(false);
  // The floor it is drawn on: a beam's and the 基礎's top, a column's and a wall's foot.
  const double z = m->group == "beam" || m->group == "foundation" ? at.CornerMax().Z() : at.CornerMin().Z();
  double elevation = z;
  QString name = q(m->storey);
  double off = 1e300;
  for (const auto& l : window_->modeler().levels())
    if (std::abs(l.elevation - z) < off) off = std::abs(l.elevation - z), elevation = l.elevation, name = q(l.name);
  const std::string chosen = chosen_;
  {
    const QScopedValueRollback<bool> moving(moving_, true);
    window_->showFloorPlan(elevation, name);
  }
  planAt_ = elevation;
  plan_->setChecked(true);
  for (const auto& o : results_.members)
    if (o.id == chosen || inPlan(o)) storey.insert(storey.end(), o.ids.begin(), o.ids.end());
  viewport_->fitObjects(storey);
  draw();
}

std::vector<doc::MemberChange> MemberResultsView::changes() const {
  std::vector<doc::MemberChange> out;
  for (const auto& g : doc::memberResultGroups())
    if (const auto it = changes_.find(g.id); it != changes_.end()) out.insert(out.end(), it->second.begin(), it->second.end());
  return out;
}

const doc::MemberChange* MemberResultsView::changeOf(const doc::MemberResult& m) const {  // nullptr: as it was, or new
  const auto it = changes_.find(m.group);
  if (it == changes_.end()) return nullptr;
  for (const auto& c : it->second)
    if (c.before && c.after && c.after->id == m.id) return &c;
  return nullptr;
}

QString MemberResultsView::labelFor(const doc::MemberResult& m) const {
  QString text = labelOf(m);
  if (const auto* c = changeOf(m); c && !stillOpen(*c) && stepsPage_->isHidden()) text += tr("（前 %1）").arg(stateOf(*c->before));
  if (m.id == chosen_ && m.status == "over" && !m.findings.empty()) text += QStringLiteral("  ") + whatOf(m.findings.front());  // what, and under which load (no full-width space: it left a stray figure beside the plate)
  return text;
}

void MemberResultsView::keep() {
  put_ = {};
  changes_.clear();
  before_.clear();
  changedOnly_->setChecked(false);
  populate();
}

void MemberResultsView::takeBack() {
  const auto now = [this] { return static_cast<long long>(window_->modeler().document().modelStamp()); };
  if (put_.sequence != now()) return;
  Put was = std::move(put_);
  put_ = {};
  {
    const QScopedValueRollback<bool> putting(putting_, true);
    if (auto* undo = window_->findChild<QAction*>(QStringLiteral("undoAction"))) undo->trigger();
    else window_->modeler().undo();
  }
  later_->stop();
  worked_ = was.worked, worked_->sequence = now(), known_ = was.known;  // the model of then: nothing to work out again
  before_.clear(), changes_.clear(), states_.clear();
  for (const auto& [group, results] : known_) states_[group] = doc::memberStates(worked_->copy.document(), results);
  changedOnly_->setChecked(false);
  results_ = {}, sequence_ = -1;
  if (const auto it = known_.find(group_); it != known_.end()) results_ = it->second, sequence_ = now();
  populate();
  if (active_ && known_.size() < doc::memberResultGroups().size()) later_->start();
  window_->setStatus(tr("%1 を取り消しました").arg(q(was.title)));
}

void MemberResultsView::showSteps() {
  for (auto* b : groups_->buttons()) b->setChecked(b->objectName() == QStringLiteral("memberResultsGroup_steps"));
  body_->hide();
  stepsPage_->show();
  showStep(stepsTable_->currentRow());
  bringStep();
}

// The step in hand in the middle of the list, with the done ones above it: once the rows have their heights.
void MemberResultsView::bringStep() {
  shownStep_ = step_;
  QTimer::singleShot(0, stepsTable_, [this] {
    stepsTable_->resizeRowsToContents();
    if (auto* now = stepsTable_->currentItem()) stepsTable_->scrollToItem(now, QAbstractItemView::PositionAtCenter);
  });
}

// The one thing to do next: the next input; with none left, the worst of what is over; then what no input fills.
void MemberResultsView::next() {
  if (steps_.within + steps_.over + steps_.open == 0) return begin(makingAction());
  const doc::StructuralStep* step = steps_.next();
  if (step && step->kind == "input") {
    const auto ask = step->texts.front();
    step_ = step->id;
    told();
    return openAsk(ask.text, ask.chapter, ask.members);
  }
  if (!step && !steps_.over) return report_->click();
  if (worst("over").second < 0) {
    if (step) step_ = step->id;
    told();
    return showSteps();
  }
  toTheWorst();
}

std::pair<std::string, int> MemberResultsView::worst(const std::string& status) const {
  std::pair<std::string, int> at{std::string(), -1};
  double most = 0;
  for (const auto& [group, results] : known_)
    for (std::size_t i = 0; i < results.members.size(); ++i)
      if (const auto& m = results.members[i]; m.status == status && m.ratio.value_or(status == "over" ? 1 : 0) > most) at = {group, static_cast<int>(i)}, most = m.ratio.value_or(1);
  return at;
}

// Lane structwalk1: the column of `group` at this member that is over (the 引抜き of a wall is at the feet of its end columns); none there: the worst.
void MemberResultsView::toTheWorstOf(const std::string& group) {
  const auto it = known_.find(group);
  if (it == known_.end()) return showGroup(group);
  const auto& d = window_->modeler().document();
  Bnd_Box here;
  if (const auto* m = chosen_.empty() ? nullptr : results_.find(chosen_))
    for (const auto& id : m->ids)
      if (const doc::Object* o = d.find(id)) here.Add(d.worldBounds(*o));
  int found = -1;
  std::pair<bool, double> best{false, -1};
  for (std::size_t i = 0; i < it->second.members.size(); ++i) {
    const auto& m = it->second.members[i];
    if (m.status != "over") continue;
    Bnd_Box its;
    for (const auto& id : m.ids)
      if (const doc::Object* o = d.find(id)) its.Add(d.worldBounds(*o));
    const std::pair<bool, double> one{!here.IsVoid() && !its.IsVoid() && !here.IsOut(its), m.ratio.value_or(0)};
    if (one > best) best = one, found = static_cast<int>(i);
  }
  const std::string id = found < 0 ? std::string() : it->second.members[static_cast<std::size_t>(found)].id;
  showGroup(group);
  for (std::size_t i = 0; i < results_.members.size(); ++i)
    if (!id.empty() && results_.members[i].id == id) return goTo(rowOf(static_cast<int>(i)));
}

void MemberResultsView::toTheWorst() {
  auto at = worst("over");
  if (at.second < 0) at = worst("within");
  if (at.second < 0) return;
  showGroup(at.first);
  goTo(rowOf(at.second));
}

QString MemberResultsView::makingAction() const {
  for (const auto& o : window_->modeler().document().objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "wall") return QStringLiteral("wallFrameAction");
  return QStringLiteral("timberFrameAction");
}

void MemberResultsView::begin(const QString& action) {
  if (auto* a = window_->findChild<QAction*>(action)) a->trigger();
}

void MemberResultsView::told() {
  const bool whole = known_.size() == doc::memberResultGroups().size() && worked_ && worked_->sequence == static_cast<long long>(window_->modeler().document().modelStamp());
  std::vector<doc::MemberResults> all;
  for (const auto& g : doc::memberResultGroups()) {
    const auto it = known_.find(g.id);
    if (auto* button = findChild<QPushButton*>(QStringLiteral("memberResultsGroup_") + q(g.id)))
      button->setText(tr(spokenOf(g.id).name) + (it == known_.end() ? QString() : it->second.over ? QStringLiteral(" ×%1").arg(it->second.over) : it->second.open ? QStringLiteral(" ？%1").arg(it->second.open)
                                                                                   : it->second.members.empty() ? QString() : QStringLiteral(" ○")));
    if (it != known_.end()) all.push_back(it->second);
  }
  if (!all.empty()) steps_ = doc::structuralSteps(all);  // (the last answer stays while the next is worked out)
  const doc::StructuralStep* nextStep = steps_.next();
  const auto count = [](const char* status, int n) {
    const QString text = q(doc::memberStatusMark(status)) + QStringLiteral(" ") + q(doc::memberStatusWord(status)) + QStringLiteral(" %1").arg(n);
    return n ? span(status, text) : text;
  };
  if (!whole) {
    road_->setText(failedGroup_.empty() ? tr("全体：計算中…（%1／%2）").arg(known_.size()).arg(doc::memberResultGroups().size()) : tr("全体：%1を計算できませんでした").arg(tr(spokenOf(failedGroup_).name)));
  } else {
    QString then;
    if (steps_.within + steps_.over + steps_.open == 0) then = tr("調べる部材がまだありません。まず <b>柱・梁・土台の骨組み</b> を作ります");
    else if (nextStep && nextStep->kind == "input") then = tr("入れる物：あと %1 つ。次は <b>%2</b>").arg(steps_.todo).arg(q(nextStep->title).toHtmlEscaped());
    else if (steps_.over) then = tr("入れる物は終わりです。次は <b>超える部材を直す</b>（悪い順）");
    else if (steps_.open) then = tr("入れる物は終わりです。残りの ？ は、モデルの形か、このアプリがまだ計算しない所です");
    else then = tr("調べた所はどれも以内です（参考値。合格の判定ではありません）。次は <b>計算書を出す</b>");
    road_->setText(tr("全体：") + count("over", steps_.over) + QStringLiteral("　") + count("not_evaluated", steps_.open) + QStringLiteral("　") + count("within", steps_.within) + QStringLiteral("<br>") + then);
  }
  const bool input = nextStep && nextStep->kind == "input";
  const bool nobody = steps_.within + steps_.over + steps_.open == 0;
  roadDoor_->setText(nobody ? (makingAction() == QStringLiteral("wallFrameAction") ? tr("壁から架構を作る") : tr("架構を作る...")) : input ? tr("入れる...") : steps_.over ? tr("悪い所へ") : nextStep ? tr("残りを見る") : tr("計算書を開く..."));
  roadDoor_->setVisible(whole);
  asked();
  worst_->setText(steps_.over ? tr("悪い所へ") : tr("余裕の少ない所へ"));
  worst_->setVisible(whole && (steps_.over ? input : worst("within").second >= 0));
  if (auto* button = findChild<QPushButton*>(QStringLiteral("memberResultsGroup_steps"))) button->setText(steps_.todo ? tr("入れる順（あと %1）").arg(steps_.todo) : tr("入れる順"));

  // 「入れる順」
  {
    const QScopedValueRollback<bool> moving(moving_, true);
    shownSteps_.clear();
    for (int i = 0; i < static_cast<int>(steps_.steps.size()); ++i) {
      const auto& one = steps_.steps[static_cast<std::size_t>(i)];
      if (!one.texts.empty() || (one.kind == "input" && one.id != "others" && one.id != "route")) shownSteps_.push_back(i);
    }
    if (!picked_ || step_.empty() || std::none_of(steps_.steps.begin(), steps_.steps.end(), [&](const auto& one) { return one.id == step_ && one.state == "todo"; })) step_ = nextStep ? nextStep->id : std::string(), picked_ = false;
    stepsTable_->setRowCount(static_cast<int>(shownSteps_.size()));
    int number = 0, chosen = -1;
    for (int r = 0; r < stepsTable_->rowCount(); ++r) {
      const auto& one = steps_.steps[static_cast<std::size_t>(shownSteps_[static_cast<std::size_t>(r)])];
      const bool todo = one.state == "todo";
      QStringList waits;
      for (const auto& g : doc::memberResultGroups())
        if (const auto it = one.waiting.find(g.id); it != one.waiting.end()) waits << tr("%1 %2").arg(tr(spokenOf(g.id).name)).arg(it->second);
      if (one.members > 0 && one.members == steps_.within + steps_.over + steps_.open) waits = QStringList{tr("全部 %1").arg(one.members)};  // (the title had no room beside the four numbers)
      const QStringList cells{one.kind != "input" ? QStringLiteral("—") : todo ? tr("□") : one.state == "done" ? QStringLiteral("✓") : QStringLiteral("・"),
                              (one.kind == "input" ? QStringLiteral("%1. ").arg(++number) : QString()) + q(one.title), waits.join(QStringLiteral("・"))};
      for (int c = 0; c < cells.size(); ++c) {
        auto* item = new QTableWidgetItem(cells[c]);
        item->setToolTip(one.state == "quiet" ? tr("今は聞かれていません。前の物が入ると、聞かれる事があります") : q(one.how));
        if (!todo) item->setForeground(meaningText(Meaning::Aside));
        if (c == 1 && todo && one.kind == "input") {
          QFont bold = item->font();
          bold.setBold(true);
          item->setFont(bold);
        }
        stepsTable_->setItem(r, c, item);
      }
      if (one.id == step_) chosen = r;
    }
    if (chosen >= 0) {
      stepsTable_->setCurrentCell(chosen, 1);
      if (step_ != shownStep_) bringStep();
    }
    else stepsTable_->setCurrentCell(-1, -1);
    showStep(chosen);
  }

  // What the last edit changed.
  const auto now = static_cast<long long>(window_->modeler().document().modelStamp());
  const bool mine = put_.sequence == now;
  const auto changed = changes();
  if (mine && std::exchange(broughtFor_, now) != now) bringIntoView(QStringLiteral("memberResultsCompare"), {});
  compare_->setVisible(mine || !changed.empty());
  takeBack_->setVisible(mine);
  keep_->setText(mine ? tr("このまま採る") : tr("分かった（印を消す）"));
  keep_->setEnabled(whole || !mine);
  changedOnly_->setVisible(!changed.empty());
  if (compare_->isHidden()) return;
  QString text = mine ? tr("<b>%1</b> を入れました。").arg(q(put_.title).toHtmlEscaped()) : tr("<b>前の計算から変わった部材 %1</b>").arg(changed.size());
  if (mine && !chosen_.empty())
    if (const auto* m = results_.find(chosen_))
      if (const auto* c = changeOf(*m)) text += QStringLiteral("<br>") + tr("この%1：%2 → %3").arg(tr(spokenOf(group_).name), span(c->before->status, changeOfText(*c->before)), span(c->after->status, changeOfText(*c->after)));
  std::vector<std::pair<std::string, int>> counts;  // in the order of the changes: the bad ones first
  int open = 0;
  for (const auto& c : changed) {
    if (stillOpen(c)) {
      ++open;
      continue;
    }
    const auto it = std::find_if(counts.begin(), counts.end(), [&](const auto& n) { return n.first == c.kind; });
    if (it == counts.end()) counts.push_back({c.kind, 1});
    else ++it->second;
  }
  QStringList parts;
  for (const auto& [kind, n] : counts) {
    const QString one = tr("%1 %2").arg(q(doc::memberChangeWord(kind))).arg(n);
    parts << (kind == "broken" ? span("over", one) : kind == "opened" ? span("not_evaluated", one) : kind == "mended" || kind == "evaluated" ? span("within", one) : one);
  }
  if (open) parts << tr("未評価のまま途中の比だけ動いた %1").arg(open);
  if (!parts.isEmpty()) text += QStringLiteral("<br>") + tr("建物全体：") + parts.join(QStringLiteral("・"));
  if (!whole) text += QStringLiteral("<br>") + tr("ほかの部材を計算し直しています…");
  else if (mine && parts.isEmpty()) text += QStringLiteral("<br>") + tr("検定比が変わった部材はありません");
  compareText_->setText(text);
}

void MemberResultsView::showStep(int row) {
  const bool some = row >= 0 && row < static_cast<int>(shownSteps_.size());
  stepDoor_->setVisible(false);
  if (!some) {
    step_.clear();
    stepText_->setText(steps_.steps.empty() ? tr("計算中…") : tr("入れる物は残っていません。"));
    if (!stepsPage_->isHidden()) draw();
    return;
  }
  const auto& one = steps_.steps[static_cast<std::size_t>(shownSteps_[static_cast<std::size_t>(row)])];
  step_ = one.id;
  // (a sentence of how to that a text under it says too: once, there)
  QStringList how;
  for (const QString& sentence : q(one.how).split(QStringLiteral("。"), Qt::SkipEmptyParts))
    if (std::none_of(one.texts.begin(), one.texts.end(), [&](const auto& t) { return q(t.text).contains(sentence.trimmed()); })) how << sentence;
  QString text = QStringLiteral("<b>") + q(one.title).toHtmlEscaped() + QStringLiteral("</b>") + (how.isEmpty() ? QString() : QStringLiteral("<br>") + (how.size() == q(one.how).split(QStringLiteral("。"), Qt::SkipEmptyParts).size() ? q(one.how) : how.join(QStringLiteral("。")) + QStringLiteral("。")).toHtmlEscaped());
  if (one.state == "done") text += QStringLiteral("<br>") + tr("✓ 今は、足りない物はありません。");
  if (one.state == "quiet") text += QStringLiteral("<br>") + tr("今は聞かれていません。前の物が入ると、聞かれる事があります。");
  int at = 0;
  for (const auto& t : one.texts) {
    if (at == 12) {
      text += QStringLiteral("<br>") + tr("・ほか %1 個").arg(one.texts.size() - 12);
      break;
    }
    text += QStringLiteral("<br>・") + person(t.text).toHtmlEscaped() + tr("（%1 本・か所）").arg(t.members.size());
    if (one.kind != "follows" && (one.kind != "beyond" || !t.own.empty()) && structuralDoorOf(t.text, t.chapter).opens()) text += QStringLiteral("　<a href=\"ask:%1\">%2</a>").arg(at).arg(one.kind == "model" || one.kind == "beyond" ? tr("3D で見る") : tr("この欄へ"));
    ++at;
  }
  stepText_->setText(text);
  stepDoor_->setText(one.kind == "model" || one.kind == "beyond" ? tr("その部材を 3D で見る") : one.id == "joint_marks" ? tr("その柱を選ぶ") : tr("この欄を開く..."));
  stepDoor_->setVisible(!one.texts.empty() && one.kind != "follows" && (one.kind != "beyond" || !one.texts.front().own.empty()) && structuralDoorOf(one.texts.front().text, one.texts.front().chapter).opens());
  if (!stepsPage_->isHidden()) draw();
}

void MemberResultsView::draw() {
  if (!viewport_) return;
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> shapes;
  std::vector<Viewport::DiagnosticLine> lines;
  plates_.clear();
  const auto& d = window_->modeler().document();
  const auto colourIn3D = [](const std::string& status) {
    const QColor c = colourOf(status);
    return Quantity_Color(c.redF(), c.greenF(), c.blueF(), Quantity_TOC_sRGB);
  };
  const auto rank = [](bool chosen, const std::string& status) { return chosen ? 3 : status == "over" ? 2 : status == "not_evaluated" ? 1 : 0; };
  const auto put = [&](const doc::MemberResult& m, bool always = true) {
    const Quantity_Color colour = colourIn3D(m.status);
    BRep_Builder builder;
    TopoDS_Compound whole;
    builder.MakeCompound(whole);
    Bnd_Box box;
    bool any = false;
    for (const auto& id : m.ids)
      if (const doc::Object* o = d.find(id); o && d.isVisible(id)) builder.Add(whole, d.worldShape(id)), box.Add(d.worldBounds(*o)), any = true;
    if (!any || box.IsVoid()) return;
    shapes.push_back({whole, colour});
    lines.push_back(lineOf(m.status));
    const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
    plates_.push_back({gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, hi.Z() + 60), labelFor(m), colour, rank(m.id == chosen_, m.status), m.ratio.value_or(0), always || m.status == "over"});
  };
  // Lane structfig1: a member of several parts, each in its own colour where it is. False: none of them has a place (the member is shown whole).
  const auto putParts = [&](const doc::MemberResult& m, const std::function<bool(const doc::MemberPart&)>& wanted) {
    if (std::none_of(m.ids.begin(), m.ids.end(), [&](const auto& id) { return d.find(id) && d.isVisible(id); })) return true;  // (put away: nothing of it)
    if (std::none_of(m.parts.begin(), m.parts.end(), [](const auto& p) { return !p.wide && !p.prisms.empty(); })) return false;
    const doc::MemberPart* greatest = nullptr;
    for (const auto& p : m.parts)
      if (!p.wide && p.ratio && (!greatest || *p.ratio > *greatest->ratio)) greatest = &p;
    for (const auto& p : m.parts) {
      const bool chosen = chosenPart(m) == &p;
      if ((!wanted(p) && !chosen) || (p.wide && p.status != "over" && !chosen)) continue;
      BRep_Builder builder;
      TopoDS_Compound whole;
      builder.MakeCompound(whole);
      Bnd_Box box;
      if (p.prisms.empty() && !p.wide) continue;  // (in the table)
      for (const auto& prism : p.prisms) {
        if (const TopoDS_Shape solid = solidOf(prism); !solid.IsNull()) builder.Add(whole, solid);
        for (const auto& at : prism.loops.front()) box.Add(gp_Pnt(at[0], at[1], prism.low)), box.Add(gp_Pnt(at[0], at[1], prism.high));
      }
      if (p.prisms.empty())  // of the whole: its own edges alone, the parts' colours under them
        for (const auto& id : m.ids)
          if (const doc::Object* o = d.find(id); o && d.isVisible(id)) {
            box.Add(d.worldBounds(*o));
            for (TopExp_Explorer e(d.worldShape(id), TopAbs_EDGE); e.More(); e.Next()) builder.Add(whole, e.Current());
          }
      if (box.IsVoid()) continue;
      const Quantity_Color colour = colourIn3D(p.status);
      shapes.push_back({whole, colour});
      lines.push_back(chosen ? Viewport::DiagnosticLine::Strong : lineOf(p.status));
      const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
      gp_Pnt at((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, hi.Z() + 60);
      if (p.prisms.size() == 1 && !holds(p.prisms.front(), at.X(), at.Y())) {  // (the middle of an L is not in it: the place inside nearest to it)
        double nearest = 1e300;
        for (int i = 1; i < 12; ++i)
          for (int k = 1; k < 12; ++k) {
            const double x = lo.X() + (hi.X() - lo.X()) * i / 12, y = lo.Y() + (hi.Y() - lo.Y()) * k / 12, away = std::hypot(x - (lo.X() + hi.X()) / 2, y - (lo.Y() + hi.Y()) / 2);
            if (away < nearest && holds(p.prisms.front(), x, y)) nearest = away, at.SetX(x), at.SetY(y);
          }
      }
      QString text = (p.wide ? tr("全体 ") : QString()) + wordsOf(p.status, p.ratio);
      if (chosen && p.status == "over")
        for (const auto& f : m.findings)
          if (f.part == static_cast<int>(&p - m.parts.data())) {
            text += QStringLiteral("  ") + whatOf(f);
            break;
          }
      plates_.push_back({at, text, colour, rank(chosen, p.status), p.ratio.value_or(0), chosen || p.status == "over" || &p == greatest});
    }
    return true;
  };
  if (active_ && colours_->isChecked() && !stepsPage_->isHidden()) {  // 「入れる順」: those that wait for the step in hand, of every group
    if (worked_ && worked_->sequence == static_cast<long long>(d.modelStamp()))
      for (const auto& one : steps_.steps)
        if (one.id == step_)
          for (const auto& [group, results] : known_)
            for (const auto& m : results.members)
              if (std::any_of(one.texts.begin(), one.texts.end(), [&](const auto& t) { return std::find(t.members.begin(), t.members.end(), m.id) != t.members.end(); })) {
                const auto waits = [&](const doc::MemberPart& p) { return std::any_of(one.texts.begin(), one.texts.end(), [&](const auto& t) { return std::find(p.missing.begin(), p.missing.end(), t.text) != p.missing.end(); }); };
                if (std::none_of(m.parts.begin(), m.parts.end(), waits) || !putParts(m, waits)) put(m);
              }
  } else if (active_ && colours_->isChecked() && sequence_ >= 0) {
    const bool changedOnly = changedOnly_->isChecked() && !changes().empty();
    for (const auto& m : results_.members) {
      if (planAt_ && m.id != chosen_ && !inPlan(m)) continue;  // lane structwalk1: as the 伏図: one storey
      if (m.status == "within" && !within_->isChecked() && m.id != chosen_) continue;
      if (changedOnly && !changeOf(m) && m.id != chosen_) continue;
      const bool parted = std::any_of(results_.members.begin(), results_.members.end(), [](const auto& o) { return !o.parts.empty(); });
      if (m.parts.empty() || !putParts(m, [&](const doc::MemberPart& p) { return p.status != "within" || within_->isChecked(); })) put(m, !parted);  // (beside parts there is no room for every number)
    }
  }
  // Lane structwalk1: a plan is cut 1100 over its floor: what stands higher is let down under the cut, where it is seen over the drawing.
  if (planAt_) {
    const double under = *planAt_ + 1050;
    for (auto& [shape, colour] : shapes) {
      Bnd_Box box;
      BRepBndLib::Add(shape, box);
      if (box.IsVoid() || box.CornerMax().Z() <= under) continue;
      gp_Trsf down;
      down.SetTranslation(gp_Vec(0, 0, under - box.CornerMax().Z()));
      shape = shape.Moved(TopLoc_Location(down));
    }
    for (auto& p : plates_) p.at.SetZ(std::min(p.at.Z(), under));
  }
  viewport_->setDiagnosticShapes(shapes, lines);
  shownPlates_.clear();
  if (plates_.empty()) viewport_->setDiagnosticLabels({});
  else roomForLabels();
}
}  // namespace sbr::app
