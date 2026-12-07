#pragma once

#include <functional>
#include <vector>

#include <QWidget>

class QLabel;
class QListWidget;
class QPushButton;
class QShowEvent;
class QTimer;
class QTreeWidget;

namespace sbr::doc {
class Document;
}

namespace sbr::app {

class PermitWorkflowPanel : public QWidget {
 public:
  // SelectObjects: `target` holds the ids separated by '\n' (docs/194).
  enum class Action { None, Boundary, North, Road, SavedRoad, Ground, SavedGround, Preview, Rooms, Openings, SelectRoom,
                      SelectObjects, ApplyDaylightFactors, Zone, ConfirmStage, ClearConfirmation, Outline,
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
                      SiteFence,  // docs/lanes/fence.md: the site's fences (塀を描く)
                      Porch,  // docs/lanes/porch.md: a porch's row (its id in `part`)
                      DistrictPlan };  // lane district: 地区計画・建築協定 (`target`: area / items / agreement)
  // ConfirmStage / ClearConfirmation (docs/212): `target` holds the stage number 1-12.
  PermitWorkflowPanel(doc::Document& document, std::function<void(Action, const QString&)> open,
                      QWidget* parent = nullptr);

 protected:
  void showEvent(QShowEvent* event) override;

 private:
  struct Check {
    QString item, state, details;
    QString button;
    Action action = Action::None;
    bool attention = false;
    QString target;
  };

  void refresh();
  void showSelectedCheck();
  void readSiteChecks();
  void readRoomOpeningChecks();
  void readModelChecks(int stage);
  void showConfirmations(int phase);

  doc::Document& document_;
  QListWidget* phases_;
  QLabel* next_;
  QTreeWidget* checks_;
  QLabel* details_;
  QPushButton* edit_;
  QPushButton* preview_;
  QLabel* confirmation_;
  QPushButton* confirm_;
  bool confirmed_ = false;
  QTimer* refreshTimer_;
  std::vector<Check> rows_;
  int previousPhase_ = -1;
  bool canPreview_ = false;
};

}  // namespace sbr::app
