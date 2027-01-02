// Lane gui2 (docs/453 §2.3, docs/455 §6, docs/lanes/gui2.md): what was MCP-only gets its place on the screen, calling the
// same commands as the AI:
// - 耐力壁を外す: on a member made for the bearing wall (a brace) and on the drawn wall it is in (remove_bearing_wall,
//   one undo step);
// - the window 木造 › 耐力壁を入れる... chooses a 面材's material and nail as the panel does (add_bearing_wall's panel);
// - a frame made from walls the walls no longer match is told where the walls and the members are, with 「壁から架構を
//   作り直す」 (frame_from_walls' stale);
// - a member clicked tells what it was made with that asks to be looked at: an interior wall's stud with no 横架材 over it
//   (no_head), a beam under the second storey's column (要確認 and why) - the same as member_info's frame_notes;
// - wave 1's inputs in the timber frame window (roof_braces, bath_floors, floor_beams, sections.floor_secondary_beam) and
//   the foundation window (passages_auto): written only away from the default, shown again from the frame / plan.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;
json call(api::CommandApi& api, const std::string& command, json args) {
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
json apply(api::CommandApi& api, const std::string& command, json args) {
  args["preview"] = true;
  const json preview = call(api, command, args);
  args["preview"] = false;
  args["expected_revision"] = preview.value("revision", json(-1));
  return call(api, command, args);
}
double level(const doc::Modeler& m, const std::string& suffix) {
  for (const auto& l : m.document().settings().levels)
    if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0) return l.elevation;
  return 0;
}
// the row's widget in the properties panel now (a panel rebuilt removes its rows at once; the panel's dock may be a
// tab behind another, so its widgets are not asked to be visible)
template <typename T>
T* shown(QWidget& w, const QString& name) {
  const auto all = w.findChildren<T*>(name);
  return all.isEmpty() ? nullptr : all.back();
}
void whenDialog(const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    for (QWidget* top : QApplication::topLevelWidgets())  // (「耐力壁を入れる」 stays beside the view: lane blankwalk5)
      if (!dialog && top->isVisible() && top->objectName() == name) dialog = qobject_cast<QDialog*>(top);
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
QTimer* failOnMessageBoxes(QString* said) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [said] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(200);
  return timer;
}
int frames(const doc::Modeler& m) {
  int n = 0;
  for (const auto& o : m.document().objects())
    if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) ++n;
  return n;
}
std::string frameOf(const doc::Modeler& m) {
  for (const auto& o : m.document().objects())
    if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) return o.id;
  return {};
}
json manifestOf(const doc::Modeler& m, const std::string& frame) {
  return json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame);
}
std::string withKey(const doc::Modeler& m, const std::string& key) {
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key") && o.attributes.at("frame_key") == key) return o.id;
  return {};
}
// a grid frame, the outer walls of its first storey and the wall calculation (as lane facepanel's test)
std::string braceHouse(app::MainWindow& w, api::CommandApi& api) {
  auto& m = w.modeler();
  if (!m.generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":2,"braces":[{"storey":1,"from":[0,0],"to":[1,0]},{"storey":1,"from":[0,0],"to":[0,1]}]}})"))
    return {};
  const double fl1 = level(m, "1FL"), fl2 = level(m, "2FL");
  const json outer = call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                               {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
  const json floor = {{"id", "1"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                      {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  json floor2 = floor;
  floor2["id"] = "2";
  call(api, "set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                                 {"input_basis", "GUI テストの仮想入力"}, {"floors", {floor, floor2}}, {"walls", json::array()}}}});
  return outer.at("ids")[0];
}
std::size_t bearingWallCount(api::CommandApi& api) { return call(api, "bearing_walls", json::object()).value("walls", json::array()).size(); }
// lane wallframe2's house: an interior wall of the second storey with no 小屋梁 over most bays (no_head), the second
// storey's outline over a room of the first (its columns stand on beams: 要確認 with no timber given)
void wallHouse(api::CommandApi& api) {
  const auto wall = [&](json points, double base, double height) {
    call(api, "create_wall", {{"points", points}, {"type", "interior_board"}, {"base", base}, {"height", height}});
  };
  call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                            {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
  wall(json::array({{3 * M, 0}, {3 * M, 4 * M}}), FL1, FL2 - FL1);
  call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {4 * M, 4 * M}, {4 * M, 0}, {0, 0}})},
                            {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
  wall(json::array({{0, 2 * M}, {2 * M, 2 * M}}), FL2, PLATE - FL2);
  wall(json::array({{1.5 * M, 0}, {1.5 * M, 2 * M}}), FL2, PLATE - FL2);
  call(api, "create_roof", {{"outline", json::array({{0, 0}, {4 * M, 0}, {4 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                            {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  const json low = call(api, "create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "shed"},
                                             {"height", FL2}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"fall", {1, 0}}});
  call(api, "cut_roof_by_upper_storey", {{"id", low.at("id")}});
}
}  // namespace

class Gui2 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // 耐力壁を外す: from the drawn wall it is in, and from its brace (one undo step each; Ctrl+Z puts it back).
  void aBearingWallIsTakenAwayFromItsWallOrItsBrace() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const std::string west = braceHouse(w, api);
    QVERIFY(!west.empty());
    const json put = apply(api, "add_bearing_wall", {{"wall", west}, {"from", "X1/Y2"}, {"to", "X1/Y3"}, {"kind", "brace_45x90"}, {"verified", true}});
    const std::string id = put.value("id", std::string());
    QVERIFY2(!id.empty(), put.dump().substr(0, 400).c_str());
    QCOMPARE(bearingWallCount(api), std::size_t(1));

    // the wall: its bearing walls listed, each with 外す
    w.setSelection({west});
    QApplication::processEvents();
    auto* remove = shown<QPushButton>(w, QStringLiteral("bearingWallRemove"));
    QVERIFY(remove);
    QCOMPARE(remove->property("bearingWall").toString(), QString::fromStdString(id));
    const auto steps = m.history().undoCount();
    remove->click();
    QTRY_COMPARE(bearingWallCount(api), std::size_t(0));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(w.statusText().contains(QStringLiteral("外しました")));
    QVERIFY(m.undo());
    QCOMPARE(bearingWallCount(api), std::size_t(1));

    // its brace: 「この部材の知らせ」 says what it was made for, and 耐力壁を外す
    std::string brace;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("bearing_wall") && o.attributes.at("bearing_wall") == id && o.attributes.count("kind") &&
          o.attributes.at("kind").find("brace") != std::string::npos)
        brace = o.id;
    QVERIFY(!brace.empty());
    w.setSelection({brace});
    QApplication::processEvents();
    auto* told = shown<QLabel>(w, QStringLiteral("frameMemberBearingWall"));
    QVERIFY(told && told->text().contains(QString::fromStdString(id)));
    remove = shown<QPushButton>(w, QStringLiteral("bearingWallRemove"));
    QVERIFY(remove);
    remove->click();
    QTRY_COMPARE(bearingWallCount(api), std::size_t(0));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(!m.document().find(brace));
  }

  // The window 木造 › 耐力壁を入れる... chooses the 面材's material and nail as the panel does.
  void aPanelWallFromTheWindowWithItsNail() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const std::string west = braceHouse(w, api);
    QVERIFY(!west.empty());
    w.setSelection({west});
    QApplication::processEvents();
    bool seen = false;
    whenDialog(QStringLiteral("bearingWallDialog"), [&](QDialog* d) {
      auto* interval = d->findChild<QComboBox*>(QStringLiteral("bearingWallDialogInterval"));
      auto* kind = d->findChild<QComboBox*>(QStringLiteral("bearingWallDialogKind"));
      auto* material = d->findChild<QComboBox*>(QStringLiteral("bearingWallDialogPanelMaterial"));
      auto* nail = d->findChild<QComboBox*>(QStringLiteral("bearingWallDialogPanelNail"));
      auto* verified = d->findChild<QCheckBox*>(QStringLiteral("bearingWallDialogVerified"));
      if (!interval || !kind || !material || !nail || !verified) {
        d->reject();
        return;
      }
      kind->setCurrentIndex(kind->findData(QStringLiteral("brace_45x90")));
      const bool braceHasNone = !material->isEnabled();
      kind->setCurrentIndex(kind->findData(QStringLiteral("plywood_cn50_75_9")));
      seen = braceHasNone && material->isEnabled() && material->count() == 2 && nail->count() == 2 &&
             nail->itemText(1).contains(QStringLiteral("CNZ50"));
      nail->setCurrentIndex(1);
      for (int k = 0; k < interval->count(); ++k)
        if (interval->itemText(k).contains(QStringLiteral("Y2〜X1/Y3"))) interval->setCurrentIndex(k);
      verified->setChecked(true);
      d->accept();
    });
    const auto steps = m.history().undoCount();
    w.findChild<QAction*>(QStringLiteral("bearingWallAction"))->trigger();
    QVERIFY(seen);
    QTRY_COMPARE(m.history().undoCount(), steps + 1);
    const json walls = call(api, "bearing_walls", json::object()).at("walls");
    QCOMPARE(walls.size(), std::size_t(1));
    QCOMPARE(walls[0].value("kind", std::string()), std::string("plywood_cn50_75_9"));
    QVERIFY2(walls[0].at("panel").dump().find("CNZ50") != std::string::npos, walls[0].at("panel").dump().c_str());
    QVERIFY(!walls[0].value("panel_sheets", json::array()).empty());
  }

  // A frame made from walls, a wall added after: told on the wall and on a member, made again from the button.
  void aStaleFrameIsToldAndMadeAgain() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json outer = call(api, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                                 {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    const std::string south = outer.at("ids")[3];
    apply(api, "generate_frame", {{"from_walls", true}});
    QCOMPARE(frames(m), 1);
    w.setSelection({south});
    QApplication::processEvents();
    QVERIFY(!shown<QLabel>(w, QStringLiteral("wallFrameStale")));  // fresh: nothing said
    // a new interior wall: the walls no longer read as they did
    const json inner = call(api, "create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"},
                                                 {"height", 2700}, {"base", 600}});
    w.setSelection({inner.at("ids")[0].get<std::string>()});
    QApplication::processEvents();
    auto* stale = shown<QLabel>(w, QStringLiteral("wallFrameStale"));
    QVERIFY(stale);
    QVERIFY(stale->text().contains(QStringLiteral("変わっています")));
    // the status bar says it too, wherever the person looks (a moment after the edit)
    auto* chip = w.findChild<QPushButton*>(QStringLiteral("wallFrameStaleChip"));
    QVERIFY(chip);
    QTRY_VERIFY(chip->isVisible());
    // a member of the frame says it too, with the button
    std::string column;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.count("kind") && o.attributes.at("kind") == "column") column = o.id;
    QVERIFY(!column.empty());
    w.setSelection({column});
    QApplication::processEvents();
    QVERIFY(shown<QLabel>(w, QStringLiteral("wallFrameStale")));
    auto* remake = shown<QPushButton>(w, QStringLiteral("wallFrameStaleRemake"));
    QVERIFY(remake);
    const auto steps = m.history().undoCount();
    remake->click();
    QTRY_VERIFY(w.hasPendingProposal());  // lane frame5 (N3-01): previewed first, then applied
    w.applyProposal();
    QTRY_COMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(frames(m), 1);
    QVERIFY(!call(api, "frame_from_walls", json::object()).at("frames")[0].at("stale").get<bool>());
    w.setSelection({south});
    QApplication::processEvents();
    QVERIFY(!shown<QLabel>(w, QStringLiteral("wallFrameStale")));
    QTRY_VERIFY(!chip->isVisible());
  }

  // A member clicked tells what it was made with: a stud with no 横架材 over its head (no_head) and a beam under a
  // second storey's column (要確認 and why), the same as member_info's frame_notes.
  void aMembersNotesAreShownWhenClicked() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    wallHouse(api);
    const json made = apply(api, "generate_frame", {{"from_walls", true}});
    QCOMPARE(frames(m), 1);
    const json manifest = manifestOf(m, frameOf(m));
    QVERIFY2(manifest.contains("member_notes"), made.value("interior_studs", json()).dump().substr(0, 600).c_str());
    const std::string studKey = manifest.at("member_notes").begin().key();
    const std::string stud = withKey(m, studKey + "/0");  // the stud's (first) piece
    QVERIFY(!stud.empty());
    w.setSelection({stud});
    QApplication::processEvents();
    auto* note = shown<QLabel>(w, QStringLiteral("frameMemberNote"));
    QVERIFY(note);
    QCOMPARE(note->property("code").toString(), QStringLiteral("no_head"));
    QVERIFY(note->text().contains(QStringLiteral("横架材がありません")));
    const json info = call(api, "member_info", {{"id", stud}});
    QCOMPARE(info.at("frame_notes").at("notes")[0].value("code", std::string()), std::string("no_head"));
    // a beam asked about (no timber given: 要確認)
    std::string beamKey;
    for (const auto& b : manifest.at("inputs").at("from_walls").value("beams", json::array()))
      if (b.value("status", std::string()) == "要確認" && !b.value("beams", json::array()).empty())
        beamKey = b.at("beams")[0].get<std::string>();
    QVERIFY2(!beamKey.empty(), manifest.at("inputs").at("from_walls").value("beams", json()).dump().substr(0, 600).c_str());
    const std::string beam = withKey(m, beamKey);
    QVERIFY(!beam.empty());
    w.setSelection({beam});
    QApplication::processEvents();
    bool asked = false;
    for (auto* l : w.findChildren<QLabel*>(QStringLiteral("frameMemberNote")))
      asked = asked || (l->property("code").toString() == QStringLiteral("upper_beam") &&
                        l->text().contains(QStringLiteral("要確認")));
    QVERIFY(asked);
  }

  // Wave 1's inputs in the timber frame window: away from the default they are written, shown again, and back to the
  // default they go (merge-patch null).
  void theFrameWindowTakesWaveOneInputs() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    QTimer* boxTimer = failOnMessageBoxes(&boxes);
    const auto made = m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":3,"storeys":2}})");
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    const auto inputs = [&] { return manifestOf(m, frame).at("inputs"); };
    const auto run = [&](std::function<bool(QDialog*)> step) {
      w.setSelection({frame});
      bool seen = false;
      whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
        seen = step(dialog);
        if (!seen) {
          dialog->reject();
          return;
        }
        dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"))->click();
      });
      w.findChild<QAction*>(QStringLiteral("timberFrameAction"))->trigger();
      if (!seen || !w.hasPendingProposal()) return false;
      w.applyProposal();
      return !w.hasPendingProposal();
    };
    struct Rows {
      QCheckBox* braces;
      QComboBox *bath, *beams, *secondary, *storeys;
    };
    const auto rows = [](QDialog* d) {
      return Rows{d->findChild<QCheckBox*>(QStringLiteral("timberRoofBraces")), d->findChild<QComboBox*>(QStringLiteral("timberBathFloors")),
                  d->findChild<QComboBox*>(QStringLiteral("timberFloorBeams")),
                  d->findChild<QComboBox*>(QStringLiteral("timberSecondaryBeamSection")),
                  d->findChild<QComboBox*>(QStringLiteral("timberStoreys"))};
    };
    // 1. the defaults; 1 storey: the second floor's beams off. Choose away from them.
    QVERIFY2(run([&](QDialog* d) {
               const Rows r = rows(d);
               if (!r.braces || !r.bath || !r.beams || !r.secondary || !r.storeys) return false;
               bool good = r.braces->isChecked() && r.bath->currentData().toString() == QStringLiteral("auto") &&
                           r.beams->currentData().toString() == QStringLiteral("main_and_secondary") && r.secondary->isEnabled() &&
                           r.secondary->currentData().toString().isEmpty() && !r.braces->toolTip().isEmpty();
               r.storeys->setCurrentIndex(r.storeys->findData(1));
               good = good && !r.beams->isEnabled() && !r.secondary->isEnabled();
               r.storeys->setCurrentIndex(r.storeys->findData(2));
               r.braces->setChecked(false);
               r.bath->setCurrentIndex(r.bath->findData(QStringLiteral("none")));
               r.beams->setCurrentIndex(r.beams->findData(QStringLiteral("grid")));
               good = good && !r.secondary->isEnabled();
               return good;
             }),
             qPrintable(w.lastError() + boxes));
    json in = inputs();
    QCOMPARE(in.value("roof_braces", json()), json(false));
    QCOMPARE(in.value("bath_floors", json()), json(false));
    QCOMPARE(in.value("floor_beams", json()), json("grid"));
    // 2. shown again; back to the defaults, with a 小梁's section chosen
    std::string section;
    QVERIFY2(run([&](QDialog* d) {
               const Rows r = rows(d);
               if (!r.braces) return false;
               const bool good = !r.braces->isChecked() && r.bath->currentData().toString() == QStringLiteral("none") &&
                                 r.beams->currentData().toString() == QStringLiteral("grid");
               r.braces->setChecked(true);
               r.bath->setCurrentIndex(r.bath->findData(QStringLiteral("auto")));
               r.beams->setCurrentIndex(r.beams->findData(QStringLiteral("main_and_secondary")));
               r.secondary->setCurrentIndex(r.secondary->findData(QStringLiteral("TIMBER-105x180")) >= 0
                                                ? r.secondary->findData(QStringLiteral("TIMBER-105x180"))
                                                : 2);
               section = r.secondary->currentData().toString().toStdString();
               return good && r.secondary->isEnabled() && !section.empty();
             }),
             qPrintable(w.lastError() + boxes));
    in = inputs();
    QVERIFY2(!in.contains("roof_braces") && !in.contains("bath_floors") && !in.contains("floor_beams"), in.dump().substr(0, 800).c_str());
    QCOMPARE(in.at("sections").value("floor_secondary_beam", std::string()), section);
    boxTimer->stop();
    boxTimer->deleteLater();
  }

  // The foundation window: 人通口を自動で足す (passages_auto) off is written and shown again; on again it goes.
  void theFoundationWindowTakesPassagesAuto() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    QTimer* boxTimer = failOnMessageBoxes(&boxes);
    const auto made = m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":3,"storeys":1,"interior_sills":[{"from":[2,0],"to":[2,3]}]}})");
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    const auto plan = [&] {
      for (const auto& o : m.document().objects())
        if (o.attributes.count("foundation_plan")) return std::make_pair(o.id, json::parse(o.attributes.at("foundation_plan")).at("inputs"));
      return std::make_pair(std::string(), json());
    };
    const auto run = [&](const char* action, std::function<bool(QDialog*)> step) {
      bool seen = false;
      whenDialog(QStringLiteral("foundationDialog"), [&](QDialog* dialog) {
        seen = step(dialog);
        if (!seen) {
          dialog->reject();
          return;
        }
        dialog->findChild<QPushButton*>(QStringLiteral("foundationPreview"))->click();
      });
      w.findChild<QAction*>(QString::fromLatin1(action))->trigger();
      if (!seen || !w.hasPendingProposal()) return false;
      w.applyProposal();
      return !w.hasPendingProposal();
    };
    w.setSelection({frame});
    QVERIFY2(run("foundationMatAction", [&](QDialog* d) {
               auto* automatic = d->findChild<QCheckBox*>(QStringLiteral("foundationPassagesAuto"));
               if (!automatic || !automatic->isChecked() || automatic->toolTip().isEmpty()) return false;
               automatic->setChecked(false);
               return true;
             }),
             qPrintable(w.lastError() + boxes));
    auto [root, in] = plan();
    QVERIFY(!root.empty());
    QCOMPARE(in.value("passages_auto", json()), json(false));
    w.setSelection({root});
    QVERIFY2(run("foundationMatAction", [&](QDialog* d) {
               auto* automatic = d->findChild<QCheckBox*>(QStringLiteral("foundationPassagesAuto"));
               if (!automatic || automatic->isChecked()) return false;
               automatic->setChecked(true);
               return true;
             }),
             qPrintable(w.lastError() + boxes));
    in = plan().second;
    QVERIFY2(!in.contains("passages_auto"), in.dump().substr(0, 600).c_str());
    boxTimer->stop();
    boxTimer->deleteLater();
  }
};

QTEST_MAIN(Gui2)
#include "test_gui2_gui.moc"
