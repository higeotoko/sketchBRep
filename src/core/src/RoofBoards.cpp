#include "sbr/doc/RoofBoards.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

#include "sbr/ConstructionRoofParts.h"
#include "sbr/RoofTypes.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/RoofLayers.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
const std::string kBoard = "野地板";

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string figure(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%g", std::round(v * 10) / 10);
  return text;
}
// The boards a frame has made over each roof (all its planes alike: they are given roof by roof), shown or hidden (lane lowerfix2: with
// the frame's tag off the tables went back to the layer's figure without a word).
struct Board {
  double thickness = 0;
  std::string material;
};
using Boards = std::map<std::string, Board>;
Boards boardsOver(const Document& document) {
  return document.keptButDevices<Boards>("panelfix2:roof_boards", [&] {
    Boards out;
    for (const Object& o : document.objects()) {
      if (attr(o, "kind") != "roof_sheathing") continue;
      const std::string roof = construction::roofOfFramePart(attr(o, "frame_key"));
      const double thickness = std::strtod(attr(o, "thickness_mm").c_str(), nullptr);
      if (!roof.empty() && thickness > 0) out.try_emplace(roof, Board{thickness, attr(o, "part_material")});
    }
    return out;
  });
}
std::size_t boardLayer(const std::vector<Modeler::TypeLayer>& layers) {
  std::size_t at = 0;
  while (at < layers.size() && layers[at].name.find(kBoard) == std::string::npos) ++at;
  return at;
}
// What a layer's name says the board is of: 「野地板（構造用合板）」 -> 「構造用合板」; "" when it names nothing.
std::string materialIn(const std::string& name) {
  const std::string open = "（", shut = "）";
  std::string rest = name.substr(name.find(kBoard) + kBoard.size());
  if (rest.rfind(open, 0) == 0) {
    rest.erase(0, open.size());
    if (const auto end = rest.rfind(shut); end != std::string::npos) rest.erase(end);
  }
  for (const std::string blank : {" ", "　", "："})
    while (rest.rfind(blank, 0) == 0) rest.erase(0, blank.size());
  return rest;
}
bool usualName(const std::string& name) {  // of the build-ups to choose from
  for (const auto& type : construction::roofTypes())
    for (const auto& l : type.layers)
      if (l.name == name) return true;
  return false;
}
bool sameThing(const std::string& a, const std::string& b) { return a.find(b) != std::string::npos || b.find(a) != std::string::npos; }
}  // namespace

std::optional<Modeler::LayerUsage> writtenLayers(const Document& document, const Object& element) {
  auto usage = Modeler::layerUsage(document, element);
  if (!usage || attr(element, "kind") != "roof") return usage;
  const std::size_t at = boardLayer(usage->layers);
  if (at == usage->layers.size()) return usage;
  const Boards boards = boardsOver(document);
  const auto board = boards.find(element.id);
  if (board == boards.end()) return usage;
  auto& layer = usage->layers[at];
  const bool thicker = std::abs(layer.thickness - board->second.thickness) > 0.05;
  layer.thickness = board->second.thickness;
  if (const std::string& material = board->second.material; !material.empty() && (thicker || layer.name.find(material) == std::string::npos))
    layer.name = kBoard + "（" + material + "）";
  return usage;
}

std::vector<RoofBoardIssue> roofBoardIssues(const Document& document) {
  std::vector<RoofBoardIssue> out;
  const Boards boards = boardsOver(document);
  if (boards.empty()) return out;
  for (const Object& o : document.objects()) {
    const auto board = boards.find(o.id);
    if (board == boards.end() || !document.isVisible(o.id)) continue;
    const auto usage = Modeler::layerUsage(document, o);
    if (!usage) continue;
    const std::size_t at = boardLayer(usage->layers);
    if (at == usage->layers.size()) continue;
    const auto& layer = usage->layers[at];
    const std::string &material = board->second.material, named = materialIn(layer.name);
    const bool thickness = std::abs(layer.thickness - board->second.thickness) > 0.05;
    const bool other = !material.empty() && !named.empty() && !usualName(layer.name) && !sameThing(material, named);
    if (!thickness && !other) continue;
    RoofBoardIssue issue{o.id, {}, {}};
    issue.where = "屋根「" + shownName(o.name) + "」は、部材が 厚 " + figure(board->second.thickness) + " mm" + (material.empty() ? std::string() : "・材料 " + material) +
                  "、屋根の構成「" + usage->setName + "」の層が " + layer.name + " " + figure(layer.thickness) + " mm";
    issue.text = issue.where +
                 "。同じ板なので、どちらかに合わせます。図・特記仕様書・構成表・数量には部材の値を書いています。" +
                 (thickness ? "屋根の厚さと断面の層の線は、層の値のままです。" : "") +
                 "直す所：部材は屋根の属性の「屋根の部材」（AI は set_roof_members）、層は「床・屋根の種類（登録・層）」（AI は define_type）。";
    out.push_back(std::move(issue));
  }
  return out;
}

std::string roofBoardNote(const Document& document) {
  std::string all;
  for (const RoofBoardIssue& i : roofBoardIssues(document)) all += (all.empty() ? "" : "／") + i.where;
  return all.empty() ? all
                     : std::string("要確認：") + kRoofBoardItem + "の違い：" + all +
                           "（同じ板。図と表は部材の値。「屋根の部材」か「床・屋根の種類」の層を直して合わせる）";
}
}  // namespace sbr::doc
