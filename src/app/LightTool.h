#pragma once
// Lane light1 (docs/lanes/light1.md §2): the 照明・電気 tool: the lights, switches, outlets and air conditioners put with a
// click (each goes to the wall face or the ceiling that suits it, shown before the click), several in a row with a drag,
// a number typed right after (the height; after a row: how many); or, with no kind chosen, a room clicked for the usual
// devices of it, which the panel (LightPanel.cpp) shows to accept, change or leave.
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Tools.h"
#include "sbr/doc/Lighting.h"

namespace sbr::app {

class LightTool : public Tool {
 public:
  using Tool::Tool;
  // The kind to put; empty: a room is clicked for a proposal.
  void setKind(const std::string& kind) { kind_ = kind; }
  const std::string& kind() const { return kind_; }
  void setOnProposal(std::function<void(const doc::RoomDeviceProposal&)> f) { onProposal_ = std::move(f); }
  void setOnLeft(std::function<void()> f) { onLeft_ = std::move(f); }

  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void deactivate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void mouseRelease(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;

  // The devices of a proposal as outlines on the view (the ones ticked).
  static TopoDS_Shape outlineOf(const std::vector<doc::RoomDeviceRow>& rows);

 private:
  const doc::LightModel& model();  // made again when the model changed
  std::optional<gp_Pnt> floorPoint(const ToolEvent& e);
  void show(const std::vector<doc::LightFit>& fits);
  // Puts them: one undo step; `again`: instead of the ones put last.
  void place(const std::vector<doc::LightFit>& fits, bool own, bool again);
  int rowCount(const gp_Pnt& to) const;

  std::string kind_;
  std::function<void(const doc::RoomDeviceProposal&)> onProposal_;
  std::function<void()> onLeft_;
  std::optional<doc::LightModel> model_;
  long long revision_ = -1;
  std::optional<gp_Pnt> pressed_;
  QPoint pressedAt_;
  std::optional<gp_Pnt> lastFrom_, lastTo_;  // what was put last (lastTo_: a row)
};

}  // namespace sbr::app
