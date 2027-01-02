// Lane fuzz1 (docs/lanes/fuzz1.md): commands one after another. After each: a refused command left the model byte for byte as
// it was, an accepted one is undone and redone to the same bytes, and the saved file opens as the same file
// (tools/fuzz/Sequence.h). First what the long runs found, each in its fewest steps, then a short run of its own.
#include <gtest/gtest.h>

#include <filesystem>
#include <random>
#include <string>
#include <vector>

#include <BRepPrimAPI_MakeBox.hxx>
#include <Standard_Failure.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "../tools/fuzz/Sequence.h"
#include "../tools/fuzz/Symbols.h"
#include "sbr/KernelError.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/geom/ShapeIO.h"

namespace {
using nlohmann::json;
using Sequence = sbr::fuzz::Run;  // (testing::Test has a Run of its own)
using sbr::fuzz::Step;

const std::string kFuzz = std::string(SBR_SOURCE_DIR) + "/tools/fuzz/";

std::string folder(const std::string& name) {
  const auto place = std::filesystem::temp_directory_path() / ("sbr_fuzz1_" + name);
  std::filesystem::remove_all(place);
  std::filesystem::create_directories(place);
  return place.u8string();
}

std::string all(const std::vector<sbr::fuzz::Find>& finds) {
  std::string out;
  for (const auto& f : finds) out += sbr::fuzz::findLine(f) + "\n";
  return out;
}

std::string smallHouse() {  // the small house of tools/fuzz/small_house.jsonl, saved
  static const std::string path = [] {
    const std::string place = folder("house_" + std::to_string(std::random_device{}()));
    Sequence run(place);
    for (const Step& s : sbr::fuzz::readSteps(kFuzz + "small_house.jsonl")) EXPECT_TRUE(run.take(s) || s.command == "make_ceilings") << s.command << ": " << run.lastAnswer();
    EXPECT_EQ(all(run.finds()), "");
    const std::string file = place + "/house.sbr";
    EXPECT_TRUE(run.modeler().save(file).ok());
    return file;
  }();
  return path;
}

// The steps on the small house (or the empty model), so many of them accepted, with nothing found.
void clean(const std::string& name, bool house, const std::vector<Step>& steps, int accepted, bool finish = false) {
  Sequence run(folder(name));
  if (house) ASSERT_TRUE(run.open(smallHouse()).ok());
  std::string refused;
  for (const Step& s : steps)
    if (!run.take(s)) refused += s.command + ": " + run.lastAnswer() + "\n";
  EXPECT_EQ(run.accepted(), accepted) << refused;
  if (finish) run.finish(false);
  EXPECT_EQ(all(run.finds()), "");
}
}  // namespace

// The face beside a new one took the kernel's curves (its file longer each time, not taken back by undo).
TEST(Fuzz1, AFaceBesideANewOneStaysAsItWas) {
  clean("beside", true, {{"create_box", {{"origin", {5000, 4000, 0}}, {"width", 1000000}, {"depth", 600}, {"height", 900}}},
                         {"create_box", {{"origin", {4999, 4000, 0}}, {"width", 600}, {"depth", 600}, {"height", 900}}},
                         {"create_polygon", {{"points", {{6000, -3000, 0}, {6000, 6000, 0}, {-2000, 6000, 0}}}}}},
        3);
}

// What is made from a shape (turned, lofted, hollowed) wrote its curves and tolerances into it.
TEST(Fuzz1, TheShapeSomethingIsMadeFromStaysAsItWas) {
  const json square = {{0, 0, 0}, {300, 0, 0}, {300, 300, 0}, {0, 300, 0}}, over = {{0, 0, 900}, {200, 0, 900}, {200, 200, 900}, {0, 200, 900}};
  clean("made_from", false, {{"create_polygon", {{"points", square}}},
                             {"create_polygon", {{"points", over}}},
                             {"loft", {{"ids", {"@Face:0", "@Face:1"}}, {"solid", true}}},
                             {"revolve", {{"id", "@Face:0"}, {"axis_origin", {-500, 0, 0}}, {"axis_direction", {0, 1, 0}}, {"angle", 90}}},
                             {"create_box", {{"origin", {5000, 0, 0}}, {"width", 600}, {"depth", 600}, {"height", 900}}},
                             {"shell", {{"id", "@Solid:2"}, {"thickness", 400}, {"open", json::array({{{"normal", {0, 0, 1}}}})}}}},  // (refused: too thick)
        5);
}

// A part the kernel left marked "free" (after a hollowing), or marked as looked over: another file once opened and saved again.
TEST(Fuzz1, TheKernelsMarksAreNotInTheFile) {
  const TopoDS_Shape box = BRepPrimAPI_MakeBox(600, 600, 900).Shape();
  const std::string text = sbr::geom::shapeToBRepString(box);
  for (TopExp_Explorer f(box, TopAbs_FACE); f.More(); f.Next()) {
    TopoDS_Shape face = f.Current();
    face.Free(true);
    face.Checked(true);
  }
  EXPECT_EQ(sbr::geom::shapeToBRepString(box), text);
  const auto back = sbr::geom::shapeFromBRepString(text);
  ASSERT_TRUE(back);
  EXPECT_EQ(sbr::geom::shapeToBRepString(back.value()), text);
}

// A material or a component taken out of the list came back at its end.
TEST(Fuzz1, WhatIsDeletedComesBackToItsPlaceInTheList) {
  clean("place", false, {{"create_material", {{"name", "一"}, {"color", {0.1, 0.2, 0.3}}}},
                         {"create_material", {{"name", "二"}, {"color", {0.4, 0.5, 0.6}}}},
                         {"delete_material", {{"material", "@material:0"}}}},
        3);
  sbr::doc::Modeler m;
  sbr::doc::ComponentDefinition a, b;
  a.id = a.name = "a";
  b.id = b.name = "b";
  m.document().putDefinition(a);
  m.document().putDefinition(b);
  const std::string before = sbr::doc::serializeDocument(m.document());
  sbr::doc::Command remove{"Remove", {}, {{"a", a, std::nullopt}}, {}, std::nullopt};
  m.history().execute(remove);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(sbr::doc::serializeDocument(m.document()), before);
}

// Two corners at one place: refused with which ones, no word of the kernel's; the first point again at the end closes the outline.
TEST(Fuzz1, ASiteWithOnePointTwiceIsRefusedByItsCorners) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api(m);
  const auto site = [&](const json& points) {
    return json::parse(api.execute(json{{"command", "set_site_boundary"}, {"args", {{"points", points}, {"source", "測量図"}}}}.dump()));
  };
  const json twice = site({{0, 0}, {9000, 0}, {9000, 0}, {9000, 8000}, {0, 8000}});
  EXPECT_FALSE(twice.value("ok", true));
  EXPECT_NE(twice.value("error", "").find("敷地の輪郭の 2 番目と 3 番目の点が同じ位置です"), std::string::npos) << twice.dump();
  const json ends = site({{0, 0}, {9000, 0}, {9000, 8000}, {0, 0}, {0, 0}});
  EXPECT_FALSE(ends.value("ok", true));
  EXPECT_NE(ends.value("error", "").find("4 番目と 1 番目"), std::string::npos) << ends.dump();
  EXPECT_TRUE(m.document().objects().empty());
  EXPECT_FALSE(m.history().canUndo());
  EXPECT_TRUE(site({{0, 0}, {9000, 0}, {9000, 8000}, {0, 8000}, {0, 0}}).value("ok", false));
}

// The answer to two edges that cannot be spanned gave a name of the kernel's inside.
TEST(Fuzz1, TheKernelsNamesAreNotInTheAnswer) {
  EXPECT_EQ(sbr::kernelMessage(Standard_Failure("gp_Dir() - input vector has zero norm")), "two points at the same place, or a direction without a length");
  EXPECT_EQ(sbr::kernelMessage(Standard_Failure("BRep_Tool::Curve(): no such curve")), "no such curve");
  EXPECT_EQ(sbr::kernelMessage(Standard_Failure("There are no suitable edges for chamfer or fillet")), "There are no suitable edges for chamfer or fillet");
  EXPECT_EQ(sbr::kernelMessage(Standard_Failure("")), "this shape could not be worked out");
}

// Walls fitted again to the same roof: nothing changes, so no step is left and what was undone can still be redone.
TEST(Fuzz1, ACommandThatChangesNothingLeavesNoStep) {
  Sequence run(folder("nothing"));
  ASSERT_TRUE(run.open(smallHouse()).ok());
  // (The first one after a file was opened moves the last digit of the walls' volumes, read back from the text.)
  ASSERT_TRUE(run.take({"fit_walls_to_roof", {{"roof", "@roof:0"}}})) << run.lastAnswer();
  ASSERT_TRUE(run.take({"create_box", {{"origin", {9000, 0, 0}}, {"width", 600}, {"depth", 600}, {"height", 900}}})) << run.lastAnswer();
  ASSERT_TRUE(run.take({"undo", json::object()}));
  auto& history = run.modeler().history();
  const auto steps = history.undoCount();
  EXPECT_TRUE(run.take({"fit_walls_to_roof", {{"roof", "@roof:0"}}})) << run.lastAnswer();
  EXPECT_EQ(history.undoCount(), steps);
  EXPECT_TRUE(history.canRedo());
  EXPECT_EQ(all(run.finds()), "");
}

// The short run: the same steps each time. The long ones: tools/fuzz/run_seq.py.
TEST(Fuzz1, ShortRunOnTheSmallHouse) {
  const auto corpus = sbr::fuzz::readSteps(kFuzz + "corpus.jsonl");
  ASSERT_GT(corpus.size(), 100u);
  for (unsigned n = 1; n <= 4; ++n) {
    Sequence run(folder("short_house"));
    ASSERT_TRUE(run.open(smallHouse()).ok());
    run.setSaveEvery(5);
    sbr::fuzz::Chooser chooser(n, corpus);
    std::string steps;  // those that found something, to try again by hand
    for (int i = 0; i < 40; ++i) {
      const Step step = chooser.next();
      const std::size_t before = run.finds().size();
      run.take(step);
      if (run.finds().size() != before) steps += step.command + " " + step.args.dump() + "\n";
    }
    run.finish(false);
    EXPECT_EQ(all(run.finds()), "") << "run " << n << "\n" << steps;
    EXPECT_GT(run.accepted(), 5) << "run " << n;
  }
}

TEST(Fuzz1, ShortRunOnTheEmptyModel) {
  const auto corpus = sbr::fuzz::readSteps(kFuzz + "corpus.jsonl");
  for (unsigned n = 101; n <= 106; ++n) {
    Sequence run(folder("short_empty"));
    sbr::fuzz::Chooser chooser(n, corpus);
    std::string steps;  // those that found something, to try again by hand
    for (int i = 0; i < 50; ++i) {
      const Step step = chooser.next();
      const std::size_t before = run.finds().size();
      run.take(step);
      if (run.finds().size() != before) steps += step.command + " " + step.args.dump() + "\n";
    }
    run.finish(false);
    EXPECT_EQ(all(run.finds()), "") << "run " << n << "\n" << steps;
  }
}

// A command that recorded steps before it failed leaves the model, the undo steps and the steps to redo as they were.
TEST(Fuzz1, WhatARefusedCommandDidIsTakenBack) {
  const auto at = [](double z) {
    auto plane = sbr::geom::SketchPlane::ground();
    plane.origin = gp_Pnt(0, 0, z);
    return plane;
  };
  sbr::doc::Modeler m;
  auto& history = m.history();
  const auto text = [&] { return sbr::doc::serializeDocument(m.document()); };
  ASSERT_TRUE(m.createRectangle(at(0), 1000, 500));
  ASSERT_TRUE(m.createRectangle(at(5000), 300, 200));
  const std::string two = text();
  ASSERT_TRUE(m.undo());
  const std::string one = text();
  const auto revision = history.revision();

  history.beginTrial();
  ASSERT_TRUE(m.createRectangle(at(7000), 100, 100));
  ASSERT_TRUE(m.createRectangle(at(8000), 100, 100));
  m.document().settings().hiddenTags.insert("a tag");
  history.endTrial(false);
  EXPECT_EQ(text(), one);
  EXPECT_EQ(history.undoCount(), 1u);
  EXPECT_EQ(history.revision(), revision);
  ASSERT_TRUE(m.redo());
  EXPECT_EQ(text(), two);

  // Merged into the step before: that step is as it was.
  history.beginTrial();
  history.beginAmend();
  ASSERT_TRUE(m.createRectangle(at(9000), 100, 100));
  history.endAmend();
  history.endTrial(false);
  EXPECT_EQ(text(), two);
  EXPECT_EQ(history.undoCount(), 2u);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(text(), one);

  // Accepted: as without a trial.
  history.beginTrial();
  ASSERT_TRUE(m.createRectangle(at(9000), 100, 100));
  history.endTrial(true);
  EXPECT_FALSE(history.canRedo());
  EXPECT_EQ(history.undoCount(), 2u);
}
