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
    std::string outlineKey, outlineValue;  // lane forms2: a 案's row (state 案（未確認）): the field and value that confirm it
  };
  std::map<std::string, std::string> values;
  std::vector<Row> rows;
  bool newBuilding = false;
  std::vector<std::map<std::string, std::string>> storeys;  // docs/294: the fifth face's values, one map per storey
  // Lane forms2 (docs/lanes/forms2.md): what the model and the inputs suggest for an item the person decides and has not
  // given (第二面 3ト・5ト, 第四面 7, the heights): written on the forms' sheets with 「（案）」, never in `values` (the Word
  // forms write the person's values only). `valueKey` the value's key as in `values` (a check box: "check_..." = "1"),
  // `outlineKey` / `outlineValue` the project outline's field that confirms it (set_project_outline), `basis` its source.
  struct Proposal {
    std::string valueKey, value, label, outlineKey, outlineValue, basis;
  };
  std::vector<Proposal> proposals;
};
// `sheetNames`: the drawing set's sheets, for the 設計図書 of 第二面 3ト・5ト (none: the drawing list is named alone);
// `purpose`: the set's (submit / keep: its list's title).
// Lane sheeteyes1: 「その他の区域、地域、地区又は街区」 as the 申請書 and the 計画概要 both write it: the words given, 法第22条区域 where
// the 防火地域 field says it, the 地区計画 and the 高度地区. Empty: nothing known.
std::string permitOtherZones(const Document& document);
PermitFormTransfer permitFormTransfer(const Document& document, bool applyArea, const std::vector<std::string>& sheetNames = {},
                                      const std::string& purpose = {});
// The 案 of 第二面 3ト・5ト: the drawing list (its title by the set's purpose) and the kinds of drawings on it (意匠図・構造図・
// 設備図, from the sheets' names; none given: the list alone).
std::string permitDesignDocumentsProposal(const std::vector<std::string>& sheetNames, const std::string& purpose);

// One face of a form as a sheet's table: its title (「確認申請書（第二面）」), the items in the order and the words of the 様式
// (e-Gov 施行規則 別記様式), each with what is written in it: the value, 「未入力」 where the form asks for one and none is given,
// empty where the item is written only when it applies (代理者・その他の設計者 ...).
struct PermitFormFace {
  std::string title;
  draw::Table table;
  std::vector<std::string> missing;  // the items still 未入力 (「第二面 1 建築主 ニ 住所」 ...)
  std::vector<std::string> missingKeys;  // lane wallsfirst2: the values they are made of that are not given (keys of `values`)
  // Lane forms2: the items written as 案（未確認）, named as `missing` names them, with what is written and the outline's field
  // and value that confirm it.
  struct Proposed {
    std::string item, value, key, keyValue, basis;
  };
  std::vector<Proposed> proposed;
};
// The 確認申請書's faces (第五面 one per storey) then the 建築計画概要書's first and second faces. The 概要書's 第三面 (付近見取図・
// 配置図) is a drawing: the set draws it (permitSummaryThirdFaceTitle). `sheetNames` / `purpose` as permitFormTransfer.
std::vector<PermitFormFace> permitApplicationFaces(const Document& document, const std::vector<std::string>& sheetNames = {},
                                                   const std::string& purpose = {});
extern const char* const kPermitSummaryThirdFace;  // 「建築計画概要書（第三面）」
// Where the 様式's words were read, for the sheets' notes and the record.
extern const char* const kPermitFormSource;

}  // namespace sbr::doc
