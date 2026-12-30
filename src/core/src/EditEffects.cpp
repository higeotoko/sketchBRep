// Lane effects1 (docs/lanes/effects1.md). See EditEffects.h.
#include "sbr/doc/EditEffects.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <future>
#include <iterator>
#include <map>
#include <set>

#include <Bnd_Box.hxx>
#include <Standard_Failure.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/draw/SheetCheck.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

constexpr const char* kPermit = "permit_checks";
constexpr const char* kSheets = "check_drawing_set";

// The grid lines of a row's things, when they are few enough to be a place.
std::string placeOf(const Document& document, const std::vector<ObjectId>& ids) {
  if (ids.empty() || ids.size() > 2) return {};
  std::string out;
  std::set<std::string> said;
  for (const ObjectId& id : ids) {
    const Object* o = document.find(id);
    if (!o || o->shape.IsNull()) continue;
    const Bnd_Box b = document.worldBounds(*o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    const std::string at = gridPlace(document, gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, (lo.Z() + hi.Z()) / 2));
    if (!at.empty() && said.insert(at).second) out += (out.empty() ? "" : "、") + at;
  }
  return out;
}

std::string withoutDigits(const std::string& s) {
  std::string out;
  for (const char c : s)
    if (!(c >= '0' && c <= '9') && c != '.' && c != ',' && c != '-') out += c;
  return out;
}

// Rows of one name told apart by the first thing each is about (a number in the order alone would shift when one goes).
void numberTheSame(std::vector<EffectRow>& rows) {
  std::map<std::string, int> count;
  for (const EffectRow& r : rows) ++count[r.id];
  std::map<std::string, int> seen;
  for (EffectRow& r : rows) {
    if (count[r.id] > 1 && !r.ids.empty()) r.id += "|" + r.ids.front();
    if (const int n = ++seen[r.id]; n > 1) r.id += "#" + std::to_string(n);
  }
}

void stageRows(const Document& document, int stage, bool drawn, std::vector<EffectRow>& out) {
  std::vector<EffectRow> rows;
  for (const PermitCheck& c : permitChecks(document, stage, drawn)) {
    const std::string id = "stage" + std::to_string(stage) + "|" + c.item;
    const int rank = permitRowRank(c.state, c.attention);
    if (c.parts.empty()) {
      rows.push_back({id, kPermit, stage, c.item, c.state, rank > 0 ? placeOf(document, c.targets) : std::string(), c.details, c.targets, rank});
      continue;
    }
    // (a row of several places: each on its own, or one gone and one come would read as a change of the row's words)
    for (const PermitCheck::Part& p : c.parts)
      rows.push_back({id + "|" + p.key, kPermit, stage, c.item + "：" + p.title, c.state, std::string(), p.details, p.ids, rank});
  }
  numberTheSame(rows);
  std::move(rows.begin(), rows.end(), std::back_inserter(out));
}

std::string severityWords(const std::string& severity) { return severity == "error" ? "要修正" : "要確認"; }

void modelRows(const Document& document, std::vector<EffectRow>& out) {
  std::set<std::string> fits;  // told by stage 3's 納まらない所 already
  for (const SiteFit& f : siteFits(document))
    if (siteFitListed(f)) fits.insert(f.kind);
  std::vector<EffectRow> rows;
  const json findings = json::parse(drawingSetModelFindings(document), nullptr, false);
  if (!findings.is_array()) return;
  for (const json& f : findings) {
    const std::string kind = f.value("kind", std::string());
    if (fits.count(kind)) continue;
    EffectRow r;
    r.source = kSheets;
    r.title = kind;
    r.state = severityWords(f.value("severity", std::string("warning")));
    r.text = f.value("text", std::string());
    r.rank = 2;
    const auto take = [&](const json& v) {
      if (v.is_string() && document.find(v.get<std::string>())) r.ids.push_back(v.get<std::string>());
    };
    for (const char* key : {"ids", "walls", "members", "roof", "wall", "stair", "beam", "frame"}) {
      const auto v = f.find(key);
      if (v == f.end()) continue;
      if (v->is_array()) for (const json& one : *v) take(one);
      else take(*v);
      if (!r.ids.empty()) break;
    }
    // (a finding of several things keeps its name while things join or leave it: its text says how many)
    r.id = "model|" + kind + (r.ids.size() == 1 ? "|" + r.ids.front() : f.contains("level") && f["level"].is_string() ? "|" + f["level"].get<std::string>()
                              : f.contains("mark") && f["mark"].is_string() ? "|" + f["mark"].get<std::string>() : std::string());
    r.where = placeOf(document, r.ids);
    rows.push_back(std::move(r));
  }
  numberTheSame(rows);
  std::move(rows.begin(), rows.end(), std::back_inserter(out));
}

void sheetRows(const Document& document, std::vector<EffectRow>& out) {
  DrawingSetSpec spec;
  spec.purpose = drawingChoices(document).drawingSetPurpose;
  spec.cache = sharedDrawingSetCache();
  const auto set = drawingSet(document, spec);
  if (!set) throw std::runtime_error(set.error());
  std::vector<EffectRow> rows;
  const auto put = [&](std::size_t sheet, const std::string& kind, const std::string& severity, const std::string& text, const std::string& other) {
    const std::string name = sheet < set->names.size() ? set->names[sheet] : std::string("図面一式");
    EffectRow r;
    r.source = kSheets;
    r.title = name + "：" + kind;
    r.state = severityWords(severity);
    r.text = text + (other.empty() ? "" : "（" + other + "）");
    r.id = "sheet|" + name + "|" + kind + "|" + r.text;
    r.rank = 2;
    rows.push_back(std::move(r));
  };
  for (const DrawingSetFinding& f : checkDrawingSetContents(document, *set)) put(f.sheet, f.kind, f.severity, f.text, f.other);
  const auto found = draw::checkSheets(set->sheets, std::vector<char>(set->sheets.size(), 1));
  for (std::size_t i = 0; i < found.size(); ++i)
    for (const draw::SheetFinding& f : found[i]) put(i, f.kind, drawingFindingSeverity(f.kind), f.text, f.other);
  numberTheSame(rows);
  std::move(rows.begin(), rows.end(), std::back_inserter(out));
}

const char* const kNames[] = {"", "Quick", "Stages", "All"};
std::string keptName(EffectLevel level) { return std::string("edit_effects:") + kNames[static_cast<int>(level) + 1]; }

std::shared_ptr<const EffectReading> readNow(const Document& document, EffectLevel level) {
  const auto from = std::chrono::steady_clock::now();
  auto out = std::make_shared<EffectReading>();
  const auto part = [&](const std::string& name, const std::string& ids, const auto& read) {
    const std::size_t before = out->rows.size();
    std::string why;
    try {
      read();
      return;
    } catch (const KeptStopped&) {
      throw;  // the reader was told to stop
    } catch (const std::exception& e) {
      why = e.what();
    } catch (const Standard_Failure&) {
      why = "形の計算で止まりました";
    }
    out->rows.resize(before);
    out->notLooked.push_back(name + "（読めませんでした：" + why + "）");
    out->unread.push_back(ids);
  };
  const bool drawn = level != EffectLevel::Quick;
  // the light ones first, what draws last
  for (const int stage : {2, 6, 4, 5, 1, 9, 3, 8, 7})
    part("工程 " + std::to_string(stage), "stage" + std::to_string(stage) + "|", [&] { stageRows(document, stage, drawn, out->rows); });
  part("モデルの点検（check_drawing_set の model）", "model|", [&] { modelRows(document, out->rows); });
  if (drawn) {
    part("工程 10", "stage10|", [&] { stageRows(document, 10, true, out->rows); });
  } else {
    out->notLooked.push_back("工程 7 の、見付面積の入力と算定図の照らし合わせ");
    out->notLooked.push_back("工程 10（立面・断面、高さ制限・日影）");
  }
  if (level == EffectLevel::All) part("図面一式の点検", "sheet|", [&] { sheetRows(document, out->rows); });
  else out->notLooked.push_back("図面一式の紙の点検（文字の重なり・凡例など）");
  out->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
  return out;
}

std::vector<std::string> linesOf(const std::string& text) {
  std::vector<std::string> out;
  std::size_t from = 0;
  while (from <= text.size()) {
    const std::size_t end = std::min(text.find('\n', from), text.size());
    if (end > from) out.push_back(text.substr(from, end - from));
    from = end + 1;
  }
  return out;
}

EffectChange changeOf(const EffectRow& before, const EffectRow& after) {
  constexpr std::size_t kMost = 3;
  EffectChange c{before, after, {}, {}};
  const auto a = linesOf(before.text), b = linesOf(after.text);
  const std::set<std::string> inA(a.begin(), a.end()), inB(b.begin(), b.end());
  for (const std::string& l : a)
    if (!inB.count(l) && c.was.size() < kMost) c.was.push_back(l);
  for (const std::string& l : b)
    if (!inA.count(l) && c.is.size() < kMost) c.is.push_back(l);
  return c;
}
}  // namespace

const std::vector<std::string>& permitAsideStates() {
  static const std::vector<std::string> kStates{"対象外", "参考", "参考値", "参考（以上）", "試算", "該当なし", "該当部位なし", "なし", "計算値", "照合(参考)"};
  return kStates;
}
const std::vector<std::string>& permitDoneStates() {
  static const std::vector<std::string> kStates{"参考値内", "参考値以上", "参考値あり", "確認材料あり", "照合資料あり", "適合", "足りる", "満たす", "あり", "不要（入力）", "OK"};
  return kStates;
}
int permitRowRank(const std::string& state, bool attention) {
  if (attention) return 2;
  const auto in = [&](const std::vector<std::string>& list) { return std::find(list.begin(), list.end(), state) != list.end(); };
  static const std::string kDone = "済み";
  if (in(permitAsideStates()) || in(permitDoneStates()) ||
      (state.size() >= kDone.size() && state.compare(state.size() - kDone.size(), kDone.size(), kDone) == 0))
    return 0;
  return 1;
}

std::shared_ptr<const EffectReading> effectsRead(const Document& document, EffectLevel level) {
  const auto kept = document.keptAlready<std::shared_ptr<const EffectReading>>(keptName(level));
  return kept ? *kept : nullptr;
}

std::shared_ptr<const EffectReading> readEffects(const Document& document, EffectLevel level) {
  if (level == EffectLevel::All) return readNow(document, level);
  return document.kept<std::shared_ptr<const EffectReading>>(keptName(level), [&] { return readNow(document, level); });
}

EditEffects compareEffects(const EffectReading& before, const EffectReading& after) {
  EditEffects out;
  std::map<std::string, const EffectRow*> old;
  // (a part one of the two could not read is not compared: its rows are not gone)
  const auto compared = [&](const EffectRow& r) {
    for (const auto* list : {&before.unread, &after.unread})
      for (const std::string& u : *list)
        if (r.id.compare(0, u.size(), u) == 0) return false;
    return true;
  };
  for (const EffectRow& r : before.rows)
    if (compared(r)) old.emplace(r.id, &r);
  std::vector<std::pair<const EffectRow*, const EffectRow*>> pairs;
  std::vector<const EffectRow*> come;
  for (const EffectRow& r : after.rows) {
    if (!compared(r)) continue;
    const auto it = old.find(r.id);
    if (it == old.end()) {
      come.push_back(&r);
      continue;
    }
    pairs.push_back({it->second, &r});
    old.erase(it);
  }
  // A row whose name has a figure or a place in it (「開口 3 個」, a thing that does not fit, moved with its wall): the same one when it
  // is of the same check and says the same but for the figures, about the same things.
  const auto kindOf = [](const EffectRow& r) { return r.source + std::to_string(r.stage) + withoutDigits(r.title); };
  for (const EffectRow* r : come) {
    const auto it = std::find_if(old.begin(), old.end(), [&](const auto& o) {
      const EffectRow& b = *o.second;
      return kindOf(b) == kindOf(*r) && b.ids == r->ids && withoutDigits(b.text) == withoutDigits(r->text);
    });
    if (it != old.end()) {
      pairs.push_back({it->second, r});
      old.erase(it);
    } else if (r->rank > 0) {
      out.added.push_back(*r);
    }
  }
  for (const auto& [id, r] : old)
    if (r->rank > 0) out.gone.push_back(*r);
  for (const auto& [b, a] : pairs) {
    if (b->rank == a->rank && b->state == a->state && b->text == a->text) continue;
    EffectChange c = changeOf(*b, *a);
    (a->rank > b->rank ? out.worse : a->rank == 0 && b->rank > 0 ? out.better : out.changed).push_back(std::move(c));
  }
  // the gravest first; what the model itself says before what is only read
  const auto graver = [](const EffectRow& x, const EffectRow& y) { return x.rank != y.rank ? x.rank > y.rank : x.stage < y.stage; };
  std::stable_sort(out.added.begin(), out.added.end(), graver);
  std::stable_sort(out.gone.begin(), out.gone.end(), graver);
  // (the wall quantity's and the structure's rows first: what an edit of a wall is asked about)
  const auto weight = [](const EffectChange& c) { return c.after.stage == 7 ? 0 : c.after.stage == 8 ? 1 : c.after.stage > 0 ? 2 : 3; };
  for (auto* list : {&out.worse, &out.better, &out.changed})
    std::stable_sort(list->begin(), list->end(), [&](const EffectChange& x, const EffectChange& y) {
      return x.after.rank != y.after.rank ? x.after.rank > y.after.rank : weight(x) < weight(y);
    });
  out.notLooked = after.notLooked;
  for (const std::string& n : before.notLooked)
    if (std::find(out.notLooked.begin(), out.notLooked.end(), n) == out.notLooked.end()) out.notLooked.push_back("前のモデルの " + n);
  return out;
}
// Lane guide2.
namespace {
constexpr const char* kFrame = "edit_effects:frame";
std::shared_ptr<const EffectReading> frameReading(const Document& document) {
  return document.kept<std::shared_ptr<const EffectReading>>(kFrame, [&]() -> std::shared_ptr<const EffectReading> {
    const auto from = std::chrono::steady_clock::now();
    auto out = std::make_shared<EffectReading>();
    for (const int stage : {7, 8}) {
      const std::size_t before = out->rows.size();
      const auto unread = [&](const std::string& why) {
        out->rows.resize(before);
        out->notLooked.push_back("工程 " + std::to_string(stage) + "（読めませんでした：" + why + "）");
        out->unread.push_back("stage" + std::to_string(stage) + "|");
      };
      try {
        stageRows(document, stage, false, out->rows);
      } catch (const KeptStopped&) {
        throw;
      } catch (const std::exception& e) {
        unread(e.what());
      } catch (const Standard_Failure&) {
        unread("形の計算で止まりました");
      }
    }
    out->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
    return out;
  });
}
}  // namespace

void carryFrameChecks(const Document& from, const Document& to) {
  if (const auto read = from.keptAlready<std::shared_ptr<const EffectReading>>(kFrame))
    to.kept<std::shared_ptr<const EffectReading>>(kFrame, [&] { return *read; });
}

EditEffects compareFrameChecks(const Document& before, const Document& after, const std::atomic<bool>* stop) {
  auto was = std::async(std::launch::async, [&before, stop] {  // the two are models of their own
    const KeptStopScope scope(stop);
    return frameReading(before);
  });
  const KeptStopScope scope(stop);
  const auto is = frameReading(after);
  return compareEffects(*was.get(), *is);
}

std::string frameCheckWords(const EditEffects& e, std::size_t most) {
  if (e.none())
    return e.notLooked.empty() ? "壁量・筋かい・柱の上下の金物・梁の点検は、動かす前と同じです"
                               : "壁量・筋かい・柱の上下の金物・梁の点検に、読めなかった所があります（未評価）";
  std::string words;
  const auto put = [&](const char* head, const std::vector<std::string>& titles) {
    if (titles.empty()) return;
    words += (words.empty() ? "" : "。") + std::string(head);
    for (std::size_t i = 0; i < titles.size() && i < most; ++i) words += (i ? "、" : "") + titles[i];
    if (titles.size() > most) words += " ほか " + std::to_string(titles.size() - most) + " 件";
  };
  const auto name = [](const EffectRow& r, const std::string& state) {
    return "「" + r.title + "」" + (r.where.empty() ? "" : "（" + r.where + "）") + (state.empty() ? "" : " " + state);
  };
  std::vector<std::string> more, less, other;
  for (const auto& r : e.added) more.push_back(name(r, r.state));
  for (const auto& c : e.worse) more.push_back(name(c.after, c.before.state == c.after.state ? c.after.state : c.before.state + " → " + c.after.state));
  for (const auto& r : e.gone) less.push_back(name(r, ""));
  for (const auto& c : e.better) less.push_back(name(c.after, c.after.state));
  for (const auto& c : e.changed) other.push_back(name(c.after, c.before.state == c.after.state ? "" : c.before.state + " → " + c.after.state));
  put("点検で、見る所が増えました：", more);
  put("見る所が減りました：", less);
  put("値や中身が変わりました：", other);
  return words;
}

}  // namespace sbr::doc
