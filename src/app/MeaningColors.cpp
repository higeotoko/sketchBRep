// Lane uifix3 (docs/lanes/uifix3.md): what a colour means, the same on every window.
#include "MeaningColors.h"

#include <QApplication>
#include <QEvent>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QTableWidget>
#include <QTreeWidget>

#include "StatusBarStyle.h"
#include "sbr/doc/MeaningRgb.h"

namespace sbr::app {
namespace {
const doc::MeaningRgb& rgbOf(Meaning meaning) {
  switch (meaning) {
    case Meaning::Bad: return doc::kMeaningBad;
    case Meaning::Attention: return doc::kMeaningAttention;
    case Meaning::Good: return doc::kMeaningGood;
    case Meaning::Guide: return doc::kMeaningGuide;
    case Meaning::Unrated:
    case Meaning::Aside: break;
  }
  return doc::kMeaningUnrated;
}
QColor color(const doc::Rgb& c) { return QColor(c[0], c[1], c[2]); }

constexpr const char* kMeaningProperty = "sbrMeaning";
constexpr const char* kExtraProperty = "sbrMeaningExtra";

QString styleOf(const QLabel* label) {
  const auto meaning = static_cast<Meaning>(label->property(kMeaningProperty).toInt());
  return QStringLiteral("QLabel { color: %1; %2 }").arg(meaningText(meaning).name(), label->property(kExtraProperty).toString());
}

// The colour follows the theme (Windows' light and dark can change while a window is open).
class ThemeFollower : public QObject {
 public:
  using QObject::QObject;

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override {
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange)
      if (auto* label = qobject_cast<QLabel*>(watched); label && label->property(kMeaningProperty).isValid())
        if (const QString style = styleOf(label); label->styleSheet() != style) label->setStyleSheet(style);
    return QObject::eventFilter(watched, event);
  }
};
ThemeFollower* follower() {
  static ThemeFollower* one = new ThemeFollower(qApp);
  return one;
}
}  // namespace

bool darkTheme() { return QApplication::palette().color(QPalette::Window).lightness() < 128; }

QColor meaningText(Meaning meaning, bool dark) { return color(dark ? rgbOf(meaning).textOnDark : rgbOf(meaning).text); }
QColor meaningText(Meaning meaning) { return meaningText(meaning, darkTheme()); }
QColor meaningFill(Meaning meaning) { return color(rgbOf(meaning).fill); }
QColor meaningSolid(Meaning meaning) { return color(rgbOf(meaning).text); }

QColor inkOn(const QColor& ground) {
  const QColor dark(20, 20, 20), light(255, 255, 255);
  return contrastRatio(ground, dark) >= contrastRatio(ground, light) ? dark : light;
}

Quantity_Color meaningShape(Meaning meaning) {
  const QColor c = meaningFill(meaning);
  return Quantity_Color(c.redF(), c.greenF(), c.blueF(), Quantity_TOC_sRGB);
}

QColor meaningGround(Meaning meaning) {
  const QColor base = QApplication::palette().color(QPalette::Base), fill = meaningFill(meaning);
  const double by = 0.25;
  return QColor::fromRgbF(static_cast<float>(base.redF() * (1 - by) + fill.redF() * by), static_cast<float>(base.greenF() * (1 - by) + fill.greenF() * by),
                          static_cast<float>(base.blueF() * (1 - by) + fill.blueF() * by));
}

QString meaningMark(Meaning meaning) {
  switch (meaning) {
    case Meaning::Bad: return QStringLiteral("✕");
    case Meaning::Attention: return QStringLiteral("!");
    case Meaning::Unrated: return QStringLiteral("?");
    case Meaning::Good: return QStringLiteral("✓");
    case Meaning::Aside: return QStringLiteral("–");
    case Meaning::Guide: break;
  }
  return {};
}

QString marked(Meaning meaning, const QString& words) {
  const QString mark = meaningMark(meaning);
  return mark.isEmpty() ? words : mark + QLatin1Char(' ') + words;
}

QString meaningSpan(Meaning meaning, const QString& words, bool bold) {
  return QStringLiteral("<span style='color:%1%2'>%3</span>")
      .arg(meaningText(meaning).name(), bold ? QStringLiteral("; font-weight:bold") : QString(), words.toHtmlEscaped());
}

// Drawn, not written: the marks look the same whatever fonts the computer has.
QIcon meaningIcon(Meaning meaning) {
  constexpr int kSide = 48;  // drawn large: sharp at 175 % too
  QPixmap pixmap(kSide, kSide);
  pixmap.fill(Qt::transparent);
  QPainter p(&pixmap);
  p.setRenderHint(QPainter::Antialiasing);
  const QColor c = meaningText(meaning);
  p.setPen(QPen(c, 7.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  const auto dot = [&](double x, double y, double r) {
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawEllipse(QPointF(x, y), r, r);
  };
  switch (meaning) {
    case Meaning::Bad:
      p.drawLine(QPointF(12, 12), QPointF(36, 36));
      p.drawLine(QPointF(36, 12), QPointF(12, 36));
      break;
    case Meaning::Attention:
      p.drawLine(QPointF(24, 9), QPointF(24, 28));
      dot(24, 39, 4.6);
      break;
    case Meaning::Unrated: {
      QPainterPath path(QPointF(15, 17));
      path.cubicTo(QPointF(15, 4), QPointF(34, 4), QPointF(34, 16));
      path.cubicTo(QPointF(34, 23), QPointF(24, 22), QPointF(24, 30));
      p.setPen(QPen(c, 6.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.drawPath(path);
      dot(24, 40, 4.0);
      break;
    }
    case Meaning::Good: p.drawPolyline(QPolygonF({QPointF(10, 26), QPointF(20, 36), QPointF(38, 12)})); break;
    case Meaning::Aside: p.drawLine(QPointF(14, 24), QPointF(34, 24)); break;
    case Meaning::Guide: dot(24, 24, 9); break;
  }
  p.end();
  QIcon icon(pixmap);
  icon.addPixmap(pixmap, QIcon::Selected);  // a chosen row keeps the mark's colour, not a tint of it
  return icon;
}

std::optional<Meaning> meaningOfState(const QString& state) {
  const auto is = [&](std::initializer_list<const char*> words) {
    for (const char* w : words)
      if (state == QString::fromUtf8(w)) return true;
    return false;
  };
  const auto has = [&](std::initializer_list<const char*> words) {
    for (const char* w : words)
      if (state.contains(QString::fromUtf8(w))) return true;
    return false;
  };
  if (state.isEmpty()) return std::nullopt;
  // What is still open first: 「地域データ無し（未確認）」, 「不足（要確認）」 are the person's to look at, never passed over as done.
  if (is({"不足", "規定外", "食い違い", "超過", "足りない", "不適合", "支えなし", "食い込み"}) || has({"参考値を外れる", "参考値を超える", "満たさない"}))
    return Meaning::Bad;
  if (has({"要確認", "未入力", "未記入", "入力不足", "未確認", "要再確認", "未回答", "未選択", "判定の範囲外", "を確認", "が必要", "入力が要る"}) || is({"抜け"}))
    return Meaning::Attention;
  if (has({"未評価", "未判定", "データ無し"})) return Meaning::Unrated;
  if (is({"入力済み", "確認済み", "一致", "参考値内", "令の値内", "足りる", "足りている", "範囲内", "図面あり", "明示あり", "満たす", "余裕"})) return Meaning::Good;
  if (has({"対象外", "該当しない", "適用しない", "添付不要"}) || is({"参考"})) return Meaning::Aside;
  return std::nullopt;
}

void showMeaning(QLabel* label, Meaning meaning, const QString& extra) {
  label->setProperty(kMeaningProperty, static_cast<int>(meaning));
  label->setProperty(kExtraProperty, extra);
  label->removeEventFilter(follower());
  label->installEventFilter(follower());
  label->setStyleSheet(styleOf(label));
}

void showNoMeaning(QLabel* label) {
  label->setProperty(kMeaningProperty, QVariant());
  label->setStyleSheet(QString());
}

void showMeaning(QTableWidgetItem* item, Meaning meaning) {
  item->setForeground(meaningText(meaning));
  item->setIcon(meaningIcon(meaning));
}
void showMeaning(QListWidgetItem* item, Meaning meaning) {
  item->setForeground(meaningText(meaning));
  item->setIcon(meaningIcon(meaning));
}
void showMeaning(QTreeWidgetItem* item, int column, Meaning meaning) {
  item->setForeground(column, meaningText(meaning));
  item->setIcon(column, meaningIcon(meaning));
}

}  // namespace sbr::app
