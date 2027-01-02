#pragma once

// docs/lanes/fixtures.md (docs/428 P0 and F1 「置く物の型」): the sanitary fixtures (衛生器具) a house has: a unit bath
// (ユニットバス), a toilet (便器: with a tank or tankless), a washbasin unit (洗面化粧台), a kitchen (キッチン) and a
// washing machine pan (洗濯機パン). Products are LIXIL's for now (owner 2026-12-04: 「LIXIL で一旦統一」「標準的なもので
// いい。サイズ違いだけ」): one standard series each, its sizes only, read from LIXIL's public catalogs into the data
// folder assets/fixtures (values and the words of their source only; not the maker's PDF / DXF).
//
// A fixture is placed like a device (docs/334: a point object with what it is in its attributes, one undo step): the
// centre of its outline on the floor, the way its front faces (from the wall behind it into the room; a unit bath's
// from the tub's end to the washing place) and whether it is mirrored (a kitchen's cooktop end, a bath's tub side). The
// product gives its outline (width across the front, depth along it), its height and, for a unit bath, the room it
// needs (据付必要寸法) and, for a toilet, the space it needs (取付最小スペース, a guide value).
//
// The plans draw each one with the usual symbol at its true size (the outline and its inner lines). Stage 3 compares a
// unit bath with its room's inner size (内法) and a toilet with its room's; stage 4 compares a toilet's room with
// 建築基準法施行令第28条 (便所の採光及び換気).

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;
class Modeler;
struct PermitCheck;

struct FixtureProduct {
  std::string id, label, family, kind;  // kind: unit_bath / toilet / washbasin / kitchen / laundry_pan
  std::string series, size, model, layout, material, page;
  double width = 0, depth = 0, height = 0;  // mm: across the front, along it, up
  // unit bath: UB の内寸 (short × long), 据付必要寸法 (min, the room's inner size), 躯体芯々, on the 910 grid; the tub's
  // width when the drawings give it (else below 0: the plan draws a symbol).
  double innerW = 0, innerD = 0, installW = 0, installD = 0, gridW = 0, gridD = 0, tubWidth = -1;
  bool onGrid = true;
  std::vector<std::string> types;
  // toilet: with a tank; the space it needs (幅 × 奥行, a guide value: 取付最小スペース).
  bool tank = false;
  double spaceW = 0, spaceD = 0;
};

struct FixtureFamily {
  std::string id, kind, maker, series;
  std::string catalog, issued, pages, readOn;
  std::vector<std::string> notes;
  std::vector<std::pair<std::string, std::string>> common;  // key, value as words (a unit bath's 天井高 ...)
  std::vector<FixtureProduct> products;
};

// The kinds (key, label), in the order the screens show them.
const std::vector<std::pair<std::string, std::string>>& fixtureKinds();
std::string fixtureKindLabel(const std::string& kind);
// Every family, read from the catalog folder: SBR_FIXTURE_DIR, else the program's folder's fixtures\ (the
// distribution), else the source tree's assets/fixtures. Empty when none has it (the screens say so).
const std::vector<FixtureFamily>& fixtureCatalog();
std::string fixtureCatalogFolder();
const std::vector<std::string>& fixtureCatalogUnread();  // its files that could not be read (lane importfuzz1)
const FixtureProduct* fixtureProduct(const std::string& id, const FixtureFamily** family = nullptr);
std::vector<const FixtureProduct*> fixtureProductsOf(const std::string& kind);
// The words that say where a product's values come from (「LIXIL リデア：ヨ-PU87A-7 …（2026-11）p170 …、2026-12-04 読み」).
std::string fixtureSourceText(const FixtureFamily& family);

// A fixture as placed.
struct FixtureInfo {
  ObjectId id;
  std::string productId, kind;
  const FixtureProduct* product = nullptr;  // null: the catalog no longer has it (stale)
  gp_Pnt position;   // world: the centre of its outline, on the floor
  gp_Dir front{0, -1, 0};
  bool mirrored = false;
  // Its outline (world, on the floor; counter-clockwise from the back left as one faces it).
  std::vector<gp_Pnt> outline() const;
  // Lane sheeteyes2: where its taps and drain are in plan: a kitchen's sink (its symbol's, at one end), else its centre.
  gp_Pnt plumbingPoint() const;
};
std::vector<FixtureInfo> fixturesIn(const Document& document);
// One of them, of an object as it was or is, put at `world` (lane detailrest2: before a change, no longer in the document).
FixtureInfo fixtureOf(const Object& object, const gp_Trsf& world);
bool isFixture(const Object& object);

// Where a product goes when the person clicks at `pick` (world, on a floor): in the closed room around it, a unit bath
// filling the room's inner outline from its middle, its long side along the room's longer one and its tub at the end
// nearer the click; any other with its back to the room's wall nearest the click, facing into the room, slid along that
// wall to stay inside it. Outside a room: at the click, facing -Y. `said`: the words for the person.
struct FixtureFit {
  gp_Pnt position;
  gp_Dir front{0, -1, 0};
  std::string room, said;  // the room's name
  bool inRoom = false;
};
FixtureFit fitFixture(const Document& document, const FixtureProduct& product, const gp_Pnt& pick);

// One undo step each. Refusals in words (nothing changed).
Result<ObjectId> placeFixture(Modeler& modeler, const std::string& productId, const gp_Pnt& position, const gp_Dir& front,
                              bool mirrored = false);
struct FixtureChange {
  std::optional<std::string> product;  // another product (of the same kind)
  std::optional<gp_Pnt> position;
  std::optional<gp_Dir> front;
  std::optional<bool> mirrored;
  std::optional<std::string> partNumber, accessories;  // lane refcompare5: the person's own; "" takes it away
  // Put again as fitFixture puts it at its (new) position, with its (new) product: `said` gets the words.
  bool refit = false;
};
// A new product without a new position keeps the fixture's back where it was (its centre moves by half the change of
// depth), so a toilet stays at its wall and a bath's tub at its end.
Status changeFixture(Modeler& modeler, const ObjectId& id, const FixtureChange& change, std::string* said = nullptr);

// Lane refcompare5: what the person gave for one fixture, from its product's drawing: where its tap and its drain come up,
// and the product as ordered. Empty: 未入力 (never guessed).
struct FixtureOutlet {
  // mm. side: from the fixture's centre along its back, + to the right as one stands facing it; back: out from its back;
  // height: above the floor (a tap's). Kept in the fixture's own frame: it moves, turns and is mirrored with it.
  std::optional<double> side, back, height;
  bool empty() const { return !side && !back && !height; }
};
struct FixtureDetails {
  FixtureOutlet tap, drain;
  FixtureOutlet reheat;                  // lane detailrest3: a unit bath's 追焚きの口 (循環口), its height over the floor
  std::optional<gp_Pnt> reheatAt;
  std::optional<gp_Pnt> tapAt, drainAt;  // world, when both its side and its back are given (and the product is known)
  std::string positionSource, partNumber, accessories;
  bool positionsForOther = false, partForOther = false;  // given before the product was changed: to be looked at again
};
FixtureDetails fixtureDetails(const Document& document, const FixtureInfo& fixture);
FixtureDetails fixtureDetails(const Object& object, const FixtureInfo& fixture);
// `change` (JSON): "tap" {side_mm, back_mm, height_mm}, "drain" {side_mm, back_mm}, "reheat_outlet" {side_mm, back_mm,
// height_mm} (a unit bath's only), "position_source". Keys left out stay; null
// (or "") takes that one away. One undo step.
Status setFixtureOutlets(Modeler& modeler, const ObjectId& id, const std::string& change);
// 「右 100・背から 50・高さ 850」; empty: 未入力. `height`: whether it has one (a tap, a 追焚きの口).
std::string fixtureOutletText(const FixtureOutlet& outlet, bool height);

// What the rules compare for one fixture: its room and, for a unit bath, the room's inner size along its sides with
// 据付必要寸法; for a toilet, with 取付最小スペース (a guide value). state: 参考値内 / 要確認 / 目安より狭い / 未評価 / ""
// (nothing to compare).
struct FixtureCheck {
  ObjectId fixture, room;
  std::string roomName, roomLevel;
  double roomW = 0, roomD = 0;  // the room's inner size across and along the fixture's front (0: not known)
  bool rectangular = true;
  std::string state, text;
};
std::vector<FixtureCheck> fixtureChecks(const Document& document);

// Lane trialwalk2: the door (or opening without a leaf) the fixture stands before, as 「戸 WD1」: its outline is within 450 mm
// of the wall over the door's width. Empty: none. A unit bath, which fills its room to the door, is left out. A hint for the
// person placing it, not a rule.
// Lane examplefix2: `clearMm` from the wall, over `touchMm` of the width or more.
std::string doorBehindFixture(const Document& document, const ObjectId& fixture, double clearMm = 450.0, double touchMm = 50.0);

// Stage 3 (平面): the fixtures placed, the unit baths' rooms and the toilets' rooms (rows only when there are some).
std::vector<PermitCheck> fixturePlanChecks(const Document& document);
// Stage 4 (室): 令第28条 for every room with a toilet placed in it (a row only when there is one).
std::vector<PermitCheck> toiletRoomChecks(const Document& document);
// Lane permitread2: the same on the 採光・換気計算表: the toilets with a window, and 要確認 for each one without (its fan or none).
std::vector<std::string> toiletRoomNotes(const Document& document);

// For the AI: the catalog (kinds and families; with `kind` its products; with `product` one product) and the fixtures
// placed with their rooms and checks.
std::string fixtureCatalogJson(const std::string& kind = {}, const std::string& product = {});
std::string fixturesJson(const Document& document);
std::string fixtureJson(const Document& document, const ObjectId& id);

}  // namespace sbr::doc

namespace sbr::draw {
// The plan symbol of a fixture at its true size (model mm): `at` its centre, `front` the way it faces, both in the
// view's plane.
std::vector<Item> fixtureSymbol(const doc::FixtureProduct& product, const gp_Pnt2d& at, const gp_Vec2d& front, bool mirrored);
}  // namespace sbr::draw
