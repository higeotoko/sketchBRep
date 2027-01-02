#include "WindowsAhead.h"

#include <QObject>

#include "WorkedAhead.h"
#include "sbr/ConstructionAssist.h"
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/EnvelopePerformance.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StructuralChain.h"

namespace sbr::app {

draw::Table keptScheduleTable(const doc::Document& document, int which) {
  return document.kept<draw::Table>("window_schedule:" + std::to_string(which), [&] { return doc::scheduleTable(document, which); }, true);
}

std::string keptMemberChecks(const doc::Document& document) {
  return document.kept<std::string>("window_member_checks", [&] { return doc::chainAnswer(document, "members"); }, true);
}

Result<std::string> keptDiagnostics(const doc::Document& document) {
  return document.kept<Result<std::string>>("window_diagnostics", [&] { return construction::structuralDiagnostics(document); }, true);
}

std::shared_ptr<const doc::Document> schedulesAhead(QWidget* parent, const doc::Document& document) {
  return workedAhead(parent, document, "schedules", QObject::tr("モデルから表を作っています…"), [](const doc::Document& d) {
    doc::openingSchedule(d);
    doc::roomSchedule(d);
    doc::areaTable(d);
    for (int which = 3; which <= 19; ++which) keptScheduleTable(d, which);
    doc::envelopePerformance(d);
  });
}

std::shared_ptr<const doc::Document> memberChecksAhead(QWidget* parent, const doc::Document& document) {
  return workedAhead(parent, document, "member_checks", QObject::tr("柱と梁を検定しています…"), [](const doc::Document& d) { keptMemberChecks(d); });
}

// (What the wall quantity asks of the model, kept each with the document: the window's own inputs are compared on the spot.)
std::shared_ptr<const doc::Document> wallQuantityAhead(QWidget* parent, const doc::Document& document) {
  return workedAhead(parent, document, "wall_quantity", QObject::tr("モデルから壁量を読んでいます…"), [](const doc::Document& d) {
    construction::structureAssist(d);
    construction::checkWallQuantity(d);
  });
}

std::shared_ptr<const doc::Document> diagnosticsAhead(QWidget* parent, const doc::Document& document) {
  return workedAhead(parent, document, "diagnostics", QObject::tr("構造を診断しています…"), [](const doc::Document& d) { keptDiagnostics(d); });
}

}  // namespace sbr::app
