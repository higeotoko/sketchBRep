// Lane structview1 (docs/lanes/structurecalc.md): 木造 › 構造の診断 › 「梁の検定」: what the 許容応力度計算 says of each beam, over the model. Every
// beam in its colour with its mark and 検定比 (○ 以内, × 超える, ？ 未評価); a beam pressed in 3D tells its line here, a row pressed here goes to
// its beam there. The proposals of a beam that is over are put in with one press and worked out again at once (one undo step). Not a window
// of its own and never modal: the model stays in the hand. It reads MemberResults.h only, never a chapter's own answer.
// Lane structview2 (docs/lanes/structurecalc.md): 見る物: 梁 / 柱 / 壁 / 基礎, one at a time, every one of them as the beams.
// Lane structgui3 (docs/lanes/structurecalc.md): one road for the first time: 「入れる順」 (what every group waits for, in one list, each with a door to its
// field), what to do next in one line over every page, a section of one's own tried, and after an edit what changed, kept or taken back in one press.
#pragma once
#include <QPointer>
#include <QString>
#include <QWidget>
#include <atomic>
#include <future>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <Quantity_Color.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/MemberResults.h"
#include "sbr/doc/StructuralSteps.h"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QTableWidget;
class QTimer;
class QVBoxLayout;
namespace sbr::app {
class MainWindow;
class Viewport;
class MemberResultsView : public QWidget {
  Q_OBJECT
 public:
  MemberResultsView(MainWindow* window, QWidget* parent);
  ~MemberResultsView() override;
  void changeEvent(QEvent* event) override;  // the theme: the words' colours again
  void setActive(bool active);              // its page is in front: work out, and colour
  void modelChanged();                      // the old colours go at once; worked out again a moment later
  void selectionChanged(const std::vector<doc::ObjectId>& ids);
  bool computing() const;
  const doc::MemberResults& results() const { return results_; }
  const std::string& group() const { return group_; }
  void showGroup(const std::string& group);  // beam | column | wall | foundation
  void showSteps();                          // 「入れる順」
  const doc::StructuralSteps& steps() const { return steps_; }
  std::vector<doc::MemberChange> changes() const;  // since the calculation before the last edit; empty once kept or taken back

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  // Worked out beside the screen, on a copy (5 to 7 s on a real house, docs/lanes/structurecalc.md): the model can be edited meanwhile, and an answer
  // of a model that has changed since is thrown away.
  void launch();
  void collect();
  void clearFixes();
  void showFixes(const nlohmann::json& found);
  struct Trial {
    nlohmann::json found;
    QString failed;
  };
  // The copy the chapters are being read from, kept while the model is as it was: the next group asks only what the last did not.
  struct Worked;
  std::shared_ptr<Worked> worked_;
  std::string group_ = "beam", jobGroup_;
  std::map<std::string, doc::MemberResults> known_;  // of the model as it is, by group
  QButtonGroup* groups_;
  void words();
  std::future<std::pair<doc::MemberResults, QString>> job_;
  std::future<Trial> trial_;
  std::shared_ptr<std::atomic<bool>> cancel_;     // the trial's
  std::shared_ptr<std::atomic<int>> percent_;
  long long jobSequence_ = -1, trialSequence_ = -1;
  QTimer* poll_;
  void populate();
  void draw();
  void showMember(const doc::MemberResult* member);
  void goTo(int row);
  // Lane structfig1: a row of the table: a member, or one part of it (a 基礎's span or 区画); -1: the whole member.
  struct Row {
    int member = -1, part = -1;
  };
  std::vector<Row> rows_;
  const doc::MemberPart* chosenPart(const doc::MemberResult& member) const;
  int rowOf(int member, const std::string& part = {}) const;  // the first of the member's (its worst) where the part is not among them
  void wrapNames();
  void showNeeds(const doc::MemberResult* card);             // under the table: nothing where the card says all of it
  void pressedAt(const QPoint& at);                          // in 3D: the part of the object in the hand that is there
  void roomForLabels();                                      // where they would lie over each other: what is over, the greatest and the chosen one only
  struct Plate {
    gp_Pnt at;
    QString text;
    Quantity_Color colour;
    int rank = 0;       // 3 the chosen, 2 over, 1 未評価, 0
    double worth = 0;   // of the same rank the greater first
    bool always = true;
  };
  std::vector<Plate> plates_;
  std::vector<bool> shownPlates_;
  bool cutPlate_ = false;
  long long broughtFor_ = -1;  // the proposal put in whose comparison was brought into view
  QTimer* room_;
  std::string chosenPart_;
  void propose(const std::string& askedSection = {});
  // Lane structfig1 (その 19): 「足りるまでまとめて足す案」 (WallPlan.h) of every wall line that is over: on the 壁 page, whichever wall is in the hand.
  void proposeWalls();
  void tryOnCopy(bool walls, const std::string& askedSection);
  QWidget* planCard(const nlohmann::json& plan, const nlohmann::json& effect);
  QPushButton* planWalls_;
  bool planning_ = false;                 // the trial that runs is the walls' plan
  nlohmann::json planFound_;              // the last one, as long as the model is that one: shown again without working it out again
  long long planSequence_ = -1;
  void told();                                     // the numbers on the buttons, the line of the road, 「入れる順」, the bar of what changed
  void showStep(int row);
  void bringStep();
  void openAsk(const std::string& text, const std::string& chapter, const std::vector<doc::ObjectId>& members);
  void next();
  std::pair<std::string, int> worst(const std::string& status) const;  // the group and the row of the greatest 検定比 of that status; {"", -1}: none
  void toTheWorst();
  void toTheWorstOf(const std::string& group);
  // Lane structwalk1 (docs/lanes/structurecalc.md)
  std::string wallLineOf(const doc::MemberResult& member) const;   // 「1階 Y1」 of a 耐力壁 that is over by its line alone: one 検定比 for all its walls; "": its own
  void bringIntoView(const QString& top, const QString& bottom);  // of the page's own widgets, by name
  void hideRows();                                           // those of one line are one row; 「変わった部材だけ」
  void toWallsWindow();                                      // 耐力壁を入れる, with the drawn walls of the storey and the direction in the hand
  bool inPlan(const doc::MemberResult& member) const;
  void seePlan(bool on);                                     // the storey from above, as the 伏図, this member in it
  void asked();                                              // after a door: what was given, what is still asked for
  struct Asked {
    std::string title;
    std::vector<std::pair<std::string, QString>> texts;  // and the field that answers it
    long long sequence = -1;
  };
  Asked asked_;
  std::optional<double> planAt_;  // the height of the floor seen from above
  QCheckBox* oneALine_;
  QPushButton *plan_, *report_;
  QLabel* given_;
  QString makingAction() const;                    // 壁から架構を作る where there are walls, else the frame's own window
  void begin(const QString& action);
  void keep();
  void takeBack();
  const doc::MemberChange* changeOf(const doc::MemberResult& member) const;
  QString labelFor(const doc::MemberResult& member) const;
  struct Put {  // the proposal just put in: what 「戻す」 takes back, and the results of then (nothing to work out again)
    std::string title;
    long long sequence = -1;
    std::shared_ptr<Worked> worked;
    std::map<std::string, doc::MemberResults> known;
  };
  Put put_;
  bool putting_ = false;
  std::string failedGroup_;
  std::map<std::string, std::vector<doc::MemberState>> states_, before_;  // by group: of the model as it is, and before the last edit
  std::map<std::string, std::vector<doc::MemberChange>> changes_;
  doc::StructuralSteps steps_;
  std::vector<int> shownSteps_;  // the rows of 「入れる順」, as places in steps_
  std::string shownStep_;  // the step the list was last scrolled to
  std::string step_;
  QWidget *body_, *stepsPage_, *compare_, *ownSection_;
  QLabel *road_, *refused_, *stepText_, *compareText_;
  QPushButton *roadDoor_, *worst_, *stepDoor_, *keep_, *takeBack_;
  QCheckBox* changedOnly_;
  QTableWidget* stepsTable_;
  QComboBox* sections_;
  void put(const nlohmann::json& proposal);
  std::string keyOf(const doc::MemberResult& member) const;
  MainWindow* window_;
  QPointer<Viewport> viewport_;
  doc::MemberResults results_;
  long long sequence_ = -1;
  bool recolour_ = false, picked_ = false;  // picked_: step_ is the person's own row, not the next one
  bool active_ = false, moving_ = false;
  std::string chosen_;     // the member in the card (its id)
  std::string chosenKey_;  // its frame key: the same beam after the frame was made again
  QLabel *state_, *legend_, *card_, *needTitle_, *needText_;
  QCheckBox *colours_, *within_;
  QPushButton *mend_, *needDoor_;
  QVBoxLayout* fixes_;
  QTableWidget* table_ = nullptr;  // (events come before it is made)
  QListWidget* needs_;
  QTimer* later_;
};
}  // namespace sbr::app
