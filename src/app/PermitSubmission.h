#pragma once

#include <functional>
#include <string>

class QWidget;

namespace sbr::doc {
class Document;
struct DrawingSetSpec;
}

namespace sbr::app {

// A5-3 (docs/lanes/intake.md): `open` opens the screen a row of 「受付票・手数料算定表の記入と突き合わせ」 names
// (IntakeFix: screen, key), after the dialog closes; `focusSheets` shows that tab first.
void showPermitSubmissionReview(const doc::Document& document, const doc::DrawingSetSpec& spec, QWidget* parent,
                                const std::function<void(const std::string&, const std::string&)>& open = {},
                                bool focusSheets = false);

}  // namespace sbr::app
