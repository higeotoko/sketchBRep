// How long the window keeps a person waiting on a whole house, one thing at a time (docs/lanes/guispeed1.md): opening,
// selecting, dragging a window and a wall, a wall's length, undo, storeys, the lists, the checks, a row to its place, autosave.
//
//   sbr_gui_speed <house.sbr> [--rounds 3] [--only regex] [--json out.json]
//
// For each, in ms: `back` until the call or the click returned with the view drawn, `stuck` the longest the window took nothing
// in on the way (while a wait is said on the screen, with its 中止, it does take things in), `own` the same without the drawing of the view (a machine without a graphics card draws it
// many times slower than the owner's), `done` until all that followed was over, `draws` how often the view was drawn. Needs a screen
// (Linux: xvfb-run -s "-screen 0 1600x1000x24").
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QFile>
#include <QListWidget>
#include <QMouseEvent>
#include <QPointer>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTableWidget>
#include <QProgressDialog>
#include <QTimer>
#include <QTreeWidget>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include <Bnd_Box.hxx>

#include "MainWindow.h"
#include "PermitWorkflowPanel.h"
#include "PropertiesPanel.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::app;

namespace {
double since(const QElapsedTimer& t) { return static_cast<double>(t.nsecsElapsed()) / 1e6; }

struct Row {
  std::string name;
  std::vector<double> back, stuck, own, done, draws;
  double limit = 100.0;
};
std::vector<Row> rows;
QString only;
int rounds = 3;

double middle(std::vector<double> v) {
  std::sort(v.begin(), v.end());
  return v.empty() ? 0.0 : v[v.size() / 2];
}
double longest(const std::vector<double>& v) { return v.empty() ? 0.0 : *std::max_element(v.begin(), v.end()); }

bool wanted(const char* name) { return only.isEmpty() || QRegularExpression(only).match(QString::fromUtf8(name)).hasMatch(); }

Row& rowOf(const char* name, double limit) {
  for (Row& r : rows)
    if (r.name == name) return r;
  rows.push_back({name, {}, {}, {}, {}, {}, limit});
  return rows.back();
}

void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
  QApplication::sendEvent(w, &event);
}

Viewport* view = nullptr;

struct Took {
  double back = 0.0, stuck = 0.0, own = 0.0, done = 0.0, draws = 0.0;
  Viewport::Drawn at = view->drawn();
  void block(double ms) {  // the window took nothing in for this long
    const Viewport::Drawn now = view->drawn();
    stuck = std::max(stuck, ms), own = std::max(own, ms - (now.ms - at.ms)), draws += now.times - at.times;
    at = now;
  }
};

// Events until nothing took more than 2 ms for `quiet` ms (at the most 8 s). SBR_GUI_SPEED_LIVE=1 tells each as it goes.
void settle(const QElapsedTimer& from, Took& took, double quiet = 250.0) {
  took.done = since(from);
  while (since(from) - took.done < quiet && since(from) < 8000.0) {
    const double before = since(from);
    QApplication::processEvents(QEventLoop::AllEvents);
    const double after = since(from);
    if (after - before > 2.0) took.block(after - before), took.done = after;
  }
}
void settle() {
  QElapsedTimer t;
  t.start();
  Took took;
  settle(t, took);
}
void rest(int ms) {
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) QApplication::processEvents(QEventLoop::AllEvents, 5);
}

void keep(const char* name, double limit, const Took& t) {
  static const bool live = qEnvironmentVariableIsSet("SBR_GUI_SPEED_LIVE");
  Row& r = rowOf(name, limit);
  r.back.push_back(t.back), r.stuck.push_back(t.stuck), r.own.push_back(t.own), r.done.push_back(t.done), r.draws.push_back(t.draws);
  if (live) std::printf("%-42s %9.1f %9.1f %9.1f %9.1f %5.0f\n", name, t.back, t.stuck, t.own, t.done, t.draws), std::fflush(stdout);
}

// While a wait is said on the screen (WorkedAhead.h) the program takes things in: each stretch between two beats is one block.
struct Beat {
  Took& took;
  const QElapsedTimer& from;
  double last = 0.0;
  QTimer timer;
  Beat(Took& to, const QElapsedTimer& clock) : took(to), from(clock) {
    QObject::connect(&timer, &QTimer::timeout, [this] { beat(); });
    timer.start(5);
  }
  void beat() {
    const double now = since(from);
    took.block(now - last), last = now;
  }
};

void timed(Viewport& vp, const char* name, const std::function<void()>& work, double limit = 100.0) {
  Took took;
  QElapsedTimer t;
  t.start();
  {
    Beat beat(took, t);
    work();
    vp.repaint();
    beat.beat();
    took.back = since(t);
  }
  settle(t, took);
  keep(name, limit, took);
}

// A window that holds the program till it is closed: opened, drawn; `inside` works on it, then it is closed.
void window(const char* name, const std::function<void()>& open, const std::function<void(QDialog*)>& inside = {}) {
  QElapsedTimer t;
  bool seen = false;
  Took took;
  t.start();
  Beat beat(took, t);
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, [&] {
    auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!d || !d->isVisible() || qobject_cast<QProgressDialog*>(d)) return;  // the wait is not the window
    if (seen) return d->reject();  // what opened over it
    seen = true;
    timer.stop();
    d->repaint();
    beat.beat(), beat.timer.stop();
    took.back = since(t);
    settle(t, took, 100.0);
    keep(name, 100.0, took);
    const QPointer<QDialog> kept = d;
    if (inside) inside(d);
    if (kept && kept->isVisible()) kept->reject();
    timer.start(50);
  });
  timer.start(0);
  open();
  timer.stop();
  if (!seen) std::printf("(not opened: %s)\n", name);
  settle();
}
}  // namespace

int main(int argc, char** argv) {
  QStandardPaths::setTestModeEnabled(true);
  QApplication app(argc, argv);
  QString file, json;
  for (int i = 1; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--rounds") && i + 1 < argc) rounds = std::max(1, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--only") && i + 1 < argc) only = QString::fromLocal8Bit(argv[++i]);
    else if (!std::strcmp(argv[i], "--json") && i + 1 < argc) json = QString::fromLocal8Bit(argv[++i]);
    else file = QString::fromLocal8Bit(argv[i]);
  }
  QElapsedTimer whole;
  whole.start();
  MainWindow w;
  w.resize(1500, 950);
  w.show();
  rest(300);
  Viewport& vp = w.viewport();
  view = &vp;
  auto& m = w.modeler();
  bool opened = false;
  timed(vp, "open the file", [&] { opened = w.openFile(file); });
  if (!opened) return 1;
  // The recipes are checked on a thread of their own after opening: out of the way of the rest.
  while (w.verifyingRecipes()) rest(20);
  const auto kindOf = [](const doc::Object& o) {
    const auto k = o.attributes.find("kind");
    return k == o.attributes.end() ? std::string() : k->second;
  };
  std::printf("%s: %zu things\n", qPrintable(file), m.document().objects().size());

  // The wall with the most openings, a beam, a room, and a window.
  std::vector<doc::ObjectId> walls;
  doc::ObjectId beam, room;
  for (const doc::Object& o : m.document().objects()) {
    const std::string kind = kindOf(o);
    if (kind == "wall" && !o.shape.IsNull()) walls.push_back(o.id);
    if (kind == "floor_beam" && beam.empty()) beam = o.id;
    if (kind == "room" && room.empty()) room = o.id;
  }
  const auto openings = doc::openingSchedule(m.document()).rows;
  std::vector<std::pair<int, doc::ObjectId>> byOpenings;
  for (const auto& id : walls)
    byOpenings.push_back({-static_cast<int>(std::count_if(openings.begin(), openings.end(), [&](const auto& r) { return r.host == id; })), id});
  std::stable_sort(byOpenings.begin(), byOpenings.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  if (byOpenings.empty()) return 1;
  const doc::ObjectId wall = byOpenings.front().second;

  const auto act = [&](const char* name) {
    auto* a = w.findChild<QAction*>(QString::fromLatin1(name));
    if (!a) std::printf("(no action %s)\n", name);
    return a;
  };
  const auto byText = [&](const QString& text) {
    for (auto* a : w.findChildren<QAction*>())
      if (a->text().contains(text)) return a;
    std::printf("(no action %s)\n", qPrintable(text));
    return static_cast<QAction*>(nullptr);
  };
  const auto undo = [&] { byText(QStringLiteral("元に戻す"))->trigger(); };
  const auto redo = [&] { byText(QStringLiteral("やり直し"))->trigger(); };
  w.activateTool(MainWindow::ToolId::Select);
  vp.setStandardView(Viewport::StandardView::Iso);
  vp.fitAll();
  rest(300);

  for (int k = 0; k < rounds; ++k) {
    if (wanted("draw the view")) timed(vp, "draw the view (nothing changed)", [] {}, 33.0);
    if (wanted("turn the view (a step)"))
      for (int s = 0; s < 4; ++s)
        timed(vp, "turn the view (a step)", [&] {
          const QPoint c = vp.rect().center();
          if (s == 0) send(&vp, QEvent::MouseButtonPress, c, Qt::MiddleButton, Qt::MiddleButton);
          send(&vp, QEvent::MouseMove, c + QPoint(6 * (s + 1), 0), Qt::NoButton, Qt::MiddleButton);
          if (s == 3) send(&vp, QEvent::MouseButtonRelease, c + QPoint(24, 0), Qt::MiddleButton, Qt::NoButton);
        }, 33.0);
    if (wanted("the mouse over the house (a step)"))
      for (int s = 0; s < 8; ++s)
        timed(vp, "the mouse over the house (a step)", [&] {
          send(&vp, QEvent::MouseMove, vp.rect().center() + QPoint(-80 + 23 * s, 11 * s - 30), Qt::NoButton, Qt::NoButton);
        }, 33.0);
    if (wanted("select a thing by a click")) {
      timed(vp, "select a thing by a click", [&] {
        const QPoint c = vp.rect().center() + QPoint(30 * k, 10 * k);
        send(&vp, QEvent::MouseButtonPress, c, Qt::LeftButton, Qt::LeftButton);
        send(&vp, QEvent::MouseButtonRelease, c, Qt::LeftButton, Qt::NoButton);
      });
      rest(600);  // (not a double click)
    }
    if (wanted("select a wall")) timed(vp, "select a wall", [&] { w.setSelection({wall}); });
    if (wanted("select a beam") && !beam.empty()) timed(vp, "select a beam", [&] { w.setSelection({beam}); });
    if (wanted("select a room") && !room.empty()) timed(vp, "select a room", [&] { w.setSelection({room}); });
    if (wanted("select all")) {
      timed(vp, "select all", [&] { byText(QStringLiteral("すべて選択"))->trigger(); });
      timed(vp, "select all: let go", [&] { w.setSelection({}); });
    }
  }
  w.setSelection({});

  // A window dragged along its wall in the plan of its storey.
  const auto levels = m.levels();
  if (wanted("drag a window") && !levels.empty()) {
    int made = 0;
    for (const auto& r : openings) {
      if (made >= rounds) break;
      if (r.kind != "window" || r.width < 500) continue;
      const doc::FloorLevel* on = nullptr;
      for (const auto& l : levels)
        if (l.elevation <= r.bottom + 1 && r.bottom < l.elevation + 1100 && l.elevation + 1100 < r.bottom + r.height && (!on || l.elevation > on->elevation)) on = &l;
      if (!on) continue;
      w.showPlanAt(on->elevation, QString::fromStdString(on->name));
      vp.fitAll();
      settle();
      const gp_Vec along = gp_Vec(0, 0, 1).Crossed(gp_Vec(r.normal));
      const gp_Pnt mid = r.center.Translated(gp_Vec(r.normal) * (-r.depth / 2));
      const auto at = [&](double d) { return vp.toWidget(gp_Pnt(mid.XYZ() + along.XYZ() * d)); };
      const auto had = m.history().undoCount();
      send(&vp, QEvent::MouseMove, at(0), Qt::NoButton, Qt::NoButton);
      timed(vp, "drag a window: the press", [&] { send(&vp, QEvent::MouseButtonPress, at(0), Qt::LeftButton, Qt::LeftButton); });
      const Row kept = [&] {
        for (const Row& x : rows)
          if (x.name == "drag a window: a step") return x;
        return Row{};
      }();
      for (int s = 1; s <= 8; ++s)
        timed(vp, "drag a window: a step", [&] { send(&vp, QEvent::MouseMove, at(40.0 * s), Qt::NoButton, Qt::LeftButton); }, 33.0);
      timed(vp, "drag a window: let go", [&] { send(&vp, QEvent::MouseButtonRelease, at(320), Qt::LeftButton, Qt::NoButton); });
      if (m.history().undoCount() > had) {
        ++made;
        timed(vp, "drag a window: undo", undo);
      } else {  // another thing took the press, or there was no room: not one of the numbers
        for (Row& x : rows) {
          if (x.name == "drag a window: a step") x = kept;
          if (x.name == "drag a window: let go" || x.name == "drag a window: the press") x.back.pop_back(), x.stuck.pop_back(), x.own.pop_back(), x.done.pop_back(), x.draws.pop_back();
        }
      }
      rest(500);
    }
    if (!made) std::printf("(no window could be dragged)\n");
    vp.unlockView();
    vp.setStandardView(Viewport::StandardView::Iso);
    vp.fitAll();
    w.setSelection({});
    rest(300);
  }

  // A wall held by the move tool.
  if (wanted("drag a wall")) {
    const Bnd_Box box = m.document().worldBounds(*m.document().find(wall));
    const gp_Pnt a = box.CornerMin(), b = box.CornerMax(), base((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, a.Z());
    const bool alongX = b.X() - a.X() >= b.Y() - a.Y();
    vp.setStandardView(Viewport::StandardView::Top);
    vp.fitAll();
    const auto place = [&](double d) { return vp.toWidget(alongX ? gp_Pnt(base.X(), base.Y() + d, base.Z()) : gp_Pnt(base.X() + d, base.Y(), base.Z())); };
    for (int k = 0; k < rounds; ++k) {
      w.activateTool(MainWindow::ToolId::Select);
      rest(600);
      w.activateTool(MainWindow::ToolId::Move);
      w.setSelection({wall});
      const auto had = m.history().undoCount();
      send(&vp, QEvent::MouseMove, place(0), Qt::NoButton, Qt::NoButton);
      send(&vp, QEvent::MouseButtonPress, place(0), Qt::LeftButton, Qt::LeftButton);
      send(&vp, QEvent::MouseButtonRelease, place(0), Qt::LeftButton, Qt::NoButton);
      rest(50);
      for (int s = 1; s <= 4; ++s)
        timed(vp, "drag a wall: a step", [&] { send(&vp, QEvent::MouseMove, place(-270.0 * s), Qt::NoButton, Qt::NoButton); }, 33.0);
      timed(vp, "drag a wall: let go", [&] {
        send(&vp, QEvent::MouseButtonPress, place(-1080), Qt::LeftButton, Qt::LeftButton);
        send(&vp, QEvent::MouseButtonRelease, place(-1080), Qt::LeftButton, Qt::NoButton);
      });
      if (m.history().undoCount() == had) std::printf("(the wall did not move)\n");
      else timed(vp, "drag a wall: undo", undo);
    }
    w.activateTool(MainWindow::ToolId::Select);
    vp.setStandardView(Viewport::StandardView::Iso);
    vp.fitAll();
  }

  // The wall's length in the properties: the first wall that takes it.
  auto* panel = w.findChild<PropertiesPanel*>();
  doc::ObjectId resized;
  double length = 0.0;
  const auto findResized = [&] {
    if (!resized.empty() || !panel) return;
    for (const auto& [n, id] : byOpenings) {
      const auto info = m.memberInfo(id);
      if (!info) continue;
      double now = 0.0;
      for (const auto& f : info->fields)
        if (f.key == "length" && f.editable) now = f.value;
      if (now <= 0.0) continue;
      const auto had = m.history().undoCount();
      doc::Modeler::MemberChange change;
      change.length = now + 91.0;
      if (m.changeMember(id, change) && m.history().undoCount() > had) {
        m.undo();
        resized = id, length = now;
        break;
      }
    }
    settle();
  };
  const auto lengthen = [&](const char* change, const char* back, const char* again) {
    findResized();
    if (resized.empty()) return void(std::printf("(no wall takes a length)\n"));
    w.setSelection({resized});
    rest(100);
    const auto had = m.history().undoCount();
    timed(vp, change, [&] {
      emit panel->partSizeEdited(resized, QStringLiteral("length"), length + 91.0);
      while (m.history().undoCount() == had) QApplication::processEvents();
    });
    timed(vp, back, undo);
    if (again) timed(vp, again, redo), undo();
    rest(300);
  };
  if (wanted("a wall's length"))
    for (int k = 0; k < rounds; ++k) lengthen("a wall's length", "a wall's length: undo", "a wall's length: redo");

  // Storeys.
  std::vector<doc::FloorLevel> floors;
  for (const auto& l : levels)
    if (doc::isFloorLevelName(l.name)) floors.push_back(l);
  std::stable_sort(floors.begin(), floors.end(), [](const auto& a, const auto& b) { return a.elevation < b.elevation; });
  const doc::FloorLevel* first = floors.empty() ? nullptr : &floors.front();
  const doc::FloorLevel* second = nullptr;
  for (const auto& l : floors)
    if (first && !second && l.elevation > first->elevation + 1000) second = &l;
  if (first && second && wanted("storey"))
    for (int k = 0; k < rounds; ++k) {
      timed(vp, "storey: the 1st floor's plan", [&] { w.showPlanAt(first->elevation, QStringLiteral("1FL")); });
      timed(vp, "storey: the 2nd floor's plan", [&] { w.showPlanAt(second->elevation, QStringLiteral("2FL")); });
      timed(vp, "storey: back to 3D", [&] {
        vp.unlockView();
        vp.setStandardView(Viewport::StandardView::Iso);
      });
      timed(vp, "storey: the 1st floor alone in 3D", [&] { vp.showStorey(Viewport::StoreyShown{first->elevation, second->elevation}); });
      timed(vp, "storey: all of them", [&] { vp.showStorey(std::nullopt); });
    }
  if (wanted("hide a tag"))
    for (int k = 0; k < rounds; ++k) {
      auto* list = w.tagList();
      if (list->count() < 2) break;
      timed(vp, "hide a tag", [&] { list->item(list->count() - 1)->setCheckState(Qt::Unchecked); });
      timed(vp, "hide a tag: back", [&] { list->item(list->count() - 1)->setCheckState(Qt::Checked); });
      timed(vp, "hide a tag: undo of both", [&] { undo(), undo(); });
    }

  // The lists: the first time, after an edit (the model changed: nothing kept is right any more), and again.
  const auto touch = [&] {
    if (beam.empty()) return;
    m.setAttribute({beam}, "guispeed", std::to_string(m.history().undoCount()));
    settle();
  };
  const auto lists = [&](const char* fresh, const char* again, const std::function<void()>& open, const std::function<void(QDialog*)>& inside = {}) {
    if (!wanted(fresh)) return;
    for (int k = 0; k < rounds; ++k) {
      touch();
      window(fresh, open);
      window(again, open, inside);
    }
  };
  // 「この場所を見る」 of the row in the middle of the window's table.
  const auto jump = [&](const char* name, const char* table) {
    return [&vp, name, table](QDialog* d) {
      auto* t = d->findChild<QTableWidget*>(QString::fromLatin1(table));
      auto* show = d->findChild<QAbstractButton*>(QStringLiteral("rowShowPlace"));
      if (!t || !show || t->rowCount() == 0) return void(std::printf("(no row to go to)\n"));
      t->setFocus();
      t->selectRow(t->rowCount() / 2);
      timed(vp, name, [&] {
        show->click();
        QApplication::processEvents();
      });
    };
  };
  const auto trigger = [&](const char* name) {
    return [a = act(name)] {
      if (a) a->trigger();
    };
  };
  lists("list of rooms: after an edit", "list of rooms: again", trigger("roomsListAction"), jump("row to its room", "roomsTable"));
  lists("list of openings: after an edit", "list of openings: again", trigger("schedulesAction"), jump("row to its opening", "openingRowsTable"));
  lists("wall quantity: after an edit", "wall quantity: again", trigger("wallQuantityAction"));
  lists("member check: after an edit", "member check: again", trigger("memberCheckAction"));

  // A device put in the middle of a room in the plan (lane blankwalk2), the stages not shown, then with stage 9 beside the view:
  // the click till it answers, and till the stage is read again.
  const auto devices = [&](const char* put, const char* again, const std::function<void()>& after) {
    std::vector<doc::RoomInfo> rooms;
    for (const auto& r : doc::Modeler::roomsIn(m.document()))
      if (first && std::abs(r.at.Z() - first->elevation) < 300 && r.closed && r.centreArea > 4e6) rooms.push_back(r);
    QAction* smoke = byText(QStringLiteral("煙式"));
    if (rooms.empty() || !smoke) return void(std::printf("(no room to put a device in)\n"));
    w.showPlanAt(first->elevation, QString::fromStdString(first->name));
    vp.fitAll();
    settle();
    for (int k = 0; k < rounds; ++k) {
      const doc::RoomInfo& room = rooms[static_cast<std::size_t>(k) % rooms.size()];
      smoke->trigger();
      rest(600);
      const auto had = m.history().undoCount();
      const QPoint at = vp.toWidget(room.at);
      timed(vp, put, [&] {
        send(&vp, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
        send(&vp, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
      });
      if (m.history().undoCount() == had) return void(std::printf("(no device was put)\n"));
      if (after) after();
      timed(vp, again, undo);
      if (after) after();
    }
    w.activateTool(MainWindow::ToolId::Select);
    vp.unlockView();
    vp.setStandardView(Viewport::StandardView::Iso);
    vp.fitAll();
  };
  if (wanted("put a device")) devices("put a device", "put a device: undo", {});
  if (wanted("permit: put a device")) {
    w.showPermitWorkflow();
    PermitWorkflowPanel* permit = nullptr;  // (no Q_OBJECT: found by its type here)
    for (QWidget* child : w.findChildren<QWidget*>())
      if (auto* panel = dynamic_cast<PermitWorkflowPanel*>(child)) permit = panel;
    auto* stages = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    const auto read = [&] {
      while (permit && permit->reading()) rest(5);
    };
    if (permit && stages)
      for (const auto& [stage, name] : {std::pair<int, const char*>{8, "permit: stage 9 read again after a device"}, {2, "permit: stage 3 read again after a device"}}) {
        stages->setCurrentRow(stage);
        read(), settle(), read();
        devices("permit: put a device", "permit: put a device: undo", [&, name = name] {
          QElapsedTimer t;
          t.start();
          read();
          Took took;
          took.back = took.done = since(t);
          keep(name, 1e9, took);
          settle();
        });
      }
    if (auto* dock = w.findChild<QWidget*>(QStringLiteral("permitWorkflowDock"))) dock->hide();
  }

  // The checks beside the view.
  if (wanted("diagnostics"))
    for (int k = 0; k < rounds; ++k) {
      touch();
      auto* a = byText(QStringLiteral("構造の診断"));
      timed(vp, "diagnostics: open after an edit", [&] { a->trigger(); });
      timed(vp, "diagnostics: again", [&] { a->trigger(); });
      auto* marks = w.findChild<QTableWidget*>(QStringLiteral("structureMarkers"));
      if (marks && marks->rowCount() > 0) timed(vp, "diagnostics: a row to its thing", [&] { emit marks->cellDoubleClicked(marks->rowCount() / 2, 0); });
    }
  if (wanted("permit")) {
    w.showPermitWorkflow();
    PermitWorkflowPanel* permit = nullptr;  // (no Q_OBJECT: found by its type here)
    for (QWidget* child : w.findChildren<QWidget*>())
      if (auto* panel = dynamic_cast<PermitWorkflowPanel*>(child)) permit = panel;
    auto* stages = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    const auto read = [&] {
      // The stage shown; the others are counted behind it for minutes, on another thread: not waited for.
      QElapsedTimer t;
      t.start();
      while (permit && permit->reading() && t.elapsed() < 15000) rest(20);
      rest(200);
    };
    if (permit && stages) {
      read();
      for (int k = 0; k < rounds; ++k)
        for (const auto& [stage, name] : {std::pair<int, const char*>{4, "permit: stage 5"}, {7, "permit: stage 8"}, {11, "permit: stage 12"}}) {
          stages->setCurrentRow(0);
          rest(200);
          timed(vp, name, [&, row = stage] { stages->setCurrentRow(row); });
        }
      auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
      if (checks) {
        // An edit with the stages and the diagnostics open beside the view.
        for (int k = 0; k < rounds; ++k) lengthen("permit: a wall's length with it open", "permit: undo with it open", nullptr);
        read();
      }
      if (auto* dock = w.findChild<QWidget*>(QStringLiteral("permitWorkflowDock"))) dock->hide();
    }
  }

  // The autosave: what the window feels of the one behind, and the whole of it.
  if (wanted("autosave"))
    for (int k = 0; k < rounds; ++k) {
      touch();
      timed(vp, "autosave", [&] { w.autosaveInBackground(); });
      while (w.autosaving()) rest(5);
      rest(100);
    }

  nlohmann::json out = {{"file", file.toStdString()}, {"things", m.document().objects().size()}, {"rows", nlohmann::json::array()}};
  std::printf("%-42s %9s %9s %9s %9s %9s %5s  (ms, the middle of n)\n", "", "back", "stuck", "own", "worst own", "done", "draws");
  for (const Row& r : rows) {
    const double own = middle(r.own);
    std::printf("%-42s %9.1f %9.1f %9.1f %9.1f %9.1f %5.0f  n=%zu%s\n", r.name.c_str(), middle(r.back), middle(r.stuck), own, longest(r.own), middle(r.done),
                middle(r.draws), r.own.size(), own > r.limit ? "  OVER" : "");
    out["rows"].push_back({{"name", r.name}, {"back", middle(r.back)}, {"stuck", middle(r.stuck)}, {"own", own}, {"worst", longest(r.own)}, {"done", middle(r.done)}, {"draws", middle(r.draws)}, {"n", r.own.size()}, {"limit", r.limit}});
  }
  std::printf("in all %.1f s\n", since(whole) / 1e3);
  if (!json.isEmpty()) {
    QFile f(json);
    if (f.open(QIODevice::WriteOnly)) f.write(QByteArray::fromStdString(out.dump(1)));
  }
  std::fflush(stdout);
  std::_Exit(0);  // (what is still read on other threads is not waited for)
}
