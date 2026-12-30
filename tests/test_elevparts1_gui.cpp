// Lane elevparts1 (docs/lanes/elevparts1.md): the sleeve's diameter and its bars from a pipe's properties.
#include <QtTest/QtTest>
#include <QLabel>
#include <QLineEdit>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class ElevParts1Gui : public QObject {
  Q_OBJECT
  static json ok(api::CommandApi& api, const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
    return r.value("result", json());
  }

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theSleeveIsGivenInThePipesWindow() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json f = ok(api, "generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok(api, "generate_foundation", {{"inputs", {{"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    double top = 0;
    for (const doc::Object& o : m.document().objects())
      if (const auto it = o.attributes.find("foundation_plan"); it != o.attributes.end()) top = json::parse(it->second).at("top_z").get<double>();
    const json line = json::array({{1365, -600, top - 200}, {1365, 900, top - 200}});
    const std::string drain = ok(api, "set_pipe_run", {{"system", "drain"}, {"points", line}, {"size", "100φ"}}).at("id");
    const std::string power = ok(api, "set_pipe_run", {{"system", "power"}, {"points", line}}).at("id");
    w.setSelection({drain});
    const auto field = [&](const char* name) { return w.findChild<QLineEdit*>(QString::fromLatin1(name)); };
    QTRY_VERIFY(field("pipeRun_sleeve"));
    QVERIFY(field("pipeRun_sleeve")->text().isEmpty());
    QVERIFY(field("pipeRun_sleeve")->placeholderText().startsWith(QStringLiteral("未入力")));
    QVERIFY(w.findChild<QLabel*>(QStringLiteral("pipeRunAbout"))->text().contains(QStringLiteral("基礎を貫く所：S1")));
    const auto steps = m.history().undoCount();
    field("pipeRun_sleeve")->setText(QStringLiteral("150φ"));
    emit field("pipeRun_sleeve")->editingFinished();
    const auto run = [&] {
      for (const doc::PipeRun& r : doc::pipeRunsIn(m.document()))
        if (r.id == drain) return r;
      return doc::PipeRun{};
    };
    QTRY_COMPARE(run().sleeve, std::string("150φ"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QTRY_VERIFY(field("pipeRun_sleeve_bars"));
    field("pipeRun_sleeve_bars")->setText(QStringLiteral("斜め 4-D13"));
    emit field("pipeRun_sleeve_bars")->editingFinished();
    QTRY_COMPARE(run().sleeveBars, std::string("斜め 4-D13"));
    QCOMPARE(run().sleeve, std::string("150φ"));
    w.setSelection({power});  // a wire has none
    QTRY_VERIFY(!field("pipeRun_sleeve"));
  }
};
QTEST_MAIN(ElevParts1Gui)
#include "test_elevparts1_gui.moc"
