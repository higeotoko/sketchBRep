// Lane wallframe (M-6, docs/lanes/wallframe.md): 壁から架構を作る on the screen. Select a wall (or several) and press
// 「壁から架構を作る」 in the properties panel, or 木造 › 壁から架構を作る: the same command as the AI's (generate_frame
// {from_walls: true}, through the AI bridge: previewed, then applied as one undo step). A frame already there is made
// again from the walls (replace, hand edits kept). What cannot be made is told with the reason and how to put it right;
// nothing is changed then.
#include <QString>
#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "MainWindow.h"

namespace sbr::app {
using json = nlohmann::json;

bool MainWindow::makeFrameFromWalls(const QString& options) {
  json args = {{"from_walls", true}, {"preview", true}};
  std::string frame;
  int frames = 0;
  json made = json::object();  // lane wallframe2: the options the frame there was made with (kept from the menu)
  for (const auto& o : modeler_.document().objects())
    if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) {
      frame = o.id, ++frames;
      const json manifest = json::parse(g->constructionFrame, nullptr, false);
      if (manifest.is_object() && manifest.contains("inputs") && manifest.at("inputs").contains("from_walls") &&
          manifest.at("inputs").at("from_walls").is_object())
        made = manifest.at("inputs").at("from_walls").value("options", json::object());
    }
  // Lane wallframe2: the panel's choices, else those the frame was made with.
  json chosen = options.isEmpty() ? made : json::parse(options.toStdString(), nullptr, false);
  if (chosen.is_object() && !chosen.empty()) args["from_walls"] = chosen;
  if (frames > 1) {
    reportError(tr("木造架構が %1 つあります。作り直す架構を 1 つにしてから使います（AI なら generate_frame の replace）").arg(frames));
    return false;
  }
  if (frames == 1) args["replace"] = frame, args["on_modified"] = "preserve";
  const json preview = json::parse(aiBridge_->execute(json{{"command", "generate_frame"}, {"args", args}}.dump()));
  if (!preview.value("ok", false)) {
    reportError(QString::fromStdString(preview.value("error", std::string("架構を作れません"))));
    return false;
  }
  args["preview"] = false;
  args["expected_revision"] = preview.at("result").at("revision");
  const json done = json::parse(aiBridge_->execute(json{{"command", "generate_frame"}, {"args", args}}.dump()));
  if (!done.value("ok", false)) {
    reportError(QString::fromStdString(done.value("error", std::string("架構を作れません"))));
    return false;
  }
  const json& r = done.at("result");
  const json walls = r.value("from_walls", json::object());
  int columns = 0, asked = 0;
  for (const auto& w : walls.value("members", json::array())) {
    const json counts = w.value("members", json::object());
    columns += counts.value("column", 0) + counts.value("through_column", 0);
  }
  for (const auto& b : walls.value("beams", json::array()))
    if (b.value("status", std::string()) == "要確認") ++asked;
  QString text = tr("壁 %1 枚から架構を%2しました（%3 階建て、壁の上の柱 %5 本、通り芯は%4）")
                     .arg(walls.value("walls", json::array()).size())
                     .arg(frames == 1 ? tr("作り直") : tr("作"))
                     .arg(walls.value("storeys", 1))
                     .arg(walls.value("grid", json::object()).value("from", std::string()) == "grid" ? tr("今の通り芯") : tr("壁から読んだ物"))
                     .arg(columns);
  if (asked > 0) text += tr("。2 階の柱を受ける梁 %1 本は要確認（梁の材料を set_beam_timber で入れると表から選びます）").arg(asked);
  if (!walls.value("skipped", json::array()).empty()) text += tr("。読まなかった壁 %1 枚").arg(walls.at("skipped").size());
  setStatus(text + tr("。耐力壁は壁を選んで「耐力壁を入れる」。Ctrl+Z で戻せます"));
  refreshPanels();
  return true;
}
}  // namespace sbr::app
