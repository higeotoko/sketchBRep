// Lane importfuzz1 (docs/lanes/importfuzz1.md) on the screen: pictures cut off or changed, a request nested without end, and
// a file whose reading never ends: the window stays alive, 「中止」 works, and the work that is open stays.
#include <QtTest/QtTest>
#include <QBuffer>
#include <QImage>
#include <QProgressDialog>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>

#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "MainWindow.h"
#include "sbr/ReadWorker.h"
#include "sbr/doc/NativeFormat.h"

using namespace sbr;
using app::MainWindow;
using nlohmann::json;

namespace {
QByteArray picture(int wide, int high, const char* format) {
  QImage image(wide, high, QImage::Format_RGB32);
  image.fill(Qt::white);
  image.setPixelColor(1, 1, Qt::red);
  QByteArray bytes;
  QBuffer to(&bytes);
  to.open(QIODevice::WriteOnly);
  image.save(&to, format);
  return bytes;
}
std::size_t count(MainWindow& w) { return w.modeler().document().objects().size(); }
}  // namespace

class ImportFuzz1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QVERIFY(work_.isValid());
    qputenv("SBR_RECOVERY_DIR", work_.filePath(QStringLiteral("recovery")).toUtf8());
    setReadWorker("");
  }
  void cleanup() { setReadWorker(""); }

  void aPictureThatIsNotWholeIsRefused() {
    MainWindow w;
    for (const char* format : {"PNG", "JPG", "BMP"}) {
      const QByteArray right = picture(60, 40, format);
      QVERIFY2(!right.isEmpty(), format);
      const auto before = count(w);
      QVERIFY2(!w.importUnderlay(put(right.left(right.size() * 2 / 3))), format);
      QVERIFY2(w.lastError().contains(QStringLiteral("切れて")), qPrintable(w.lastError()));
      QCOMPARE(count(w), before);
      QVERIFY2(w.importUnderlay(put(right)), qPrintable(w.lastError()));
      QCOMPARE(count(w), before + 1);
    }
    QByteArray changed = picture(60, 40, "PNG");
    changed[changed.size() / 2] = static_cast<char>(changed[changed.size() / 2] ^ 8);
    QVERIFY(!w.importUnderlay(put(changed)));
    const auto material = w.modeler().createMaterial("m", doc::Color{1, 1, 1});
    QVERIFY(material.ok());
    QVERIFY(!w.setMaterialTexture(*material, put(changed)));
    QVERIFY(!w.modeler().document().findMaterial(*material)->texture);
    // A scanned A1 sheet: past the 256 MB Qt stops at by itself.
    QVERIFY2(w.importUnderlay(put(picture(7016, 9933, "PNG"))), qPrintable(w.lastError()));
  }

  void aRequestNestedWithoutEndIsAnswered() {
    MainWindow w;
    for (const std::string& inside : {std::string(300000, '['), std::string(150000, '[') + std::string(150000, ']')}) {
      const std::string request = R"({"command":"create_box","args":)" + inside + "}";
      for (const std::string& answer : {w.aiBridge()->execute(request), w.aiBridge()->executeRemote(request)}) {
        const json said = json::parse(answer, nullptr, false);
        QVERIFY(said.is_object() && !said.value("ok", true));
      }
    }
  }

  // A file without its sum is opened in the worker first. One that never ends: the person presses 「中止」.
  void theReadingCanBeStopped() {
#ifdef Q_OS_WIN
    QSKIP("a shell script stands for the worker");
#else
    const QString worker = put("#!/bin/sh\nexec sleep 1000\n", QStringLiteral("worker.sh"));
    QVERIFY(QFile::setPermissions(worker, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    MainWindow w;
    w.show();
    QVERIFY(w.modeler().createRectangle(geom::SketchPlane::ground(), 500, 400, "mine").ok());
    doc::Modeler other;
    QVERIFY(other.createRectangle(geom::SketchPlane::ground(), 100, 100, "other").ok());
    const QString file = put(QByteArray::fromStdString(doc::serializeDocument(other.document())), QStringLiteral("old.sbr"));
    setReadWorker(worker.toStdString());
    bool pressed = false;
    QTimer press;
    connect(&press, &QTimer::timeout, this, [&] {
      for (QWidget* top : QApplication::topLevelWidgets())
        if (auto* dialog = qobject_cast<QProgressDialog*>(top); dialog && dialog->isVisible())
          if (auto* button = dialog->findChild<QPushButton*>(); button && !pressed) pressed = true, button->click();
    });
    press.start(100);
    QElapsedTimer took;
    took.start();
    QVERIFY(!w.openFile(file));
    QVERIFY(pressed);
    QVERIFY2(took.elapsed() < 10000, qPrintable(QString::number(took.elapsed())));
    QCOMPARE(w.modeler().document().objects().front().name, std::string("mine"));
#ifdef SBR_READ_WORKER_PATH
    setReadWorker(SBR_READ_WORKER_PATH);
    QVERIFY2(w.openFile(file), qPrintable(w.lastError()));
    QCOMPARE(w.modeler().document().objects().front().name, std::string("other"));
    for (QWidget* top : QApplication::topLevelWidgets()) QVERIFY(!qobject_cast<QProgressDialog*>(top) || !top->isVisible());
#endif
#endif
  }

 private:
  QString put(const QByteArray& bytes, const QString& name = QStringLiteral("picture.any")) {
    const QString path = work_.filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(bytes) != bytes.size()) return {};
    return path;
  }
  QTemporaryDir work_;
};

QTEST_MAIN(ImportFuzz1Gui)
#include "test_importfuzz1_gui.moc"
