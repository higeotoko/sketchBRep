// Lane mcpgap1 (docs/lanes/mcpgap1.md): permit_intake_review's 'submission' (included in CommandApi.cpp's namespace).

// The names handed in: 'files' as given, else the folder's.
std::optional<std::vector<std::string>> submissionFilesOf(const json& a) {
  if (a.contains("files") && a.contains("folder")) throw ApiError("'folder' か 'files' のどちらか 1 つを渡します（両方だと、どちらを見たのか分からなくなります）");
  if (a.contains("files")) {
    std::vector<std::string> names;
    for (const json& f : a.at("files")) {
      if (!f.is_string()) throw ApiError("'files' はファイル名の文字の並びです（例：[\"配置図.pdf\", \"確認申請書.docx\"]）");
      names.push_back(f.get<std::string>());
    }
    return names;
  }
  if (!a.contains("folder")) return std::nullopt;
  const std::string folder = text(a, "folder");
  auto files = doc::submissionFiles(folder);
  if (!files) throw ApiError("提出フォルダを読めません：" + folder + "。アプリが動いているパソコンにある、読めるフォルダを渡します（ファイル名が分かっていれば 'files' でも照合できます）");
  return files;
}

json submissionJson(const doc::Document& document, const std::optional<std::vector<std::string>>& sheets, const std::string& sheetsError,
                    const std::optional<std::vector<std::string>>& files, bool wholeFloorForFee) {
  json rows = json::array();
  for (const auto& r : doc::submissionRows(document, sheets, sheetsError, files, wholeFloorForFee)) {
    json row = {{"name", r.name}, {"model", r.model}, {"sheets", r.sheets}, {"delivery", r.delivery}, {"files", r.files}, {"note", r.note}};
    if (!r.modelDetail.empty()) row["model_detail"] = r.modelDetail;
    rows.push_back(std::move(row));
  }
  json out = {{"rows", std::move(rows)}};
  if (files) out["files_seen"] = files->size();
  return out;
}
