#pragma once

// Lane mcpgap1 (docs/lanes/mcpgap1.md): batch's 'inside': its steps done inside a group or a component, as a person who opened it
// by a double click (MainWindow::enterGroup / exitGroup): what is made goes in, and a component's every placement follows.
#include <string>
#include <vector>

#include "sbr/doc/Modeler.h"

namespace sbr::api {

class InsideOf {
 public:
  // Opens it (within the caller's open history group). Throws std::runtime_error with what can be opened.
  InsideOf(doc::Modeler& modeler, const doc::ObjectId& id);
  // However it ends (the caller takes the model back): the group open before is open again.
  ~InsideOf();
  InsideOf(const InsideOf&) = delete;
  InsideOf& operator=(const InsideOf&) = delete;
  // The objects in it, by the ids the steps use.
  std::vector<doc::ObjectId> ids() const;
  // Closes it, the edit in every placement. Throws, and nothing is kept, when it cannot be.
  void close();

 private:
  doc::Modeler& modeler_;
  const doc::ObjectId before_;
  doc::ObjectId open_;
  bool component_ = false;
};

}  // namespace sbr::api
