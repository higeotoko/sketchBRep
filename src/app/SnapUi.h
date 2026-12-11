// Lane snaps (docs/lanes/snaps.md, owner 2026-12-11): which kinds of inference the drawing tools snap to, turned on
// and off like AutoCAD's object snaps, without taking room on the screen: one small スナップ button in the status
// bar (pressed: all of it on / off; its ▾: a checklist of the kinds, with 全部入れる / 全部外す). Kept as an app
// setting (QSettings), read and changed by the AI (snap_settings / set_snap_settings) the same way.
#pragma once

#include <functional>
#include <vector>

#include <QString>
#include <nlohmann/json.hpp>

#include "sbr/snap/Inference.h"

class QToolButton;
class QWidget;

namespace sbr::app {

// The screen's name of a kind (端点, 中点, 中心 …).
QString snapToggleLabel(snap::SnapToggle toggle);

// The switches as the AI reads them: {enabled, kinds: {id: on}, labels: {id: name}}.
nlohmann::json snapSettingsJson(const snap::SnapFilter& filter);
// set_snap_settings: 'all' (every kind first), 'kinds' {id: on}, 'enabled'. Throws std::runtime_error for an
// unknown id or a value that is not true / false (the filter given back unchanged is the caller's to keep).
snap::SnapFilter snapSettingsApplied(snap::SnapFilter filter, const nlohmann::json& args);

// The switches of this app: loaded from the app settings, saved there on every change, and told to listeners
// (the view, the button).
class SnapSwitches {
 public:
  SnapSwitches();
  const snap::SnapFilter& filter() const { return filter_; }
  void setFilter(const snap::SnapFilter& filter);
  void onChange(std::function<void(const snap::SnapFilter&)> listener) { listeners_.push_back(std::move(listener)); }
  // The status bar's button (objectName snapButton; its menu snapMenu, items snapAllOn / snapAllOff /
  // snapToggle_<id>). `status` gets a short message after a change made on it.
  QToolButton* makeButton(QWidget* parent, std::function<void(const QString&)> status);

  static snap::SnapFilter load();
  static void save(const snap::SnapFilter& filter);

 private:
  snap::SnapFilter filter_;
  std::vector<std::function<void(const snap::SnapFilter&)>> listeners_;
};

}  // namespace sbr::app
