// Lane guispeed2 (docs/lanes/guispeed2.md): what is worked out once and kept, or by several threads, is what it was: the same file
// byte for byte, the same answers, never those of a model that has changed since.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>

#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>

#include "sbr/ConstructionWall.h"
#include "sbr/Counted.h"
#include "sbr/FrameBraces.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/UndrawnWalls.h"
#include "sbr/geom/ShapeIO.h"

using namespace sbr;
using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {
std::string example(const char* letter) { return std::string(SBR_SOURCE_DIR) + "/examples/example_" + letter + ".sbr"; }
std::uint64_t counted(const char* name) { return Counted::times(name); }
std::string told(const std::vector<construction::FrameBrace>& braces) {
  std::ostringstream out;
  out.precision(17);
  for (const auto& b : braces) {
    out << b.id << b.name << b.evaluable << b.alongX << " " << b.zMin << " " << b.zMax;
    for (const auto* p : {&b.a, &b.b}) out << " " << p->X() << " " << p->Y() << " " << p->Z();
    for (const auto* e : {&b.low, &b.high}) {
      for (const auto& id : e->posts) out << " p" << id;
      for (const auto& id : e->horizontals) out << " h" << id;
    }
    out << "\n";
  }
  return out.str();
}
std::string told(const doc::RoofsRead& roofs) {
  std::ostringstream out;
  out.precision(17);
  for (const auto& r : roofs.fitted) out << r.id << r.name << " " << r.bearing << " " << r.planes.size() << "\n";
  for (const auto& u : roofs.unread) out << u.name << u.box.z0 << "\n";
  return out.str();
}
}  // namespace

// The shapes' texts and volumes are written by several threads: each at its own place, as one after the other writes it.
TEST(GuiSpeed2, TheFileIsTheSameByteForByte) {
  for (const char* letter : {"h", "k"}) {
    doc::Modeler m;
    const auto read = m.load(example(letter), nullptr, false);
    ASSERT_TRUE(read) << read.message();
    const std::string first = doc::serializeDocument(m.document());
    for (int i = 0; i < 2; ++i) ASSERT_TRUE(doc::serializeDocument(m.document()) == first) << letter;
    {
      const doc::FilesAlone alone;  // as the automatic save writes it
      ASSERT_TRUE(doc::serializeDocument(m.document()) == first) << letter;
    }
    // Every shape as a single thread writes it, in the order the objects ask for them.
    const json file = json::parse(first);
    std::size_t next = 0;
    std::set<std::pair<const void*, int>> seen;
    const auto look = [&](const std::vector<doc::Object>& objects) {
      for (const doc::Object& o : objects) {
        if (o.shape.IsNull() || !o.shape.Location().IsIdentity()) continue;
        if (!seen.insert({o.shape.TShape().get(), static_cast<int>(o.shape.Orientation())}).second) continue;
        ASSERT_LT(next, file.at("shapes").size());
        const json& entry = file.at("shapes").at(next++);
        ASSERT_TRUE(entry.at("brep").get<std::string>() == geom::shapeToBRepString(o.shape)) << o.name;
      }
    };
    for (const auto& d : m.document().definitions()) look(d.objects);
    look(m.document().objects());
    EXPECT_EQ(next, file.at("shapes").size());
    EXPECT_GT(next, 50u);
  }
}

// A shape of the file that is broken is told as it was told when it was read alone.
TEST(GuiSpeed2, ABrokenShapeIsStillTold) {
  doc::Modeler m;
  ASSERT_TRUE(m.load(example("k"), nullptr, false));
  json file = json::parse(doc::serializeDocument(m.document()));
  json broken = file;
  std::string& text = broken["shapes"][3]["brep"].get_ref<std::string&>();
  text.resize(text.size() / 2);
  doc::Document out;
  std::vector<std::string> warnings;
  ASSERT_TRUE(doc::deserializeDocument(broken.dump(), out, &warnings, false));  // (made again from its recipe, and said)
  ASSERT_FALSE(warnings.empty());
  for (const std::string& w : warnings) EXPECT_NE(w.find("the shape data is cut off or broken); regenerated from recipe"), std::string::npos) << w;
  broken = file;
  broken["shapes"][3].erase("brep");
  EXPECT_FALSE(doc::deserializeDocument(broken.dump(), out, &warnings, false));
  broken = file;
  broken["shapes"][3] = 5;
  EXPECT_FALSE(doc::deserializeDocument(broken.dump(), out, &warnings, false));
  // One nothing uses does not matter.
  broken = file;
  broken["shapes"].push_back({{"brep", "nothing"}, {"volume", 0}});
  EXPECT_TRUE(doc::deserializeDocument(broken.dump(), out, &warnings, false));
}

// Once per model: the walls under the roofs, the braces; worked out again when the model is another.
TEST(GuiSpeed2, TheWallQuantityReadsTheModelOnce) {
  doc::Modeler m;
  ASSERT_TRUE(m.load(example("h"), nullptr, false));
  const auto check = [&] {
    const auto r = construction::checkWallQuantity(m.document());
    return r ? *r : r.error();
  };
  const auto walls = counted("undrawn walls"), braces = counted("frame braces");
  const std::string first = check();
  EXPECT_EQ(counted("undrawn walls"), walls + 1);
  const auto asked = counted("frame braces");
  EXPECT_GT(asked, braces);
  EXPECT_LE(asked, braces + 2);  // the whole model's, and the chosen frame's
  EXPECT_EQ(check(), first);
  construction::checkWallQuantity(m.document(), R"({"inputs":)" + construction::normalizeWallInputs(m.document().settings().wallCalculation) + "}");
  EXPECT_EQ(counted("undrawn walls"), walls + 1);
  EXPECT_EQ(counted("frame braces"), asked);

  // A brace moved, undone, done again, deleted: never the braces, the roofs or the answer of before.
  std::string brace, roof;
  for (const auto& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end()) continue;
    if (k->second == "brace" && brace.empty()) brace = o.id;
    if (k->second == "roof" && roof.empty()) roof = o.id;
  }
  ASSERT_FALSE(brace.empty());
  ASSERT_FALSE(roof.empty());
  const auto right = [&](const char* when) {
    const doc::Document afresh(m.document());  // (a copy keeps nothing)
    EXPECT_EQ(told(construction::frameBraces(m.document())), told(construction::frameBraces(afresh))) << when;
    EXPECT_EQ(told(doc::UndrawnWalls(m.document()).roofs()), told(doc::roofsRead(afresh))) << when;
    const auto r = construction::checkWallQuantity(afresh);
    EXPECT_EQ(check(), r ? *r : r.error()) << when;
  };
  const std::string before = told(construction::frameBraces(m.document()));
  ASSERT_TRUE(m.move({brace}, gp_Vec(0, 0, 35)));
  EXPECT_NE(told(construction::frameBraces(m.document())), before);
  right("moved");
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(told(construction::frameBraces(m.document())), before);
  EXPECT_EQ(check(), first);
  right("undone");
  ASSERT_TRUE(m.redo());
  right("done again");
  ASSERT_TRUE(m.undo());
  const std::string roofs = told(doc::UndrawnWalls(m.document()).roofs());
  ASSERT_TRUE(m.remove({roof}));
  EXPECT_NE(told(doc::UndrawnWalls(m.document()).roofs()), roofs);
  right("a roof deleted");
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(told(doc::UndrawnWalls(m.document()).roofs()), roofs);
}
