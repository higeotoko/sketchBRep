// See SpecClausesPage.h.
#include "SpecClausesPage.h"

#include <map>
#include <memory>
#include <vector>

#include <QCheckBox>
#include <QCoreApplication>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QScrollArea>
#include <QVBoxLayout>

namespace sbr::app {
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
QString tr(const char* words) { return QCoreApplication::translate("SpecClausesPage", words); }
struct Row {
  std::string key;
  QCheckBox* box = nullptr;
  std::map<std::string, QLineEdit*> blanks;
};
struct Group {
  QString work, item;
  QGroupBox* box = nullptr;
};
}  // namespace

SpecClausesPage specClausesPage(const doc::SpecChoices& now) {
  auto rows = std::make_shared<std::vector<Row>>();
  auto groups = std::make_shared<std::vector<Group>>();
  auto* page = new QWidget;
  auto* outer = new QVBoxLayout(page);
  auto* note = new QLabel(tr("図面に書く文を選び、数字や言葉を入れます（いくつ選んでもよい）。1 つも選ばない項目は「未入力」、選んだ文の空いた欄も「未入力」と出ます。自分の文で書く時は「足す行」に、同じ工事と項目の名前で入れます。"));
  note->setWordWrap(true);
  outer->addWidget(note);
  auto* inside = new QWidget;
  auto* list = new QVBoxLayout(inside);
  for (const doc::SpecClause& c : doc::specClauses()) {
    auto* group = new QGroupBox(q(c.work) + QStringLiteral("　") + q(c.item));
    group->setObjectName(QStringLiteral("specClause_") + q(c.key));
    auto* in = new QVBoxLayout(group);
    for (const doc::SpecSentence& s : c.sentences) {
      const auto it = now.find(s.key);
      Row row{s.key, new QCheckBox, {}};
      row.box->setObjectName(QStringLiteral("specSentence_") + q(s.key));
      row.box->setChecked(it != now.end());
      QString words = q(s.text);
      for (const doc::SpecBlank& b : s.blanks) words.replace(QStringLiteral("{") + q(b.key) + QStringLiteral("}"), QStringLiteral("［") + q(b.label) + QStringLiteral("］"));
      auto* text = new QLabel(words);
      text->setWordWrap(true);
      text->setBuddy(row.box);
      row.box->setAccessibleName(words);
      auto* line = new QHBoxLayout;
      line->addWidget(row.box, 0, Qt::AlignTop);
      line->addWidget(text, 1);
      in->addLayout(line);
      if (!s.blanks.empty()) {
        auto* fields = new QHBoxLayout;
        fields->setContentsMargins(26, 0, 0, 4);
        for (const doc::SpecBlank& b : s.blanks) {
          fields->addWidget(new QLabel(q(b.label)));
          auto* edit = new QLineEdit;
          edit->setObjectName(QStringLiteral("specBlank_") + q(s.key) + QStringLiteral("_") + q(b.key));
          edit->setMaxLength(40);
          edit->setPlaceholderText(q(b.example));
          if (it != now.end())
            if (const auto v = it->second.find(b.key); v != it->second.end()) edit->setText(q(v->second));
          // Written in: that sentence is meant.
          QObject::connect(edit, &QLineEdit::textEdited, row.box, [box = row.box](const QString& typed) {
            if (!typed.trimmed().isEmpty()) box->setChecked(true);
          });
          fields->addWidget(edit, 1);
          row.blanks[b.key] = edit;
        }
        in->addLayout(fields);
      }
      rows->push_back(std::move(row));
    }
    list->addWidget(group);
    groups->push_back({q(c.work), q(c.item), group});
  }
  list->addStretch();
  auto* scroll = new QScrollArea;
  scroll->setObjectName(QStringLiteral("specClausesScroll"));
  scroll->setWidgetResizable(true);
  scroll->setWidget(inside);
  outer->addWidget(scroll, 1);

  SpecClausesPage out;
  out.widget = page;
  out.chosen = [rows] {
    doc::SpecChoices chosen;
    for (const Row& r : *rows) {
      if (!r.box->isChecked()) continue;
      auto& blanks = chosen[r.key];
      for (const auto& [key, edit] : r.blanks)
        if (const QString t = edit->text().trimmed(); !t.isEmpty()) blanks[key] = t.toStdString();
    }
    return chosen;
  };
  out.show = [groups, scroll](const QString& work, const QString& item) {
    for (const Group& g : *groups)
      if (g.work == work && g.item == item) {
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);  // laid out once its tab is in front
        scroll->ensureWidgetVisible(g.box, 0, 20);
        if (auto* first = g.box->findChild<QCheckBox*>()) first->setFocus(Qt::OtherFocusReason);
        return true;
      }
    return false;
  };
  return out;
}
}  // namespace sbr::app
