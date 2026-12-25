#include "sbr/doc/CommandStack.h"

#include "sbr/doc/NativeFormat.h"
#include "sbr/geom/ShapeIO.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>
#include <type_traits>
#include <unordered_map>

namespace sbr::doc {

namespace {
void applySettings(Document& document, const PersistentSettings& settings) {
  const auto before = PersistentSettings::of(document.settings());
  if (before == settings) return;
  const bool sectionOnly = before.scenes == settings.scenes && before.hiddenTags == settings.hiddenTags;
  // Lane f6: only the hand work on the drawings' papers (labelPlacements): the model is as it was.
  PersistentSettings butLabels = settings;
  butLabels.labelPlacements = before.labelPlacements;
  // Lane perfdrawings2: and the sheets' scales (sheetScales): read by the drawing set alone, which asks for each
  // drawing at its scale, so the drawings of the sheets whose scale did not change stay (the results kept with the
  // document still see the settings change: KeptState compares them).
  butLabels.sheetScales = before.sheetScales;
  const bool layoutOnly = butLabels == before;
  // Lane permitspeed: only the permit workflow's marks (permitConfirmations): the stages' rows are as they were, and no
  // object looks different (the 3D view does not show its objects again).
  PersistentSettings butMarks = settings;
  butMarks.permitConfirmations = before.permitConfirmations;
  const bool marksOnly = butMarks == before;
  settings.applyTo(document.settings());
  document.settingsChanged(!sectionOnly && !marksOnly, layoutOnly, marksOnly);
}

// One object state to apply: the object as it should be, or removed.
struct ObjectState {
  const ObjectId* id;
  const Object* state;  // nullptr: removed
  std::optional<std::size_t> index;  // where a re-inserted object goes
};

// Applies the states in order, as runs of the same kind (removals,
// insertions, replacements): a step changing thousands of objects
// rebuilds the document's index once per run, not once per object.
void applyStates(Document& document, const std::vector<ObjectState>& states) {
  enum class Kind { Remove, Insert, Replace };
  // Whether each object exists, before and as the states are applied
  // (each object appears once in a step).
  std::unordered_map<ObjectId, bool> exists;
  for (const ObjectState& s : states) exists.emplace(*s.id, document.find(*s.id) != nullptr);
  std::vector<ObjectId> removals;
  std::vector<std::pair<Object, std::optional<std::size_t>>> insertions;
  std::vector<const Object*> replacements;
  auto flush = [&] {
    document.removeMany(removals);
    document.insertMany(std::move(insertions));
    document.replaceMany(replacements);
    removals.clear();
    insertions.clear();
    replacements.clear();
  };
  std::optional<Kind> run;
  for (const ObjectState& s : states) {
    bool& present = exists[*s.id];
    const Kind kind = !s.state ? Kind::Remove : present ? Kind::Replace : Kind::Insert;
    if (run && *run != kind) flush();
    run = kind;
    if (kind == Kind::Remove) {
      if (present) removals.push_back(*s.id);
      present = false;
    } else if (kind == Kind::Insert) {
      insertions.emplace_back(*s.state, s.index);
      present = true;
    } else {
      replacements.push_back(s.state);
    }
  }
  flush();
}

template <class List>
std::optional<std::size_t> placeOf(const List& list, const std::string& id) {
  for (std::size_t i = 0; i < list.size(); ++i)
    if (list[i].id == id) return i;
  return std::nullopt;
}
}  // namespace

void CommandStack::applyAfter(Command& command) {
  for (MaterialDelta& d : command.materialDeltas) {
    d.indexBefore = placeOf(document_.materials(), d.id);
    if (d.after) {
      document_.putMaterial(*d.after);
    } else {
      document_.removeMaterial(d.id);
    }
  }
  for (DefinitionDelta& d : command.definitionDeltas) {
    d.indexBefore = placeOf(document_.definitions(), d.id);
    if (d.after) {
      document_.putDefinition(*d.after);
    } else {
      document_.removeDefinition(d.id);
    }
  }
  std::vector<ObjectState> states;
  states.reserve(command.deltas.size());
  for (const ObjectDelta& d : command.deltas) {
    states.push_back({&d.id, d.after ? &*d.after : nullptr, std::nullopt});
  }
  applyStates(document_, states);
  if (command.settings) applySettings(document_, command.settings->after);
}

void CommandStack::applyBefore(const Command& command) {
  if (command.settings) applySettings(document_, command.settings->before);
  std::vector<ObjectState> states;
  states.reserve(command.deltas.size());
  for (auto it = command.deltas.rbegin(); it != command.deltas.rend(); ++it) {
    states.push_back({&it->id, it->before ? &*it->before : nullptr, it->indexBefore});
  }
  applyStates(document_, states);
  for (auto it = command.definitionDeltas.rbegin(); it != command.definitionDeltas.rend(); ++it) {
    if (it->before) {
      document_.putDefinition(*it->before, it->indexBefore);
    } else {
      document_.removeDefinition(it->id);
    }
  }
  for (auto it = command.materialDeltas.rbegin(); it != command.materialDeltas.rend(); ++it) {
    if (it->before) {
      document_.putMaterial(*it->before, it->indexBefore);
    } else {
      document_.removeMaterial(it->id);
    }
  }
}

namespace {

bool reshaped(const Object* before, const Object& after) {
  return !before || !before->shape.IsSame(after.shape) || before->shape.Orientation() != after.shape.Orientation();
}

// Painted faces follow shape changes, whoever made them (tools, AI,
// batches): each new state finds its faces again (docs/11_materials.md).
// Recorded steps are already consistent, so undo / redo skip this.
void reanchorMaterials(Command& command) {
  for (ObjectDelta& d : command.deltas) {
    if (d.after && !d.after->faceMaterials.empty() && reshaped(d.before ? &*d.before : nullptr, *d.after)) {
      reanchorFaceMaterials(*d.after);
    }
  }
  for (DefinitionDelta& d : command.definitionDeltas) {
    if (!d.after) continue;
    for (Object& o : d.after->objects) {
      if (o.faceMaterials.empty()) continue;
      const Object* before = nullptr;
      if (d.before) {
        for (const Object& b : d.before->objects) {
          if (b.id == o.id) before = &b;
        }
      }
      if (reshaped(before, o)) reanchorFaceMaterials(o);
    }
  }
}

}  // namespace

void CommandStack::execute(Command command) {
  reanchorMaterials(command);
  // A step that changes nothing is not worth an undo (or a new revision).
  if (command.deltas.empty() && command.definitionDeltas.empty() && command.materialDeltas.empty() &&
      !command.settings) {
    return;
  }
  // All of the step or none of it: failing half applied (a listener, out
  // of memory), the step is taken back before the failure goes on, so the
  // document matches the history (an enclosing group can still be aborted).
  auto takeBack = [&] {
    try {
      applyBefore(command);
    } catch (...) {
    }
  };
  if (groupDepth_ > 0) {
    if (!group_) group_ = Command{groupName_, {}, {}, {}, std::nullopt};
    const std::size_t deltas = group_->deltas.size(), definitions = group_->definitionDeltas.size(),
                      materials = group_->materialDeltas.size();
    try {
      applyAfter(command);
      group_->deltas.insert(group_->deltas.end(), command.deltas.begin(), command.deltas.end());
      group_->definitionDeltas.insert(group_->definitionDeltas.end(), command.definitionDeltas.begin(),
                                      command.definitionDeltas.end());
      group_->materialDeltas.insert(group_->materialDeltas.end(), command.materialDeltas.begin(),
                                    command.materialDeltas.end());
    } catch (...) {
      group_->deltas.erase(group_->deltas.begin() + static_cast<std::ptrdiff_t>(deltas), group_->deltas.end());
      group_->definitionDeltas.erase(group_->definitionDeltas.begin() + static_cast<std::ptrdiff_t>(definitions),
                                     group_->definitionDeltas.end());
      group_->materialDeltas.erase(group_->materialDeltas.begin() + static_cast<std::ptrdiff_t>(materials),
                                   group_->materialDeltas.end());
      takeBack();
      throw;
    }
    return;
  }
  try {
    applyAfter(command);
  } catch (...) {
    takeBack();
    throw;
  }
  record(std::move(command));
}

void CommandStack::record(Command command) {
  if (!onRecorded_) {
    recordStep(std::move(command));
    return;
  }
  Command seen = command;  // (what the listener is told about; the step itself may be merged)
  recordStep(std::move(command));
  onRecorded_(seen);
}

void CommandStack::recordStep(Command command) {
  if (trial_ && !trial_->redoTaken) {
    trial_->redo = std::move(redo_);
    trial_->redoRevisions = redoRevisions_;
    trial_->redoTaken = true;
  }
  redo_.clear();
  redoRevisions_.clear();
  revision_ = nextRevision_++;
  if (amending_ && !undo_.empty()) {
    if (trial_ && trial_->steps == 0 && !trial_->amended) {
      trial_->amended = undo_.back();
      trial_->amendedRevision = undoRevisions_.back();
    }
    Command& last = undo_.back();
    // By id (looking each up in the list was quadratic for large steps).
    std::unordered_map<ObjectId, std::size_t> where;
    for (std::size_t i = 0; i < last.deltas.size(); ++i) where.emplace(last.deltas[i].id, i);
    for (ObjectDelta& d : command.deltas) {
      const auto it = where.find(d.id);
      if (it == where.end()) {
        where.emplace(d.id, last.deltas.size());
        last.deltas.push_back(std::move(d));
      } else {
        last.deltas[it->second].after = std::move(d.after);
      }
    }
    // Created and removed again within the step: nothing to restore.
    last.deltas.erase(std::remove_if(last.deltas.begin(), last.deltas.end(),
                                     [](const ObjectDelta& e) { return !e.before && !e.after; }),
                      last.deltas.end());
    for (DefinitionDelta& d : command.definitionDeltas) {
      auto it = std::find_if(last.definitionDeltas.begin(), last.definitionDeltas.end(),
                             [&](const DefinitionDelta& e) { return e.id == d.id; });
      if (it == last.definitionDeltas.end()) {
        last.definitionDeltas.push_back(std::move(d));
      } else {
        it->after = std::move(d.after);
      }
    }
    for (MaterialDelta& d : command.materialDeltas) {
      auto it = std::find_if(last.materialDeltas.begin(), last.materialDeltas.end(),
                             [&](const MaterialDelta& e) { return e.id == d.id; });
      if (it == last.materialDeltas.end()) {
        last.materialDeltas.push_back(std::move(d));
      } else {
        it->after = std::move(d.after);
      }
    }
    if (command.settings) {
      if (last.settings) {
        last.settings->after = command.settings->after;
      } else {
        last.settings = command.settings;
      }
    }
    if (last.deltas.empty() && last.definitionDeltas.empty() && last.materialDeltas.empty() && !last.settings) {
      undo_.pop_back();  // amended back to nothing: no step left to undo
      undoRevisions_.pop_back();
      if (trial_ && trial_->steps > 0) --trial_->steps;
    } else {
      undoRevisions_.back() = revision_;
    }
    return;
  }
  undo_.push_back(std::move(command));
  undoRevisions_.push_back(revision_);
  if (trial_) ++trial_->steps;
  if (undo_.size() > limit_) {
    if (trial_) {
      trial_->dropped.push_back(std::move(undo_.front()));
      trial_->droppedRevisions.push_back(undoRevisions_.front());
    }
    undo_.erase(undo_.begin());
    undoRevisions_.erase(undoRevisions_.begin());
  }
}

void CommandStack::beginGroup(const std::string& name) {
  if (groupDepth_ == 0) {
    groupName_ = name;
    group_.reset();
    levels_.clear();
  }
  GroupLevel level;
  if (group_) {
    level.deltas = group_->deltas.size();
    level.definitionDeltas = group_->definitionDeltas.size();
    level.materialDeltas = group_->materialDeltas.size();
  }
  level.settings = PersistentSettings::of(document_.settings());
  levels_.push_back(std::move(level));
  ++groupDepth_;
}

bool CommandStack::groupChanged() const {
  if (groupDepth_ == 0) return false;
  if (group_ && (!group_->deltas.empty() || !group_->definitionDeltas.empty() || !group_->materialDeltas.empty() || group_->settings)) return true;
  return !levels_.empty() && !(levels_.front().settings == PersistentSettings::of(document_.settings()));
}

void CommandStack::endGroup() {
  if (groupDepth_ == 0) return;
  const PersistentSettings before = std::move(levels_.back().settings);
  levels_.pop_back();
  if (--groupDepth_ > 0) return;
  const PersistentSettings now = PersistentSettings::of(document_.settings());
  if (now != before) {
    if (!group_) group_ = Command{groupName_, {}, {}, {}, std::nullopt};
    group_->settings = SettingsDelta{before, now};
  }
  if (!group_ || (group_->deltas.empty() && group_->definitionDeltas.empty() && group_->materialDeltas.empty() &&
                  !group_->settings)) {
    group_.reset();
    return;
  }
  Command command = std::move(*group_);
  group_.reset();
  // (Recorded even when nothing is left: the user's action stays a step.)
  compress(command);
  // Already applied: record it without applying again.
  record(std::move(command));
}

void CommandStack::compress(Command& command) {
  // One change per object, definition and material: its state before the
  // group's first change and after its last (a batch moving one wall a
  // hundred times kept a hundred wall shapes for one undo). Each stays
  // where its first change was, so undoing in reverse order restores
  // what was there before as before; created and removed again: nothing.
  auto merge = [](auto& list) {
    using Delta = typename std::decay_t<decltype(list)>::value_type;
    std::unordered_map<std::string, std::size_t> first;
    std::vector<Delta> out;
    out.reserve(list.size());
    for (Delta& d : list) {
      const auto [it, fresh] = first.emplace(d.id, out.size());
      if (fresh) {
        out.push_back(std::move(d));
      } else {
        out[it->second].after = std::move(d.after);
      }
    }
    out.erase(std::remove_if(out.begin(), out.end(), [](const Delta& d) { return !d.before && !d.after; }),
              out.end());
    list = std::move(out);
  };
  merge(command.deltas);
  merge(command.definitionDeltas);
  merge(command.materialDeltas);
}

void CommandStack::abortGroup() {
  abortTo(groupDepth_ - 1);
}

void CommandStack::abortTo(int depth) {
  depth = std::max(depth, 0);
  if (groupDepth_ <= depth) return;
  const GroupLevel level = std::move(levels_[static_cast<std::size_t>(depth)]);
  levels_.resize(static_cast<std::size_t>(depth));
  groupDepth_ = depth;
  if (group_) {
    const auto since = [](auto& list, std::size_t from) {
      std::decay_t<decltype(list)> out(std::make_move_iterator(list.begin() + static_cast<std::ptrdiff_t>(from)),
                                       std::make_move_iterator(list.end()));
      list.erase(list.begin() + static_cast<std::ptrdiff_t>(from), list.end());
      return out;
    };
    Command back;  // (no settings: restored below as they were)
    back.deltas = since(group_->deltas, level.deltas);
    back.definitionDeltas = since(group_->definitionDeltas, level.definitionDeltas);
    back.materialDeltas = since(group_->materialDeltas, level.materialDeltas);
    if (depth == 0) group_.reset();
    applyBefore(back);
  }
  applySettings(document_, level.settings);
}

namespace {
bool sameObject(const Object& a, const Object& b) {
  if (objectStateJson(a) != objectStateJson(b)) return false;
  const auto *g = std::get_if<GroupNode>(&a.recipe.base), *h = std::get_if<GroupNode>(&b.recipe.base);
  if (g && h && g->constructionFrame != h->constructionFrame) return false;  // (left out of the state above)
  return a.shape.IsEqual(b.shape) || (!a.shape.IsNull() && !b.shape.IsNull() && geom::shapeToBRepString(a.shape) == geom::shapeToBRepString(b.shape));
}

bool changesNothing(const Command& step) {
  if (!step.definitionDeltas.empty() || !step.materialDeltas.empty() || step.deltas.size() > 100) return false;
  if (step.settings && step.settings->before != step.settings->after) return false;
  return std::all_of(step.deltas.begin(), step.deltas.end(), [](const ObjectDelta& d) { return d.before && d.after && sameObject(*d.before, *d.after); });
}
}  // namespace

void CommandStack::beginTrial() {
  if (groupDepth_ > 0 || trial_) return;
  trial_.emplace();
  trial_->revision = revision_;
  trial_->settings = PersistentSettings::of(document_.settings());
}

void CommandStack::endTrial(bool keep) {
  if (!trial_) return;
  Trial trial = std::move(*trial_);
  trial_.reset();
  // A command that did its work again to the same end (walls fitted to the same roof) is no step: one Ctrl+Z would do nothing,
  // and what could be redone would be gone.
  if (keep && (trial.steps == 0 || trial.amended || !trial.dropped.empty() || trial.steps > undo_.size() ||
               !std::all_of(undo_.end() - static_cast<std::ptrdiff_t>(trial.steps), undo_.end(), changesNothing)))
    return;
  for (; trial.steps > 0 && !undo_.empty(); --trial.steps) {
    applyBefore(undo_.back());
    undo_.pop_back();
    undoRevisions_.pop_back();
  }
  if (trial.amended) {
    // The step before is still there with what was merged into it, or gone when that left nothing of it.
    if (!undo_.empty() && undoRevisions_.back() > trial.revision) {
      applyBefore(undo_.back());
      undo_.pop_back();
      undoRevisions_.pop_back();
    }
    applyAfter(*trial.amended);
    undo_.push_back(std::move(*trial.amended));
    undoRevisions_.push_back(trial.amendedRevision);
  }
  undo_.insert(undo_.begin(), std::make_move_iterator(trial.dropped.begin()), std::make_move_iterator(trial.dropped.end()));
  undoRevisions_.insert(undoRevisions_.begin(), trial.droppedRevisions.begin(), trial.droppedRevisions.end());
  if (trial.redoTaken) {
    redo_ = std::move(trial.redo);
    redoRevisions_ = std::move(trial.redoRevisions);
  }
  revision_ = trial.revision;
  applySettings(document_, trial.settings);
}

bool CommandStack::undo() {
  if (undo_.empty() || groupDepth_ > 0) return false;
  Command command = std::move(undo_.back());
  undo_.pop_back();
  const long long rev = undoRevisions_.back();
  undoRevisions_.pop_back();
  applyBefore(command);
  redo_.push_back(std::move(command));
  redoRevisions_.push_back(rev);
  revision_ = undoRevisions_.empty() ? 0 : undoRevisions_.back();
  return true;
}

bool CommandStack::redo() {
  if (redo_.empty() || groupDepth_ > 0) return false;
  Command command = std::move(redo_.back());
  redo_.pop_back();
  const long long rev = redoRevisions_.back();
  redoRevisions_.pop_back();
  applyAfter(command);
  undo_.push_back(std::move(command));
  undoRevisions_.push_back(rev);
  revision_ = rev;
  return true;
}

void CommandStack::clear() {
  groupDepth_ = 0;
  levels_.clear();
  amending_ = false;
  trial_.reset();
  group_.reset();
  undo_.clear();
  redo_.clear();
  undoRevisions_.clear();
  redoRevisions_.clear();
  revision_ = 0;
  cleanMarker_ = 0;
}

}  // namespace sbr::doc
