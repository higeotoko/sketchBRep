#pragma once
// Lane refcompare1 (docs/lanes/refcompare1.md): 敷地内の通路 (建築基準法施行令 第128条) and the main entrance (主な出入口) on the
// 配置図. 規則第1条の3 表二「令第五章第六節の規定が適用される建築物」の配置図の欄:「敷地内における通路の幅員」.
//
// 令第128条: 敷地内には、第123条第2項の屋外に設ける避難階段及び第125条第1項の出口から道又は公園、広場その他の空地に通ずる幅員が
// 1.5 m（階数が3以下で延べ面積が200 m²未満の建築物の敷地内にあつては、90 cm）以上の通路を設けなければならない。
// 令第127条: この節は、法第35条に掲げる建築物に適用する (法別表第一（い）欄（一）項から（四）項までの用途の特殊建築物、階数が 3 以上、
// 政令で定める窓その他の開口部を有しない居室 (令第116条の2) を有する建築物、延べ面積 1,000 m² 超).
// Read 2026-12-24 on e-Gov: 施行令 325CO0000000338 (2026-11-24 施行版), 規則 325M50004000040 (2026-11-24 施行版).
//
// Kept as JSON in the settings (DocumentSettings::sitePassage), one undo step per change:
//   {"entrance": [x, y]?, "passages": [{"points": [[x, y], ...] from the exit to the road, "width_mm", "to": "road" | "open_space",
//    "note"}], "source"}
// The width is what the person gives; the app never makes one up. Without it: 未入力. Never 適合.
#include <array>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"

namespace sbr::doc {

class Document;
struct PermitCheck;

struct SitePassage {
  std::vector<std::array<double, 2>> points;  // its middle line (mm), from the exit to the road
  double widthMm = 0.0;                       // clear width (0: 未入力)
  std::string to = "road";                    // road / open_space (公園、広場その他の空地)
  std::string note;
};
struct SitePassages {
  std::optional<std::array<double, 2>> entrance;  // the main entrance by hand (else the 玄関's outer door)
  std::vector<SitePassage> passages;
  std::string source;
};
SitePassages sitePassagesOf(const Document& document);
Result<std::string> normalizeSitePassages(const std::string& json);

struct MainEntrance {
  gp_Pnt at;           // the middle of the door, on the wall's outer side as the opening's row gives it
  gp_Vec out;          // away from the building (plan, unit)
  std::string mark;    // the door's mark (empty: given by hand)
  std::string openingId;
  bool given = false;
};
// The person's point, else the widest outer door of a room of the kind 玄関, else of the doors with a porch; nullopt: none.
std::optional<MainEntrance> mainEntrance(const Document& document);

struct SitePassageReview {
  std::string applies;       // 適用 / 対象外 / 未判定 (令第127条)
  std::string reason;        // why, in words
  double requiredMm = 0.0;   // 1,500, or 900 (3 storeys or fewer and under 200 m²)
  std::string requiredWhy;
  std::vector<std::string> states;  // of each passage: 参考値以上 / 参考値未満 / 未入力 / 要確認
  std::vector<std::string> words;   // of each passage, for people
  std::string state;                // of them all; 対象外 when it does not apply
};
SitePassageReview sitePassageReview(const Document& document);

// A way to start from: straight out of the main entrance to the road (or out 1 m, then to the nearest road), to change by
// hand. Empty: no entrance or no road. Its width is not guessed.
std::vector<std::array<double, 2>> sitePassageCandidate(const Document& document);

PermitCheck sitePassageCheck(const Document& document);
std::string sitePassageJson(const Document& document);  // for the AI: as given, the review, the entrance, the candidate

}  // namespace sbr::doc
