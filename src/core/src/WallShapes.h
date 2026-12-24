#pragma once
// Lane perf6 (docs/lanes/perf6.md): the shapes of the walls of one edit (Modeler.cpp batchedWalls), made side by side.
//
// Each wall's shape is made of its recipe alone (doc::regenerate), so the walls of a batch do not wait for one another:
// what comes out does not depend on how many threads there are, or on which of them made which wall. Walls whose recipes
// hold one and the same operand (a wall copied, its openings with it) are made on one thread, one after the other: the
// kernel is never given one shape on two threads.
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>

#include "sbr/doc/Object.h"
#include "sbr/doc/Recipe.h"

namespace sbr::doc::wallshapes {

// The walls remade (rebuild()), in place; false as soon as one of them cannot be made or has no solid (the others are then
// as they come: the caller starts over). This thread makes walls too, with its own progress indicator as before (geom::
// setProgressIndicator); stopped there by the user, the other threads stop as well.
bool rebuildAll(const std::vector<Object*>& walls, const RegenContext& context);

// What a move would make, shown while it is being moved (Modeler::followPreview), is what the move makes when it is let go:
// inside a Trial the walls made are kept, by every bit of the recipe they were made of (contentOf), and a rebuildAll after
// it takes those whose recipe is the same, bit by bit. Kept for the last trial alone; a shape is given to one wall only (no
// two objects get one shape). A recipe a bit apart is another one: nothing old can be given.
class Trial {
 public:
  Trial();
  ~Trial();
  Trial(const Trial&) = delete;
  Trial& operator=(const Trial&) = delete;
};
// One wall remade (rebuild()), stage after stage of an edit whose walls cannot be made once at its end (batchedWalls): kept
// and taken the same way.
Status rebuildOne(Object& wall, const RegenContext& context);
// The recipe as bytes, every number as it is; empty: one with parts this does not write (never kept).
std::string contentOf(const Recipe& recipe);
// Of the walls made by rebuildAll and rebuildOne so far: how many were taken from the last trial (for the tests), and forgetting it.
long long taken();
void forgetTrial();

// How many threads at most (default: the machine's cores, 8 at most; SBR_WALL_THREADS). 1: one after the other.
void setThreads(int threads);
int threads();

}  // namespace sbr::doc::wallshapes
