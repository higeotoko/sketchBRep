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

namespace sbr::app {
namespace {
const QString kAllowed = QStringLiteral("vicinity/fetchAllowed"), kDeclined = QStringLiteral("vicinity/fetchDeclined");
constexpr int kKept = 500;  // files remembered, the oldest forgotten (then asked again)

QString fileKey(const QString& path) {  // the path itself is not written down
  const QString whole = QDir::cleanPath(QFileInfo(path).absoluteFilePath()).toLower();
  return QString::fromLatin1(QCryptographicHash::hash(whole.toUtf8(), QCryptographicHash::Sha256).toHex().left(32));
}
}  // namespace

std::optional<bool> MainWindow::mapTilesAnswer() const {
  if (currentPath_.isEmpty()) return untitledTiles_;
  QSettings settings;
  const QString key = fileKey(currentPath_);
  if (settings.value(kAllowed).toStringList().contains(key)) return true;
  if (settings.value(kDeclined).toStringList().contains(key)) return false;
  return std::nullopt;
}

void MainWindow::keepMapTilesAnswer(bool yes) {
  if (currentPath_.isEmpty()) {
    untitledTiles_ = yes;
    return;
  }
  QSettings settings;
  const QString key = fileKey(currentPath_);
  for (const auto& [name, in] : {std::pair{kAllowed, yes}, std::pair{kDeclined, !yes}}) {
    QStringList files = settings.value(name).toStringList();
    files.removeAll(key);
    if (in) files << key;
    while (files.size() > kKept) files.removeFirst();
    settings.setValue(name, files);
  }
}

bool MainWindow::askForMapTiles(const doc::VicinityMap& map, bool again, QWidget* over) {
  if (!vicinityTilesWanted(map)) return false;  // all of them are on this PC (or nothing may be fetched at all)
  if (const auto given = mapTilesAnswer(); given && (*given || !again)) return *given;
  if (qEnvironmentVariableIntValue("SBR_UNATTENDED") == 1) return false;  // nobody here to say yes
  QMessageBox ask(QMessageBox::Question, tr("付近見取図の地図を取りに行く"),
                  tr("付近見取図の地図を、国土地理院のサーバーから取ります。よいですか？\n\n"
                     "外へ出る物：この敷地の場所（北緯 %1・東経 %2 のまわりの地図の番号）\n"
                     "出ない物：図面・建物・お客さんの名前や住所の字\n\n"
                     "「取らない」なら、付近見取図の地図は「未入力」のままです。このファイルで聞くのは 1 回だけです"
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
  keepMapTilesAnswer(yes);
  return yes;
}
}  // namespace sbr::app
