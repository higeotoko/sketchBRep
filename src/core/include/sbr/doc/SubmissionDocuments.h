#pragma once

// Lane mcpgap1 (docs/lanes/mcpgap1.md): ファイル › 提出図書を照合's first table (was the window's alone): each paper to hand
// in, against the drawing set's sheets and the submission folder's files, both by name only. A candidate is not a check
// of what the paper says.

#include "sbr/doc/Document.h"

#include <optional>
#include <string>
#include <vector>

namespace sbr::doc {

struct SubmissionRow {
  std::string name;
  std::string model;     // what the drawing set gives: 未照合 / 提出ファイルで確認 / 該当図面なし / N枚の候補 / 図面一式を確認できません / the fee
  std::string delivery;  // what the folder gives: 未照合 / 該当時に確認 / 候補ファイルなし / N件の候補
  std::string note;      // 確認事項
  bool conditional = false;           // asked for in some cases only
  std::vector<std::string> sheets;    // the sheets' names that stand for it
  std::vector<std::string> files;     // the folder's files that stand for it
  std::string modelDetail;            // the fee's bracket and note, or why the set could not be made
};

// `sheets`: the drawing set's names (none: not looked at yet), `sheetsError`: why it could not be made; `files`: the
// folder's names (none: no folder chosen); `wholeFloorForFee` as intakeReview.
std::vector<SubmissionRow> submissionRows(const Document& document, const std::optional<std::vector<std::string>>& sheets,
                                          const std::string& sheetsError, const std::optional<std::vector<std::string>>& files,
                                          bool wholeFloorForFee);

// The folder's papers (PDF, Word, Excel; not its sub-folders), by name; none when it is not a folder that can be read.
std::optional<std::vector<std::string>> submissionFiles(const std::string& folder);

}  // namespace sbr::doc
