// Lane f6 (docs/lanes/f6.md): what the person changed by hand on the drawings, read and written.
#include "sbr/doc/LabelEdits.h"

#include <algorithm>
#include <cmath>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {

using json = nlohmann::json;

namespace {

json stored(const Document& document) {
  json j = json::parse(document.settings().labelPlacements, nullptr, false);
  return j.is_object() ? j : json::object();
}

draw::LabelEdit editOf(const json& value) {
  draw::LabelEdit e;
  if (!value.is_object()) return e;
  if (value.contains("t") && value.at("t").is_string()) e.text = value.at("t").get<std::string>();
  if (value.contains("a") && value.at("a").is_number_integer()) e.angle = value.at("a").get<int>();
  if (value.contains("s") && value.at("s").is_string())
    e.side = value.at("s") == "left" ? 1 : value.at("s") == "right" ? 2 : 0;
  if (value.contains("l") && value.at("l").is_string()) e.leader = value.at("l") == "on" ? 1 : value.at("l") == "off" ? 2 : 0;
  if (value.contains("r") && value.at("r").is_number_integer()) e.order = value.at("r").get<int>();
  return e;
}

}  // namespace

std::map<std::string, draw::LabelEdit> labelEditsOf(const Document& document) {
  std::map<std::string, draw::LabelEdit> out;
  const json all = stored(document);
  for (const auto& [key, value] : all.items())
    if (value.is_object()) out[key] = editOf(value);
  return out;
}

std::vector<std::string> labelsByHand(const Document& document) {
  std::vector<std::string> out;
  const json all = stored(document);
  for (const auto& [key, value] : all.items()) out.push_back(key);
  return out;
}

std::string labelKeyWords(const std::string& key) {
  const auto a = key.find('|'), b = a == std::string::npos ? a : key.find('|', a + 1), c = key.rfind('|');
  if (b == std::string::npos || c == std::string::npos || c <= b) return {};
  return key.substr(b + 1, c - b - 1);
}

std::string labelKeyKind(const std::string& key) {
  const auto a = key.find('|'), b = a == std::string::npos ? a : key.find('|', a + 1);
  if (b == std::string::npos) return {};
  return key.substr(a + 1, b - a - 1);
}

Status setLabelEdit(Modeler& modeler, const std::string& key, const LabelEditPatch& patch) {
  if (key.empty()) return Status::failure("文字の鍵がありません");
  json all = stored(modeler.document());
  json now = json::object();
  if (all.contains(key)) {
    if (all[key].is_object()) now = all[key];
    else now["o"] = all[key];
  }
  if (patch.automatic) now = json::object();
  if (patch.offset) {
    if (const auto& at = *patch.offset) {
      if (!std::isfinite(at->first) || !std::isfinite(at->second) || std::abs(at->first) > 2000 || std::abs(at->second) > 2000)
        return Status::failure("文字の位置は紙の上で ±2000 mm までの数で指定してください");
      now["o"] = {at->first, at->second};
    } else {
      now.erase("o");
    }
  }
  if (patch.text) {
    if (patch.text->empty()) {
      now.erase("t");
    } else {
      const std::string& t = *patch.text;
      std::string joined;
      int lines = 1;
      for (const char c : t) {
        if (c == '\r') continue;
        if (c == '\n') ++lines;
        else joined += c;
      }
      std::string clean;
      for (const char c : t)
        if (c != '\r') clean += c;
      if (joined != labelKeyWords(key))
        return Status::failure("字そのものは変えられません。改行だけを入れてください（元の字：" + labelKeyWords(key) + "）");
      if (clean.front() == '\n' || clean.back() == '\n' || clean.find("\n\n") != std::string::npos)
        return Status::failure("改行は字と字の間に 1 つずつ入れてください（空の行は作れません）");
      if (lines > 12) return Status::failure("改行は 11 か所までです");
      if (lines == 1) now.erase("t");
      else now["t"] = clean;
    }
  }
  if (patch.angle) {
    const auto& offered = leaderAngles();
    if (*patch.angle == 0) {
      now.erase("a");
    } else if (std::find(offered.begin(), offered.end(), *patch.angle) == offered.end()) {
      std::string list;
      for (const int a : offered) list += (list.empty() ? "" : "・") + std::to_string(a);
      return Status::failure("引出線の角度は " + list + " 度から選びます");
    } else {
      now["a"] = *patch.angle;
    }
  }
  if (patch.side) {
    if (patch.side->empty()) now.erase("s");
    else if (*patch.side == "left" || *patch.side == "right") now["s"] = *patch.side;
    else return Status::failure("引出線の出る側は left（字の左の端）・right（字の右の端）で指定してください");
  }
  if (patch.leader) {
    if (patch.leader->empty()) now.erase("l");
    else if (*patch.leader == "on" || *patch.leader == "off") now["l"] = *patch.leader;
    else return Status::failure("引出線の有無は on（引く）・off（引かない）で指定してください");
  }
  if (patch.order) {
    if (*patch.order < 0 || *patch.order > 99) return Status::failure("並べる順は 1〜99 で指定してください");
    if (*patch.order == 0) now.erase("r");
    else now["r"] = *patch.order;
  }
  // Its place alone: as [dx, dy] (docs/365's form, so a file with only places reads as before).
  if (now.empty()) all.erase(key);
  else if (now.size() == 1 && now.contains("o")) all[key] = now["o"];
  else all[key] = now;
  return modeler.setLabelPlacementsText(all.dump());
}

Status clearLabelEdits(Modeler& modeler, const std::vector<std::string>& keys) {
  json all = stored(modeler.document());
  for (const std::string& key : keys) all.erase(key);
  return modeler.setLabelPlacementsText(all.dump());
}

}  // namespace sbr::doc
