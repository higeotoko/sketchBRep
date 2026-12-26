// Lane uifuzz1 (docs/lanes/uifuzz1.md): the screen used at random, as a person who tries things: tools, presses, drags,
// the wheel, keys, numbers, menus, windows filled in and closed or left open, files opened, saved and closed.
//
//   sbr_ui_fuzz run <file.sbr|empty> <seed> <steps> <work folder>
//   sbr_ui_fuzz replay <file.sbr|empty> <steps.jsonl> <work folder> [undo]
//
// The hands are a thread of their own: what they do goes in as the system's own mouse and key events, so windows that wait for
// an answer (exec), menus and shortcuts behave as for a person, and a screen that does not answer is seen from outside.
// Each step is written to <work folder>/steps.jsonl before it is done; what was found is on stderr ("FIND kind | step | words").
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <random>
#include <set>
#include <sstream>
#include <thread>

#ifdef __linux__
#include <cxxabi.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <unistd.h>  // portable-ok: Linux only
#endif

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QNetworkProxy>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextEdit>
#include <QTreeWidget>
#include <QWindow>
#include <qpa/qwindowsysteminterface.h>

#include <Standard_Failure.hxx>
#include <nlohmann/json.hpp>

#include "CrashLog.h"
#include "MainWindow.h"
#include "ProgressDialog.h"
#include "Tools.h"
#include "UiDriver.h"
#include "Viewport.h"
#include "sbr/KernelError.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"

#ifdef __linux__
// Where the last exception was thrown: by the time the event loop catches it, its stack is gone.
namespace {
thread_local void* gThrownAt[40];
thread_local int gThrownDepth = 0;
}  // namespace
extern "C" void __cxa_throw(void* what, void* type, void (*destroy)(void*)) {
  gThrownDepth = backtrace(gThrownAt, 40);
  using Throw = void (*)(void*, void*, void (*)(void*));
  static const Throw real = reinterpret_cast<Throw>(dlsym(RTLD_NEXT, "__cxa_throw"));
  real(what, type, destroy);
  std::abort();
}
#endif

using nlohmann::json;
using namespace sbr;
using Clock = std::chrono::steady_clock;

namespace {

constexpr double kSlow = 10.0;    // seconds without an answer: a hang to the person
constexpr double kGiveUp = 120.0;  // the run ends

std::string str(const QString& s) { return s.toStdString(); }
QString qs(const std::string& s) { return QString::fromStdString(s); }
std::string line(const json& j) { return j.dump(-1, ' ', false, json::error_handler_t::replace); }

std::atomic<int> gStep{-1};
std::set<std::string> gSaid;
std::mutex gSayLock;
void found(const std::string& kind, std::string what) {
  for (char& c : what)
    if (c == '\n' || c == '\r') c = ' ';
  static const QRegularExpression numbers(QStringLiteral("[0-9a-f]{8}-[0-9a-f-]{20,}|-?\\d[\\d,.]*"));
  const std::lock_guard<std::mutex> hold(gSayLock);
  if (!gSaid.insert(kind + str(qs(what).replace(numbers, QStringLiteral("#")))).second) return;
  std::fprintf(stderr, "FIND %s | step %d | %s\n", kind.c_str(), gStep.load(), what.substr(0, 900).c_str());
  std::fflush(stderr);
}

void sayWhereThrown() {
#ifdef __linux__
  char** names = backtrace_symbols(gThrownAt, gThrownDepth);
  for (int i = 1, shown = 0; names && i < gThrownDepth && shown < 14; ++i) {
    std::string name = names[i];
    const auto open = name.find('('), plus = name.find('+', open);
    if (open == std::string::npos || plus == std::string::npos) continue;
    name = name.substr(open + 1, plus - open - 1);
    int status = 0;
    if (char* plain = abi::__cxa_demangle(name.c_str(), nullptr, nullptr, &status)) {
      name = plain;
      std::free(plain);
    }
    if (name.empty() || name.rfind("Q", 0) == 0) continue;
    std::fprintf(stderr, "    thrown under %s\n", name.substr(0, 150).c_str());
    ++shown;
  }
  std::free(names);
#endif
}

void stackOfThisProcess() {
#ifndef _WIN32
  char command[200];
  std::snprintf(command, sizeof command, "gdb -p %d -batch -ex 'thread 1' -ex 'bt 45' 2>/dev/null | grep '^#' | cut -c1-230 >&2", static_cast<int>(getpid()));
  if (std::system(command) != 0) return;
#endif
}

extern "C" void onCrash(int sig) {
  std::fprintf(stderr, "CRASH signal %d | step %d\n", sig, gStep.load());
  stackOfThisProcess();
  std::_Exit(99);
}

// How deep the event loop is: 1 while only the main loop runs. (As main.cpp's SafeApplication; what it would report is a find.)
thread_local int gDepth = 0;  // other threads have events of their own
class FuzzApplication : public QApplication {
 public:
  using QApplication::QApplication;
  std::function<void()> afterFailure;
  bool notify(QObject* receiver, QEvent* event) override {
    struct Deep {
      Deep() { ++gDepth; }
      ~Deep() { --gDepth; }
    } deep;
    std::string failure;
    try {
      return QApplication::notify(receiver, event);
    } catch (const Standard_Failure& e) {
      failure = "Standard_Failure: " + sbr::kernelMessage(e);
    } catch (const std::exception& e) {
      failure = e.what();
    }
    found("EXCEPTION", failure + " (" + receiver->metaObject()->className() + " " + str(receiver->objectName()) + ")");
    sayWhereThrown();
    if (afterFailure) afterFailure();
    return false;
  }
};

// --- comparing models (as Sequence.cpp: the last digits aside) -----------------------------------------------------------
bool closeNumbers(double a, double b) { return a == b || std::abs(a - b) <= 1e-9 * std::max({1.0, std::abs(a), std::abs(b)}); }
bool sameShapeText(const std::string& a, const std::string& b) {
  std::istringstream x(a), y(b);
  std::string p, q;
  for (;;) {
    const bool more = static_cast<bool>(x >> p), other = static_cast<bool>(y >> q);
    if (more != other) return false;
    if (!more) return true;
    if (p == q) continue;
    char *e = nullptr, *f = nullptr;
    const double v = std::strtod(p.c_str(), &e), w = std::strtod(q.c_str(), &f);
    if (*e || *f || !closeNumbers(v, w)) return false;
  }
}
bool same(const json& a, const json& b, std::string& where) {
  if (a == b) return true;
  if (a.is_number() && b.is_number()) return closeNumbers(a.get<double>(), b.get<double>());
  if (a.is_string() && b.is_string())
    return a.get_ref<const std::string&>().find("CASCADE Topology") != std::string::npos && sameShapeText(a.get_ref<const std::string&>(), b.get_ref<const std::string&>());
  if (a.type() != b.type() || !a.is_structured()) return false;
  if (a.is_array()) {
    if (a.size() != b.size()) { where = " (" + std::to_string(a.size()) + " → " + std::to_string(b.size()) + ")"; return false; }
    for (std::size_t i = 0; i < a.size(); ++i)
      if (!same(a[i], b[i], where)) { where = "/" + std::to_string(i) + where; return false; }
    return true;
  }
  for (const auto& [k, v] : a.items())
    if (!b.contains(k) || !same(v, b[k], where)) { where = "/" + k + (b.contains(k) ? where : " gone"); return false; }
  for (const auto& [k, v] : b.items())
    if (!a.contains(k)) { where = "/" + k + " new"; return false; }
  return true;
}
// Empty when the same; else where they differ. The camera is where the person looks from, not the model.
std::string difference(const std::string& a, const std::string& b) {
  if (a == b) return {};
  json x = json::parse(a, nullptr, false), y = json::parse(b, nullptr, false);
  for (json* j : {&x, &y})
    if (j->is_object() && j->contains("settings") && (*j)["settings"].is_object()) (*j)["settings"].erase("camera");
  for (json* j : {&x, &y})
    if (j->is_object()) j->erase("camera");
  std::string where;
  return same(x, y, where) ? std::string() : "at " + where;
}

// --- what is seen now ----------------------------------------------------------------------------------------------------
struct Seen {
  bool busy = false, progress = false, popup = false, modal = false, file = false, message = false, closed = false;
  bool underway = false, selecting = false, clean = true;
  std::string modalTitle, modalClass, tool, focus;
  long long revision = 0;
  std::uint64_t sequence = 0;
  std::size_t undo = 0;
  bool redo = false;
  int modals = 0;
  int tops = 0;
};

class Hands {
 public:
  Hands(app::MainWindow* window, std::string seed, std::string folder) : w_(window), seed_(std::move(seed)), folder_(std::move(folder)) {}

  void random(unsigned seed, int steps);
  void replay(const std::vector<json>& steps);
  void setUndoAlways(bool on) { undoAlways_ = on; }

 private:
  // On the screen's own thread, and back when done; a screen that does not come back is a find.
  bool ask(std::function<void()> f) {
    struct Wait {
      std::mutex lock;
      std::condition_variable cv;
      bool done = false;
    };
    auto wait = std::make_shared<Wait>();
    QMetaObject::invokeMethod(qApp, [wait, f = std::move(f)] {
      f();
      const std::lock_guard<std::mutex> hold(wait->lock);
      wait->done = true;
      wait->cv.notify_all();
    }, Qt::QueuedConnection);
    std::unique_lock<std::mutex> hold(wait->lock);
    const auto start = Clock::now();
    if (wait->cv.wait_for(hold, std::chrono::duration<double>(kSlow), [&] { return wait->done; })) return true;
    std::fprintf(stderr, "no answer for %.0f s after %s\n", kSlow, line(now_).c_str());
    stackOfThisProcess();
    wait->cv.wait_for(hold, std::chrono::duration<double>(kGiveUp - kSlow), [&] { return wait->done; });
    const double took = std::chrono::duration<double>(Clock::now() - start).count();
    found(wait->done ? "SLOW" : "HANG", std::to_string(static_cast<int>(took)) + " s: " + line(now_));
    if (!wait->done) std::_Exit(98);
    return true;
  }
  static void pause(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

  Seen look();
  Seen settle();
  void check(const json& step);
  void words();
  bool doStep(const json& step);
  void take(const json& step);
  json choose();
  json chooseInWindow(const Seen& s);
  void leaveWindows();
  void begin(const json& first);

  // Input, on the screen's thread.
  void mouse(QWidget* target, QPoint at, QEvent::Type type, Qt::MouseButton button, Qt::MouseButtons held, Qt::KeyboardModifiers mods);
  void key(const QString& sequence);
  void typeText(const QString& text);
  void focusTop();

  double unit() { return std::uniform_real_distribution<double>(0, 1)(random_); }
  int below(int n) { return n <= 1 ? 0 : std::uniform_int_distribution<int>(0, n - 1)(random_); }
  template <class T>
  const T& one(const std::vector<T>& v) { return v[static_cast<std::size_t>(below(static_cast<int>(v.size())))]; }

  app::MainWindow* w_;
  std::string seed_, folder_;
  std::mt19937 random_;
  std::ofstream steps_;
  json now_;
  std::string text_, saved_;  // the model as it was after the last step / as it is in its file
  long long revision_ = -1;
  std::uint64_t sequence_ = 0;
  std::size_t undo_ = 0;
  std::size_t opened_ = 0;
  bool wasClean_ = true, wasUnderway_ = false, asked_ = false, undoAlways_ = false, ended_ = false;
  int inWindow_ = 0, sinceText_ = 0;
};

QAction* actionOf(app::MainWindow* w, const char* keys) {
  for (QAction* a : w->findChildren<QAction*>())
    if (a->shortcuts().contains(QKeySequence(QString::fromLatin1(keys)))) return a;
  return nullptr;
}

QWidget* topWindow(app::MainWindow* w) {
  if (QWidget* popup = QApplication::activePopupWidget()) return popup;
  if (QWidget* modal = QApplication::activeModalWidget()) return modal;
  return w;
}

// A button that sends something out, or leaves the program for another: not pressed.
bool leftOut(const QString& text) {
  // SBR_FUZZ_NO_REAL=1: without リアル表示, 10-20 s a picture of a whole house where OpenGL is worked out by the processor.
  static const bool noReal = qEnvironmentVariableIsSet("SBR_FUZZ_NO_REAL");
  if (noReal && text.contains(QStringLiteral("リアル表示"))) return true;
  static const QRegularExpression no(QStringLiteral("送る|送信|に送|MCP|ChatGPT|ODA|SketchUp|国土地理院|地図を取|タイル|住所から|調べる（|ブラウザ|フォルダー?を開く|終了"));
  return no.match(text).hasMatch();
}

Seen Hands::look() {
  Seen s;
  ask([&] {
    s.closed = !w_->isVisible();
    QWidget* modal = QApplication::activeModalWidget();
    s.popup = QApplication::activePopupWidget() != nullptr;
    s.modal = modal != nullptr;
    s.progress = qobject_cast<QProgressDialog*>(modal) != nullptr;
    s.busy = app::GuiProgress::busy() || s.progress || w_->modeler().history().inGroup() || (gDepth > 1 && !modal && !s.popup);
    if (modal) {
      s.modalTitle = str(modal->windowTitle());
      s.modalClass = modal->metaObject()->className();
      s.file = qobject_cast<QFileDialog*>(modal) != nullptr;
      s.message = qobject_cast<QMessageBox*>(modal) != nullptr;
      if (s.message && static_cast<QMessageBox*>(modal)->text().contains(QStringLiteral("変更を保存"))) asked_ = true;
    }
    for (QWidget* t : QApplication::topLevelWidgets()) {
      if (t->isVisible() && t->isModal()) ++s.modals;
      if (t->isVisible()) ++s.tops;
    }
    if (const app::Tool* tool = w_->activeTool()) {
      s.tool = typeid(*tool).name();
      s.underway = tool->underway();
      s.selecting = dynamic_cast<const app::SelectTool*>(tool) != nullptr;
    }
    if (const QWidget* f = QApplication::focusWidget()) s.focus = std::string(f->metaObject()->className()) + " " + str(f->objectName());
    const auto& h = w_->modeler().history();
    s.clean = h.isClean();
    s.revision = h.revision();
    s.sequence = w_->modeler().document().sequence();
    s.undo = h.undoCount();
    s.redo = h.canRedo();
  });
  return s;
}

// Waits until what a step set going is over (a sync, a timer, a calculation).
Seen Hands::settle() {
  const auto start = Clock::now();
  bool told = false, cancelled = false;
  pause(25);
  for (;;) {
    Seen s = look();
    if (!s.busy) {
      pause(5);
      s = look();
      if (!s.busy) return s;
    }
    const double waited = std::chrono::duration<double>(Clock::now() - start).count();
    if (!told && !cancelled && waited > kSlow && !s.progress) {
      told = true;
      stackOfThisProcess();
      std::string why;
      ask([&] {
        if (app::GuiProgress::busy()) why += " working";
        if (w_->modeler().history().inGroup()) why += " in one undo step";
        if (gDepth > 1) why += " loop " + std::to_string(gDepth);
      });
      found("SLOW", "busy without a way to stop (" + why + " ): " + line(now_));
    }
    if (!cancelled && s.progress && waited > 25) {  // the person gives up: 中止
      cancelled = true;
      ask([] {
        if (auto* p = qobject_cast<QProgressDialog*>(QApplication::activeModalWidget())) p->cancel();
      });
    }
    if (waited > kGiveUp) {
      stackOfThisProcess();
      found("HANG", "busy for " + std::to_string(static_cast<int>(waited)) + " s (" + s.modalTitle + "): " + line(now_));
      std::_Exit(98);
    }
    pause(40);
  }
}

// --- hands ---------------------------------------------------------------------------------------------------------------
void Hands::mouse(QWidget* target, QPoint at, QEvent::Type type, Qt::MouseButton button, Qt::MouseButtons held, Qt::KeyboardModifiers mods) {
  QWidget* native = target->window();
  const QPoint global = target->mapToGlobal(at);
  if (!native->windowHandle()) return;
  QWindowSystemInterface::handleMouseEvent(native->windowHandle(), native->mapFromGlobal(global), global, held, button, type, mods);
}

void Hands::focusTop() {
  // No window manager under Xvfb: the window on top is the one typed into.
  QWidget* top = QApplication::activeModalWidget();
  if (!top) top = QApplication::activeWindow() ? QApplication::activeWindow() : w_;
  if (top->windowHandle() && QGuiApplication::focusWindow() != top->windowHandle()) {
    QWindowSystemInterface::handleWindowActivated(top->windowHandle(), Qt::ActiveWindowFocusReason);
  }
}

void Hands::key(const QString& sequence) {
  focusTop();
  const QKeySequence keys(sequence);
  if (keys.isEmpty()) return;
  const QKeyCombination k = keys[0];
  QString text;
  if (!(k.keyboardModifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
    if (k.key() == Qt::Key_Return || k.key() == Qt::Key_Enter) text = QStringLiteral("\r");
    else if (k.key() == Qt::Key_Escape) text = QStringLiteral("\x1b");
    else if (k.key() == Qt::Key_Tab) text = QStringLiteral("\t");
    else if (k.key() == Qt::Key_Backspace) text = QStringLiteral("\b");
    else if (k.key() == Qt::Key_Delete) text = QStringLiteral("\x7f");
    else if (k.key() >= 0x20 && k.key() < 0x7f) text = QString(QChar(k.key())).toLower();
  }
  QWindow* to = QApplication::activePopupWidget() ? QApplication::activePopupWidget()->windowHandle() : nullptr;
  QWindowSystemInterface::handleKeyEvent(to, QEvent::KeyPress, k.key(), k.keyboardModifiers(), text);
  QWindowSystemInterface::handleKeyEvent(to, QEvent::KeyRelease, k.key(), k.keyboardModifiers(), text);
}

void Hands::typeText(const QString& text) {
  focusTop();
  for (const QChar c : text) {
    const int code = c == QLatin1Char('\n') ? Qt::Key_Return : c.unicode() < 0x80 ? c.toUpper().unicode() : Qt::Key_unknown;
    const QString t = c == QLatin1Char('\n') ? QStringLiteral("\r") : QString(c);
    QWindowSystemInterface::handleKeyEvent(nullptr, QEvent::KeyPress, code, Qt::NoModifier, t);
    QWindowSystemInterface::handleKeyEvent(nullptr, QEvent::KeyRelease, code, Qt::NoModifier, t);
  }
}

// False: nothing to do it to (a replay with steps left out).
bool Hands::doStep(const json& step) {
  const std::string op = step.value("op", std::string());
  const auto mods = static_cast<Qt::KeyboardModifiers>(step.value("mods", 0) << 25);  // 1 Shift, 2 Ctrl, 4 Alt
  bool did = true;
  const auto viewPoint = [&](const char* x, const char* y) {
    const QSize size = w_->viewport().size();
    return QPoint(static_cast<int>(step.value(x, 0.5) * size.width()), static_cast<int>(step.value(y, 0.5) * size.height()));
  };
  const auto button = [&] {
    const std::string b = step.value("button", std::string("left"));
    return b == "right" ? Qt::RightButton : b == "middle" ? Qt::MiddleButton : Qt::LeftButton;
  };
  if (op == "click" || op == "double" || op == "move") {
    ask([&] {
      const QPoint p = viewPoint("x", "y");
      mouse(&w_->viewport(), p, QEvent::MouseMove, Qt::NoButton, Qt::NoButton, mods);
      if (op == "move") return;
      for (int i = 0; i < (op == "double" ? 2 : 1); ++i) {
        mouse(&w_->viewport(), p, QEvent::MouseButtonPress, button(), button(), mods);
        mouse(&w_->viewport(), p, QEvent::MouseButtonRelease, button(), Qt::NoButton, mods);
      }
    });
  } else if (op == "drag") {
    const int parts = 6;
    for (int i = 0; i <= parts + 1; ++i) {
      ask([&] {
        const QPoint a = viewPoint("x", "y"), b = viewPoint("x2", "y2"), p = a + (b - a) * std::min(i, parts) / parts;
        if (i == 0) {
          mouse(&w_->viewport(), p, QEvent::MouseMove, Qt::NoButton, Qt::NoButton, mods);
          mouse(&w_->viewport(), p, QEvent::MouseButtonPress, button(), button(), mods);
        } else if (i <= parts) {
          mouse(&w_->viewport(), p, QEvent::MouseMove, Qt::NoButton, button(), mods);
          if (step.contains("key") && i == parts / 2) key(qs(step["key"].get<std::string>()));  // a key while the button is down
        } else {
          mouse(&w_->viewport(), p, QEvent::MouseButtonRelease, button(), Qt::NoButton, mods);
        }
      });
      pause(8);
    }
  } else if (op == "wheel") {
    ask([&] {
      QWidget* top = w_;
      const QPoint global = w_->viewport().mapToGlobal(viewPoint("x", "y"));
      QWindowSystemInterface::handleWheelEvent(top->windowHandle(), top->mapFromGlobal(global), global, QPoint(), QPoint(0, step.value("turn", 120)), mods);
    });
  } else if (op == "key") {
    ask([&] { key(qs(step.value("key", std::string()))); });
  } else if (op == "type") {
    ask([&] { typeText(qs(step.value("text", std::string()))); });
  } else if (op == "action") {
    ask([&] {
      QAction* a = QApplication::activeModalWidget() || QApplication::activePopupWidget() ? nullptr : app::ui::action(w_, step.value("path", std::string()));
      if (!a || !a->isEnabled()) { did = false; return; }
      QPointer<QAction> alive(a);  // its window may wait for an answer: not inside this call
      QMetaObject::invokeMethod(w_, [alive] { if (alive && alive->isEnabled()) alive->trigger(); }, Qt::QueuedConnection);
    });
  } else if (op == "menu") {  // an entry of the menu that is open
    ask([&] {
      auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
      if (!menu) { did = false; return; }
      for (QAction* a : menu->actions())
        if (!a->isSeparator() && a->isEnabled() && str(a->text()) == step.value("text", std::string())) {
          const QPoint p = menu->actionGeometry(a).center();
          mouse(menu, p, QEvent::MouseMove, Qt::NoButton, Qt::NoButton, {});
          mouse(menu, p, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton, {});
          mouse(menu, p, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton, {});
          return;
        }
      did = false;
    });
  } else if (op == "press") {  // a button of the window on top (or of the one named)
    ask([&] {
      QWidget* top = step.contains("window") ? app::ui::window(w_, step["window"].get<std::string>()) : topWindow(w_);
      auto* b = top ? qobject_cast<QAbstractButton*>(app::ui::find(top, step.value("ref", std::string()))) : nullptr;
      if (!b || !b->isEnabled() || !b->isVisible()) { did = false; return; }
      QPointer<QAbstractButton> alive(b);
      QMetaObject::invokeMethod(w_, [alive] { if (alive && alive->isEnabled()) alive->click(); }, Qt::QueuedConnection);
    });
  } else if (op == "set") {
    ask([&] {
      QWidget* top = step.contains("window") ? app::ui::window(w_, step["window"].get<std::string>()) : topWindow(w_);
      QWidget* target = top ? app::ui::find(top, step.value("ref", std::string())) : nullptr;
      if (!target || !target->isEnabled()) { did = false; return; }
      QPointer<QWidget> alive(target);
      QMetaObject::invokeMethod(w_, [alive, value = step.value("value", json()), row = step.value("row", -1), column = step.value("column", -1)] {
        if (!alive) return;
        try {
          app::ui::set(alive, value, row, column);
        } catch (const std::runtime_error& e) {  // the driver's own "cannot be set"
          if (std::string(e.what()).find("cell") == std::string::npos && std::string(e.what()).find("no such") == std::string::npos &&
              std::string(e.what()).find("cannot be") == std::string::npos && std::string(e.what()).find("not one to set") == std::string::npos &&
              std::string(e.what()).find("no mark") == std::string::npos)
            throw;
        }
      }, Qt::QueuedConnection);
    });
  } else if (op == "file") {  // a name in a file window, and OK
    ask([&] {
      auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
      if (!dialog) { did = false; return; }
      const QString path = QDir(qs(folder_)).filePath(qs(step.value("name", std::string("out"))));
      if (auto* name = dialog->findChild<QLineEdit*>(QStringLiteral("fileNameEdit"))) name->setText(path);
      QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
    });
  } else if (op == "resize") {
    ask([&] {
      QWidget* top = QApplication::activeModalWidget() ? QApplication::activeModalWidget() : w_;
      top->resize(step.value("w", 1200), step.value("h", 800));
    });
  } else if (op == "close") {  // the ✕ of the window on top
    ask([&] {
      QWidget* top = QApplication::activeModalWidget() ? QApplication::activeModalWidget() : w_;
      if (top->windowHandle()) QWindowSystemInterface::handleCloseEvent(top->windowHandle());
    });
  } else if (op == "esc2") {
    ask([&] { key(QStringLiteral("Esc")); });
    pause(30);
    ask([&] { key(QStringLiteral("Esc")); });
  } else if (op == "leave") {
    leaveWindows();
  } else {
    did = false;
  }
  return did;
}

// Esc until no window waits; one that does not go is a find (then its ✕, then by force).
void Hands::leaveWindows() {
  for (int guard = 0; guard < 25; ++guard) {
    const Seen before = settle();
    if (!before.modal && !before.popup) return;
    ask([&] { key(QStringLiteral("Esc")); });
    Seen after = settle();
    if (!after.modal && !after.popup) return;
    if (after.modals != before.modals || after.modalTitle != before.modalTitle || after.popup != before.popup) continue;
    ask([&] { key(QStringLiteral("Esc")); });  // the first may have closed a list or an edited cell
    after = settle();
    if (after.modals != before.modals || after.modalTitle != before.modalTitle || after.popup != before.popup) continue;
    ask([&] {
      if (QWidget* m = QApplication::activeModalWidget()) QWindowSystemInterface::handleCloseEvent(m->windowHandle());
    });
    after = settle();
    // What was pressed may still wait for the end of something long (a drawing being made before it is written).
    for (int i = 0; i < 50 && after.modals == before.modals && after.modalTitle == before.modalTitle; ++i) {
      pause(200);
      after = settle();
    }
    if (!after.modal && !after.popup) return;
    const bool gone = after.modals != before.modals || after.modalTitle != before.modalTitle;
    std::string over;
    ask([&] {
      if (QWidget* t = QApplication::activeModalWidget())
        over = std::string(t->isEnabled() ? "" : ", disabled") + (t->isActiveWindow() ? "" : ", not active") + ", loop " + std::to_string(gDepth);
      QWindow* m = QGuiApplication::modalWindow();
      QWidget* seen = QApplication::activeModalWidget();
      if (seen && m != seen->windowHandle()) over += std::string(", Qt holds ") + (m ? str(m->objectName() + QLatin1Char(' ') + m->title()) + (m->isVisible() ? " (seen)" : " (not seen)") : "none") + " over it";
    });
    found(gone ? "ESC_WINDOW" : "STUCK", before.modalClass + " 「" + before.modalTitle + "」" + (gone ? " does not go with Esc (its ✕ works)" : " does not go with Esc nor its ✕") + ", focus " + before.focus + over);
    if (!gone) stackOfThisProcess();
    if (!gone)
      ask([] {
        if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) d->done(0);
        else if (QWidget* m = QApplication::activeModalWidget()) m->hide();
      });
  }
}

// --- what must hold ------------------------------------------------------------------------------------------------------
// Words of the program's inside, or English said to the person.
std::string insideWords(const QString& said) {
  static const QRegularExpression address(QStringLiteral("https?://[A-Za-z0-9._~/?#=&%+:-]+"));
  const QString text = QString(said).remove(address);  // where a rule is published: not the program's words
  if (text.size() < 4) return {};
  if (text.startsWith(QStringLiteral("保存しました")) || text.contains(QStringLiteral("を書き出しました: ")) || text.contains(QStringLiteral("Directory not found")) || text.contains(QStringLiteral("already exists")) || text.contains(QStringLiteral("File not found"))) return {};  // a path; Qt's own file window (Windows has its own)
  static const QRegularExpression inside(QStringLiteral(
      "json\\.exception|basic_string|map::at|vector::|\\bstd::|\\bsto[id]\\b|bad_alloc|bad optional|Standard_|gp_[A-Z]|TopoDS|BRep_|NCollection|unknown error|internal error|"
      "\\b[a-z]+[a-z0-9]*(_[a-z0-9]+)+\\b|[0-9a-f]{8}-[0-9a-f]{4}-|\\bnan\\b|\\binf\\b"));
  if (const auto m = inside.match(text); m.hasMatch()) return str(m.captured());
  static const QRegularExpression sentence(QStringLiteral("[A-Za-z][A-Za-z']*( [a-z'(][A-Za-z'),]*){2,}"));
  if (const auto m = sentence.match(text); m.hasMatch()) return str(m.captured());
  return {};
}

void Hands::words() {
  ask([&] {
    const auto see = [&](const QWidget* window, const QString& where, const QString& text) {
      const std::string bad = insideWords(text);
      if (!bad.empty()) found("WORDS", bad + " <= " + str(window->windowTitle()) + " / " + str(where) + ": " + str(text.left(300)));
    };
    for (QWidget* top : QApplication::topLevelWidgets()) {
      if (!top->isVisible() || qobject_cast<QFileDialog*>(top)) continue;
      see(top, QStringLiteral("title"), top->windowTitle());
      for (QWidget* c : top->findChildren<QWidget*>()) {
        if (!c->isVisible() || c->window() != top) continue;
        const QString name = c->objectName();
        if (auto* l = qobject_cast<QLabel*>(c)) see(top, name, l->textFormat() == Qt::PlainText ? l->text() : QString(l->text()).remove(QRegularExpression(QStringLiteral("<[^>]*>"))));
        else if (auto* b = qobject_cast<QAbstractButton*>(c)) see(top, name, b->text());
        else if (auto* cb = qobject_cast<QComboBox*>(c)) see(top, name, cb->currentText());
        else if (auto* t = qobject_cast<QTableWidget*>(c)) {
          for (int r = 0; r < std::min(t->rowCount(), 60); ++r)
            for (int k = 0; k < t->columnCount(); ++k)
              if (t->item(r, k)) see(top, name, t->item(r, k)->text());
        } else if (auto* tr = qobject_cast<QTreeWidget*>(c)) {
          for (int i = 0; i < std::min(tr->topLevelItemCount(), 60); ++i)
            for (int k = 0; k < tr->columnCount(); ++k) see(top, name, tr->topLevelItem(i)->text(k));
        } else if (auto* list = qobject_cast<QListWidget*>(c)) {
          for (int i = 0; i < std::min(list->count(), 60); ++i) see(top, name, list->item(i)->text());
        }
      }
    }
    see(w_, QStringLiteral("status bar"), w_->statusBar()->currentMessage());
    see(w_, QStringLiteral("error"), w_->lastError());
    for (const char* name : {"Ctrl+Z", "Ctrl+Y"})
      if (const QAction* a = actionOf(w_, name)) see(w_, QString::fromLatin1(name), a->text());
    w_->clearLastError();
  });
}

void Hands::check(const json& step) {
  Seen s = settle();
  const std::string op = step.value("op", std::string());
  if (s.closed) {
    ended_ = true;
    if (!wasClean_ && !asked_) found("LOST", "closed with changes and no question");
    return;
  }
  if (op == "esc2" && !wasUnderway_ && !s.modal && !s.popup && !s.selecting) {  // a tool that takes back point by point: more
    const Seen first = s;
    int more = 0;
    for (; more < 40 && !s.selecting && !s.modal; ++more) {
      ask([&] { key(QStringLiteral("Esc")); });
      s = settle();
    }
    found(s.selecting ? "ESC_MANY" : "ESC", first.tool + " after Esc twice, " + std::to_string(more) + " more (focus " + first.focus + ")");
  }
  words();
  // The model: read when it changed, and now and then when it says it did not.
  ++sinceText_;
  const bool changed = s.revision != revision_ || s.sequence != sequence_;
  if (changed || sinceText_ >= 12) {
    std::string text;
    std::size_t opened = 0;
    bool none = false;
    ask([&] {
      text = doc::serializeDocument(w_->modeler().document());
      none = w_->modeler().document().objects().empty();
      for (const QString& a : app::recentActivity()) opened += a.contains(QStringLiteral("open:")) ? 1 : 0;
    });
    sinceText_ = 0;
    // Another model in place of a changed one: asked first.
    const bool another = s.undo == 0 && !s.redo && (undo_ > 0 || !wasClean_) && s.clean;
    if (another && !wasClean_ && !asked_) found("LOST", "another model in place of a changed one and no question");
    if (!changed && !s.modal && s.undo == undo_ && !difference(text_, text).empty() && s.clean && wasClean_ && !none && opened == opened_)
      found("SILENT", "changed, and it would close without asking: " + difference(text_, text));
    // One step, one Ctrl+Z.
    if (changed && s.undo == undo_ + 1 && !s.modal && !s.popup && !s.underway && op != "leave" && (undoAlways_ || unit() < 0.35)) {
      const auto press = [&](const char* name) {
        ask([&] {
          if (QAction* a = actionOf(w_, name))
            QMetaObject::invokeMethod(w_, [a] { a->trigger(); }, Qt::QueuedConnection);
        });
        settle();
        std::string there;
        ask([&] { there = doc::serializeDocument(w_->modeler().document()); });
        return there;
      };
      if (const std::string d = difference(text_, press("Ctrl+Z")); !d.empty()) found("UNDO", d + " | " + line(step));
      if (const std::string d = difference(text, press("Ctrl+Y")); !d.empty()) found("REDO", d + " | " + line(step));
      s = look();
    }
    text_ = std::move(text);
    opened_ = opened;
  }
  if (s.clean) asked_ = false;
  revision_ = s.revision;
  sequence_ = s.sequence;
  undo_ = s.undo;
  wasClean_ = s.clean;
  wasUnderway_ = s.underway;
  inWindow_ = s.modal ? inWindow_ + 1 : 0;
}

// --- choosing ------------------------------------------------------------------------------------------------------------
const std::vector<std::string>& numbersTyped() {
  static const std::vector<std::string> v = {"910", "1820", "2730", "455", "3000", "100", "1200,800", "3640,5460", "0", "-500", "0.5", "1", "99999999", "abc", "1200mm", "3m", "45", "90", "x3", "/4", "", "2,,3", "1e9", "=", "12;34"};
  return v;
}

json Hands::chooseInWindow(const Seen& s) {
  if (s.file) return unit() < 0.7 ? json{{"op", "file"}, {"name", one(std::vector<std::string>{"a.sbr", "b.sbr", "out.sbr", "out", "図面.pdf", "out.dxf", "無い.sbr", "broken.sbr", "c.csv"})}} : json{{"op", "key"}, {"key", "Esc"}};
  // What there is to press and fill in, as a person sees it.
  struct Way {
    std::string ref, kind, text;
    int items = 0, rows = 0, columns = 0;
    double low = 0, high = 0;
    bool whole = false;
  };
  std::vector<Way> fields, buttons;
  std::string windowName;
  ask([&] {
    QWidget* top = topWindow(w_);
    const json l = app::ui::list(top, {}, false, 400);
    for (const json& d : l["widgets"]) {
      if (!d.value("enabled", true)) continue;
      const std::string kind = d.value("kind", std::string()), ref = d.value("ref", std::string()), text = d.value("text", std::string());
      QWidget* target = app::ui::find(top, ref);
      if (!target || leftOut(qs(text)) || leftOut(target->toolTip())) continue;
      if (top == w_ && (qobject_cast<QTabWidget*>(target) || ref == "measurementBox")) continue;
      if (kind == "button" || kind == "check_box" || kind == "radio_button") buttons.push_back({ref, kind, text});
      else if (kind == "combo_box") fields.push_back({ref, kind, text, static_cast<int>(d["items"].size())});
      else if (kind == "line_edit" && !d.value("read_only", false)) fields.push_back({ref, kind, text});
      else if (kind == "text_edit") fields.push_back({ref, kind, text});
      else if (kind == "spin_box") {
        Way way{ref, kind, text};
        if (auto* a = qobject_cast<QDoubleSpinBox*>(target)) way.low = a->minimum(), way.high = a->maximum();
        if (auto* a = qobject_cast<QSpinBox*>(target)) way.low = a->minimum(), way.high = a->maximum(), way.whole = true;
        fields.push_back(way);
      } else if (kind == "table") fields.push_back({ref, kind, text, 0, static_cast<int>(d["rows"].size()), static_cast<int>(d["headers"].size())});
      else if (kind == "list" || kind == "tabs" || kind == "tree") fields.push_back({ref, kind, text, static_cast<int>(d[kind == "tabs" ? "tabs" : "items"].size())});
    }
  });
  const double r = unit();
  const auto press = [&](const Way& b) { return json{{"op", "press"}, {"ref", b.ref}, {"text", b.text}}; };
  if (s.modal && !s.message && inWindow_ > 14) return json{{"op", "leave"}};
  if (s.message) return r < 0.25 || buttons.empty() ? json{{"op", "key"}, {"key", "Esc"}} : r < 0.35 ? json{{"op", "key"}, {"key", "Return"}} : press(one(buttons));
  if (s.modal) {
    if (r < 0.05) return json{{"op", "key"}, {"key", "Esc"}};
    if (r < 0.10) return json{{"op", "key"}, {"key", "Return"}};
    if (r < 0.12) return json{{"op", "key"}, {"key", "Ctrl+Z"}};
    if (r < 0.14) return json{{"op", "resize"}, {"w", 300 + below(1300)}, {"h", 200 + below(800)}};
    if (r < 0.16) return json{{"op", "close"}};
    if (r < 0.18) return json{{"op", "click"}, {"x", unit()}, {"y", unit()}};  // the view behind
    if (r < 0.32)
      for (const Way& b : buttons)
        if (b.text == "OK" || b.text == "適用" || b.text.find("決定") != std::string::npos) return press(b);
  }
  if (!fields.empty() && (unit() < 0.6 || buttons.empty())) {
    const Way& f = one(fields);
    json step = {{"op", "set"}, {"ref", f.ref}};
    if (f.kind == "spin_box") {
      const double u = unit();
      const double v = u < 0.2 ? f.low : u < 0.35 ? f.high : u < 0.5 ? 0 : std::min(f.high, std::max(f.low, std::round(unit() * 4000)));
      step["value"] = f.whole ? json(static_cast<int>(v)) : json(v);
    } else if (f.kind == "combo_box") step["value"] = below(f.items);
    else if (f.kind == "line_edit" || f.kind == "text_edit") step["value"] = one(std::vector<std::string>{"", "架空の値", "910", "0", "-1", "1200,800", "X1", "99999999", "あ\nい", "<b>&\"'"});
    else if (f.kind == "table") {
      if (f.rows == 0 || f.columns == 0) return buttons.empty() ? json{{"op", "key"}, {"key", "Esc"}} : press(one(buttons));
      step["row"] = below(f.rows), step["column"] = below(f.columns);
      step["value"] = unit() < 0.2 ? json(unit() < 0.5) : json(one(std::vector<std::string>{"", "架空", "910", "0", "-1", "2700", "1.5"}));
    } else if (f.kind == "list") step["row"] = below(f.items), step["value"] = json();
    else if (f.kind == "tabs" || f.kind == "tree") {
      ask([&] {
        QWidget* target = app::ui::find(topWindow(w_), f.ref);
        if (auto* tabs = qobject_cast<QTabWidget*>(target); tabs && tabs->count()) step["value"] = str(tabs->tabText(below(tabs->count())));
        if (auto* tree = qobject_cast<QTreeWidget*>(target); tree && tree->topLevelItemCount()) step["value"] = str(tree->topLevelItem(below(tree->topLevelItemCount()))->text(0));
      });
    }
    return step;
  }
  if (buttons.empty()) return json{{"op", "key"}, {"key", "Esc"}};
  return press(one(buttons));
}

json Hands::choose() {
  const Seen s = look();
  if (s.popup) {
    std::vector<std::string> entries;
    ask([&] {
      if (auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget()))
        for (QAction* a : menu->actions())
          if (!a->isSeparator() && a->isEnabled() && !leftOut(a->text())) entries.push_back(str(a->text()));
    });
    if (!entries.empty() && unit() < 0.75) return {{"op", "menu"}, {"text", one(entries)}};
    return {{"op", "key"}, {"key", "Esc"}};
  }
  if (s.modal) return chooseInWindow(s);
  const double r = unit();
  std::normal_distribution<double> middle(0.5, 0.17);
  const auto at = [&] { return std::clamp(std::round((unit() < 0.85 ? middle(random_) : unit()) * 1000) / 1000, 0.005, 0.995); };
  const int mods = unit() < 0.85 ? 0 : 1 + below(6);
  if (r < 0.27) return {{"op", "click"}, {"x", at()}, {"y", at()}, {"mods", mods}};
  if (r < 0.37) {
    json step = {{"op", "drag"}, {"x", at()}, {"y", at()}, {"x2", at()}, {"y2", at()}, {"mods", mods}};
    const double b = unit();
    if (b < 0.12) step["button"] = "middle";
    else if (b < 0.18) step["button"] = "right";
    if (unit() < 0.15) step["key"] = one(std::vector<std::string>{"Esc", "Delete", "Ctrl+Z", "M", "Space", "Shift", "Return", "Right"});
    return step;
  }
  if (r < 0.41) return {{"op", "click"}, {"x", at()}, {"y", at()}, {"button", "right"}};
  if (r < 0.44) return {{"op", "double"}, {"x", at()}, {"y", at()}};
  if (r < 0.47) return {{"op", "wheel"}, {"x", at()}, {"y", at()}, {"turn", (unit() < 0.5 ? 120 : -120) * (1 + below(4))}};
  if (r < 0.49) return {{"op", "move"}, {"x", at()}, {"y", at()}};
  if (r < 0.61) return {{"op", "key"}, {"key", one(std::vector<std::string>{"Esc", "Return", "Delete", "Ctrl+Z", "Ctrl+Z", "Ctrl+Y", "Tab", "Backspace", "Up", "Right", "Ctrl+C", "Ctrl+X", "Ctrl+V", "Ctrl+A", "Ctrl+G", "Ctrl+Shift+G", "Ctrl+K", "Ctrl+H", "Ctrl+Shift+H", "Ctrl+L", "Alt+1", "Alt+0", "Space", "Ctrl+Shift+V", "Alt+X"})}};
  if (r < 0.68) return {{"op", "type"}, {"text", one(numbersTyped()) + (unit() < 0.8 ? "\n" : "")}};
  if (r < 0.72) return {{"op", "esc2"}};
  if (r < 0.73) return {{"op", "resize"}, {"w", 700 + below(900)}, {"h", 450 + below(500)}};
  if (r < 0.733 && !s.clean) return {{"op", "close"}};
  if (r < 0.83) return chooseInWindow(s);  // a panel's or a toolbar's
  // The menus, the tools among them.
  std::vector<std::string> tools, others, files;
  ask([&] {
    const json l = app::ui::list(w_, "/", true, 0);
    for (const json& a : l.value("menu_items", json::array())) {
      const std::string path = a.value("path", std::string());
      if (!a.value("enabled", false) || leftOut(qs(path))) continue;
      if (path.rfind("ファイル/", 0) == 0) files.push_back(path);
      else if (path.rfind("ツール/", 0) == 0 || path.rfind("描く/", 0) == 0 || path.rfind("作図/", 0) == 0) tools.push_back(path);
      else others.push_back(path);
    }
  });
  if (r < 0.90 && !tools.empty()) return {{"op", "action"}, {"path", one(tools)}};
  if (r < 0.975 && !others.empty()) return {{"op", "action"}, {"path", one(others)}};
  if (!files.empty()) return {{"op", "action"}, {"path", one(files)}};
  return {{"op", "key"}, {"key", "Space"}};
}

void Hands::take(const json& step) {
  ++gStep;
  now_ = step;
  steps_ << line(step) << std::endl;
  const auto start = Clock::now();
  if (doStep(step)) check(step);
  if (const double took = std::chrono::duration<double>(Clock::now() - start).count(); took > 4) std::fprintf(stderr, "took %.1f s: %s\n", took, line(step).c_str());
}

void Hands::begin(const json& first) {
  steps_.open(folder_ + "/steps.jsonl");
  now_ = first;
  pause(300);
  if (seed_ != "empty")
    ask([&] {
      QMetaObject::invokeMethod(w_, [this] { w_->openFile(qs(folder_ + "/a.sbr")); }, Qt::QueuedConnection);
    });
  settle();
  check(first);
}

void Hands::random(unsigned seed, int steps) {
  random_.seed(seed * 7919u + 17u);
  begin({{"op", "start"}});
  for (int i = 0; i < steps && !ended_; ++i) take(choose());
  if (!ended_) {
    take({{"op", "leave"}});
    take({{"op", "esc2"}});
    const bool dirty = !wasClean_;
    asked_ = false;
    take({{"op", "close"}});  // the last: asked when there is something to lose
    for (int i = 0; i < 40 && !ended_ && !asked_; ++i) {  // the ✕ may still wait behind a picture being drawn
      pause(200);
      if (settle().closed) ended_ = true;
    }
    if (!ended_ && !dirty) found("CLOSE", "nothing to save, and it does not close: " + look().modalTitle);
    if (!ended_ && dirty && !asked_) found("LOST", "no question on closing");
  }
}

void Hands::replay(const std::vector<json>& steps) {
  random_.seed(1);
  begin({{"op", "start"}});
  for (const json& step : steps)
    if (!ended_) take(step);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 5) {
    std::fprintf(stderr, "sbr_ui_fuzz run <file.sbr|empty> <seed> <steps> <work folder>\nsbr_ui_fuzz replay <file.sbr|empty> <steps.jsonl> <work folder> [undo]\n");
    return 2;
  }
  const bool replaying = std::string(argv[1]) == "replay";
  const std::string seed = argv[2], folder = std::filesystem::absolute(argv[replaying ? 4 : 5]).string();
  namespace fs = std::filesystem;
  std::vector<json> steps;
  if (replaying) {
    std::ifstream in(argv[3]);
    for (std::string l; std::getline(in, l);)
      if (json j = json::parse(l, nullptr, false); j.is_object()) steps.push_back(j);
  }
  // Everything the program keeps or writes stays in the work folder.
  fs::create_directories(folder + "/home/Documents");
  if (seed != "empty") fs::copy_file(seed, folder + "/a.sbr", fs::copy_options::overwrite_existing);
  std::ofstream(folder + "/broken.sbr") << "{\"format\": \"sketch";
  qputenv("HOME", QByteArray::fromStdString(folder + "/home"));
  qputenv("SBR_RECOVERY_DIR", QByteArray::fromStdString(folder + "/recovery"));
  for (const char* name : {"XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME", "https_proxy", "http_proxy", "HTTPS_PROXY", "HTTP_PROXY", "ALL_PROXY", "all_proxy"}) qunsetenv(name);
  fs::current_path(folder);
#ifndef _WIN32
  if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "xcb");
  for (const int sig : {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL}) std::signal(sig, onCrash);
#endif
  FuzzApplication app(argc, argv);
  QApplication::setApplicationName(QStringLiteral("SketchBRep"));
  QApplication::setOrganizationName(QStringLiteral("SketchBRep"));
  QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
  QApplication::setQuitOnLastWindowClosed(false);
  // Nothing goes out: no network, no other program.
  QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), 9));
  for (const char* scheme : {"http", "https", "file", "mailto"}) QDesktopServices::setUrlHandler(QString::fromLatin1(scheme), &app, "aboutQt");
  if (seed == "empty") {  // two files to open on the way
    doc::Modeler small;
    (void)small.save(folder + "/a.sbr");
  }
  {
    doc::Modeler small;
    (void)small.save(folder + "/b.sbr");
  }
  int code = 0;
  {
    app::MainWindow window;
    app.afterFailure = [&window] { window.modeler().history().abortTo(0); };
    window.resize(1400, 900);
    window.show();
    window.startNewProject();
    QObject::connect(&window.viewport(), &app::Viewport::toolFailed, [](const QString& why) {
      found("TOOL_FAILED", str(why));
      sayWhereThrown();
    });
    Hands hands(&window, seed, folder);
    std::thread work([&] {
      if (replaying) {
        hands.setUndoAlways(argc > 5);
        hands.replay(steps);
      } else {
        hands.random(static_cast<unsigned>(std::atoi(argv[3])), std::atoi(argv[4]));
      }
      std::fprintf(stderr, "ran %d\n", gStep.load() + 1);
      // Whatever still waits for an answer goes, then the loop ends.
      QMetaObject::invokeMethod(qApp, [] { std::_Exit(0); }, Qt::QueuedConnection);
    });
    code = QApplication::exec();
    work.join();
  }
  return code;
}
