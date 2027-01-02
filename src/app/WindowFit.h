#pragma once
// Lane persona1b (docs/lanes/persona1b.md, the persona check U-01・U-02): at 175 % the main window opened larger than the
// screen (right 462 px, bottom 226 px off it, the status bar out of sight), and each review panel opened (申請図の工程,
// 延焼ライン・防火設備) grew it further down and was stacked under the properties, which shrank to one or two rows. (The
// panels: RightColumn.h, lane uilayout1.)

class QWidget;

namespace sbr::app {

// The window inside the screen's work area (the screen it is on, else the primary): no larger than it, moved back in.
void fitWindowToScreen(QWidget* window);

// Lane uxreview2: every dialog of the application kept on the screen when it opens (its buttons were under the edge of a
// 1280 x 720 screen). Called once; again does nothing.
void keepDialogsOnScreen();

}  // namespace sbr::app
