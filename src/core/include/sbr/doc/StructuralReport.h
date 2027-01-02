#pragma once

// Lane report1 (docs/lanes/structurecalc.md): the 構造計算書 of the allowable-stress calculation (許容応力度計算) as one book, A4
// upright, a set of its own beside the drawings' (DrawingSetSpec::purpose "structure"). The chapters are what 建築基準法施行規則
// 第1条の3 第1項の表三（四）項 asks of the calculation of 施行令 第82条各号・第82条の4 (e-Gov, read 2026-12-24); each takes the
// answers of the calculations there are, and says 「未計算」 with what is missing where there is none. A reference (参考値),
// never a verdict that the house complies.
//
// The other lanes' calculations come by a slot each (reportSlots), joined one to the next (StructuralChain.h): a slot's reader turns the lane's own JSON answer into a
// ReportAnswer (StructuralReportLanes.cpp), built in by itself where the lane's header is there (__has_include).

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class StructuralChain;

inline constexpr char kStructurePurpose[] = "structure";
// The book, or (lane structfig1, StructuralFigures.h) its drawings alone: pages beside the project's drawings.
bool structureBookPurpose(const std::string& purpose);
// Words as the book writes them: no menus, a place by the grid's names (the document must outlive it).
std::function<std::string(std::string)> bookWords(const Document& document);

// The words of an answer's / a chapter's state, and of a check's.
inline constexpr char kReportCalculated[] = "計算済み";
inline constexpr char kReportPartial[] = "一部だけ計算";
inline constexpr char kReportNotCalculated[] = "未計算";
// within -> 以内, over -> 超える, not_evaluated -> 未評価, not_needed / none -> 対象外; another word as it is.
std::string reportStateWord(const std::string& status);
// A 検定比 in words, two decimals; one that is over 1 (by itself, or by its check's own words: `over`) never reads as 1.00.
std::string reportRatioText(double ratio, bool over = false);

// One 検定比 (or a check without one), for the summary.
struct ReportRatio {
  std::string part;   // 耐力壁, はり ...
  std::string place;  // 1階 X 方向 い通 ...
  std::string what;   // 曲げ, せん断, 引抜き ...
  std::string load;   // 長期 G＋P, 地震時 ...
  std::optional<double> ratio;
  std::string state;  // 以内 / 超える / 未評価
};

// What one calculation says in a chapter.
struct ReportAnswer {
  std::string source;               // the calculation's name
  std::string command;              // the AI's command that gives the same answer
  bool reference = false;           // 仕様規定・参考の確かめ: not a check by the allowable stress (does not fill the chapter)
  std::string state = kReportNotCalculated;
  std::string text;                 // how it was worked out, a paragraph
  std::vector<draw::Table> tables;
  std::vector<draw::ViewSpec> figures;
  std::vector<std::string> missing;
  std::vector<ReportRatio> ratios;
  std::vector<std::string> notes;   // assumptions, the basis
};

struct ReportChapter {
  std::string id, title;
  std::string law;      // the 図書 of 表三（四）項 and the articles
  std::string intro;
  std::string state = kReportCalculated;  // of the calculations by the allowable stress (or of what the chapter gathers)
  std::vector<ReportAnswer> answers;
  std::vector<std::string> missing;  // everything the chapter lacks, each once
};

// A place for another lane's answer.
struct ReportSlot {
  std::string id;       // "seismic"
  std::string chapter;  // the chapter it goes in
  std::string title;    // 地震力（令第88条）
  std::string lane;     // seismic1
  std::string command;  // seismic_load
  // The lane's JSON answer, with the chapters before it joined on; empty: the lane is not built in.
  std::function<std::string(StructuralChain&)> read;
};
const std::vector<ReportSlot>& reportSlots();
// The lane's JSON answer as a chapter's answer (its status, missing, tables, ratios). A text that cannot be read: 未計算,
// said so. Public for the tests, and for a caller with an answer of its own.
ReportAnswer reportAnswerOf(const ReportSlot& slot, const std::string& json);

struct StructuralReport {
  std::string project, designer, date;
  std::string route;  // how the project says the structure is shown safe, a sentence
  std::vector<ReportChapter> chapters;
  std::vector<ReportRatio> ratios;   // of the allowable-stress checks, the largest first; those without a ratio last
  int calculated = 0, partial = 0, notCalculated = 0;  // chapters
  std::string agreement = "[]";       // lane struct1: StructuralChain.h structuralAgreement
};
// The answers put in their chapters. `given`: answers instead of the lanes' own (slot id -> JSON), for the tests.
// `chain`: the caller's look at the same document (its answers are not worked out twice).
StructuralReport structuralReport(const Document& document, const std::vector<std::pair<std::string, std::string>>& given = {}, StructuralChain* chain = nullptr);
// The same as JSON text for the AI: {"notice", "status", "counts", "chapters": [{number, id, title, law, state, missing,
// answers: [{source, command, kind: allowable_stress | reference, state, missing, tables, counts}]}], "ratios", "slots"}.
std::string structuralReportJson(const Document& document);

// The book: every page a sheet (A4 upright, numbered P-01...), for drawingSet()'s purpose "structure". The numbers of the
// structural drawings are the application set's (purpose submit) with the same spec.
Result<DrawingSet> structuralReportSet(const Document& document, const DrawingSetSpec& spec);

extern const char* const kStructuralReportNotice;
extern const char* const kStructuralReportCitation;

}  // namespace sbr::doc
