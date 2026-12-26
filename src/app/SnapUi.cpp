// Lane snaps (docs/lanes/snaps.md): the status bar's スナップ button (SnapUi.h).
#include "SnapUi.h"

#include <stdexcept>

#include <QAction>
#include <QMenu>
#include <QObject>
#include <QPointer>
#include <QSettings>
#include <QSignalBlocker>
#include <QStringList>
#include <QToolButton>

namespace sbr::app {

using json = nlohmann::json;
using snap::SnapFilter;
using snap::SnapToggle;

namespace {
const char* kEnabledKey = "snap/enabled";
const char* kOffKey = "snap/off";  // the ids of the kinds turned off

SnapToggle toggleAt(int i) { return static_cast<SnapToggle>(i); }
}  // namespace

QString snapToggleLabel(SnapToggle t) {
  switch (t) {
    case SnapToggle::Endpoint: return QObject::tr("端点");
    case SnapToggle::Midpoint: return QObject::tr("中点");
    case SnapToggle::Center: return QObject::tr("中心（円・円弧）");
    case SnapToggle::Intersection: return QObject::tr("交点（見かけの交点も）");
    case SnapToggle::Extension: return QObject::tr("延長（辺の端の先）");
    case SnapToggle::PerpendicularFoot: return QObject::tr("垂線の足");
    case SnapToggle::Tangent: return QObject::tr("接点（円・円弧）");
    case SnapToggle::OnEdge: return QObject::tr("辺上");
    case SnapToggle::OnFace: return QObject::tr("面上");
    case SnapToggle::Axis: return QObject::tr("軸の方向（赤・緑・青、点から）");
    case SnapToggle::Parallel: return QObject::tr("辺に平行");
    case SnapToggle::Perpendicular: return QObject::tr("辺に直角");
    case SnapToggle::Guide: return QObject::tr("ガイド・通り芯");
    case SnapToggle::Grid: return QObject::tr("グリッド（平面）");
    case SnapToggle::Origin: return QObject::tr("原点");
    case SnapToggle::Count: break;
  }
  return {};
}

json snapSettingsJson(const SnapFilter& f) {
  json kinds = json::object(), labels = json::object();
  for (int i = 0; i < snap::kSnapToggleCount; ++i) {
    const SnapToggle t = toggleAt(i);
    kinds[snap::toggleId(t)] = !(f.off & (1u << i));
    labels[snap::toggleId(t)] = snapToggleLabel(t).toStdString();
  }
  return json{{"enabled", f.enabled}, {"kinds", kinds}, {"labels", labels}};
}

SnapFilter snapSettingsApplied(SnapFilter f, const json& a) {
  if (!a.is_object()) throw std::runtime_error("the arguments must be an object");
  if (a.contains("all")) {
    if (!a["all"].is_boolean()) throw std::runtime_error("'all' must be true or false");
    f.off = a["all"].get<bool>() ? 0u : ((1u << snap::kSnapToggleCount) - 1u);
  }
  if (a.contains("kinds")) {
    if (!a["kinds"].is_object()) throw std::runtime_error("'kinds' must be {id: true / false}");
    for (const auto& [id, on] : a["kinds"].items()) {
      const auto t = snap::toggleFromId(id);
      if (!t) {
        std::string ids;
        for (int i = 0; i < snap::kSnapToggleCount; ++i) ids += (i ? ", " : "") + std::string(snap::toggleId(toggleAt(i)));
        throw std::runtime_error("no snap kind '" + id + "' (kinds: " + ids + ")");
      }
      if (!on.is_boolean()) throw std::runtime_error("'kinds." + id + "' must be true or false");
      f.set(*t, on.get<bool>());
    }
  }
  if (a.contains("enabled")) {
    if (!a["enabled"].is_boolean()) throw std::runtime_error("'enabled' must be true or false");
    f.enabled = a["enabled"].get<bool>();
  }
  return f;
}

SnapFilter SnapSwitches::load() {
  const QSettings settings;
  SnapFilter f;
  f.enabled = settings.value(kEnabledKey, true).toBool();
  for (const QString& id : settings.value(kOffKey).toStringList())
    if (const auto t = snap::toggleFromId(id.toStdString())) f.set(*t, false);
  return f;
}

void SnapSwitches::save(const SnapFilter& f) {
  QSettings settings;
  settings.setValue(kEnabledKey, f.enabled);
  QStringList off;
  for (int i = 0; i < snap::kSnapToggleCount; ++i)
    if (f.off & (1u << i)) off << QString::fromLatin1(snap::toggleId(toggleAt(i)));
  settings.setValue(kOffKey, off);
}

SnapSwitches::SnapSwitches() : filter_(load()) {}

void SnapSwitches::setFilter(const SnapFilter& f) {
  if (f == filter_) return;
  filter_ = f;
  save(f);
  for (const auto& l : listeners_) l(filter_);
}

QToolButton* SnapSwitches::makeButton(QWidget* parent, std::function<void(const QString&)> status) {
  auto* button = new QToolButton(parent);
  button->setObjectName(QStringLiteral("snapButton"));
  button->setText(QObject::tr("スナップ"));
  button->setCheckable(true);
  button->setAutoRaise(true);
  button->setFocusPolicy(Qt::NoFocus);
  button->setPopupMode(QToolButton::MenuButtonPopup);
  auto* menu = new QMenu(button);
  menu->setObjectName(QStringLiteral("snapMenu"));
  button->setMenu(menu);
  QAction* allOn = menu->addAction(QObject::tr("全部入れる"));
  allOn->setObjectName(QStringLiteral("snapAllOn"));
  QAction* allOff = menu->addAction(QObject::tr("全部外す"));
  allOff->setObjectName(QStringLiteral("snapAllOff"));
  menu->addSeparator();
  std::vector<QAction*> items;
  for (int i = 0; i < snap::kSnapToggleCount; ++i) {
    QAction* a = menu->addAction(snapToggleLabel(toggleAt(i)));
    a->setObjectName(QStringLiteral("snapToggle_") + QString::fromLatin1(snap::toggleId(toggleAt(i))));
    a->setCheckable(true);
    items.push_back(a);
  }
  // The button and the checks follow the switches (changed here, by the AI or at start).
  const auto show = [b = QPointer<QToolButton>(button), items](const SnapFilter& f) {
    if (!b) return;
    const QSignalBlocker block(b);
    b->setChecked(f.enabled);
    QStringList off;
    for (int i = 0; i < snap::kSnapToggleCount; ++i) {
      const QSignalBlocker blockItem(items[static_cast<std::size_t>(i)]);
      const bool on = !(f.off & (1u << i));
      items[static_cast<std::size_t>(i)]->setChecked(on);
      if (!on) off << snapToggleLabel(toggleAt(i));
    }
    b->setToolTip(!f.enabled ? QObject::tr("スナップ 切（推論に吸い付きません）。押すと入、▾ で種類を選べます")
                  : off.isEmpty()
                      ? QObject::tr("スナップ 入（全部の種類）。押すと切、▾ で種類を選べます")
                      : QObject::tr("スナップ 入。外している種類: %1。▾ で選べます").arg(off.join(QStringLiteral("・"))));
  };
  show(filter_);
  onChange(show);
  QObject::connect(button, &QToolButton::toggled, button, [this, status](bool on) {
    SnapFilter f = filter_;
    f.enabled = on;
    setFilter(f);
    if (status) status(on ? QObject::tr("スナップを入れました（▾ で種類を選べます）") : QObject::tr("スナップを切りました。点は作業面の上に乗ります"));
  });
  QObject::connect(allOn, &QAction::triggered, button, [this, status] {
    setFilter(SnapFilter{});
    if (status) status(QObject::tr("スナップの種類を全部入れました"));
  });
  QObject::connect(allOff, &QAction::triggered, button, [this, status] {
    SnapFilter f = filter_;
    f.off = (1u << snap::kSnapToggleCount) - 1u;
    setFilter(f);
    if (status) status(QObject::tr("スナップの種類を全部外しました（▾ で入れたい物だけ選べます）"));
  });
  for (int i = 0; i < snap::kSnapToggleCount; ++i) {
    QObject::connect(items[static_cast<std::size_t>(i)], &QAction::toggled, button, [this, status, i](bool on) {
      SnapFilter f = filter_;
      f.set(toggleAt(i), on);
      if (on) f.enabled = true;  // choosing a kind means snapping
      setFilter(f);
      if (status)
        status((on ? QObject::tr("スナップ「%1」を入れました") : QObject::tr("スナップ「%1」を外しました")).arg(snapToggleLabel(toggleAt(i))));
    });
  }
  return button;
}

}  // namespace sbr::app
