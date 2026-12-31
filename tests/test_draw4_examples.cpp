// Lane draw4 (docs/lanes/draw4.md): the examples E–N made again from their calls (E from SBR_EXAMPLE_E, a copy of the
// distributed file; nothing is saved), their drawing sets checked as check_drawing_set does (errors, warnings, the kinds'
// counts per sheet, written as JSON to SBR_DRAW4_OUT) and the sheets whose names hold one of SBR_DRAW4_SHEETS ("|"
// between) drawn to PNG in SBR_DRAW4_PNG, to look at. Skipped unless SBR_DRAW4_EXAMPLES is set ("1": all, else the
// letters, e.g. "HN").
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QtGlobal>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>
#include "DrawingExport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
void replayCalls(doc::Modeler& modeler, const std::string& file) {
  std::ifstream in(file);
  if (!in) return;
  const json calls = json::parse(in);
  api::CommandApi api{modeler};
  std::map<std::string, json> saved;
  const std::function<json(const json&)> resolve = [&](const json& v) -> json {
    if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') {
      std::stringstream path(v.get<std::string>().substr(1));
      std::string part;
      std::getline(path, part, '.');
      if (!saved.count(part)) return v;
      json at = saved.at(part);
      while (std::getline(path, part, '.')) at = at.is_array() ? at.at(std::stoul(part)) : at.at(part);
      return at;
    }
    if (v.is_array() || v.is_object()) {
      json out = v;
      for (auto& [k, item] : out.items()) item = resolve(item);
      return out;
    }
    return v;
  };
  for (const auto& c : calls) {
    const std::string tool = c.at("tool");
    if (tool == "save" || tool == "open" || tool.rfind("ui_", 0) == 0 || tool == "render_drawing_set" || tool == "check_drawing_set" ||
        tool.rfind("export_", 0) == 0 || tool.rfind("capture", 0) == 0 || tool == "permit_checks")
      continue;
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", resolve(c.value("args", json::object()))}}.dump()));
    if (r.value("ok", false) && c.contains("save")) saved[c.at("save").get<std::string>()] = r.at("result");
  }
}
std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out;
  std::stringstream in(s);
  for (std::string part; std::getline(in, part, '|');)
    if (!part.empty()) out.push_back(part);
  return out;
}
}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  const char* which = std::getenv("SBR_DRAW4_EXAMPLES");
  if (!which) {
    std::cout << "skipped: SBR_DRAW4_EXAMPLES=1 to check the examples\n";
    return 0;
  }
  std::vector<std::string> names = {"E", "F", "G", "H", "I", "N"};
  if (std::string(which) != "1") {
    names.clear();
    for (char c : std::string(which)) names.push_back(std::string(1, c));
  }
  // the sheets' names in UTF-8 (getenv gives the Windows code page)
  const std::vector<std::string> wanted = split(qEnvironmentVariable("SBR_DRAW4_SHEETS").toStdString());
  const std::string pngDir = std::getenv("SBR_DRAW4_PNG") ? std::getenv("SBR_DRAW4_PNG") : "";
  json out = json::object();
  int partNumber = 0;
  for (const std::string& name : names) {
    doc::Modeler modeler;
    if (name == "E") {
      const char* path = std::getenv("SBR_EXAMPLE_E");
      if (!path || !modeler.load(path)) {
        std::cout << "E: not loaded\n";
        continue;
      }
    } else {
      std::string lower = name;
      lower[0] = static_cast<char>(std::tolower(lower[0]));
      replayCalls(modeler, std::string(SBR_SOURCE_DIR "/tools/examples/example_") + lower + "_calls.json");
    }
    api::CommandApi api{modeler};
    // Lane change1 (docs/lanes/change1.md): on the copy, the permitted set frozen, then a window moved, a partition moved and
    // the building made taller (2FL and the levels above it 300 mm up; what does not follow its level is moved up too); the
    // changes and the 軽微な変更説明書 kept for the summary. Nothing is saved.
    json changeProof;
    if (qEnvironmentVariableIsSet("SBR_CHANGE1")) {
      const auto call = [&](const std::string& command, const json& args) {
        return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      };
      changeProof["freeze"] = call("freeze_permit_set", {{"date", "2026-12-21"}, {"number", "第R08確認建築架空000001号"}}).value("ok", false);
      // a window: the first opening of an outer wall that moves 300 mm along it
      for (const auto& h : call("list_openings", json::object())["result"].value("hosts", json::array())) {
        const doc::Object* wall = modeler.document().find(h.value("host", std::string()));
        if (!wall || !doc::Modeler::exteriorWallNormal(modeler.document(), *wall)) continue;
        for (const auto& o : h.value("openings", json::array())) {
          const json moved = call("move_opening", {{"host", h["host"]}, {"opening", o["id"]}, {"offset", o.value("offset", 0.0) + 300}});
          if (!moved.value("ok", false)) continue;
          changeProof["window"] = {{"wall", h["name"]}, {"opening", o["id"]}, {"width", o["width"]}, {"height", o["height"]}};
          break;
        }
        if (changeProof.contains("window")) break;
      }
      // a partition: an inside wall moved 100 mm across its thin side, one whose move does not part or join walls (the
      // walls joined to it may follow)
      const auto madeOrRemoved = [&] {
        for (const auto& c : call("permit_changes", json::object())["result"].value("changes", json::array()))
          if (c.value("item", std::string()).find("設ける") != std::string::npos || c.value("item", std::string()).find("無くす") != std::string::npos)
            return true;
        return false;
      };
      std::vector<std::pair<std::string, std::string>> inside;
      for (const doc::Object& o : modeler.document().objects()) {
        const auto k = o.attributes.find("kind");
        if (k != o.attributes.end() && k->second == "wall" && !doc::Modeler::exteriorWallNormal(modeler.document(), o))
          inside.push_back({o.id, doc::shownName(o.name)});
      }
      for (const auto& [id, wallName] : inside) {
        const doc::Object* o = modeler.document().find(id);
        if (!o) continue;
        const Bnd_Box b = modeler.document().worldBounds(*o);
        if (b.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        const json v = (x1 - x0) < (y1 - y0) ? json{100, 0, 0} : json{0, 100, 0};
        if (!call("move", {{"ids", {id}}, {"vector", v}}).value("ok", false)) continue;
        if (madeOrRemoved()) {
          call("undo", json::object());
          continue;
        }
        changeProof["partition"] = {{"name", wallName}, {"vector", v}};
        break;
      }
      // taller: the roofs 300 mm up (the eaves and the top of the building)
      const auto top = [&] {
        double z = -1e18;
        for (const doc::Object& o : modeler.document().objects()) {
          const Bnd_Box b = modeler.document().worldBounds(o);
          if (b.IsVoid()) continue;
          double x0, y0, z0, x1, y1, z1;
          b.Get(x0, y0, z0, x1, y1, z1);
          z = std::max(z, z1);
        }
        return z;
      };
      const double before = top();
      json roofs = json::array();
      for (const doc::Object& o : modeler.document().objects()) {
        const auto k = o.attributes.find("kind");
        if (k != o.attributes.end() && k->second == "roof") roofs.push_back(o.id);
      }
      const json up = call("move", {{"ids", roofs}, {"vector", {0, 0, 300}}});
      changeProof["roofs"] = roofs.size();
      changeProof["roofs_ok"] = up.value("ok", false);
      if (!up.value("ok", false)) changeProof["roofs_error"] = up.value("error", std::string());
      changeProof["height_mm"] = {before, top()};
      changeProof["changes"] = call("permit_changes", json::object())["result"];
    }
    // Lane partshape1: SBR_DRAW4_PARTS: the 部分詳細図 alone, drawn without the set and its check (a look at them while they are made).
    const bool partsOnly = qEnvironmentVariableIsSet("SBR_DRAW4_PARTS") && !pngDir.empty();
    if (partsOnly) {
      for (const doc::PartialDetail& d : doc::partialDetails(modeler.document())) {
        if (std::none_of(wanted.begin(), wanted.end(), [&](const std::string& w) { return d.name.find(w) != std::string::npos; })) continue;
        draw::SheetSpec paper;
        paper.paper = "A3", paper.scale = d.scale, paper.title.drawing = d.name;
        const auto laid = draw::layoutSheet(d.view, paper);
        if (!laid) {
          std::cout << d.name << ": " << laid.error() << "\n";
          continue;
        }
        const draw::Sheet& sheet = *laid;
        for (const std::string& n : sheet.notes) std::cout << "  note " << n << "\n";
        if (sheet.overflows) std::cout << "  overflows\n";
        QImage image(4200, static_cast<int>(4200 * sheet.paperHeight / sheet.paperWidth), QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        app::renderSheet(painter, sheet, QRectF(0, 0, image.width(), image.height()));
        painter.end();
        const std::string file = pngDir + "/P_" + std::to_string(++partNumber) + ".png";
        image.save(QString::fromStdString(file));
        std::cout << "  " << file << " " << d.name << "\n";
      }
      continue;
    }
    const json r = json::parse(api.execute(json{{"command", "check_drawing_set"}, {"args", {{"limit", 2000}}}}.dump()));
    if (!r.value("ok", false)) {
      std::cout << name << ": check failed " << r.dump().substr(0, 400) << "\n";
      continue;
    }
    const json& res = r.at("result");
    json summary = {{"errors", res.value("errors", 0)}, {"warnings", res.value("warnings", 0)}, {"sheets", json::array()}, {"kinds", json::object()}};
    for (const json& s : res.at("sheets")) {
      summary["sheets"].push_back({{"number", s.at("number")}, {"name", s.at("name")}, {"counts", s.at("counts")}, {"findings", s.at("findings")}});
      for (auto& [k, v] : s.at("counts").items()) summary["kinds"][k] = summary["kinds"].value(k, 0) + v.get<int>();
    }
    if (res.contains("model")) summary["model"] = res.at("model");
    // lane draw5: the site's area, the outline's and the 法42条2項 roads' setback parts left out of it
    if (const auto& site = modeler.document().settings().siteBoundary)
      if (const auto g = modeler.document().siteBoundaryGeometry(site->outline))
        summary["site"] = {{"area_m2", g->areaMm2 / 1e6}, {"outline_m2", g->outlineAreaMm2 / 1e6}, {"setback_m2", g->setbackMm2 / 1e6}};
    // lane region1: the region values found from the example's municipality (candidates) against what it typed, and the
    // drawing set's errors once every confirmable candidate is confirmed (in memory: nothing is saved)
    if (qEnvironmentVariableIsSet("SBR_REGION1_EXAMPLES")) {
      const json region = json::parse(api.execute(json{{"command", "site_region"}, {"args", json::object()}}.dump()));
      summary["region"] = {{"municipality", region["result"].value("municipality", json())}, {"candidates", region["result"].value("candidates", json())}};
      const json accepted = json::parse(api.execute(json{{"command", "set_site_region"}, {"args", {{"accept", "all"}}}}.dump()));
      summary["region"]["accept_ok"] = accepted.value("ok", false);
      if (!accepted.value("ok", false)) summary["region"]["accept_error"] = accepted.value("error", std::string());
      summary["region"]["after"] = accepted.value("result", json()).value("candidates", json());
      const json again = json::parse(api.execute(json{{"command", "check_drawing_set"}, {"args", {{"limit", 2000}}}}.dump()));
      summary["region"]["after_errors"] = again["result"].value("errors", -1);
      summary["region"]["after_warnings"] = again["result"].value("warnings", -1);
    }
    if (!changeProof.is_null()) summary["change1"] = changeProof;
    std::cout << name << ": " << summary["sheets"].size() << " sheets, errors " << summary["errors"] << ", warnings "
              << summary["warnings"] << ", kinds " << summary["kinds"].dump() << ", site " << summary.value("site", json()).dump() << "\n";
    out[name] = summary;
    if (!wanted.empty() && !pngDir.empty()) {
      doc::DrawingSetSpec spec;
      spec.purpose = doc::drawingChoices(modeler.document()).drawingSetPurpose;
      const auto set = doc::drawingSet(modeler.document(), spec);
      if (!set) continue;
      for (std::size_t i = 0; i < set->sheets.size(); ++i) {
        bool hit = false;
        for (const std::string& w : wanted) hit = hit || set->names[i].find(w) != std::string::npos || set->numbers[i] == w;
        if (!hit) continue;
        const draw::Sheet& sheet = set->sheets[i];
        const int width = 4200;
        const int height = static_cast<int>(width * sheet.paperHeight / sheet.paperWidth);
        QImage image(width, height, QImage::Format_RGB32);
        image.fill(Qt::white);
        {
          QPainter painter(&image);
          painter.setRenderHint(QPainter::Antialiasing);
          app::renderSheet(painter, sheet, QRectF(0, 0, width, height));
        }
        const std::string file = pngDir + "/" + name + "_" + set->numbers[i] + ".png";
        image.save(QString::fromStdString(file));
        std::cout << "  " << file << " " << set->names[i] << "\n";
      }
    }
  }
  if (const char* file = std::getenv("SBR_DRAW4_OUT")) {
    std::ofstream o(file);
    o << out.dump(1);
  }
  return 0;
}
