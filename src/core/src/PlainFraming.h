#pragma once
// Lane plainframe1 (docs/lanes/plainframe1.md): the structure's drawings (伏図・軸組図) as they are ordinarily drawn.
//
// - a 軸組図 draws its braces through and its studs cut at them (令45条4項 forbids a notched brace; the 仕様表 says the studs
//   are cut); of two crossed braces the one behind is cut. The lintels and window sills stop at the columns' faces.
// - a 伏図 draws no hidden line along a line that is seen.
// - a section is written once for the members of a kind that have it (「柱 105×105」, among the notes), and beside the member
//   only where it differs; a beam's beside each beam.
#include <set>
#include <string>
#include <vector>

#include "sbr/doc/Document.h"
#include "sbr/draw/Drawing.h"

namespace sbr::draw::detail {

// The line over the notes of these drawings (the layout numbers the notes under it, not it).
inline constexpr const char* kUnlessTold = "特記なき限り下記による。";

// A 伏図 of the frame, or a 軸組図 (a section along a grid line with the members' sections).
bool framingPlan(const ViewSpec& spec);
bool frameElevation(const ViewSpec& spec);

// A member this file draws itself (drawMembersPlain), not as a body with its hidden lines.
bool drawnAsOutline(const doc::Document& document, const doc::Object& o, const ViewSpec& spec);
// A member that is not on this 軸組図 though it is in its depth: the 垂木 where they are seen on their ends (along the eaves).
std::set<std::string> notOnFrame(const doc::Document& document, const ViewSpec& spec);
// Those members (`own`; the ones in the view's depth are added to `drawn`): their outlines, each cut where one over it
// passes. Returns how many were drawn.
int addMemberOutlines(const doc::Document& document, const ViewSpec& spec, const std::vector<const doc::Object*>& own, std::set<std::string>& drawn,
                      View& view);

// The hidden lines along a line that is seen or cut (or along another hidden one) taken out.
void dropHiddenOnSeen(View& view);

// view.members (a mark per member or row, as the take-off names them) to view.parts, and the words the drawing has instead;
// `each`: a mark for every member drawn. Returns the sections that are written once (「土台 120×120」, a line a storey's part).
std::vector<std::string> sectionsInsteadOfMarks(const ViewSpec& spec, const std::vector<View::MemberMark>& each, View& view);

// The notes of a 伏図 or a 軸組図, the finished view's: 「特記なき限り下記による」, the sections, the heights and what the site builds
// by; what is missing or does not fit, and what the drawing leaves out, go to view.leftOutWords (check_drawing_set says them).
void plainNotes(const doc::Document& document, const ViewSpec& spec, const std::vector<std::string>& sections, View& view);
// Whether a sentence is of that second kind.
bool forTheCheckOnly(const std::string& sentence);

// Lane plainframe1 (10): words as a detail's paper has them: what is for the check, and the brackets that say so, are added to
// `left`; a value not decided is 「未定」 in its place. Empty: nothing stays.
std::string paperWords(const std::string& words, std::vector<std::string>& left);
// A 構造詳細図 or 部分詳細図, and a table of theirs: the notes, and the words in the figures and cells.
bool detailPaper(const std::string& title);
void plainDetail(View& view);
void plainDetail(Table& table);

// Lane plainframe1 (7): the model height of the structure drawings' ±0: the design GL (the GL level), else the sheets' own; and
// how far the site's datum (KBM) is from it, in words (empty: the same).
double framingDatumZ(const doc::Document& document);
std::string datumApartWords(const doc::Document& document);

// Lane plainframe1 (6): the foundation's section marks: F1 the outer stems, the inner ones' own (empty: as F1), then the sides of a
// place dug down.
std::string innerStemMark(const doc::Document& document);
std::string deepStemMark(const doc::Document& document);

// Lane plainframe1 (6): the 基礎・土台伏図 as two sheets, the 基礎伏図 and the 土台伏図 (the frame has both); other plans as they are.
std::vector<ViewSpec> foundationSheets(const doc::Document& document, const ViewSpec& plan);
// Whether `o` is not on the sheet of `spec.foundationPart`.
bool offFoundationPart(const doc::Object& o, const ViewSpec& spec);

}  // namespace sbr::draw::detail
