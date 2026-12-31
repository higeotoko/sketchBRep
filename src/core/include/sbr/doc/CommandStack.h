#pragma once
// Undo/redo built on object snapshots.
//
// A command records the before/after state of each object it touches. Shapes
// are reference counted by OCCT, so snapshots are cheap and undo restores the
// exact previous B-rep rather than re-running modelling operations.

#include <optional>
#include <string>
#include <functional>
#include <vector>

#include "sbr/doc/Document.h"

namespace sbr::doc {

struct ObjectDelta {
  ObjectId id;
  std::optional<Object> before;  // nullopt: object did not exist
  std::optional<Object> after;   // nullopt: object is removed
  std::optional<std::size_t> indexBefore;
};

struct DefinitionDelta {
  std::string id;
  std::optional<ComponentDefinition> before;
  std::optional<ComponentDefinition> after;
  std::optional<std::size_t> indexBefore = std::nullopt;  // set by the stack: where undo puts it back
};

struct MaterialDelta {
  std::string id;
  std::optional<Material> before;
  std::optional<Material> after;
  std::optional<std::size_t> indexBefore = std::nullopt;
};

struct SettingsDelta {
  PersistentSettings before;
  PersistentSettings after;
};

struct Command {
  std::string name;
  std::vector<ObjectDelta> deltas;
  // Applied before object deltas on execute/redo and after them on undo, so
  // instances never refer to a missing definition.
  std::vector<DefinitionDelta> definitionDeltas;
  // Library edits; applied first (objects never refer to a missing
  // material) and undone last.
  std::vector<MaterialDelta> materialDeltas;
  // Tag visibility, sections, scenes (review A: part of the undo step and
  // of atomic rollback like geometry).
  std::optional<SettingsDelta> settings;
};

class CommandStack {
 public:
  explicit CommandStack(Document& document, std::size_t limit = 500)
      : document_(document), limit_(limit) {}

  // Applies the command's "after" states and records it. Inside a group the
  // command is merged into the group's single undo step.
  void execute(Command command);

  // Groups subsequent commands into one undo step (e.g. an AI batch).
  // Nested calls are counted; the outermost endGroup() records the step.
  // Persistent settings changed in between (also directly, e.g. a saved
  // scene) become part of that step, and abortGroup() restores them.
  void beginGroup(const std::string& name);
  void endGroup();
  // Reverts everything executed since the innermost open beginGroup() and closes that one. Lane codereview3: it took back the
  // outermost group whole, so an edit that went on without an inner one that failed (a line drawn over a locked face, a loop
  // that is not planar) lost what the person had just drawn, and the rest ran outside any step.
  void abortGroup();
  // Reverts and closes the groups opened past `depth` (groupDepth() read before beginning one's own); 0: all of them.
  void abortTo(int depth);
  bool inGroup() const { return groupDepth_ > 0; }
  int groupDepth() const { return groupDepth_; }
  // Whether the open group (all its levels) has changed anything so far; false outside one.
  bool groupChanged() const;
  // Object changes gathered so far by the open group (0 outside one): the
  // part of a step's budget already spent by earlier commands of it.
  std::size_t groupObjectChanges() const { return group_ ? group_->deltas.size() : 0; }
  // Lane mcpgap1: all it has gathered (objects, definitions, materials), to tell whether one command of it did anything.
  std::size_t groupChanges() const {
    return group_ ? group_->deltas.size() + group_->definitionDeltas.size() + group_->materialDeltas.size() : 0;
  }
  // While amending, the next recorded step (a command, or a whole group)
  // is merged into the most recent undo step instead of becoming its own:
  // revising what was just done ("type right after to change it") stays
  // one undo step. Each object keeps its state from before the original
  // step and gets the newest one after.
  void beginAmend() { amending_ = true; }
  void endAmend() { amending_ = false; }
  bool amending() const { return amending_; }
  // Called with each step just recorded (not on undo / redo), e.g. to bring along what follows it
  // into the same step by amending (docs/142).
  void setOnRecorded(std::function<void(const Command&)> f) { onRecorded_ = std::move(f); }
  // Lane fuzz1 (docs/lanes/fuzz1.md): one command of an agent, which may record several steps before it fails. Refused
  // (`keep` false), everything since beginTrial() is as it was: the document, the undo steps and the steps to redo.
  // Not inside a group, and not nested.
  void beginTrial();
  void endTrial(bool keep);
  bool inTrial() const { return trial_.has_value(); }
  bool undo();
  bool redo();
  void clear();
  // Lane fuzz2: an empty history for a copy of a model that is at `revision` (what was previewed there is still what is here).
  void startAt(long long revision);

  bool canUndo() const { return !undo_.empty(); }
  bool canRedo() const { return !redo_.empty(); }
  std::string undoName() const { return canUndo() ? undo_.back().name : std::string(); }
  std::string redoName() const { return canRedo() ? redo_.back().name : std::string(); }
  std::size_t undoCount() const { return undo_.size(); }
  // The most recent undo step (e.g. what a batch just committed).
  const Command* lastCommand() const { return undo_.empty() ? nullptr : &undo_.back(); }

  // Modification tracking for "unsaved changes" prompts.
  // Lane fuzz2: inside a group that has changed something, revision_ is still that of the model before it: no step is the saved one.
  void markClean() { cleanMarker_ = groupChanged() ? -1 : revision_; }
  // For edits kept outside the undo history (e.g. saved scenes).
  void markDirty() { cleanMarker_ = -1; }
  bool isClean() const { return cleanMarker_ == revision_; }
  // Changes with every executed, undone or redone command.
  long long revision() const { return revision_; }

 private:
  void applyAfter(Command& command);
  void applyBefore(const Command& command);
  // Records an applied command: new undo step, or merged while amending; then tells onRecorded_.
  void record(Command command);
  void recordStep(Command command);

  Document& document_;
  std::size_t limit_;
  std::vector<Command> undo_;
  std::vector<Command> redo_;
  long long revision_ = 0;
  long long baseRevision_ = 0;  // lane fuzz2: of the model with every step undone (the last one dropped at the limit)
  long long cleanMarker_ = 0;
  long long nextRevision_ = 1;
  std::vector<long long> undoRevisions_;
  std::vector<long long> redoRevisions_;
  struct Trial {
    std::size_t steps = 0;                  // recorded since
    std::vector<Command> redo;              // as they were, once a step dropped them
    std::vector<long long> redoRevisions;
    bool redoTaken = false;
    std::optional<Command> amended;         // the step before, as it was when one since was merged into it
    long long amendedRevision = 0;
    std::vector<Command> dropped;           // the oldest steps, past the limit
    std::vector<long long> droppedRevisions;
    long long revision = 0;
    long long baseRevision = 0;
    PersistentSettings settings;            // also what was set without a step
  };
  std::optional<Trial> trial_;
  int groupDepth_ = 0;
  bool amending_ = false;
  std::function<void(const Command&)> onRecorded_;
  std::string groupName_;
  std::optional<Command> group_;
  static void compress(Command& command);
  // What was there at each open beginGroup(), the outermost first (one per depth).
  struct GroupLevel {
    std::size_t deltas = 0, definitionDeltas = 0, materialDeltas = 0;  // of group_
    PersistentSettings settings;
  };
  std::vector<GroupLevel> levels_;
};

}  // namespace sbr::doc
