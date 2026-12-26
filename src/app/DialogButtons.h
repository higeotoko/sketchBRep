#pragma once
// Lane uilayout1 (docs/lanes/uilayout1.md, 案 5): the buttons at the foot of every window in one order, on every system: at
// the right the thing the window does, by its name, then キャンセル / 閉じる; at the left the other things (既定に戻す,
// 登録を解除, 表の保存...). The boxes' roles and names stay (Qt's own order differs by system).
class QAbstractButton;

namespace sbr::app {

// Once for the application: each button box is laid out when its window opens.
void installDialogButtons();
// A button of a box without an accepting one that belongs at the right (the first is taken when none is marked), and one
// that belongs at the left whatever comes.
void markMain(QAbstractButton* button);
void markOther(QAbstractButton* button);

}  // namespace sbr::app
