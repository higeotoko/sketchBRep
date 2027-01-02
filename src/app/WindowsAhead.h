#pragma once
// Lane guispeed1: what the windows of a whole house's lists and checks read, worked out ahead (WorkedAhead.h): each gives the
// document the window is to read, or null when the person stopped the wait.
#include <memory>
#include <string>

#include "sbr/doc/Document.h"
#include "sbr/draw/Drawing.h"

class QWidget;

namespace sbr::doc {
class Document;
}

namespace sbr::app {

std::shared_ptr<const doc::Document> schedulesAhead(QWidget* parent, const doc::Document& document);
std::shared_ptr<const doc::Document> memberChecksAhead(QWidget* parent, const doc::Document& document);
std::shared_ptr<const doc::Document> wallQuantityAhead(QWidget* parent, const doc::Document& document);
std::shared_ptr<const doc::Document> diagnosticsAhead(QWidget* parent, const doc::Document& document);

// The same answers as doc::scheduleTable, doc::chainAnswer "members" and construction::structuralDiagnostics, kept with the document
// (Document::kept with the permit's marks counted: old as soon as anything they read changes).
draw::Table keptScheduleTable(const doc::Document& document, int which);
std::string keptMemberChecks(const doc::Document& document);
Result<std::string> keptDiagnostics(const doc::Document& document);

}  // namespace sbr::app
