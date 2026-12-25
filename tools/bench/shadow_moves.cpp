// Whether a wall let go after its shadow was shown (Modeler::followPreview, whose walls the move takes: WallShapes.h) makes
// the very model it makes without (docs/lanes/perf6.md).
//
//   sbr_shadow_moves <house.sbr> [...]
//
// Every wall is moved across itself by 10 mm and by 455 mm, with its shadow made before (of another place and of this one) and
// without; every shape of the model is compared, bit by bit. Exit code 1 when one is not the same.
#include <cstdio>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include <BinTools.hxx>
#include <Bnd_Box.hxx>
#include <gp_Trsf.hxx>

#include "../../src/core/src/WallShapes.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;

namespace {
std::size_t shapesOf(const doc::Document& d) {
  std::ostringstream o(std::ios::out | std::ios::binary);
  for (const doc::Object& each : d.objects()) {
    const auto kind = each.attributes.find("kind");
    if (each.shape.IsNull() || kind == each.attributes.end() || (kind->second != "wall" && kind->second != "roof")) continue;
    o << each.name << "\n";
    BinTools::Write(d.worldShape(each), o, Standard_False, Standard_False, BinTools_FormatVersion_CURRENT);
  }
  return std::hash<std::string>()(o.str());
}
}  // namespace

int main(int argc, char** argv) {
  int wrong = 0;
  for (int a = 1; a < argc; ++a) {
    doc::Modeler m;
    if (!m.load(argv[a])) {
      std::printf("%s: not opened\n", argv[a]);
      return 2;
    }
    std::vector<doc::ObjectId> walls;
    for (const doc::Object& o : m.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind != o.attributes.end() && kind->second == "wall") walls.push_back(o.id);
    }
    int moves = 0, differ = 0;
    const long long before = doc::wallshapes::taken();
    for (const doc::ObjectId& id : walls) {
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(*m.document().find(id)).Get(x0, y0, z0, x1, y1, z1);
      for (const double by : {10.0, 455.0}) {
        gp_Trsf delta, elsewhere;
        const gp_Vec across = x1 - x0 >= y1 - y0 ? gp_Vec(0, 1, 0) : gp_Vec(1, 0, 0);
        delta.SetTranslation(across * by);
        elsewhere.SetTranslation(across * (by - 5));
        doc::wallshapes::forgetTrial();
        if (!m.transform({id}, delta, "move")) continue;
        const std::size_t plain = shapesOf(m.document());
        m.undo();
        m.followPreview({id}, elsewhere);
        m.followPreview({id}, delta);
        const bool moved = static_cast<bool>(m.transform({id}, delta, "move"));
        ++moves;
        if (!moved || shapesOf(m.document()) != plain) ++differ;
        if (moved) m.undo();
      }
    }
    std::printf("%s: %d moves, %lld walls taken from the shadow, %d not the same\n", argv[a], moves, doc::wallshapes::taken() - before, differ);
    std::fflush(stdout);
    wrong += differ;
  }
  return wrong ? 1 : 0;
}
