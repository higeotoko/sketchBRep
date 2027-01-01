#pragma once

#include <cstdint>
#include <map>
// Right-hand panel: object list and parameter editor.

#include <vector>

#include <QWidget>

#include "sbr/doc/Modeler.h"

class QFormLayout;
class QLabel;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;
class QWidget;

namespace sbr::app {

class FoldSection;

class PropertiesPanel : public QWidget {
  Q_OBJECT
 public:
  explicit PropertiesPanel(QWidget* parent = nullptr);
  void goToField(const QStringList& names);  // lane base522: the first of these names that is there

  // `elementSummary` describes a face/edge selection ("面 1 / エッジ 4").
  // `opening` > 0: the faces picked are those of that opening of the (one) selected wall
  // (docs/110): only it is shown in the openings section.
  void refresh(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection,
               const QString& elementSummary = {}, std::size_t opening = 0);
  // Lane uilayout1: what is picked, in a few words (「壁 1（3640 × 150 × 2800）」).
  const QString& pickedWords() const { return pickedWords_; }

 signals:
  void selectionChanged(const std::vector<doc::ObjectId>& ids);
  void parameterEdited(const doc::ObjectId& id, const std::string& key, double value);
  void renameRequested(const doc::ObjectId& id, const QString& name);
  void visibilityToggled(const doc::ObjectId& id, bool visible);
  void tagEdited(const doc::ObjectId& id, const QString& tag);
  // A meaning attribute set ("" value: removed), e.g. kind = column.
  void attributeEdited(const doc::ObjectId& id, const std::string& key, const std::string& value);
  void colorEdited(const doc::ObjectId& id, const doc::Color& color);
  void positionEdited(const doc::ObjectId& id, double x, double y, double z);
  void definitionParameterEdited(const std::string& definitionId, const doc::ObjectId& objectId,
                                 const std::string& key, double value);
  void definitionRenamed(const std::string& definitionId, const QString& name);
  void annotationTextEdited(const doc::ObjectId& id, const QString& text);
  // docs/385 (U6): a device's position (world mm), the way its air goes (degrees from +X; NaN: none) and its note.
  void siteDeviceProductEdited(const doc::ObjectId& id, const QString& product);  // lane exterior3
  void deviceEdited(const doc::ObjectId& id, double x, double y, double z, double airflowDegrees, const QString& note);
  // docs/395 (A2-1): a cooking appliance's fuel, heat (0: not given) and sealed; a hood's form and a hood's or a fan's
  // effective airflow (0: not given) with its source.
  void deviceVentilationEdited(const doc::ObjectId& id, const QString& fuel, double heat, bool sealed, const QString& hood,
                               double flowM3h, const QString& flowSource);
  // docs/lanes/fixtures.md: a sanitary fixture changed: JSON with change_fixture's keys (product, front, mirrored, refit).
  void fixtureEdited(const doc::ObjectId& id, const QString& change);
  // Lane furniture1: a 造作 changed: JSON with change_furnishing's keys.
  void furnishingEdited(const doc::ObjectId& id, const QString& change);
  void detailInputsRequested(const doc::ObjectId& id);  // lane partdetail2: the window of the 納まり
  // Lane mep1 段 2: a pipe's or a cable's run: {"system"|"size"|"place"|"slope": "..."}.
  void pipeRunEdited(const doc::ObjectId& id, const QString& change);
  // Lane drawpolish1: what keeps rain and insects out of a ventilation device's opening to the outside.
  void deviceOutsideGuardEdited(const doc::ObjectId& id, const QString& words);
  // Lane refcompare5: a vent's, a fan's or a hood's product (`duct` false) or its duct's diameter.
  void deviceAirworkEdited(const doc::ObjectId& id, bool duct, const QString& words);
  // docs/lanes/smallfix.md (A2-4): a detector's mount ("ceiling", "wall", empty: not given).
  void deviceMountEdited(const doc::ObjectId& id, const QString& mount);
  // Lane light1: a light, a switch, an outlet or an air conditioner (its height above the floor).
  void lightDeviceConfirmed(const doc::ObjectId& id);  // lane refcompare4: no longer 案
  void lightDeviceCircuitEdited(const doc::ObjectId& id, const QString& circuit, const QString& use);  // lane refcompare5
  void lightDeviceEdited(const doc::ObjectId& id, double height, int count, bool earth, bool weatherproof, const QString& product,
                         const QString& note);
  // docs/lanes/smallfix4.md (A2-4): a room's or a stair's 住宅用防災機器 exemption (equipment code, "" none; source).
  void homeAlarmExemptionEdited(const doc::ObjectId& id, const QString& equipment, const QString& source);
  void curvePointEdited(const doc::ObjectId& id, int index, double x, double y, double z);
  // Opening (window/door cut) `index` of a host resized.
  void openingSizeEdited(const doc::ObjectId& id, int index, double width, double height);
  // Lane slopewin1: the top edge's height over the sill at its left and right end; or along "roof" / "ceiling".
  void openingTopEdited(const doc::ObjectId& id, int index, double left, double right);
  void openingTopUnderRequested(const doc::ObjectId& id, int index, const QString& under);
  // Door / window kind of one opening (plan symbol): a fitting JSON (OpeningSymbols.h).
  void openingFittingEdited(const doc::ObjectId& id, int index, const QString& fitting);
  // One opening's own mark and product number typed in (docs/109); both empty: the
  // worked-out mark again.
  void openingMarkEdited(const doc::ObjectId& id, int index, const QString& mark, const QString& product);
  // The other openings of this one's mark made like it (docs/133).
  void openingTypeMatched(const doc::ObjectId& id, int index);
  // A canopy over this opening (docs/147).
  void canopyRequested(const doc::ObjectId& id, int index);
  // docs/lanes/porch.md: a porch (type canopy) or steps (ground) at a wall's door; index 0: the porch `id` to change.
  void porchRequested(const doc::ObjectId& id, int index, const QString& type);
  void roofPartsRequested(const doc::ObjectId& id);  // docs/lanes/roofparts1.md: a roof, or a part on one
  // docs/lanes/roofmat1.md: the 野地板・鼻隠し・腕木 of a roof: their window, a change of theirs (set_roof_members' args, JSON), and the 構造材 window.
  void roofMembersRequested(const doc::ObjectId& roof);
  void roofMembersEdited(const QString& args);
  void structuralMaterialsRequested();
  void roofMemberRefused(const QString& why);  // what was typed cannot be taken
  // docs/lanes/baywindow.md: a bay window (出窓) on a wall's window; index 0: the bay window `id` to change.
  void bayWindowRequested(const doc::ObjectId& id, int index);
  // This opening's fitting registered as a fitting type (docs/171): the name is asked for.
  void fittingTypeRegistered(const doc::ObjectId& id, int index, const QString& fitting);
  // Lane jointsize1: how the splices of these members or marks are cut, the window of single places.
  void woodJointPlacesRequested(const std::vector<doc::ObjectId>& ids);
  void canopyEdited(const doc::ObjectId& id, const QString& key, double value);
  // A balcony on this wall (docs/163), and one of a balcony's sizes or choices changed.
  void balconyRequested(const doc::ObjectId& wall);
  void balconyEdited(const doc::ObjectId& id, const QString& key, double value, const QString& text);
  // docs/lanes/permit-gaps.md: the 鋼製束 product for the selected steel floor posts ("": the one for all).
  void floorPostProductChosen(const std::vector<doc::ObjectId>& ids, const QString& product);
  // Lane fix3 (docs/lanes/fix3.md): the 金物 put at the selected frame columns' ends, a 表三 mark each ("": 未入力),
  // as set_column_joints' items {key: mark} in JSON (one undo step for all).
  void columnJointsChosen(const QString& items);
  // Lane frame238 (B): the joint (継手の形・緊結) or the cross brace's reinforcement for the selected members or joint
  // marks: a row of checks.json joint_specs ("": none), its product and source when it needs them, for the members or
  // (wholeRole) every member of their roles.
  // Lane bearingwall (M-5): 耐力壁を入れる for the selected wall's interval (or two columns): add_bearing_wall's args.
  void bearingWallRequested(const QString& args);
  // Lane wallframe (M-6): 壁から架構を作る for the walls drawn (generate_frame from_walls); lane wallframe2: with the
  // choices of the row (from_walls options as JSON: interior_studs, opening_side_columns).
  void wallFrameRequested(const QString& options);
  void roofFrameRequested();  // lane roofux1fix: the frame made again to its changed roof
  // Lane gui2 (docs/453 §2.3): 耐力壁を外す - the bearing wall `id` (remove_bearing_wall: its braces, 面材, end columns
  // and sills, one undo step).
  void bearingWallRemoveRequested(const QString& id);
  void frameMemberSectionRequested();  // lane blankwalk6: 断面を変える... for the frame members selected
  void frameJointChosen(const std::vector<doc::ObjectId>& ids, const QString& spec, const QString& product,
                        const QString& source, bool wholeRole, double capacityKn);
  // A slab's / roof's type name typed in, and the others of its name made like it (docs/134).
  void typeNameEdited(const doc::ObjectId& id, const QString& name);
  void typeMatched(const doc::ObjectId& id);
  void typeRegistered(const doc::ObjectId& id);
  // A room's use / finish (key use, floor, wall, ceiling: `text`) or ceiling height (`value`, 0:
  // not given) typed in (docs/115).
  void bearingWallsRequested();  // lane guidefix1: several walls: the window that puts bearing walls in all of them
  // lane guidefix1 (不具合 12): one finish of several rooms (`key` as set_room_finish's; ceiling_height as a number's text)
  void roomsFinishEdited(const std::vector<doc::ObjectId>& ids, const QString& key, const QString& text);
  void roomFinishEdited(const doc::ObjectId& id, const QString& key, const QString& text, double value);
  // docs/204: a room's kind for daylight and how it is ventilated (empty: not given).
  void roomDaylightEdited(const doc::ObjectId& id, const QString& kind, const QString& ventilation);
  // docs/204: an opening's daylight factor with its basis and its area open for ventilation (m2);
  // below 0: taken away.
  void openingDaylightEdited(const doc::ObjectId& id, int index, double factor, const QString& basis, double ventilationM2);
  // docs/213: the room it is one with (法 28 条 4 項; empty: none) and the airflow of its mechanical
  // ventilation (m3/h; 0: not given). NaN: that value is left as it is.
  void roomVentilationEdited(const doc::ObjectId& id, const QString& joinedWith, double fanM3h, bool joinChanged);
  // docs/213: a veranda 90 cm wide or more outside the opening (令 20 条 2 項).
  void openingVerandaEdited(const doc::ObjectId& id, int index, bool veranda);
  // Lane reviewfix1: the area of a door's glass (m2), counted for daylight instead of the whole door; below 0: taken away.
  void openingGlassEdited(const doc::ObjectId& id, int index, double glassM2);
  // Lane smallfix8 (docs/444): an opening without a fitting decided to have none (建具なし), or not decided.
  void openingNoFittingEdited(const doc::ObjectId& id, int index, bool noFitting);
  // docs/213: the name of the ventilation unit serving the room (empty: none).
  void roomFanUnitEdited(const doc::ObjectId& id, const QString& unit);
  // A2-3: the kind of mechanical ventilation (type1-3), how 告示274号 第1 三 is met (positive / airtight / f3star),
  // how 第1 一 is checked (calculated / obvious) and its basis; empty: not given.
  void roomVentilationBasisEdited(const doc::ObjectId& id, const QString& method, const QString& pressure,
                                  const QString& capacity, const QString& basis);
  // Lane uxwalk1: several rooms at one time: `key` vent_method / vent_pressure / vent_capacity, the rest of each kept.
  // (lane base522: `key` fan_unit and fan_m3h too: the unit of all of them, and its airflow)
  void roomsVentilationEdited(const std::vector<doc::ObjectId>& ids, const QString& key, const QString& value);
  // docs/lanes/vent2.md: this room's 告示273号 route (n1 / n2_1 / n2_2 / n2_3 / n2_4), its open area (m2, below 0: none),
  // its 真壁造 condition (no_boards / wood_frames) and 令第20条の3's kitchen / other; empty: not given.
  void roomVentilationRouteEdited(const doc::ObjectId& id, const QString& route, double openM2, const QString& shinkabe,
                                  const QString& fireRoom);
  void ventilationCalcRequested(const doc::ObjectId& id);  // A2-6 (docs/lanes/vent3.md): 換気能力の計算の画面
  // Lane hdraw (docs/439): this room in 必要換気量の計算（全体） or not (include / exclude; empty: from the ventilation paths).
  void roomWholeHouseEdited(const doc::ObjectId& id, const QString& value);
  // Lane energyfix: how a 排煙上の無窓居室 is handled (notice1436_3i / equipment / other; empty: not given) and its source.
  void roomSmokeEdited(const doc::ObjectId& id, const QString& exemption, const QString& source);
  // A6-6 (docs/lanes/kanabakari.md): the 矩計図 across this wall / the 展開図 of this room in the drawing set, or not.
  void detailDrawingEdited(const doc::ObjectId& id, bool on);
  // docs/215: the insulation of the selected walls / slabs / roofs, and an opening's performance,
  // asked for in their dialogs.
  void insulationRequested();
  void fittingTypeRemoved(const QString& name);  // lane mcpaudit2
  void openingPerformanceRequested(const doc::ObjectId& id, int index);
  // docs/lanes/energy1.md (A3-2 段1): an envelope input (key adjacent / method / earth_floor; "" back to the guess).
  void envelopeInputEdited(const doc::ObjectId& id, const QString& key, const QString& value);
  void openingFireRequested(const doc::ObjectId& id, int index);  // docs/367
  void openingSashRequested(const doc::ObjectId& id, int index);  // docs/lanes/sash.md: a catalog product for it
  // The room's ceiling board made (again) at its ceiling height (docs/123).
  void roomCeilingRequested(const doc::ObjectId& id);
  // One opening put at `offset` from the wall's left end (seen from the side it was cut from)
  // and `sill` above the wall's bottom.
  void openingPlaced(const doc::ObjectId& id, int index, double offset, double sill);
  // One opening removed (the wall is whole again there).
  void openingRemoved(const doc::ObjectId& id, int index);
  // A wall's build-up (WallTypes.h id) chosen in the panel.
  void wallTypeEdited(const doc::ObjectId& id, const QString& type);
  // A wall's mark for mitred corners and T joints (docs/159, docs/177, docs/180) ticked or not.
  void wallMitreEdited(const doc::ObjectId& id, bool on);
  // docs/188: the "in plan" button beside a door's way: the door swing tool.
  void doorSwingRequested();
  // A wall's foot (top = false) or a wall's / slab's top put on the level `level` (its id;
  // empty: let go of its level).
  void levelAttachmentEdited(const doc::ObjectId& id, bool top, const QString& level);
  // Lane gui3: walls selected together, put on a level together (one undo step).
  void levelsAttachmentEdited(const std::vector<doc::ObjectId>& ids, bool top, const QString& level);
  // A wall's or a slab's own size (length / thickness / height) typed in the part section.
  void partSizeEdited(const doc::ObjectId& id, const QString& key, double value);
  // A roof's size (docs/90 G-08): key = kind (then `kind`), pitch, eave, gable_eave, thickness, height.
  void roofEdited(const doc::ObjectId& id, const QString& key, double value, const QString& kind);
  // Lane blankwalk4: the build-up (屋根の構成) of the roofs selected together; empty: none.
  void roofTypesEdited(const std::vector<doc::ObjectId>& ids, const QString& type);
  // A stair's size (docs/90 G-09): key = width, risers (0 = automatic), riser_limit, turn,
  // thickness, rise, or style (then `text`).
  void stairEdited(const doc::ObjectId& id, const QString& key, double value, const QString& text);
  // The floors over a stair opened for it, or closed again.
  void stairFloorRequested(const doc::ObjectId& id, bool open);
  // Walls up to a roof (docs/97 N-05): `id` is a roof (fit / release the walls under it) or a
  // wall (release it).
  void roofWallsRequested(const doc::ObjectId& id, bool fit);
  void roofGapsRequested(const doc::ObjectId& roof);  // lane blankwalk5
  // Lane gui3: a column / beam or a drawn wall put on the grid (pin) or let go of it (pin_to_grid / unpin_from_grid).
  void gridPinRequested(const doc::ObjectId& id, bool pin);
  void lockToggled(const doc::ObjectId& id, bool locked);
  // The object's material picked from the library ("" = inherit).
  void materialAssigned(const doc::ObjectId& id, const std::string& materialId);
  // Edit that material ("" = make a new one).
  void materialEditRequested(const std::string& materialId);
  // A component placement's own dimension (only this placement changes).
  void placementParameterEdited(const doc::ObjectId& instanceId, const doc::ObjectId& objectId,
                                const std::string& key, double value);
  // "unique", "reset", "mirror0".."mirror2" or "axes".
  void placementAction(const doc::ObjectId& instanceId, const QString& action);

 private:
  // docs/lanes/smallfix4.md (A2-4): the 「警報器の免除」 rows of a room or a stair.
  void addAlarmExemptionRows(const doc::Modeler& modeler, const doc::Object& o);
  // Lane gui2 (docs/453 §2.3, PanelFrameRows.cpp): a timber frame's members selected: what they were made with that
  // asks to be looked at (no_head, the beams under the second storey's columns), the bearing wall they were made for
  // with 「耐力壁を外す」, and a frame made from walls that the walls no longer match with 「作り直す」.
  void showPickedOpening();
  bool openingToShow_ = false;  // lane uxwalk1: picked just now, its rows not in sight yet
  void fitFormToWidth();  // lane guidefix1
  // Lane uilayout1 (案 2): the sections the rows go into; `form_` is the one being filled.
  void startSections(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection);
  QFormLayout* inSection(const char* key);
  void foldValue(const char* key, const QString& text);
  void endSections();
  QString wordsOf(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection, const QString& elementSummary) const;
  void addRoomsFinishRows(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection);  // lane guidefix1
  void addFrameMemberRows(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection);
  // Lane roofmat1 (RoofMembersUi.cpp): 野地板・鼻隠し・けらばの腕木 selected: 材料・厚さ・仕上げ・留め方, changed there; a roof: what it has.
  void addRoofMemberRows(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection);
  void addRoofMembersOfRoofRow(const doc::Modeler& modeler, const doc::Object& roof);
  void queueRoofMembers(const QString& args, bool drop = false);  // sent once the mouse button is up; `drop`: instead of those waiting
  QStringList roofMembersWaiting_;
  // Lane fix3 (PanelFrameRows.cpp): frame columns selected: the 金物 put at the 柱頭 and the 柱脚 (a pick of 表三's
  // (い)〜(ぬ) or 未入力), the method the N value needs beside it, and the check (NG / 未入力 / OK).
  void addColumnJointRows(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection);
  // A drawn wall selected: the bearing walls put in on it, each with 「耐力壁を外す」.
  void addHostedBearingWallRows(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection);
  // A frame made from walls that no longer match them: the row saying so (with the button to make it again when
  // `button`). Returns whether it was stale.
  void addRoofFrameStaleRow(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection);  // lane roofux1fix
  bool addWallFrameStaleRow(const doc::Modeler& modeler, const doc::ObjectId& frame, bool button);
  // Walls selected and a frame made from walls they no longer match: said first (above the wall's other rows).
  void addWallsStaleRow(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection);
  void rebuildForm(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection,
                   const QString& elementSummary);
  std::size_t focusOpening_ = 0;  // see refresh
  std::vector<doc::ObjectId> focusSelection_;  // lane uxwalk1: what it was picked in

  QTreeWidget* tree_ = nullptr;
  // The tree is rebuilt only when the document changed (sequence); a
  // selection change just moves the highlight.
  std::map<doc::ObjectId, QTreeWidgetItem*> treeItems_;
  std::uint64_t treeSequence_ = 0;
  const doc::Document* treeDocument_ = nullptr;
  QWidget* formHost_ = nullptr;
  QFormLayout* form_ = nullptr;
  std::map<std::string, QFormLayout*> sections_;  // lane uilayout1
  std::map<std::string, FoldSection*> folds_;
  QString pickedWords_;
  QLabel* attributesHeading_ = nullptr;  // lane persona1b (U-12): what is selected, by kind and name
  bool updating_ = false;
  bool detailsExpanded_ = false;  // remembered across selections
  bool fixtureDetailsExpanded_ = false;  // lane refcompare5: a fixture's 「配管の位置・品番」, the same
  // Lane energyfix: a room's 排煙 handling chosen, its source not typed yet (kept over a refresh of the panel).
  std::pair<doc::ObjectId, QString> pendingSmoke_;
  bool placementOnly_ = false;    // component dimensions: this placement only
  bool wallLengthFromStart_ = false;  // a wall's typed length moves the end it was drawn from (docs/lanes/corners.md)
};

}  // namespace sbr::app
