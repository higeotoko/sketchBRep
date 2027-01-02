#pragma once
// Lane bwspeed (docs/lanes/bwspeed.md): the answers of the structure check's heavy shape questions (is a point in a
// member, what two members share, how much of a member's foot a support's top covers), kept by what they are asked of
// - the shapes' exact content (their bytes in OCCT's binary form, no mesh) and placement, and the exact numbers - so a
// check after an edit asks OCCT again only for what changed. add_bearing_wall checks the structure before and after on a
// frame made again: most members come back the same, and their answers are the same answers.
//
// Exact by construction: a key holds every input of the question (the shape's bytes interned to an id, the placement's
// numbers, the point's and tolerance's bits); a different input is a different key. Nothing is rounded, nothing near is
// taken for the same. Off (setEnabled(false), or SBR_CHECK_MEMO=0), every question is worked out as before.
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <Bnd_OBB.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>

namespace sbr::construction::checkmemo {
bool enabled();
void setEnabled(bool on);  // tests: compare with the check worked out in full
void clear();              // forget every answer (and the shapes' ids)
struct Counts {
  long long asked = 0, kept = 0;  // questions asked of the memo, of those answered from it
  long long shapesWritten = 0;    // shapes written to bytes for their key (new TShapes)
  double writeMs = 0;             // the time it took
};
Counts counts();

// One check (check_frame, the supports): the shapes' bytes are read again in each, so a shape changed in place between two
// checks is never taken by its address for what it was. Nested ones are one pass; the outermost starts it.
class Pass {
 public:
  Pass();
  ~Pass();
  Pass(const Pass&) = delete;
  Pass& operator=(const Pass&) = delete;
};

// The key of a shape: its content's id (the same bytes, the same id: interned) and its placement's numbers; empty for a
// null shape.
std::string shapeKey(const TopoDS_Shape& shape);
// The bits of numbers, for a key.
std::string bits(std::initializer_list<double> values);

// A yes / no answer kept under `table` and `key` (made of shapeKey and bits); `make` works it out when not kept.
bool remember(const char* table, const std::string& key, const std::function<bool()>& make);
// A number.
double remember(const char* table, const std::string& key, const std::function<double()>& make);
// What two solids share: its volume, its vertices and their box; failed when OCCT could not work it out.
struct Shared {
  bool failed = false;
  double volume = 0;
  std::vector<gp_Pnt> points;
  Bnd_Box box;
  bool clipped = false;  // COM-01: worked out by clipping two convex solids (not the Boolean)
  double extra = 0;      // another number of the same question (supports: the part over a 人通口)
};
Shared remember(const char* table, const std::string& key, const std::function<Shared()>& make);
// An oriented box.
Bnd_OBB remember(const char* table, const std::string& key, const std::function<Bnd_OBB()>& make);
}  // namespace sbr::construction::checkmemo
