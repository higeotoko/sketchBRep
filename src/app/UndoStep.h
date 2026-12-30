#pragma once

// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): one press on the screen is one Ctrl+Z, whatever number of the Modeler's own
// steps it takes. Not kept (a refusal in the middle, an early return): all of it is taken back, not only the last part.
#include <string>

#include "sbr/doc/Modeler.h"

namespace sbr::app {

class UndoStep {
 public:
  UndoStep(doc::Modeler& modeler, const std::string& name) : modeler_(modeler), before_(modeler.history().groupDepth()) {
    modeler_.history().beginGroup(name);
  }
  ~UndoStep() {
    if (!kept_) modeler_.history().abortTo(before_);
  }
  UndoStep(const UndoStep&) = delete;
  UndoStep& operator=(const UndoStep&) = delete;
  void keep() {
    if (kept_) return;
    kept_ = true;
    modeler_.history().endGroup();
  }

 private:
  doc::Modeler& modeler_;
  const int before_;
  bool kept_ = false;
};

}  // namespace sbr::app
