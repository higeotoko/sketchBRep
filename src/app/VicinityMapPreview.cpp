#include "VicinityMapPreview.h"

#include <algorithm>
#include <cmath>

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

namespace sbr::app {

VicinityMapPreview::VicinityMapPreview(QWidget* parent) : QWidget(parent) {
  setObjectName(QStringLiteral("vicinityMapPreview"));
  setMinimumSize(300, 300);
  setCursor(Qt::OpenHandCursor);
  setToolTip(tr("敷地（赤）をつかんで、地図の上の正しい場所へ動かします"));
}

void VicinityMapPreview::setPicture(const std::optional<doc::VicinityPicture>& picture,
                                    std::vector<std::pair<double, double>> outline) {
  outline_ = std::move(outline);
  image_ = QImage();
  if (picture && picture->rgba && picture->width > 0 && picture->height > 0) {
    image_ = QImage(picture->rgba->data(), picture->width, picture->height, picture->width * 4, QImage::Format_RGBA8888).copy();
    siteX_ = picture->siteX;
    siteY_ = picture->siteY;
    metresPerPixel_ = picture->metresPerPixel;
  }
  update();
}

void VicinityMapPreview::setMove(double eastM, double northM) {
  east_ = eastM;
  north_ = northM;
  update();
}

QRectF VicinityMapPreview::imageRect() const {
  if (image_.isNull()) return {};
  const double k = std::min(width() / double(image_.width()), height() / double(image_.height()));
  const double w = image_.width() * k, h = image_.height() * k;
  return {(width() - w) / 2, (height() - h) / 2, w, h};
}

QPointF VicinityMapPreview::sitePoint() const {
  const QRectF r = imageRect();
  const double k = r.width() / image_.width();
  return {r.left() + (siteX_ + east_ / metresPerPixel_) * k, r.top() + (siteY_ - north_ / metresPerPixel_) * k};
}

void VicinityMapPreview::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.fillRect(rect(), palette().window());
  if (image_.isNull() || metresPerPixel_ <= 0) {
    p.drawText(rect().adjusted(12, 12, -12, -12), Qt::AlignCenter | Qt::TextWordWrap,
               tr("「地図を見る」を押すと、国土地理院の地図タイル（この PC に取ってあれば、それ）を出します。"
                  "敷地をつかんで、地図の上の正しい場所へ動かせます"));
    return;
  }
  p.setRenderHint(QPainter::Antialiasing);
  const QRectF r = imageRect();
  p.drawImage(r, image_);
  const double k = r.width() / image_.width();  // widget px per map px
  const QPointF c = sitePoint();
  QPen pen(QColor(220, 0, 0), 2);
  p.setPen(pen);
  if (outline_.size() >= 3) {
    QPolygonF shape;
    for (const auto& [e, n] : outline_)
      shape << QPointF(c.x() + e / 1000.0 / metresPerPixel_ * k, c.y() - n / 1000.0 / metresPerPixel_ * k);
    p.setBrush(QColor(220, 0, 0, 50));
    p.drawPolygon(shape);
  }
  p.setBrush(Qt::NoBrush);
  p.drawEllipse(c, 6, 6);
  p.drawLine(c - QPointF(9, 0), c + QPointF(9, 0));
  p.drawLine(c - QPointF(0, 9), c + QPointF(0, 9));
  p.setPen(Qt::black);
  p.drawText(QRectF(r.left() + 4, r.top() + 2, r.width() - 8, 20), Qt::AlignLeft,
             tr("敷地をつかんで動かす：東へ %1 m・北へ %2 m").arg(east_, 0, 'f', 1).arg(north_, 0, 'f', 1));
}

void VicinityMapPreview::mousePressEvent(QMouseEvent* event) {
  if (image_.isNull() || event->button() != Qt::LeftButton) return;
  dragFrom_ = event->position();
  dragEast_ = east_;
  dragNorth_ = north_;
  setCursor(Qt::ClosedHandCursor);
}

void VicinityMapPreview::mouseMoveEvent(QMouseEvent* event) {
  if (!dragFrom_ || image_.isNull()) return;
  const double k = imageRect().width() / image_.width();
  const QPointF d = event->position() - *dragFrom_;
  east_ = std::round((dragEast_ + d.x() / k * metresPerPixel_) * 10.0) / 10.0;
  north_ = std::round((dragNorth_ - d.y() / k * metresPerPixel_) * 10.0) / 10.0;
  update();
  emit moved(east_, north_);
}

void VicinityMapPreview::mouseReleaseEvent(QMouseEvent*) {
  dragFrom_.reset();
  setCursor(Qt::OpenHandCursor);
}

}  // namespace sbr::app
