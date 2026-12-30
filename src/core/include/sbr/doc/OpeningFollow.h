#pragma once
// Lane guide2 (docs/lanes/guide2.md, 3 回目): an opening moved, resized, added or removed takes the frame round it along: the
// columns at its sides, its まぐさ and 窓台, the studs it cuts, and the fittings at those columns' ends. Nothing else of the
// frame changes and nothing is generated again, so what was set by hand (a section, a material, a joint) stays.
//
// A column that something else rests on is not moved: a through column, one where walls meet, one at the end of a brace or a
// bearing wall, one under a beam's end or an upper column. It is told, with what can be done instead. The opening itself is
// never held back (docs/90 B-08). The plan is made from the document alone, so that a drag can show it; Modeler applies it in
// the edit's own undo step.

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

#include "sbr/doc/Modeler.h"

namespace sbr::doc {

struct FollowChange {
  enum class What { Moved, Added, Removed };
  What what = What::Moved;
  ObjectId id;        // the part (of an added one: the part it is made like)
  std::string kind;   // column / lintel / window_sill / stud / hardware
  std::string label;  // in words: 柱、まぐさ …
  std::string key;    // its frame key after the edit
  std::string wasKey;
  gp_Pnt from, to;    // its ends as they will be (world, its centre line)
  gp_Vec atStart, atEnd;  // how far each end goes (moved)
  double along = 0.0, width = 0.0, depth = 0.0;  // how far along the wall it goes; its size along and across the wall
  bool byHand = false;  // changed by hand before: it stays so
  std::string note;     // attributes: why it is there
};
struct FollowStay {
  ObjectId id;
  std::string label, place;
  std::vector<std::string> reasons;
  bool inTheWay = false;  // it stands in the opening now
  std::string done;       // what was done instead
};
struct FollowPlan {
  std::vector<FollowChange> changes;
  std::vector<FollowStay> stays;
  std::vector<std::string> notes;      // 要確認 in words
  std::vector<std::string> proposals;  // in words
  std::optional<double> moveBy;        // along the wall, from where the opening is now: the nearest clear place
  std::optional<double> widthTo;       // the width that clears it
  std::string opening;                 // the id of the opening moveBy / widthTo are of
  bool empty() const { return changes.empty() && stays.empty() && notes.empty(); }
};

// The frame along one wall, read once (a drag asks for many places).
class OpeningFollow {
 public:
  OpeningFollow(const Document& document, const ObjectId& host);
  ~OpeningFollow();
  OpeningFollow(OpeningFollow&&) noexcept;
  // False: no frame part stands in this wall.
  bool any() const;
  FollowPlan plan(const std::vector<Modeler::OpeningInfo>& before, const std::vector<Modeler::OpeningInfo>& after) const;

 private:
  struct Line;
  std::unique_ptr<Line> line_;
};

// The command that does it, with the generated frame's own record kept in step (null: nothing to do).
std::optional<Command> followCommand(const Document& document, const ObjectId& host, const FollowPlan& plan,
                                     const std::vector<Modeler::OpeningInfo>& before,
                                     const std::vector<Modeler::OpeningInfo>& after);

// The plan as an answer ({moved, added, removed, stays, proposals, notes}) and in one or two sentences for the screen.
std::string followJson(const FollowPlan& plan);
std::string followWords(const FollowPlan& plan);

}  // namespace sbr::doc
