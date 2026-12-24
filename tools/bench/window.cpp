// How long the window waits while a person works on a house (docs/lanes/perf6.md): a wall held and moved with the mouse,
// let go, taken back, and the screen drawn again from another side.
//
//   sbr_window_bench <house.sbr> [--steps 12] [--rounds 3] [--waiting]
//
// --waiting: the walls that go along are worked out while the mouse waits, as before the lane. --rounds 0: only the opening
// and the drawing. Milliseconds: the middle and
// the longest of the steps. Needs a screen (Linux: xvfb-run -s "-screen 0 1600x1000x24").
#include <QApplication>
#include <QElapsedTimer>
#include <QMouseEvent>
#include <QStandardPaths>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "FollowGhost.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::app;

namespace {
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
  QApplication::sendEvent(w, &event);
}
void rest(int ms) {
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) QApplication::processEvents(QEventLoop::AllEvents, 5);
}
double timed(const std::function<void()>& work) {
  QElapsedTimer t;
  t.start();
  work();
  return static_cast<double>(t.nsecsElapsed()) / 1e6;
}
void tell(const char* what, std::vector<double> ms) {
  std::sort(ms.begin(), ms.end());
  if (!ms.empty()) std::printf("%-46s middle %8.1f ms   longest %8.1f ms\n", what, ms[ms.size() / 2], ms.back());
  std::fflush(stdout);
}
}  // namespace

int main(int argc, char** argv) {
  QStandardPaths::setTestModeEnabled(true);
  QApplication app(argc, argv);
  QString file;
  int steps = 12, rounds = 3;
  for (int i = 1; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--steps") && i + 1 < argc) steps = std::max(1, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--rounds") && i + 1 < argc) rounds = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--waiting")) FollowGhost::setQuickMs(std::numeric_limits<double>::infinity());
    else file = QString::fromLocal8Bit(argv[i]);
  }
  MainWindow window;
  window.resize(1500, 950);
  window.show();
  rest(300);
  bool opened = false;
  tell("opened, on the screen", {timed([&] {
         opened = window.openFile(file);
         window.viewport().syncNow();
         window.viewport().repaint();
       })});
  if (!opened) return 1;
  rest(500);
  Viewport& vp = window.viewport();
  auto& m = window.modeler();

  // The wall with the most openings, seen from above and in front.
  doc::ObjectId held;
  std::size_t most = 0;
  Bnd_Box all;
  for (const doc::Object& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall") continue;
    all.Add(m.document().worldBounds(o));
    const auto openings = m.openings(o.id);
    const std::size_t count = openings ? openings->size() + 1 : 1;
    if (count > most) most = count, held = o.id;
  }
  if (held.empty()) return 1;
  const gp_Pnt low = all.CornerMin(), high = all.CornerMax(), middle((low.XYZ() + high.XYZ()) / 2);
  doc::CameraState cam;
  const auto from = [&](double x) {
    cam.eye = {middle.X() + x, middle.Y() - 14000, middle.Z() + 22000};
  };
  cam.target = {middle.X(), middle.Y(), middle.Z()};
  from(-9000);
  cam.up = {0, 0, 1};
  cam.perspective = false;
  cam.scale = 1.6 * std::max(high.X() - low.X(), high.Y() - low.Y());
  std::vector<double> turned;
  for (int k = 0; k < steps; ++k) {
    from(-9000 + 600.0 * k);
    turned.push_back(timed([&] {
      vp.restoreCamera(cam);
      vp.repaint();
    }));
    QApplication::processEvents();
  }
  tell("the screen drawn again from another side", turned);
  if (rounds < 1) return 0;

  const Bnd_Box box = m.document().worldBounds(*m.document().find(held));
  const gp_Pnt a = box.CornerMin(), b = box.CornerMax(), base((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, a.Z());
  const bool alongX = b.X() - a.X() >= b.Y() - a.Y();
  const auto place = [&](double d) { return vp.toWidget(alongX ? gp_Pnt(base.X(), base.Y() + d, base.Z()) : gp_Pnt(base.X() + d, base.Y(), base.Z())); };
  constexpr double kStep = 270.0;  // mm: more than what the mouse is drawn to the points nearby
  std::vector<double> moved, letGo, back;
  for (int round = 0; round < rounds; ++round) {
    window.activateTool(MainWindow::ToolId::Select);
    rest(600);  // (not a double click)
    window.activateTool(MainWindow::ToolId::Move);
    window.setSelection({held});
    send(&vp, QEvent::MouseMove, place(0), Qt::NoButton, Qt::NoButton);
    send(&vp, QEvent::MouseButtonPress, place(0), Qt::LeftButton, Qt::LeftButton);
    send(&vp, QEvent::MouseButtonRelease, place(0), Qt::LeftButton, Qt::NoButton);
    rest(50);
    for (int k = 1; k <= steps; ++k) {
      moved.push_back(timed([&] {
        send(&vp, QEvent::MouseMove, place(-kStep * k), Qt::NoButton, Qt::NoButton);
        vp.repaint();
      }));
      moved.back() = std::max(moved.back(), timed([&] { rest(10); }) - 10.0);  // what is left for the events after it
    }
    rest(round == 0 ? 0 : 1200 * round);  // let go at once, and after looking at it
    const auto done = m.history().undoCount();
    letGo.push_back(timed([&] {
      send(&vp, QEvent::MouseButtonPress, place(-kStep * steps), Qt::LeftButton, Qt::LeftButton);
      send(&vp, QEvent::MouseButtonRelease, place(-kStep * steps), Qt::LeftButton, Qt::NoButton);
      vp.syncNow();
      vp.repaint();
    }));
    if (m.history().undoCount() != done + 1) std::printf("(not moved)\n");
    rest(300);
    back.push_back(timed([&] {
      m.undo();
      vp.syncNow();
      vp.repaint();
    }));
    rest(300);
  }
  tell("a step of the mouse with a wall held", moved);
  for (std::size_t k = 0; k < letGo.size(); ++k) std::printf("let go after %.1f s                               %8.1f ms\n", 1.2 * static_cast<double>(k), letGo[k]);
  tell("taken back (undo)", back);
  return 0;
}
