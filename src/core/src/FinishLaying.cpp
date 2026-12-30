// The laying of floors and boarded ceilings (FinishLaying.h).
#include "sbr/doc/FinishLaying.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>

#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "MarkPlacing.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
using draw::Item;
using draw::Pen;
using namespace draw::placing;

namespace {
constexpr double kSmaller = 1.5;    // the sheets' next scale down: 1:75 of a view made for 1:50
constexpr double kStartRing = 2.9;  // paper mm: round 「起」 at either
}  // namespace

const std::vector<std::pair<std::string, std::string>>& layingStarts() {
  static const std::vector<std::pair<std::string, std::string>> starts = {
      {"bottom_left", "左下の隅"}, {"bottom_right", "右下の隅"}, {"top_left", "左上の隅"}, {"top_right", "右上の隅"}, {"center", "室の芯から振り分け"}};
  return starts;
}

std::string layingAngleWord(double degrees) {
  if (!std::isfinite(degrees)) return "?";
  double d = std::fmod(degrees, 180.0);
  if (d < 0) d += 180.0;
  d = std::round(d * 10.0) / 10.0;
  if (d >= 180.0) d = 0.0;
  if (d == 0.0) return "x";
  if (d == 90.0) return "y";
  char text[16];
  std::snprintf(text, sizeof text, "%g", d);
  return text;
}
double layingAngle(const std::string& direction) { return direction == "x" ? 0.0 : direction == "y" ? 90.0 : std::atof(direction.c_str()); }
std::string layingDirectionLabel(const std::string& direction) {
  return direction.empty() ? std::string("未入力") : direction == "x" ? "図の左右" : direction == "y" ? "図の上下" : "斜め " + direction + "°";
}

std::string mirroredLaying(const std::string& finish, const gp_Trsf& mirror) {
  nlohmann::json j = nlohmann::json::parse(finish, nullptr, false);
  if (!j.is_object()) return finish;
  for (const char* key : {"floor_direction", "ceiling_direction"})
    if (const auto it = j.find(key); it != j.end() && it->is_string() && !it->get<std::string>().empty()) {
      const double a = layingAngle(it->get<std::string>()) * M_PI / 180.0;
      const gp_Vec v = gp_Vec(std::cos(a), std::sin(a), 0).Transformed(mirror);
      *it = layingAngleWord(std::atan2(v.Y(), v.X()) * 180.0 / M_PI);
    }
  for (const char* key : {"floor_start", "ceiling_start"})
    if (const auto it = j.find(key); it != j.end() && it->is_string()) {
      const std::string s = it->get<std::string>();
      const bool left = s.find("left") != std::string::npos, bottom = s.rfind("bottom", 0) == 0;
      if (!left && s.find("right") == std::string::npos) continue;  // from the middle
      const gp_Vec v = gp_Vec(left ? -1 : 1, bottom ? -1 : 1, 0).Transformed(mirror);
      // Across a slant of not 45°: the nearer corner; one straight up or down keeps its side.
      const bool nowLeft = std::abs(v.X()) < 1e-6 ? left : v.X() < 0, nowBottom = std::abs(v.Y()) < 1e-6 ? bottom : v.Y() < 0;
      *it = std::string(nowBottom ? "bottom_" : "top_") + (nowLeft ? "left" : "right");
    }
  return j.dump();
}

std::string finishLayingProblem(const RoomFinish& finish) {
  for (const std::string* d : {&finish.floorDirection, &finish.ceilingDirection}) {
    if (d->empty() || *d == "x" || *d == "y") continue;
    char* end = nullptr;
    const double v = std::strtod(d->c_str(), &end);
    if (end == d->c_str() || *end != '\0' || !std::isfinite(v) || v < 0 || v > 180) return "張る方向は x（図の左右）・y（図の上下）・0〜180 の角度です";
  }
  for (const std::string* s : {&finish.floorStart, &finish.ceilingStart})
    if (!s->empty() && std::none_of(layingStarts().begin(), layingStarts().end(), [&](const auto& k) { return k.first == *s; }))
      return "割付の起点は bottom_left・bottom_right・top_left・top_right（室の隅）・center（室の芯）です";
  return {};
}

bool boardedFinish(const std::string& words, bool ceiling) {
  const auto has = [&](const char* w) { return words.find(w) != std::string::npos; };
  if (has("フローリング") || has("縁甲板") || has("羽目板") || has("板張") || has("無垢板") || has("パネリング")) return true;
  return ceiling ? has("杉板") || has("桧板") || has("檜板") : has("複合フロア") || has("カラーフロア");
}

std::vector<std::string> addLayingMarks(const std::vector<LayingRoom>& rooms, bool ceiling, double unit, const std::function<gp_Pnt2d(const gp_Pnt&)>& uv,
                                        const std::function<std::vector<Item>(const gp_Pnt2d&, const gp_Pnt2d&)>& around, const std::function<void(std::vector<Item>&&)>& keep) {
  const std::string what = ceiling ? "天井" : "床";
  std::string open, noStart, noPlace;
  bool arrows = false, starts = false, centred = false;
  const auto name = [](std::string& to, const std::string& w) { to += (to.empty() ? "" : "、") + w; };  // lane workset3: not 「・」, as in 「玄関・ホール」
  for (const LayingRoom& r : rooms) {
    if (r.direction.empty()) {
      if (boardedFinish(r.finish, ceiling)) name(open, r.name);
      if (r.start.empty()) continue;
    } else if (r.start.empty()) {
      name(noStart, r.name);
    }
    if (r.outline.size() < 3) {
      name(noPlace, r.name);
      continue;
    }
    std::vector<gp_Pnt2d> area;
    Box2 box;
    for (const gp_Pnt& p : r.outline) area.push_back(uv(p)), box.add(area.back());
    const gp_Pnt2d middle((box.x0 + box.x1) / 2, (box.y0 + box.y1) / 2);
    const auto within = [&](const std::vector<Item>& items) {
      for (const Item& i : items) {
        if (i.kind == Item::Kind::Text) {
          if (!draw::textFitsInside(i, area, unit, 0.3)) return false;
        } else if (i.kind == Item::Kind::Arc) {
          for (int k = 0; k < 8; ++k)
            if (!inside(area, i.centre.Translated(gp_Vec2d(std::cos(k * M_PI / 4), std::sin(k * M_PI / 4)) * i.radius))) return false;
        } else {
          for (const gp_Pnt2d& p : i.points)
            if (!inside(area, p)) return false;
        }
      }
      return true;
    };
    std::vector<Item> ground = around({box.x0, box.y0}, {box.x1, box.y1});
    const auto crossed = [&](const std::vector<Item>& mark) {
      const auto n = tryPlace(mark, ground, unit, 0.8);
      // A view made for 1:50 may go on its sheet at 1:75: its words are then that much larger.
      return n && tryPlace(mark, ground, unit * kSmaller, 0.2) ? *n : -1;
    };
    bool lost = false;
    // The start first: its place is at the corner. From the middle of the room (where its name is) it is said with the arrow.
    if (!r.start.empty() && r.start != "center") {
      gp_Pnt2d corner = middle;
      const double sx = r.start.find("left") != std::string::npos ? 1.0 : -1.0, sy = r.start.rfind("bottom", 0) == 0 ? 1.0 : -1.0;
      double least = 1e300;
      for (std::size_t k = 0; k < r.outline.size(); ++k)  // by the world: left and right as the plan lies
        if (const double d = sx * r.outline[k].X() + sy * r.outline[k].Y(); d < least) least = d, corner = area[k];
      gp_Vec2d in(uv(gp_Pnt(sx, sy, 0)).XY() - uv(gp_Pnt(0, 0, 0)).XY());
      if (in.Magnitude() > 1e-9) in.Normalize();
      std::optional<std::vector<Item>> best;
      double cost = 1e300;
      for (double off = 4.5; off <= 24.0; off += 0.7)
        for (const double turn : {0.0, 0.25, -0.25, 0.5, -0.5, 0.7, -0.7}) {
          const gp_Pnt2d at = corner.Translated(in.Rotated(turn) * (off * unit));
          std::vector<Item> mark;
          Item ring;
          ring.kind = Item::Kind::Arc;
          ring.pen = Pen::Text;
          ring.centre = at;
          ring.radius = kStartRing * unit;
          ring.sweep = 2 * M_PI;
          mark.push_back(ring);
          mark.push_back(word(Pen::Text, at, "起", 2.5));
          mark.push_back(segment(Pen::Text, corner.Translated(gp_Vec2d(corner, at) * 0.02), at.Translated(gp_Vec2d(at, corner).Normalized() * (kStartRing * unit))));
          std::vector<Item> inRoom(mark.begin(), mark.begin() + 2);
          if (!within(inRoom)) continue;
          const int n = crossed(mark);
          if (n < 0 || off + 4.0 * n >= cost) continue;
          cost = off + 4.0 * n;
          best = std::move(mark);
        }
      if (best) keep(std::move(*best)), starts = true, ground = around({box.x0, box.y0}, {box.x1, box.y1});
      else lost = true;
    }
    if (!r.direction.empty() || r.start == "center") {
      const double a = layingAngle(r.direction) * M_PI / 180.0;
      gp_Vec2d d(uv(gp_Pnt(std::cos(a), std::sin(a), 0)).XY() - uv(gp_Pnt(0, 0, 0)).XY());
      d.Normalize();
      const std::string words = r.direction.empty() ? what + "の割付は室の芯から" : what + "の張り方向" + (r.start == "center" ? "（芯から）" : "");
      std::optional<std::vector<Item>> best;
      double cost = 1e300;
      for (const double half : {8.0, 5.0}) {
        for (double y = box.y0 + unit; y < box.y1; y += unit)
          for (double x = box.x0 + unit; x < box.x1; x += unit) {
            const gp_Pnt2d c(x, y);
            const double away = c.Distance(middle) / unit;
            if (away >= cost || !inside(area, c)) continue;
            const gp_Pnt2d p = c.Translated(d * (-half * unit)), q = c.Translated(d * (half * unit));
            std::vector<Item> mark;
            if (!r.direction.empty()) mark.push_back(segment(Pen::Text, p, q));
            if (!r.direction.empty()) for (const auto& [tip, way] : {std::pair{p, 1.0}, std::pair{q, -1.0}})
              for (const double turn : {0.35, -0.35}) mark.push_back(segment(Pen::Text, tip, tip.Translated(d.Rotated(turn) * (way * 1.8 * unit))));
            const gp_Vec2d n(-d.Y(), d.X());
            const double off = 1.25 * kSmaller + 0.9;
            double turn = std::atan2(d.Y(), d.X());  // along the arrow, read from below or from the right
            if (turn > M_PI / 2 + 1e-6) turn -= M_PI;
            if (turn <= -M_PI / 2 + 1e-6) turn += M_PI;
            for (const double side : {1.0, -1.0}) {
              mark.push_back(word(Pen::Text, c.Translated(n * (side * (n.Y() < -1e-9 ? -1.0 : 1.0) * off * unit)), words, 2.5, 1, turn));
              if (within(mark))
                if (const int k = crossed(mark); k >= 0 && away + 5.0 * k < cost) cost = away + 5.0 * k, best = mark;
              mark.pop_back();
            }
          }
        if (best) break;
      }
      if (best) keep(std::move(*best)), arrows = arrows || !r.direction.empty(), centred = centred || (!r.direction.empty() && r.start == "center");
      else lost = true;
    }
    if (lost)
      name(noPlace, r.name + "（" + (r.direction.empty() ? std::string() : layingDirectionLabel(r.direction)) + [&] {
        std::string w;
        for (const auto& [key, label] : layingStarts())
          if (key == r.start) w = (r.direction.empty() ? "" : "、") + std::string("起点は") + label;
        return w;
      }() + "）");
  }
  std::vector<std::string> notes;
  if (centred) notes.push_back("「芯から」は、割付を室の芯から振り分ける所。");
  if (arrows || starts)
    notes.push_back((arrows ? std::string("「") + what + "の張り方向」の矢印は、板の長い方の向き。" : std::string()) + (starts ? "○の「起」は、割付を始める隅。" : ""));
  if (!open.empty()) notes.push_back(what + "の板を張る方向が未入力の室：" + open + "。");
  if (!noStart.empty()) notes.push_back(what + "の割付の起点が未入力の室：" + noStart + "。");
  if (!noPlace.empty()) notes.push_back(what + "の張り方の印を書く場所が無い室：" + noPlace + "。");
  return notes;
}
}  // namespace sbr::doc
