#include <QApplication>
#include "WindowFit.h"  // lane persona1b
#include "sbr/KernelError.h"
#include "sbr/doc/SashCatalog.h"
#include <QIcon>
#include <QByteArray>
#include <QStandardPaths>
#include <QStringList>
#include <QSettings>
#include <QTimer>

#include <functional>
#include <future>

#include <QMessageBox>
#include <Standard_Failure.hxx>

#include "CrashLog.h"
#include "MainWindow.h"
#include "Messages.h"
#include "Branding.h"

#ifdef _WIN32
// docs/lanes/smallfix4.md: on a laptop with two GPUs (NVIDIA Optimus / AMD PowerXpress and the CPU's own), ask the
// drivers to draw this program on the high-performance one. Only SketchBRep.exe (not the test programs); read by the
// drivers when the program starts. DWORD is an unsigned long on Windows.
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace {

// Last line of defence: an exception escaping an event handler (a menu
// command, a dialog) is reported instead of ending the program. Tools have
// their own guard (Viewport::toolCall); autosave keeps the work.
class SafeApplication : public QApplication {
 public:
  using QApplication::QApplication;
  bool notify(QObject* receiver, QEvent* event) override {
    QString failure;
    try {
      return QApplication::notify(receiver, event);
    } catch (const Standard_Failure& e) {
      failure = QString::fromStdString(sbr::kernelMessage(e));
    } catch (const std::exception& e) {
      failure = QString::fromUtf8(e.what());
    } catch (...) {
      failure = QStringLiteral("unknown error");
    }
    sbr::app::noteActivity(QStringLiteral("internal error: ") + failure);  // lane uifuzz1: the kernel's words, for the report
    qWarning("SketchBRep: exception in an event handler: %s", qPrintable(failure));
    try {
      if (afterFailure) afterFailure();
    } catch (...) {
    }
    if (!reporting_) {
      reporting_ = true;
      QMessageBox::warning(nullptr, QStringLiteral("SketchBRep"),
                           QObject::tr("操作中に内部エラーが起きました%1。モデルはそのままです。"
                                       "念のため保存します。").arg(sbr::app::kernelReason(failure)));
      reporting_ = false;
    }
    return false;
  }

  // Puts the model back in order after a failure (an undo group left open).
  std::function<void()> afterFailure;

 private:
  bool reporting_ = false;
};

}  // namespace

int main(int argc, char** argv) {
#if !defined(_WIN32) && !defined(__APPLE__)
  // The OCCT viewer needs an X11 native window (XWayland is fine).
  if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "xcb");
#endif
  SafeApplication app(argc, argv);
  QApplication::setApplicationName(QStringLiteral("SketchBRep"));
  QApplication::setOrganizationName(QStringLiteral("SketchBRep"));
  QApplication::setApplicationVersion(QStringLiteral(SBR_VERSION));
  // Title bar, taskbar and Alt+Tab (assets/branding; the .exe icon itself
  // comes from the Windows resource).
  QApplication::setWindowIcon(sbr::app::applicationIcon());
  // What was being done if the program stops (docs/51); nothing is sent.
  // Lane blankwalk4: a window a tool starts beside the person's own (SBR_PROFILE_DIR): the settings, the reports and the recovery
  // files in that folder, nothing of the person's read or written.
  const QString profile = qEnvironmentVariable("SBR_PROFILE_DIR");
  if (!profile.isEmpty()) {
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, profile);
    if (qEnvironmentVariableIsEmpty("SBR_RECOVERY_DIR")) qputenv("SBR_RECOVERY_DIR", (profile + QStringLiteral("/recovery")).toUtf8());
    if (qEnvironmentVariableIsEmpty("SBR_TILE_CACHE")) qputenv("SBR_TILE_CACHE", (profile + QStringLiteral("/tiles")).toUtf8());
  }
  sbr::app::installCrashLog((profile.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) : profile) +
                            QStringLiteral("/logs"));

  // Lane sashmodel1: the catalogue of sashes (a hundred files) read beside the window's making: the first house opened waited
  // for it. Whoever asks for it sooner waits for the same reading; the end of the program for the reading's end.
  const std::future<void> catalogue = std::async(std::launch::async, [] {
    try {
      sbr::doc::sashCatalog();
    } catch (...) {  // (said where it is asked for)
    }
  });

  sbr::app::MainWindow window;
  app.afterFailure = [&window] {
    window.modeler().history().abortTo(0);
  };
  window.resize(1400, 900);
  window.show();
  sbr::app::fitWindowToScreen(&window);  // lane persona1b (U-01): at 175 % 1400x900 was larger than the screen

  QStringList args = QApplication::arguments();
  // docs/244: --ai: AI access on from the start (sbr_mcp starts the app this way when an AI asks for
  // it and the app is not running).
  // For this start only: the owner's own setting (whether the app starts with AI access) is kept.
  if (args.removeAll(QStringLiteral("--ai")) > 0) {
    const QVariant saved = QSettings().value(QStringLiteral("ai/bridgeEnabled"));
    window.setAiAccess(true);
    if (saved.isValid()) QSettings().setValue(QStringLiteral("ai/bridgeEnabled"), saved);
    else QSettings().remove(QStringLiteral("ai/bridgeEnabled"));
  }
  if (args.size() > 1) {
    // Lane uxwalk1: a file double-clicked the next day: the same screen as a new project's (申請図の工程, the timber wall,
    // the selection tool), where it opened with the workflow gone and a wall by thickness.
    // Lane fuzz2: once the loop runs, so what a broken file throws is caught there and does not end the program.
    QTimer::singleShot(0, &window, [&window, file = args.at(1)] {
      if (window.openFile(file)) window.startNewProject();
      window.offerRecovery(file);  // docs/lanes/exchange2.md: after a crash a file double-clicked was opened as last saved, without a word
    });
  } else {
    window.startNewProject();  // lane wording (U-11): the selection tool, a timber wall, 申請図の工程 at 「1 敷地」
    // Work left by a session that did not end normally. Asked once the event loop runs (docs/316): asked
    // before it, the window closed while the question was open (the AI's ファイル/終了) left a process with
    // no window, as the loop then never saw the last window close.
    QTimer::singleShot(0, &window, [&window] { window.offerRecovery(); });
  }
  // After a crash: where its report is, to send with a bug report.
  const QStringList crashes = sbr::app::takeNewCrashReports();
  if (!crashes.isEmpty()) {
    QTimer::singleShot(0, &window, [&window, crashes] { window.reportPreviousCrash(crashes); });
  }
  return QApplication::exec();
}
