#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <future>
#include <map>
#include <memory>

#include <vector>

#include <QElapsedTimer>

#include "sbr/doc/Document.h"
#include "sbr/doc/EditEffects.h"
#include "sbr/doc/Schedules.h"

#include <QWidget>

class QLabel;
class QListWidget;
class QPushButton;
class QShowEvent;
class QTimer;
class QToolButton;
class QTreeWidget;

namespace sbr::app {

class PermitWorkflowPanel : public QWidget {
 public:
  // SelectObjects: `target` holds the ids separated by '\n' (docs/194).
  enum class Action { None, Levels, Grid,  // docs/lanes/uxreview1.md: 階・通り芯 of stages 2 and 3
                      Boundary, North, Road, SavedRoad, Ground, SavedGround, Preview, Rooms, Openings, SelectRoom,
                      SelectObjects, ShowObjects /* lane houses5: selected and brought into view */,
                      ShowOpening,  // lane uxwalk3: the opening a post / brace is in the way of (`target`: wall, opening id, members)
                      ShowSiteFit, FixSiteFit,  // lane sitefix1b: 「直す...」 of a thing that does not fit (`target` its key)
                      ApplyDaylightFactors, ApplyVentilation /* lane blankwalk5 */, RoomFan /* lane base522: the rooms selected, 「機械換気」 of the attributes in front */, Zone, ConfirmStage, ClearConfirmation, NoteStage /* lane mcpaudit2: with who, when, why */, Outline,
                      EnergyRoute, Equipment, HeightConditions, RoadHeightPlane, NeighborHeight, NorthHeight, HeightDistrict, CombinedHeight, FireSpread, FireCompartment, AreaEvidence, WordForms, Submission,
                      // docs/367 (U2): the screens U1 made: the structure inputs' tab (`target` its number) and the device
                      // tool (`target` the kind).
                      StructureInputs, Device,
                      // docs/369 (A8-4): the site plan's drainage and retaining walls.
                      SiteDrainage,
                      // A4-4: stage 3's basement row opens 地階の判定.
                      Basement,
                      VentilationCalc,  // A2-6 (docs/lanes/vent3.md): 換気能力の計算（`target` a room of the unit）
                      EnvelopeTable,    // docs/lanes/energy1.md: the tables window on table `target` (17 / 18)
                      EnergyDocuments,  // docs/lanes/energy3.md: the 省エネ適判's documents held up (規則第3条)
                      EnergyWeb,        // docs/lanes/energy4.md: the national web program (send / XML)
                      EnergyHouse,      // docs/lanes/energy5.md: the 一次エネ (住宅版) equipment and calculation
                      RoadZones, ShadowConditions,  // docs/lanes/height2.md: 前面道路の区域・日影規制
                      // docs/371 (U2): a summary row (stages 11 and 12) shows its stage (`target` the number 1-12);
                      // the panel does it itself.
                      GoToStage,
                      // docs/lanes/region2.md: 敷地の条例の条件 (`target` the part: flag_lot / cliff / corner / height).
                      SiteOrdinance,
                      // docs/lanes/smallfix4.md: stage 8's foundation plan (`target` its id): made again with its own
                      // inputs (a preview), or its dialog to pick the sills again.
                      RegenerateFoundation, FoundationPlan,
                      LayoutStorey,  // lane uxwalk1: a storey from the table of its rooms
                      // lane uxwalk1: a menu's command (`target` its action's name), and a tool begun in the plan it is
                      // drawn in (`target` stair: the lowest floor's; roof: the highest level's).
                      MenuCommand, DrawInPlan,
                      CloseRoofGaps /* lane blankwalk5: `target` the roof */, SeismicInputs /* ... the weights the table has no row for */, Balcony, FloorFromWalls,  // lane blankwalk4: a wall to be clicked; `target` the storey's level
                      InteriorSill,  // lane blankwalk6: the frame's window at 「内部の土台」
                      ColumnSize,  // lane blankwalk1: the frame's window at 「管柱の太さ」
                      OpeningPerformance,  // lane uxwalk1: the first window (then door) of the envelope with no U
                      SiteFence,  // docs/lanes/fence.md: the site's fences (塀を描く)
                      Porch,  // docs/lanes/porch.md: a porch's row (its id in `part`)
                      DistrictPlan };  // lane district: 地区計画・建築協定 (`target`: area / items / agreement)
  // ConfirmStage / ClearConfirmation (docs/212): `target` holds the stage number 1-12.
  PermitWorkflowPanel(doc::Document& document, std::function<void(Action, const QString&)> open,
                      QWidget* parent = nullptr);
  ~PermitWorkflowPanel() override;

 protected:
  void showEvent(QShowEvent* event) override;

  void resizeEvent(QResizeEvent* event) override;
  bool eventFilter(QObject* watched, QEvent* event) override;  // lane panelfix1

 private:
  void fitColumns();
  void fitPhases();  // lane uilayout1
  struct Check {
    QString item, state, details;
    QString button;
    Action action = Action::None;
    bool attention = false;
    QString target;
    QString fix;  // lane sitefix1b: the second button 「直す...」, its key; empty: none
    QString summary = {};  // lane comparefix1: a long row in one line (doc::PermitCheck::summary)
  };
  // Lane uilayout1 (案 3): the rows in the order a person takes them, and how many of each a stage has.
  enum class Group { Need, Open, Done, Aside };
  struct Tally {
    std::array<int, 4> n{};
  };
  static Group groupOf(const Check& row);
  static Tally tallyOf(const std::vector<Check>& rows);
  void setTally(int phase, const Tally& tally);
  void showGroup(Group group, bool on);
  void countStages();
  void markCountsOld();

  // The rows of a stage (and whether the site can be previewed), read from a document alone: on the screen's thread when
  // a stage is opened, on another thread when the model changed (lane perfviewport).
  struct Made {
    std::vector<Check> rows;
    bool canPreview = false;
    qint64 readMs = 0;  // what reading them took
  };
  struct Reading {
    const doc::Document& document_;
    std::vector<Check> rows_;
    bool canPreview_ = false;
    void readSiteChecks();
    void readRoomOpeningChecks();
    void readModelChecks(int stage);
  };
  static std::shared_ptr<const Made> read(const doc::Document& document, int phase);
  // The marks of stages 1-12 (人の確認) for the document's sequence they were read at.
  struct Marks {
    std::uint64_t sequence = 0;
    std::vector<doc::PermitConfirmation> stages;
  };
  static std::shared_ptr<const Marks> readMarks(const doc::Document& document);
  struct Job {
    std::shared_ptr<const Made> made;
    std::shared_ptr<const Marks> marks;
  };
  void refresh();
  void modelChanged();   // lane perfviewport: worked out on a copy, the old rows marked until then
  void jobDone();
  void startJob(int phase);
  void stageChosen();  // lane uifuzz1: a stage opened, read on the side when it takes long
  // Lane panelfix1: the same when the panel is opened again (`again`): the rows of the stage stay, greyed, until it is read.
  void openStage(bool again);
  void clearRows();
  void greyRows();
  void showReadFailure(int phase, const QString& why);
  std::shared_ptr<const Made> keptRows(int phase) const;  // the stage's rows kept for the document as it is; else none
  std::shared_ptr<const Made> keepRows(int phase, const std::function<std::shared_ptr<const Made>()>& make);
  void countFailed(int phase);
  // A copy of the document for the other threads: the one there while only the marks (or the drawings' hand work) changed,
  // with what was worked out of it; those are brought up to date. Only while no thread reads it.
  static void bringCopy(std::shared_ptr<doc::Document>& copy, doc::KeptState& state, const doc::Document& now);
  void showSelectedCheck();
  void showConfirmations(int phase);
  std::shared_ptr<const Marks> marks();

  doc::Document& document_;
  QListWidget* phases_;
  QLabel* next_;
  QPushButton* goNext_;  // lane uxwalk3: to the row 「次に確認する項目」 names
  int nextRow_ = -1;
  QTreeWidget* checks_;
  QLabel* details_;
  // Lane comparefix1: a long row's first words, and the button that shows all of it (details_, whole, hidden until then).
  QLabel* brief_ = nullptr;
  QToolButton* more_ = nullptr;
  QString openedItem_;  // the row shown whole
  QPushButton* edit_;
  QPushButton* fix_;  // lane sitefix1b
  QPushButton* preview_;
  QLabel* confirmation_;
  QPushButton* confirm_;
  QPushButton* noted_ = nullptr;  // lane mcpaudit2: 確認の記録
  bool confirmed_ = false;
  QTimer* refreshTimer_;
  std::vector<Check> rows_;
  int previousPhase_ = -1;
  bool canPreview_ = false;
  // Lane perfviewport (docs/lanes/perfviewport.md): the job reading the stage shown on a copy of the document after an
  // edit (5.6-7.9 s per edit on 例題H with stage 12 shown, on the screen's thread), and whether the rows shown are older
  // than the model.
  std::future<Job> job_;
  int jobPhase_ = -1;
  std::uint64_t jobSequence_ = 0;
  std::uint64_t readSequence_ = 0;  // the document's when the rows shown were read
  bool jobAgain_ = false;  // the model changed again while it ran
  QTimer* jobPoll_ = nullptr;
  bool stale_ = false;
  bool markGiven_ = false;  // the last change was this panel's mark: shown on the spot
  std::map<int, qint64> readCost_;  // ms the last reading of each stage took
  qint64 backgroundFromMs_ = 150;   // slower than this: read on another thread after an edit
  std::shared_ptr<const Marks> marks_;
  // Lane uifuzz1: the copy the jobs read (kept while the model is the same), how long a stage
  // being opened is waited for, and the size of a model read on the spot.
  std::shared_ptr<doc::Document> snapshot_;
  doc::KeptState snapshotState_;
  bool openedMeanwhile_ = false;  // another stage chosen while the job ran
  int openWaitMs_ = 2000;
  std::size_t smallModel_ = 300;
 public:
  void setOpening(int waitMs, std::size_t smallModel) { openWaitMs_ = waitMs, smallModel_ = smallModel; }  // for the tests
  // Lane uilayout1: a tab behind another is still "visible" to Qt: nothing is read for it until it is in front again.
  bool inSight() const { return isVisible() && !visibleRegion().isEmpty(); }
  void broughtToFront();
  bool showsOldRows() const { return stale_; }  // for the tests
  bool counted() const { return countSequence_ == document_.sequence() && !countsOld_; }
  void setCountAfterMs(int ms) { countAfterMs_ = ms; }  // for the tests
  bool reading() const { return job_.valid(); }
  bool effectsKnown() const { return !effectsJob_.valid() && effectsSequence_ == document_.sequence(); }  // for the tests
  const doc::EditEffects& effectsShown() const { return effectsShown_; }                                   // for the tests
  bool counting() const { return count_.valid(); }                   // for the tests
  std::uint64_t countsStarted() const { return countsStarted_; }     // for the tests: stages read to be counted
  // For the tests: run before a stage is read, on the thread that reads it.
  void setReadHook(std::function<void(int phase)> hook) { readHook_ = std::move(hook); }
  // Lane panelfix1: the panel is going: what is being read is told to stop and left to end by itself (LeftJobs.h).
  void leaveJobs();
  std::uint64_t jobsStarted() const { return jobsStarted_; }
  void setBackgroundFromMs(qint64 ms) { backgroundFromMs_ = ms; }  // for the tests: 0 reads every edit on the side
 private:
  std::uint64_t jobsStarted_ = 0, countsStarted_ = 0;
  std::function<void(int)> readHook_;
  std::shared_ptr<std::atomic<bool>> stop_ = std::make_shared<std::atomic<bool>>(false);
  QPushButton* readAgain_ = nullptr;
  // Lane uilayout1 (案 3): the numbers beside the twelve stages.
  QToolButton* done_ = nullptr;
  QToolButton* aside_ = nullptr;
  bool doneWanted_ = false, asideWanted_ = false;  // opened by the person
  std::map<int, Tally> tallies_;
  std::future<std::shared_ptr<const Made>> count_;  // the stage being counted
  std::shared_ptr<doc::Document> countDocument_;
  doc::KeptState countDocumentState_, countState_;  // of the copy, and of the stage being read
  int countPhase_ = 0;
  std::uint64_t countSequence_ = ~std::uint64_t{0};
  std::map<int, std::uint64_t> failedAt_;  // the document's sequence a stage could not be read at
  QElapsedTimer changedAt_;                // since the last change of the document
  bool countsOld_ = false;
  int countAfterMs_ = 1500;
  // Lane effects1: what the last edits did to the checks, read behind the stages' counts from the same copy, and told in a line
  // over the stage: 「さっきの変更で　増えた 2・消えた 1・変わった 3」; pressed, the rows, each to its place.
  void readEffects();
 public:
  // Lane codereview14: another model is open now: its first reading is compared with nothing (a file opened was told as an edit).
  void forgetEffects();

 private:
  void showEffects();
  void goToEffect(const doc::EffectRow& row);
  std::function<void(Action, const QString&)> open_;
  QToolButton* effects_ = nullptr;
  std::future<std::shared_ptr<const doc::EffectReading>> effectsJob_;
  doc::KeptState effectsJobState_, effectsState_;  // of the reading under way; of the last one
  std::shared_ptr<const doc::EffectReading> effectsRead_;
  std::uint64_t effectsSequence_ = ~std::uint64_t{0};
  doc::EditEffects effectsShown_;
  doc::ObjectId effectsAnchor_;
  QTimer* countTimer_ = nullptr;
};

}  // namespace sbr::app
