#pragma once
// Vector toolbar symbols and precise pointer cursors. Cursors use a white
// halo for contrast; palette symbols adapt to theme and device resolution.

#include <QCursor>
#include <QIcon>

namespace sbr::app {

enum class CursorKind { Select, Pencil, Rectangle, Curve, PushPull, Move, Rotate, Offset, Revolve, Measure, Circle, Paint, Eraser, Arc, Dimension, Text, Section, FollowMe, Protractor, Polygon, Scale, Wall, Slab, Opening, RotatedRectangle, Member, SectionPlanes, SectionCuts, SectionFill, Fillet, EdgePoint, Trim, Mirror, Array, Stretch, Window, Door, Roof, Stair, Room, Device };

QCursor toolCursor(CursorKind kind);
// Theme-aware vector icon, independent of the cursor pointer and hotspot.
QIcon toolIcon(CursorKind kind);
// Lane blankwalk5: a roof of this kind (gable / hip / shed) seen from a corner.
QIcon roofKindIcon(const QString& kind);

}  // namespace sbr::app
