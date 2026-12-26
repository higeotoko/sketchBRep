#pragma once
// Lane persona1b (docs/lanes/persona1b.md, the persona check U-01・U-02): at 175 % the main window opened larger than the
// screen (right 462 px, bottom 226 px off it, the status bar out of sight), and each review panel opened (申請図の工程,
// 延焼ライン・防火設備) grew it further down and was stacked under the properties, which shrank to one or two rows.

class QDockWidget;
class QMainWindow;
class QWidget;

namespace sbr::app {

// The window inside the screen's work area (the screen it is on, else the primary): no larger than it, moved back in.
void fitWindowToScreen(QWidget* window);

// A panel of tables to read (申請図の工程, 延焼ライン・防火設備, 防火区画): its content scrolls inside it (the window does not
// grow for it); it opens as a column of its own beside the properties (the properties keep their height), tabbed with
// another such panel already open; then the window is kept on the screen. `properties`: the properties dock.
void placeReviewDock(QMainWindow* window, QDockWidget* dock, QDockWidget* properties, int width = 520);

// Lane uxreview2: every dialog of the application kept on the screen when it opens (its buttons were under the edge of a
// 1280 x 720 screen). Called once; again does nothing.
void keepDialogsOnScreen();

}  // namespace sbr::app
