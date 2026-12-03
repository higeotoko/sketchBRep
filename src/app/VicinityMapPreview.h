#pragma once

// A6-4 (docs/lanes/intake.md): the vicinity map's dialog shows the map (国土地理院's tiles, from the cache or fetched
// when the person asks) with the site's boundary (or ring) on it; dragging the site moves it onto the right place.
// The move (east / north, metres) goes into the dialog's boxes and, on OK, into the position (doc::vicinityMoved).

#include <optional>
#include <utility>
#include <vector>

#include <QImage>
#include <QPoint>
#include <QWidget>

#include "sbr/doc/VicinityMap.h"

namespace sbr::app {

class VicinityMapPreview : public QWidget {
  Q_OBJECT
 public:
  explicit VicinityMapPreview(QWidget* parent = nullptr);
  // The picture made for `map` (nullopt: none yet) and the site's outline (east, north mm from its centre).
  void setPicture(const std::optional<doc::VicinityPicture>& picture, std::vector<std::pair<double, double>> outline);
  // The move shown (metres east / north of the position given).
  void setMove(double eastM, double northM);
  double eastM() const { return east_; }
  double northM() const { return north_; }
  bool hasPicture() const { return !image_.isNull(); }
  QSize sizeHint() const override { return {420, 420}; }

 signals:
  void moved(double eastM, double northM);

 protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void mouseReleaseEvent(QMouseEvent* event) override;

 private:
  QRectF imageRect() const;
  QPointF sitePoint() const;  // the site's centre in widget pixels

  QImage image_;
  double siteX_ = 0, siteY_ = 0, metresPerPixel_ = 0;
  std::vector<std::pair<double, double>> outline_;
  double east_ = 0, north_ = 0;
  std::optional<QPointF> dragFrom_;
  double dragEast_ = 0, dragNorth_ = 0;
};

}  // namespace sbr::app
