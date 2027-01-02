// Lane nobori4 (docs/lanes/nobori4.md): the room's 天井の形 (水平／勾配) in the properties panel, the made ceiling
// following it at once (3D), its average shown, one undo back; the roof's 屋根の構成 offering 登り梁・野地直張り and the
// button that fits the 垂木 layer to the frame's 垂木.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
using namespace sbr;
using json = nlohmann::json;

class Nobori4Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void slopedCeilingFromThePanel() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto call = [&](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 400).c_str());
      return r.value("result", json::object());
    };
    // A one-storey house 6 x 4 bays: walls, a room, a 切妻 with 垂木 (和小屋, 垂木 50×75).
    const json f = call("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"sections", {{"rafter", "TIMBER-50x75"}}}}},
                                           {"preview", false}, {"expected_revision", m.history().revision()}});
    double eave = 0;
    for (const auto& l : m.levels())
      if (l.id == f.at("levels").at("eave_top").get<std::string>()) eave = l.elevation;
    const double X = 6 * 910, Y = 4 * 910;
    call("create_wall", {{"points", {{0, 0}, {X, 0}, {X, Y}, {0, Y}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
    const std::string room = call("create_room", {{"at", {X / 2 + 100, Y / 2 + 100}}, {"name", "居間"}}).at("id");
    const std::string roof = call("create_roof", {{"outline", json::array({{0, 0}, {X, 0}, {X, Y}, {0, Y}})}, {"kind", "gable"},
                                                  {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}})
                                 .at("id");
    call("set_roof_type", {{"ids", {roof}}, {"type", "slate"}});
    call("generate_frame", {{"inputs", json::object()}, {"replace", f.at("frame")}, {"preview", false},
                            {"expected_revision", m.history().revision()}});
    call("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
    call("make_ceilings", json::object());
    const auto ceiling = [&]() -> const doc::Object* {
      for (const auto& o : m.document().objects())
        if (o.attributes.count("kind") && o.attributes.at("kind") == "ceiling") return &o;
      return nullptr;
    };
    QVERIFY(ceiling());
    QVERIFY(!ceiling()->attributes.count("ceiling_shape"));
    // The room's panel: 天井の形 水平 → 勾配: the board is made again along the roof, its average shown.
    w.setSelection({room});
    QApplication::processEvents();
    auto* shape = w.findChild<QComboBox*>(QStringLiteral("roomFinish_ceiling_shape"));
    QVERIFY(shape);
    QCOMPARE(shape->currentData().toString(), QStringLiteral("flat"));
    shape->setCurrentIndex(1);
    emit shape->activated(1);
    QTest::qWait(100);
    QVERIFY(ceiling());
    QCOMPARE(QString::fromStdString(ceiling()->attributes.at("ceiling_shape")), QStringLiteral("sloped"));
    auto* info = w.findChild<QLabel*>(QStringLiteral("roomFinish_sloped_info"));
    QVERIFY(info);
    QVERIFY2(info->text().contains(QStringLiteral("平均")), qPrintable(info->text()));
    QVERIFY2(info->text().contains(QStringLiteral("屋根の下面に沿う")), qPrintable(info->text()));
    if (const QByteArray shots = qgetenv("SBR_NOBORI_SHOTS"); !shots.isEmpty()) {
      json hidden = json::array({roof});  // the roof and the walls out of the way, to see the ceiling under the 垂木
      for (const auto& o : m.document().objects())
        if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") hidden.push_back(o.id);
      w.aiBridge()->execute(json{{"command", "hide"}, {"args", {{"ids", hidden}}}}.dump());
      w.aiBridge()->execute(json{{"command", "set_view"}, {"args", {{"view", "iso"}}}}.dump());
      w.aiBridge()->execute(json{{"command", "set_view"}, {"args", {{"view", "fit"}, {"ids", {ceiling()->id}}}}}.dump());
      QTest::qWait(500);
      const json shot = json::parse(w.aiBridge()->execute(json{{"command", "capture_view"}, {"args", json::object()}}.dump()));
      if (shot.value("ok", false))
        QFile::copy(QString::fromStdString(shot.at("result").at("image_path").get<std::string>()),
                    QString::fromLocal8Bit(shots) + QStringLiteral("/sloped_ceiling_3d.png"));
      w.grab().save(QString::fromLocal8Bit(shots) + QStringLiteral("/sloped_ceiling_window.png"));
      w.aiBridge()->execute(json{{"command", "undo"}, {"args", json::object()}}.dump());  // the hide taken back
      w.setSelection({room});
      QApplication::processEvents();
    }
    // One undo: flat again.
    QVERIFY(json::parse(api.execute(json{{"command", "undo"}, {"args", json::object()}}.dump())).value("ok", false));
    QVERIFY(ceiling());
    QVERIFY(!ceiling()->attributes.count("ceiling_shape"));
    // The roof's panel: 登り梁・野地直張り offered; the 垂木 layer fitted to the frame's 50×75.
    w.setSelection({roof});
    QApplication::processEvents();
    auto* build = w.findChild<QComboBox*>(QStringLiteral("roofBuildUp"));
    QVERIFY(build);
    QVERIFY(build->findData(QStringLiteral("slate_nobori")) >= 0);
    auto* fit = w.findChild<QPushButton*>(QStringLiteral("roofFitRafterLayer"));
    QVERIFY(fit);
    QVERIFY2(fit->isEnabled() && fit->text().contains(QStringLiteral("75")), qPrintable(fit->text()));
    fit->click();
    QTest::qWait(100);
    bool fitted = false;
    const json roofInfo = call("roof_info", {{"id", roof}});
    for (const auto& l : roofInfo.value("layers", json::array()))
      fitted |= l.at("name") == "垂木（小屋組）" && std::abs(l.at("thickness").get<double>() - 75) < 1e-9;
    QVERIFY(fitted);
  }
};
QTEST_MAIN(Nobori4Gui)
#include "test_nobori4_gui.moc"
