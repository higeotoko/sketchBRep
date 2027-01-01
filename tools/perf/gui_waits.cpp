// Lane guispeed2 (docs/lanes/guispeed2.md): how long a whole house's windows take nothing in, for the things
// tools/bench/gui_speed.cpp does not do: saving, the permit's list read again, 図面一式 (made, paged, written out), one sheet's
// sample, the 部分詳細図. Driven by tools/perf/measure.py (which runs both, and takes the middle of three).
//
//   sbr_gui_waits <house.sbr> --only open|reopen|save|permit|wallq|sample|set:submit|set:construction [--json out.json]
//
// For each step: `stuck` the longest the program took nothing in (ms), `over` the sum of all such times above 300 ms, `done`
// until all was over, `peak` the most memory (MB) this process had while it ran. SBR_GUI_WAITS_LOG=file: each time above
// 300 ms with its begin and end on the monotonic clock (perf record -k CLOCK_MONOTONIC: see tools/perf/blame.py).
// The file is opened and saved only as a copy in a temporary folder.
#if __has_include("sbr/Counted.h")
#include "sbr/Counted.h"
#define SBR_COUNTED
#endif
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QListWidget>
#include <QProgressDialog>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "DrawingExport.h"
#include "MainWindow.h"
#include "PermitWorkflowPanel.h"
#include "SheetLayoutDialog.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"

using namespace sbr;
using namespace sbr::app;

namespace {
constexpr double kLong = 300.0;  // ms: what a person feels as stopped

double now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Linux alone (the file is not there elsewhere: 0).
double memory(const char* field) {
  QFile f(QStringLiteral("/proc/self/status"));
  if (!f.open(QIODevice::ReadOnly)) return 0.0;
  for (const QByteArray& line : f.readAll().split('\n'))
    if (line.startsWith(field)) return line.simplified().split(' ').value(1).toDouble() / 1024.0;
  return 0.0;
}
void forgetPeak() {
  QFile f(QStringLiteral("/proc/self/clear_refs"));
  if (f.open(QIODevice::WriteOnly)) f.write("5");
}

std::FILE* out = nullptr;
nlohmann::json rows = nlohmann::json::array();

// One step at a time: a beat every 2 ms, and the time between two beats is a time nothing was taken in.
class Step {
 public:
  explicit Step(const char* name) : name_(name) {
    forgetPeak();
    begin_ = last_ = now();
    QObject::connect(&timer_, &QTimer::timeout, [this] { beat(); });
    timer_.setTimerType(Qt::PreciseTimer);
    timer_.start(2);
  }
  void beat() {
    const double t = now(), gap = t - last_;
    if (gap > 5.0) done_ = t;
    stuck_ = std::max(stuck_, gap);
    if (gap > kLong) {
      over_ += gap;
      if (out) std::fprintf(out, "%.3f %.3f %s\n", last_ / 1e3, t / 1e3, name_), std::fflush(out);
    }
    last_ = t;
  }
  void until(const std::function<bool()>& ready) {
    while (!ready()) QApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents);
    done_ = now();
  }
  ~Step() {
    beat();
    const double until = now();  // what follows: till nothing took more than 5 ms for 0.3 s (at the most 5 s)
    done_ = std::max(done_, until);
    while (now() - done_ < 300.0 && now() - until < 5000.0) QApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents);
    timer_.stop();
    std::printf("%-44s stuck %8.0f  over %8.0f  done %8.0f  peak %6.0f MB\n", name_, stuck_, over_, done_ - begin_, memory("VmHWM"));
    std::fflush(stdout);
    rows.push_back({{"name", name_}, {"stuck", stuck_}, {"over", over_}, {"done", done_ - begin_}, {"peak", memory("VmHWM")}});
  }

 private:
  const char* name_;
  QTimer timer_;
  double begin_ = 0, last_ = 0, done_ = 0, stuck_ = 0, over_ = 0;
};

void rest(int ms) {
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) QApplication::processEvents(QEventLoop::AllEvents, 5);
}

// What `open` opens and waits in: `inside` is run in it, then it is closed.
template <class Window>
void within(const std::function<void()>& open, const std::function<void(Window*)>& inside) {
  bool seen = false;
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, [&] {
    auto* d = dynamic_cast<Window*>(QApplication::activeModalWidget());
    if (!d || seen || qobject_cast<QProgressDialog*>(QApplication::activeModalWidget())) return;
    seen = true;
    timer.stop();
    inside(d);
    d->reject();
  });
  timer.start(5);
  open();
  if (!seen) std::printf("(a window did not open)\n"), std::exit(1);
}
}  // namespace

int main(int argc, char** argv) {
  QStandardPaths::setTestModeEnabled(true);
  QApplication app(argc, argv);
  QString given, json, only;
  for (int i = 1; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--only") && i + 1 < argc) only = QString::fromLocal8Bit(argv[++i]);
    else if (!std::strcmp(argv[i], "--json") && i + 1 < argc) json = QString::fromLocal8Bit(argv[++i]);
    else given = QString::fromLocal8Bit(argv[i]);
  }
  if (const char* log = std::getenv("SBR_GUI_WAITS_LOG")) out = std::fopen(log, "w");
  QTemporaryDir place;
  const QString file = place.filePath(QStringLiteral("house.sbr"));
  if (!QFile::copy(given, file)) return std::printf("no such file\n"), 1;
  QFile::setPermissions(file, QFile::ReadOwner | QFile::WriteOwner);

  MainWindow w;
  w.resize(1500, 950);
  w.show();
  rest(300);
  auto& m = w.modeler();
  {
    Step step("open the file");
    if (!w.openFile(file, true)) return 1;  // as from the menu
    step.until([&] { return !w.viewport().openingInSlices(); });
  }
  while (w.verifyingRecipes()) rest(20);
  doc::ObjectId wall, beam;
  for (const doc::Object& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end()) continue;
    if (k->second == "wall" && wall.empty() && !o.shape.IsNull()) wall = o.id;
    if (k->second == "floor_beam" && beam.empty()) beam = o.id;
  }
  const auto touch = [&] { m.setAttribute({beam}, "guispeed", std::to_string(m.history().undoCount())); };
  const auto act = [&](const char* name) {
    auto* a = w.findChild<QAction*>(QString::fromLatin1(name));
    if (!a) std::printf("(no action %s)\n", name), std::exit(1);
    return a;
  };

  // Whether what is kept grows with every file opened (not among the steps measure.py takes).
  if (only == QLatin1String("reopen"))
    for (int k = 0; k < 6; ++k) {
      {
        Step step("opened once more and saved");
        if (!w.openFile(file, true)) return 1;
        while (w.viewport().openingInSlices() || w.verifyingRecipes()) rest(20);
        if (!w.saveFile(file)) return 1;
      }
      std::printf("  now %.0f MB\n", memory("VmRSS"));
      std::fflush(stdout);
    }
  if (only == QLatin1String("save")) {
    touch();
    rest(300);
    Step step("save over the file");
    if (!w.saveFile(file)) return 1;
  }
  if (only == QLatin1String("wallq")) {
    touch();
    rest(300);
    Step step("wall quantity: the window, after an edit");
    within<QDialog>([&] { act("wallQuantityAction")->trigger(); }, [&](QDialog*) { rest(400); });
  }
  if (only == QLatin1String("permit")) {
    PermitWorkflowPanel* permit = nullptr;
    QListWidget* stages = nullptr;
    const auto read = [&] { return !permit->reading(); };
    {
      Step step("permit: opened");
      w.showPermitWorkflow();
      for (QWidget* child : w.findChildren<QWidget*>())
        if (auto* panel = dynamic_cast<PermitWorkflowPanel*>(child)) permit = panel;
      stages = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
      step.until(read);
    }
    for (const auto& [row, name] : {std::pair<int, const char*>{4, "permit: stage 5's list, after a wall moved"}, {7, "permit: stage 8's list, after a wall moved"}, {10, "permit: stage 11's list, after a wall moved"}}) {
      stages->setCurrentRow(row);
      rest(50);
      while (permit->reading()) rest(5);
      rest(200);
      Step step(name);
      if (!m.move({wall}, gp_Vec(10, 0, 0)) && !m.move({wall}, gp_Vec(0, 10, 0))) return 1;
      rest(20);  // (the model's listener asks for the reading)
      step.until(read);
    }
    {
      Step step("permit: every stage counted");
      QElapsedTimer t;
      t.start();
      step.until([&] { return permit->counted() || t.elapsed() > 90000; });
    }
  }
  if (only == QLatin1String("sample")) {
    std::optional<Step> made;
    const auto look = [&](DrawingDialog* d) {
      while (d->computing() || (!d->sheet() && d->lastError().isEmpty())) rest(5);
      made.reset();
      const QString path = place.filePath(QStringLiteral("one.pdf"));
      Step step("one sheet: written as a PDF");
      if (!d->exportTo(path)) std::printf("(not written)\n");
    };
    made.emplace("one sheet: the sample shown");
    within<DrawingDialog>([&] { act("exportDrawingAction")->trigger(); }, look);
  }
  if (only.startsWith(QLatin1String("set:"))) {
    const std::string purpose = only.mid(4).toStdString();
    if (const Status s = m.setDrawingChoices({{"drawing_set_purpose", purpose}}); !s) return std::printf("%s\n", s.message().c_str()), 1;
    rest(300);
    std::optional<Step> opened;
    const auto set = [&](SheetLayoutDialog* d) {
      opened.reset();
      const QString folder = place.filePath(QStringLiteral("files"));
      QDir().mkpath(folder);
      {
        Step step("set: every sheet made");
        step.until([&] { return !d->computing(); });
      }
      std::printf("%s: %d sheets\n", purpose.c_str(), d->pages());
      {
        Step step("set: paged through (10 sheets)");
        for (int k = 0; k < 10; ++k) d->showPage(k * std::max(1, d->pages() / 10)), rest(20);
      }
      if (purpose == "construction") {
        Step step("set: a 部分詳細図 shown");
        for (int k = 0; k < d->pages(); ++k) {
          d->showPage(k);
          if (d->sheet() && d->sheet()->title.find(doc::kPartialDetailTitle) != std::string::npos) break;
        }
      }
      {
        Step step("set: written as a PDF");
        if (const auto r = d->exportPdf(place.filePath(QStringLiteral("set.pdf"))); !r) std::printf("(%s)\n", r.error().c_str());
      }
      {
        Step step("set: written as DXF");
        if (const auto r = d->exportFiles(folder, QStringLiteral("dxf")); !r) std::printf("(%s)\n", r.error().c_str());
      }
    };
    opened.emplace("set: the window opened");
    within<SheetLayoutDialog>([&] { act("sheetLayoutAction")->trigger(); }, set);
    // An edit that draws nothing else, then the window again: the old sheets at once, all of them made again.
    touch();
    rest(300);
    Step step("set: opened again after an edit");
    within<SheetLayoutDialog>([&] { act("sheetLayoutAction")->trigger(); }, [&](SheetLayoutDialog* d) {
      while (d->computing()) rest(5);
      rest(200);
    });
  }
#ifdef SBR_COUNTED
  if (qEnvironmentVariableIsSet("SBR_GUI_WAITS_COUNTS"))  // how often the heavy parts were worked out in all of it (docs/lanes/guispeed2.md)
    for (const char* name : {"undrawn walls", "frame braces", "site fits", "permit checks", "submission diagnostics"})
      std::printf("worked out: %-24s %6llu\n", name, static_cast<unsigned long long>(sbr::Counted::times(name)));
  std::fflush(stdout);
#endif
  if (!json.isEmpty()) {
    QFile f(json);
    if (f.open(QIODevice::WriteOnly)) f.write(QByteArray::fromStdString(rows.dump(1)));
  }
  place.remove();
  std::_Exit(0);  // (what is still read on other threads is not waited for)
}
