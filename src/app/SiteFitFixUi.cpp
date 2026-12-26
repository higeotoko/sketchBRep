// Lane sitefix1b (docs/lanes/sitefix1b.md): stage 3's 「納まらない所」, a line for each place. 「その場所を見る」 selects what is there and
// brings the place itself into view; 「直す...」 works the proposal out on a copy (SiteFitFix.h) and shows it as every other preview is
// shown: in blue, with 「適用」 / 「却下」, one undo step. Nothing changes before 適用; with no proposal the person is told why.
#include <algorithm>

#include <QApplication>
#include <QMessageBox>
#include <QScopedValueRollback>
#include <BRepPrimAPI_MakeSphere.hxx>
#include <Bnd_Box.hxx>
#include <Quantity_Color.hxx>
#include <TopoDS_Shape.hxx>
#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/SiteFitFix.h"
#include "sbr/doc/SiteFit.h"

namespace sbr::app {
using json = nlohmann::json;

namespace {
// The thing told first (the hatch, the hood) and what it runs into are in one colour, where its thing would go in the preview's blue.
const Quantity_Color kThere(0.95, 0.30, 0.05, Quantity_TOC_sRGB), kGoes(0.10, 0.45, 0.95, Quantity_TOC_sRGB);
}  // namespace

void MainWindow::clearSiteFitLight(bool always) {
  if (!siteFitLit_ || (!always && siteFitLitFor_ == selection_ && siteFitLitAt_ == modeler_.document().sequence())) return;
  siteFitLit_ = false;
  viewport_->setCheckHighlight({});
}

// The place, not the whole of the long timbers there: 1.5 m round it, as high as what is there; what is there lit over the walls and
// floors that hide it (the frame check's light, Viewport::setCheckHighlight).
void MainWindow::showSiteFitPlace(const std::string& key) {
  const auto fits = doc::siteFits(modeler_.document());
  const auto keys = doc::siteFitKeys(fits);
  const auto found = std::find(keys.begin(), keys.end(), key);
  if (found == keys.end()) {
    reportError(tr("その場所は、いまのモデルにありません（直ったか、動きました）"));
    return;
  }
  const doc::SiteFit& fit = fits[static_cast<std::size_t>(found - keys.begin())];
  std::vector<doc::ObjectId> there;
  for (const auto& id : fit.ids)
    if (modeler_.document().find(id) && std::find(there.begin(), there.end(), id) == there.end()) there.push_back(id);
  setSelection(there);
  constexpr double kRound = 1500.0;
  const gp_Pnt at = fit.at;
  double low = 1e300, high = -1e300;
  for (const auto& id : there) {
    const doc::Object* o = modeler_.document().find(id);
    const Bnd_Box b = o ? modeler_.document().worldBounds(*o) : Bnd_Box();
    if (b.IsVoid()) continue;
    if (b.CornerMin().X() > at.X() + kRound || b.CornerMax().X() < at.X() - kRound || b.CornerMin().Y() > at.Y() + kRound || b.CornerMax().Y() < at.Y() - kRound) continue;
    low = std::min(low, b.CornerMin().Z()), high = std::max(high, b.CornerMax().Z());
  }
  if (low > high) {  // a room's marker far from it, nothing there with a shape: what is told, all of it
    if (!there.empty()) viewport_->fitObjects(there);
    return;
  }
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> lit;
  for (const auto& id : there)
    if (const TopoDS_Shape shape = modeler_.document().worldShape(id); !shape.IsNull()) lit.emplace_back(shape, kThere);
  if (fit.kind == "hatch_over_framing" || fit.kind == "hood_off_wall")  // the device's own mark is small: its place as a ball too
    lit.emplace_back(BRepPrimAPI_MakeSphere(at, 60).Shape(), kThere);
  if (hasPendingProposal() && fit.to) lit.emplace_back(BRepPrimAPI_MakeSphere(*fit.to, 60).Shape(), kGoes);
  viewport_->setCheckHighlight(lit);
  siteFitLit_ = true;
  siteFitLitFor_ = selection_;
  siteFitLitAt_ = modeler_.document().sequence();
  Bnd_Box box;
  box.Add(gp_Pnt(at.X() - kRound, at.Y() - kRound, low));
  box.Add(gp_Pnt(at.X() + kRound, at.Y() + kRound, std::min(high, low + 3 * kRound)));
  viewport_->fitBox(box);
  setStatus(QString::fromStdString(doc::siteFitTitle(modeler_.document(), fit)) + tr("：色の付いた物が、当たっている物です"));
}

void MainWindow::previewSiteFitFix(const std::string& key) {
  construction::SiteFitFix fix;
  QString why;
  setStatus(tr("直す案を写しで試しています（モデルは変えません）..."));
  QApplication::setOverrideCursor(Qt::WaitCursor);
  try {
    fix = construction::siteFitFix(modeler_, key);
    why = QString::fromStdString(fix.why);
  } catch (const std::exception& e) {
    why = QString::fromUtf8(e.what());
  }
  json response;
  if (fix.ok) {
    const QScopedValueRollback<bool> person(personAsks_, true);  // docs/lanes/uxreview1.md: not 「AI の提案」
    response = json::parse(aiBridge_->executeForPerson(
        json{{"command", "propose"}, {"args", {{"commands", fix.commands}, {"description", fix.title}}}}.dump()));
    if (!response.value("ok", false)) why = QString::fromStdString(response.value("error", std::string()));
  }
  QApplication::restoreOverrideCursor();
  if (!fix.ok || !response.value("ok", false)) {
    setStatus(tr("直す案はありません（モデルは変わっていません）"));
    QMessageBox box(QMessageBox::Information, tr("直す案はありません"), why, QMessageBox::Ok, this);
    box.setObjectName(QStringLiteral("siteFitWhy"));
    box.exec();
    return;
  }
  showSiteFitPlace(key);
  // Under the floor in a plan there would be nothing to look at (as previewFoundation).
  const bool under = std::any_of(fix.commands.begin(), fix.commands.end(), [](const json& c) { return c.at("command") != "change_device"; });
  if (under && viewport_->planCut()) viewport_->unlockView();
  QStringList also;
  for (const auto& c : fix.changes) also << QString::fromStdString(c);
  // The bar is cut at its end on a narrow window: what else changes is said first, the whole in its tooltip.
  const QString title = QString::fromStdString(fix.title);
  proposalLabel_->setText(also.isEmpty() ? title : tr("ほかに変わる事あり（%1）：%2").arg(also.join(QStringLiteral(" ／ ")), title));
  proposalLabel_->setToolTip(title + QStringLiteral("\n") +
                             (also.isEmpty() ? tr("ほかの「納まらない所」・構造の数字は悪くなりません") : tr("ほかに変わる事：\n・%1").arg(also.join(QStringLiteral("\n・")))) +
                             tr("\n「適用」で確定（Ctrl+Z で 1 回で戻せます）、「却下」で取り消し"));
  setStatus(tr("直す案を青色でプレビューしています。確かめて「適用」を押します"));
}
}  // namespace sbr::app
