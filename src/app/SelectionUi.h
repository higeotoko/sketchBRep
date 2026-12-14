#pragma once
// Lane smalltools (docs/lanes/smalltools.md): the selection helpers on the screen (Edit menu and right-click): similar
// objects (kind / type / material / tag), the selection inverted (Ctrl+I), selections kept under a name; the
// interference check's window (InterferenceDialog.h) opened from the Solid menu and the right-click.
#include <functional>
#include <map>
#include <string>

class QMenu;

namespace sbr::app {
class MainWindow;

// The Edit menu's items (after すべて選択).
void addSelectionMenu(MainWindow* window, QMenu* edit);
// The Solid menu's 干渉検査 (the Tools menu keeps its 10 groups, test_gui toolsMenuIsGroupedAndProposalBarIsReadable).
void addInterferenceMenu(MainWindow* window, QMenu* menu);
// The right-click menu's items that are not there yet. `hasSelection`: objects are selected.
void addSelectionContextActions(MainWindow* window, QMenu* menu, bool hasSelection);
// The app's MCP commands select_similar, invert_selection, select_saved.
void addSelectionCommands(MainWindow* window, std::map<std::string, std::function<std::string(const std::string&)>>& handlers);
// Opens (or raises) the interference check's window, checking the selection (none: the whole model).
void showInterferenceCheck(MainWindow* window);

}  // namespace sbr::app
