#pragma once

// Lane septic (docs/lanes/septic.md): a house whose sewage does not go to a public sewer with a treatment plant has a
// septic tank (法第31条第2項: 屎尿浄化槽; 令第35条: 合併処理浄化槽). What the permit shows of it (建築基準法施行規則
// 第1条の3 第4項 表一（四）, e-Gov 2026-11-24 施行の版, read 2026-12-20):
// - 配置図「浄化槽の位置及び当該浄化槽からの放流水の放流先又は放流方法」(and 表一（十八）浄化槽法第3条の2第1項: the same
//   放流先又は放流方法),
// - 浄化槽の仕様書「浄化槽の汚物処理性能」「浄化槽の処理対象人員及びその算出方法」「浄化槽の処理方式」「浄化槽の各槽の有効容量」,
// - 浄化槽の構造詳細図「浄化槽の構造」.
// The tank is given with the site's drainage (SiteDrainage::septicTanks, set_site_drainage), with the choice of public
// sewer or septic tank (SiteDrainage::disposal). Its performance is compared with 令第32条第1項 (the table by area and
// number of people, and 第二号 the coliform count) only when the person gives the figures and the area; the number of
// people is the person's, beside a reference by JIS A 3302 (the 2000 edition, as a 特定行政庁 quotes it; 昭和44年建設省告示第3184号
// refers to it). None of it says the design passes.

#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Mep.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;

// public_sewer / septic as given; with nothing chosen, public_sewer when a public sewer (its main or a 公共ます) is
// given, else "".
std::string sewageDisposalOf(const Document& document);

// 令第32条第1項第一号の表: the performance asked for, by the area (zone) and the number of people.
struct SepticRequirement {
  bool known = false;
  double minRemoval = 0;  // 生物化学的酸素要求量の除去率 (%) 以上
  double maxBod = 0;      // 放流水の生物化学的酸素要求量 (mg/L) 以下
  std::string words;      // the row in words
};
SepticRequirement septicRequirement(const std::string& zone, std::optional<double> people);
// 令第32条第1項第二号: 放流水に含まれる大腸菌数 800 コロニー形成単位/mL 以下.
constexpr double kSepticColiformMax = 800.0;
std::string septicZoneLabel(const std::string& zone);

// JIS A 3302-2000 表 2-イ 住宅: A ≤ 130 m² → 5, A > 130 m² → 7 (A: 延べ面積), as 静岡県 住安第3117号 (令和3年2月1日) quotes it; the
// 130 may be raised or lowered by the area's average house (静岡県: 145). A reference only (the JIS itself is not read; 令和8年7月3日
// 国住指第191号 lets a house take the mean with the area's own average). Lane lawaudit1: the 1988 edition's formula before.
struct SepticPeopleReference {
  std::optional<double> people;
  double area = 0;  // m²
  std::string words;
};
SepticPeopleReference septicPeopleReference(const Document& document);

// The words for a tank: 浄化槽 (No.1) / 浄化槽 1.
std::string septicTankLabel(const SepticTank& tank, int index, int count);

// The rows of mepReview for the sewage's end: the choice, then (a septic tank) each thing 表一（四） names.
std::vector<MepReviewRow> septicReview(const Document& document);

extern const char* const kSepticSpecTitle;  // 浄化槽の仕様書
draw::Table septicSpecTable(const Document& document);

// For plumbing_info: {disposal, tanks [...as given, requirement, performance], people_reference, basis}.
std::string septicInfoJson(const Document& document);

}  // namespace sbr::doc
