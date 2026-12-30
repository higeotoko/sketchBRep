// Lane detailrest3 (docs/lanes/detailrest3.md): the fields round a door, a fence's footing, the bath's 追焚きの口, a pipe's places in the structure.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMouseEvent>
#include <QTableWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTimer>
#include <Bnd_Box.hxx>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class DetailRest3Gui : public QObject {
  Q_OBJECT
  static json ok(api::CommandApi& api, const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
    return r.value("result", json());
  }
  static void whenDialog(QObject* owner, std::function<void(QDialog*)> step, const QString& name = QStringLiteral("siteFenceDialog")) {
    auto* timer = new QTimer(owner);
    connect(timer, &QTimer::timeout, owner, [timer, step, name] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != name) return;
      timer->stop();
      timer->deleteLater();
      step(dialog);
      dialog->reject();
    });
    timer->start(50);
  }

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aDoorHasItsFields() {
    app::MainWindow w;
    w.resize(1400, 1000);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const std::string wall = ok(api, "create_wall", {{"points", {{0, 2000}, {3000, 2000}}}, {"type", "interior_board"}, {"height", 2700}}).at("ids").at(0);
    ok(api, "place_openings", {{"host", wall}, {"at", {1500, 2000, 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
    ok(api, "set_opening_fittings", {{"host", wall}, {"openings", {1}}, {"fitting", {{"type", "swing_single"}}}});
    w.setSelection({wall});
    const auto spin = [&](const char* key) { return w.findChild<QDoubleSpinBox*>(QStringLiteral("opening_%1_1").arg(QLatin1String(key))); };
    const auto combo = [&](const char* key) { return w.findChild<QComboBox*>(QStringLiteral("opening_%1_1").arg(QLatin1String(key))); };
    const auto give = [&](const char* key, double v) {
      QTRY_VERIFY(spin(key));
      spin(key)->setValue(v);
      emit spin(key)->editingFinished();
      QTest::qWait(400);  // (the panel is made again)
    };
    const auto choose = [&](const char* key, const char* data) {
      QTRY_VERIFY(combo(key));
      const int at = combo(key)->findData(QString::fromLatin1(data));
      QVERIFY(at >= 0);
      combo(key)->setCurrentIndex(at);
      emit combo(key)->activated(at);
      QTest::qWait(400);
    };
    const auto kept = [&] { return json::parse(m.document().find(wall)->attributes.at("opening_fittings")).begin().value(); };
    QTRY_VERIFY(spin("undercut"));
    QVERIFY(spin("undercut")->text().contains(QStringLiteral("未入力")));
    QVERIFY(!spin("threshold_height")->isEnabled() && !spin("casing_width")->isEnabled());  // of what is not said to be there
    give("undercut", 0);  // none: given
    QVERIFY(kept().contains("undercut"));
    give("undercut", 10);
    choose("threshold", "shikii");
    give("threshold_height", 3);
    give("threshold_width", 100);
    choose("casing", "yes");
    give("casing_width", 60);
    give("casing_thickness", 12);
    auto* material = w.findChild<QLineEdit*>(QStringLiteral("opening_frame_material_1"));
    QVERIFY(material);
    material->setText(QStringLiteral("スプルス"));
    emit material->editingFinished();
    QTest::qWait(400);
    QCOMPARE(QString::fromStdString(kept().dump()),
             QString::fromStdString(json({{"type", "swing_single"}, {"hinge", kept().value("hinge", "")}, {"swing", kept().value("swing", "")}, {"undercut", 10.0}, {"threshold", "shikii"},
                                          {"threshold_height", 3.0}, {"threshold_width", 100.0}, {"casing", "yes"}, {"casing_width", 60.0}, {"casing_thickness", 12.0},
                                          {"frame_material", "スプルス"}}).dump()));
    if (qEnvironmentVariableIsSet("SBR_SHOT")) w.grab().save(qEnvironmentVariable("SBR_SHOT"));
    choose("threshold", "none");  // its sizes go with it
    QVERIFY(!kept().contains("threshold_height") && !kept().contains("threshold_width"));
    QVERIFY(!spin("threshold_height")->isEnabled());
  }

  void aFenceAloneHasItsFooting() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    ok(api, "set_site_fences", {{"fences", {{{"points", {{0, 0}, {5000, 0}}}, {"structure", "fence"}, {"fence_height_mm", 1200}}}}});
    bool enabled = false, wall = true;
    whenDialog(&w, [&](QDialog* d) {
      const auto box = [&](const char* name) { return d->findChild<QDoubleSpinBox*>(QString::fromLatin1(name)); };
      enabled = box("siteFenceFootingWidth")->isEnabled() && box("siteFenceFootingDepth")->isEnabled() && box("siteFenceEmbedment")->isEnabled();
      wall = box("siteFenceThickness")->isEnabled();
      box("siteFenceFootingWidth")->setValue(200);
      box("siteFenceFootingDepth")->setValue(450);
      box("siteFenceEmbedment")->setValue(450);
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    w.findChild<QAction*>(QStringLiteral("siteFenceAction"))->trigger();
    QVERIFY(enabled && !wall);
    const json f = json::parse(m.document().settings().siteFences)["fences"][0];
    QCOMPARE(f.value("footing_width_mm", 0.0), 200.0);
    QCOMPARE(f.value("footing_depth_mm", 0.0), 450.0);
    QCOMPARE(f.value("embedment_mm", 0.0), 450.0);
  }

  void theBathAndThePipe() {
    app::MainWindow w;
    w.resize(1400, 1000);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    ok(api, "place_fixture", {{"product", "lidea-1616"}, {"position", {1800, -4000, 0}}, {"front", {0, -1}}});
    const std::string bath = doc::fixturesIn(m.document()).front().id;
    w.setSelection({bath});
    const auto field = [&](const char* name) { return w.findChild<QLineEdit*>(QString::fromLatin1(name)); };
    QTRY_VERIFY(field("fixture_reheat_outlet_side_mm"));
    field("fixture_reheat_outlet_side_mm")->setText(QStringLiteral("300"));
    emit field("fixture_reheat_outlet_side_mm")->editingFinished();
    QTest::qWait(400);
    QVERIFY(field("fixture_reheat_outlet_height_mm"));
    const auto d = doc::fixtureDetails(m.document(), doc::fixturesIn(m.document()).front());
    QVERIFY(d.reheat.side && std::abs(*d.reheat.side - 300) < 0.5);
    // A pipe through a column says so in its properties.
    ok(api, "generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    gp_Pnt at;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "column") {
        double x0, y0, z0, x1, y1, z1;
        m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
        at = gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2);
        break;
      }
    ok(api, "set_pipe_run", {{"system", "water"}, {"points", {{at.X() - 500, at.Y(), at.Z()}, {at.X() + 500, at.Y(), at.Z()}}}});
    w.setSelection({doc::pipeRunsIn(m.document()).front().id});
    QTRY_VERIFY(w.findChild<QLabel*>(QStringLiteral("pipeRunClashes")));
    const QString said = w.findChild<QLabel*>(QStringLiteral("pipeRunClashes"))->text();
    QVERIFY2(said.contains(QStringLiteral("要確認")) && said.contains(QStringLiteral("柱")), qPrintable(said));
  }
};

QTEST_MAIN(DetailRest3Gui)
#include "test_detailrest3_gui.moc"
