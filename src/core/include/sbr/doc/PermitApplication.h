#pragma once
// Lane forms1 (docs/lanes/forms1.md): the 確認申請書 (建築基準法施行規則 別記第二号様式 第一面〜第六面) and the 建築計画概要書
// (別記第三号様式 第一面〜第三面) as sheets of the drawing set, filled from the values the Word forms are filled from
// (docs/282: the 申請書の書式's candidates, now worked out here once for both).

#include <map>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;

// The values of the forms, by the keys the Word templates write (@@SBR_key@@ of assets/permit_forms: client, designer_name,
// check_fire_quasi_fire ...), and a row per item for the person (what, the value, where it came from, its state:
// 転記・候補・要記入・該当時に記入 ...). `applyArea`: the areas and the building's figures written (a new single building only:
// docs/284), else only listed as 候補.
struct PermitFormTransfer {
  struct Row {
    std::string label, value, source, state;
    bool applicationOnly = false;  // the 確認申請書's only (not the 概要書's)
  };
  std::map<std::string, std::string> values;
  std::vector<Row> rows;
  bool newBuilding = false;
  std::vector<std::map<std::string, std::string>> storeys;  // docs/294: the fifth face's values, one map per storey
};
PermitFormTransfer permitFormTransfer(const Document& document, bool applyArea);

// One face of a form as a sheet's table: its title (「確認申請書（第二面）」), the items in the order and the words of the 様式
// (e-Gov 施行規則 別記様式), each with what is written in it: the value, 「未入力」 where the form asks for one and none is given,
// empty where the item is written only when it applies (代理者・その他の設計者 ...).
struct PermitFormFace {
  std::string title;
  draw::Table table;
  std::vector<std::string> missing;  // the items still 未入力 (「第二面 1 建築主 ニ 住所」 ...)
};
// The 確認申請書's faces (第五面 one per storey) then the 建築計画概要書's first and second faces. The 概要書's 第三面 (付近見取図・
// 配置図) is a drawing: the set draws it (permitSummaryThirdFaceTitle).
std::vector<PermitFormFace> permitApplicationFaces(const Document& document);
extern const char* const kPermitSummaryThirdFace;  // 「建築計画概要書（第三面）」
// Where the 様式's words were read, for the sheets' notes and the record.
extern const char* const kPermitFormSource;

}  // namespace sbr::doc
