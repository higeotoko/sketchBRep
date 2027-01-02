// Lane nobori1 (docs/lanes/nobori1.md): the timber frame dialog's 小屋組の形 (和小屋 / 登り梁 buttons per roof zone,
// the 登り梁's choices and their side view), the roof raised in the same proposal when asked, undo, and the 登り梁's
// details in the properties panel.
#include <QtTest/QtTest>
#include <QAbstractButton>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QToolButton>
#include <functional>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
void whenDialog(const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
// The question to raise the roof is answered yes (counted); any other box is told and closed. The timer is the test's
// own and ends with it: one left from the test before answered the next one's question (and counted it nowhere).
void answerBoxes(QTimer* timer, QString* said, int* raised) {
  QObject::connect(timer, &QTimer::timeout, [said, raised] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      if (box->windowTitle() == QStringLiteral("登り梁を桁に載せる")) {
        ++*raised;
        box->button(QMessageBox::Yes)->click();
        return;
      }
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(100);
}
}  // namespace

class NoboriGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void slopedBeamsFromTheDialog() {
    try {
      run();
    } catch (const std::exception& e) {
      QFAIL(e.what());
    }
  }
  // Lane refbuild5: the 桁との仕口 「桁の内側で止め、軒は桁の上の腕木で受ける」: its own choices shown with it only, the roof
  // raised by the 腕木's depth in the same proposal, the panel of one 腕木, one undo.
  void eaveArmsFromTheDialog() {
    try {
      runArms();
    } catch (const std::exception& e) {
      QFAIL(e.what());
    }
  }

 private:
  void runArms() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto call = [&](const std::string& command, const json& args) {
      return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    };
    json r = call("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                     {"expected_revision", m.history().revision()}});
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    const std::string frame = r.at("result").at("frame");
    double eave = 0;
    for (const auto& l : m.levels())
      if (l.id == r.at("result").at("levels").at("eave_top").get<std::string>()) eave = l.elevation;
    r = call("create_roof", {{"outline", json::array({{0, 0}, {6 * 910, 0}, {6 * 910, 4 * 910}, {0, 4 * 910}})}, {"kind", "gable"},
                             {"height", eave}, {"pitch", 4}, {"eave", 600}});
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    const std::string roof = r.at("result").at("id");
    QString boxes;
    int raised = 0;
    QTimer answers;
    answerBoxes(&answers, &boxes, &raised);
    QString wrong = QStringLiteral("the dialog did not open");
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* nobori = dialog->findChild<QToolButton*>(QStringLiteral("timberFraming_main_noboribari"));
      auto* joint = dialog->findChild<QComboBox*>(QStringLiteral("timberNoboriEaveJoint"));
      auto* arms = dialog->findChild<QWidget*>(QStringLiteral("timberNoboriArms"));
      auto* section = dialog->findChild<QComboBox*>(QStringLiteral("timberNoboriArmSection"));
      auto* back = dialog->findChild<QSpinBox*>(QStringLiteral("timberNoboriArmBack"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!nobori || !joint || !arms || !section || !back || !preview) {
        wrong = QStringLiteral("a control is missing");
        return dialog->reject();
      }
      nobori->click();
      wrong = arms->isVisibleTo(dialog) ? QStringLiteral("the arms' choices are shown before they are chosen") : QString();
      joint->setCurrentIndex(joint->findData(QStringLiteral("arms")));
      if (!arms->isVisibleTo(dialog)) wrong = QStringLiteral("the arms' choices are not shown");
      section->setCurrentIndex(section->findData(QStringLiteral("TIMBER-45x90")));
      back->setValue(1300);
      if (const QByteArray shots = qgetenv("SBR_NOBORI_SHOTS"); !shots.isEmpty()) {
        QApplication::processEvents();
        if (auto* box = dialog->findChild<QWidget*>(QStringLiteral("timberRoofFraming"))) box->grab().save(QString::fromLocal8Bit(shots) + QStringLiteral("/dialog_arms.png"));
      }
      preview->click();
    });
    w.setSelection({frame});
    w.findChild<QAction*>(QStringLiteral("timberFrameAction"))->trigger();
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong + boxes));
    QCOMPARE(raised, 1);
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    const json inputs = json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame).at("inputs");
    QCOMPARE(inputs.at("noboribari").at("eave_joint").get<std::string>(), std::string("arms"));
    QCOMPARE(inputs.at("noboribari").at("eave_arm_back").get<double>(), 1300.0);
    QCOMPARE(inputs.at("sections").at("eave_arm").get<std::string>(), std::string("TIMBER-45x90"));
    int beams = 0, armCount = 0;
    std::string one;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end()) {
        beams += k->second == "sloped_beam";
        if (k->second == "eave_arm") ++armCount, one = o.id;
      }
    QVERIFY(armCount > 0);
    QCOMPARE(armCount, beams);
    // raised by the arm's own depth (90 across the slope), not the 登り梁's
    const double height = call("roof_info", {{"id", roof}}).at("result").at("height").get<double>();
    QVERIFY2(height > eave + 90 && height < eave + 100, qPrintable(QString::number(height - eave)));
    if (const QByteArray shots = qgetenv("SBR_NOBORI_SHOTS"); !shots.isEmpty()) {
      call("hide", {{"ids", {roof}}});
      w.aiBridge()->execute(json{{"command", "set_view"}, {"args", {{"view", "iso"}}}}.dump());
      QTest::qWait(500);
      const json shot = json::parse(w.aiBridge()->execute(json{{"command", "capture_view"}, {"args", json::object()}}.dump()));
      if (shot.value("ok", false))
        QFile::copy(QString::fromStdString(shot.at("result").at("image_path").get<std::string>()),
                    QString::fromLocal8Bit(shots) + QStringLiteral("/arms_3d.png"));
      call("undo", json::object());
    }
    w.setSelection({one});
    QApplication::processEvents();
    auto* info = w.findChild<QLabel*>(QStringLiteral("eaveArmInfo"));
    QVERIFY(info);
    QVERIFY2(info->text().contains(QStringLiteral("未評価")) && info->text().contains(QStringLiteral("1300")), qPrintable(info->text()));
    QVERIFY(call("undo", json::object()).value("ok", false));
    QCOMPARE(call("roof_info", {{"id", roof}}).at("result").at("height").get<double>(), eave);
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
  }
  void run() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto call = [&](const std::string& command, const json& args) {
      return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    };
    // A one-storey frame 6 x 4 bays and a 切妻 made on its 桁.
    json r = call("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                     {"expected_revision", m.history().revision()}});
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    const std::string frame = r.at("result").at("frame");
    double eave = 0;
    for (const auto& l : m.levels())
      if (l.id == r.at("result").at("levels").at("eave_top").get<std::string>()) eave = l.elevation;
    r = call("create_roof", {{"outline", json::array({{0, 0}, {6 * 910, 0}, {6 * 910, 4 * 910}, {0, 4 * 910}})}, {"kind", "gable"},
                             {"height", eave}, {"pitch", 4}, {"eave", 600}});
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    const std::string roof = r.at("result").at("id");
    QString boxes;
    int raised = 0;
    QTimer answers;
    answerBoxes(&answers, &boxes, &raised);
    bool seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* wagoya = dialog->findChild<QToolButton*>(QStringLiteral("timberFraming_main_wagoya"));
      auto* nobori = dialog->findChild<QToolButton*>(QStringLiteral("timberFraming_main_noboribari"));
      auto* lower = dialog->findChild<QToolButton*>(QStringLiteral("timberFraming_lower_wagoya"));
      auto* spacing = dialog->findChild<QSpinBox*>(QStringLiteral("timberNoboriSpacing"));
      auto* picture = dialog->findChild<QLabel*>(QStringLiteral("timberNoboriPicture"));
      auto* ridge = dialog->findChild<QComboBox*>(QStringLiteral("timberNoboriRidgeJoint"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!wagoya || !nobori || !lower || !spacing || !picture || !ridge || !preview) return dialog->reject();
      // 和小屋 is chosen at first and the 登り梁's choices are hidden; 登り梁 shows them with the side view.
      seen = wagoya->isChecked() && lower->isChecked() && !spacing->isVisibleTo(dialog) && !wagoya->icon().isNull();
      nobori->click();
      seen = seen && spacing->isVisibleTo(dialog) && !picture->pixmap().isNull() && spacing->value() == 910;
      ridge->setCurrentIndex(ridge->findData(QStringLiteral("butt")));
      // SBR_NOBORI_SHOTS=<folder>: pictures for a person to look at (not checked).
      if (const QByteArray shots = qgetenv("SBR_NOBORI_SHOTS"); !shots.isEmpty()) {
        QApplication::processEvents();
        if (auto* box = dialog->findChild<QWidget*>(QStringLiteral("timberRoofFraming"))) box->grab().save(QString::fromLocal8Bit(shots) + QStringLiteral("/dialog_framing.png"));
      }
      preview->click();
    });
    w.setSelection({frame});
    w.findChild<QAction*>(QStringLiteral("timberFrameAction"))->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QCOMPARE(raised, 1);  // asked once, answered yes: previewed again with the roof raised
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    const auto manifest = [&] {
      return json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame).at("inputs");
    };
    // the main zone 登り梁, the 下屋 (none here) left 和小屋
    QCOMPARE(manifest().at("roof_framing").at("main").get<std::string>(), std::string("noboribari"));
    QCOMPARE(manifest().at("roof_framing").at("lower").get<std::string>(), std::string("wagoya"));
    QCOMPARE(manifest().at("noboribari").at("ridge_joint").get<std::string>(), std::string("butt"));
    int beams = 0;
    std::string one;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "sloped_beam") ++beams, one = o.id;
    QCOMPARE(beams, 14 + 4);  // lane ownerans1: + the 4 けらばの登り梁 (both verges, both slopes)
    const double height = call("roof_info", {{"id", roof}}).at("result").at("height").get<double>();
    QVERIFY2(height > eave + 200, qPrintable(QString::number(height)));
    if (const QByteArray shots = qgetenv("SBR_NOBORI_SHOTS"); !shots.isEmpty()) {
      w.aiBridge()->execute(json{{"command", "set_view"}, {"args", {{"view", "iso"}}}}.dump());
      json ids = json::array();
      for (const auto& o : m.document().objects())
        if (o.attributes.count("kind") && o.attributes.at("kind") == "sloped_beam") ids.push_back(o.id);
      w.aiBridge()->execute(json{{"command", "set_view"}, {"args", {{"view", "fit"}, {"ids", ids}}}}.dump());
      QTest::qWait(500);
      const json shot = json::parse(w.aiBridge()->execute(json{{"command", "capture_view"}, {"args", json::object()}}.dump()));
      if (shot.value("ok", false))
        QFile::copy(QString::fromStdString(shot.at("result").at("image_path").get<std::string>()),
                    QString::fromLocal8Bit(shots) + QStringLiteral("/window_3d.png"));
    }
    // The properties panel says the 登り梁's pitch and ends.
    w.setSelection({one});
    QApplication::processEvents();
    auto* info = w.findChild<QLabel*>(QStringLiteral("slopedBeamInfo"));
    QVERIFY(info);
    QVERIFY2(info->text().contains(QStringLiteral("勾配 4 寸")), qPrintable(info->text()));
    QVERIFY2(info->text().contains(QStringLiteral("突き付け")), qPrintable(info->text()));
    // One undo takes back the frame and the roof together.
    QVERIFY(call("undo", json::object()).value("ok", false));
    QCOMPARE(call("roof_info", {{"id", roof}}).at("result").at("height").get<double>(), eave);
    beams = 0;
    for (const auto& o : m.document().objects())
      beams += o.attributes.count("kind") && o.attributes.at("kind") == "sloped_beam";
    QCOMPARE(beams, 0);
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
  }
};
QTEST_MAIN(NoboriGui)
#include "test_nobori1_gui.moc"
