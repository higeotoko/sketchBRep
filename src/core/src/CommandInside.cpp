#include "CommandInside.h"

#include <stdexcept>
#include <variant>

namespace sbr::api {

InsideOf::InsideOf(doc::Modeler& modeler, const doc::ObjectId& id) : modeler_(modeler), before_(modeler.activeGroup()) {
  const doc::Object* o = modeler.document().find(id);
  if (!o) throw std::runtime_error("'inside': no object with id '" + id + "'（グループかコンポーネントの配置の id を渡します。list_objects で読めます）");
  // A person has a component open on the screen: their edit is not closed for them, nor another opened in it.
  if (!before_.empty() && modeler.componentEditGroup(before_))
    throw std::runtime_error("'inside': 画面でコンポーネントを編集中です。人が編集を終えてから、もう 1 回呼びます");
  if (o->kind() == doc::ObjectKind::Instance) {
    const auto group = modeler.beginComponentEdit(id);
    if (!group) throw std::runtime_error("'inside': " + group.error());
    open_ = *group;
    component_ = true;
  } else {
    if (!std::holds_alternative<doc::GroupNode>(o->recipe.base))
      throw std::runtime_error("'inside': '" + o->name + "' はグループでもコンポーネントの配置でもありません（中の無い物は、その id を直に命令に渡します）");
    if (const Status s = modeler.setActiveGroup(id); !s) throw std::runtime_error("'inside': " + s.message());
    open_ = id;
  }
}

InsideOf::~InsideOf() { modeler_.setActiveGroup(modeler_.document().find(before_) ? before_ : doc::ObjectId()); }

std::vector<doc::ObjectId> InsideOf::ids() const {
  std::vector<doc::ObjectId> out = modeler_.document().subtree(open_);
  for (std::size_t i = 0; i < out.size();)
    if (out[i] == open_) out.erase(out.begin() + static_cast<std::ptrdiff_t>(i));
    else ++i;
  return out;
}

void InsideOf::close() {
  if (!component_) return;
  if (const Status s = modeler_.endComponentEdit(open_); !s) throw std::runtime_error("'inside': " + s.message());
}

}  // namespace sbr::api
