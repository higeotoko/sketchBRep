// docs/lanes/smallrules.md: the standard buttons of the app's dialogs in Japanese (TimberFrameDialog's Cancel) and still
// found by the AI by their English names; ui_list lists the items of a menu filled when it opens (表示 > グリッドと作業軸);
// a tile roof's 瓦の形 / 平部のくぎ等 and a room's 天井なし in the properties, one undo step each.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Roofing.h"
using namespace sbr;
using json = nlohmann::json;

class SmallRulesGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void standardButtonsAreJapaneseAndFoundByTheirEnglishNames() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QDialogButtonBox box(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Close | QDialogButtonBox::Discard);
    QCOMPARE(box.button(QDialogButtonBox::Cancel)->text(), QStringLiteral("キャンセル"));
    QCOMPARE(box.button(QDialogButtonBox::Close)->text(), QStringLiteral("閉じる"));
    QCOMPARE(box.button(QDialogButtonBox::Discard)->text(), QStringLiteral("破棄"));
    QCOMPARE(box.button(QDialogButtonBox::Ok)->text(), QStringLiteral("OK"));
    // 木造架構を作成: its Cancel is キャンセル; the AI presses it by "Cancel".
    app::AiBridge* bridge = w.aiBridge();
    bridge->setDebugMode(true);
    const auto run = [&](const json& request) { return json::parse(bridge->execute(request.dump())); };
    QString cancelText;
    json pressed;
    QTimer::singleShot(500, &w, [&] {
      if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
        if (auto* buttons = dialog->findChild<QDialogButtonBox*>())
          if (auto* cancel = buttons->button(QDialogButtonBox::Cancel)) cancelText = cancel->text();
      pressed = run({{"command", "ui_click"}, {"args", {{"widget", "Cancel"}}}});
    });
    auto* timber = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(timber);
    timber->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(!pressed.is_null() && !QApplication::activeModalWidget(), 10000);
    QCOMPARE(cancelText, QStringLiteral("キャンセル"));
    QVERIFY2(pressed["ok"].get<bool>(), pressed.dump().c_str());
  }

  void menusFilledWhenOpenedAreListed() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    app::AiBridge* bridge = w.aiBridge();
    bridge->setDebugMode(true);
    const json r = json::parse(bridge->execute(
        json{{"command", "ui_list"}, {"args", {{"window", "main"}, {"menus", true}, {"filter", "グリッドと作業軸"}}}}.dump()));
    QVERIFY2(r["ok"].get<bool>(), r.dump().c_str());
    int items = 0;
    for (const auto& item : r["result"]["menu_items"])
      if (item["path"].get<std::string>().rfind("表示/グリッドと作業軸/", 0) == 0) ++items;
    QVERIFY2(items > 0, r.dump().c_str());
  }

  void tilesAndNoCeilingInTheProperties() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "1FL", 0}}));
    QVERIFY(m.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"region", "jp-14100"}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
    const std::string room = ok("create_room", {{"at", {3000, 3000}}, {"name", "居間"}})["id"];
    const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"},
                                                {"height", 2800}, {"pitch", 4}, {"eave", 300}})["id"];
    ok("set_roof_type", {{"ids", {roof}}, {"type", "clay_tile"}});
    w.setSelection({roof});
    QComboBox* shape = nullptr;
    QTRY_VERIFY((shape = w.findChild<QComboBox*>(QStringLiteral("roofTileShape"))) != nullptr);
    auto steps = m.history().undoCount();
    shape->setCurrentIndex(shape->findData(QStringLiteral("F")));
    emit shape->activated(shape->currentIndex());
    QTRY_COMPARE(m.document().find(roof)->attributes.count("tile_shape"), std::size_t(1));
    QCOMPARE(m.document().find(roof)->attributes.at("tile_shape"), std::string("F"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QComboBox* nails = nullptr;
    QTRY_VERIFY((nails = w.findChild<QComboBox*>(QStringLiteral("roofTileNails"))) != nullptr);
    nails->setCurrentIndex(nails->findData(QStringLiteral("2")));
    emit nails->activated(nails->currentIndex());
    QTRY_COMPARE(doc::tileFastening(m.document(), *m.document().find(roof)).state, std::string("参考値内"));

    w.setSelection({room});
    QCheckBox* none = nullptr;
    QTRY_VERIFY((none = w.findChild<QCheckBox*>(QStringLiteral("roomFinish_no_ceiling"))) != nullptr);
    QVERIFY(none->isEnabled());
    steps = m.history().undoCount();
    none->click();
    QTRY_VERIFY(doc::roomFinishOf(*m.document().find(room)).noCeiling);
    QCOMPARE(m.history().undoCount(), steps + 1);
  }
};

// The AI bridge of the windows made here gets a name of its own (docs/204).
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-smallrules-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(SmallRulesGui)
#include "test_smallrules_gui.moc"
