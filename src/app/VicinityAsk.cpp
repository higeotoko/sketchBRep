// Lane base523 (docs/406 その 48): a yes is for the place it was given for: once the site is another, it is asked again, whoever moved it.
// Lane base522 (docs/406 その 48): 国土地理院's tiles are fetched only after the person said yes, asked once for each file: what
// goes out is where the site is. The answer is this PC's (QSettings), not the file's: a file from somebody else brings no yes.
#include "MainWindow.h"
#include "VicinityMapFetcher.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>

#include <cmath>

namespace sbr::app {
namespace {
const QString kAllowed = QStringLiteral("vicinity/fetchAllowed"), kDeclined = QStringLiteral("vicinity/fetchDeclined");
constexpr int kKept = 500;  // files remembered, the oldest forgotten (then asked again)

QString fileKey(const QString& path) {  // the path itself is not written down
  const QString whole = QDir::cleanPath(QFileInfo(path).absoluteFilePath()).toLower();
  return QString::fromLatin1(QCryptographicHash::hash(whole.toUtf8(), QCryptographicHash::Sha256).toHex().left(32));
}
// The place of an answer, in cells of some 15 m (a map tile at zoom 21): the cell beside is the same place, so a last digit more
// or less, or the same place written shorter, is not another one; 40 m away always is. Kept as a mark: the place itself is not written down.
QString placeMark(const QString& key, double lat, double lon, int dx = 0, int dy = 0) {
  constexpr double kPi = 3.14159265358979323846, kCells = 2097152.0;
  const double phi = lat * kPi / 180;
  const auto x = static_cast<qint64>(std::floor((lon + 180) / 360 * kCells)) + dx;
  const auto y = static_cast<qint64>(std::floor((1 - std::asinh(std::tan(phi)) / kPi) / 2 * kCells)) + dy;
  return QString::fromLatin1(
      QCryptographicHash::hash(QStringLiteral("%1|%2|%3").arg(key).arg(x).arg(y).toUtf8(), QCryptographicHash::Sha256).toHex().left(24));
}
bool samePlace(const QString& mark, const QString& key, double lat, double lon) {
  for (int dx = -1; dx <= 1; ++dx)
    for (int dy = -1; dy <= 1; ++dy)
      if (placeMark(key, lat, lon, dx, dy) == mark) return true;
  return false;
}
QString allowedMark(const QString& key) {  // "": no yes for this file
  for (const QString& one : QSettings().value(kAllowed).toStringList())
    if (one.startsWith(key + QLatin1Char('@'))) return one.mid(key.size() + 1);
  return {};
}
}  // namespace

std::optional<bool> MainWindow::mapTilesAnswer() const {
  const auto map = doc::vicinityMapOf(modeler_.document());
  if (map) return mapTilesAnswer(*map);
  return std::nullopt;  // no place: nothing was asked about
}

std::optional<bool> MainWindow::mapTilesAnswer(const doc::VicinityMap& map) const {
  if (currentPath_.isEmpty()) {
    if (!untitledTiles_) return std::nullopt;
    if (!untitledTiles_->yes) return false;
    return samePlace(placeMark({}, untitledTiles_->lat, untitledTiles_->lon), {}, map.lat, map.lon) ? std::optional<bool>(true) : std::nullopt;
  }
  const QString key = fileKey(currentPath_);
  if (const QString mark = allowedMark(key); !mark.isEmpty()) return samePlace(mark, key, map.lat, map.lon) ? std::optional<bool>(true) : std::nullopt;
  if (QSettings().value(kDeclined).toStringList().contains(key)) return false;
  return std::nullopt;
}

void MainWindow::keepMapTilesAnswer(const MapTilesAnswer& answer) {
  if (currentPath_.isEmpty()) {
    untitledTiles_ = answer;
    return;
  }
  QSettings settings;
  const QString key = fileKey(currentPath_);
  for (const auto& [name, in] : {std::pair{kAllowed, answer.yes}, std::pair{kDeclined, !answer.yes}}) {
    QStringList files = settings.value(name).toStringList();
    files.removeIf([&key](const QString& one) { return one == key || one.startsWith(key + QLatin1Char('@')); });
    if (in) files << (answer.yes ? key + QLatin1Char('@') + placeMark(key, answer.lat, answer.lon) : key);
    while (files.size() > kKept) files.removeFirst();
    settings.setValue(name, files);
  }
}

bool MainWindow::askForMapTiles(const doc::VicinityMap& map, bool again, QWidget* over) {
  if (!vicinityTilesWanted(map)) return false;  // all of them are on this PC (or nothing may be fetched at all)
  if (const auto given = mapTilesAnswer(map); given && (*given || !again)) return *given;
  if (qEnvironmentVariableIntValue("SBR_UNATTENDED") == 1) return false;  // nobody here to say yes
  const bool moved = currentPath_.isEmpty() ? untitledTiles_ && untitledTiles_->yes : !allowedMark(fileKey(currentPath_)).isEmpty();
  QMessageBox ask(QMessageBox::Question, tr("付近見取図の地図を取りに行く"),
                  (moved ? tr("前に「地図を取る」と答えた後で、敷地の場所が変わりました。\n\n") : QString()) +
                  tr("付近見取図の地図を、国土地理院のサーバーから取ります。よいですか？\n\n"
                     "外へ出る物：この敷地の場所（北緯 %1・東経 %2 のまわりの地図の番号）\n"
                     "出ない物：図面・建物・お客さんの名前や住所の字\n\n"
                     "「取らない」なら、付近見取図の地図は「未入力」のままです。このファイルで聞くのは 1 回だけです。敷地の場所が変わった時は、もう一度聞きます"
                     "（後で取る時は、申請 › 敷地・配置図 › 付近見取図の位置 の「地図を見る」）。")
                      .arg(map.lat, 0, 'f', 4).arg(map.lon, 0, 'f', 4),
                  QMessageBox::NoButton, over ? over : this);
  ask.setObjectName(QStringLiteral("vicinityFetchConfirm"));
  QPushButton* go = ask.addButton(tr("地図を取る"), QMessageBox::AcceptRole);
  QPushButton* stop = ask.addButton(tr("取らない"), QMessageBox::RejectRole);
  ask.setDefaultButton(stop);
  ask.setEscapeButton(stop);
  ask.exec();
  const bool yes = ask.clickedButton() == go;
  keepMapTilesAnswer({yes, map.lat, map.lon});
  return yes;
}
}  // namespace sbr::app
