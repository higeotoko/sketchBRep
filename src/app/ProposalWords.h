#pragma once
// docs/lanes/uxreview1.md: what a proposal adds, changes or removes, in a line a person can read: a few objects by name,
// more by their kinds and numbers ("柱 48・梁 31"). A timber frame's hundreds of inner names (column column/0/0/1) filled
// the whole screen and hid the warnings.
#include <algorithm>

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

#include "sbr/doc/Document.h"
#include "sbr/doc/SelectionTools.h"

namespace sbr::app {

using NameAndKind = QPair<QString, QString>;

inline NameAndKind nameAndKind(const doc::Document& document, const doc::ObjectId& id) {
  const doc::Object* o = document.find(id);
  if (!o) return {};
  std::string kind;
  doc::similarKey(document, *o, doc::SimilarBy::Kind, &kind);
  return {QString::fromStdString(o->name), QString::fromStdString(kind)};
}

inline QString kindsInShort(const QList<NameAndKind>& objects) {
  QStringList words;
  if (objects.size() <= 6) {
    for (const auto& [name, kind] : objects) words << name;
    return words.join(QStringLiteral("、"));
  }
  QList<QPair<QString, int>> kinds;  // in the order met
  for (const auto& object : objects) {
    auto it = std::find_if(kinds.begin(), kinds.end(), [&](const auto& k) { return k.first == object.second; });
    if (it == kinds.end()) kinds.append({object.second, 1});
    else ++it->second;
  }
  std::stable_sort(kinds.begin(), kinds.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
  for (const auto& [kind, count] : kinds) words << QStringLiteral("%1 %2").arg(kind).arg(count);
  return words.join(QStringLiteral("・"));
}

}  // namespace sbr::app
