#pragma once

#include <QByteArray>
#include <QStringList>
#include <functional>
#include <map>
#include <string>

class QWidget;

namespace sbr::doc {
class Document;
}

namespace sbr::app {

struct PermitFormOptions {
  bool summary = false;
  bool transferAreas = false;
  bool includeSitePlan = false;
  bool includeVicinityMap = false;
  bool fetchMap = false;  // lane base522: the person said yes to fetching 国土地理院's tiles (else the cache only)
};
struct PermitFormDraft {
  QByteArray docx;
  bool hasSitePlan = false;
  bool hasVicinityMap = false;
};

// docs/287: 横浜市 建築協定等手続状況届出書 (第１号様式), first face filled from the model; `unfilled`
// names the items left for the person.
QByteArray buildAgreementForm(const doc::Document& document, QStringList* unfilled = nullptr);
PermitFormDraft buildPermitForm(const doc::Document& document, const PermitFormOptions& options);
// Lane forms2: `confirm` writes a 案's outline items (one undo step; false: refused) — the dialog's 案を確定 buttons.
void showPermitForms(const doc::Document& document, QWidget* parent, const std::function<void()>& editOutline,
                     const std::function<bool(const std::map<std::string, std::string>&)>& confirm = {},
                     const std::function<bool(QWidget*)>& askForMap = {});

}  // namespace sbr::app
