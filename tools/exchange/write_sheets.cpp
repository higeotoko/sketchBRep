// docs/lanes/exchange2.md: every sheet of a model's drawing set as PDF, DXF and JWW under the same name, the whole set as one
// PDF, and what the sheets hold (sheets.json), for check_sheets.py and compare_sheets.py. Not part of the app.
//   QT_QPA_PLATFORM=offscreen sbr_write_sheets <model.sbr> <folder> [all|submit|keep|construction]
#include <QGuiApplication>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

#include "DrawingExport.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  if (argc < 3) return std::fprintf(stderr, "sbr_write_sheets <model.sbr> <folder> [purpose]\n"), 2;
  using namespace sbr;
  namespace fs = std::filesystem;
  doc::Document document;
  const auto check = [](const Status& s) {
    if (!s) std::fprintf(stderr, "%s\n", s.message().c_str()), std::exit(1);
  };
  check(doc::loadDocument(document, argv[1], nullptr, false));
  doc::DrawingSetSpec spec;
  if (argc > 3) spec.purpose = argv[3];
  const auto set = doc::drawingSet(document, spec);
  if (!set) check(Status::failure(set.error()));
  const fs::path folder = fs::u8path(argv[2]);
  fs::create_directories(folder);
  nlohmann::json out = nlohmann::json::array();
  for (std::size_t i = 0; i < set->sheets.size(); ++i) {
    const draw::Sheet& sheet = set->sheets[i];
    const std::string base = (folder / fs::u8path(set->numbers[i])).u8string();
    check(app::writePdf(sheet, QString::fromStdString(base + ".pdf")));
    check(draw::writeDxf(sheet, base + ".dxf"));
    check(draw::writeJww(sheet, base + ".jww"));
    nlohmann::json texts = nlohmann::json::array();
    std::map<std::string, int> kinds;
    const char* names[] = {"line", "arc", "polyline", "text", "fill", "image"};
    for (const draw::Item& item : sheet.items) {
      const char* kind = "?";
      switch (item.kind) {
        case draw::Item::Kind::Line: kind = names[0]; break;
        case draw::Item::Kind::Arc: kind = names[1]; break;
        case draw::Item::Kind::Polyline: kind = names[2]; break;
        case draw::Item::Kind::Text: kind = names[3]; break;
        case draw::Item::Kind::Fill: kind = names[4]; break;
        case draw::Item::Kind::Image: kind = names[5]; break;
      }
      ++kinds[kind];
      if (item.kind == draw::Item::Kind::Text && !item.text.empty())
        texts.push_back({item.text, item.points[0].X() / sheet.scale, item.points[0].Y() / sheet.scale, item.height, item.angle, item.hAlign, item.vAlign});
    }
    out.push_back({{"number", set->numbers[i]}, {"name", set->names[i]}, {"paper", sheet.paper}, {"width", sheet.paperWidth},
                   {"height", sheet.paperHeight}, {"scale", sheet.scale}, {"kinds", kinds}, {"texts", texts}});
  }
  check(app::writePdfPages(set->sheets, QString::fromStdString((folder / "set.pdf").u8string())));
  std::ofstream(folder / "sheets.json", std::ios::binary) << out.dump();
  std::printf("%zu sheets\n", set->sheets.size());
  return 0;
}
