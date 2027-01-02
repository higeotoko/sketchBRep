#pragma once

// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): what only the screen showed, for MCP too (kept out of CommandApi.cpp, which only
// names the commands).
#include <string>

#include <nlohmann/json.hpp>

namespace sbr::doc {
class Document;
}

namespace sbr::api::reads {

// compare_combined_height: 高さ制限の合成 › 照合. Throws std::runtime_error with what to give.
nlohmann::json combinedHeight(const doc::Document& document, const nlohmann::json& args);
// The rows of check_frame as UTF-8 CSV (BOM), as 架構チェック › 結果をCSVに保存.
std::string frameCheckCsv(const nlohmann::json& result);
// permit_form_transfer: the table of 確認申請のWord様式's window.
nlohmann::json permitForm(const doc::Document& document, const nlohmann::json& args);

}  // namespace sbr::api::reads
