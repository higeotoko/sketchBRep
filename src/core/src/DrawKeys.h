// Lane perfdrawings2 (docs/lanes/perfdrawings2.md): keys of what the drawings are made of, by every field.
//
// A drawing kept (a view, a paper laid out) is given again only when everything it was made of is the same, bit for
// bit. Each struct's fields are named here through a structured binding: a field added to one of them later does not
// compile until it is named here too (the binding must name every field), so a key cannot miss a field.
#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <gp_Ax3.hxx>
#include <gp_Dir.hxx>
#include <gp_Dir2d.hxx>
#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec2d.hxx>

#include "sbr/draw/Drawing.h"

namespace sbr::draw::keys {

// 128 bits: two runs over the same words, mixed differently.
struct Key {
  std::uint64_t a = 0, b = 0;
  bool operator==(const Key& o) const { return a == o.a && b == o.b; }
  bool operator!=(const Key& o) const { return !(*this == o); }
  bool operator<(const Key& o) const { return a != o.a ? a < o.a : b < o.b; }
};

class Hasher {
 public:
  void word(std::uint64_t w) {
    a_ = (rotl(a_ ^ w, 27) * 0x9E3779B97F4A7C15ULL) + 0x7F4A7C159E3779B9ULL;
    b_ = (b_ + w) * 0xC2B2AE3D27D4EB4FULL;
    b_ ^= b_ >> 31;
  }
  void bytes(const void* p, std::size_t n) {
    const auto* c = static_cast<const unsigned char*>(p);
    word(static_cast<std::uint64_t>(n));
    while (n >= 8) {
      std::uint64_t w;
      std::memcpy(&w, c, 8);
      word(w);
      c += 8;
      n -= 8;
    }
    if (n) {
      std::uint64_t w = 0;
      std::memcpy(&w, c, n);
      word(w);
    }
  }
  Key key() const {
    Hasher h = *this;
    h.word(0x1234567887654321ULL);  // the end: mixed once more
    h.word(h.a_ ^ (h.b_ >> 17));
    return {h.a_, h.b_};
  }

 private:
  static std::uint64_t rotl(std::uint64_t v, int k) { return (v << k) | (v >> (64 - k)); }
  std::uint64_t a_ = 0x243F6A8885A308D3ULL, b_ = 0x13198A2E03707344ULL;
};

// --- the leaves ---
template <class T, std::enable_if_t<std::is_arithmetic_v<T> || std::is_enum_v<T>, int> = 0>
void add(Hasher& h, const T& v) {
  if constexpr (std::is_floating_point_v<T>) {
    const double d = static_cast<double>(v);
    std::uint64_t w;
    std::memcpy(&w, &d, 8);  // the bits: -0.0 is not 0.0, a NaN is itself
    h.word(w);
  } else {
    h.word(static_cast<std::uint64_t>(static_cast<std::int64_t>(v)));
  }
}
inline void add(Hasher& h, const std::string& s) { h.bytes(s.data(), s.size()); }
inline void add(Hasher& h, const char* s) { h.bytes(s, std::strlen(s)); }
inline void add(Hasher& h, const Key& k) { h.word(k.a), h.word(k.b); }
inline void add(Hasher& h, const gp_Pnt2d& p) { add(h, p.X()), add(h, p.Y()); }
inline void add(Hasher& h, const gp_Vec2d& p) { add(h, p.X()), add(h, p.Y()); }
inline void add(Hasher& h, const gp_Dir2d& p) { add(h, p.X()), add(h, p.Y()); }
inline void add(Hasher& h, const gp_Pnt& p) { add(h, p.X()), add(h, p.Y()), add(h, p.Z()); }
inline void add(Hasher& h, const gp_Dir& p) { add(h, p.X()), add(h, p.Y()), add(h, p.Z()); }
inline void add(Hasher& h, const gp_Ax3& a) {
  add(h, a.Location()), add(h, a.Direction()), add(h, a.XDirection()), add(h, a.YDirection());
}
inline void add(Hasher& h, const gp_Trsf& t) {
  for (int r = 1; r <= 3; ++r)
    for (int c = 1; c <= 4; ++c) add(h, t.Value(r, c));
  add(h, static_cast<int>(t.Form()));
}

// --- the containers (declared before they are used by one another) ---
template <class T> void add(Hasher& h, const std::vector<T>& v);
template <class T> void add(Hasher& h, const std::optional<T>& v);
template <class T> void add(Hasher& h, const std::set<T>& v);
template <class K, class V> void add(Hasher& h, const std::map<K, V>& v);
template <class A, class B> void add(Hasher& h, const std::pair<A, B>& v);
template <class T, std::size_t N> void add(Hasher& h, const std::array<T, N>& v);
inline void add(Hasher& h, const std::shared_ptr<const std::vector<unsigned char>>& v);

// --- the structs, every field ---
inline void add(Hasher& h, const Item& x);
inline void add(Hasher& h, const GridMark& x);
inline void add(Hasher& h, const LevelMark& x);
inline void add(Hasher& h, const DimensionMark& x);
inline void add(Hasher& h, const Table& x);
inline void add(Hasher& h, const ViewSpec::RoadSlant& x);
inline void add(Hasher& h, const ViewSpec::EnvelopeSpan& x);
inline void add(Hasher& h, const ViewSpec::CutMark& x);
inline void add(Hasher& h, const ViewSpec& x);
inline void add(Hasher& h, const View::CutLine& x);
inline void add(Hasher& h, const View::MemberMark& x);
inline void add(Hasher& h, const View::BracingMark& x);
inline void add(Hasher& h, const View::RoomTag& x);
inline void add(Hasher& h, const View::Airflow& x);
inline void add(Hasher& h, const View& x);
inline void add(Hasher& h, const TitleBlock& x);
inline void add(Hasher& h, const LabelEdit& x);
inline void add(Hasher& h, const SheetSpec& x);
inline void add(Hasher& h, const Sheet& x);

template <class... T> void addAll(Hasher& h, const T&... v) { (add(h, v), ...); }

template <class T> void add(Hasher& h, const std::vector<T>& v) {
  h.word(v.size());
  for (const T& x : v) add(h, x);
}
inline void add(Hasher& h, const std::vector<bool>& v) {
  h.word(v.size());
  for (const bool x : v) h.word(x ? 1 : 0);
}
template <class T> void add(Hasher& h, const std::optional<T>& v) {
  h.word(v ? 1 : 0);
  if (v) add(h, *v);
}
template <class T> void add(Hasher& h, const std::set<T>& v) {
  h.word(v.size());
  for (const T& x : v) add(h, x);
}
template <class K, class V> void add(Hasher& h, const std::map<K, V>& v) {
  h.word(v.size());
  for (const auto& [k, x] : v) add(h, k), add(h, x);
}
template <class A, class B> void add(Hasher& h, const std::pair<A, B>& v) { add(h, v.first), add(h, v.second); }
template <class T, std::size_t N> void add(Hasher& h, const std::array<T, N>& v) {
  for (const T& x : v) add(h, x);
}
inline void add(Hasher& h, const std::shared_ptr<const std::vector<unsigned char>>& v) {
  h.word(v ? 1 : 0);
  if (v) h.bytes(v->data(), v->size());
}

inline void add(Hasher& h, const Item& x) {
  const auto& [kind, pen, points, closed, holes, centre, radius, start, sweep, text, height, angle, hAlign, vAlign, imageWidth,
               imageHeight, rgba, labelKey, labelAnchor, labelLine, byHand, rgb, width, dash, legend, leaderTip, aside] = x;
  addAll(h, kind, pen, points, closed, holes, centre, radius, start, sweep, text, height, angle, hAlign, vAlign, imageWidth,
         imageHeight, rgba, labelKey, labelAnchor, labelLine, byHand, rgb, width, dash, legend, leaderTip, aside);
}
inline void add(Hasher& h, const GridMark& x) {
  const auto& [name, family, point, direction, inPlan] = x;
  addAll(h, name, family, point, direction, inPlan);
}
inline void add(Hasher& h, const LevelMark& x) {
  const auto& [v, name, elevation, height] = x;  // lane look2: height
  addAll(h, v, name, elevation, height);
}
inline void add(Hasher& h, const DimensionMark& x) {
  const auto& [a, b, offset, text, keep] = x;
  addAll(h, a, b, offset, text, keep);
}
inline void add(Hasher& h, const Table& x) {
  const auto& [title, headers, rows, notes, keyColumns, leftOutWords, asideNotes] = x;
  addAll(h, title, headers, rows, notes, keyColumns, leftOutWords, asideNotes);
}
inline void add(Hasher& h, const ViewSpec::RoadSlant& x) {
  const auto& [datumZ, slope, roadWidthMm, setbackMm, applicationMm] = x;
  addAll(h, datumZ, slope, roadWidthMm, setbackMm, applicationMm);
}
inline void add(Hasher& h, const ViewSpec::EnvelopeSpan& x) {
  const auto& [a, b, source, words, rise, from] = x;
  addAll(h, a, b, source, words, rise, from);
}
inline void add(Hasher& h, const ViewSpec::CutMark& x) {
  const auto& [point, towardsViewer, label, sheet] = x;
  addAll(h, point, towardsViewer, label, sheet);
}
inline void add(Hasher& h, const ViewSpec& x) {
  const auto& [kind, frame, hidden, fill, grid, levels, annotations, title, depth, sectionDepth, window, tags, excludeTags,
               heightDims, wallsBelow, roadSlant, heightEnvelope, heightEnvelopeAbove, heightEnvelopeNote, within, includeHidden, memberLabels, framingPreset, pilePlan,
               bracingFloor, columnJoints, insulation, paperScale, cutMarks, hatchScale, layerLineWidth, roles, withoutRoles,
               rolesInKeys, roofZone, beamsAboveTo, mep, electrical, withoutSite, electricalInFull, electricalGroundOnly, forWork,
               workInFull, foundationPart, quarterParts, besideTitle, outerParts, plainWay] = x;  // lane elevparts1: outerParts
  addAll(h, kind, frame, hidden, fill, grid, levels, annotations, title, depth, sectionDepth, window, tags, excludeTags,
         heightDims, wallsBelow, roadSlant, heightEnvelope, heightEnvelopeAbove, heightEnvelopeNote, within, includeHidden, memberLabels, framingPreset, pilePlan,
         bracingFloor, columnJoints, insulation, paperScale, cutMarks, hatchScale, layerLineWidth, roles, withoutRoles,
         rolesInKeys, roofZone, beamsAboveTo, mep, electrical, withoutSite, electricalInFull, electricalGroundOnly, forWork, workInFull,
         foundationPart, quarterParts, besideTitle, outerParts, plainWay);  // lanes plainframe1, plainelev1
}
inline void add(Hasher& h, const View::CutLine& x) {
  const auto& [point, along, look, label, sheet, ends] = x;
  addAll(h, point, along, look, label, sheet, ends);
}
inline void add(Hasher& h, const View::MemberMark& x) {
  const auto& [at, text, body, role, name, material, lengths, count, grade, spacing, beside, angle] = x;  // lane drawlabels; structdraw (C-2); housefix1
  addAll(h, at, text, body, role, name, material, lengths, count, grade, spacing, beside, angle);
}
inline void add(Hasher& h, const View::BracingMark& x) {
  const auto& [at, text, height, opening, room, beside, lo, hi, within, nearOnly, material, seenAt, others, alongIt, longer, notIn, offAreas, target, outFrom, area, on] = x;  // lane look3, workfix1, drawpolish1, drawsmall3
  addAll(h, at, text, height, opening, room, beside, lo, hi, within, nearOnly, material, seenAt, others, alongIt, longer, notIn, offAreas, target, outFrom, area, on);
}
inline void add(Hasher& h, const View::RoomTag& x) {
  const auto& [item, outline] = x;
  addAll(h, item, outline);
}
inline void add(Hasher& h, const View::Airflow& x) {
  const auto& [a, b, room, outline] = x;
  addAll(h, a, b, room, outline);
}
inline void add(Hasher& h, const View::WallOpening& x) {  // lane draftfix
  const auto& [a, b, out, outKnown] = x;  // lane persona3a: outKnown
  addAll(h, a, b, out, outKnown);
}
inline void add(Hasher& h, const View& x) {
  const auto& [items, grids, cuts, levels, levelDatum, dimensions, dimensionZone, dimensionKeepOut, members, parts, bracingMarks, levelTextHeight,
               levelValueHeight, dimensionTextHeight, noteTextHeight, markTextHeight, leaderAngle, roomTags, roomAreas, airflows, markBoxes, stemInsulationAt, minU, minV,
               maxU, maxV, frameExtent, spec, objects, notes, calculationNotes, hatchPatterns, symbols, symbolSizes, blanks, trueNorth,
               siteGroundTable, keyPlan, floorPlan, outerOpenings, notToScale, secondScale, leftOutWords, asideNotes] = x;
  addAll(h, items, grids, cuts, levels, levelDatum, dimensions, dimensionZone, dimensionKeepOut, members, parts, bracingMarks, levelTextHeight,
         levelValueHeight, dimensionTextHeight, noteTextHeight, markTextHeight, leaderAngle, roomTags, roomAreas, airflows, markBoxes, stemInsulationAt, minU, minV, maxU,
         maxV, frameExtent, spec, objects, notes, calculationNotes, hatchPatterns, symbols, symbolSizes, blanks, trueNorth, siteGroundTable,
         keyPlan, floorPlan, outerOpenings, notToScale, secondScale, leftOutWords, asideNotes);  // lane draftfix; lane symscale: symbolSizes; lane sheets3
}
inline void add(Hasher& h, const TitleBlock& x) {
  const auto& [project, drawing, number, author, date] = x;
  addAll(h, project, drawing, number, author, date);
}
inline void add(Hasher& h, const LabelEdit& x) {
  const auto& [text, angle, side, leader, order] = x;
  addAll(h, text, angle, side, leader, order);
}
inline void add(Hasher& h, const SheetSpec& x) {
  const auto& [scale, paper, frame, title, north, compactDiagram, forSubmission, labelPlacements, labelEdits] = x;
  addAll(h, scale, paper, frame, title, north, compactDiagram, forSubmission, labelPlacements, labelEdits);
}
inline void add(Hasher& h, const Sheet& x) {
  const auto& [items, scale, paper, paperWidth, paperHeight, title, notes, overflows, hatchPatterns, symbols, symbolSizes, notToScale, secondScale, leftOutWords, asideNotes] = x;
  addAll(h, items, scale, paper, paperWidth, paperHeight, title, notes, overflows, hatchPatterns, symbols, symbolSizes, notToScale, secondScale, leftOutWords, asideNotes);  // lane symscale
}

template <class... T> Key keyOf(const T&... v) {
  Hasher h;
  (add(h, v), ...);
  return h.key();
}

}  // namespace sbr::draw::keys
