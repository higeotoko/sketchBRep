#pragma once
// Lane furniture1 (docs/lanes/furniture1.md, docs/90 B-01・B-05・B-07): the 造作 on the screen. The tool: one click by a wall
// puts one with its back to it, at its usual size; a width typed right after changes it. The select tool then takes it
// itself: dragged, it goes along the walls of its room (and to another room's); its grips are its two ends (the width,
// the other end kept), its front (the depth) and its heights. Each drag is one undo step and calls what the AI calls
// (place_furnishing = doc::placeFurnishing, change_furnishing = doc::changeFurnishing).
#include <optional>
#include <string>
#include <vector>

#include <QCursor>
#include <QPoint>
#include <QString>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "Tools.h"
#include "sbr/doc/Furnishing.h"

namespace sbr::app {

class FurnishingTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  void setKind(const std::string& kind);
  const std::string& kind() const { return kind_; }
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  // The width: of the one just placed (the same undo step), else of the next one.
  void applyMeasurement(const QString& text) override;

 private:
  std::optional<doc::FurnishingFit> fitAt(const ToolEvent& e, gp_Pnt* pick = nullptr);
  std::string kind_ = "counter";
  std::optional<double> width_;
  doc::ObjectId placed_;
};

// The furnishing the selection is (one object alone).
std::optional<doc::FurnishingInfo> selectedFurnishingOf(ToolHost& host);

class FurnishingGrips {
 public:
  FurnishingGrips(ToolHost& host, RecentEdit& recent) : host_(host), recent_(recent) {}
  void refresh(const std::optional<QPoint>& cursor = std::nullopt);
  void clear();
  // Lane codereview2: its grips are up though the selection is another now (the view has one set of grips for doors and furnishings).
  bool stale() const;
  bool pressGrip(const ToolEvent& e);
  // A press on this one (selected by the caller): a drag from here moves it.
  void armMove(const ToolEvent& e, const doc::ObjectId& id);
  bool mouseMove(const ToolEvent& e);
  bool mouseRelease(const ToolEvent& e);
  void cancel();
  // Typed right after a drag: the size, or the distance moved along the wall.
  bool applyMeasurement(const QString& text);
  // The grips shown now (tests).
  const std::vector<gp_Pnt>& points() const { return points_; }

 private:
  enum class What { Move, Left, Right, Depth, UpperDepth, Height, Mount, Middle };
  struct Grip {
    What what = What::Move;
    gp_Pnt at;
    gp_Dir axis;  // the way it grows
    double value = 0;
  };
  struct Grab {
    Grip grip;
    doc::FurnishingInfo from;
    gp_Pnt held;  // the point pressed on
    double s0 = 0;
    QPoint pressed;
    bool dragging = false;
    double value = 0;          // a grip: the size now
    doc::FurnishingSpec spec;  // as it would be
    gp_Trsf place;
    QString said, why;  // why it cannot be
    std::vector<double> stops;  // widths that meet the wall's ends or another furnishing
  };
  static std::vector<Grip> gripsOf(const doc::FurnishingInfo& f);
  static QString wordOf(What what);
  std::optional<double> alongAt(const Grip& grip, const QPoint& pos) const;
  std::optional<gp_Pnt> levelAt(double z, const QPoint& pos) const;
  doc::FurnishingInput inputOf(const Grab& g) const;
  void follow(Grab& g, const ToolEvent& e);
  void preview(const Grab& g);
  void show(const doc::FurnishingInfo& f);

  ToolHost& host_;
  RecentEdit& recent_;
  std::optional<Grab> grab_, last_;
  std::optional<std::pair<doc::ObjectId, long long>> shownFor_;
  bool shownCut_ = false;
  gp_Dir shownWay_;  // the way it was looked at when its grips were chosen
  gp_Pnt shownAt_;
  gp_Dir lookAt(const gp_Pnt& at) const;
  std::vector<Grip> grips_;
  std::vector<gp_Pnt> points_;
  int hot_ = -1;
  bool cursorSet_ = false;
};

}  // namespace sbr::app
