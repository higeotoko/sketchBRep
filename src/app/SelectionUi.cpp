// Lane smalltools (docs/lanes/smalltools.md): see SelectionUi.h.
#include "SelectionUi.h"

#include <QAction>
#include <QCoreApplication>
#include <QLineEdit>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>

#include <algorithm>
#include <set>
#include <stdexcept>

#include <nlohmann/json.hpp>

#include "InterferenceDialog.h"
#include "MainWindow.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SelectionTools.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

struct ByEntry {
  doc::SimilarBy by;
  const char* label;
  const char* object;
};
const ByEntry kBy[] = {{doc::SimilarBy::Kind, QT_TRANSLATE_NOOP("SelectionUi", "同じ種類（壁・床・柱など）"), "selectSimilarKind"},
                       {doc::SimilarBy::Type, QT_TRANSLATE_NOOP("SelectionUi", "同じ型（コンポーネント・床や屋根の型・壁の型・断面）"), "selectSimilarType"},
                       {doc::SimilarBy::Material, QT_TRANSLATE_NOOP("SelectionUi", "同じマテリアル"), "selectSimilarMaterial"},
                       {doc::SimilarBy::Tag, QT_TRANSLATE_NOOP("SelectionUi", "同じタグ"), "selectSimilarTag"}};

QString tr(const char* text) { return QCoreApplication::translate("SelectionUi", text); }

void selectSimilar(MainWindow* w, doc::SimilarBy by) {
  const auto seeds = w->selection();
  if (seeds.empty()) {
    w->reportError(tr("似た物を選ぶ元の物を選んでください"));
    return;
  }
  const auto found = doc::similarObjects(w->modeler().document(), seeds, by, false);
  if (!found) {
    w->reportError(QString::fromStdString(found.error()));
    return;
  }
  w->setSelection(found->ids);
  QStringList labels;
  for (const auto& l : found->labels) labels << QString::fromStdString(l);
  QString text = tr("「%1」の物を %2 個選びました").arg(labels.join(tr("」「")), QString::number(found->ids.size()));
  if (found->seedsWithout > 0) text += tr("（元の物のうち %1 個は、それが無いので外しました）").arg(found->seedsWithout);
  w->setStatus(text);
}

void invert(MainWindow* w) {
  const auto ids = doc::invertedSelection(w->modeler().document(), w->selection(), w->editingGroup());
  w->setSelection(ids);
  w->setStatus(tr("選択を反転しました（%1 個）").arg(ids.size()));
}

void saveSelectionAs(MainWindow* w) {
  const auto ids = w->selection();
  if (ids.empty()) {
    w->reportError(tr("名前を付けて残す物を選んでください"));
    return;
  }
  const auto saved = doc::savedSelections(w->modeler().document());
  bool ok = false;
  const QString name = QInputDialog::getText(w, tr("選択に名前を付けて保存"), tr("名前（%1 個の物。モデルと一緒に保存します）").arg(ids.size()),
                                             QLineEdit::Normal, tr("選択 %1").arg(saved.size() + 1), &ok)
                           .trimmed();
  if (!ok || name.isEmpty()) return;
  if (std::any_of(saved.begin(), saved.end(), [&](const doc::SavedSelection& s) { return s.name == name.toStdString(); }) &&
      QMessageBox::question(w, tr("選択に名前を付けて保存"), tr("「%1」はもうあります。今の選択で置き換えますか？").arg(name)) !=
          QMessageBox::Yes)
    return;
  const auto next = doc::savedSelectionsWith(w->modeler().document(), name.toStdString(), ids);
  if (!next) {
    w->reportError(QString::fromStdString(next.error()));
    return;
  }
  const Status s = w->modeler().setSavedSelectionsText(*next);
  if (!s) {
    w->reportError(QString::fromStdString(s.message()));
    return;
  }
  w->setStatus(tr("選択「%1」を保存しました（%2 個。編集 > 保存した選択 で呼び出せます）").arg(name).arg(ids.size()));
}

// Returns the ids that still exist and how many were deleted since.
std::pair<std::vector<doc::ObjectId>, int> savedIds(const doc::Document& d, const std::string& name) {
  for (const auto& s : doc::savedSelections(d)) {
    if (s.name != name) continue;
    std::vector<doc::ObjectId> ids;
    int missing = 0;
    for (const auto& id : s.ids) {
      if (d.find(id)) ids.push_back(id);
      else ++missing;
    }
    return {ids, missing};
  }
  throw std::runtime_error("no saved selection named '" + name + "'");
}

void selectSaved(MainWindow* w, const std::string& name) {
  const auto [ids, missing] = savedIds(w->modeler().document(), name);
  w->setSelection(ids);
  QString text = tr("選択「%1」を呼び出しました（%2 個）").arg(QString::fromStdString(name)).arg(ids.size());
  if (missing > 0) text += tr("。消した物 %1 個は除きました").arg(missing);
  w->setStatus(text);
}

void removeSaved(MainWindow* w, const std::string& name) {
  const auto next = doc::savedSelectionsWith(w->modeler().document(), name, {});
  if (!next) {
    w->reportError(QString::fromStdString(next.error()));
    return;
  }
  if (const Status s = w->modeler().setSavedSelectionsText(*next); !s) {
    w->reportError(QString::fromStdString(s.message()));
    return;
  }
  w->setStatus(tr("選択「%1」を消しました（Ctrl+Z で戻せます）").arg(QString::fromStdString(name)));
}

// The kept selections' menu, made again each time it opens.
void fillSavedMenu(MainWindow* w, QMenu* menu) {
  menu->clear();
  const auto saved = doc::savedSelections(w->modeler().document());
  if (saved.empty()) {
    menu->addAction(tr("（まだありません。選んで「選択に名前を付けて保存」）"))->setEnabled(false);
    return;
  }
  for (const auto& s : saved) {
    const std::string name = s.name;
    menu->addAction(tr("%1（%2 個）").arg(QString::fromStdString(name)).arg(s.ids.size()), w, [w, name] { selectSaved(w, name); })
        ->setObjectName(QStringLiteral("savedSelection:") + QString::fromStdString(name));
  }
  menu->addSeparator();
  QMenu* remove = menu->addMenu(tr("消す"));
  for (const auto& s : saved) {
    const std::string name = s.name;
    remove->addAction(QString::fromStdString(name), w, [w, name] { removeSaved(w, name); })
        ->setObjectName(QStringLiteral("removeSavedSelection:") + QString::fromStdString(name));
  }
}

void addSimilarMenu(MainWindow* w, QMenu* parent, const QString& objectPrefix) {
  QMenu* similar = parent->addMenu(tr("似た物を選ぶ"));
  similar->setObjectName(objectPrefix + QStringLiteral("SelectSimilarMenu"));
  for (const ByEntry& e : kBy) {
    const doc::SimilarBy by = e.by;
    similar->addAction(tr(e.label), w, [w, by] { selectSimilar(w, by); })
        ->setObjectName(objectPrefix + QString::fromLatin1(e.object));
  }
}
}  // namespace

void addSelectionMenu(MainWindow* w, QMenu* edit) {
  auto* invertAction = edit->addAction(tr("選択を反転"), QKeySequence(QStringLiteral("Ctrl+I")), w, [w] { invert(w); });
  invertAction->setObjectName(QStringLiteral("invertSelectionAction"));
  addSimilarMenu(w, edit, QString());
  edit->addAction(tr("選択に名前を付けて保存..."), w, [w] { saveSelectionAs(w); })
      ->setObjectName(QStringLiteral("saveSelectionAction"));
  QMenu* saved = edit->addMenu(tr("保存した選択"));
  saved->setObjectName(QStringLiteral("savedSelectionsMenu"));
  QObject::connect(saved, &QMenu::aboutToShow, w, [w, saved] { fillSavedMenu(w, saved); });
  fillSavedMenu(w, saved);
}

void addInterferenceMenu(MainWindow* w, QMenu* tools) {
  tools->addAction(tr("干渉検査（立体の重なり）..."), w, [w] { showInterferenceCheck(w); })
      ->setObjectName(QStringLiteral("interferenceCheckAction"));
}

void addSelectionContextActions(MainWindow* w, QMenu* menu, bool hasSelection) {
  menu->addSeparator();
  if (hasSelection) {
    addSimilarMenu(w, menu, QStringLiteral("context"));
    menu->addAction(tr("選択を反転"), w, [w] { invert(w); })->setObjectName(QStringLiteral("contextInvertSelectionAction"));
    menu->addAction(tr("選択に名前を付けて保存..."), w, [w] { saveSelectionAs(w); })
        ->setObjectName(QStringLiteral("contextSaveSelectionAction"));
  }
  if (!doc::savedSelections(w->modeler().document()).empty()) {
    QMenu* saved = menu->addMenu(tr("保存した選択"));
    saved->setObjectName(QStringLiteral("contextSavedSelectionsMenu"));
    fillSavedMenu(w, saved);
  }
  menu->addAction(hasSelection ? tr("干渉を調べる（選んだ物）...") : tr("干渉を調べる（モデル全体）..."), w,
                  [w] { showInterferenceCheck(w); })
      ->setObjectName(QStringLiteral("contextInterferenceAction"));
}

void showInterferenceCheck(MainWindow* w) {
  auto* dialog = w->findChild<InterferenceDialog*>();
  if (!dialog) {
    dialog = new InterferenceDialog(w);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
  }
  dialog->show();
  dialog->raise();
  dialog->check(w->selection());
}

void addSelectionCommands(MainWindow* w, std::map<std::string, std::function<std::string(const std::string&)>>& handlers) {
  handlers["select_similar"] = [w](const std::string& args) {
    const json a = args.empty() ? json::object() : json::parse(args);
    const auto by = doc::similarByName(a.value("by", std::string()));
    if (!by) throw std::runtime_error(by.error());
    std::vector<doc::ObjectId> seeds = w->selection();
    if (a.contains("ids")) seeds = a.at("ids").get<std::vector<doc::ObjectId>>();
    const std::string scope = a.value("scope", std::string("level"));
    if (scope != "level" && scope != "model") throw std::runtime_error("'scope' must be level or model");
    const auto found = doc::similarObjects(w->modeler().document(), seeds, *by, scope == "model");
    if (!found) throw std::runtime_error(found.error());
    w->setSelection(found->ids);
    return json{{"ids", found->ids}, {"count", found->ids.size()}, {"by", doc::toString(*by)},
                {"matched", found->labels}, {"seeds_without", found->seedsWithout}}
        .dump();
  };
  handlers["invert_selection"] = [w](const std::string&) {
    const auto ids = doc::invertedSelection(w->modeler().document(), w->selection(), w->editingGroup());
    w->setSelection(ids);
    return json{{"ids", ids}, {"count", ids.size()}}.dump();
  };
  handlers["select_saved"] = [w](const std::string& args) {
    const json a = json::parse(args);
    const std::string name = a.value("name", std::string());
    auto [ids, missing] = savedIds(w->modeler().document(), name);
    if (a.value("add", false)) {
      std::vector<doc::ObjectId> all = w->selection();
      for (const auto& id : ids)
        if (std::find(all.begin(), all.end(), id) == all.end()) all.push_back(id);
      ids = all;
    }
    w->setSelection(ids);
    return json{{"ids", ids}, {"count", ids.size()}, {"missing", missing}}.dump();
  };
}

}  // namespace sbr::app
