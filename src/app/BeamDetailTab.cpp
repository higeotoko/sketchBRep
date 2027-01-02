// Lane beam2 (docs/lanes/structurecalc.md): see BeamDetailTab.h. One row per span: the largest ratio of the bending (where the section is cut and
// where it is not), of the shear at the ends and of the たわみ, with the formulas and their numbers under the table. The inputs are one
// undo step when 「入力を反映」 is pressed. An empty cell is 未入力: nothing is guessed.
#include "BeamDetailTab.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <initializer_list>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Messages.h"
#include "NumberFields.h"
#include "TableColumns.h"
#include "sbr/doc/BeamDetailCheck.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/Modeler.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.trimmed().toStdString(); }
QString word(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_string() ? q(j.at(key).get<std::string>()) : QString(); }
QString given(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_number() ? QString::number(j.at(key).get<double>(), 'g', 10) : QString(); }
json part(const json& j, const char* key) { return j.is_object() && j.contains(key) ? j.at(key) : json::object(); }
QString statusWord(const std::string& status) {
  return status == "within" ? QStringLiteral("参考値内") : status == "over" ? QStringLiteral("外れる") : QStringLiteral("未評価");
}
QString joined(const json& list) {
  QStringList out;
  for (const auto& t : list) out << q(t.get<std::string>());
  return out.join(QStringLiteral("／"));
}
constexpr const char* kTr = "MainWindow";
QString tr(const char* text) { return QCoreApplication::translate(kTr, text); }

// The fields of each rule of what is cut out of a beam (lane windbeam1: the 根太・垂木・渡りあご and the bolts too).
const std::vector<std::pair<const char*, std::vector<const char*>>>& cutFields() {
  static const std::vector<const char*> all = {"across_mm", "down_mm", "loss", "weak_loss", "area_loss", "least_depth_mm", "source"};
  static const std::vector<std::pair<const char*, std::vector<const char*>>> list = {{"beam_side", all}, {"post_top", all}, {"joist", all}, {"rafter", all}, {"crossing", all}, {"bolt", {"diameter_mm", "from_top_mm", "source"}}};
  return list;
}

struct Page {  // what the two pages share while the window is open
  doc::Modeler& modeler;
  QLabel* message = nullptr;
  QLabel* summary = nullptr;
  QTableWidget *table = nullptr, *joints = nullptr, *places = nullptr, *limits = nullptr, *walls = nullptr, *together = nullptr;
  QPlainTextEdit* detail = nullptr;
  std::map<std::string, QLineEdit*> fields = {};
  json result = json::object();
  std::vector<std::pair<std::size_t, std::size_t>> rows = {};  // the beam and the span of each row

  // The largest ratio of a kind of check in a span, "未" when nothing could be worked out.
  static QString cell(const json& span, const std::string& what, const std::string& term) {
    const json* most = nullptr;
    for (const auto& c : span.at("checks"))
      if (c.at("what") == what && c.value("name", std::string()) != "梁のせん断" && (term.empty() || c.at("term") == term) && (!most || c.at("ratio").get<double>() > most->at("ratio").get<double>())) most = &c;
    return most ? QString::number(most->at("ratio").get<double>(), 'f', 2) + QStringLiteral("（") + word(*most, "where") + QStringLiteral("）") : QStringLiteral("—");
  }
  static QString words(const json& beam, const json& span) {
    QStringList lines{q(beam.at("storey").get<std::string>()) + QStringLiteral(" ") + word(beam, "name") + QStringLiteral("　") + word(beam, "place") +
                      QStringLiteral("　支えの間 %1：%2〜%3（%4 mm）　").arg(span.at("index").get<int>()).arg(span.at("from_mm").get<double>(), 0, 'f', 0).arg(span.at("to_mm").get<double>(), 0, 'f', 0).arg(span.at("span_mm").get<double>(), 0, 'f', 0) +
                      statusWord(span.at("status").get<std::string>())};
    if (!span.at("missing").empty()) lines << QStringLiteral("足りない物：") + joined(span.at("missing"));
    if (!span.at("warnings").empty()) lines << QStringLiteral("注意：") + joined(span.at("warnings"));
    if (beam.at("timber").is_string()) lines << QStringLiteral("材：") + word(beam, "timber");
    for (const auto& p : span.at("places")) lines << QStringLiteral("欠き取り ") + word(p, "text");
    if (span.at("walls").is_object()) lines << QStringLiteral("梁に載る耐力壁 ") + word(span.at("walls"), "text");
    if (span.at("ends").is_object())
      lines << QStringLiteral("始端 ") + word(span.at("ends").at("start"), "text") << QStringLiteral("終端 ") + word(span.at("ends").at("end"), "text");
    if (span.contains("deflection")) lines << word(span.at("deflection"), "text");
    std::string label;
    for (const auto& c : span.at("checks")) {
      if (c.at("label") != label) {
        label = c.at("label").get<std::string>();
        lines << QStringLiteral("【") + q(label) + QStringLiteral("】") + word(c, "formula");
      }
      lines << QStringLiteral("　") + (c.at("status") == "over" ? QStringLiteral("× ") : QString()) + word(c, "text");
    }
    return lines.join(QLatin1Char('\n'));
  }

  void fill() {
    result = json::parse(doc::chainAnswer(modeler.document(), "beam_details"));
    const auto& c = result.at("counts");
    summary->setText(tr("この表の検定で、梁：参考値内 %1・外れる %2・未評価 %3　積雪：%4\n%5%6")
                         .arg(c.at("within").get<int>()).arg(c.at("over").get<int>()).arg(c.at("not_evaluated").get<int>())
                         .arg(word(result, "snow"), word(result, "notice"), result.at("wall_missing").empty() ? QString() : tr("\n耐力壁：") + joined(result.at("wall_missing"))));
    table->setRowCount(0);
    rows.clear();
    const auto& beams = result.at("beams");
    for (std::size_t b = 0; b < beams.size(); ++b)
      for (std::size_t i = 0; i < beams[b].at("spans").size(); ++i) {
        const json &beam = beams[b], &span = beam.at("spans")[i], &sec = beam.at("section");
        double least = 1;
        bool open = false;
        for (const auto& p : span.at("places"))
          if (p.at("factor").is_number()) least = std::min(least, p.at("factor").get<double>());
          else open = true;
        const QStringList cells{word(beam, "storey"), word(beam, "name"), word(beam, "place"), QStringLiteral("%1×%2").arg(sec.at("width_mm").get<double>(), 0, 'f', 0).arg(sec.at("depth_mm").get<double>(), 0, 'f', 0),
                                statusWord(span.at("status").get<std::string>()), QString::number(span.at("span_mm").get<double>(), 'f', 0), open ? tr("未入力") : QString::number(least, 'f', 2),
                                span.at("walls").is_object() ? QStringLiteral("%1").arg(span.at("walls").at("moment_knm").get<double>(), 0, 'f', 2) : QStringLiteral("—"),
                                cell(span, "bending", "long"), cell(span, "bending", "short"), cell(span, "shear", "long"), cell(span, "shear", "short"), cell(span, "deflection", ""),
                                joined(span.at("missing"))};
        const int r = table->rowCount();
        table->insertRow(r);
        for (int k = 0; k < cells.size(); ++k) {
          auto* item = new QTableWidgetItem(cells[k]);
          if (k == cells.size() - 1) item->setToolTip(cells[k]);
          table->setItem(r, k, item);
        }
        rows.emplace_back(b, i);
      }
    table->setWordWrap(false);
    table->resizeColumnsToContents();
    const int last = table->columnCount() - 1;
    table->setColumnWidth(last, std::min(table->columnWidth(last), 360));
    if (table->rowCount() > 0) table->setCurrentCell(0, 0);
    showDetail();
  }
  void showDetail() {
    const int r = table->currentRow();
    if (r < 0 || r >= static_cast<int>(rows.size())) return detail->clear();
    const auto& [b, i] = rows[static_cast<std::size_t>(r)];
    detail->setPlainText(words(result.at("beams")[b], result.at("beams")[b].at("spans")[i]));
  }

  static QComboBox* combo(QTableWidget* t, int r, int c) { return qobject_cast<QComboBox*>(t->cellWidget(r, c)); }
  static std::string chosen(QTableWidget* t, int r, int c) { return s(combo(t, r, c)->currentData().toString()); }
  static QString text(QTableWidget* t, int r, int c) { return t->item(r, c) ? t->item(r, c)->text() : QString(); }
  static void pick(QTableWidget* t, int r, int c, const std::vector<std::pair<QString, QString>>& list, const QString& now) {
    auto* box = new QComboBox;
    for (const auto& [words, key] : list) box->addItem(words, key);
    if (!now.isEmpty() && box->findData(now) < 0) box->addItem(now, now);
    box->setCurrentIndex(std::max(0, box->findData(now)));
    t->setCellWidget(r, c, box);
  }
  static int newRow(QTableWidget* t, int firstText, const QStringList& cells) {
    const int r = t->rowCount();
    t->insertRow(r);
    for (int c = 0; c < cells.size(); ++c) t->setItem(r, firstText + c, new QTableWidgetItem(cells[c]));
    return r;
  }
  // The words of a beam's key, or of an end's.
  QString nameOf(const std::string& key) const {
    std::string beamKey = key, tail;
    if (const auto last = key.rfind('/'); last != std::string::npos && last > 0 && (key.substr(last) == "/start" || key.substr(last) == "/end")) {
      const auto before = key.rfind('/', last - 1);
      if (before != std::string::npos) beamKey = key.substr(0, before), tail = key.substr(before + 1, last - before - 1) + (key.substr(last) == "/start" ? "・始端" : "・終端");
    }
    for (const auto& b : result.at("beams"))
      if (b.at("key") == beamKey) return word(b, "storey") + QStringLiteral(" ") + word(b, "name") + QStringLiteral(" ") + word(b, "place") + (tail.empty() ? QString() : tr("　支えの間 ") + q(tail));
    return q(key);
  }
  void addJoint(const std::string& key, const std::string& way, const json& size, const json& all) {
    const int r = newRow(joints, 2, {given(size, "depth_mm"), given(size, "width_mm"), way == "ae" ? given(size, "ae_mm2") : way == "hardware" ? given(all, "hardware_kn") : given(size, "b_mm"), given(size, "d_mm"),
                                     given(size, "a0_mm2"), word(all, "source")});
    std::vector<std::pair<QString, QString>> who = {{tr("梁に掛ける仕口（全部）"), QStringLiteral("beam")}, {tr("通し柱に差す仕口（全部）"), QStringLiteral("through_column")}, {tr("継手（全部）"), QStringLiteral("splice")},
                                                    {tr("隅の仕口（全部）"), QStringLiteral("corner")}};
    if (key.find(':') != std::string::npos) who.emplace_back(nameOf(key), q(key));
    pick(joints, r, 0, who, q(key));
    pick(joints, r, 1, {{tr("受ける部分の寸法"), QStringLiteral("size")}, {tr("受ける部分の寸法（円形）"), QStringLiteral("round")}, {tr("有効断面積 Ae mm²"), QStringLiteral("ae")}, {tr("金物の短期耐力 kN"), QStringLiteral("hardware")},
                        {tr("横架材の断面で見る"), QStringLiteral("section")}}, q(way));
  }
  void addPlace(const std::string& key, const json& p, const std::string& face, const json& cut) {
    const int r = newRow(places, 2, {given(p, "at_mm"), given(p, "along_mm"), face == "loss" ? given(p, "loss") : given(cut, "across_mm"), given(cut, "down_mm"), word(p, "source"), given(p, "weak_loss"), given(p, "area_loss")});
    pick(places, r, 0, {{nameOf(key), q(key)}}, q(key));
    pick(places, r, 1, {{tr("横（−側）から"), QStringLiteral("left")}, {tr("横（＋側）から"), QStringLiteral("right")}, {tr("上から"), QStringLiteral("top")}, {tr("下から"), QStringLiteral("bottom")}, {tr("失われる割合で（0 は欠き取り無し）"), QStringLiteral("loss")}}, q(face));
  }
  void addTogether(const std::string& key, const json& one) {
    const int r = newRow(together, 2, {word(one, "source")});
    pick(together, r, 0, {{nameOf(key), q(key)}}, q(key));
    pick(together, r, 1, {{tr("面材なし（1.15 倍。機械等級は 1 倍）"), QStringLiteral("none")}, {tr("構造用合板か同等以上の面材を張る（1.25 倍。機械等級は 1.15 倍）"), QStringLiteral("panel")}}, one.value("panel", false) ? QStringLiteral("panel") : QStringLiteral("none"));
  }
  void addLimit(const std::string& role, const std::string& time, const json& one) {
    const int r = newRow(limits, 2, {given(one, "ratio"), given(one, "abs_mm"), given(one, "creep")});
    pick(limits, r, 0, {{tr("床の梁"), QStringLiteral("floor")}, {tr("屋根など、床でない横架材"), QStringLiteral("roof")}}, q(role));
    pick(limits, r, 1, {{tr("長期・常時"), QStringLiteral("long")}, {tr("長期・積雪時"), QStringLiteral("long_snow")}, {tr("短期・積雪時"), QStringLiteral("short_snow")}}, q(time));
  }
  void takePublished() {
    const json p = result.at("published");
    int put = 0;
    const auto empty = [&](const std::string& prefix, std::initializer_list<const char*> keys) {
      return std::all_of(keys.begin(), keys.end(), [&](const char* key) { return fields.at(prefix + key)->text().trimmed().isEmpty(); });
    };
    for (const char* rule : {"beam_side", "post_top"}) {
      const std::string r = std::string(rule) + "_";
      if (!empty(r, {"across_mm", "down_mm", "loss", "weak_loss", "area_loss", "least_depth_mm", "source"})) continue;
      const json& one = p.at("notches").at(rule);
      fields.at(r + "loss")->setText(given(one, "loss")), fields.at(r + "area_loss")->setText(given(one, "area_loss")), fields.at(r + "source")->setText(word(one, "source"));
      ++put;
    }
    if (empty("sag_", {"other", "shallow", "deep", "depth_mm", "source"})) {
      const json &sag = p.at("sag_section"), &both = sag.at("both_and_post");
      fields.at("sag_other")->setText(given(sag, "other")), fields.at("sag_source")->setText(word(sag, "source"));
      for (const char* key : {"shallow", "deep", "depth_mm"}) fields.at(std::string("sag_") + key)->setText(given(both, key));
      ++put;
    }
    bool have = false;
    for (int r = 0; r < joints->rowCount(); ++r) have = have || chosen(joints, r, 0) == "beam";
    if (!have && p.contains("joints")) {
      const json& beam = p.at("joints").at("beam");
      for (const auto& size : beam.at("sizes")) addJoint("beam", "ae", size, beam);
      fitColumnsToContents(joints);
      ++put;
    }
    message->setText(put ? tr("公開スパン表の割合を空欄に入れました（法令の値ではありません）。確かめて「入力を反映」を押すと計算します。") : tr("もう入力があるので、何も変えていません。"));
  }
  void fillInputs() {
    const json in = result.at("input"), notches = part(in, "notches"), sag = part(in, "sag_section"), both = part(sag, "both_and_post");
    for (const auto& [rule, keys] : cutFields())
      for (const char* key : keys) fields[std::string(rule) + "_" + key]->setText(std::string(key) == "source" ? word(part(notches, rule), key) : given(part(notches, rule), key));
    fields["sag_other"]->setText(given(sag, "other"));
    fields["sag_source"]->setText(word(sag, "source"));
    for (const char* key : {"shallow", "deep", "depth_mm"}) fields[std::string("sag_") + key]->setText(given(both, key));
    for (auto* t : {joints, places, limits, walls, together}) t->setRowCount(0);
    for (const char* group : {"joints", "ends"}) {
      const json rowsOf = part(in, group);
      for (const auto& [key, j] : rowsOf.items()) {
        if (j.contains("section")) addJoint(key, "section", json::object(), j);
        else if (j.contains("hardware_kn")) addJoint(key, "hardware", json::object(), j);
        else
          for (const auto& size : j.at("sizes")) addJoint(key, size.contains("ae_mm2") ? "ae" : j.value("round", false) ? "round" : "size", size, j);
      }
    }
    const json placesIn = part(in, "places"), limitsIn = part(in, "sag_limits"), wallsIn = part(in, "walls");
    for (const auto& [key, list] : placesIn.items())
      for (const auto& p : list) {
        if (p.contains("loss")) addPlace(key, p, "loss", json::object());
        else
          for (const auto& c : p.at("cuts")) addPlace(key, p, c.at("face").get<std::string>(), c);
      }
    const json togetherIn = part(in, "parallel");
    for (const auto& [key, one] : togetherIn.items()) addTogether(key, one);
    for (const char* role : {"floor", "roof"})
      for (const char* time : {"long", "long_snow", "short_snow"})
        if (part(limitsIn, role).contains(time)) addLimit(role, time, part(limitsIn, role).at(time));
    fields["limit_source"]->setText(word(limitsIn, "source"));
    // every wall of the upper storeys; the grey numbers are what the wall calculation gives
    std::vector<std::string> told;
    const auto wallRow = [&](const std::string& id, const QString& where, const QString& worked) {
      const json own = part(wallsIn, id.c_str());
      const int r = newRow(walls, 0, {q(id), where, worked, given(own, "plus_kn_m"), given(own, "minus_kn_m"), word(own, "source")});
      for (int c = 0; c < 3; ++c) walls->item(r, c)->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
      told.push_back(id);
    };
    for (const auto& w : result.at("upper_walls"))
      wallRow(w.at("id").get<std::string>(),
              tr("%1 方向 通り %2（%3〜%4）").arg(word(w, "direction")).arg(w.at("line_mm").get<double>(), 0, 'f', 0).arg(w.at("from_mm").get<double>(), 0, 'f', 0).arg(w.at("to_mm").get<double>(), 0, 'f', 0),
              w.at("missing").empty() ? QStringLiteral("%1・%2").arg(w.at("plus_kn_m").get<double>(), 0, 'f', 2).arg(w.at("minus_kn_m").get<double>(), 0, 'f', 2) : joined(w.at("missing")));
    for (const auto& [id, own] : wallsIn.items()) {
      (void)own;
      if (std::find(told.begin(), told.end(), id) == told.end()) wallRow(id, tr("（今の壁量計算の 2 階から上に無い壁）"), QString());
    }
    for (auto* t : {joints, places, limits, walls, together}) fitColumnsToContents(t);
    walls->setColumnWidth(2, std::min(walls->columnWidth(2), 300));
  }

  bool apply() {
    QString wrong;
    const auto put = [&](json& row, const char* key, const QString& cell, const QString& what) {
      if (cell.trimmed().isEmpty()) return;
      if (const auto v = numberFromText(cell)) row[key] = *v;
      else if (wrong.isEmpty()) wrong = tr("%1「%2」は数で入れます").arg(what, cell);
    };
    const auto say = [&](json& row, const QString& cell) {
      if (!cell.trimmed().isEmpty()) row["source"] = s(cell);
    };
    const json in = result.at("input");
    json e = json::object();
    for (const char* map : {"notches", "places", "parallel", "joints", "ends", "walls"}) {  // what is no longer there is taken away
      e[map] = json::object();
      const json before = part(in, map);
      for (const auto& [key, j] : before.items()) {
        (void)j;
        e[map][key] = nullptr;
      }
    }
    for (const auto& [rule, keys] : cutFields()) {
      json row = json::object();
      const auto cell = [&](const char* key) { return fields.at(std::string(rule) + "_" + key)->text(); };
      for (const char* key : keys)
        if (std::string(key) != "source") put(row, key, cell(key), tr("欠き取り"));
      say(row, cell("source"));
      if (!row.empty()) e["notches"][rule] = row;
    }
    for (int r = 0; r < together->rowCount(); ++r) {  // lane windbeam1: 並列材
      json row = {{"panel", chosen(together, r, 1) == "panel"}};
      say(row, text(together, r, 2));
      e["parallel"][chosen(together, r, 0)] = row;
    }
    json sag = json::object(), both = json::object(), limitRows = json::object();
    put(sag, "other", fields.at("sag_other")->text(), tr("断面二次モーメントの残り"));
    for (const char* key : {"shallow", "deep", "depth_mm"}) put(both, key, fields.at(std::string("sag_") + key)->text(), tr("断面二次モーメントの残り"));
    if (!both.empty()) sag["both_and_post"] = both;
    say(sag, fields.at("sag_source")->text());
    e["sag_section"] = sag;
    for (int r = 0; r < joints->rowCount(); ++r) {
      const std::string key = chosen(joints, r, 0), way = chosen(joints, r, 1);
      json& j = e[key.find(':') == std::string::npos ? "joints" : "ends"][key];
      const bool more = j.is_object();
      if (!more) j = json::object();
      const QString source = text(joints, r, 7);
      if (more && wrong.isEmpty() && (!j.contains("sizes") || way == "hardware" || way == "section" || (way == "round") != j.value("round", false)))
        wrong = tr("「%1」の行の見方が、行ごとに違います。同じ端は、同じ見方にそろえます").arg(combo(joints, r, 0)->currentText());
      if (more && wrong.isEmpty() && !source.trimmed().isEmpty() && j.value("source", std::string()) != s(source)) wrong = tr("「%1」の出典が行ごとに違います。同じ端の行は、同じ出典にまとめて書きます").arg(combo(joints, r, 0)->currentText());
      if (way == "section") {
        if (key.find(':') == std::string::npos && wrong.isEmpty()) wrong = tr("「横架材の断面で見る」は、梁の端を 1 つずつ選んで入れます（表で梁を選んで「選んだ梁の端の行を足す」）");
        j["section"] = true;
        continue;
      }
      say(j, source);
      if (way == "hardware") {
        put(j, "hardware_kn", text(joints, r, 4), tr("金物の耐力"));
        continue;
      }
      if (way == "round") j["round"] = true;
      json size = json::object();
      put(size, "depth_mm", text(joints, r, 2), tr("梁せい")), put(size, "width_mm", text(joints, r, 3), tr("梁幅"));
      put(size, way == "ae" ? "ae_mm2" : "b_mm", text(joints, r, 4), tr("仕口の寸法"));
      if (way != "ae") put(size, "d_mm", text(joints, r, 5), tr("仕口の高さ")), put(size, "a0_mm2", text(joints, r, 6), tr("正味の断面積"));
      if (!j.contains("sizes")) j["sizes"] = json::array();
      j["sizes"].push_back(size);
    }
    for (int r = 0; r < places->rowCount(); ++r) {
      const std::string key = chosen(places, r, 0), face = chosen(places, r, 1);
      json p = json::object(), c = json::object();
      put(p, "at_mm", text(places, r, 2), tr("位置")), put(p, "along_mm", text(places, r, 3), tr("長さ"));
      say(p, text(places, r, 6));
      json& list = e["places"][key];
      if (!list.is_array()) list = json::array();
      if (face == "loss") {
        put(p, "loss", text(places, r, 4), tr("失われる割合")), put(p, "weak_loss", text(places, r, 7), tr("横の曲げの減り")), put(p, "area_loss", text(places, r, 8), tr("面積の減り"));
        if (!p.contains("loss") && wrong.isEmpty()) wrong = tr("失われる割合が空欄です（欠き取りが無い時は 0）");
        list.push_back(p);
        continue;
      }
      c["face"] = face;
      put(c, "across_mm", text(places, r, 4), tr("欠き取りの幅")), put(c, "down_mm", text(places, r, 5), tr("欠き取りの深さ"));
      // the rows of one place are its cuts together
      const auto same = std::find_if(list.begin(), list.end(), [&](const json& o) { return o.contains("cuts") && o.value("at_mm", 0.0) == p.value("at_mm", 0.0); });
      if (same != list.end()) (*same)["cuts"].push_back(c);
      else {
        p["cuts"] = json::array({c});
        list.push_back(p);
      }
    }
    for (int r = 0; r < limits->rowCount(); ++r) {
      json one = json::object();
      put(one, "ratio", text(limits, r, 2), tr("たわみの限度")), put(one, "abs_mm", text(limits, r, 3), tr("たわみの限度")), put(one, "creep", text(limits, r, 4), tr("変形増大係数"));
      const std::string role = chosen(limits, r, 0), time = chosen(limits, r, 1);
      if (part(limitRows, role.c_str()).contains(time) && wrong.isEmpty()) wrong = tr("たわみの限度に、同じ部位・同じ時の行が 2 つあります");
      limitRows[role][time] = one;
    }
    if (!limitRows.empty()) say(limitRows, fields.at("limit_source")->text());
    e["sag_limits"] = limitRows;
    for (int r = 0; r < walls->rowCount(); ++r) {
      json row = json::object();
      put(row, "plus_kn_m", text(walls, r, 3), tr("耐力壁の耐力")), put(row, "minus_kn_m", text(walls, r, 4), tr("耐力壁の耐力"));
      say(row, text(walls, r, 5));
      if (!row.empty()) e["walls"][s(text(walls, r, 0))] = row;
    }
    if (!wrong.isEmpty()) {
      message->setText(wrong);
      return false;
    }
    const auto made = doc::beamDetailText(modeler.document(), e.dump());
    const Status status = made ? doc::setBeamDetail(modeler, *made) : Status::failure(made.error());
    if (!status) {
      message->setText(userMessage(q(status.message())));
      return false;
    }
    fill();
    fillInputs();
    message->setText(tr("入力を反映して、梁を検定し直しました（Ctrl+Z で戻せます）"));
    return true;
  }
};
}  // namespace

std::function<void()> addBeamDetailTabs(QTabWidget* tabs, doc::Modeler& modeler, QLabel* message, std::function<void()> changed) {
  const auto page = std::make_shared<Page>(Page{modeler, message});
  // ---- the table
  auto* top = new QWidget;
  auto* layout = new QVBoxLayout(top);
  page->summary = new QLabel;
  page->summary->setObjectName(QStringLiteral("beamDetailSummary"));
  page->summary->setWordWrap(true);
  layout->addWidget(page->summary);
  const auto makeTable = [](const char* name, const QStringList& headers) {
    auto* t = new QTableWidget(0, static_cast<int>(headers.size()));
    t->setObjectName(QLatin1String(name));
    t->setHorizontalHeaderLabels(headers);
    return t;
  };
  page->table = makeTable("beamDetailTable", {tr("階"), tr("部材"), tr("位置"), tr("断面"), tr("結果"), tr("支えの間 mm"), tr("断面係数の残り"), tr("壁が足す曲げ kN·m"), tr("曲げ 長期"), tr("曲げ 短期"), tr("仕口が受ける力 長期"), tr("仕口が受ける力 短期"), tr("たわみ"), tr("足りない物")});
  page->table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  page->table->setSelectionBehavior(QAbstractItemView::SelectRows);
  page->table->setSelectionMode(QAbstractItemView::SingleSelection);
  layout->addWidget(page->table, 3);
  page->detail = new QPlainTextEdit;
  page->detail->setObjectName(QStringLiteral("beamDetailDetail"));
  page->detail->setReadOnly(true);
  layout->addWidget(page->detail, 2);
  tabs->addTab(top, tr("梁：欠き取り・耐力壁・仕口・たわみ"));

  // ---- the inputs
  auto* inputs = new QWidget;
  auto* in = new QVBoxLayout(inputs);
  const auto words = [&](const QString& t) {
    auto* l = new QLabel(t);
    l->setWordWrap(true);
    in->addWidget(l);
  };
  words(tr("空欄は未入力です（0 とは見ません）。図面で測った寸法か、本・メーカーの資料の値を出典つきで入れます。法令の本文に無い値を、アプリが黙って入れる事はありません。"));
  // base505: the published shares by one press; what is typed already stays.
  auto* published = new QPushButton(tr("公開スパン表の割合を空欄に入れる"));
  published->setObjectName(QStringLiteral("beamDetailPublished"));
  published->setToolTip(tr("群馬県産横架材スパン表（第２版）の割合です（法令の値ではありません）。横から掛かる梁と柱のほぞは 10% ずつ、大入れ蟻掛けの端は幅 105 mm で 40%、幅 120 mm で 60% の断面積。梁受け金物の時は使わず、金物の資料の値を入れます。"));
  in->addWidget(published, 0, Qt::AlignLeft);
  auto* form = new QFormLayout;
  const auto line = [&](const QString& label, std::initializer_list<std::pair<const char*, QString>> list) {
    auto* row = new QHBoxLayout;
    for (const auto& [name, empty] : list) {
      auto* field = new QLineEdit;
      field->setObjectName(QStringLiteral("beamDetail_%1").arg(QLatin1String(name)));
      field->setPlaceholderText(empty);
      field->setToolTip(empty);
      row->addWidget(field, 1);
      page->fields[name] = field;
    }
    form->addRow(label, row);
  };
  for (const auto& [rule, title, across, down] : std::initializer_list<std::array<const char*, 4>>{{"beam_side", "横から掛かる梁の欠き取り", "横からの幅 mm", "上からの深さ mm"},
                                                                                                 {"post_top", "上に立つ柱のほぞ穴", "梁幅の向きの幅 mm", "上からの深さ mm"},
                                                                                                 {"joist", "根太の掘り込み", "幅 mm（空欄：梁幅の全部）", "深さ mm（載せるだけなら 0）"},
                                                                                                 {"rafter", "垂木の掘り込み", "幅 mm（空欄：梁幅の全部）", "深さ mm（載せるだけなら 0）"},
                                                                                                 {"crossing", "上下に渡る梁（渡りあご）", "幅 mm（空欄：梁幅の全部）", "深さ mm（載せるだけなら 0）"}}) {
    const std::string r = rule;
    std::vector<std::string> names;
    for (const char* key : {"across_mm", "down_mm", "loss", "weak_loss", "area_loss", "least_depth_mm", "source"}) names.push_back(r + "_" + key);
    line(tr(title), {{names[0].c_str(), tr(across)}, {names[1].c_str(), tr(down)}, {names[2].c_str(), tr("または 縦の断面係数の減り 0〜1")}, {names[3].c_str(), tr("割合の時：横の断面係数の減り 0〜1")}, {names[4].c_str(), tr("割合の時：面積の減り 0〜1")},
                     {names[5].c_str(), tr("割合が使える梁せい mm 以上")}, {names[6].c_str(), tr("出典")}});
  }
  line(tr("ボルトの穴（仕口・柱脚の所）"), {{"bolt_diameter_mm", tr("径 mm（無い時は 0）")}, {"bolt_from_top_mm", tr("横に貫く時：梁の上端からの位置 mm（空欄：上下に貫く）")}, {"bolt_source", tr("出典")}});
  line(tr("たわみの断面二次モーメントの残り"), {{"sag_other", tr("欠き取りのある梁 0〜1（寸法で入れた時は空欄でよい）")}, {"sag_shallow", tr("両側の梁＋柱・浅い梁")}, {"sag_deep", tr("両側の梁＋柱・深い梁")}, {"sag_depth_mm", tr("深い梁とする梁せい mm")}, {"sag_source", tr("出典")}});
  in->addLayout(form);
  const auto block = [&](const QString& title, QTableWidget* t, int height, std::initializer_list<QPushButton*> buttons) {
    words(title);
    t->setMinimumHeight(height);
    in->addWidget(t);
    if (buttons.size() == 0) return;
    auto* row = new QHBoxLayout;
    for (auto* b : buttons) row->addWidget(b);
    row->addStretch(1);
    in->addLayout(row);
  };
  const auto button = [](const char* name, const QString& t) {
    auto* b = new QPushButton(t);
    b->setObjectName(QLatin1String(name));
    return b;
  };
  page->joints = makeTable("beamJointTable", {tr("どの端"), tr("見方"), tr("梁せい mm（空欄：全部）"), tr("梁幅 mm（空欄：全部）"), tr("受ける部分の幅 mm・Ae・kN"), tr("受ける部分の高さ mm"), tr("正味の断面積 mm²（空欄：幅×高さ）"), tr("出典")});
  auto *jointAdd = button("beamJointAdd", tr("行を足す")), *jointPicked = button("beamJointAddPicked", tr("選んだ梁の端の行を足す")), *jointRemove = button("beamJointRemove", tr("選んだ行を消す"));
  block(tr("継手・仕口（受ける力を比べる相手。梁の端が、柱や梁に掛かっている部分の寸法。梁せいごとに 1 行）"), page->joints, 150, {jointAdd, jointPicked, jointRemove});
  page->places = makeTable("beamPlaceTable", {tr("どの梁"), tr("欠き取りの向き"), tr("位置（X か Y）mm"), tr("材に沿った長さ mm"), tr("幅 mm・割合"), tr("深さ mm"), tr("出典"), tr("割合の時：横の断面係数の減り"), tr("割合の時：面積の減り")});
  auto *placeAdd = button("beamPlaceAdd", tr("選んだ梁の行を足す")), *placeRemove = button("beamPlaceRemove", tr("選んだ行を消す"));
  block(tr("場所ごとの欠き取り（モデルから拾った場所の代わりに使います。同じ位置の行は、合わせて 1 か所です）"), page->places, 120, {placeAdd, placeRemove});
  page->together = makeTable("beamParallelTable", {tr("どの梁"), tr("面材"), tr("並列材の条件を満たすと見た根拠")});
  auto *togetherAdd = button("beamParallelAdd", tr("選んだ梁の行を足す")), *togetherRemove = button("beamParallelRemove", tr("選んだ行を消す"));
  block(tr("並列材の割増し（荷重を分けて負担するために並べた材。告示第1452号のただし書。条件を満たすと人が確かめた梁だけ入れます。入れない間は割増しません）"), page->together, 100, {togetherAdd, togetherRemove});
  page->limits = makeTable("beamLimitTable", {tr("部位"), tr("いつ"), tr("支えの間 ÷"), tr("上限 mm（空欄：無し）"), tr("変形増大係数（積雪時だけ）")});
  auto *limitAdd = button("beamLimitAdd", tr("行を足す")), *limitRemove = button("beamLimitRemove", tr("選んだ行を消す"));
  block(tr("たわみの限度（告示第1459号の 1/250 のほかに比べる時。長期の変形増大係数は 2）"), page->limits, 100, {limitAdd, limitRemove});
  auto* limitForm = new QFormLayout;
  auto* limitSource = new QLineEdit;
  limitSource->setObjectName(QStringLiteral("beamDetail_limit_source"));
  page->fields["limit_source"] = limitSource;
  limitForm->addRow(tr("たわみの限度の出典"), limitSource);
  in->addLayout(limitForm);
  page->walls = makeTable("beamWallTable", {tr("耐力壁"), tr("場所"), tr("壁量計算から kN/m（＋・−）"), tr("＋へ押す時 kN/m"), tr("−へ押す時 kN/m"), tr("出典")});
  block(tr("2 階から上の耐力壁の、1 m あたりの短期許容せん断耐力（片掛けの筋かいは向きごとに入れます。入れた値が先に使われます）"), page->walls, 130, {});
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setWidget(inputs);
  auto* apply = button("beamDetailApply", tr("入力を反映"));
  auto* inputPage = new QWidget;
  auto* inputLayout = new QVBoxLayout(inputPage);
  inputLayout->addWidget(scroll, 1);
  inputLayout->addWidget(apply, 0, Qt::AlignRight);
  const int first = tabs->indexOf(top);
  tabs->addTab(inputPage, tr("入力（梁の欠き取り・仕口・たわみ）"));

  const auto picked = [page]() -> std::optional<std::pair<std::string, int>> {  // the chosen row's beam and span
    const int r = page->table->currentRow();
    if (r < 0 || r >= static_cast<int>(page->rows.size())) {
      page->message->setText(tr("梁の表で、梁の行を選んでから押します。"));
      return std::nullopt;
    }
    const auto& [b, i] = page->rows[static_cast<std::size_t>(r)];
    return std::pair{page->result.at("beams")[b].at("key").get<std::string>(), static_cast<int>(i) + 1};
  };
  const auto remove = [](QPushButton* b, QTableWidget* t) {
    QObject::connect(b, &QPushButton::clicked, t, [t] {
      if (t->currentRow() >= 0) t->removeRow(t->currentRow());
    });
  };
  remove(jointRemove, page->joints), remove(placeRemove, page->places), remove(limitRemove, page->limits), remove(togetherRemove, page->together);
  QObject::connect(page->table, &QTableWidget::itemSelectionChanged, top, [page] { page->showDetail(); });
  QObject::connect(jointAdd, &QPushButton::clicked, top, [page] {
    page->addJoint("beam", "size", json::object(), json::object());
    fitColumnsToContents(page->joints);
  });
  QObject::connect(jointPicked, &QPushButton::clicked, top, [page, picked] {
    if (const auto p = picked())
      for (const char* end : {"/start", "/end"}) page->addJoint(p->first + "/" + std::to_string(p->second) + end, "size", json::object(), json::object());
    fitColumnsToContents(page->joints);
  });
  QObject::connect(placeAdd, &QPushButton::clicked, top, [page, picked] {
    if (const auto p = picked()) page->addPlace(p->first, json::object(), "top", json::object());
    fitColumnsToContents(page->places);
  });
  QObject::connect(togetherAdd, &QPushButton::clicked, top, [page, picked] {
    if (const auto p = picked()) page->addTogether(p->first, json::object());
    fitColumnsToContents(page->together);
  });
  QObject::connect(limitAdd, &QPushButton::clicked, top, [page] {
    page->addLimit("floor", "long", json::object());
    fitColumnsToContents(page->limits);
  });
  QObject::connect(published, &QPushButton::clicked, top, [page] { page->takePublished(); });
  QObject::connect(apply, &QPushButton::clicked, top, [page, tabs, first, changed] {
    if (!page->apply()) return;
    if (changed) changed();
    tabs->setCurrentIndex(first);
  });
  page->fill();
  page->fillInputs();
  return [page] { page->fill(); };
}

}  // namespace sbr::app
