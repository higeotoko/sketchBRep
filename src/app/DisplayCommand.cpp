// Lane mcpgap1 (docs/lanes/mcpgap1.md): set_display, all of the 表示 menu's switches and the storey shown alone.
#include "MainWindow.h"
#include "OverlayPanel.h"
#include "Viewport.h"

#include "sbr/doc/Modeler.h"
#include "sbr/doc/Overlays.h"

#include <nlohmann/json.hpp>

#include <QAction>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace sbr::app {
using json = nlohmann::json;

std::vector<MainWindow::Storey> MainWindow::storeysToShow() const {
  std::vector<doc::FloorLevel> sorted = modeler_.levels();
  std::stable_sort(sorted.begin(), sorted.end(), [](const doc::FloorLevel& a, const doc::FloorLevel& b) { return a.elevation < b.elevation; });
  std::vector<Storey> storeys;
  for (const auto& level : sorted) {
    // Levels at one height (GL and 1FL) are one storey.
    if (!storeys.empty() && std::abs(level.elevation - storeys.back().floor) < 1e-6) {
      storeys.back().names.push_back(level.name);
      storeys.back().ids.push_back(level.id);
      continue;
    }
    if (!storeys.empty()) storeys.back().ceiling = level.elevation;
    storeys.push_back({{level.name}, {level.id}, level.elevation, std::nullopt});
  }
  return storeys;
}

void MainWindow::showStoreyAlone(const Storey* storey) {
  if (storey) {
    viewport_->unlockView();
    viewport_->showStorey(Viewport::StoreyShown{storey->floor, storey->ceiling});
    setStatus(tr("3D で %1 だけを見せています（ほかの階は隠しています。モデルは変わりません）。全部に戻すのは同じメニューから").arg(QString::fromStdString(storey->names.front())));
  } else {
    viewport_->showStorey(std::nullopt);
    setStatus(tr("全部の階を見せています"));
  }
}

std::string MainWindow::setDisplay(const std::string& args) {
  const json a = args.empty() ? json::object() : json::parse(args);
  // Through the menu items, so their check marks follow.
  const std::pair<const char*, const char*> items[] = {
      {"realistic", "realisticAction"}, {"edges", "realisticEdgesAction"}, {"shadows_on_ground", "groundShadowsAction"},
      {"shaded", "shadedAction"},       {"xray", "xrayAction"},            {"wall_colors", "wallColorsAction"},
      {"all_plan_labels", "allPlanLabelsAction"}};
  // All of it is looked at first: refused, nothing on the screen changed.
  for (const auto& [key, action] : items) {
    if (!findChild<QAction*>(QString::fromLatin1(action))) throw std::runtime_error(std::string("no menu item for ") + key);
    if (a.contains(key) && !a.at(key).is_boolean()) throw std::runtime_error(std::string("'") + key + "' は true か false です");
  }
  if (a.contains("hide_storeys_below") && !a.at("hide_storeys_below").is_boolean()) throw std::runtime_error("'hide_storeys_below' は true か false です");
  const std::vector<Storey> storeys = storeysToShow();
  const Storey* storey = nullptr;
  if (a.contains("storey") && !a.at("storey").is_null()) {
    const std::string wanted = a.at("storey").is_string() ? a.at("storey").get<std::string>() : std::string();
    std::string names;
    for (const Storey& s : storeys)
      for (std::size_t i = 0; i < s.names.size(); ++i) {
        names += (names.empty() ? "" : "・") + s.names[i];
        if (s.names[i] == wanted || s.ids[i] == wanted) storey = &s;
      }
    if (!storey)
      throw std::runtime_error("'storey' に当たる階がありません：" + (wanted.empty() ? a.at("storey").dump() : wanted) + "。" +
                               (names.empty() ? std::string("階の高さがまだありません（set_levels で作ります）") : "ある階：" + names + "。全部の階を見せるのは null です"));
  }
  std::string overlay;
  if (a.contains("overlay") && !a.at("overlay").is_null()) {
    std::string kinds;
    for (const auto& [key, name] : doc::overlayKinds()) {
      kinds += (kinds.empty() ? "" : "・") + key + "（" + name + "）";
      if (a.at("overlay") == key) overlay = key;
    }
    if (overlay.empty()) throw std::runtime_error("'overlay' は " + kinds + " のどれか、消す時は null です");
  }

  json out = json::object();
  for (const auto& [key, action] : items) {
    QAction* item = findChild<QAction*>(QString::fromLatin1(action));
    if (a.contains(key)) item->setChecked(a.at(key).get<bool>());
    out[key] = item->isChecked();
  }
  if (a.contains("hide_storeys_below")) setHideBelowPlan(a.at("hide_storeys_below").get<bool>());
  out["hide_storeys_below"] = hideBelowPlan_;
  if (a.contains("storey")) showStoreyAlone(storey);
  out["storey"] = nullptr;
  if (const auto shown = viewport_->shownStorey())
    for (const Storey& s : storeys)
      if (std::abs(s.floor - shown->floor) < 1e-6) out["storey"] = s.names.front();
  if (a.value("clear_height_study", false)) viewport_->setRoadHeightPlane({});
  if (!overlay.empty()) {
    if (!overlayPanel_) overlayPanel_ = new OverlayPanel(this);
    overlayPanel_->setKind(overlay);
    showOverlayPanel();
  } else if (a.contains("overlay") && overlayPanel_) {
    overlayPanel_->close();
  }
  out["overlay"] = overlayPanel_ && overlayPanel_->isVisible() ? json(overlayPanel_->overlay().kind) : json(nullptr);
  viewport_->syncNow();
  return out.dump();
}

}  // namespace sbr::app
