#include "Viewport.h"
#include "ViewText.h"  // lane base522

#include <chrono>
#include <future>
#include <utility>

#include "LeftJobs.h"
#include <TColStd_IndexedDataMapOfStringString.hxx>  // docs/lanes/smallfix4.md
#include "sbr/OpeningSymbols.h"
#include "sbr/doc/CeilingPlan.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/doc/RoadZones.h"  // docs/lanes/height2.md
#include "sbr/doc/WorkGrid.h"  // C9-1 (docs/lanes/ux4.md)
#include "sbr/geom/Stair.h"
#include "sbr/KernelError.h"

#include "WheelZoom.h"

#include <AIS_ColoredDrawer.hxx>
#include <AIS_ColoredShape.hxx>
#include <AIS_ConnectedInteractive.hxx>
#include <cstring>
#include <unordered_set>
#include <QElapsedTimer>
#include <QFontMetricsF>
#include <QLineF>
#include <QPolygonF>
#include <QImage>
#include <QScopedValueRollback>
#include <Image_PixMap.hxx>
#include <TopLoc_Location.hxx>
#include <gp_Pnt2d.hxx>
#include <Graphic3d_MaterialAspect.hxx>
#include <Graphic3d_CubeMapSeparate.hxx>
#include <Graphic3d_PBRMaterial.hxx>
#include <NCollection_Array1.hxx>
#include <V3d_AmbientLight.hxx>
#include <V3d_DirectionalLight.hxx>
#include <Poly_Triangulation.hxx>
#include <Graphic3d_ShaderObject.hxx>
#include <Graphic3d_ShaderProgram.hxx>
#include <PrsMgr_PresentationManager.hxx>
#include <SelectMgr_Selection.hxx>
#include <Prs3d_Presentation.hxx>
#include <AIS_InteractiveObject.hxx>
#include <Graphic3d_Group.hxx>
#include <Graphic3d_ArrayOfTriangles.hxx>
#include <Graphic3d_AspectFillArea3d.hxx>
#include <Graphic3d_TextureParams.hxx>
#include <Graphic3d_Texture2D.hxx>
#include <Standard_Version.hxx>
#include <TopoDS_Iterator.hxx>

#include <algorithm>
#include <utility>
#include <string_view>
#include <cmath>

#include <QGuiApplication>
#include <QtMath>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QWheelEvent>

#include <Aspect_DisplayConnection.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <gp_Pln.hxx>
#include <Graphic3d_SequenceOfHClipPlane.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <Bnd_Box2d.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRep_Builder.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <Standard_Failure.hxx>
#include <TopoDS_Compound.hxx>
#include <Graphic3d_Camera.hxx>
#include <Graphic3d_ZLayerSettings.hxx>
#include <Graphic3d_TransformPers.hxx>
#include <OpenGl_GraphicDriver.hxx>
#include <Prs3d_LineAspect.hxx>
#include <Prs3d_PointAspect.hxx>
#include <Prs3d_ShadingAspect.hxx>
#include <IntCurvesFace_Intersector.hxx>
#include <SelectMgr_Filter.hxx>
#include <SelectMgr_ViewerSelector.hxx>
#include <StdSelect_BRepOwner.hxx>
#include <StdSelect_ViewerSelector3d.hxx>
#include <BRepTools.hxx>
#include <TopExp.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <ShapeAnalysis_FreeBounds.hxx>
#include <TopTools_HSequenceOfShape.hxx>
#include <TopoDS_Wire.hxx>
#include <BRep_Tool.hxx>
#include <gp_Lin.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Vertex.hxx>

#ifdef _WIN32
#include <WNT_Window.hxx>
#else
#include <Xw_Window.hxx>
#endif

#include "Tools.h"
#include <QInputMethodEvent>
#include "sbr/Units.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/StraightMesh.h"  // lane sashmodel1

namespace sbr::app {

namespace {
// Lane uifuzz1 (docs/lanes/uifuzz1.md): a straight line to show. MakeEdge of two points checks its own end against the point
// and refuses when the model is so wide (a length typed with digits too many) that the last digit is over the tolerance;
// every redraw then failed. From the line itself nothing is checked; no length at all gives the shortest there is.
TopoDS_Edge straightEdge(const gp_Pnt& a, const gp_Pnt& b) {
  const double length = a.Distance(b);
  const bool some = length > 1e-6;
  return BRepBuilderAPI_MakeEdge(gp_Lin(a, some ? gp_Dir(gp_Vec(a, b)) : gp::DX()), 0.0, some ? length : 1e-6).Edge();
}

// Lane uifuzz1: how finely a shape is drawn. A circle pulled towards the horizon is hundreds of km across; its face drawn to
// 1 mm took 10 GB and the program was ended. Up to 1 km as set; wider, a millionth of the size (nothing of it is seen).
double deflectionFor(const TopoDS_Shape& shape, double set) {
  double widest = 0.0;
  for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
    const TopoDS_Edge& edge = TopoDS::Edge(e.Current());
    if (BRep_Tool::Degenerated(edge)) continue;
    const BRepAdaptor_Curve curve(edge);
    if (curve.GetType() == GeomAbs_Line) continue;
    if (curve.GetType() == GeomAbs_Circle) {
      widest = std::max(widest, 2.0 * curve.Circle().Radius() * std::min(1.0, std::abs(curve.LastParameter() - curve.FirstParameter())));
    } else {
      Bnd_Box box;
      BRepBndLib::Add(edge, box);
      if (!box.IsVoid() && !box.IsOpen()) widest = std::max(widest, box.CornerMin().Distance(box.CornerMax()));
    }
  }
  return widest > 1e6 ? std::max(set, widest * 1e-6) : set;
}
void drawFinely(const Handle(AIS_Shape)& ais, double set) {
  if (const double d = deflectionFor(ais->Shape(), set); d > set) {
    ais->Attributes()->SetTypeOfDeflection(Aspect_TOD_ABSOLUTE);
    ais->Attributes()->SetMaximalChordialDeviation(d);
  }
}

// Lane uifix3: the plan's scale on the screen (px per mm) from which the names of devices and fixtures are drawn.
constexpr double kThingNamesFrom = 0.1;
// Sky above the horizon, ground below (SketchUp's default style), drawn in
// screen pixels behind everything. `horizon` counts rows from the top.
class Backdrop : public AIS_InteractiveObject {
 public:
  Backdrop(int width, int height, int horizon, bool under)
      : width_(width), height_(height), horizon_(horizon), under_(under) {}
  void Compute(const Handle(PrsMgr_PresentationManager)&, const Handle(Prs3d_Presentation)& prs,
               const Standard_Integer) override {
    const Quantity_Color skyTop(0.82, 0.85, 0.87, Quantity_TOC_sRGB), skyLow(0.95, 0.95, 0.96, Quantity_TOC_sRGB),
        ground(0.80, 0.80, 0.78, Quantity_TOC_sRGB);
    Handle(Graphic3d_ArrayOfTriangles) tris = new Graphic3d_ArrayOfTriangles(12, 0, Graphic3d_ArrayFlags_VertexColor);
    auto band = [&](double y0, double y1, const Quantity_Color& c0, const Quantity_Color& c1) {
      if (y1 - y0 < 0.5) return;
      const double w = width_;
      tris->AddVertex(gp_Pnt(0, y0, 0), c0);
      tris->AddVertex(gp_Pnt(w, y0, 0), c0);
      tris->AddVertex(gp_Pnt(w, y1, 0), c1);
      tris->AddVertex(gp_Pnt(0, y0, 0), c0);
      tris->AddVertex(gp_Pnt(w, y1, 0), c1);
      tris->AddVertex(gp_Pnt(0, y1, 0), c1);
    };
    // Screen y from the bottom: the horizon line and the bands either side.
    const double h = height_, line = std::clamp(h - horizon_, 0.0, h);
    if (!under_) {
      band(0, line, ground, ground);
      band(line, h, skyLow, skyTop);
    } else {
      band(0, line, skyTop, skyLow);
      band(line, h, ground, ground);
    }
    if (tris->VertexNumber() == 0) return;
    Handle(Graphic3d_AspectFillArea3d) aspect = new Graphic3d_AspectFillArea3d();
    aspect->SetShadingModel(Graphic3d_TypeOfShadingModel_Unlit);
    aspect->SetInteriorStyle(Aspect_IS_SOLID);
    Handle(Graphic3d_Group) group = prs->NewGroup();
    group->SetGroupPrimitivesAspect(aspect);
    group->AddPrimitiveArray(tris);
  }
  void ComputeSelection(const Handle(SelectMgr_Selection)&, const Standard_Integer) override {}

 private:
  int width_, height_, horizon_;
  bool under_;
};

// Selected faces as SketchUp shows them: blue dots over the face's own
// colour (a material stays recognisable), a fixed pixel pattern whatever
// the zoom, drawn just in front of the face.
Handle(Graphic3d_ShaderProgram) selectionDotsProgram() {
  static Handle(Graphic3d_ShaderProgram) program;
  if (!program.IsNull()) return program;
  program = new Graphic3d_ShaderProgram();
  program->AttachShader(Graphic3d_ShaderObject::CreateFromSource(
      Graphic3d_TOS_VERTEX,
      "void main() { gl_Position = occProjectionMatrix * occWorldViewMatrix * occModelWorldMatrix * occVertex; }"));
  program->AttachShader(Graphic3d_ShaderObject::CreateFromSource(
      Graphic3d_TOS_FRAGMENT,
      "void main() {\n"
      "  vec2 cell = mod(floor(gl_FragCoord.xy), 4.0);\n"
      "  if (cell.x != 0.0 || cell.y != 0.0) discard;\n"
      "  occSetFragColor(vec4(0.05, 0.15, 0.80, 1.0));\n"
      "}"));
  return program;
}

Handle(AIS_Shape) makeSelectionDots(const TopoDS_Shape& faces) {
  Handle(AIS_Shape) dots = new AIS_Shape(faces);
  drawFinely(dots, 1.0);
  const Handle(Prs3d_Drawer)& drawer = dots->Attributes();
  drawer->SetFaceBoundaryDraw(Standard_False);
  drawer->SetupOwnShadingAspect();
  const Handle(Graphic3d_AspectFillArea3d)& aspect = drawer->ShadingAspect()->Aspect();
  aspect->SetShaderProgram(selectionDotsProgram());
  aspect->SetPolygonOffsets(Aspect_POM_Fill, -1.0f, -2.0f);  // in front of the face it marks
  return dots;
}

// Faces with a picture material: the picture tiled over them (texel
// coordinates in tiles), lit like the faces, drawn just in front of them.
class TexturedFaces : public AIS_InteractiveObject {
 public:
  struct Layer {
    Handle(Graphic3d_Texture2D) texture;
    Handle(Graphic3d_ArrayOfTriangles) triangles;
    double opacity = 1.0;
  };
  std::vector<Layer> layers;
  void Compute(const Handle(PrsMgr_PresentationManager)&, const Handle(Prs3d_Presentation)& prs,
               const Standard_Integer) override {
    for (const Layer& layer : layers) {
      Graphic3d_MaterialAspect material(Graphic3d_NameOfMaterial_Plastified);
      material.SetColor(Quantity_NOC_WHITE);
      if (layer.opacity < 1.0) material.SetTransparency(static_cast<float>(1.0 - layer.opacity));
      Handle(Graphic3d_AspectFillArea3d) aspect = new Graphic3d_AspectFillArea3d();
      aspect->SetInteriorStyle(Aspect_IS_SOLID);
      aspect->SetInteriorColor(Quantity_NOC_WHITE);
      aspect->SetFrontMaterial(material);
      aspect->SetBackMaterial(material);
      aspect->SetDistinguishOff();
      aspect->SetTextureMap(layer.texture);
      aspect->SetTextureMapOn();
      aspect->SetPolygonOffsets(Aspect_POM_Fill, -0.5f, -1.0f);  // over the plain face
      Handle(Graphic3d_Group) group = prs->NewGroup();
      group->SetGroupPrimitivesAspect(aspect);
      group->AddPrimitiveArray(layer.triangles);
    }
  }
  void ComputeSelection(const Handle(SelectMgr_Selection)&, const Standard_Integer) override {}
};

// A texture from pixels in memory (pictures, the sky / ground background).
class PixmapTexture : public Graphic3d_Texture2D {
 public:
  explicit PixmapTexture(const Handle(Image_PixMap)& pixels)
#if OCC_VERSION_HEX >= 0x070700
      : Graphic3d_Texture2D(pixels, Graphic3d_TypeOfTexture_2D) {}
#else
      : Graphic3d_Texture2D(pixels, Graphic3d_TOT_2D) {}
#endif
};
}  // namespace
namespace {

Quantity_Color rgb(double r, double g, double b) { return Quantity_Color(r, g, b, Quantity_TOC_RGB); }

const Quantity_Color kAxisColors[3] = {rgb(0.85, 0.1, 0.1), rgb(0.1, 0.65, 0.1), rgb(0.1, 0.2, 0.9)};
const Quantity_Color kSelectedColor = rgb(0.45, 0.62, 0.95);
const Quantity_Color kSelectedEdgeColor = rgb(0.05, 0.15, 0.80);
// Lane perfviewport (handson-pre 8): the lines of what lies under the floor of a plan (its framing, the boards).
const Quantity_Color kUnderFloorEdgeColor = rgb(0.70, 0.70, 0.72);
const Quantity_Color kLockedColor = rgb(0.9, 0.05, 0.05);

Quantity_Color snapColor(snap::SnapKind kind) {
  switch (kind) {
    case snap::SnapKind::Endpoint: return rgb(0.0, 0.7, 0.0);
    case snap::SnapKind::Midpoint: return rgb(0.0, 0.75, 0.85);
    case snap::SnapKind::OnEdge: return rgb(0.9, 0.0, 0.0);
    case snap::SnapKind::OnFace: return rgb(0.2, 0.3, 1.0);
    case snap::SnapKind::Origin: return rgb(0.95, 0.65, 0.0);
    case snap::SnapKind::AxisX: return kAxisColors[0];
    case snap::SnapKind::AxisY: return kAxisColors[1];
    case snap::SnapKind::AxisZ: return kAxisColors[2];
    case snap::SnapKind::Locked: return rgb(0.6, 0.1, 0.7);
    case snap::SnapKind::Intersection: return rgb(0.0, 0.55, 0.3);
    case snap::SnapKind::GridPoint: return rgb(0.55, 0.35, 0.0);  // C9-1 (docs/lanes/ux4.md)
    // Lane snaps (docs/lanes/snaps.md)
    case snap::SnapKind::Center: return rgb(0.8, 0.0, 0.6);
    case snap::SnapKind::ApparentIntersection: return rgb(0.0, 0.55, 0.3);
    case snap::SnapKind::Extension: return rgb(0.55, 0.0, 0.8);
    case snap::SnapKind::PerpendicularFoot: return rgb(0.85, 0.35, 0.0);
    case snap::SnapKind::Tangent: return rgb(0.0, 0.45, 0.75);
    default: return rgb(0.3, 0.3, 0.3);
  }
}

bool sameLocatedShape(const TopoDS_Shape& a, const TopoDS_Shape& b) {
  if (a.TShape() != b.TShape() || a.Orientation() != b.Orientation()) return false;
  const gp_Trsf ta = a.Location().Transformation();
  const gp_Trsf tb = b.Location().Transformation();
  for (int r = 1; r <= 3; ++r) {
    for (int c = 1; c <= 4; ++c) {
      if (std::abs(ta.Value(r, c) - tb.Value(r, c)) > 1e-12) return false;
    }
  }
  return true;
}

}  // namespace

Viewport::Viewport(doc::Modeler& modeler, QWidget* parent)
    : QWidget(parent), modeler_(modeler), wheelRatio_(wheel::kDefaultRatioPerNotch) {
  setAttribute(Qt::WA_PaintOnScreen);
  setAttribute(Qt::WA_NoSystemBackground);
  setAttribute(Qt::WA_NativeWindow);
  setAttribute(Qt::WA_OpaquePaintEvent);
  setMouseTracking(true);
  setFocusPolicy(Qt::StrongFocus);
  setMinimumSize(320, 240);

  syncTimer_.setSingleShot(true);
  syncTimer_.setInterval(0);
  connect(&syncTimer_, &QTimer::timeout, this, &Viewport::syncSlice);
  interactionQualityTimer_.setSingleShot(true);
  interactionQualityTimer_.setInterval(180);
  connect(&interactionQualityTimer_, &QTimer::timeout, this, [this] {
    if (drag_ != Drag::None) { interactionQualityTimer_.start(); return; }
    restoreRenderingQuality();
  });
  wheelClock_.start();
  if (const QString log = qEnvironmentVariable("SBR_WHEEL_LOG"); !log.isEmpty()) {
    wheelLog_ = std::make_unique<QFile>(log);
    if (wheelLog_->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
      wheelLog_->write("ms\tdevice\tangle_x\tangle_y\tpixel_x\tpixel_y\tinverted\tphase\tx\ty\tdpr\tnotches"
                       "\tprojection\tfov\teye\tcenter\tscale\tanchor\tsource\n");
    } else {
      wheelLog_.reset();
    }
  }
}

Viewport::~Viewport() = default;

// docs/lanes/smallfix4.md: which GPU draws the 3D view (OpenGL's vendor, renderer and version, from OCCT).
QString Viewport::graphicsDevice() const {
  if (view_.IsNull()) return {};
  TColStd_IndexedDataMapOfStringString info;
  view_->DiagnosticInformation(info, Graphic3d_DiagnosticInfo_Device);
  QStringList parts;
  for (const char* key : {"GLvendor", "GLdevice", "GLversion"})
    if (info.Contains(key)) parts << QString::fromUtf8(info.FindFromKey(key).ToCString());
  return parts.join(QStringLiteral(" / "));
}

void Viewport::initViewer() {
  try {
    Handle(Aspect_DisplayConnection) display = new Aspect_DisplayConnection();
    Handle(OpenGl_GraphicDriver) driver = new OpenGl_GraphicDriver(display, Standard_False);
    viewer_ = new V3d_Viewer(driver);
    viewer_->SetDefaultLights();
    viewer_->SetLightOn();
    context_ = new AIS_InteractiveContext(viewer_);
    {  // The results' labels: see-through faces are drawn last of a run of layers, over a label of the same run. A layer that
       // clears the depth ends the run, so the labels come after every coloured face.
      Graphic3d_ZLayerSettings above;
      above.SetName("diagnostic labels");
      above.SetEnableDepthTest(false);
      above.SetEnableDepthWrite(false);
      above.SetImmediate(true);  // drawn with the layers it stands over (Topmost, TopOSD), which come after all others
      above.SetClearDepth(true);
      if (!viewer_->InsertLayerAfter(diagnosticLabelLayer_, above, Graphic3d_ZLayerId_TopOSD)) diagnosticLabelLayer_ = Graphic3d_ZLayerId_TopOSD;
    }
    // No pre-highlight under the cursor (SketchUp): what the tools point at
    // is detected only; selections are drawn by setHighlightedElements /
    // setSelection. A pre-highlight could also stay drawn on geometry that
    // an edit had already replaced.
    context_->SetAutomaticHilight(Standard_False);

    view_ = viewer_->CreateView();
    // Lane guispeed1: OCCT drew the whole view inside each change of the camera (turning to a plan: 3 to 4 drawings nobody sees,
    // most of the time a plan of 例題H took). redraw() draws once, after all of it.
    view_->SetImmediateUpdate(Standard_False);
#ifdef _WIN32
    Handle(WNT_Window) window = new WNT_Window(reinterpret_cast<Aspect_Handle>(winId()));
#else
    Handle(Xw_Window) window = new Xw_Window(display, static_cast<Aspect_Drawable>(winId()));
#endif
    view_->SetWindow(window);
    if (!window->IsMapped()) window->Map();
  } catch (const Standard_Failure& e) {
    view_.Nullify();
    QMessageBox::critical(this, tr("OpenGL エラー"),
                          tr("3Dビューを初期化できませんでした: %1").arg(QString::fromStdString(sbr::kernelMessage(e))));
    return;
  }

  qInfo("SketchBRep: 3D view on %s", qPrintable(graphicsDevice()));  // docs/lanes/smallfix4.md
  view_->SetBackgroundColor(rgb(0.95, 0.95, 0.96));  // behind the sky / ground backdrop
  view_->TriedronDisplay(Aspect_TOTP_LEFT_LOWER, Quantity_NOC_GRAY20, 0.08, V3d_ZBUFFER);
  view_->ChangeRenderingParams().IsAntialiasingEnabled = Standard_True;
  view_->ChangeRenderingParams().NbMsaaSamples = 4;

  const Handle(Prs3d_Drawer)& drawer = context_->DefaultDrawer();
  drawer->SetFaceBoundaryDraw(Standard_True);
  drawer->SetFaceBoundaryAspect(new Prs3d_LineAspect(Quantity_NOC_BLACK, Aspect_TOL_SOLID, 1.0));
  drawer->SetTypeOfDeflection(Aspect_TOD_ABSOLUTE);
  drawer->SetMaximalChordialDeviation(quality_.linearDeflection);
  drawer->SetDeviationAngle(quality_.angularDeflection);
  context_->SetDisplayMode(AIS_Shaded, Standard_False);
  fitPickTolerance();

  const Handle(Prs3d_Drawer)& hover = context_->HighlightStyle(Prs3d_TypeOfHighlight_LocalDynamic);
  hover->SetColor(rgb(1.0, 0.75, 0.1));
  hover->SetTransparency(0.3f);
  context_->HighlightStyle(Prs3d_TypeOfHighlight_Dynamic)->SetColor(rgb(0.25, 0.55, 1.0));

  displayAxes();
  restoreCamera(modeler_.document().settings().camera);
}

void Viewport::displayAxes() {
  const double extent = 1.0e6;
  const gp_Dir dirs[3] = {gp::DX(), gp::DY(), gp::DZ()};
  for (int i = 0; i < 3; ++i) {
    const gp_Pnt a(0, 0, 0);
    const gp_Pnt b = a.Translated(gp_Vec(dirs[i]) * extent);
    const gp_Pnt c = a.Translated(gp_Vec(dirs[i]) * -extent);
    for (int half = 0; half < 2; ++half) {
      Handle(AIS_Shape) axis = new AIS_Shape(straightEdge(a, half == 0 ? b : c));
      axis->SetColor(kAxisColors[i]);
      axis->Attributes()->SetWireAspect(new Prs3d_LineAspect(
          kAxisColors[i], half == 0 ? Aspect_TOL_SOLID : Aspect_TOL_DOT, 1.5));
      axis->SetInfiniteState(Standard_True);
      context_->Display(axis, AIS_WireFrame, -1, Standard_False);
      axes_.push_back(axis);
    }
  }
}

// --- Qt events ----------------------------------------------------------------

void Viewport::showEvent(QShowEvent* event) {
  QWidget::showEvent(event);
  if (view_.IsNull()) {
    initViewer();
    if (!view_.IsNull()) view_->MustBeResized();
    syncNow();
  }
}

void Viewport::paintEvent(QPaintEvent*) { renderNow(); }

void Viewport::resizeEvent(QResizeEvent*) {
  if (!view_.IsNull()) view_->MustBeResized();
  hideSnapTip();  // placed for the old size; back on the next move
  redraw();
}

// Lane dpi175: how far beside a line it is still picked. OCCT adds a line's own 3 pixels to this, of the screen and not of the
// scaled ones, so that the reach shrank as the display was enlarged (9 pixels in all at 100 %, 7.4 at 175 %).
int Viewport::pickToleranceFor(double pixelRatio) { return static_cast<int>(std::lround(9.0 * pixelRatio)) - 3; }

// Set again as the window comes to a screen of another scale, not at the start only.
void Viewport::fitPickTolerance() {
  const int now = pickToleranceFor(devicePixelRatioF());
  if (now == pickTolerance_) return;
  pickTolerance_ = now;
  context_->SetPixelTolerance(now);
}

QPoint Viewport::devicePos(const QPoint& logical) const {
  const double dpr = devicePixelRatioF();
  return QPoint(static_cast<int>(std::lround(logical.x() * dpr)),
                static_cast<int>(std::lround(logical.y() * dpr)));
}

void Viewport::mousePressEvent(QMouseEvent* event) {
  setFocus();
  if (view_.IsNull()) return;
  if (event->button() == Qt::RightButton) {
    emit contextMenuRequested(event->position().toPoint());
    return;
  }
  if (event->button() == Qt::MiddleButton) {
    // A fixed plan / elevation is never turned: the middle button pans.
    drag_ = (event->modifiers() & Qt::ShiftModifier) || lockedView_ ? Drag::Pan : Drag::Orbit;
    lastDragPos_ = event->position().toPoint();
    setCursor(drag_ == Drag::Pan ? Qt::SizeAllCursor : Qt::ClosedHandCursor);
    if (drag_ == Drag::Orbit) {
      // Orbit around what is under the cursor (geometry or ground), like
      // SketchUp; fall back to the view centre.
      const snap::SnapResult r = snap(lastDragPos_, std::nullopt, std::nullopt, std::nullopt);
      orbitPivot_ = r.valid() ? r.point : view_->Camera()->Center();
    }
    return;
  }
  // Middle held, then left (CAM-01): a pan, never a click of the tool (no
  // stray point); its release and a double-click are the camera's too.
  if (event->button() == Qt::LeftButton && drag_ != Drag::None) {
    drag_ = Drag::Pan;
    leftInCameraDrag_ = true;
    setCursor(Qt::SizeAllCursor);
    return;
  }
  if (event->button() == Qt::LeftButton && tool_) {
    typing_ = false;
    emit aboutToClick();
    const bool before = tool_->underway();
    toolCall([&] { tool_->mousePress(ToolEvent{event->position().toPoint(), event->modifiers()}); });
    drawPress_.reset();
    if (!before && tool_ && tool_->drawsByDragging()) drawPress_ = event->position().toPoint();
    emit toolInput();
  }
}

bool Viewport::toolCall(const std::function<void()>& call) {
  // A geometry kernel exception inside a tool (a degenerate preview, an
  // unexpected shape) must not take the program and the model down with
  // it: the tool starts over and the user is told. Model edits are applied
  // whole at the end of an operation, so the document stays as it was.
  QString failure;
  try {
    call();
    return true;
  } catch (const Standard_Failure& e) {
    failure = QString::fromStdString(sbr::kernelMessage(e));
  } catch (const std::exception& e) {
    failure = QString::fromUtf8(e.what());
  }
  try {
    if (tool_) tool_->cancel();
    // A step group the tool had opened is taken back whole, so later
    // edits do not pile into it.
    modeler_.history().abortTo(0);
  } catch (...) {
  }
  clearPreview();
  emit toolFailed(failure);
  return false;
}

void Viewport::mouseReleaseEvent(QMouseEvent* event) {
  if (event->button() == Qt::MiddleButton) {
    drag_ = Drag::None;
    setCursor(toolCursor_);
    return;
  }
  if (event->button() == Qt::LeftButton && leftInCameraDrag_) {
    leftInCameraDrag_ = false;
    if (drag_ == Drag::Pan && (event->buttons() & Qt::MiddleButton)) {
      drag_ = (event->modifiers() & Qt::ShiftModifier) || lockedView_ ? Drag::Pan : Drag::Orbit;  // back to the middle's own
      setCursor(drag_ == Drag::Pan ? Qt::SizeAllCursor : Qt::ClosedHandCursor);
    }
    return;
  }
  if (event->button() == Qt::LeftButton && tool_) {
    toolCall([&] { tool_->mouseRelease(ToolEvent{event->position().toPoint(), event->modifiers()}); });
    // Lane modeltools1 (SketchUp): begun by this press and let go elsewhere: drawn by dragging. A click that shook a little
    // stays a click.
    const std::optional<QPoint> pressed = std::exchange(drawPress_, std::nullopt);
    if (pressed && tool_ && tool_->drawsByDragging() && (event->position().toPoint() - *pressed).manhattanLength() >= 12)
      toolCall([&] { tool_->mousePress(ToolEvent{event->position().toPoint(), event->modifiers()}); });
    emit toolInput();
  }
}

void Viewport::mouseMoveEvent(QMouseEvent* event) {
  if (view_.IsNull()) return;
  const QPoint pos = event->position().toPoint();
  beginInteractiveRendering();
  if (drag_ != Drag::None) {
    const QPoint delta = pos - lastDragPos_;
    lastDragPos_ = pos;
    if (drag_ == Drag::Orbit && !(event->modifiers() & Qt::ShiftModifier) && !lockedView_) {
      orbit(delta);
    } else {
      const QPoint d = devicePos(delta);
      // Each step from where the view is now (theToStart = true): with
      // false OCCT pans relative to a remembered start, so the small steps
      // of a real mouse never add up and the view only shivers.
      view_->Pan(d.x(), -d.y(), 1.0, Standard_True);
    }
    redraw();
    return;
  }
  snapCursor_ = pos;  // the label by the cursor follows it for the tools that do not snap too
  if (tool_) toolCall([&] { tool_->mouseMove(ToolEvent{pos, event->modifiers()}); });
}

void Viewport::mouseDoubleClickEvent(QMouseEvent* event) {
  const QPoint pos = event->position().toPoint();
  if (event->button() == Qt::LeftButton && (drag_ != Drag::None || leftInCameraDrag_)) return;
  bool consumed = false;
  if (event->button() == Qt::LeftButton && tool_) {
    toolCall([&] { consumed = tool_->mouseDoubleClick(ToolEvent{pos, event->modifiers()}); });
  }
  if (consumed) {
    emit toolInput();
    return;
  }
  // Only the middle button: a left double-click that hits nothing (a miss,
  // empty space) must not jump the view.
  if (event->button() == Qt::MiddleButton) emit focusRequested(pos);
}

void Viewport::wheelEvent(QWheelEvent* event) {
  event->accept();
  if (view_.IsNull()) return;
  const double q = wheel::notches(event->angleDelta(), event->pixelDelta()) * (wheelInverted_ ? -1.0 : 1.0);
  if (q != 0.0) zoomWheel(event->position(), q);
  logWheel(event, q);
  if (q == 0.0) return;
  // The drawing in progress stays; its preview follows the new view (the
  // cursor now points at another place of the model).
  if (tool_ && drag_ == Drag::None) {
    toolCall([&] { tool_->mouseMove(ToolEvent{event->position().toPoint(), event->modifiers()}); });
  }
}

void Viewport::setWheelZoom(double ratioPerNotch, bool inverted) {
  wheelRatio_ = std::clamp(ratioPerNotch, 1.01, 4.0);
  wheelInverted_ = inverted;
}

std::optional<gp_Pnt> Viewport::lastWheelAnchor() const {
  if (!wheel_.active) return std::nullopt;
  return wheel_.anchor;
}

void Viewport::acquireWheelAnchor(const QPointF& pos) {
  // What is under the cursor: a face of the model (as shown: hidden objects,
  // guides and previews are not in the snap index) or else the ground.
  // Nothing there: a point on the cursor's ray at the depth of the last
  // anchor on something, or of the camera's focus, so the zoom never jumps
  // to the world origin or the model's centre.
  const Handle(Graphic3d_Camera)& camera = view_->Camera();
  const QPoint p = pos.toPoint();
  const snap::Ray ray = rayAt(p);
  const gp_Dir forward = camera->Direction();
  const gp_Pnt eye = camera->Eye();
  wheel_.virtualAnchor = false;
  if (const auto face = faceAt(p)) {
    wheel_.anchor = face->first;
    wheel_.source = "face";
    wheel_.lastSolid = wheel_.anchor;
    return;
  }
  double depth = eye.Distance(camera->Center());
  wheel_.source = "focus";
  if (wheel_.lastSolid) {
    const double last = gp_Vec(eye, *wheel_.lastSolid).Dot(gp_Vec(forward));
    if (last > wheel::kMinDistance) {
      depth = last;
      wheel_.source = "depth";
    }
  }
  if (std::abs(ray.direction.Z()) > 1e-9) {
    const double t = -ray.origin.Z() / ray.direction.Z();
    const gp_Pnt ground = ray.origin.Translated(gp_Vec(ray.direction) * t);
    const double groundDepth = gp_Vec(eye, ground).Dot(gp_Vec(forward));
    // Near the horizon the ground is far away; past a few times the usual
    // depth it would make one notch a huge step, so it is not used there.
    if (t > 0 && groundDepth > 0 && (camera->IsOrthographic() || groundDepth <= 3.0 * depth)) {
      wheel_.anchor = ground;
      wheel_.source = "ground";
      wheel_.lastSolid = ground;
      return;
    }
  }
  const double along = ray.direction.Dot(forward);
  if (camera->IsOrthographic() || along < 1e-6) {
    // Across the view the depth does not matter; take the focus plane.
    const double t = gp_Vec(ray.origin, camera->Center()).Dot(gp_Vec(ray.direction));
    wheel_.anchor = ray.origin.Translated(gp_Vec(ray.direction) * t);
  } else {
    wheel_.anchor = ray.origin.Translated(gp_Vec(ray.direction) * (std::max(depth, wheel::kMinVirtualDepth) / along));
  }
  wheel_.virtualAnchor = true;
}

void Viewport::zoomWheel(const QPointF& pos, double notches) {
  if (view_.IsNull() || notches == 0.0) return;
  beginInteractiveRendering();
  const Handle(Graphic3d_Camera)& camera = view_->Camera();
  const qint64 now = wheelClock_.elapsed();
  // Same gesture: close in time, the cursor (nearly) still, and the camera
  // as the last step left it (no orbit or view change in between).
  const QPointF moved = pos - wheel_.pos;
  const bool sameGesture = wheel_.active && now - wheel_.lastMs <= wheel::kGestureGapMs &&
                           std::abs(moved.x()) + std::abs(moved.y()) <= wheel::kGestureMovePx &&
                           camera->Eye().Distance(wheel_.eyeAfter) < 1e-6 &&
                           std::abs(camera->Scale() - wheel_.scaleAfter) <= 1e-9 * wheel_.scaleAfter;
  if (!sameGesture) {
    acquireWheelAnchor(pos);
    const gp_Vec toward(camera->Eye(), wheel_.anchor);
    wheel_.approach = toward.SquareMagnitude() > 1e-18 ? gp_Dir(toward) : rayAt(pos.toPoint()).direction;
  }
  wheel_.active = true;
  wheel_.lastMs = now;
  wheel_.pos = pos;
  const double ratio = std::pow(wheelRatio_, notches);
  if (camera->IsOrthographic()) {
    const wheel::Pose pose = wheel::zoomOrthographic(camera->Eye(), camera->Center(), camera->Direction(),
                                                     camera->Scale(), wheel_.anchor, ratio);
    camera->SetEyeAndCenter(pose.eye, pose.center);
    camera->SetScale(pose.scale);
  } else {
    if (wheel_.virtualAnchor && notches > 0) {
      // An anchor in empty space keeps ahead (along the cursor's ray, so it
      // stays under the cursor): flying through empty space never stalls.
      const gp_Vec ahead(camera->Eye(), wheel_.anchor);
      const double distance = ahead.Magnitude();
      if (distance < wheel::kMinVirtualDepth && distance > 1e-9) {
        wheel_.anchor = camera->Eye().Translated(ahead * (wheel::kMinVirtualDepth / distance));
      }
    }
    const wheel::Pose pose = std::string_view(wheel_.source) == "face"
        ? wheel::zoomThroughSurface(camera->Eye(), camera->Center(), wheel_.anchor, wheel_.approach, ratio)
        : wheel::zoomPerspective(camera->Eye(), camera->Center(), wheel_.anchor, ratio);
    camera->SetEyeAndCenter(pose.eye, pose.center);
  }
  wheel_.eyeAfter = camera->Eye();
  wheel_.scaleAfter = camera->Scale();
  view_->Invalidate();
  redraw();
}

void Viewport::logWheel(const QWheelEvent* event, double notches) {
  if (!wheelLog_) return;
  const Handle(Graphic3d_Camera)& c = view_->Camera();
  auto point = [](const gp_Pnt& p) { return QStringLiteral("%1,%2,%3").arg(p.X()).arg(p.Y()).arg(p.Z()); };
  const QStringList fields = {
      QString::number(wheelClock_.elapsed()),
      event->pointingDevice() ? event->pointingDevice()->name() : QString(),
      QString::number(event->angleDelta().x()), QString::number(event->angleDelta().y()),
      QString::number(event->pixelDelta().x()), QString::number(event->pixelDelta().y()),
      QString::number(event->inverted() ? 1 : 0), QString::number(static_cast<int>(event->phase())),
      QString::number(event->position().x()), QString::number(event->position().y()),
      QString::number(devicePixelRatioF()), QString::number(notches, 'g', 9),
      c->IsOrthographic() ? QStringLiteral("ortho") : QStringLiteral("persp"), QString::number(c->FOVy()),
      point(c->Eye()), point(c->Center()), QString::number(c->Scale(), 'g', 9),
      wheel_.active ? point(wheel_.anchor) : QString(), QString::fromLatin1(wheel_.source)};
  wheelLog_->write((fields.join(QLatin1Char('\t')) + QLatin1Char('\n')).toUtf8());
  wheelLog_->flush();
}

void Viewport::setTool(Tool* tool) {
  tool_ = tool;
  typing_ = false;
  drawPress_.reset();
  setAttribute(Qt::WA_InputMethodEnabled, tool && tool->takesText());
}

void Viewport::inputMethodEvent(QInputMethodEvent* event) {
  // The text made with the input method goes to the measurement box (the room's name); what is being composed is
  // shown by the input method's own window.
  if (tool_ && tool_->takesText() && !event->commitString().isEmpty()) {
    typing_ = true;
    emit measurementText(event->commitString());
  }
  event->accept();
}

QVariant Viewport::inputMethodQuery(Qt::InputMethodQuery query) const {
  // The input method's window by the cursor.
  if (query == Qt::ImCursorRectangle || query == Qt::ImInputItemClipRectangle)
    return QRect(mapFromGlobal(QCursor::pos()), QSize(1, 16));
  if (query == Qt::ImEnabled) return tool_ && tool_->takesText();
  return QWidget::inputMethodQuery(query);
}

void Viewport::keyPressEvent(QKeyEvent* event) {
  if (event->key() == Qt::Key_Escape) {
    typing_ = false;
    emit escapePressed();
    return;
  }
  bool consumed = false;
  if (tool_) toolCall([&] { consumed = tool_->keyPress(event); });
  if (consumed) {
    emit toolInput();
    return;
  }
  switch (event->key()) {
    case Qt::Key_Backspace: emit measurementBackspace(); return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
      typing_ = false;
      emit measurementCommit();
      return;
    default: break;
  }
  const QString text = event->text();
  // Lane persona1b (F-02): the tool waits for a name: every typed character goes to the box (a letter, a space).
  if (tool_ && tool_->waitsForWords() && !text.isEmpty() && text.at(0).isPrint() &&
      !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
    typing_ = true;
    emit measurementText(text);
    return;
  }
  // Lane guifix4: a tool that takes words gets any text that is not a plain letter key (those stay shortcuts): kana and
  // kanji typed without the input method window, for example.
  if (tool_ && tool_->takesText() && !text.isEmpty() && text.at(0).isPrint() && text.at(0).unicode() >= 0x80) {
    typing_ = true;
    emit measurementText(text);
    return;
  }
  if (text.size() == 1) {
    const QChar c = text.at(0);
    if (c.isDigit() || QStringLiteral(".,;-+ mcMCxX*/sS[]<>").contains(c)) {
      typing_ = true;
      emit measurementChar(c);
      return;
    }
  }
  QWidget::keyPressEvent(event);
}

bool Viewport::event(QEvent* event) {
  if (event->type() == QEvent::ShortcutOverride) {
    auto* key = static_cast<QKeyEvent*>(event);
    const QString text = key->text();
    const bool plain = !(key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
    // Lane persona1b (F-02): while a tool waits for words, a letter is not a tool's shortcut.
    if (plain && tool_ && tool_->waitsForWords() && !text.isEmpty() && text.at(0).isPrint()) {
      event->accept();
      return true;
    }
    if (plain && text.size() == 1) {
      const QChar c = text.at(0);
      // Digits and signs always go to the value; letters only after a digit
      // (a lone "M" still picks the move tool).
      if (c.isDigit() || QStringLiteral(".,;-+*/[]<>").contains(c) ||
          (typing_ && QStringLiteral(" mcMCxXsS").contains(c))) {
        event->accept();
        return true;
      }
    }
  }
  return QWidget::event(event);
}

void Viewport::keyReleaseEvent(QKeyEvent* event) {
  bool consumed = false;
  if (tool_) toolCall([&] { consumed = tool_->keyRelease(event); });
  if (consumed) {
    emit toolInput();
    return;
  }
  QWidget::keyReleaseEvent(event);
}

// --- document display ---------------------------------------------------------

namespace {
// Open shapes and single faces show their back in another colour (as in
// SketchUp), so front and back can be told before painting.
const Quantity_Color kBackColor = rgb(0.56, 0.62, 0.78);

void showBackSide(const Handle(AIS_Shape)& ais, doc::ObjectKind kind) {
  if (kind != doc::ObjectKind::Shell && kind != doc::ObjectKind::Face) return;
  Handle(Prs3d_ShadingAspect) shading = ais->Attributes()->ShadingAspect();
  if (shading.IsNull()) return;
  shading->Aspect()->SetDistinguish(Standard_True);
  shading->SetColor(kBackColor, Aspect_TOFM_BACK_SIDE);
}
}  // namespace

namespace {
// A 2D texture from pixels in memory (OCCT keeps that constructor
// protected, and its "manual" convenience class is gone in 8.0).

}  // namespace

void Viewport::showImage(const Handle(AIS_Shape)& ais, const doc::ImageUnderlay& underlay) {
  ais->SetColor(Quantity_NOC_WHITE);
  const doc::Document::Image* stored = modeler_.document().findImage(underlay.image);
  QImage picture;
  if (!stored || !picture.loadFromData(reinterpret_cast<const uchar*>(stored->bytes.data()),
                                       static_cast<int>(stored->bytes.size()))) {
    ais->SetColor(Quantity_Color(0.9, 0.85, 0.85, Quantity_TOC_RGB));  // missing picture: a pale stand-in
    return;
  }
  // The texture maps over the face's parameter range: u along the plane's
  // x direction (the picture's width), v along its y direction; the rows go
  // in as stored (top row first), which puts the picture's top at +y.
  picture = picture.convertToFormat(QImage::Format_RGBA8888);
  Handle(Image_PixMap) pixels = new Image_PixMap();
  if (!pixels->InitTrash(Image_Format_RGBA, static_cast<Standard_Size>(picture.width()),
                         static_cast<Standard_Size>(picture.height()))) {
    return;
  }
  pixels->SetTopDown(false);
  for (int row = 0; row < picture.height(); ++row) {
    std::memcpy(pixels->ChangeRow(static_cast<Standard_Size>(row)), picture.constScanLine(row),
                static_cast<std::size_t>(picture.width()) * 4);
  }
  Handle(Graphic3d_Texture2D) texture = new PixmapTexture(pixels);
  texture->GetParams()->SetModulate(Standard_False);
  texture->GetParams()->SetRepeat(Standard_False);
  ais->Attributes()->SetupOwnShadingAspect();
  const Handle(Graphic3d_AspectFillArea3d)& aspect = ais->Attributes()->ShadingAspect()->Aspect();
  aspect->SetTextureMap(texture);
  aspect->SetTextureMapOn();
  aspect->SetShadingModel(Graphic3d_TypeOfShadingModel_Unlit);
  // Slightly behind whatever is drawn on it (traced outlines, floors).
  aspect->SetPolygonOffsets(Aspect_POM_Fill, 1.0f, 4.0f);
  if (underlay.opacity < 1.0) ais->SetTransparency(1.0 - underlay.opacity);
}

void Viewport::scheduleSync() { syncTimer_.start(0); }

void Viewport::displayWithPickMode(Entry& entry) {
  // Displayed straight with the selection the tool picks with (computing
  // another first, then replacing it, doubled the cost of every new
  // object). Selection mode -1 would make the object permanently
  // unselectable in OCCT 7.6: no pick mode displays with 0, deactivated.
  const bool lockedFaces = entry.locked && pickMode_ == PickMode::Faces;
  const int mode = pickMode_ == PickMode::Faces && !lockedFaces ? AIS_Shape::SelectionMode(TopAbs_FACE)
                   : pickMode_ == PickMode::Elements           ? AIS_Shape::SelectionMode(TopAbs_EDGE)
                                                               : 0;
  context_->Display(entry.ais, shaded_ ? AIS_Shaded : AIS_WireFrame, mode, Standard_False);
  if (!entry.edgeOverlay.IsNull() && !faceEdgesHidden()) context_->Display(entry.edgeOverlay, AIS_WireFrame, -1, Standard_False);
  if (pickMode_ == PickMode::Elements) {
    context_->Activate(entry.ais, AIS_Shape::SelectionMode(TopAbs_FACE));
  } else if (pickMode_ == PickMode::None || lockedFaces) {
    context_->Deactivate(entry.ais);
  }
}

bool Viewport::relocate(const doc::ObjectId& id, Entry& entry, const TopoDS_Shape& world) {
  if (world.TShape() != entry.canonicalWorld.TShape() || world.Orientation() != entry.canonicalWorld.Orientation()) {
    return false;
  }
  const gp_Trsf shown = world.Location().Transformation() * entry.builtLocation.Transformation().Inverted();
  if (std::abs(shown.ScaleFactor() - 1.0) > 1e-9 || shown.IsNegative()) return false;  // rigid only
  entry.shown = shown;
  const TopLoc_Location location(shown);
  context_->SetLocation(entry.ais, location);
  if (!entry.edgeOverlay.IsNull()) context_->SetLocation(entry.edgeOverlay, location);
  if (!entry.textureOverlay.IsNull()) context_->SetLocation(entry.textureOverlay, location);
  if (!entry.selectionDots.IsNull()) {
    // Shared dots are placed at the object's world transformation.
    const bool shared = !Handle(AIS_ConnectedInteractive)::DownCast(entry.selectionDots).IsNull();
    context_->SetLocation(entry.selectionDots, shared ? world.Location() : location);
  }
  entry.canonicalWorld = world;
  entry.canonicalFaces.Clear();
  entry.canonicalEdges.Clear();
  TopExp::MapShapes(world, TopAbs_FACE, entry.canonicalFaces);
  TopExp::MapShapes(world, TopAbs_EDGE, entry.canonicalEdges);
  inference_.setShape(id, world);
  return true;
}

void Viewport::releaseProto(const Entry& entry) {
  if (!entry.proto) return;
  const auto it = protos_.find(*entry.proto);
  if (it != protos_.end() && --it->second.users <= 0) protos_.erase(it);
}

namespace {
// docs/195: the edges of a wall that another wall of the same build-up (its layers) has too and
// that are not upright: the top and bottom of a mitred corner's diagonal, the line across the
// tops where two walls of one line meet. Not drawn, so the walls read as one, as in the plan
// drawings (docs/165); upright edges (real corners) stay. `edges`: the wall's shown edges (world).
std::vector<int> seamEdgesOfWall(const doc::Document& document, const doc::Object& wall,
                                 const TopTools_IndexedMapOfShape& edges) {
  std::vector<int> out;
  const auto kind = wall.attributes.find("kind"), layers = wall.attributes.find("wall_layers");
  if (kind == wall.attributes.end() || kind->second != "wall" || layers == wall.attributes.end() || layers->second.empty())
    return out;
  constexpr double same = 0.01;  // mm
  struct Segment {
    gp_Pnt a, b;
  };
  const auto segment = [&](const TopoDS_Shape& shape) -> std::optional<Segment> {
    BRepAdaptor_Curve curve(TopoDS::Edge(shape));
    if (curve.GetType() != GeomAbs_Line) return std::nullopt;
    Segment s{curve.Value(curve.FirstParameter()), curve.Value(curve.LastParameter())};
    if (s.a.Distance(s.b) < same || std::hypot(s.a.X() - s.b.X(), s.a.Y() - s.b.Y()) < same) return std::nullopt;  // upright
    return s;
  };
  Bnd_Box mine = document.worldBounds(wall);
  if (mine.IsVoid()) return out;
  mine.Enlarge(1.0);
  std::vector<Segment> others;
  for (const doc::Object& o : document.objects()) {
    if (o.id == wall.id || o.shape.IsNull()) continue;
    const auto k = o.attributes.find("kind"), l = o.attributes.find("wall_layers");
    if (k == o.attributes.end() || k->second != "wall" || l == o.attributes.end() || l->second != layers->second) continue;
    if (!document.isVisible(o.id) || document.worldBounds(o).IsOut(mine)) continue;
    for (TopExp_Explorer e(document.worldShape(o), TopAbs_EDGE); e.More(); e.Next())
      if (const auto s = segment(e.Current())) others.push_back(*s);
  }
  if (others.empty()) return out;
  for (int i = 1; i <= edges.Extent(); ++i) {
    const auto s = segment(edges(i));
    if (!s) continue;
    for (const Segment& t : others) {
      if ((s->a.Distance(t.a) < same && s->b.Distance(t.b) < same) || (s->a.Distance(t.b) < same && s->b.Distance(t.a) < same)) {
        out.push_back(i);
        break;
      }
    }
  }
  return out;
}
}  // namespace

Handle(AIS_Shape) Viewport::makeDisplay(const doc::Object& object, Entry& entry) {
  entry.canonicalWorld = modeler_.document().worldShape(object);
  entry.builtLocation = entry.canonicalWorld.Location();
  entry.shown = gp_Trsf();
  const TopoDS_Shape& local = object.shape;
  // Lane intersect: softened edges shade smooth on the object's own display copy (not shared with other placements).
  const std::vector<int> soft = doc::softEdgeIndices(object);
  // Lane sashmodel1: a wall whose sashes stand in holes cut to their inner size, shown with the frames' outlines cut out: the
  // same faces and edges in the same order, on this object's own copy.
  const auto wider = frameHoles_.find(object.id);
  const TopoDS_Shape seen = wider == frameHoles_.end() ? entry.canonicalWorld : draw::wallAsShown(entry.canonicalWorld, wider->second);
  if (!seen.IsPartner(entry.canonicalWorld)) {
    entry.displayShape = display::makeDisplayCopy(seen);
  } else if (local.Location().IsIdentity() && soft.empty()) {
    // Same local shape (e.g. every placement of a component): one display
    // copy and tessellation, placed per entry.
    const ProtoKey key{local.TShape().get(), static_cast<int>(local.Orientation())};
    Proto& proto = protos_[key];
    if (proto.display.IsNull()) proto.display = display::makeDisplayCopy(local);
    ++proto.users;
    entry.proto = key;
    const gp_Trsf world = modeler_.document().worldTransform(object);
    entry.displayShape =
        world.Form() == gp_Identity ? proto.display : proto.display.Moved(TopLoc_Location(world));
  } else {
    entry.displayShape = display::makeDisplayCopy(entry.canonicalWorld);
    if (!soft.empty()) {  // lane intersect
      display::DisplayQuality quality = quality_;
      quality.linearDeflection = deflectionFor(entry.displayShape, quality.linearDeflection);
      display::smoothAcrossSoftEdges(entry.displayShape, soft, quality);
    }
  }
  entry.displayFaces.Clear();
  entry.canonicalFaces.Clear();
  TopExp::MapShapes(entry.displayShape, TopAbs_FACE, entry.displayFaces);
  TopExp::MapShapes(entry.canonicalWorld, TopAbs_FACE, entry.canonicalFaces);
  entry.displayEdges.Clear();
  entry.canonicalEdges.Clear();
  TopExp::MapShapes(entry.displayShape, TopAbs_EDGE, entry.displayEdges);
  TopExp::MapShapes(entry.canonicalWorld, TopAbs_EDGE, entry.canonicalEdges);

  // Coloured shapes take per-face colours on the shared display copy: the
  // tessellation stays shared between placements whatever they are painted.
  // Only objects with faces painted on their own need it (plain ones stay
  // the cheaper AIS_Shape).
  Handle(AIS_Shape) ais = !faceColorsOf(object).empty() ? Handle(AIS_Shape)(new AIS_ColoredShape(entry.displayShape))
                                                        : new AIS_Shape(entry.displayShape);
  drawFinely(ais, quality_.linearDeflection);
  if (object.kind() == doc::ObjectKind::Curve) {
    const auto its = object.attributes.find("kind");
    ais->SetColor(Quantity_NOC_BLACK);
    ais->SetWidth(its != object.attributes.end() && its->second == "pipe_run" ? 1.0 : 2.0);
  } else if (object.kind() == doc::ObjectKind::Annotation) {
    ais->SetColor(Quantity_NOC_GRAY20);
    ais->SetWidth(1.0);
  } else if (object.kind() == doc::ObjectKind::Guide) {
    // Grid lines (通り芯) as drawn on drawings: dash-dot; other guides dashed.
    const bool grid = object.layer == "Grid";
    ais->SetColor(Quantity_NOC_GRAY50);
    ais->Attributes()->SetWireAspect(new Prs3d_LineAspect(grid ? Quantity_Color(0.35, 0.35, 0.40, Quantity_TOC_RGB)
                                                                : Quantity_Color(Quantity_NOC_GRAY50),
                                                           grid ? Aspect_TOL_DOTDASH : Aspect_TOL_DASH, 1.0));
  } else {
    const doc::Color c = modeler_.document().displayColor(object);
    ais->SetColor(rgb(c.r, c.g, c.b));
    showBackSide(ais, object.kind());
  }
  entry.hiddenEdges = doc::hiddenEdgeIndices(object);
  for (int i : seamEdgesOfWall(modeler_.document(), object, entry.displayEdges))
    if (std::find(entry.hiddenEdges.begin(), entry.hiddenEdges.end(), i) == entry.hiddenEdges.end()) entry.hiddenEdges.push_back(i);
  ais->Attributes()->SetFaceBoundaryDraw(entry.hiddenEdges.empty() && !faceEdgesHidden() ? Standard_True : Standard_False);
  entry.edgeOverlay.Nullify();
  if (!entry.hiddenEdges.empty()) {
    BRep_Builder builder;
    TopoDS_Compound shown;
    builder.MakeCompound(shown);
    for (int i = 1; i <= entry.displayEdges.Extent(); ++i) {
      if (std::find(entry.hiddenEdges.begin(), entry.hiddenEdges.end(), i) == entry.hiddenEdges.end()) {
        builder.Add(shown, entry.displayEdges(i));
      }
    }
    entry.edgeOverlay = new AIS_Shape(shown);
    drawFinely(entry.edgeOverlay, quality_.linearDeflection);
    entry.edgeOverlay->SetColor(Quantity_NOC_BLACK);
    entry.edgeOverlay->SetWidth(1.5);
  }
  if (const auto* image = std::get_if<doc::ImageUnderlay>(&object.recipe.base)) showImage(ais, *image);
  ais->Attributes()->SetFaceBoundaryAspect(
      new Prs3d_LineAspect(Quantity_NOC_BLACK, Aspect_TOL_SOLID, 1.5));
  // Profiles often lie on faces of solids (outline drawn on a wall): draw
  // them in a later layer that shares the depth buffer so they show on top
  // of coplanar faces without z-fighting, yet stay hidden behind geometry.
  if (object.kind() == doc::ObjectKind::Face || object.kind() == doc::ObjectKind::Curve ||
      object.kind() == doc::ObjectKind::Annotation) {
    ais->SetZLayer(Graphic3d_ZLayerId_Top);
    if (!entry.edgeOverlay.IsNull()) entry.edgeOverlay->SetZLayer(Graphic3d_ZLayerId_Top);
  }
  return ais;
}

void Viewport::removeDisplay(Entry& entry) {
  context_->Remove(entry.ais, Standard_False);
  if (!entry.textureOverlay.IsNull()) context_->Remove(entry.textureOverlay, Standard_False);
  if (!entry.selectionDots.IsNull()) context_->Remove(entry.selectionDots, Standard_False);
  if (!entry.edgeOverlay.IsNull()) context_->Remove(entry.edgeOverlay, Standard_False);
}

gp_Dir Viewport::viewDirection() const {
  if (view_.IsNull()) return -gp::DZ();
  return view_->Camera()->Direction();
}

void Viewport::setProposalGhost(const TopoDS_Shape& shape, const TopoDS_Shape& removed) {
  if (view_.IsNull()) return;
  if (!proposalGhost_.IsNull()) context_->Remove(proposalGhost_, Standard_False);
  proposalGhost_.Nullify();
  if (!proposalRemoved_.IsNull()) context_->Remove(proposalRemoved_, Standard_False);
  proposalRemoved_.Nullify();
  // Objects the proposal deletes: red, drawn over the model.
  bool anyRemoved = false;
  for (TopExp_Explorer e(removed, TopAbs_EDGE); e.More() && !anyRemoved; e.Next()) anyRemoved = true;
  if (!removed.IsNull() && anyRemoved) {
    proposalRemoved_ = new AIS_Shape(display::makeDisplayCopy(removed));
    proposalRemoved_->SetColor(Quantity_Color(0.9, 0.2, 0.15, Quantity_TOC_RGB));
    proposalRemoved_->SetTransparency(0.4);
    proposalRemoved_->SetZLayer(Graphic3d_ZLayerId_Top);
    context_->Display(proposalRemoved_, AIS_Shaded, -1, Standard_False);
  }
  if (!shape.IsNull()) {
    proposalGhost_ = new AIS_Shape(display::makeDisplayCopy(shape));
    proposalGhost_->SetColor(Quantity_Color(0.25, 0.5, 1.0, Quantity_TOC_RGB));
    proposalGhost_->SetTransparency(0.55);
    context_->Display(proposalGhost_, AIS_Shaded, -1, Standard_False);
  }
  redraw();
}

void Viewport::setRubberBand(const std::optional<QRect>& rect) {
  if (view_.IsNull()) return;
  if (!rect) {
    if (!rubberBand_.IsNull()) context_->Remove(rubberBand_, Standard_False);
    rubberBand_.Nullify();
    redraw();
    return;
  }
  if (rubberBand_.IsNull()) {
    rubberBand_ = new AIS_RubberBand(Quantity_Color(0.2, 0.4, 0.9, Quantity_TOC_RGB), Aspect_TOL_DASH,
                                     Quantity_Color(0.2, 0.4, 0.9, Quantity_TOC_RGB), 0.85, 1.0);
    rubberBand_->SetFilling(Standard_True);
    rubberBand_->SetDisplayMode(0);
    rubberBand_->SetZLayer(Graphic3d_ZLayerId_TopOSD);
    rubberBand_->SetTransformPersistence(new Graphic3d_TransformPers(Graphic3d_TMF_2d, Aspect_TOTP_LEFT_LOWER));
  }
  // OCCT's 2D overlay counts pixels from the bottom-left corner.
  const QPoint a = devicePos(rect->topLeft());
  const QPoint b = devicePos(rect->bottomRight());
  const int h = glSize_.height() > 0 ? glSize_.height() : static_cast<int>(height() * devicePixelRatioF());
  rubberBand_->SetRectangle(std::min(a.x(), b.x()), h - std::max(a.y(), b.y()), std::max(a.x(), b.x()),
                            h - std::min(a.y(), b.y()));
  if (context_->IsDisplayed(rubberBand_)) {
    context_->Redisplay(rubberBand_, Standard_False);
  } else {
    context_->Display(rubberBand_, 0, -1, Standard_False);
  }
  redraw();
}

void Viewport::setShowOpenEnds(bool show) {
  if (show == showOpenEnds_) return;
  showOpenEnds_ = show;
  scheduleSync();
}

void Viewport::syncOpenEnds() {
  if (!openEnds_.IsNull()) {
    context_->Remove(openEnds_, Standard_False);
    openEnds_.Nullify();
  }
  openEndCount_ = 0;
  if (!showOpenEnds_) return;
  const std::vector<gp_Pnt> ends = modeler_.openCurveEnds();
  if (ends.empty()) return;
  BRep_Builder builder;
  TopoDS_Compound compound;
  builder.MakeCompound(compound);
  for (const gp_Pnt& p : ends) builder.Add(compound, BRepBuilderAPI_MakeVertex(p).Vertex());
  openEnds_ = new AIS_Shape(compound);
  openEnds_->Attributes()->SetPointAspect(
      new Prs3d_PointAspect(Aspect_TOM_O_POINT, Quantity_Color(0.85, 0.2, 0.15, Quantity_TOC_RGB), 2.0));
  openEnds_->SetZLayer(Graphic3d_ZLayerId_Topmost);
  context_->Display(openEnds_, AIS_WireFrame, -1, Standard_False);
  openEndCount_ = static_cast<int>(ends.size());
}

void Viewport::syncSection() {
  const auto& document = modeler_.document();
  const auto& planes = document.settings().sections;
  const auto& display = document.settings().sectionDisplay;
  if (sectionMarkerSequence_ != document.sequence()) {
    const auto changed = document.changedSince(sectionMarkerSequence_);
    sectionBoundsDirty_ |= !changed || !changed->empty();
    sectionMarkerSequence_ = document.sequence();
  }
  if (!display.planes) {
    if (!sectionMarkers_.IsNull()) context_->Erase(sectionMarkers_, Standard_False);
  } else if (sectionMarkerKey_ != planes || sectionBoundsDirty_) {
    const bool any = std::any_of(planes.begin(), planes.end(), [](const auto& p) { return p.visible; });
    if (any && sectionBoundsDirty_) {
      sectionBounds_ = Bnd_Box();
      for (const auto& o : document.objects()) {
        if (o.kind() != doc::ObjectKind::Guide && o.kind() != doc::ObjectKind::Annotation && document.isVisible(o.id))
          sectionBounds_.Add(document.worldBounds(o));
      }
      sectionBoundsDirty_ = false;
      ++sectionBoundsScans_;
    }
    if (!sectionMarkers_.IsNull()) context_->Remove(sectionMarkers_, Standard_False);
    sectionMarkers_.Nullify();
    double half = 2000;
    gp_Pnt center(0, 0, 0);
    if (!sectionBounds_.IsVoid() && !sectionBounds_.IsOpen()) {
      double x, y, z, X, Y, Z;
      sectionBounds_.Get(x, y, z, X, Y, Z);
      center = gp_Pnt((x+X)/2, (y+Y)/2, (z+Z)/2);
      half = std::max(100.0, 0.6 * std::sqrt(sectionBounds_.SquareExtent()));
    }
    BRep_Builder builder;
    TopoDS_Compound markers;
    builder.MakeCompound(markers);
    for (const auto& p : planes) {
      if (!p.visible) continue;
      const gp_Pnt origin(p.origin[0], p.origin[1], p.origin[2]);
      const gp_Vec n(p.normal[0], p.normal[1], p.normal[2]);
      if (n.SquareMagnitude() < 1e-20) continue;
      const gp_Dir normal(n);
      const gp_Pnt at = center.Translated(-gp_Vec(normal) * gp_Vec(origin, center).Dot(gp_Vec(normal)));
      builder.Add(markers, BRepBuilderAPI_MakeFace(gp_Pln(at, normal), -half, half, -half, half).Face());
    }
    if (any) {
      sectionMarkers_ = new AIS_Shape(markers);
      sectionMarkers_->SetColor(rgb(0.65, 0.61, 0.52));
      sectionMarkers_->SetTransparency(0.9);
      sectionMarkers_->SetPolygonOffsets(Aspect_POM_Fill, -1.0f, -2.0f);
      sectionMarkers_->Attributes()->SetFaceBoundaryDraw(true);
      sectionMarkers_->Attributes()->SetFaceBoundaryAspect(
          new Prs3d_LineAspect(rgb(0.45, 0.42, 0.35), Aspect_TOL_DASH, 1.5));
      Handle(Graphic3d_SequenceOfHClipPlane) unclipped = new Graphic3d_SequenceOfHClipPlane;
      unclipped->SetOverrideGlobal(true);
      sectionMarkers_->SetClipPlanes(unclipped);
      context_->Display(sectionMarkers_, AIS_Shaded, -1, Standard_False);
      ++sectionMarkerBuilds_;
    }
    sectionMarkerKey_ = planes;
  } else if (!sectionMarkers_.IsNull() && !context_->IsDisplayed(sectionMarkers_)) {
    context_->Display(sectionMarkers_, AIS_Shaded, -1, Standard_False);
  }
  const doc::SectionPlane* active = nullptr;
  for (const doc::SectionPlane& p : modeler_.document().settings().sections) {
    if (p.active && display.cuts && !planCutZ_) active = &p;  // docs/lanes/uiwin1.md: a plan is whole (half of it was gone)
  }
  std::array<double, 6> key{};
  if (active) {
    key = {active->origin[0], active->origin[1], active->origin[2],
           active->normal[0], active->normal[1], active->normal[2]};
  }
  if (active) {
    inference_.setClip(gp_Pln(gp_Pnt(key[0], key[1], key[2]), gp_Dir(key[3], key[4], key[5])));
  } else if (planCutZ_) {
    // The plane names the side cut away (above the plan cut).
    inference_.setClip(gp_Pln(gp_Pnt(0, 0, *planCutZ_), gp::DZ()));
  } else {
    inference_.setClip(std::nullopt);
  }
  if (!section_.IsNull() && active && key == sectionKey_) {
    section_->SetCapping(display.fill);
    return;
  }
  if (!section_.IsNull()) {
    view_->RemoveClipPlane(section_);
    section_.Nullify();
  }
  if (!active) return;
  // OCCT keeps the side the plane normal points to; ours names the side
  // that is cut away, hence the flip.
  const gp_Pnt origin(key[0], key[1], key[2]);
  const gp_Dir normal(key[3], key[4], key[5]);
  section_ = new Graphic3d_ClipPlane(gp_Pln(origin, normal.Reversed()));
  section_->SetCapping(display.fill);
  Graphic3d_MaterialAspect material(Graphic3d_NameOfMaterial_Plastified);
  material.SetColor(Quantity_Color(0.25, 0.25, 0.28, Quantity_TOC_RGB));
  section_->SetCappingMaterial(material);
  view_->AddClipPlane(section_);
  sectionKey_ = key;
}

void Viewport::syncLabel(const doc::ObjectId& id) {
  // One annotation's text, as its object is synchronised (all of them were
  // made again on every update of the view).
  if (const auto it = labels_.find(id); it != labels_.end()) {
    context_->Remove(it->second, Standard_False);
    labels_.erase(it);
  }
  labelsHidden_.erase(id);
  labelsMoved_.erase(id);
  labelBase_.erase(id);
  labelsStale_ = true;
  const doc::Object* o = modeler_.document().find(id);
  if (!o || o->kind() != doc::ObjectKind::Annotation || !modeler_.document().isVisible(o->id) || hiddenInView(*o)) return;
  const auto label = doc::annotationLabel(o->recipe);
  if (!label || label->text.empty()) return;
  const bool selected = isSelected(*o);
  // A room's tag (name and area, docs/104) once it has been read; its name until then.
  const auto roomTag = roomTags_.find(id);
  const auto kindOf = o->attributes.find("kind");
  // Lane uxwalk1: in a plan its symbol is drawn, and the product's whole name (「シエラS 壁付 I 型 間口 2100」) lay over the
  // room's and the next fixture's: 「キッチン」 (the whole name is in the properties and the list).
  std::string shown = roomTag != roomTags_.end() ? roomTagShown(roomTag->second) : label->text;
  if (planCutZ_ && kindOf != o->attributes.end() && kindOf->second == "fixture")
    if (const auto id2 = o->attributes.find("fixture_product"); id2 != o->attributes.end())
      if (const doc::FixtureProduct* product = doc::fixtureProduct(id2->second))
        for (const auto& [key, word] : doc::fixtureKinds())
          if (key == product->kind) shown = word;
  if (planCutZ_ && kindOf != o->attributes.end() && kindOf->second == "device") {  // 「こんろ等（火を使用する設備器具）」: 「こんろ等」
    const auto device = o->attributes.find("device");
    const bool detector = device != o->attributes.end() && (device->second == "smoke_detector" || device->second == "heat_detector");
    const std::string open = "（", close = "）";
    if (const auto from = shown.find(open); from != std::string::npos && from > 0) {
      const auto to = shown.find(close, from);
      shown = detector && to != std::string::npos ? shown.substr(from + open.size(), to - from - open.size()) : shown.substr(0, from);
    }
  }
  const Handle(AIS_TextLabel) text = viewLabel(shown);
  const bool room = kindOf != o->attributes.end() && kindOf->second == "room";
  gp_Pnt at = label->position.Transformed(modeler_.document().worldTransform(*o));
  // Lane persona1b (K-19): a plan of an upper storey hides the storey below, and its rooms' and things' names with it
  // (「ガスメーター」「洗濯機パン」 of the 1st floor lay over the 2nd floor's plan).
  // The lowest storey's plan keeps what lies under its floor (a gas meter on the ground).
  if (planFloorZ_ && (room || labelOfAThing(*o)) && at.Z() < *planFloorZ_ - planFloorDepth_) {
    bool storeyUnder = false;
    for (const doc::FloorLevel& l : modeler_.document().settings().levels)
      storeyUnder |= doc::isFloorLevelName(l.name) && l.elevation < *planFloorZ_ - planFloorDepth_;
    if (storeyUnder) return;
  }
  // docs/256: a room's tag a little above its floor, so the floor does not cover it where it lies.
  if (room) at.SetZ(at.Z() + 100.0);
  text->SetPosition(at);
  // A grid line's name (X1, Y2): larger, bold, in a white box over the
  // line's end, so it reads at any zoom (as the bubbles of a drawing).
  const auto part = o->attributes.find("grid_part");
  const bool gridName = part != o->attributes.end() && part->second == "label";
  text->SetHeight(gridName ? 22 : 15);
  text->SetColor(selected ? kSelectedColor : Quantity_Color(Quantity_NOC_BLACK));
  text->SetHJustification(Graphic3d_HTA_CENTER);
  text->SetVJustification(gridName ? Graphic3d_VTA_CENTER : Graphic3d_VTA_BOTTOM);
  if (gridName) {
    text->SetFontAspect(Font_FA_Bold);
    text->Attributes()->TextAspect()->Aspect()->SetDisplayType(Aspect_TODT_SUBTITLE);
    text->Attributes()->TextAspect()->Aspect()->SetColorSubTitle(Quantity_NOC_WHITE);
  }
  // docs/256 (owner 2026-11-22 "隠れるようにして"): a room's tag is hidden behind what stands in
  // front of it (roofs, walls), like the model; other notes stay on top as before.
  // Lane perfviewport (handson-pre 15): so is the name of a placed thing (a device, a fixture) in 3D: they all showed
  // through the walls and the roof, one over another. A plan shows its storey only, and keeps them on top.
  const bool thing = !planCutZ_ && labelOfAThing(*o);
  if (thing) {
    // Over the thing itself, so its own body does not hide it.
    const Bnd_Box box = modeler_.document().worldBounds(*o);
    if (!box.IsVoid()) at.SetZ(std::max(at.Z(), box.CornerMax().Z() - box.GetGap() + 50.0));
    text->SetPosition(at);
  }
  // docs/lanes/uiwin2.md: and a grid line's name in 3D (they showed through the roof and the walls), a little over the ground.
  const bool gridBehind = part != o->attributes.end() && !planCutZ_ && !selected;
  if (gridBehind) text->SetPosition(at.Translated(gp_Vec(0, 0, 60.0)));
  text->SetZLayer(room || thing || gridBehind ? Graphic3d_ZLayerId_Default : Graphic3d_ZLayerId_TopOSD);
  // Selection mode -1: labels are not pickable; their lines are.
  context_->Display(text, 0, -1, Standard_False);
  labels_.emplace(o->id, text);
  labelBase_[o->id] = text->Position();
}

void Viewport::setAllPlanLabels(bool all) {
  if (allPlanLabels_ == all) return;
  allPlanLabels_ = all;
  redraw();
}

void Viewport::layoutPlanLabels() {
  const bool plan = workAxis() == 0;
  if (!plan && labelsHidden_.empty() && labelsMoved_.empty()) {
    labelsStale_ = true;
    return;
  }
  const Handle(Graphic3d_Camera)& camera = view_->Camera();
  const double dpr = devicePixelRatioF(), seen = camera->ViewDimensions().Y();
  if (seen <= 0 || glSize_.height() <= 0) return;
  const double pixelsPerMm = glSize_.height() / seen;  // of the screen
  const std::array<double, 5> now{plan ? (allPlanLabels_ ? 2.0 : 1.0) : 0.0, pixelsPerMm, dpr, camera->Up().X(), camera->Up().Y()};
  if (!labelsStale_ && now == labelsFor_) return;  // moved sideways: nothing changes between them
  labelsStale_ = false;
  labelsFor_ = now;
  std::set<doc::ObjectId> hide;
  std::map<doc::ObjectId, gp_Pnt> moved;
  if (plan) {
    const doc::Document& document = modeler_.document();
    const auto base = [&](const doc::ObjectId& id) { return labelBase_.at(id); };
    // From about 1:50 on the screen the names of a kitchen's and a washroom's things have room beside the room's own.
    const bool closeBy = pixelsPerMm / dpr >= kThingNamesFrom;
    struct Name {
      doc::ObjectId id;
      QRectF place;  // px, y up
      double along;
    };
    std::map<std::pair<doc::ObjectId, bool>, std::vector<Name>> rows;  // a grid's X names (a row) and Y names (a column)
    std::map<doc::ObjectId, double> rowOf;
    const auto noteAt = [](const doc::Object& o) {
      const auto label = doc::annotationLabel(o.recipe);
      return label ? label->position : gp_Pnt();
    };
    const auto isGridName = [](const doc::Object& o) {
      const auto part = o.attributes.find("grid_part");
      return part != o.attributes.end() && part->second == "label";
    };
    for (const auto& [id, label] : labels_)
      if (const doc::Object* o = document.find(id); o && isGridName(*o)) {
        const auto [it, fresh] = rowOf.emplace(o->parent, noteAt(*o).Y());
        if (!fresh) it->second = std::min(it->second, noteAt(*o).Y());
      }
    QFont font = this->font();
    font.setBold(true);
    font.setPixelSize(22);
    const QFontMetricsF metrics(font);
    const gp_Dir up = camera->Up(), right = camera->Direction().Crossed(up);
    for (const auto& [id, label] : labels_) {
      const doc::Object* o = document.find(id);
      if (!o) continue;
      if (isGridName(*o)) {
        const gp_Vec v(gp::Origin(), base(id));
        const double x = v.Dot(gp_Vec(right)) * pixelsPerMm, y = v.Dot(gp_Vec(up)) * pixelsPerMm;
        const double w = metrics.horizontalAdvance(annotationText(id)) + 6, h = metrics.height();
        const bool row = std::abs(noteAt(*o).Y() - rowOf[o->parent]) < 1e-6;
        rows[{o->parent, row}].push_back({id, QRectF(x - w / 2, y - h / 2, w, h), row ? noteAt(*o).X() : noteAt(*o).Y()});
      } else if (!closeBy && !allPlanLabels_ && !isSelected(*o) && labelOfAThing(*o)) {
        hide.insert(id);
      }
    }
    // The two ends of a row always; between them each that touches neither the last one kept nor the far end. The others in a
    // second row outside it (docs/lanes/uiwin4.md: X3.5 between X3 and X4), and those that touch there too are left out.
    std::vector<double> gridAlong;  // the heights on the screen of the grid's lines along the words
    for (auto& [key, names] : rows) {
      if (!key.second)
        for (const Name& n : names) gridAlong.push_back(n.place.center().y());
      std::sort(names.begin(), names.end(), [](const Name& a, const Name& b) { return a.along < b.along; });
      const QRectF* last = &names.front().place;
      double widest = 0;
      for (const Name& n : names) widest = std::max(widest, n.place.width());
      const gp_Vec out = (key.second ? gp_Vec(0, -1, 0) : gp_Vec(-1, 0, 0)).Transformed(document.worldTransform(*document.find(names.front().id)));
      const double by = (key.second ? names.front().place.height() : widest) + 4;
      const QPointF aside(out.Dot(gp_Vec(right)) * by, out.Dot(gp_Vec(up)) * by);
      std::optional<QRectF> second;
      for (std::size_t i = 1; i + 1 < names.size(); ++i) {
        if (!names[i].place.intersects(*last) && !names[i].place.intersects(names.back().place)) {
          last = &names[i].place;
          continue;
        }
        const QRectF there = names[i].place.translated(aside);
        const doc::Object* o = document.find(names[i].id);
        if (second && there.intersects(*second) && !allPlanLabels_ && !isSelected(*o)) {
          hide.insert(names[i].id);
          continue;
        }
        second = there;
        moved[names[i].id] = base(names[i].id).Translated(out * (by / pixelsPerMm));
      }
    }

    // docs/lanes/uiwin4.md: the openings' marks and the rooms' names off one another and off what the plan draws.
    const auto onScreen = [&](const gp_Pnt& p) {
      const gp_Vec v(gp::Origin(), p);
      return QPointF(v.Dot(gp_Vec(right)) * pixelsPerMm, v.Dot(gp_Vec(up)) * pixelsPerMm);
    };
    const auto meets = [](const QRectF& r, const QLineF& l) {  // the line clipped to the rectangle (Liang-Barsky)
      double from = 0, to = 1;
      const double dx = l.dx(), dy = l.dy();
      const double p[] = {-dx, dx, -dy, dy}, q[] = {l.x1() - r.left(), r.right() - l.x1(), l.y1() - r.top(), r.bottom() - l.y1()};
      for (int k = 0; k < 4; ++k) {
        if (std::abs(p[k]) < 1e-9) {
          if (q[k] < 0) return false;
          continue;
        }
        const double t = q[k] / p[k];
        if (p[k] < 0) from = std::max(from, t);
        else to = std::min(to, t);
        if (from > to) return false;
      }
      return true;
    };
    std::vector<QLineF> lines;
    lines.reserve(planLines_.size());
    for (const auto& [a, b] : planLines_) lines.emplace_back(onScreen(a), onScreen(b));
    std::vector<QRectF> taken;
    for (std::size_t i = 0; i < openingTags_.size(); ++i) {
      const OpeningTagPlace& at = openingTagPlaces_[i];
      const QFontMetricsF small(labelFont(13));
      const double w = small.horizontalAdvance(openingTagTexts_[i]) + 4, h = 15;
      double least = 1e300;
      gp_Pnt best;
      QRectF place;
      const gp_Vec along = gp_Vec(0, 0, 1).Crossed(at.normal);
      for (const auto& [off, side] : {std::pair{300.0, 0.0}, {-400.0, 0.0}, {500.0, 0.0}, {300.0, 350.0}, {300.0, -350.0}, {-600.0, 0.0}, {-400.0, 350.0},
                                      {-400.0, -350.0}, {700.0, 0.0}}) {
        const gp_Pnt p = at.centre.Translated(at.normal * off + along * side);
        const QPointF s = onScreen(p);
        const QRectF r(s.x() - w / 2, s.y() - h / 2, w, h);
        double cost = (std::abs(off) + std::abs(side)) / 1000.0;
        for (const QRectF& other : taken) cost += other.intersects(r) ? 100 : 0;
        for (const QLineF& l : lines) cost += meets(r, l) ? 1 : 0;
        if (cost < least) least = cost, best = p, place = r;
      }
      if (openingTags_[i]->Position().Distance(best) > 1e-6) {
        openingTags_[i]->SetPosition(best);
        context_->Redisplay(openingTags_[i], Standard_False);
      }
      taken.push_back(place);
    }
    for (const auto& [id, label] : labels_)
      if (const doc::Object* o = document.find(id); o && closeBy && labelOfAThing(*o) && onPlanStorey(base(id).Z())) taken.push_back(labelRect(id, base(id), pixelsPerMm));
    for (const auto& [id, outline] : roomOutlines_) {
      if (!labels_.count(id) || outline.size() < 3) continue;
      const QRectF here = labelRect(id, base(id), pixelsPerMm);
      QPolygonF room;
      for (const gp_Pnt& p : outline) room << onScreen(p);
      const QRectF round = room.boundingRect();
      std::vector<QLineF> inRoom;
      for (const QLineF& l : lines)
        if (meets(round, l)) inRoom.push_back(l);
      const auto cost = [&](const QRectF& r) {
        double c = 0;
        for (const QPointF& corner : {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()})
          c += room.containsPoint(corner, Qt::OddEvenFill) ? 0 : 400;
        for (const QRectF& other : taken) c += other.intersects(r) ? 600 : 0;  // words on words are the worst
        int crossed = 0;
        for (const QLineF& l : inRoom) crossed += meets(r, l);
        if (crossed > 0) c += 150 + 10 * std::min(crossed, 10);
        for (const double y : gridAlong) c += y > r.top() && y < r.bottom() ? 25 : 0;
        return c;
      };
      double least = cost(here);
      QPointF by;
      if (least > 0) {
        constexpr double step = 3;
        const int across = std::min(60, static_cast<int>(round.width() / step)), high = std::min(60, static_cast<int>(round.height() / step));
        for (int i = -across; i <= across; ++i)
          for (int j = -high; j <= high; ++j) {
            const QPointF d(i * step, j * step);
            const double away = std::hypot(d.x(), d.y()) * 0.5;
            if (away >= least) continue;
            if (const double c = cost(here.translated(d)) + away; c < least) least = c, by = d;
          }
      }
      taken.push_back(here.translated(by));
      if (!by.isNull())
        moved[id] = base(id).Translated(gp_Vec(right) * (by.x() / pixelsPerMm) + gp_Vec(up) * (by.y() / pixelsPerMm));
    }
  }
  for (const auto& [id, label] : labels_) {
    const auto to = moved.find(id);
    if (to == moved.end() && !labelsMoved_.count(id)) continue;
    const gp_Pnt at = to == moved.end() ? labelBase_.at(id) : to->second;
    if (label->Position().Distance(at) < 1e-6) continue;
    label->SetPosition(at);
    context_->Redisplay(label, Standard_False);
  }
  labelsMoved_.clear();
  for (const auto& [id, at] : moved) labelsMoved_.insert(id);
  for (const auto& [id, label] : labels_) {
    const bool was = labelsHidden_.count(id) > 0, is = hide.count(id) > 0;
    if (is && !was) context_->Erase(label, Standard_False);
    if (was && !is) context_->Display(label, 0, -1, Standard_False);
  }
  labelsHidden_ = std::move(hide);
}

QFont Viewport::labelFont(int pixels) const {
  QFont font = this->font();
  font.setPixelSize(pixels);
  return font;
}

// The words of a name at `at`, in device pixels along the screen (y up).
QRectF Viewport::labelRect(const doc::ObjectId& id, const gp_Pnt& at, double pixelsPerMm) const {
  const Handle(Graphic3d_Camera)& camera = view_->Camera();
  const gp_Dir up = camera->Up(), right = camera->Direction().Crossed(up);
  const QFontMetricsF metrics(labelFont(15));
  double w = 0;
  const auto label = labels_.at(id);
  const QStringList rows = QString::fromUtf16(reinterpret_cast<const char16_t*>(label->Text().ToExtString()), label->Text().Length()).split(QLatin1Char('\n'));
  for (const QString& row : rows) {
    double wide = 0;  // the view's font has kana as wide as they are high (the window's own is narrower)
    for (const QChar c : row) wide += c.unicode() >= 0x2E80 ? 15.0 : metrics.horizontalAdvance(c);
    w = std::max(w, wide);
  }
  const gp_Vec v(gp::Origin(), at);
  const double x = v.Dot(gp_Vec(right)) * pixelsPerMm, y = v.Dot(gp_Vec(up)) * pixelsPerMm;
  constexpr double line = 17;  // the last row stands on the point, the others over it
  return QRectF(x - w / 2 - 4, y - 6, w + 8, line * rows.size() + 4);
}

QRectF Viewport::labelPlace(const doc::ObjectId& id) const {
  const auto it = labels_.find(id);
  if (it == labels_.end() || labelsHidden_.count(id) || workAxis() != 0 || (planCutZ_ && !onPlanStorey(labelBase_.at(id).Z()))) return {};
  return labelRect(id, it->second->Position(), labelsFor_[1]);
}

std::vector<QRectF> Viewport::openingTagRects() const {
  std::vector<QRectF> out;
  const Handle(Graphic3d_Camera)& camera = view_->Camera();
  const gp_Dir up = camera->Up(), right = camera->Direction().Crossed(up);
  const QFontMetricsF metrics(labelFont(13));
  for (std::size_t i = 0; i < openingTags_.size(); ++i) {
    const gp_Vec v(gp::Origin(), openingTags_[i]->Position());
    const double w = metrics.horizontalAdvance(openingTagTexts_[i]) + 4;
    out.emplace_back(v.Dot(gp_Vec(right)) * labelsFor_[1] - w / 2, v.Dot(gp_Vec(up)) * labelsFor_[1] - 7.5, w, 15);
  }
  return out;
}

std::optional<doc::ObjectId> Viewport::roomNameAt(const QPoint& pos) {
  if (view_.IsNull() || !planCutZ_ || workAxis() != 0) return std::nullopt;
  layoutPlanLabels();  // where the next frame shows them: a press can come before it is drawn
  if (labelsFor_[1] <= 0.0) return std::nullopt;
  const Handle(Graphic3d_Camera)& camera = view_->Camera();
  const gp_Dir up = camera->Up(), right = camera->Direction().Crossed(up);
  const gp_Vec v(gp::Origin(), rayAt(pos).origin);
  const QPointF at(v.Dot(gp_Vec(right)) * labelsFor_[1], v.Dot(gp_Vec(up)) * labelsFor_[1]);
  for (const auto& [id, outline] : roomOutlines_)
    if (labelPlace(id).contains(at)) return id;
  return std::nullopt;
}

// The cross at the point of a note is left out where the note has a mark of its own: a grid's name, and in a plan a room's name and
// the things drawn at their size (docs/lanes/uiwin4.md: a cross stood in the middle of every room's area).
void Viewport::syncNoteMarks() {
  const doc::Document& document = modeler_.document();
  for (auto& [id, entry] : entries_) {
    if (entry.erased || entry.ais.IsNull()) continue;
    const doc::Object* o = document.find(id);
    if (!o || o->kind() != doc::ObjectKind::Annotation || !labels_.count(id)) continue;
    const auto part = o->attributes.find("grid_part"), kind = o->attributes.find("kind");
    const bool gridName = part != o->attributes.end() && part->second == "label";
    const auto at = labelBase_.find(id);
    // Those of the storeys not looked at are not drawn (base511: the lights and meters below stood as crosses in the rooms above).
    const bool away = planCutZ_ && !gridName && at != labelBase_.end() && !onPlanStorey(at->second.Z());
    const bool marked = gridName || away || (planCutZ_ && kind != o->attributes.end() && (kind->second == "room" || planSymbolOf_.count(id)));
    const Aspect_TypeOfMarker want = marked ? Aspect_TOM_EMPTY : Aspect_TOM_PLUS;
    const Handle(Prs3d_Drawer)& drawer = entry.ais->Attributes();
    if (drawer->PointAspect()->Aspect()->Type() == want) continue;
    Quantity_Color color(Quantity_NOC_GRAY20);
    entry.ais->Color(color);
    drawer->SetPointAspect(new Prs3d_PointAspect(want, color, 1.0));
    context_->Redisplay(entry.ais, Standard_False);
  }
}

std::size_t Viewport::noteCrosses() const {
  std::size_t n = 0;
  for (const auto& [id, entry] : entries_) {
    if (entry.erased || entry.ais.IsNull()) continue;
    const doc::Object* o = modeler_.document().find(id);
    if (!o || o->kind() != doc::ObjectKind::Annotation || !labels_.count(id)) continue;
    if (entry.ais->Attributes()->PointAspect()->Aspect()->Type() == Aspect_TOM_PLUS) ++n;
  }
  return n;
}

QString Viewport::annotationText(const doc::ObjectId& id) const {
  const auto it = labels_.find(id);
  if (it == labels_.end()) return {};
  if (const auto tag = roomTags_.find(id); tag != roomTags_.end()) return QString::fromStdString(tag->second);
  return QString::fromUtf16(reinterpret_cast<const char16_t*>(it->second->Text().ToExtString()),
                            it->second->Text().Length());
}

void Viewport::applyPickMode(const Handle(AIS_Shape)& ais, bool locked) {
  context_->Deactivate(ais);
  // Locked: still selectable (as a whole, shown red) but no face to push.
  if (locked && pickMode_ == PickMode::Faces) return;
  switch (pickMode_) {
    case PickMode::Objects: context_->Activate(ais, 0); break;
    case PickMode::Faces: context_->Activate(ais, AIS_Shape::SelectionMode(TopAbs_FACE)); break;
    case PickMode::Elements:
      // Edges first so that thin edges win over the faces they bound.
      context_->Activate(ais, AIS_Shape::SelectionMode(TopAbs_EDGE));
      context_->Activate(ais, AIS_Shape::SelectionMode(TopAbs_FACE));
      break;
    case PickMode::None: break;
  }
}

std::vector<std::pair<int, std::string>> Viewport::faceMaterialIdsOf(const doc::Object& object) {
  const doc::Document& document = modeler_.document();
  std::vector<std::pair<int, std::string>> out;
  if (const auto* ref = std::get_if<doc::ComponentInstance>(&object.recipe.base)) {
    const doc::ComponentDefinition* def = document.findDefinition(ref->definitionId);
    if (!def || def->shape.IsNull() || object.shape.IsNull()) return out;
    // A placement with its own parameters or mirror has a variant of the
    // definition's compound: same leaves in the same order.
    const TopoDS_Shape& shape = ref->plain() ? def->shape : object.shape;
    DefinitionColors& cached = definitionColors_[ref->plain() ? def->id : def->id + "/" + object.id];
    if (cached.shape != shape.TShape().get() || cached.sequence != document.sequence()) {
      cached = DefinitionColors{shape.TShape().get(), document.sequence(), {}};
      // The definition's compound holds its leaves in order (see
      // buildDefinitionShape); a leaf with a material of its own (or inside
      // a group of the definition that has one) keeps it on every placement.
      TopTools_IndexedMapOfShape all;
      TopExp::MapShapes(shape, TopAbs_FACE, all);
      auto ownMaterial = [&](const doc::Object& leaf) {
        for (const doc::Object* o = &leaf; o;) {
          if (!o->material.empty()) return o->material;
          const doc::Object* parent = nullptr;
          for (const doc::Object& c : def->objects) {
            if (c.id == o->parent) parent = &c;
          }
          o = parent;
        }
        return std::string();
      };
      TopoDS_Iterator part(shape);
      for (const doc::Object& leaf : def->objects) {
        if (leaf.shape.IsNull()) continue;
        if (!part.More()) break;
        const TopoDS_Shape placed = part.Value();
        part.Next();
        TopTools_IndexedMapOfShape faces;
        TopExp::MapShapes(placed, TopAbs_FACE, faces);
        std::map<int, std::string> own;
        for (const auto& [i, m] : doc::resolveFaceMaterials(leaf).faces) own[i] = m;
        const std::string base = ownMaterial(leaf);
        for (int i = 1; i <= faces.Extent(); ++i) {
          const auto it = own.find(i);
          const std::string material = it != own.end() ? it->second : base;
          if (material.empty()) continue;
          if (const int k = all.FindIndex(faces(i)); k > 0) cached.faces.emplace_back(k, material);
        }
      }
    }
    return cached.faces;
  }
  return doc::resolveFaceMaterials(object).faces;
}

std::vector<std::pair<int, std::array<double, 4>>> Viewport::faceColorsOf(const doc::Object& object) {
  const doc::Document& document = modeler_.document();
  std::vector<std::pair<int, std::array<double, 4>>> out;
  for (const auto& [index, material] : faceMaterialIdsOf(object)) {
    const doc::Color c = document.materialColor(material, object.color);
    out.emplace_back(index, std::array<double, 4>{c.r, c.g, c.b, document.materialOpacity(material)});
  }
  return out;
}

Handle(Graphic3d_Texture2D) Viewport::materialTexture(const doc::Material& material) {
  // One decoded picture per (picture, tint): shared by every face using it.
  const std::string key = material.texture->image +
                          (material.texture->colorize ? "/" + std::to_string(material.color.r) + "," +
                                                            std::to_string(material.color.g) + "," +
                                                            std::to_string(material.color.b)
                                                      : std::string());
  if (const auto it = textures_.find(key); it != textures_.end()) return it->second;
  const doc::Document::Image* stored = modeler_.document().findImage(material.texture->image);
  QImage picture;
  if (!stored || !picture.loadFromData(reinterpret_cast<const uchar*>(stored->bytes.data()),
                                       static_cast<int>(stored->bytes.size()))) {
    return {};
  }
  picture = picture.convertToFormat(QImage::Format_RGBA8888);
  if (material.texture->colorize) {
    // The picture's light and dark, in the material's colour.
    for (int y = 0; y < picture.height(); ++y) {
      uchar* row = picture.scanLine(y);
      for (int x = 0; x < picture.width(); ++x) {
        const double v = (0.299 * row[4 * x] + 0.587 * row[4 * x + 1] + 0.114 * row[4 * x + 2]) / 255.0;
        row[4 * x] = static_cast<uchar>(std::lround(255 * material.color.r * v));
        row[4 * x + 1] = static_cast<uchar>(std::lround(255 * material.color.g * v));
        row[4 * x + 2] = static_cast<uchar>(std::lround(255 * material.color.b * v));
      }
    }
  }
  Handle(Image_PixMap) pixels = new Image_PixMap();
  if (!pixels->InitTrash(Image_Format_RGBA, static_cast<Standard_Size>(picture.width()),
                         static_cast<Standard_Size>(picture.height()))) {
    return {};
  }
  pixels->SetTopDown(false);
  for (int row = 0; row < picture.height(); ++row) {
    std::memcpy(pixels->ChangeRow(static_cast<Standard_Size>(row)), picture.constScanLine(row),
                static_cast<std::size_t>(picture.width()) * 4);
  }
  Handle(Graphic3d_Texture2D) texture = new PixmapTexture(pixels);
  texture->GetParams()->SetModulate(Standard_True);  // lit like the faces
  texture->GetParams()->SetRepeat(Standard_True);    // tiles
  texture->GetParams()->SetFilter(Graphic3d_TOTF_TRILINEAR);
  // Pictures no face shows any more (a tint dragged through many colours
  // makes one each) are let go: only this cache still holds them.
  for (auto it = textures_.begin(); it != textures_.end();) {
    it = it->second->GetRefCount() == 1 ? textures_.erase(it) : std::next(it);
  }
  textures_[key] = texture;
  return texture;
}

void Viewport::updateTextures(const doc::Object& object, Entry& entry) {
  // Faces whose material has a picture get it laid over them at its real
  // size: a tile per width x height mm, on the face's plane (horizontal
  // rows along the face).
  const doc::Document& document = modeler_.document();
  std::map<int, std::string> own;
  for (const auto& [i, m] : faceMaterialIdsOf(object)) own[i] = m;
  const std::string base = document.inheritedMaterial(object);
  std::map<std::string, std::vector<int>> byMaterial;
  for (int i = 1; i <= entry.displayFaces.Extent(); ++i) {
    const auto it = own.find(i);
    const std::string id = it != own.end() ? it->second : base;
    const doc::Material* m = document.findMaterial(id);
    if (m && m->texture) byMaterial[id].push_back(i);
  }
  // What it shows, to rebuild only on a change.
  std::string key;
  for (const auto& [id, faces] : byMaterial) {
    const doc::Material& m = *document.findMaterial(id);
    key += id + ":" + m.texture->image + std::to_string(m.texture->width) + "x" + std::to_string(m.texture->height) +
           (m.texture->colorize ? "c" + std::to_string(m.color.r + 2 * m.color.g + 4 * m.color.b) : "") + "o" +
           std::to_string(m.opacity) + "[" + std::to_string(faces.size()) + "]";
  }
  if (key == entry.textureKey) return;
  entry.textureKey = key;
  if (!entry.textureOverlay.IsNull()) context_->Remove(entry.textureOverlay, Standard_False);
  entry.textureOverlay.Nullify();
  if (byMaterial.empty()) return;
  Handle(TexturedFaces) overlay = new TexturedFaces();
  for (const auto& [id, faces] : byMaterial) {
    const doc::Material& m = *document.findMaterial(id);
    const Handle(Graphic3d_Texture2D) texture = materialTexture(m);
    if (texture.IsNull()) continue;
    std::vector<gp_Pnt> nodes;
    std::vector<gp_Dir> normals;
    std::vector<gp_Pnt2d> uvs;
    std::vector<std::array<int, 3>> triangles;
    for (int index : faces) {
      const TopoDS_Face face = TopoDS::Face(entry.displayFaces(index));
      TopLoc_Location loc;
      const Handle(Poly_Triangulation) mesh = BRep_Tool::Triangulation(face, loc);
      if (mesh.IsNull()) continue;
      const gp_Trsf t = loc.Transformation();
      // The face's plane: rows run horizontally on walls, along x on floors.
      gp_Dir n = gp::DZ();
      if (const auto pn = geom::planarFaceNormal(face)) n = *pn;
      const gp_Dir u = std::abs(n.Z()) > 0.9 ? gp::DX() : gp_Dir(gp::DZ().Crossed(n));
      const gp_Dir v = n.Crossed(u);
      const int first = static_cast<int>(nodes.size());
      for (int k = 1; k <= mesh->NbNodes(); ++k) {
        const gp_Pnt p = mesh->Node(k).Transformed(t);
        nodes.push_back(p);
        normals.push_back(n);
        uvs.emplace_back(gp_Vec(p.XYZ()).Dot(gp_Vec(u)) / m.texture->width,
                         gp_Vec(p.XYZ()).Dot(gp_Vec(v)) / m.texture->height);
      }
      const bool reversed = face.Orientation() == TopAbs_REVERSED;
      for (int k = 1; k <= mesh->NbTriangles(); ++k) {
        int a, b, c;
        mesh->Triangle(k).Get(a, b, c);
        if (reversed) std::swap(b, c);
        triangles.push_back({first + a, first + b, first + c});
      }
    }
    if (triangles.empty()) continue;
    Handle(Graphic3d_ArrayOfTriangles) array = new Graphic3d_ArrayOfTriangles(
        static_cast<int>(nodes.size()), static_cast<int>(3 * triangles.size()),
        Graphic3d_ArrayFlags_VertexNormal | Graphic3d_ArrayFlags_VertexTexel);
    for (std::size_t k = 0; k < nodes.size(); ++k) array->AddVertex(nodes[k], normals[k], uvs[k]);
    for (const auto& tri : triangles) array->AddEdges(tri[0], tri[1], tri[2]);
    overlay->layers.push_back({texture, array, m.opacity});
  }
  if (overlay->layers.empty()) return;
  overlay->SetZLayer(entry.ais->ZLayer());
  if (entry.shown.Form() != gp_Identity) overlay->SetLocalTransformation(entry.shown);
  entry.textureOverlay = overlay;
  context_->Display(entry.textureOverlay, 0, -1, Standard_False);
}

std::optional<std::array<double, 3>> Viewport::shownFaceColor(const doc::ObjectId& id,
                                                              const TopoDS_Face& worldFace) const {
  const auto it = entries_.find(id);
  if (it == entries_.end()) return std::nullopt;
  const Entry& e = it->second;
  int index = e.canonicalFaces.FindIndex(worldFace);
  for (int i = 1; i <= e.canonicalFaces.Extent() && index == 0; ++i) {
    if (e.canonicalFaces(i).TShape() == worldFace.TShape()) index = i;
  }
  if (index == 0) return std::nullopt;
  for (const auto& [i, c] : e.faceColors) {
    if (i == index) return std::array<double, 3>{c[0], c[1], c[2]};
  }
  Quantity_Color base;
  e.ais->Color(base);
  return std::array<double, 3>{base.Red(), base.Green(), base.Blue()};
}

bool Viewport::syncObject(const doc::ObjectId& id) {
  const doc::Document& document = modeler_.document();
  const doc::Object* o = document.find(id);
  const bool wanted = o && !o->shape.IsNull() && document.isVisible(id) && !hiddenInView(*o);
  bool guidesChanged = false;
  auto found = entries_.find(id);
  // Shapes are compared by TShape + location: unchanged objects keep their
  // tessellated display copy and their snap index.
  // An object whose faces got (or lost every) own colour needs the other
  // kind of display object.
  // Hidden (itself, its tag or a parent): the display is only taken off
  // the screen, to come back as it was (showing a tag of thousands of
  // objects rebuilt every display).
  if (found != entries_.end() && o && !o->shape.IsNull() && !wanted) {
    Entry& entry = found->second;
    if (!entry.erased) {
      entry.erased = true;
      for (const Handle(AIS_InteractiveObject)& shown :
           {Handle(AIS_InteractiveObject)(entry.ais), Handle(AIS_InteractiveObject)(entry.edgeOverlay),
            entry.textureOverlay, entry.selectionDots}) {
        if (!shown.IsNull()) context_->Erase(shown, Standard_False);
      }
      inference_.removeShape(id);
      guidesChanged = guideLines_.erase(id) > 0;
    }
    return guidesChanged;
  }
  const bool needsFaceColors = wanted && !faceColorsOf(*o).empty();
  const TopoDS_Shape world = wanted ? document.worldShape(*o) : TopoDS_Shape();
  if (found != entries_.end() && wanted && found->second.erased &&
      sameLocatedShape(found->second.canonicalWorld, world) && o->kind() != doc::ObjectKind::Guide) {
    // Shown again: the kept display back on screen.
    Entry& entry = found->second;
    entry.erased = false;
    displayWithPickMode(entry);
    if (!entry.textureOverlay.IsNull()) context_->Display(entry.textureOverlay, 0, -1, Standard_False);
    if (!entry.selectionDots.IsNull()) context_->Display(entry.selectionDots, AIS_Shaded, -1, Standard_False);
    inference_.setShape(id, entry.canonicalWorld);
  } else if (found != entries_.end() && found->second.erased) {
    // Changed while hidden: built again below.
    found->second.erased = false;
    removeDisplay(found->second);
    releaseProto(found->second);
    entries_.erase(found);
    found = entries_.end();
  }
  if (found != entries_.end() && wanted && o->kind() != doc::ObjectKind::Guide &&
      !sameLocatedShape(found->second.canonicalWorld, world) &&
      needsFaceColors == (dynamic_cast<AIS_ColoredShape*>(found->second.ais.get()) != nullptr) &&
      (o->hiddenEdges.empty() ? std::vector<int>() : doc::hiddenEdgeIndices(*o)) == found->second.hiddenEdges) {
    relocate(id, found->second, world);  // moved only: no new display
  }
  if (found != entries_.end() &&
      (!wanted || !sameLocatedShape(found->second.canonicalWorld, world) ||
       needsFaceColors != (dynamic_cast<AIS_ColoredShape*>(found->second.ais.get()) != nullptr) ||
       (o->hiddenEdges.empty() ? std::vector<int>() : doc::hiddenEdgeIndices(*o)) != found->second.hiddenEdges)) {
    removeDisplay(found->second);
    releaseProto(found->second);
    entries_.erase(found);
    inference_.removeShape(id);
    guidesChanged = guideLines_.erase(id) > 0;
    found = entries_.end();
  }
  if (!wanted) return guidesChanged;
  bool created = false;
  if (found == entries_.end()) {
    Entry entry;
    entry.ais = makeDisplay(*o, entry);
    entry.locked = o->locked;
    // Displayed below, once styled: its presentation is computed once.
    found = entries_.emplace(id, std::move(entry)).first;
    created = true;
    if (o->kind() == doc::ObjectKind::Guide) {
      // Guides snap as infinite lines, not as their long stand-in edge.
      TopExp_Explorer edge(found->second.canonicalWorld, TopAbs_EDGE);
      if (edge.More()) {
        BRepAdaptor_Curve curve(TopoDS::Edge(edge.Current()));
        if (curve.GetType() == GeomAbs_Line) {
          guideLines_[id] = curve.Line();
          guidesChanged = true;
        }
      }
    } else {
      inference_.setShape(id, found->second.canonicalWorld);
    }
  }
  const bool selected = isSelected(*o);
  // Locked itself or inside a locked group: shown red when selected.
  bool locked = false;
  for (const doc::Object* a = o; a && !locked; a = a->parent.empty() ? nullptr : document.find(a->parent)) {
    locked = a->locked;
  }
  const doc::Color shown = document.displayColor(*o);
  // docs/lanes/uiwin1.md: a pipe's run thin and light: black and as thick as the walls' lines it lay over the plan.
  const auto its = o->attributes.find("kind");
  const bool pipe = o->kind() == doc::ObjectKind::Curve && its != o->attributes.end() && its->second == "pipe_run";
  Quantity_Color color = pipe                                       ? rgb(0.42, 0.55, 0.68)
                         : o->kind() == doc::ObjectKind::Curve      ? Quantity_Color(Quantity_NOC_BLACK)
                         : o->kind() == doc::ObjectKind::Annotation ? Quantity_Color(Quantity_NOC_GRAY20)
                         // Lane trialwalk2: a grid line in the grid's own dark grey (GRAY50 put over it was lost on the ground in 3D).
                         : o->kind() == doc::ObjectKind::Guide      ? (o->layer == "Grid" ? Quantity_Color(0.35, 0.35, 0.40, Quantity_TOC_RGB)
                                                                                          : Quantity_Color(Quantity_NOC_GRAY50))
                                                                    : rgb(shown.r, shown.g, shown.b);
  // Selected: lines (curves, notes) turn blue; objects with faces keep
  // their colours under blue dots, with blue edges (SketchUp).
  const bool hasFaces = o->kind() != doc::ObjectKind::Curve && o->kind() != doc::ObjectKind::Annotation &&
                        o->kind() != doc::ObjectKind::Guide;
  // Selecting a group/component outlines its contents as one object. Face
  // stippling belongs only to raw geometry selected in the editing context.
  const bool faceSelection = selectedSet_.count(id) && hasFaces && !locked
      && o->kind() != doc::ObjectKind::Instance;
  if (selected && !hasFaces) color = locked ? kLockedColor : kSelectedColor;
  // Restyling changes the aspects of the computed presentation in place
  // (SetColor / SetTransparency / SynchronizeAspects); only per-face
  // colours need the presentation computed again.
  bool recompute = false;
  Quantity_Color current;
  found->second.ais->Color(current);
  Entry& entry = found->second;
  auto faceColors = faceColorsOf(*o);
  const bool colorChanged = !current.IsEqual(color);
  const bool faceColorsChanged = faceColors != entry.faceColors;
  const bool stateChanged = selected != entry.shownSelected || locked != entry.shownLocked
      || faceSelection != entry.shownFaceSelection;
  if (created || colorChanged || faceColorsChanged || stateChanged) {
    entry.ais->SetColor(color);
    auto sameFaces = [&] {
      // The same faces painted, see-through the same way: only colours differ.
      if (entry.faceColors.size() != faceColors.size()) return false;
      for (std::size_t k = 0; k < faceColors.size(); ++k) {
        if (faceColors[k].first != entry.faceColors[k].first ||
            (faceColors[k].second[3] < 1.0) != (entry.faceColors[k].second[3] < 1.0)) {
          return false;
        }
      }
      return true;
    };
    auto* colored = dynamic_cast<AIS_ColoredShape*>(entry.ais.get());
    if (colored && !created && !colorChanged && faceColorsChanged && sameFaces()) {
      // A material's colour being edited: the faces' aspects change in
      // place (SynchronizeAspects below), the presentation is kept.
      for (const auto& [index, rgbValue] : faceColors) {
        if (index < 1 || index > entry.displayFaces.Extent()) continue;
        const Handle(AIS_ColoredDrawer)& drawer = colored->CustomAspects(entry.displayFaces(index));
        const Quantity_Color c = rgb(rgbValue[0], rgbValue[1], rgbValue[2]);
        drawer->SetOwnColor(c);
        drawer->ShadingAspect()->SetColor(c);
        if (rgbValue[3] < 1.0) {
          drawer->SetOwnTransparency(1.0 - rgbValue[3]);
          drawer->ShadingAspect()->SetTransparency(1.0 - rgbValue[3]);
        }
      }
    } else if (colored && (created || colorChanged || faceColorsChanged)) {
      recompute = true;
      colored->ClearCustomAspects();
      for (const auto& [index, rgbValue] : faceColors) {
        if (index >= 1 && index <= entry.displayFaces.Extent()) {
          colored->SetCustomColor(entry.displayFaces(index), rgb(rgbValue[0], rgbValue[1], rgbValue[2]));
          if (rgbValue[3] < 1.0) colored->SetCustomTransparency(entry.displayFaces(index), 1.0 - rgbValue[3]);
        }
      }
    }
    entry.faceColors = std::move(faceColors);
    entry.shownSelected = selected;
    entry.shownFaceSelection = faceSelection;
    entry.shownLocked = locked;
    showBackSide(entry.ais, o->kind());
    applyPhysicalMaterial(entry, *o);
    // SetColor() also recolours the face boundaries; black, or blue when
    // selected (red when locked: selected but not to be edited).
    entry.shownUnder = hasFaces && underPlanFloor(*o);
    const Quantity_Color line = !selected        ? (entry.shownUnder ? kUnderFloorEdgeColor : Quantity_Color(Quantity_NOC_BLACK))
                                : locked         ? kLockedColor
                                                 : kSelectedEdgeColor;
    entry.ais->Attributes()->FaceBoundaryAspect()->SetColor(line);
    entry.ais->SynchronizeAspects();
    if (!entry.edgeOverlay.IsNull()) entry.edgeOverlay->SetColor(line);
    // The dots over the faces of a selected object.
    if (!entry.selectionDots.IsNull()) context_->Remove(entry.selectionDots, Standard_False);
    entry.selectionDots.Nullify();
    if (faceSelection) {
      const auto proto = entry.proto ? protos_.find(*entry.proto) : protos_.end();
      if (proto != protos_.end()) {
        // Placements of one shape share the dots' presentation.
        if (proto->second.dots.IsNull()) proto->second.dots = makeSelectionDots(proto->second.display);
        Handle(AIS_ConnectedInteractive) placed = new AIS_ConnectedInteractive();
        placed->Connect(proto->second.dots, document.worldTransform(*o));
        entry.selectionDots = placed;
      } else {
        entry.selectionDots = makeSelectionDots(entry.displayShape);
        if (entry.shown.Form() != gp_Identity) entry.selectionDots->SetLocalTransformation(entry.shown);
      }
      entry.selectionDots->SetZLayer(entry.ais->ZLayer());
      context_->Display(entry.selectionDots, AIS_Shaded, -1, Standard_False);
    }
  }
  if (!created && found->second.locked != o->locked) {
    found->second.locked = o->locked;
    applyPickMode(found->second.ais, o->locked);
  }
  applyTransparency(id);
  if (created) {
    displayWithPickMode(entry);
  } else if (recompute) {
    context_->Redisplay(entry.ais, Standard_False);  // per-face colours changed
  }
  // Display/Redisplay tessellates the display copy. A rebuilt shape has no
  // triangles yet before that call; caching its texture then loses the picture.
  if (hasFaces) updateTextures(*o, entry);
  return guidesChanged;
}

void Viewport::syncNow() { syncSome(std::nullopt); }

void Viewport::syncSoon() {
  if (whenWhole_) scheduleSync();  // lane guispeed2: a file on its way to the screen: not within what the person just pressed
  else syncSlice();
}

void Viewport::syncSlice() {
  // (Longer while a file comes on the screen: nothing is under the person's hand yet, and each slice draws what there is.)
  const double kSliceMs = whenWhole_ ? 120.0 : 50.0;
  syncSome(kSliceMs);
}

void Viewport::syncSome(std::optional<double> budgetMs) {
  syncTimer_.stop();
  if (view_.IsNull()) return;
  const doc::Document& document = modeler_.document();

  // The budget counts from here: gathering the queue is part of the slice.
  QElapsedTimer clock;
  clock.start();
  // Objects to look at: what an earlier slice left over first (changes
  // coming in all the time must not keep it waiting for ever), then those
  // whose appearance changed (selection, context) and those changed since
  // the last sync (plus everything below a changed group, whose placement
  // they inherit), or everything.
  std::optional<std::vector<doc::ObjectId>> changed;
  if (!fullSync_) changed = document.changedSince(syncedSequence_);
  if ((!roadHeightPlane_.IsNull() || heightDistrictVisible_ || combinedHeightVisible()) &&
      roadHeightPlaneSequence_ != document.sequence())
    setRoadHeightPlane({});
  syncedSequence_ = document.sequence();
  std::vector<doc::ObjectId> queue = std::move(pendingSync_);
  pendingSync_.clear();
  pendingSet_.clear();
  queue.insert(queue.end(), appearanceDirty_.begin(), appearanceDirty_.end());
  appearanceDirty_.clear();
  if (!changed) {
    for (const auto& [id, entry] : entries_) {
      if (!document.find(id)) queue.push_back(id);
    }
    for (const doc::Object& o : document.objects()) queue.push_back(o.id);
  } else {
    for (const doc::ObjectId& id : *changed) {
      queue.push_back(id);
      const doc::Object* o = document.find(id);
      if (o && o->isContainer()) {
        for (const doc::ObjectId& c : document.subtree(id)) queue.push_back(c);
      }
    }
  }
  fullSync_ = false;
  // Lane guispeed2: a slice does not wait for the fittings made on another thread: the walls they stand in come when they are there.
  const bool waits = budgetMs && fittingsAhead_.valid() && fittingsAhead_.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
  const bool fittingsDue = !waits && std::exchange(fittingsDue_, false);
  if (waits) fittingsDue_ = true;
  if ((!changed || fittingsDue) && !planCutZ_ && !waits) syncFittings();  // lane sashmodel1: the walls' holes as they are shown, before the walls are made
  std::unordered_set<doc::ObjectId> done;
  bool guidesChanged = false, onlyWaiting = true;
  for (std::size_t i = 0; i < queue.size(); ++i) {
    if (waits && fittingsAheadOf_.count(queue[i])) {
      if (done.insert(queue[i]).second) pendingSync_.push_back(queue[i]), pendingSet_.insert(queue[i]);
      continue;
    }
    if (budgetMs && clock.nsecsElapsed() / 1e6 > *budgetMs) {
      onlyWaiting = false;
      for (std::size_t j = i; j < queue.size(); ++j) {
        if (done.insert(queue[j]).second) {
          pendingSync_.push_back(queue[j]);
          pendingSet_.insert(queue[j]);
        }
      }
      break;
    }
    if (done.insert(queue[i]).second) {
      guidesChanged |= syncObject(queue[i]);
      syncLabel(queue[i]);
    }
  }
  if (guidesChanged) pushGuides();
  // Levels or grids may have changed: an elevation's datums again.
  if (lockedView_ || !datums_.empty()) refreshDatums();
  syncWorkGrid();  // C9-1 (docs/lanes/ux4.md)
  syncSection();
  syncOpenEnds();
  // Lane perfviewport: a selection changes colours only. The fittings, the plan's symbols and the walls' cut lines
  // follow the model's changes (they were all made again on every click and every slice).
  const bool modelChanged = !changed || !changed->empty();
  if (modelChanged) wallLinesStale_ = true;
  if ((modelChanged || fittingsDue) && !waits) syncOpeningSymbols();
  if (planCutZ_) syncWallCuts();  // walls displayed in this slice are cut open too
  if (wallLinesStale_ && pendingSync_.empty()) {
    syncWallOutlines();
    wallLinesStale_ = false;
  }
  // The ground follows the model's extent (docs/81_realistic_display).
  if (!queue.empty() && realistic_ && pendingSync_.empty()) updateRealisticGround();
  // The sun follows the document's date, time and place (docs/82).
  if (realistic_ && (!shownSun_ || *shownSun_ != (previewSun_ ? *previewSun_ : modeler_.document().settings().sun))) {
    applySun();
    redraw();
  }
  syncEditBox();
  // Display copies may have been rebuilt: refresh the element overlay.
  std::vector<ElementRef> still;
  for (const ElementRef& e : highlighted_) {
    const auto it = entries_.find(e.objectId);
    if (it == entries_.end()) continue;
    const int count = e.type == TopAbs_FACE ? it->second.displayFaces.Extent()
                                            : it->second.displayEdges.Extent();
    if (e.index <= count) still.push_back(e);
  }
  // Lane guispeed2: (it draws the view: with nothing highlighted, and more of a file opened to come, for nothing at every slice)
  if (!whenWhole_ || pendingSync_.empty() || !highlighted_.empty()) setHighlightedElements(still);
  if (!pendingSync_.empty()) {
    bool drawnNext = false;  // lane guispeed2: the next slice only after that drawing, not both in one go
    // Show what is done so far, but not after every 50 ms slice: drawing the whole model each time made a sync of
    // every object (a tag hidden, a file opened) last several times longer (lane perfviewport).
    if (!partialRedrawClock_.isValid() || partialRedrawClock_.elapsed() >= (whenWhole_ ? 450 : 200)) {
      drawnNext = whenWhole_ != nullptr;
      if (drawnNext) QTimer::singleShot(0, this, [this] { redraw(); });  // what was pressed is taken in between the slice and the drawing
      else redraw();
      partialRedrawClock_.start();
      ++partialRedraws_;
    }
    syncTimer_.start(drawnNext ? 20 : waits && onlyWaiting ? 10 : 0);
  } else {
    // The last slice: what it did is drawn (a skipped in-between drawing is not left out).
    if (partialRedrawClock_.isValid()) redraw();
    partialRedrawClock_.invalidate();
    if (const auto whole = std::exchange(whenWhole_, nullptr)) whole();  // lane guispeed2
  }
  traceSync(QStringLiteral("sync %1 objects in %2 ms, %3 left%4")
                .arg(done.size())
                .arg(clock.nsecsElapsed() / 1e6, 0, 'f', 1)
                .arg(pendingSync_.size())
                .arg(modelChanged ? QStringLiteral(", model changed") : QString()));
}

void Viewport::traceSync(const QString& line) const {
  static const QByteArray path = qgetenv("SBR_VIEWPORT_TRACE");
  if (path.isEmpty()) return;
  QFile file(QString::fromLocal8Bit(path));
  if (!file.open(QIODevice::Append | QIODevice::Text)) return;
  static QElapsedTimer since;
  if (!since.isValid()) since.start();
  file.write(QStringLiteral("%1 %2\n").arg(since.elapsed()).arg(line).toUtf8());
}

void Viewport::setSelection(const std::vector<doc::ObjectId>& ids) {
  // Only objects entering or leaving the selection change colour.
  for (const std::vector<doc::ObjectId>* list : {static_cast<const std::vector<doc::ObjectId>*>(&selection_), &ids}) {
    for (const doc::ObjectId& id : *list) {
      for (const doc::ObjectId& c : modeler_.document().subtree(id)) appearanceDirty_.insert(c);
    }
  }
  selection_ = ids;
  selectedSet_ = std::unordered_set<doc::ObjectId>(ids.begin(), ids.end());
  syncSoon();
}

bool Viewport::isSelected(const doc::Object& object) const {
  if (selectedSet_.empty()) return false;
  const doc::Document& document = modeler_.document();
  for (const doc::Object* a = &object; a; a = a->parent.empty() ? nullptr : document.find(a->parent)) {
    if (selectedSet_.count(a->id)) return true;
  }
  return false;
}

void Viewport::setDisplayQuality(const display::DisplayQuality& quality) {
  quality_ = quality;
  if (view_.IsNull()) return;
  const Handle(Prs3d_Drawer)& drawer = context_->DefaultDrawer();
  drawer->SetMaximalChordialDeviation(quality.linearDeflection);
  drawer->SetDeviationAngle(quality.angularDeflection);
  // Re-tessellate fresh display copies; canonical shapes are untouched.
  for (auto& [id, entry] : entries_) removeDisplay(entry);
  entries_.clear();
  protos_.clear();  // re-tessellate at the new quality
  inference_.setShapes({});
  guideLines_.clear();
  fullSync_ = true;
  syncNow();
}

void Viewport::applyTransparency(const doc::ObjectId& id) {
  const auto found = entries_.find(id);
  const doc::Document& document = modeler_.document();
  const doc::Object* o = document.find(id);
  if (found == entries_.end() || !o || found->second.ais.IsNull()) return;
  const bool hasFaces = o->kind() != doc::ObjectKind::Curve && o->kind() != doc::ObjectKind::Annotation &&
                        o->kind() != doc::ObjectKind::Guide;
  const bool faded = !editContext_.empty() && !document.isAncestor(editContext_, id);
  // A see-through material shows through (glass), whatever else applies.
  const double own = hasFaces ? 1.0 - document.displayOpacity(*o) : 0.0;
  // Lane perfviewport (handson-pre 8): in a plan, the floor's framing and boards (at or under the floor shown) faint,
  // so what stands on the floor (fixtures, a 框, doors' symbols) reads over them.
  const bool isUnder = hasFaces && underPlanFloor(*o);
  const double under = isUnder ? 0.75 : 0.0;
  Entry& entry = found->second;
  if (isUnder != entry.shownUnder) {
    // Their lines grey too (the joists' black outlines were the stripes over the plan).
    entry.shownUnder = isUnder;
    if (!entry.shownSelected) {
      const Quantity_Color line = isUnder ? kUnderFloorEdgeColor : Quantity_Color(Quantity_NOC_BLACK);
      entry.ais->Attributes()->FaceBoundaryAspect()->SetColor(line);
      entry.ais->SynchronizeAspects();
      if (!entry.edgeOverlay.IsNull()) entry.edgeOverlay->SetColor(line);
    }
  }
  const double transparency = std::max({own, under, faded ? 0.8 : (xRay_ ? 0.5 : 0.0)});
  // Fading in / out (group edit, X-ray) only changes the aspects of the
  // computed presentation (SetTransparency synchronises them): nothing is
  // tessellated again, so entering a group among thousands stays quick.
  if (std::abs(found->second.ais->Transparency() - transparency) > 1e-6) {
    found->second.ais->SetTransparency(transparency);
    if (!found->second.edgeOverlay.IsNull()) found->second.edgeOverlay->SetTransparency(transparency);
  }
}

void Viewport::setXRay(bool on) {
  xRay_ = on;
  inference_.setSeeThrough(on);
  // Lane perfviewport: only the see-through changes; every object was synchronised again (0.4-1.7 s on 例題H).
  for (const auto& [id, entry] : entries_)
    if (!entry.erased) applyTransparency(id);
  redraw();
}

void Viewport::setShaded(bool shaded) {
  shaded_ = shaded;
  if (view_.IsNull()) return;
  for (auto& [id, entry] : entries_) {
    context_->SetDisplayMode(entry.ais, shaded ? AIS_Shaded : AIS_WireFrame, Standard_False);
  }
  redraw();
}

constexpr float kSunIntensity = 1.5f;
// The light on the ground per colour channel: the sky's (reflections and
// the sky light) plus the sun times the sine of its altitude, in linear
// colour, measured on the rendered picture (docs/83_sky_reflections). The
// ground's colour is that light divided into the backdrop's ground colour,
// so the ground comes out as the backdrop and only the shadows show.
constexpr double kGroundLightBase[3] = {0.7862, 0.9029, 1.1558};
constexpr double kGroundLightSun[3] = {0.4588, 0.4742, 0.4739};
constexpr double kBackdropGround[3] = {0.5972, 0.5972, 0.5711};  // sRGB 203, 203, 199 in linear

// The sky the realistic display's materials reflect (image-based lighting):
// six square pictures of a cube around the scene, the sky brighter and
// bluer towards the zenith, the ground below the horizon (as the backdrop).
// Each texel's direction follows the OpenGL cube map layout; `up` picks the
// world's up in it (docs/83_sky_reflections).
Handle(Graphic3d_CubeMap) skyCubeMap(int up) {
  constexpr int kSize = 64;
  NCollection_Array1<Handle(Image_PixMap)> faces(0, 5);
  for (int face = 0; face < 6; ++face) {
    Handle(Image_PixMap) pixels = new Image_PixMap();
    pixels->InitTrash(Image_Format_RGB, kSize, kSize);
    for (int row = 0; row < kSize; ++row) {
      for (int col = 0; col < kSize; ++col) {
        const double u = 2.0 * (col + 0.5) / kSize - 1.0, v = 2.0 * (row + 0.5) / kSize - 1.0;
        double d[3];
        switch (face) {
          case 0: d[0] = 1; d[1] = -v; d[2] = -u; break;   // +X
          case 1: d[0] = -1; d[1] = -v; d[2] = u; break;   // -X
          case 2: d[0] = u; d[1] = 1; d[2] = v; break;     // +Y
          case 3: d[0] = u; d[1] = -1; d[2] = -v; break;   // -Y
          case 4: d[0] = u; d[1] = -v; d[2] = 1; break;    // +Z
          default: d[0] = -u; d[1] = -v; d[2] = -1; break; // -Z
        }
        const double length = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        const double height = (up >= 0 ? d[up] : -d[-up - 1]) / length;  // -1 below .. 1 zenith
        double r, g, b;
        if (height >= 0.0) {  // horizon (pale) to zenith (blue)
          const double t = std::sqrt(height);
          r = 0.95 + (0.72 - 0.95) * t, g = 0.95 + (0.80 - 0.95) * t, b = 0.95 + (0.93 - 0.95) * t;
        } else {  // the ground, a little darker further down
          const double t = std::min(1.0, -height * 4.0);
          r = 0.62 - 0.12 * t, g = 0.61 - 0.12 * t, b = 0.57 - 0.12 * t;
        }
        Standard_Byte* texel = pixels->ChangeRawValue(row, col);
        texel[0] = static_cast<Standard_Byte>(std::lround(r * 255));
        texel[1] = static_cast<Standard_Byte>(std::lround(g * 255));
        texel[2] = static_cast<Standard_Byte>(std::lround(b * 255));
      }
    }
    faces.SetValue(face, pixels);
  }
  return new Graphic3d_CubeMapSeparate(faces);
}

// --- realistic display (docs/81_realistic_display) ----------------------------------------------

void Viewport::applyPhysicalMaterial(Entry& entry, const doc::Object& object) {
  if (entry.ais.IsNull()) return;
  const doc::Material* m = modeler_.document().findMaterial(modeler_.document().inheritedMaterial(object));
  // No material: a matte, non-metal surface (painted plaster, concrete).
  const float metallic = m ? static_cast<float>(m->metallic) : 0.0f;
  const float roughness = m ? static_cast<float>(m->roughness) : 0.6f;
  const Handle(Prs3d_Drawer)& drawer = entry.ais->Attributes();
  if (!drawer->HasOwnShadingAspect()) drawer->SetupOwnShadingAspect();
  const Handle(Graphic3d_AspectFillArea3d)& aspect = drawer->ShadingAspect()->Aspect();
  for (Graphic3d_MaterialAspect* material : {&aspect->ChangeFrontMaterial(), &aspect->ChangeBackMaterial()}) {
    Graphic3d_PBRMaterial pbr = material->PBRMaterial();
    pbr.SetMetallic(metallic);
    pbr.SetRoughness(Graphic3d_PBRMaterial::Roughness(roughness));
    material->SetPBRMaterial(pbr);
  }
}

void Viewport::updateRealisticGround() {
  if (!realisticGround_.IsNull()) context_->Remove(realisticGround_, Standard_False);
  realisticGround_.Nullify();
  if (!realistic_ || !shadowsOnGround_) return;
  // As SketchUp: no ground to see, only the shadows on it. A ground at GL
  // (z = 0) under the model, its colour lit as the background's ground is
  // drawn (so only the shadows show), a little larger than the model: large
  // enough to take the shadows, small enough for the shadow map to stay
  // sharp (it covers everything shown).
  Bnd_Box box;
  for (const auto& [id, entry] : entries_) {
    if (!entry.ais.IsNull() && context_->IsDisplayed(entry.ais)) entry.ais->BoundingBox(box);
  }
  double x0 = -5000, y0 = -5000, x1 = 5000, y1 = 5000;
  if (!box.IsVoid()) {
    double zMin, zMax;
    box.Get(x0, y0, zMin, x1, y1, zMax);
    const double margin = std::max(3000.0, 0.5 * std::max({x1 - x0, y1 - y0, zMax - std::min(zMin, 0.0)}));
    x0 -= margin, y0 -= margin, x1 += margin, y1 += margin;
  }
  const TopoDS_Face ground = BRepBuilderAPI_MakeFace(gp_Pln(gp::XOY()), x0, x1, y0, y1).Face();
  realisticGround_ = new AIS_Shape(ground);
  double albedo[3];
  for (int c = 0; c < 3; ++c) {
    albedo[c] = std::min(1.0, kBackdropGround[c] / (kGroundLightBase[c] + kGroundLightSun[c] * groundSunSine_));
  }
  const Quantity_Color groundAlbedo = rgb(albedo[0], albedo[1], albedo[2]);
  realisticGround_->SetColor(groundAlbedo);
  realisticGround_->Attributes()->SetFaceBoundaryDraw(Standard_False);
  Graphic3d_MaterialAspect material(Graphic3d_NameOfMaterial_Plastified);
  material.SetColor(groundAlbedo);
  Graphic3d_PBRMaterial pbr = material.PBRMaterial();
  pbr.SetMetallic(0.0f);
  pbr.SetRoughness(Graphic3d_PBRMaterial::Roughness(0.9f));
  material.SetPBRMaterial(pbr);
  realisticGround_->SetMaterial(material);
  // Display only: never picked, never snapped to (it is not in the model).
  context_->Display(realisticGround_, AIS_Shaded, -1, Standard_False);
  context_->Deactivate(realisticGround_);
}

void Viewport::setShadowsOnGround(bool on) {
  shadowsOnGround_ = on;
  if (view_.IsNull()) return;
  updateRealisticGround();
  redraw();
}

void Viewport::setRealistic(bool on) {
  if (realistic_ == on || view_.IsNull()) {
    realistic_ = on;
    return;
  }
  realistic_ = on;
  // The lights of the other display go (turned off and removed one by one:
  // turning all off at once fails in OCCT 7.6 when one is already off).
  std::vector<Handle(V3d_Light)> active, defined;
  // (The lists themselves: their iterator type is gone in OCCT 8.)
  for (const Handle(V3d_Light)& light : viewer_->ActiveLights()) active.push_back(light);
  for (const Handle(V3d_Light)& light : viewer_->DefinedLights()) defined.push_back(light);
  for (const Handle(V3d_Light)& light : active) viewer_->SetLightOff(light);
  for (const Handle(V3d_Light)& light : defined) viewer_->DelLight(light);
  if (on) {
    // A sun from the south-east, high (shadows), a soft light from the
    // opposite side and some light from the sky everywhere.
    Handle(V3d_AmbientLight) sky = new V3d_AmbientLight(Quantity_NOC_WHITE);
    sky->SetIntensity(1.2f);
    Handle(V3d_DirectionalLight) sun = new V3d_DirectionalLight(gp_Dir(-0.45, 0.55, -0.7), Quantity_NOC_WHITE);
    sun->SetName("sun");
    sun->SetIntensity(kSunIntensity);
    sun->SetCastShadows(Standard_True);
    sun_ = sun;
    Handle(V3d_DirectionalLight) fill = new V3d_DirectionalLight(gp_Dir(0.5, -0.3, -0.4), rgb(0.85, 0.9, 1.0));
    fill->SetIntensity(0.8f);
    for (const Handle(V3d_Light)& light : {Handle(V3d_Light)(sky), Handle(V3d_Light)(sun), Handle(V3d_Light)(fill)}) {
      viewer_->AddLight(light);
      viewer_->SetLightOn(light);
    }
    Graphic3d_RenderingParams& params = view_->ChangeRenderingParams();
    params.IsShadowEnabled = Standard_True;
    params.ShadowMapResolution = 2048;
    view_->SetShadingModel(Graphic3d_TypeOfShadingModel_Pbr);
    // The sky to reflect (the backdrop is drawn over this background, so
    // only the reflections show it).
    // OCCT looks the cube map up with Y as the world's up (checked on the
    // rendered picture: the top of a metal box reflects the sky).
    view_->SetBackgroundCubeMap(skyCubeMap(1), Standard_True);
    view_->SetImageBasedLighting(Standard_True);
  } else {
    view_->SetBackgroundCubeMap(Handle(Graphic3d_CubeMap)(), Standard_False);
    view_->SetImageBasedLighting(Standard_False);
    viewer_->SetDefaultLights();
    viewer_->SetLightOn();
    view_->SetShadingModel(viewer_->DefaultShadingModel());
  }
  // The axes run a million millimetres each way: they would stretch the
  // shadow map over all of that (and a rendered view does without them).
  for (const Handle(AIS_Shape)& axis : axes_) {
    if (on) {
      context_->Erase(axis, Standard_False);
    } else {
      context_->Display(axis, AIS_WireFrame, -1, Standard_False);
    }
  }
  shownSun_.reset();
  refreshFaceEdges();
  if (on) {
    applySun();  // also makes the ground
  } else {
    sun_.Nullify();
    updateRealisticGround();
  }
  redraw();
}

void Viewport::setRealisticEdges(bool show) {
  realisticEdges_ = show;
  if (view_.IsNull() || !realistic_) return;
  refreshFaceEdges();
  redraw();
}

void Viewport::refreshFaceEdges() {
  const bool hide = faceEdgesHidden();
  for (auto& [id, entry] : entries_) {
    if (entry.ais.IsNull()) continue;
    const Standard_Boolean draw = entry.hiddenEdges.empty() && !hide ? Standard_True : Standard_False;
    if (entry.ais->Attributes()->FaceBoundaryDraw() != draw) {
      entry.ais->Attributes()->SetFaceBoundaryDraw(draw);
      if (context_->IsDisplayed(entry.ais)) context_->Redisplay(entry.ais, Standard_False);
    }
    if (entry.edgeOverlay.IsNull()) continue;
    if (hide) {
      context_->Erase(entry.edgeOverlay, Standard_False);
    } else if (!entry.erased && context_->IsDisplayed(entry.ais)) {
      context_->Display(entry.edgeOverlay, AIS_WireFrame, -1, Standard_False);
    }
  }
}

void Viewport::previewSun(const std::optional<geom::SunSettings>& sun) {
  previewSun_ = sun;
  if (!realistic_ || view_.IsNull()) return;
  applySun();
  redraw();
}

void Viewport::applySun() {
  if (!realistic_ || sun_.IsNull()) return;
  const geom::SunSettings& settings = previewSun_ ? *previewSun_ : modeler_.document().settings().sun;
  shownSun_ = settings;
  const geom::SunPosition p = geom::sunPosition(settings);
  const double s = p.up() ? p.towardSun[2] : 0.0;  // sine of the altitude
  if (p.up()) {
    sun_->SetDirection(gp_Dir(-p.towardSun[0], -p.towardSun[1], -p.towardSun[2]));
  }
  sun_->SetEnabled(p.up() ? Standard_True : Standard_False);  // at night: no sun (an intensity of 0 is refused)
  sun_->SetCastShadows(p.up() ? Standard_True : Standard_False);
  groundSunSine_ = s;  // the ground's colour follows it (docs/83_sky_reflections)
  updateRealisticGround();
}

// --- picking ------------------------------------------------------------------

snap::Ray Viewport::rayAt(const QPoint& pos) const {
  const Handle(Graphic3d_Camera)& camera = view_->Camera();
  const QSize size = viewSize();
  const double w = size.width(), h = size.height();
  const double dpr = devicePixelRatioF();
  const double ndcX = 2.0 * (pos.x() * dpr) / w - 1.0;
  const double ndcY = 1.0 - 2.0 * (pos.y() * dpr) / h;
  const gp_Pnt nearPnt = camera->UnProject(gp_Pnt(ndcX, ndcY, -1.0));
  const gp_Pnt farPnt = camera->UnProject(gp_Pnt(ndcX, ndcY, 1.0));
  gp_Vec dir(nearPnt, farPnt);
  if (dir.Magnitude() < 1e-12) dir = gp_Vec(camera->Direction());
  const gp_Dir d(dir);
  if (camera->IsOrthographic()) {
    // Start well behind the near plane so that geometry outside the
    // depth range (e.g. the infinite ground plane) is still hit.
    return snap::Ray{nearPnt.Translated(gp_Vec(d) * -1.0e7), d};
  }
  return snap::Ray{camera->Eye(), d};
}

QSize Viewport::viewSize() const {
  // As of the last redraw (the camera's aspect is too); asking the window
  // costs a round trip to the window system (X11), once per projected
  // point: thousands per mouse move when snapping in a large model.
  if (!glSize_.isEmpty()) return glSize_;
  Standard_Integer w = 1, h = 1;
  view_->Window()->Size(w, h);
  return QSize(w, h);
}

snap::ScreenPoint Viewport::project(const gp_Pnt& p) const {
  const Handle(Graphic3d_Camera)& camera = view_->Camera();
  const QSize size = viewSize();
  const double w = size.width(), h = size.height();
  const gp_Pnt ndc = camera->Project(p);
  const double dpr = devicePixelRatioF();
  return snap::ScreenPoint{(ndc.X() + 1.0) * 0.5 * w / dpr, (1.0 - ndc.Y()) * 0.5 * h / dpr};
}

QPoint Viewport::toWidget(const gp_Pnt& p) const {
  const snap::ScreenPoint s = project(p);
  return QPoint(static_cast<int>(std::lround(s.x)), static_cast<int>(std::lround(s.y)));
}

snap::SnapResult Viewport::snap(const QPoint& pos, std::optional<gp_Pnt> anchor,
                                std::optional<gp_Dir> lockedDirection,
                                std::optional<gp_Pln> workPlane,
                                const std::vector<gp_Pnt>& trackedPoints,
                                const std::vector<gp_Dir>& trackedDirections,
                                std::optional<gp_Pnt> stickyPoint) const {
  snap::SnapQuery query;
  query.stickyPoint = stickyPoint;
  query.ray = rayAt(pos);
  query.cursor = snap::ScreenPoint{static_cast<double>(pos.x()), static_cast<double>(pos.y())};
  snapCursor_ = pos;
  query.project = [this](const gp_Pnt& p) { return project(p); };
  query.pixelTolerance = 10.0;
  query.viewDirection = viewDirection();  // perspective-safe culling
  query.anchor = anchor;
  query.lockedDirection = lockedDirection;
  query.workPlane = workPlane ? *workPlane : constructionPlane();
  query.trackedPoints = trackedPoints;
  query.trackedDirections = trackedDirections;
  query.filter = snapFilter_;  // lane snaps: the kinds the person turned off are not offered
  // C9-1 段4 (docs/lanes/ux4.md): red and green follow the work axis, in every view.
  if (const doc::WorkGrid axes = doc::workGridOf(modeler_.document()); axes.rotated()) {
    const gp_Ax3 frame = doc::workAxisFrame(axes);
    query.axisX = frame.XDirection();
    query.axisY = frame.YDirection();
  }
  // C9-1 (docs/lanes/ux4.md): the plan's drawing grid while its snap is on.
  if (workAxis() == 0) {
    query.guidesSeeThrough = true;  // C9-1 段3: grid lines under walls and posts are snapped to
    const doc::WorkGrid grid = doc::workGridOf(modeler_.document());
    if (grid.snap) query.grid = snap::SnapQuery::Grid{doc::workAxisFrame(grid, workOffsets_[0]), grid.pitch};
  }
  snap::SnapResult r = inference_.snap(query);
  if (snapCeiling_ && r.valid() && r.point.Z() > *snapCeiling_ &&
      (r.kind == snap::SnapKind::Endpoint || r.kind == snap::SnapKind::Midpoint || r.kind == snap::SnapKind::OnEdge ||
       r.kind == snap::SnapKind::OnFace || r.kind == snap::SnapKind::Intersection)) {
    // Lane handfix: above the site tool's ceiling: the cursor's point on the work plane instead.
    const gp_Pln plane = query.workPlane;
    const gp_Dir n = plane.Axis().Direction();
    const double along = gp_Vec(query.ray.direction).Dot(gp_Vec(n));
    if (std::abs(along) > 1e-9) {
      const double t = gp_Vec(query.ray.origin, plane.Location()).Dot(gp_Vec(n)) / along;
      snap::SnapResult free;
      free.kind = snap::SnapKind::WorkPlane;
      free.point = query.ray.origin.Translated(gp_Vec(query.ray.direction) * t);
      free.faceNormal = n;
      r = free;
    }
  }
  // A fixed plan / elevation draws on its work plane (docs/44): a point
  // snapped to something in front of it or behind it is brought onto the
  // plane along the line of sight (Rhino's "project" snap). It stays where
  // it shows on the screen; only its depth becomes the plane's.
  if (lockedView_ && projectSnaps_ && r.valid()) {
    const gp_Pln plane = constructionPlane();
    const gp_Dir n = plane.Axis().Direction();
    const double depth = gp_Vec(plane.Location(), r.point).Dot(gp_Vec(n));
    if (std::abs(depth) > 1e-9) r.point.Translate(gp_Vec(n) * -depth);
    r.faceNormal = n;  // whatever was clicked, drawing starts on the plane
  }
  return r;
}

std::optional<std::pair<gp_Pnt, gp_Dir>> Viewport::faceAt(const QPoint& pos) const {
  snap::SnapQuery query;
  query.ray = rayAt(pos);
  query.cursor = snap::ScreenPoint{static_cast<double>(pos.x()), static_cast<double>(pos.y())};
  query.project = [this](const gp_Pnt& p) { return project(p); };
  query.pixelTolerance = 0.0;  // no point/edge snapping: just the face under the cursor
  const snap::SnapResult r = inference_.snap(query);
  if (r.kind != snap::SnapKind::OnFace || !r.faceNormal) return std::nullopt;
  return std::make_pair(r.point, *r.faceNormal);
}

void Viewport::setPickMode(PickMode mode) {
  if (mode == pickMode_) return;
  pickMode_ = mode;
  if (view_.IsNull()) return;
  context_->ClearDetected(Standard_False);
  for (auto& [id, entry] : entries_) applyPickMode(entry.ais, entry.locked);
  redraw();
}

std::optional<doc::ObjectId> Viewport::idOf(const Handle(AIS_InteractiveObject)& object) const {
  for (const auto& [id, entry] : entries_) {
    if (entry.ais == object) return id;
  }
  return std::nullopt;
}

void Viewport::takeInChanges() {
  // Changes not looked at yet (the slice timer has not run): a slice takes
  // them in before picking, the rest waits as usual.
  if (fullSync_ || modeler_.document().sequence() != syncedSequence_) syncSome(50.0);
}

bool Viewport::freshen(const doc::ObjectId& id) {
  bool behind = false;
  if (pendingSet_.erase(id) > 0) {
    syncObject(id);
    syncLabel(id);
    behind = true;
  }
  return behind;
}

namespace {
// Lets the context take one owner only: what is chosen among those under the cursor is what lights up.
class OnlyThisOwner : public SelectMgr_Filter {
  DEFINE_STANDARD_RTTI_INLINE(OnlyThisOwner, SelectMgr_Filter)
 public:
  explicit OnlyThisOwner(const Handle(SelectMgr_EntityOwner)& owner) : owner_(owner) {}
  Standard_Boolean IsOk(const Handle(SelectMgr_EntityOwner)& owner) const override { return owner == owner_; }

 private:
  Handle(SelectMgr_EntityOwner) owner_;
};
}  // namespace

// Lane dpi175: the selector takes everything within some pixels of the cursor, the nearest first, and a face is as wide as a
// line to it: with the cursor on a box's top, 3 to 5 pixels in from its front edge, the front face was taken (it comes nearer).
// The face the cursor's own ray meets first, among those just picked; 0 when it meets none (the cursor is beside them).
int Viewport::faceUnder(const QPoint& pos) const {
  const Handle(StdSelect_ViewerSelector3d)& selector = context_->MainSelector();
  const snap::Ray ray = rayAt(pos);
  const gp_Lin line(ray.origin, ray.direction);
  int found = 0;
  double nearest = 1e300;
  for (int k = 1; k <= selector->NbPicked(); ++k) {
    const Handle(StdSelect_BRepOwner) owner = Handle(StdSelect_BRepOwner)::DownCast(selector->Picked(k));
    if (owner.IsNull() || owner->Shape().ShapeType() != TopAbs_FACE) continue;
    const auto id = idOf(Handle(AIS_InteractiveObject)::DownCast(owner->Selectable()));
    const auto entry = id ? entries_.find(*id) : entries_.end();
    if (entry == entries_.end()) continue;
    const TopoDS_Face face = TopoDS::Face(owner->Shape().Moved(TopLoc_Location(entry->second.shown)));
    if (BRep_Tool::Surface(face).IsNull()) continue;
    try {
      IntCurvesFace_Intersector meets(face, 1e-4);
      meets.Perform(line, 0.0, 1.0e9);
      if (!meets.IsDone()) continue;
      for (int i = 1; i <= meets.NbPnt(); ++i) {
        if (meets.WParameter(i) >= nearest || cutAway(meets.Pnt(i))) continue;
        nearest = meets.WParameter(i);
        found = k;
      }
    } catch (const Standard_Failure&) {
    }
  }
  return found;
}

std::optional<FacePick> Viewport::pickFace(const QPoint& pos) {
  if (view_.IsNull() || pickMode_ != PickMode::Faces) return std::nullopt;
  takeInChanges();
  const QPoint p = devicePos(pos);
  context_->MoveTo(p.x(), p.y(), view_, Standard_False);
  redraw();
  if (!context_->HasDetected()) return std::nullopt;

  // Among faces at (nearly) the same depth, prefer bare profiles: a
  // rectangle drawn on a wall must win over the wall face it lies on.
  const Handle(StdSelect_ViewerSelector3d)& selector = context_->MainSelector();
  int chosen = faceUnder(pos);
  for (int i = 1; i <= selector->NbPicked(); ++i) {
    if (i == chosen) continue;
    Handle(StdSelect_BRepOwner) owner = Handle(StdSelect_BRepOwner)::DownCast(selector->Picked(i));
    if (owner.IsNull() || owner->Shape().ShapeType() != TopAbs_FACE) continue;
    if (chosen == 0) {
      chosen = i;
      continue;
    }
    const auto id = idOf(Handle(AIS_InteractiveObject)::DownCast(owner->Selectable()));
    const doc::Object* o = id ? modeler_.document().find(*id) : nullptr;
    gp_Pln plane;
    // Coplanar with the front-most hit at the cursor: the profile lies on it
    // (the face where it is now, the display may have been moved).
    if (o && o->kind() == doc::ObjectKind::Face &&
        geom::isPlanarFace(TopoDS::Face(owner->Shape().Moved(TopLoc_Location(entries_.at(*id).shown))), &plane) &&
        plane.Distance(selector->PickedPoint(chosen)) < 1.0) {
      chosen = i;
      break;
    }
  }
  if (chosen == 0) return std::nullopt;
  Handle(StdSelect_BRepOwner) owner = Handle(StdSelect_BRepOwner)::DownCast(selector->Picked(chosen));
  const auto id = idOf(Handle(AIS_InteractiveObject)::DownCast(owner->Selectable()));
  if (!id) return std::nullopt;
  if (freshen(*id)) return pickFace(pos);
  const Entry& entry = entries_.at(*id);
  const int index = entry.displayFaces.FindIndex(owner->Shape());
  if (index < 1 || index > entry.canonicalFaces.Extent()) return std::nullopt;

  FacePick pick;
  pick.objectId = *id;
  // Keep the orientation of the canonical face (outward normal).
  pick.face = TopoDS::Face(entry.canonicalFaces(index));
  pick.point = selector->PickedPoint(chosen);
  if (context_->DetectedOwner() != owner) {  // the face taken is the one that lights up
    const Handle(SelectMgr_Filter) only = new OnlyThisOwner(owner);
    context_->AddFilter(only);
    context_->MoveTo(p.x(), p.y(), view_, Standard_False);
    context_->RemoveFilter(only);
  }
  return pick;
}

std::optional<doc::ObjectId> Viewport::pickObject(const QPoint& pos) {
  if (view_.IsNull() || pickMode_ != PickMode::Objects) return std::nullopt;
  takeInChanges();
  const QPoint p = devicePos(pos);
  context_->MoveTo(p.x(), p.y(), view_, Standard_False);
  redraw();
  // Lane perfviewport (handson-pre 8): in a plan, what stands on the floor is picked before the floor's framing under
  // it: a fixture or a device first, then an opening's wall (its door or window symbol), then anything above the floor,
  // and the framing (joists, sills, the boards) only when nothing else is there.
  if (planCutZ_) {
    const doc::Document& document = modeler_.document();
    const Handle(StdSelect_ViewerSelector3d)& selector = context_->MainSelector();
    std::optional<doc::ObjectId> first, standing, thing;
    for (int i = 1; i <= selector->NbPicked() && !thing; ++i) {
      const auto id = idOf(Handle(AIS_InteractiveObject)::DownCast(selector->Picked(i)->Selectable()));
      const doc::Object* o = id ? document.find(*id) : nullptr;
      if (!o) continue;
      if (!first) first = id;
      const auto kind = o->attributes.find("kind");
      if (kind != o->attributes.end() && (kind->second == "fixture" || kind->second == "device" || kind->second == "furnishing")) thing = id;
      else if (!standing && !underPlanFloor(*o)) standing = id;
    }
    std::optional<doc::ObjectId> chosen = thing;
    if (!chosen) chosen = deviceAt(pos);  // lane blankwalk6: on its symbol; the room behind took the click
    if (!chosen && (!standing || underPlanFloor(*document.find(*standing)) || inFrame(*standing))) chosen = fixtureAt(pos);  // lane uxwalk1
    if (!chosen && (!standing || underPlanFloor(*document.find(*standing)))) {
      // The point on the plan at the cut; an opening cut there whose gap it lies in gives its wall.
      const snap::Ray ray = rayAt(pos);
      if (std::abs(ray.direction.Z()) > 1e-6) {
        const double t = (*planCutZ_ - 1.0 - ray.origin.Z()) / ray.direction.Z();
        const gp_Pnt at = ray.origin.Translated(gp_Vec(ray.direction) * t);
        for (const doc::OpeningRow& r : doc::openingSchedule(document).rows) {
          if (!inPlan(r) || !document.find(r.host)) continue;
          const gp_Vec n(r.normal.X(), r.normal.Y(), 0);
          if (n.Magnitude() < 1e-9) continue;
          const gp_Vec u = gp_Vec(0, 0, 1).Crossed(n.Normalized());
          const gp_Vec d(r.center, gp_Pnt(at.X(), at.Y(), r.center.Z()));
          const double across = d.Dot(n.Normalized());
          if (std::abs(d.Dot(u)) <= r.width / 2 && across <= 100.0 && across >= -r.depth - 100.0) {
            chosen = r.host;
            break;
          }
        }
      }
    }
    if (!chosen) chosen = standing ? standing : first;
    if (chosen) {
      if (freshen(*chosen)) return pickObject(pos);
      return chosen;
    }
  }
  if (!context_->HasDetected()) return std::nullopt;
  const auto id = idOf(context_->DetectedInteractive());
  if (id && freshen(*id)) return pickObject(pos);
  return id;
}

std::pair<double, double> Viewport::planStorey() const {
  double nextFloor = *planCutZ_ + 3000.0;
  for (const doc::FloorLevel& l : modeler_.document().settings().levels)
    if (doc::isFloorLevelName(l.name) && l.elevation > *planCutZ_ + 1.0) nextFloor = std::min(nextFloor, l.elevation);
  return {planFloorZ_ ? *planFloorZ_ - planFloorDepth_ : *planCutZ_ - 1500.0, nextFloor};
}

bool Viewport::inPlan(const doc::OpeningRow& r) const {
  return planCutZ_ && ((*planCutZ_ >= r.bottom && *planCutZ_ < r.bottom + r.height) || (planFloorZ_ && onPlanStorey(r.bottom)));
}

bool Viewport::onPlanStorey(double z) const {
  if (!planCutZ_) return false;
  const auto [bottom, top] = planStorey();
  return z >= bottom && z < top;
}

bool Viewport::inFrame(const doc::ObjectId& id) const {
  const doc::Object* root = modeler_.document().find(modeler_.document().rootOf(id));
  const auto* group = root ? std::get_if<doc::GroupNode>(&root->recipe.base) : nullptr;
  return group && !group->constructionFrame.empty();
}

bool Viewport::frameUnderFloor(const doc::ObjectId& id) const {
  const doc::Object* o = modeler_.document().find(id);
  return o && inFrame(id) && underPlanFloor(*o);
}

// Lane uxwalk1: only the small cross at a fixture's middle took the click, and a click on the basin as drawn chose the
// floor's framing under it. The smallest one there (a pan in a wide unit).
std::optional<doc::ObjectId> Viewport::fixtureAt(const QPoint& pos) const {
  if (!planCutZ_ || view_.IsNull()) return std::nullopt;
  const snap::Ray ray = rayAt(pos);
  if (std::abs(ray.direction.Z()) <= 1e-6) return std::nullopt;
  const gp_Pnt at = ray.origin.Translated(gp_Vec(ray.direction) * ((*planCutZ_ - ray.origin.Z()) / ray.direction.Z()));
  std::optional<doc::ObjectId> found;
  double least = 1e300;
  for (const doc::Object& o : modeler_.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "fixture" || !modeler_.document().isVisible(o.id) || hiddenInView(o)) continue;
    const auto placed = fixtureInPlan(o);
    if (!placed) continue;
    const gp_Vec2d d(placed->at, gp_Pnt2d(at.X(), at.Y()));
    const double area = placed->product->width * placed->product->depth;
    if (area >= least || std::abs(d.Dot(placed->front)) > placed->product->depth / 2 || std::abs(d.Crossed(placed->front)) > placed->product->width / 2)
      continue;
    least = area;
    found = o.id;
  }
  return found;
}

// Lane blankwalk6: a device's symbol as the plan shows it (a 感知器, a 給気口, a 換気扇): only its middle point took the click, and the
// room behind was chosen. The nearest middle where symbols lie over each other (a レンジフード over its こんろ), and the next of them when
// that one is chosen already.
std::optional<doc::ObjectId> Viewport::deviceAt(const QPoint& pos) const {
  if (!planCutZ_ || view_.IsNull()) return std::nullopt;
  const snap::Ray ray = rayAt(pos);
  if (std::abs(ray.direction.Z()) <= 1e-6) return std::nullopt;
  const gp_Pnt hit = ray.origin.Translated(gp_Vec(ray.direction) * ((*planCutZ_ - ray.origin.Z()) / ray.direction.Z()));
  const gp_Pnt2d at(hit.X(), hit.Y());
  std::vector<std::pair<double, doc::ObjectId>> there;
  for (const doc::Object& o : modeler_.document().objects()) {
    const auto kind = o.attributes.find("kind"), device = o.attributes.find("device");
    const auto* note = std::get_if<doc::TextNote>(&o.recipe.base);
    if (!note || kind == o.attributes.end() || kind->second != "device" || device == o.attributes.end() || device->second == doc::kCeilingHatchKind ||
        !modeler_.document().isVisible(o.id) || hiddenInView(o))
      continue;
    const gp_Trsf world = modeler_.document().worldTransform(o);
    const gp_Pnt placed = note->position.Transformed(world);
    const gp_Pnt2d middle(placed.X(), placed.Y());
    const double away = middle.Distance(at);
    if (away > 2000.0 || !onPlanStorey(placed.Z())) continue;
    Bnd_Box2d box;
    for (const draw::Item& item : draw::deviceSymbol(device->second, middle, planWay(o, "device_airflow", gp_Vec2d(1, 0), world), 50.0)) {
      if (item.kind == draw::Item::Kind::Text) continue;
      for (const gp_Pnt2d& p : item.points) box.Add(p);
      if (item.kind == draw::Item::Kind::Arc)
        box.Add(item.centre.Translated(gp_Vec2d(item.radius, item.radius))), box.Add(item.centre.Translated(gp_Vec2d(-item.radius, -item.radius)));
    }
    if (box.IsVoid()) continue;
    box.Enlarge(30.0);
    if (!box.IsOut(at)) there.emplace_back(away, o.id);
  }
  if (there.empty()) return std::nullopt;
  std::stable_sort(there.begin(), there.end(), [](const auto& a, const auto& b) { return a.first < b.first - 1e-6; });
  for (std::size_t i = 0; i < there.size(); ++i)
    if (selection_.size() == 1 && selection_.front() == there[i].second) return there[(i + 1) % there.size()].second;
  return there.front().second;
}

std::optional<Viewport::PlanFixture> Viewport::fixtureInPlan(const doc::Object& o) const {
  const auto* note = std::get_if<doc::TextNote>(&o.recipe.base);
  const auto id = o.attributes.find("fixture_product");
  const doc::FixtureProduct* product = id == o.attributes.end() ? nullptr : doc::fixtureProduct(id->second);
  if (!note || !product) return std::nullopt;
  const gp_Trsf world = modeler_.document().worldTransform(o);
  const gp_Pnt at = note->position.Transformed(world);
  if (!onPlanStorey(at.Z())) return std::nullopt;
  return PlanFixture{product, gp_Pnt2d(at.X(), at.Y()), planWay(o, "fixture_front", gp_Vec2d(0, -1), world)};
}

// The way a fixture faces or a device blows, as kept ("x y"), in the plan.
gp_Vec2d Viewport::planWay(const doc::Object& o, const char* key, const gp_Vec2d& otherwise, const gp_Trsf& world) {
  const auto a = o.attributes.find(key);
  double x = 0, y = 0;
  if (a == o.attributes.end() || std::sscanf(a->second.c_str(), "%lf %lf", &x, &y) != 2 || std::hypot(x, y) < 1e-9) return otherwise;
  const gp_Dir d = gp_Dir(x, y, 0).Transformed(world);
  return std::hypot(d.X(), d.Y()) > 1e-9 ? gp_Vec2d(d.X(), d.Y()).Normalized() : otherwise;
}

bool Viewport::underPlanFloor(const doc::Object& o) const {
  if (!planCutZ_ || !planFloorZ_) return false;
  const doc::ObjectKind kind = o.kind();
  if (kind != doc::ObjectKind::Solid && kind != doc::ObjectKind::Shell && kind != doc::ObjectKind::Face &&
      kind != doc::ObjectKind::Instance)
    return false;  // lines, notes, fixtures' symbols: drawn as they are
  const Bnd_Box box = modeler_.document().worldBounds(o);
  if (box.IsVoid()) return false;
  return box.CornerMax().Z() - box.GetGap() <= *planFloorZ_ + 1.0;
}

bool Viewport::labelOfAThing(const doc::Object& o) const {
  const auto kind = o.attributes.find("kind");
  return kind != o.attributes.end() && kind->second != "room";
}

std::optional<ElementRef> Viewport::elementAt(const QPoint& pos) {
  const PickMode before = pickMode_;
  setPickMode(PickMode::Elements);
  const auto picked = pickElement(pos);
  setPickMode(before);
  return picked;
}

std::optional<double> Viewport::nearestUnder(const QPoint& pos, const doc::ObjectId& except) {
  if (view_.IsNull()) return std::nullopt;
  const PickMode before = pickMode_;
  setPickMode(PickMode::Elements);
  takeInChanges();
  const QPoint p = devicePos(pos);
  const snap::Ray ray = rayAt(pos);
  const Handle(StdSelect_ViewerSelector3d)& selector = context_->MainSelector();
  selector->Pick(p.x(), p.y(), view_);
  std::optional<double> nearest;
  for (int k = 1; k <= selector->NbPicked(); ++k) {
    const auto id = idOf(Handle(AIS_InteractiveObject)::DownCast(selector->Picked(k)->Selectable()));
    if (!id || *id == except) continue;
    const double t = gp_Vec(ray.origin, selector->PickedPoint(k)).Dot(gp_Vec(ray.direction));
    if (!nearest || t < *nearest) nearest = t;
  }
  setPickMode(before);
  return nearest;
}

bool Viewport::cutAway(const gp_Pnt& p) const {
  if (planCutZ_ && p.Z() > *planCutZ_) return true;
  const auto& settings = modeler_.document().settings();
  if (settings.sectionDisplay.cuts && !planCutZ_)
    for (const auto& s : settings.sections)
      if (s.active && gp_Vec(gp_Pnt(s.origin[0], s.origin[1], s.origin[2]), p).Dot(gp_Vec(s.normal[0], s.normal[1], s.normal[2])) > 0) return true;
  return false;
}

std::optional<ElementRef> Viewport::pickElement(const QPoint& pos, bool throughFaces) {
  if (view_.IsNull() || pickMode_ != PickMode::Elements) return std::nullopt;
  takeInChanges();
  const QPoint p = devicePos(pos);
  // Detection only: pointing at a face or an edge shows nothing (SketchUp);
  // selected elements are shown by setHighlightedElements.
  if (context_->HasDetected()) {
    context_->ClearDetected(Standard_False);
    redraw();
  }
  const Handle(StdSelect_ViewerSelector3d)& selector = context_->MainSelector();
  selector->Pick(p.x(), p.y(), view_);
  if (selector->NbPicked() < 1) return std::nullopt;
  Handle(StdSelect_BRepOwner) owner = Handle(StdSelect_BRepOwner)::DownCast(selector->Picked(1));
  if (owner.IsNull()) return std::nullopt;
  // Lane trialwalk2: Alt and X-ray take an edge before the faces in front of it. OCCT 7.6 (Linux) lists it first by itself;
  // 8.0 (Windows) lists the nearest face first, so Alt+click on a wall never reached the frame in it.
  if (throughFaces || xRay()) {
    const int layer = selector->PickedData(1).ZLayerPosition;
    for (int k = 2; k <= selector->NbPicked(); ++k) {
      const Handle(StdSelect_BRepOwner) other = Handle(StdSelect_BRepOwner)::DownCast(selector->Picked(k));
      if (!other.IsNull() && other->Priority() > owner->Priority() && selector->PickedData(k).ZLayerPosition == layer) owner = other;
    }
  }
  const bool plain = !throughFaces && !xRay();
  int under = 0;
  if (plain && owner->Shape().ShapeType() == TopAbs_FACE && (under = faceUnder(pos)) > 0)
    owner = Handle(StdSelect_BRepOwner)::DownCast(selector->Picked(under));
  auto id = idOf(Handle(AIS_InteractiveObject)::DownCast(owner->Selectable()));
  if (!id) return std::nullopt;
  const Handle(StdSelect_BRepOwner) seen = owner;
  // Lane guidefix1 (docs/lanes/guide2.md 不具合 15): edges come before faces, also those behind them, so a press on a wall or
  // the roof took a stud or a rafter nobody sees. What is picked of a frame, hidden behind another object's face, gives way
  // to the face under the cursor. X-ray shows what is behind, and Alt (SelectTool) picks what lies there: both as before.
  if (plain && under == 0) {  // (a face the cursor's ray meets first has nothing before it)
    const doc::Document& d = modeler_.document();
    const auto rootOf = [&](const doc::ObjectId& of) { return d.find(d.rootOf(of)); };
    const doc::Object* frame = rootOf(*id);
    const auto* group = frame ? std::get_if<doc::GroupNode>(&frame->recipe.base) : nullptr;
    if (group && !group->constructionFrame.empty()) {
      // A face seen edge-on is told at depth 0, as if before everything: its distance then.
      const auto depthOf = [&](int k) {
        const SelectMgr_SortCriterion& data = selector->PickedData(k);
        return data.Depth > 0.0 ? data.Depth : data.MinDist;
      };
      // The nearest face of anything else in what was just picked: its place in the list and its depth.
      const auto frontFace = [&]() -> std::pair<int, double> {
        std::pair<int, double> found{0, 1e300};
        for (int k = 1; k <= selector->NbPicked(); ++k) {
          const Handle(StdSelect_BRepOwner) other = Handle(StdSelect_BRepOwner)::DownCast(selector->Picked(k));
          if (other.IsNull() || other->Shape().ShapeType() != TopAbs_FACE || depthOf(k) >= found.second) continue;
          const auto of = idOf(Handle(AIS_InteractiveObject)::DownCast(other->Selectable()));
          if (of && rootOf(*of) != frame) found = {k, depthOf(k)};
        }
        return found;
      };
      const double depth = depthOf(1);
      const gp_Pnt touched = selector->PickedData(1).Point;
      const auto [at, faceDepth] = frontFace();
      if (at > 0) {
        const Handle(StdSelect_BRepOwner) face = Handle(StdSelect_BRepOwner)::DownCast(selector->Picked(at));
        bool hidden = faceDepth <= depth + 1.0;
        if (!hidden && owner->Shape().ShapeType() == TopAbs_EDGE) {
          // An edge is taken from some pixels beside it: whether it is hidden is seen at its own place.
          Standard_Integer x = 0, y = 0;
          view_->Convert(touched.X(), touched.Y(), touched.Z(), x, y);
          selector->Pick(x, y, view_);
          hidden = frontFace().second <= depth + 1.0;
        }
        if (hidden) {
          owner = face;
          id = idOf(Handle(AIS_InteractiveObject)::DownCast(owner->Selectable()));
          if (!id) return std::nullopt;
        }
      }
    }
  }
  // Lane dpi175: an edge behind its face as seen (a top's far side) was taken from outside only, and a cursor on the very line
  // gave the face as soon as it was rounded inwards, the more often the larger the display's scale. On the line, it is the edge.
  // Beside the face, within reach, too: what the cursor is nearest to there is the face's edge.
  if (plain && owner == seen && owner->Shape().ShapeType() == TopAbs_FACE) {
    double nearest = under > 0 ? 1.5 : 1e300;  // logical pixels
    const TopoDS_Shape face = owner->Shape();
    for (int k = 1; k <= selector->NbPicked(); ++k) {
      const Handle(StdSelect_BRepOwner) edge = Handle(StdSelect_BRepOwner)::DownCast(selector->Picked(k));
      if (edge.IsNull() || edge->Shape().ShapeType() != TopAbs_EDGE || idOf(Handle(AIS_InteractiveObject)::DownCast(edge->Selectable())) != id) continue;
      const snap::ScreenPoint at = project(selector->PickedPoint(k));
      const double away = std::hypot(at.x - pos.x(), at.y - pos.y());
      if (away >= nearest) continue;
      for (TopExp_Explorer e(face, TopAbs_EDGE); e.More(); e.Next())
        if (e.Current().IsSame(edge->Shape())) {
          nearest = away;
          owner = edge;
          break;
        }
    }
  }
  if (freshen(*id)) return pickElement(pos, throughFaces);
  const Entry& entry = entries_.at(*id);
  const TopAbs_ShapeEnum type = owner->Shape().ShapeType();
  int index = 0;
  if (type == TopAbs_FACE) {
    index = entry.displayFaces.FindIndex(owner->Shape());
  } else if (type == TopAbs_EDGE) {
    index = entry.displayEdges.FindIndex(owner->Shape());
  }
  if (index < 1) return std::nullopt;
  return ElementRef{*id, type, index};
}

std::vector<ElementRef> Viewport::withNeighbours(const ElementRef& element) const {
  std::vector<ElementRef> out{element};
  const auto it = entries_.find(element.objectId);
  if (it == entries_.end()) return out;
  const Entry& entry = it->second;
  if (element.type == TopAbs_FACE && element.index <= entry.canonicalFaces.Extent()) {
    TopTools_IndexedMapOfShape edges;
    TopExp::MapShapes(entry.canonicalFaces(element.index), TopAbs_EDGE, edges);
    for (int i = 1; i <= edges.Extent(); ++i) {
      const int index = entry.canonicalEdges.FindIndex(edges(i));
      if (index > 0) out.push_back(ElementRef{element.objectId, TopAbs_EDGE, index});
    }
  } else if (element.type == TopAbs_EDGE && element.index <= entry.canonicalEdges.Extent()) {
    TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
    TopExp::MapShapesAndUniqueAncestors(entry.canonicalWorld, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
    const TopoDS_Shape& edge = entry.canonicalEdges(element.index);
    if (edgeFaces.Contains(edge)) {
      for (const TopoDS_Shape& face : edgeFaces.FindFromKey(edge)) {
        const int index = entry.canonicalFaces.FindIndex(face);
        if (index > 0) out.push_back(ElementRef{element.objectId, TopAbs_FACE, index});
      }
    }
  }
  return out;
}

std::vector<ElementRef> Viewport::allElements(const doc::ObjectId& id) const {
  std::vector<ElementRef> out;
  const auto it = entries_.find(id);
  if (it == entries_.end()) return out;
  for (int i = 1; i <= it->second.canonicalFaces.Extent(); ++i) out.push_back({id, TopAbs_FACE, i});
  for (int i = 1; i <= it->second.canonicalEdges.Extent(); ++i) out.push_back({id, TopAbs_EDGE, i});
  return out;
}

TopoDS_Shape Viewport::elementShape(const ElementRef& element) const {
  const auto it = entries_.find(element.objectId);
  if (it == entries_.end()) return {};
  const auto& map = element.type == TopAbs_FACE ? it->second.canonicalFaces : it->second.canonicalEdges;
  if (element.index < 1 || element.index > map.Extent()) return {};
  return map(element.index);
}

void Viewport::setHighlightedElements(const std::vector<ElementRef>& elements) {
  highlighted_ = elements;
  if (view_.IsNull()) return;
  for (Handle(AIS_Shape)* overlay : {&highlightFaces_, &highlightEdges_, &highlightCut_}) {
    if (!overlay->IsNull()) context_->Remove(*overlay, Standard_False);
    overlay->Nullify();
  }
  // Built from the display copies (already tessellated), never from the
  // canonical shapes.
  TopoDS_Compound faces, edges;
  BRep_Builder builder;
  builder.MakeCompound(faces);
  builder.MakeCompound(edges);
  bool anyFace = false, anyEdge = false;
  for (const ElementRef& e : elements) {
    const auto it = entries_.find(e.objectId);
    if (it == entries_.end()) continue;
    const Entry& entry = it->second;
    const TopLoc_Location shown(entry.shown);
    if (e.type == TopAbs_FACE && e.index <= entry.displayFaces.Extent()) {
      builder.Add(faces, entry.displayFaces(e.index).Moved(shown));
      anyFace = true;
    } else if (e.type == TopAbs_EDGE && e.index <= entry.displayEdges.Extent()) {
      builder.Add(edges, entry.displayEdges(e.index).Moved(shown));
      anyEdge = true;
    }
  }
  if (anyFace) {
    highlightFaces_ = makeSelectionDots(faces);
    highlightFaces_->SetZLayer(Graphic3d_ZLayerId_Top);
    context_->Display(highlightFaces_, AIS_Shaded, -1, Standard_False);
  }
  // docs/lanes/uiwin1.md: in a plan a wall is cut open, and only thin lines told which one was selected: its cut filled.
  if (planCutZ_ && !elements.empty()) {
    std::map<doc::ObjectId, int> count;
    for (const ElementRef& e : elements) ++count[e.objectId];
    TopoDS_Compound cut;
    builder.MakeCompound(cut);
    bool any = false;
    for (const auto& [id, n] : count) {
      const auto it = entries_.find(id);
      const auto feet = wallCutCache_.find(id);
      if (it == entries_.end() || feet == wallCutCache_.end() || n < it->second.displayFaces.Extent() + it->second.displayEdges.Extent()) continue;
      for (const TopoDS_Shape& f : feet->second.feet) {
        builder.Add(cut, f);
        any = true;
      }
    }
    if (any) {
      highlightCut_ = new AIS_Shape(cut);
      highlightCut_->SetColor(rgb(0.1, 0.45, 1.0));
      highlightCut_->SetTransparency(0.45);
      highlightCut_->Attributes()->SetFaceBoundaryDraw(Standard_False);
      highlightCut_->Attributes()->SetShadingModel(Graphic3d_TypeOfShadingModel_Unlit);
      highlightCut_->SetZLayer(Graphic3d_ZLayerId_Topmost);  // over the wall's white foot, the studs and the floor
      context_->Display(highlightCut_, AIS_Shaded, -1, Standard_False);
    }
  }
  if (anyEdge) {
    highlightEdges_ = new AIS_Shape(edges);
    drawFinely(highlightEdges_, quality_.linearDeflection);
    highlightEdges_->SetColor(rgb(0.1, 0.35, 0.95));
    highlightEdges_->SetWidth(3.0);
    highlightEdges_->SetZLayer(Graphic3d_ZLayerId_Top);
    context_->Display(highlightEdges_, AIS_WireFrame, -1, Standard_False);
  }
  redraw();
}

void Viewport::setEditContext(const doc::ObjectId& groupId) {
  editContext_ = groupId;
  fullSync_ = true;  // fading inside / outside the context
  syncSoon();
}

void Viewport::syncEditBox() {
  const doc::Document& document = modeler_.document();
  const std::pair<doc::ObjectId, std::uint64_t> key{editContext_, document.sequence()};
  if (key == editBoxKey_) return;
  editBoxKey_ = key;
  if (!editBox_.IsNull()) context_->Remove(editBox_, Standard_False);
  editBox_.Nullify();
  const doc::Object* group = editContext_.empty() ? nullptr : document.find(editContext_);
  if (!group) return;
  // Along the group's own axes, around everything in it, a little apart.
  const gp_Trsf t = document.worldTransform(*group);
  const gp_Ax3 frame(gp_Pnt(0, 0, 0).Transformed(t), gp::DZ().Transformed(t), gp::DX().Transformed(t));
  gp_Trsf toFrame;
  toFrame.SetTransformation(frame);
  Bnd_Box bounds;
  for (const doc::ObjectId& id : document.subtree(editContext_)) {
    const doc::Object* o = document.find(id);
    if (!o || o->shape.IsNull()) continue;
    BRepBndLib::Add(document.worldShape(*o).Moved(TopLoc_Location(toFrame)), bounds);
  }
  if (bounds.IsVoid()) return;
  const double margin = std::max(0.03 * std::sqrt(bounds.SquareExtent()), 10.0);
  bounds.Enlarge(margin);
  double x[2], y[2], z[2];
  bounds.Get(x[0], y[0], z[0], x[1], y[1], z[1]);
  const gp_Trsf fromFrame = toFrame.Inverted();
  auto corner = [&](int i, int j, int k) { return gp_Pnt(x[i], y[j], z[k]).Transformed(fromFrame); };
  TopoDS_Compound edges;
  BRep_Builder b;
  b.MakeCompound(edges);
  for (int u = 0; u < 2; ++u) {
    for (int v = 0; v < 2; ++v) {
      b.Add(edges, straightEdge(corner(0, u, v), corner(1, u, v)));
      b.Add(edges, straightEdge(corner(u, 0, v), corner(u, 1, v)));
      b.Add(edges, straightEdge(corner(u, v, 0), corner(u, v, 1)));
    }
  }
  editBox_ = new AIS_Shape(edges);
  editBox_->SetColor(rgb(0.25, 0.25, 0.25));
  editBox_->Attributes()->SetWireAspect(new Prs3d_LineAspect(rgb(0.25, 0.25, 0.25), Aspect_TOL_DOT, 1.5));
  context_->Display(editBox_, AIS_WireFrame, -1, Standard_False);  // -1: never picked
}

void Viewport::setToolCursor(const QCursor& cursor) {
  toolCursor_ = cursor;
  if (drag_ == Drag::None) setCursor(cursor);
}

void Viewport::clearHover() {
  if (view_.IsNull()) return;
  context_->ClearDetected(Standard_False);
  redraw();
}

// --- transient feedback -----------------------------------------------------------

void Viewport::setPreview(const TopoDS_Shape& shape, bool solid, bool unclipped) {
  if (view_.IsNull()) return;
  if (!preview_.IsNull()) context_->Remove(preview_, Standard_False);
  preview_.Nullify();
  if (!shape.IsNull()) {
    preview_ = new AIS_Shape(shape);
    drawFinely(preview_, quality_.linearDeflection);
    if (unclipped) {
      Handle(Graphic3d_SequenceOfHClipPlane) planes = new Graphic3d_SequenceOfHClipPlane;
      planes->SetOverrideGlobal(true);
      preview_->SetClipPlanes(planes);
      preview_->SetPolygonOffsets(Aspect_POM_Fill, -1.0f, -2.0f);
      preview_->Attributes()->SetFaceBoundaryDraw(true);
    } else if (planCutZ_ && !wallCutPlanes_.IsNull()) {
      preview_->SetClipPlanes(wallCutPlanes_);  // docs/lanes/uiwin2.md: cut open as the walls are (its cut was filled black)
    }
    if (solid) {
      preview_->SetColor(rgb(0.55, 0.7, 0.95));
      preview_->SetTransparency(0.45);
      context_->Display(preview_, AIS_Shaded, -1, Standard_False);
    } else {
      preview_->SetColor(Quantity_NOC_BLACK);
      preview_->SetWidth(2.0);
      context_->Display(preview_, AIS_WireFrame, -1, Standard_False);
    }
  }
  redraw();
}

void Viewport::clearPreview() { setPreview(TopoDS_Shape()); }

void Viewport::setOpeningSymbolHidden(const std::string& openingId) {
  if (openingId == hiddenOpeningSymbol_) return;
  hiddenOpeningSymbol_ = openingId;
  syncOpeningSymbols();
  if (!view_.IsNull()) update();
}

void Viewport::setRoadHeightPlane(const TopoDS_Shape& shape) { setHeightStudy(shape, {}, HeightStudyKind::Road); }

void Viewport::setBoundaryHeightSurface(const TopoDS_Shape& shape, const TopoDS_Shape& boundaryLines, bool north) {
  setHeightStudy(shape, boundaryLines, north ? HeightStudyKind::North : HeightStudyKind::Neighbor);
}

void Viewport::setHeightDistrictSurface(const TopoDS_Shape& slant, const TopoDS_Shape& cap,
                                        const TopoDS_Shape& unconfirmed) {
  setHeightStudy(slant, unconfirmed, HeightStudyKind::District, cap);
}

QColor Viewport::combinedHeightColor(std::size_t index) {
  static const std::array<QRgb, 5> colors{0xff387bc8, 0xff9754ca, 0xff189873, 0xffc3558b, 0xffdb7925};
  return QColor::fromRgb(colors.at(index));
}

void Viewport::setCombinedHeightSurface(const doc::HeightLimitPreview& preview) {
  if (view_.IsNull()) return;
  setRoadHeightPlane({});
  const auto add = [&](const TopoDS_Shape& shape) {
    const auto color = combinedHeightColor(combinedHeightOverlays_.size());
    Handle(AIS_Shape) overlay;
    if (!shape.IsNull()) {
      overlay = new AIS_Shape(display::makeDisplayCopy(shape));
      overlay->SetColor(Quantity_Color(color.redF(), color.greenF(), color.blueF(), Quantity_TOC_sRGB));
      overlay->SetTransparency(0.39);
      overlay->Attributes()->SetFaceBoundaryDraw(false);
      context_->Display(overlay, AIS_Shaded, -1, Standard_False);
      context_->Deactivate(overlay);
    }
    combinedHeightOverlays_.push_back(overlay);
  };
  for (const auto& surface : preview.surfaces) add(surface);
  add(preview.unconfirmed);
  // docs/lanes/height2.md: the zones of 令132条 on the site, in the colours of the zones' picture.
  for (std::size_t i = 0; i < preview.roadZones.size(); ++i) {
    const auto c = doc::roadZoneColor(i);
    Handle(AIS_Shape) zone = new AIS_Shape(display::makeDisplayCopy(preview.roadZones[i]));
    zone->SetColor(Quantity_Color(c[0] / 255.0, c[1] / 255.0, c[2] / 255.0, Quantity_TOC_sRGB));
    zone->SetTransparency(0.45);
    context_->Display(zone, AIS_Shaded, -1, Standard_False);
    context_->Deactivate(zone);
    combinedHeightOverlays_.push_back(zone);
  }
  if (std::none_of(combinedHeightOverlays_.begin(), combinedHeightOverlays_.end(),
                   [](const auto& handle) { return !handle.IsNull(); })) combinedHeightOverlays_.clear();
  roadHeightPlaneSequence_ = modeler_.document().sequence();
  emit roadHeightPlaneChanged(combinedHeightVisible());
  redraw();
}

void Viewport::setHeightStudy(const TopoDS_Shape& shape, const TopoDS_Shape& lines, HeightStudyKind kind,
                              const TopoDS_Shape& cap) {
  if (view_.IsNull()) return;
  for (const auto& overlay : combinedHeightOverlays_)
    if (!overlay.IsNull()) context_->Remove(overlay, Standard_False);
  combinedHeightOverlays_.clear();
  for (auto* overlay : {&roadHeightPlane_, &neighborHeightEdges_, &heightDistrictCap_}) {
    if (!overlay->IsNull()) context_->Remove(*overlay, Standard_False);
    overlay->Nullify();
  }
  const bool district = kind == HeightStudyKind::District;
  const bool north = kind == HeightStudyKind::North;
  const auto addFace = [&](const TopoDS_Shape& face, const Quantity_Color& color, bool outline, auto& overlay) {
    if (face.IsNull()) return;
    overlay = new AIS_Shape(display::makeDisplayCopy(face));
    overlay->SetColor(color);
    overlay->SetTransparency(district ? 0.56 : 0.65);
    overlay->Attributes()->SetFaceBoundaryDraw(outline);
    if (district)
      overlay->Attributes()->SetFaceBoundaryAspect(new Prs3d_LineAspect(color, Aspect_TOL_SOLID, 1.6));
    context_->Display(overlay, AIS_Shaded, -1, Standard_False);
    context_->Deactivate(overlay);
  };
  const auto slantColor = north || district ? rgb(0.02, 0.60, 0.49)
      : kind == HeightStudyKind::Neighbor ? rgb(0.51, 0.23, 0.78) : rgb(0.10, 0.53, 0.86);
  addFace(shape, slantColor, north || district || lines.IsNull(), roadHeightPlane_);
  addFace(cap, rgb(0.24, 0.46, 0.88), true, heightDistrictCap_);
  if (!lines.IsNull()) {
    neighborHeightEdges_ = new AIS_Shape(display::makeDisplayCopy(lines));
    const auto lineColor = district ? rgb(0.87, 0.42, 0.07)
        : north ? rgb(0.01, 0.43, 0.35) : rgb(0.47, 0.18, 0.73);
    neighborHeightEdges_->SetColor(lineColor);
    neighborHeightEdges_->SetWidth(district ? 3.0 : 4.0);
    if (!district) neighborHeightEdges_->SetZLayer(Graphic3d_ZLayerId_Topmost);
    context_->Display(neighborHeightEdges_, AIS_WireFrame, -1, Standard_False);
    context_->Deactivate(neighborHeightEdges_);
  }
  const bool visible = !shape.IsNull() || !lines.IsNull() || !cap.IsNull();
  heightDistrictVisible_ = district && visible;
  roadHeightPlaneSequence_ = modeler_.document().sequence();
  emit roadHeightPlaneChanged(visible);
  redraw();
}

void Viewport::setInspectionMarker(const TopoDS_Shape& shape) {
  if (view_.IsNull()) return;
  if (!inspectionMarker_.IsNull()) context_->Remove(inspectionMarker_, false);
  inspectionMarker_.Nullify();
  if (!shape.IsNull()) {
    inspectionMarker_ = new AIS_Shape(shape);
    inspectionMarker_->SetColor(rgb(1.0, .42, .08));
    inspectionMarker_->SetWidth(6.0);
    inspectionMarker_->SetZLayer(Graphic3d_ZLayerId_Topmost);
    context_->Display(inspectionMarker_, AIS_WireFrame, -1, false);
    context_->Deactivate(inspectionMarker_);
  }
  redraw();
}

void Viewport::setRoleShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes) {
  if (view_.IsNull()) return;
  for (const Handle(AIS_Shape)& r : roles_) context_->Remove(r, Standard_False);
  roles_.clear();
  for (const auto& [shape, color] : shapes) {
    if (shape.IsNull()) continue;
    Handle(AIS_Shape) r = new AIS_Shape(shape);
    r->SetColor(color);
    r->SetWidth(4.0);
    r->SetZLayer(Graphic3d_ZLayerId_Topmost);
    const bool face = TopExp_Explorer(shape, TopAbs_FACE).More();
    if (face) r->SetTransparency(0.5);
    context_->Display(r, face ? AIS_Shaded : AIS_WireFrame, -1, Standard_False);
    context_->Deactivate(r);
    roles_.push_back(r);
  }
  redraw();
}

void Viewport::setFireSpreadShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes) {
  setFireReviewShapes(shapes, fireSpread_);
}

void Viewport::setFireCompartmentShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes) {
  setFireReviewShapes(shapes, fireCompartments_);
}

void Viewport::setFireReviewShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes,
                                   std::vector<Handle(AIS_Shape)>& display) {
  if (view_.IsNull()) return;
  for (const auto& existing : display) context_->Remove(existing, false);
  display.clear();
  for (const auto& [shape, color] : shapes) {
    if (shape.IsNull()) continue;
    Handle(AIS_Shape) item = new AIS_Shape(shape);
    item->SetColor(color);
    item->SetWidth(3.0);
    const bool band = TopExp_Explorer(shape, TopAbs_FACE).More();
    if (band) item->SetTransparency(0.82);
    else item->SetZLayer(Graphic3d_ZLayerId_Topmost);
    context_->Display(item, band ? AIS_Shaded : AIS_WireFrame, -1, false);
    context_->Deactivate(item);
    display.push_back(item);
  }
  redraw();
}

void Viewport::setDiagnosticShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes, const std::vector<DiagnosticLine>& lines) {
  if (view_.IsNull()) return;
  for (const Handle(AIS_Shape)& d : diagnostics_) context_->Remove(d, Standard_False);
  diagnostics_.clear();
  std::size_t at = 0;
  for (const auto& [shape, color] : shapes) {
    const DiagnosticLine line = at < lines.size() ? lines[at] : DiagnosticLine::Plain;
    ++at;
    if (shape.IsNull()) continue;
    Handle(AIS_Shape) d = new AIS_Shape(shape);
    d->SetColor(color);
    d->SetWidth(5.0);
    d->SetZLayer(Graphic3d_ZLayerId_Topmost);
    const bool face = TopExp_Explorer(shape, TopAbs_FACE).More();
    if (face) d->SetTransparency(line == DiagnosticLine::Strong ? 0.15 : 0.55);
    if (face && line != DiagnosticLine::Plain) {  // (the transparency makes its own drawer first)
      d->Attributes()->SetFaceBoundaryDraw(Standard_True);
      d->Attributes()->SetFaceBoundaryAspect(new Prs3d_LineAspect(color, line == DiagnosticLine::Dashed ? Aspect_TOL_DASH : Aspect_TOL_SOLID,
                                                                  line == DiagnosticLine::Strong ? 6.0 : line == DiagnosticLine::Thick ? 4.0 : line == DiagnosticLine::Dashed ? 2.0 : 1.0));
    }
    context_->Display(d, face ? AIS_Shaded : AIS_WireFrame, -1, Standard_False);
    context_->Deactivate(d);
    diagnostics_.push_back(d);
  }
  redraw();
}

void Viewport::setDiagnosticLabels(const std::vector<DiagnosticLabel>& labels) {
  if (view_.IsNull()) return;
  for (const Handle(AIS_TextLabel)& l : diagnosticLabels_) context_->Remove(l, Standard_False);
  diagnosticLabels_.clear();
  diagnosticLabelTexts_.clear();
  for (const DiagnosticLabel& l : labels) {
    const Handle(AIS_TextLabel) text = viewLabel(l.text.toStdString());
    text->SetPosition(l.at);
    text->SetHeight(l.strong ? 22 : 14);
    text->SetColor(Quantity_Color(1.0, 1.0, 1.0, Quantity_TOC_RGB));
    text->SetDisplayType(Aspect_TODT_SUBTITLE);  // white on a plate of the result's colour: read over any model
    text->SetColorSubTitle(l.colour);
    text->SetHJustification(Graphic3d_HTA_CENTER);
    text->SetVJustification(Graphic3d_VTA_BOTTOM);
    text->SetZLayer(diagnosticLabelLayer_);
    context_->Display(text, 0, -1, Standard_False);
    context_->Deactivate(text);
    diagnosticLabels_.push_back(text);
    diagnosticLabelTexts_.push_back(l.text);
  }
  redraw();
}

void Viewport::setOverlayShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes) {
  if (view_.IsNull()) return;
  for (const Handle(AIS_Shape)& d : overlay_) context_->Remove(d, Standard_False);
  overlay_.clear();
  for (const auto& [shape, color] : shapes) {
    if (shape.IsNull()) continue;
    const bool face = TopExp_Explorer(shape, TopAbs_FACE).More();
    Handle(AIS_Shape) d = new AIS_Shape(shape);
    d->SetColor(color);
    d->SetWidth(face ? 1.0 : 6.0);
    d->SetZLayer(Graphic3d_ZLayerId_Topmost);
    if (face) d->SetTransparency(0.45);
    context_->Display(d, face ? AIS_Shaded : AIS_WireFrame, -1, Standard_False);
    context_->Deactivate(d);
    overlay_.push_back(d);
    if (face) {  // its edges in a darker tone of its colour: a white (余裕あり) one shows on a white model too
      Handle(AIS_Shape) e = new AIS_Shape(shape);
      e->SetColor(Quantity_Color(color.Red() * 0.55, color.Green() * 0.55, color.Blue() * 0.55, Quantity_TOC_RGB));
      e->SetWidth(2.0);
      e->SetZLayer(Graphic3d_ZLayerId_Topmost);
      context_->Display(e, AIS_WireFrame, -1, Standard_False);
      context_->Deactivate(e);
      overlay_.push_back(e);
    }
  }
  redraw();
}

void Viewport::setMarks(const std::string& name, const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes) {
  if (view_.IsNull()) return;
  auto& mine = marks_[name];
  if (mine.empty() && shapes.empty()) return;
  for (const Handle(AIS_Shape)& d : mine) context_->Remove(d, Standard_False);
  mine.clear();
  for (const auto& [shape, color] : shapes) {
    if (shape.IsNull()) continue;
    const bool face = TopExp_Explorer(shape, TopAbs_FACE).More();
    for (const bool lines : {false, true}) {
      if (!lines && !face) continue;
      Handle(AIS_Shape) d = new AIS_Shape(shape);
      d->SetColor(color);
      d->SetWidth(face ? (planCutZ_ ? 1.6 : 2.4) : 3.0);
      // In 3D only the lines show through what stands before them: filled too, a wall at the back hung before the roof.
      if (lines || planCutZ_) d->SetZLayer(Graphic3d_ZLayerId_Topmost);
      if (!lines) {
        d->SetTransparency(0.35);
        d->Attributes()->SetFaceBoundaryDraw(Standard_False);
      }
      if (planCutZ_ && !wallCutPlanes_.IsNull()) d->SetClipPlanes(wallCutPlanes_);
      context_->Display(d, lines ? AIS_WireFrame : AIS_Shaded, -1, Standard_False);
      context_->Deactivate(d);
      mine.push_back(d);
    }
  }
  redraw();
}

std::size_t Viewport::markCount(const std::string& name) const {
  const auto it = marks_.find(name);
  return it == marks_.end() ? 0 : it->second.size();
}

void Viewport::setWallColors(bool on) {
  if (wallColors_ == on) return;
  wallColors_ = on;
  syncWallOutlines();
  redraw();
}

void Viewport::setBearingFaces(std::vector<BearingFace> faces) {
  if (faces.empty() && bearingFaces_.empty()) return;
  bearingFaces_ = std::move(faces);
  if (!planCutZ_ || !wallColors_) return;
  syncWallOutlines();
  redraw();
}

void Viewport::setSelectedRoomArea(const TopoDS_Shape& area) {
  if (view_.IsNull()) return;
  for (const Handle(AIS_Shape)& d : selectedRoom_) context_->Remove(d, Standard_False);
  selectedRoom_.clear();
  if (!area.IsNull()) {
    const Quantity_Color blue(0.16, 0.50, 0.95, Quantity_TOC_RGB);  // the selection's colour
    Handle(AIS_Shape) fill = new AIS_Shape(area);
    fill->SetColor(blue);
    fill->SetTransparency(0.72);
    fill->SetZLayer(Graphic3d_ZLayerId_Topmost);
    context_->Display(fill, AIS_Shaded, -1, Standard_False);
    context_->Deactivate(fill);
    selectedRoom_.push_back(fill);
    Handle(AIS_Shape) line = new AIS_Shape(area);
    line->SetColor(blue);
    line->SetWidth(3.0);
    line->SetZLayer(Graphic3d_ZLayerId_Topmost);
    context_->Display(line, AIS_WireFrame, -1, Standard_False);
    context_->Deactivate(line);
    selectedRoom_.push_back(line);
  }
  redraw();
}

void Viewport::setCheckHighlight(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes) {
  if (view_.IsNull()) return;
  for (const Handle(AIS_Shape)& d : checkHighlight_) context_->Remove(d, Standard_False);
  checkHighlight_.clear();
  // Lane uifix3: seen through what hides it, the part a section cuts away too (例題 H opens cut at B-B: the room named lay in the
  // part cut off, and nothing was lit).
  Handle(Graphic3d_SequenceOfHClipPlane) uncut;
  if (!section_.IsNull()) {
    uncut = new Graphic3d_SequenceOfHClipPlane();
    uncut->SetOverrideGlobal(Standard_True);
  }
  for (const auto& [shape, color] : shapes) {
    if (shape.IsNull()) continue;
    const bool solid = TopExp_Explorer(shape, TopAbs_FACE).More();
    Handle(AIS_Shape) d = new AIS_Shape(shape);
    d->SetColor(color);
    d->SetWidth(4.0);
    d->SetZLayer(Graphic3d_ZLayerId_Topmost);
    if (solid) d->SetTransparency(0.35);
    if (!uncut.IsNull()) d->SetClipPlanes(uncut);
    context_->Display(d, solid ? AIS_Shaded : AIS_WireFrame, -1, Standard_False);
    context_->Deactivate(d);
    checkHighlight_.push_back(d);
    if (solid) {  // and its edges, thick, so a thin member shows from far
      Handle(AIS_Shape) e = new AIS_Shape(shape);
      e->SetColor(color);
      e->SetWidth(4.0);
      e->SetZLayer(Graphic3d_ZLayerId_Topmost);
      if (!uncut.IsNull()) e->SetClipPlanes(uncut);
      context_->Display(e, AIS_WireFrame, -1, Standard_False);
      context_->Deactivate(e);
      checkHighlight_.push_back(e);
    }
  }
  redraw();
}

void Viewport::setGhost(const std::vector<doc::ObjectId>& ids, const gp_Trsf& delta, const TopoDS_Shape& also) {
  const bool scaled = std::abs(delta.ScaleFactor() - 1.0) > 1e-12;
  TopoDS_Compound compound;
  BRep_Builder builder;
  builder.MakeCompound(compound);
  bool any = false;
  for (const auto& [id, entry] : entries_) {
    bool wanted = false;
    for (const doc::ObjectId& root : ids) {
      wanted |= root == id || modeler_.document().isAncestor(root, id);
    }
    if (!wanted) continue;
    // Shapes cannot carry a scaled location: scaling ghosts (scale tool)
    // are moved as a whole by the presentation's transformation instead.
    builder.Add(compound, scaled ? entry.displayShape.Moved(TopLoc_Location(entry.shown))
                                 : entry.displayShape.Moved(TopLoc_Location(delta * entry.shown)));
    any = true;
  }
  if (!also.IsNull() && !scaled) {
    builder.Add(compound, also);
    any = true;
  }
  setPreview(any ? TopoDS_Shape(compound) : TopoDS_Shape(), true);
  if (scaled && !preview_.IsNull()) {
    context_->SetLocation(preview_, TopLoc_Location(delta));
    redraw();
  }
}

void Viewport::showSnap(const snap::SnapResult& result, std::optional<gp_Pnt> anchor, const QString& label) {
  shownSnap_ = result;
  if (view_.IsNull()) return;
  if (!snapMarker_.IsNull()) context_->Remove(snapMarker_, Standard_False);
  if (!inferenceLine_.IsNull()) context_->Remove(inferenceLine_, Standard_False);
  if (!referenceLine_.IsNull()) context_->Remove(referenceLine_, Standard_False);
  snapMarker_.Nullify();
  inferenceLine_.Nullify();
  referenceLine_.Nullify();
  if (result.valid()) {
    const Quantity_Color color = snapColor(result.kind);
    snapMarker_ = new AIS_Shape(BRepBuilderAPI_MakeVertex(result.point).Vertex());
    const bool strong = result.kind != snap::SnapKind::WorkPlane &&
                        result.kind != snap::SnapKind::OnFace;
    // Lane snaps: each new kind its own mark (AutoCAD-like): centre ⊕, crossings ×, extension ○, foot ⊗, tangent ◎.
    Aspect_TypeOfMarker mark = strong ? Aspect_TOM_O_POINT : Aspect_TOM_PLUS;
    switch (result.kind) {
      case snap::SnapKind::Center: mark = Aspect_TOM_O_PLUS; break;
      case snap::SnapKind::Intersection:
      case snap::SnapKind::ApparentIntersection: mark = Aspect_TOM_X; break;
      case snap::SnapKind::Extension: mark = Aspect_TOM_O; break;
      case snap::SnapKind::PerpendicularFoot: mark = Aspect_TOM_O_X; break;
      case snap::SnapKind::Tangent: mark = Aspect_TOM_RING1; break;
      default: break;
    }
    snapMarker_->Attributes()->SetPointAspect(new Prs3d_PointAspect(mark, color, 2.5));
    snapMarker_->SetZLayer(Graphic3d_ZLayerId_Topmost);
    context_->Display(snapMarker_, AIS_WireFrame, -1, Standard_False);

    if (anchor && result.axis && anchor->Distance(result.point) > 1e-6) {
      inferenceLine_ = new AIS_Shape(straightEdge(*anchor, result.point));
      inferenceLine_->Attributes()->SetWireAspect(
          new Prs3d_LineAspect(color, Aspect_TOL_DASH, 2.0));
      inferenceLine_->SetZLayer(Graphic3d_ZLayerId_Topmost);
      context_->Display(inferenceLine_, AIS_WireFrame, -1, Standard_False);
    }
    // "From point" inference: dotted line back to the tracked point.
    if (result.referencePoint && result.referencePoint->Distance(result.point) > 1e-6) {
      referenceLine_ =
          new AIS_Shape(straightEdge(*result.referencePoint, result.point));
      referenceLine_->Attributes()->SetWireAspect(
          new Prs3d_LineAspect(color, Aspect_TOL_DOT, 1.5));
      referenceLine_->SetZLayer(Graphic3d_ZLayerId_Topmost);
      context_->Display(referenceLine_, AIS_WireFrame, -1, Standard_False);
    }
  }
  // The label: the name of this very result, next to the cursor.
  snapTipText_ = !result.valid() ? QString() : !label.isEmpty() ? label : snapLabel(result.kind);
  snapTipFrom_.reset();
  if (anchor) snapTipFrom_ = toWidget(*anchor);
  if (!snapTipText_.isEmpty()) snapTipPoint_ = result.point;
  placeTip();
  redraw();
}

void Viewport::setTipValue(const QString& value) {
  if (value == tipValue_ && (value.isEmpty() || (snapTip_ && snapTip_->isVisible()))) return;
  tipValue_ = value;
  placeTip();
}

// The label by the cursor: the snap's name, the size being drawn, or both.
void Viewport::placeTip() {
  const bool named = !snapTipText_.isEmpty();
  const QString text = named && !tipValue_.isEmpty() ? snapTipText_ + QStringLiteral("  ") + tipValue_
                       : named                       ? snapTipText_
                                                     : tipValue_;
  if (text.isEmpty()) {
    hideSnapTip();
  } else {
    if (!snapTip_) {
      // A tooltip window: above the OpenGL view on every platform, drawn by
      // Qt (fonts, DPI), never takes the mouse, the focus or the picking.
      snapTip_ = new QLabel(this, Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowTransparentForInput |
                                      Qt::WindowDoesNotAcceptFocus);
      snapTip_->setAttribute(Qt::WA_TransparentForMouseEvents);
      snapTip_->setAttribute(Qt::WA_ShowWithoutActivating);
      snapTip_->setStyleSheet(QStringLiteral(
          "QLabel { background: #fffbe6; color: #202020; border: 1px solid #a89f7a; padding: 1px 5px; }"));
      // Not left floating over other applications.
      connect(qApp, &QGuiApplication::applicationStateChanged, snapTip_, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive) hideSnapTip();
      });
    }
    if (snapTip_->text() != text) {
      snapTip_->setText(text);
      snapTip_->adjustSize();
    }
    const QPoint marker = named ? toWidget(snapTipPoint_) : snapCursor_;
    snapTipRect_ = placeSnapTip(snapTip_->size(), marker, snapTipFrom_);
    snapTip_->move(mapToGlobal(snapTipRect_.topLeft()));
    if (!snapTip_->isVisible() && isVisible()) snapTip_->show();
  }
}

void Viewport::hideSnap() { showSnap(snap::SnapResult{}, std::nullopt); }

void Viewport::showGrips(const std::vector<gp_Pnt>& grips, int hot, const gp_Ax3& frame,
                         const TopoDS_Shape& outline) {
  if (view_.IsNull()) return;
  for (const Handle(AIS_Shape)& g : grips_) context_->Remove(g, Standard_False);
  grips_.clear();
  if (!gripOutline_.IsNull()) context_->Remove(gripOutline_, Standard_False);
  gripOutline_.Nullify();
  if (!outline.IsNull()) {
    gripOutline_ = new AIS_Shape(outline);
    gripOutline_->SetColor(rgb(0.95, 0.85, 0.05));
    gripOutline_->SetWidth(2.0);
    gripOutline_->SetZLayer(Graphic3d_ZLayerId_Topmost);
    context_->Display(gripOutline_, AIS_WireFrame, -1, Standard_False);
  }
  if (!grips.empty()) {
    // One cube around the origin, in pixels: zoom persistence keeps its
    // size on screen and places it at each grip.
    const double side = 9.0 * devicePixelRatioF();
    const gp_XYZ half = (frame.XDirection().XYZ() + frame.YDirection().XYZ() + frame.Direction().XYZ()) * (side / 2);
    const TopoDS_Shape cube =
        BRepPrimAPI_MakeBox(gp_Ax2(gp_Pnt(half.Reversed()), frame.Direction(), frame.XDirection()), side, side, side).Shape();
    for (std::size_t i = 0; i < grips.size(); ++i) {
      Handle(AIS_Shape) g = new AIS_Shape(cube);
      g->SetColor(static_cast<int>(i) == hot ? rgb(0.9, 0.15, 0.1) : rgb(0.2, 0.85, 0.2));
      g->Attributes()->SetFaceBoundaryDraw(Standard_True);
      g->Attributes()->SetFaceBoundaryAspect(new Prs3d_LineAspect(Quantity_NOC_BLACK, Aspect_TOL_SOLID, 1.0));
      g->SetTransformPersistence(new Graphic3d_TransformPers(Graphic3d_TMF_ZoomPers, grips[i]));
      g->SetZLayer(Graphic3d_ZLayerId_Topmost);
      context_->Display(g, AIS_Shaded, -1, Standard_False);  // -1: never picked
      grips_.push_back(g);
    }
  }
  redraw();
}

void Viewport::hideSnapTip() {
  if (snapTip_) snapTip_->hide();
  snapTipText_.clear();
  snapTipRect_ = QRect();
}

// Beside the cursor, away from the line being drawn, covering neither the
// cursor nor the snapped point nor that line, inside the view.
QRect Viewport::placeSnapTip(const QSize& size, const QPoint& marker, std::optional<QPoint> anchor) const {
  const QPoint c = snapCursor_;
  const QPixmap image = cursor().pixmap();
  const QSize cursorSize = image.isNull() ? QSize(24, 24)
      : QSize(qCeil(image.width() / image.devicePixelRatioF()), qCeil(image.height() / image.devicePixelRatioF()));
  const QRect cursorBounds(c - cursor().hotSpot(), cursorSize);
  const int right = cursorBounds.right() + 8, left = cursorBounds.left() - size.width() - 8;
  const int bottom = cursorBounds.bottom() + 6, top = cursorBounds.top() - size.height() - 6;
  std::vector<QRect> candidates = {
      QRect(QPoint(right, bottom), size), QRect(QPoint(right, top), size),
      QRect(QPoint(left, bottom), size), QRect(QPoint(left, top), size)};
  // Facing away from where the line comes from first.
  if (anchor) {
    const QPointF back(anchor->x() - marker.x(), anchor->y() - marker.y());
    std::stable_sort(candidates.begin(), candidates.end(), [&](const QRect& a, const QRect& b) {
      const QPointF da = QPointF(a.center()) - QPointF(c), db = QPointF(b.center()) - QPointF(c);
      return da.x() * back.x() + da.y() * back.y() < db.x() * back.x() + db.y() * back.y();
    });
  }
  auto blocks = [&](const QRect& r) {
    const QRect around = r.adjusted(-4, -4, 4, 4);
    if (around.intersects(cursorBounds) || around.contains(marker)) return true;
    if (anchor) {
      for (int i = 0; i <= 32; ++i) {
        const double t = i / 32.0;
        const QPoint p(static_cast<int>(std::lround(anchor->x() + t * (marker.x() - anchor->x()))),
                       static_cast<int>(std::lround(anchor->y() + t * (marker.y() - anchor->y()))));
        if (r.contains(p)) return true;
      }
    }
    return false;
  };
  for (const QRect& r : candidates) {
    if (rect().contains(r) && !blocks(r)) return r;
  }
  for (const QRect& r : candidates) {
    if (rect().contains(r)) return r;
  }
  // A view smaller than usual: kept inside it.
  QRect r = candidates.front();
  r.moveLeft(std::clamp(r.left(), 0, std::max(0, width() - size.width())));
  r.moveTop(std::clamp(r.top(), 0, std::max(0, height() - size.height())));
  return r;
}

void Viewport::leaveEvent(QEvent* event) {
  hideSnapTip();
  redraw();
  QWidget::leaveEvent(event);
}

bool Viewport::dumpImage(const QString& path, bool allLabels) {
  if (view_.IsNull()) return false;
  // Lane uifix3: a picture written out keeps every name.
  const QScopedValueRollback<bool> all(allPlanLabels_, allPlanLabels_ || allLabels);
  if (allLabels) redraw();  // and the screen its own again
  if (interactiveRendering()) restoreRenderingQuality();
  renderNow();
  return view_->Dump(path.toUtf8().constData()) == Standard_True;
}

void Viewport::redraw() {
  // Several changes in one event (sync, selection, highlight, snap marker)
  // become one frame: the view is rendered when Qt paints.
  update();
}

void Viewport::beginInteractiveRendering() {
  if (view_.IsNull()) return;
  // Keep exact geometry; only multisampling changes during mouse interaction.
  view_->ChangeRenderingParams().NbMsaaSamples = 0;
  view_->ChangeRenderingParams().IsAntialiasingEnabled = Standard_False;
  interactionQualityTimer_.start();
}

void Viewport::restoreRenderingQuality() {
  interactionQualityTimer_.stop();
  if (view_.IsNull()) return;
  view_->ChangeRenderingParams().NbMsaaSamples = 4;
  view_->ChangeRenderingParams().IsAntialiasingEnabled = Standard_True;
  view_->Invalidate();
  redraw();
}

void Viewport::renderNow() {
  if (view_.IsNull()) return;
  QElapsedTimer drawing;
  drawing.start();
  fitPickTolerance();
  // OCCT talks to the window system through its own connection, which can
  // see Qt's geometry changes late (e.g. right after show) without another
  // resize event following. Compare with the real native size on each redraw.
  view_->Window()->DoResize();
  Standard_Integer w = 0, h = 0;
  view_->Window()->Size(w, h);
  if (QSize(w, h) != glSize_) {
    glSize_ = QSize(w, h);
    view_->MustBeResized();
  }
  updateSkyAndGround();
  layoutPlanLabels();
  view_->Redraw();
  ++drawn_.times;
  drawn_.ms += static_cast<double>(drawing.nsecsElapsed()) / 1e6;
}

void Viewport::updateSkyAndGround() {
  const int columns = std::max(glSize_.width(), 2);
  const int rows = std::max(glSize_.height(), 2);
  const Handle(Graphic3d_Camera)& camera = view_->Camera();
  // The horizon is where horizontal planes vanish: a point far away in the
  // looking direction, levelled. Above the screen when looking down in a
  // parallel view (all ground), below it when looking up (all sky).
  const gp_Dir d = camera->Direction();
  const gp_Vec level(d.X(), d.Y(), 0.0);
  double fromTop;  // horizon position, 0 = top edge, 1 = bottom edge
  if (level.Magnitude() < 1e-9) {
    fromTop = d.Z() < 0 ? -1.0 : 2.0;
  } else if (camera->IsOrthographic() && std::abs(d.Z()) < 1e-9) {
    // A parallel elevation (front, side): the ground line is the ground's
    // own height, z = 0, as drawn in an elevation.
    const gp_Pnt c = camera->Center();
    const double y = camera->Project(gp_Pnt(c.X(), c.Y(), 0.0)).Y();
    fromTop = std::isfinite(y) ? (1.0 - y) / 2.0 : 0.5;
  } else {
    const gp_Pnt distant = camera->Eye().Translated(level.Normalized() * (1e6 * std::max(camera->Distance(), 1.0)));
    const double y = camera->Project(distant).Y();  // normalised device coordinates, +1 = top
    fromTop = std::isfinite(y) ? (1.0 - y) / 2.0 : (d.Z() < 0 ? -1.0 : 2.0);
  }
  const int horizon = static_cast<int>(std::lround(std::clamp(fromTop, -1.0, 2.0) * rows));
  const bool under = camera->Eye().Z() < 0;
  // Dock resizing can change only the width. The screen-space backdrop
  // must cover that new width even when its horizon and height are unchanged.
  if (columns == backdropWidth_ && horizon == horizonRow_ && rows == backgroundRows_
      && under == underGround_ && !backdrop_.IsNull()) return;
  horizonRow_ = horizon;
  backdropWidth_ = columns;
  backgroundRows_ = rows;
  underGround_ = under;
  if (!backdrop_.IsNull()) context_->Remove(backdrop_, Standard_False);
  backdrop_ = new Backdrop(backdropWidth_, rows, horizon, under);
  backdrop_->SetZLayer(Graphic3d_ZLayerId_BotOSD);
  backdrop_->SetInfiniteState(true);  // not part of "fit all"
  backdrop_->SetTransformPersistence(new Graphic3d_TransformPers(Graphic3d_TMF_2d, Aspect_TOTP_LEFT_LOWER));
  context_->Display(backdrop_, 0, -1, Standard_False);
}

// --- camera --------------------------------------------------------------------

void Viewport::orbit(const QPoint& delta) {
  // Turntable orbit around orbitPivot_ keeping world Z up. Eye and centre
  // are rotated together so the pivot stays fixed on screen.
  const Handle(Graphic3d_Camera)& camera = view_->Camera();
  gp_Pnt eye = camera->Eye();
  gp_Pnt center = camera->Center();
  gp_Dir up = camera->Up();
  const double k = 0.006;

  gp_Trsf yaw;
  yaw.SetRotation(gp_Ax1(orbitPivot_, gp::DZ()), -delta.x() * k);
  eye.Transform(yaw);
  center.Transform(yaw);
  up.Transform(yaw);

  const gp_Vec forward(eye, center);
  const gp_Vec right = forward.Crossed(gp_Vec(up));
  if (right.Magnitude() > 1e-9) {
    gp_Trsf pitch;
    pitch.SetRotation(gp_Ax1(orbitPivot_, gp_Dir(right)), -delta.y() * k);
    const gp_Pnt pitchedEye = eye.Transformed(pitch);
    const gp_Pnt pitchedCenter = center.Transformed(pitch);
    const double elevation = gp_Vec(pitchedCenter, pitchedEye).Angle(gp_Vec(gp::DZ()));
    if (elevation > 0.01 && elevation < M_PI - 0.01) {
      eye = pitchedEye;
      center = pitchedCenter;
      up.Transform(pitch);
    }
  }
  camera->SetEyeAndCenter(eye, center);
  camera->SetUp(up);
  view_->Invalidate();
}

void Viewport::setStandardView(StandardView v) {
  if (view_.IsNull()) return;
  if (lockedView_ && v == StandardView::Iso) {
    unlockView();
    return;
  }
  if (lockedView_ && *lockedView_ != v) {
    lockedView_ = v;
    viewLockSwitched();
    emit viewLockChanged();
  }
  switch (v) {
    case StandardView::Iso: view_->SetProj(V3d_XposYnegZpos); break;
    case StandardView::Top: view_->SetProj(V3d_Zpos); break;
    case StandardView::Front: view_->SetProj(V3d_Yneg); break;
    case StandardView::Right: view_->SetProj(V3d_Xpos); break;
    case StandardView::Back: view_->SetProj(V3d_Ypos); break;
    case StandardView::Left: view_->SetProj(V3d_Xneg); break;
  }
  fitAll();
}

namespace {
// Of a storey below the floor at `floor`: has faces, starts more than `depth` under the floor
// and does not rise above it.
bool storeyBelow(const doc::Document& document, const doc::Object& o, double floor, double depth) {
  const doc::ObjectKind kind = o.kind();
  // Lane blankwalk5: a room of a storey below: its name was left out, its 「＋」 stayed among this storey's rooms.
  if (kind == doc::ObjectKind::Annotation) {
    const auto what = o.attributes.find("kind");
    const auto* note = std::get_if<doc::TextNote>(&o.recipe.base);
    return note && what != o.attributes.end() && what->second == "room" &&
           note->position.Transformed(document.worldTransform(o)).Z() < floor - depth;
  }
  if (kind != doc::ObjectKind::Solid && kind != doc::ObjectKind::Shell && kind != doc::ObjectKind::Face &&
      kind != doc::ObjectKind::Instance)
    return false;
  const Bnd_Box box = document.worldBounds(o);
  if (box.IsVoid()) return false;
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  const double gap = box.GetGap();
  return z1 - gap <= floor + 1.0 && z0 + gap < floor - depth;
}
}  // namespace

void Viewport::setPlanCut(std::optional<double> z) {
  // The storeys below are left out only in a plan cut: without one, everything shows.
  if (z && std::isfinite(*z)) applyPlan(z, planFloorZ_, planFloorDepth_);
  else applyPlan(std::nullopt, std::nullopt, planFloorZ_ ? 400.0 : planFloorDepth_);
}

void Viewport::setPlan(std::optional<double> cut, std::optional<double> floor, double depth) {
  if (!cut || !std::isfinite(*cut)) return setPlanCut(std::nullopt);
  applyPlan(cut, floor && std::isfinite(*floor) ? floor : std::nullopt, std::isfinite(depth) && depth >= 0 ? depth : 400.0);
}

// Lane guispeed1: the height of the cut and the floor shown in one go: each of them made the plan's symbols, the walls' lines and
// the names again (all twice for a plan of a storey, and on the way back to 3D).
void Viewport::applyPlan(std::optional<double> z, std::optional<double> floor, double depth) {
  const std::optional<double> before = planFloorZ_;
  const double depthBefore = planFloorDepth_;
  if (view_.IsNull()) {
    planFloorZ_ = floor, planFloorDepth_ = depth;
    return;
  }
  if (!planCut_.IsNull()) {
    view_->RemoveClipPlane(planCut_);
    planCut_.Nullify();
  }
  planCutZ_ = z;
  planFloorZ_ = floor;
  planFloorDepth_ = depth;
  if (planCutZ_) {
    // OCCT keeps the side the normal points to: down, so what is below the cut stays.
    planCut_ = new Graphic3d_ClipPlane(gp_Pln(gp_Pnt(0, 0, *planCutZ_), gp::DZ().Reversed()));
    planCut_->SetCapping(true);
    Graphic3d_MaterialAspect material(Graphic3d_NameOfMaterial_Plastified);
    material.SetColor(Quantity_Color(0.25, 0.25, 0.28, Quantity_TOC_RGB));
    planCut_->SetCappingMaterial(material);
    view_->AddClipPlane(planCut_);
  }
  // Only the objects whose answer changed are taken off or put back.
  const doc::Document& document = modeler_.document();
  const bool floorChanged = planFloorZ_ != before || planFloorDepth_ != depthBefore;
  if (floorChanged) {
    bool guidesChanged = false;
    for (const doc::Object& o : document.objects()) {
      const bool was = before && storeyBelow(document, o, *before, depthBefore);
      if (was == belowPlanFloor(o)) continue;
      guidesChanged |= syncObject(o.id);
    }
    if (guidesChanged) pushGuides();
  }
  syncSection();
  // Lane perfviewport: the names of things on top in a plan only. Lane persona1b (K-19): not those of the storey below. Before the
  // symbols: the rooms' tags are written on the names shown.
  std::set<doc::ObjectId> named;
  for (const auto& [id, label] : labels_) named.insert(id);
  if (floorChanged)
    for (const doc::Object& o : document.objects())
      if (o.kind() == doc::ObjectKind::Annotation) named.insert(o.id);
  for (const doc::ObjectId& id : named) syncLabel(id);
  syncOpeningSymbols();
  syncWallCuts();
  syncWallOutlines();
  for (const auto& [id, entry] : entries_)  // lane perfviewport: the new floor's framing faint
    if (!entry.erased) applyTransparency(id);
  if (!highlighted_.empty()) setHighlightedElements(std::vector<ElementRef>(highlighted_));  // the walls' filling is a plan's
  redraw();
}

void Viewport::syncWallCuts() {
  if (view_.IsNull()) return;
  // In a plan cut, walls are cut open (no filled cap) so the columns and studs inside them
  // show; everything else keeps the view's filled cut.
  // Lane perfviewport: one set of planes per cut height, so the walls already cut open are left as they are.
  if (!planCutZ_) {
    wallCutPlanes_.Nullify();
  } else if (wallCutPlanes_.IsNull() || wallCutPlanesZ_ != *planCutZ_) {
    Handle(Graphic3d_ClipPlane) open = new Graphic3d_ClipPlane(gp_Pln(gp_Pnt(0, 0, *planCutZ_), gp::DZ().Reversed()));
    open->SetCapping(false);
    wallCutPlanes_ = new Graphic3d_SequenceOfHClipPlane();
    wallCutPlanes_->SetOverrideGlobal(true);
    wallCutPlanes_->Append(open);
    wallCutPlanesZ_ = *planCutZ_;
  }
  const Handle(Graphic3d_SequenceOfHClipPlane) planes = wallCutPlanes_;
  const doc::Document& document = modeler_.document();
  wallCutCount_ = 0;
  for (auto& [id, entry] : entries_) {
    const doc::Object* o = document.find(id);
    const bool wall = o && o->attributes.count("kind") && o->attributes.at("kind") == "wall";
    // Lane blankwalk5: a stair too: the one step the cut goes through was filled black.
    const bool open = wall || (o && o->attributes.count("kind") && o->attributes.at("kind") == "stair");
    const Handle(Graphic3d_SequenceOfHClipPlane) want = open ? planes : Handle(Graphic3d_SequenceOfHClipPlane)();
    if (wall && planes) ++wallCutCount_;
    for (const Handle(AIS_InteractiveObject)& shown :
         {Handle(AIS_InteractiveObject)(entry.ais), Handle(AIS_InteractiveObject)(entry.edgeOverlay),
          Handle(AIS_InteractiveObject)(entry.textureOverlay)}) {
      if (shown.IsNull() || shown->ClipPlanes() == want) continue;
      shown->SetClipPlanes(want);
    }
  }
}

// One line of the words in the view's corner: they turn and move with nothing.
void Viewport::cornerWord(const std::string& word, const Quantity_Color& color, std::size_t line, std::vector<Handle(AIS_InteractiveObject)>& into) {
  const double dpr = devicePixelRatioF(), patch = 14 * dpr, left = 14 * dpr;
  const double y = -14 * dpr - patch - 22 * dpr * static_cast<double>(line);
  const Handle(Graphic3d_TransformPers) corner = new Graphic3d_TransformPers(Graphic3d_TMF_2d, Aspect_TOTP_LEFT_UPPER);
  BRepBuilderAPI_MakePolygon box(gp_Pnt(left, y, 0), gp_Pnt(left + patch, y, 0), gp_Pnt(left + patch, y + patch, 0), gp_Pnt(left, y + patch, 0), Standard_True);
  Handle(AIS_Shape) square = new AIS_Shape(BRepBuilderAPI_MakeFace(box.Wire(), Standard_True).Face());
  square->SetColor(color);
  square->Attributes()->SetFaceBoundaryDraw(Standard_True);
  square->Attributes()->SetFaceBoundaryAspect(new Prs3d_LineAspect(Quantity_NOC_BLACK, Aspect_TOL_SOLID, 1.0));
  square->Attributes()->SetShadingModel(Graphic3d_TypeOfShadingModel_Unlit);
  square->SetTransformPersistence(corner);
  square->SetZLayer(Graphic3d_ZLayerId_TopOSD);
  context_->Display(square, AIS_Shaded, -1, Standard_False);
  into.push_back(square);
  const Handle(AIS_TextLabel) text = viewLabel(word);
  text->SetPosition(gp_Pnt(left + patch + 6 * dpr, y + patch / 2, 0));
  text->SetHeight(14);
  text->SetColor(Quantity_NOC_BLACK);
  text->SetDisplayType(Aspect_TODT_SUBTITLE);  // on white: a grid line's name may lie under it
  text->SetColorSubTitle(Quantity_NOC_WHITE);
  text->SetVJustification(Graphic3d_VTA_CENTER);
  text->SetTransformPersistence(corner);
  text->SetZLayer(Graphic3d_ZLayerId_TopOSD);
  context_->Display(text, 0, -1, Standard_False);
  into.push_back(text);
}

void Viewport::setMarkLegend(std::vector<std::pair<std::string, Quantity_Color>> words) {
  if (words.empty() && markLegend_.empty()) return;
  markLegend_ = std::move(words);
  syncMarkLegend();
  redraw();
}

void Viewport::syncMarkLegend() {
  if (view_.IsNull()) return;
  for (const auto& t : markLegendShown_) context_->Remove(t, Standard_False);
  markLegendShown_.clear();
  std::size_t line = wallLegendWords_.size();  // under the walls' own, when they are there
  for (const auto& [word, color] : markLegend_) cornerWord(word, color, line++, markLegendShown_);
}

void Viewport::syncWallOutlines() {
  if (view_.IsNull()) return;
  struct Below {  // (whatever way this is left: the marks' words stand under the walls')
    Viewport& view;
    ~Below() {
      if (!view.markLegend_.empty()) view.syncMarkLegend();
    }
  } below{*this};
  for (Handle(AIS_Shape)* shown : {&wallOutlines_, &wallFloors_}) {
    if (!shown->IsNull()) {
      context_->Remove(*shown, Standard_False);
      shown->Nullify();
    }
  }
  for (const auto& t : wallTints_) context_->Remove(t, Standard_False);
  wallTints_.clear();
  wallLegendWords_.clear();
  wallOutlineEdges_ = 0;
  wallFloorFaces_ = 0;
  if (!planCutZ_) return;
  // Walls are cut open (syncWallCuts), so nothing draws their faces at the cut: a wall standing
  // on a beam or sill shows its inner face only at its bottom, under the floor boards. Draw the
  // cut line of each wall instead, just under the cut and over the floors.
  const doc::Document& document = modeler_.document();
  const gp_Pln cut(gp_Pnt(0, 0, *planCutZ_), gp::DZ());
  gp_Trsf down;
  down.SetTranslation(gp_Vec(0, 0, -1.0));
  TopoDS_Compound compound, floors, outside;
  BRep_Builder builder;
  builder.MakeCompound(compound);
  builder.MakeCompound(outside);
  bool anyOutside = false, anyInside = false;
  builder.MakeCompound(floors);
  // docs/195: each wall's cut lines with its build-up (its layers; none for a wall of a plain
  // thickness), so that where two walls of one build-up touch (a corner, mitred or butted, or two
  // walls in one line) the line between them is left out, as in the plan drawings (docs/165).
  struct WallCut {
    std::string layers;
    std::vector<TopoDS_Edge> edges;
  };
  std::vector<WallCut> cuts;
  // Lane perfviewport: each wall's section is kept while its world shape and the cut stay: an edit cuts again only the
  // walls it changed (all of them were cut on every edit and every selection in a plan).
  // Lane guispeed1: and those of the other heights cut before (the plans of the storeys, one after the other), 8 at most.
  if (cutHeight_ != *planCutZ_) {
    if (cutHeight_) otherWallCuts_[*cutHeight_] = std::move(wallCutCache_);
    wallCutCache_.clear();
    if (const auto back = otherWallCuts_.find(*planCutZ_); back != otherWallCuts_.end()) {
      wallCutCache_ = std::move(back->second);
      otherWallCuts_.erase(back);
    }
    while (otherWallCuts_.size() > 7) otherWallCuts_.erase(otherWallCuts_.begin());
    cutHeight_ = *planCutZ_;
  }
  std::map<doc::ObjectId, WallCutCache> kept;
  for (const auto& [id, entry] : entries_) {
    const doc::Object* o = document.find(id);
    if (!o || o->shape.IsNull() || !o->attributes.count("kind") || o->attributes.at("kind") != "wall") continue;
    if (!document.isVisible(id) || hiddenInView(*o)) continue;
    const TopoDS_Shape world = document.worldShape(*o);
    std::string layers;
    if (const auto found = o->attributes.find("wall_layers"); found != o->attributes.end()) layers = found->second;
    const auto before = wallCutCache_.find(id);
    if (before != wallCutCache_.end() && before->second.cut == *planCutZ_ && before->second.layers == layers &&
        sameLocatedShape(before->second.world, world)) {
      kept[id] = std::move(before->second);
    } else {
      WallCutCache made;
      made.world = world;
      made.cut = *planCutZ_;
      made.layers = layers;
      Bnd_Box box;
      BRepBndLib::Add(world, box);
      double x0 = 0, y0, z0 = 0, x1, y1, z1 = 0;
      if (!box.IsVoid()) box.Get(x0, y0, z0, x1, y1, z1);
      if (!box.IsVoid() && *planCutZ_ > z0 && *planCutZ_ < z1) {
        ++wallSections_;
        BRepAlgoAPI_Section section(world, cut, Standard_False);
        section.Approximation(Standard_False);
        section.SetNonDestructive(Standard_True);  // lane fuzz1: the model's own shape stays as it is
        section.Build();
        if (section.IsDone()) {
          Handle(TopTools_HSequenceOfShape) loose = new TopTools_HSequenceOfShape();
          for (TopExp_Explorer e(section.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
            made.edges.push_back(TopoDS::Edge(e.Current()));
            loose->Append(e.Current());
          }
          // docs/196: the cut's shape laid at the wall's foot (1 mm up), so that a floor painted under
          // the open wall does not show through it (nor do the wall's own bottom edges); what stands in
          // the wall (columns, studs) is above it and still shows.
          Handle(TopTools_HSequenceOfShape) wires;
          ShapeAnalysis_FreeBounds::ConnectEdgesToWires(loose, 1e-3, Standard_False, wires);
          gp_Trsf foot;
          foot.SetTranslation(gp_Vec(0, 0, z0 + 1.0 - *planCutZ_));
          for (int w = 1; !wires.IsNull() && w <= wires->Length(); ++w) {
            const TopoDS_Wire wire = TopoDS::Wire(wires->Value(w));
            if (!BRep_Tool::IsClosed(wire)) continue;
            BRepBuilderAPI_MakeFace face(wire, Standard_True);
            if (face.IsDone()) made.feet.push_back(face.Face().Moved(TopLoc_Location(foot)));
          }
        }
      }
      kept[id] = std::move(made);
    }
    const WallCutCache& c = kept[id];
    if (c.edges.empty()) continue;  // not cut here
    for (const TopoDS_Shape& f : c.feet) {
      const auto type = o->attributes.find("wall_type");
      const bool exterior = type != o->attributes.end() && type->second.rfind("exterior", 0) == 0;
      builder.Add(floors, f);
      if (wallColors_ && exterior) builder.Add(outside, f);
      (exterior ? anyOutside : anyInside) = true;
      ++wallFloorFaces_;
    }
    cuts.push_back(WallCut{c.layers, c.edges});
  }
  wallCutCache_ = std::move(kept);
  constexpr double same = 0.01;  // mm
  const auto straight = [](const TopoDS_Edge& edge, gp_Pnt& p, gp_Pnt& q) {
    BRepAdaptor_Curve curve(edge);
    if (curve.GetType() != GeomAbs_Line) return false;
    p = curve.Value(curve.FirstParameter());
    q = curve.Value(curve.LastParameter());
    return p.Distance(q) >= same;
  };
  const auto add = [&](const TopoDS_Shape& edge) {
    builder.Add(compound, edge.Moved(TopLoc_Location(down)));
    ++wallOutlineEdges_;
  };
  // Where straight line [a, b] lies on straight line [p, q]: its span along [p, q] (0..1), and
  // whether it is inside, clear of both ends (a wall ending against the face of another, a T).
  struct Along {
    double t0 = 0, t1 = 0;
    bool inside = false;
  };
  const auto along = [&](const gp_Pnt& p, const gp_Pnt& q, const gp_Pnt& a, const gp_Pnt& b) -> std::optional<Along> {
    const gp_Vec pq(p, q);
    const double length = pq.Magnitude();
    const gp_Vec u = pq / length;
    const auto off = [&](const gp_Pnt& r) { return gp_Vec(p, r).Crossed(u).Magnitude(); };
    if (off(a) > same || off(b) > same) return std::nullopt;
    double s0 = gp_Vec(p, a).Dot(u), s1 = gp_Vec(p, b).Dot(u);
    if (s0 > s1) std::swap(s0, s1);
    Along out;
    out.inside = s0 > same && s1 < length - same;
    out.t0 = std::max(s0, 0.0) / length;
    out.t1 = std::min(s1, length) / length;
    if ((out.t1 - out.t0) * length < same) return std::nullopt;
    return out;
  };
  for (std::size_t i = 0; i < cuts.size(); ++i) {
    for (const TopoDS_Edge& edge : cuts[i].edges) {
      gp_Pnt p, q;
      if (!straight(edge, p, q)) {
        add(edge);
        continue;
      }
      // The parts of this line (0..1 along it) not to draw: those a line of another wall of the
      // build-up covers too, and (docs/196) the end of another wall standing against it (a T: the
      // wall's face runs on across the other's end in the model, not in a plan); the end line of
      // such a wall itself is not drawn either.
      std::vector<std::pair<double, double>> drop;
      bool againstAFace = false;
      for (std::size_t j = 0; j < cuts.size() && !againstAFace; ++j) {
        if (j == i) continue;
        const bool sameBuildUp = !cuts[i].layers.empty() && cuts[j].layers == cuts[i].layers;
        for (const TopoDS_Edge& other : cuts[j].edges) {
          gp_Pnt a, b;
          if (!straight(other, a, b)) continue;
          if (const auto on = along(p, q, a, b); on && (sameBuildUp || on->inside)) drop.emplace_back(on->t0, on->t1);
          if (const auto mine = along(a, b, p, q); mine && mine->inside) {
            againstAFace = true;
            break;
          }
        }
      }
      if (againstAFace) continue;
      if (drop.empty()) {
        add(edge);
        continue;
      }
      const double length = p.Distance(q);
      std::sort(drop.begin(), drop.end());
      const auto at = [&](double s) { return p.Translated(gp_Vec(p, q) * s); };
      double from = 0.0;
      for (const auto& [d0, d1] : drop) {
        if ((d0 - from) * length >= same) add(straightEdge(at(from), at(d0)));
        from = std::max(from, d1);
      }
      if ((1.0 - from) * length >= same) add(straightEdge(at(from), at(1.0)));
    }
  }
  if (wallFloorFaces_ > 0) {
    wallFloors_ = new AIS_Shape(floors);
    wallFloors_->SetColor(Quantity_NOC_WHITE);
    wallFloors_->Attributes()->SetFaceBoundaryDraw(Standard_False);
    wallFloors_->Attributes()->SetShadingModel(Graphic3d_TypeOfShadingModel_Unlit);
    context_->Display(wallFloors_, AIS_Shaded, -1, Standard_False);
    context_->Deactivate(wallFloors_);
  }
  if (wallColors_ && wallFloorFaces_ > 0) {
    const Quantity_Color slate = rgb(0.42, 0.50, 0.56), violet = rgb(0.60, 0.42, 0.92);
    const auto tint = [&](const TopoDS_Shape& faces, const Quantity_Color& color) {
      Handle(AIS_Shape) t = new AIS_Shape(faces);
      t->SetColor(color);
      t->Attributes()->SetFaceBoundaryDraw(Standard_False);
      t->Attributes()->SetShadingModel(Graphic3d_TypeOfShadingModel_Unlit);
      t->SetTransparency(0.45);
      t->SetZLayer(Graphic3d_ZLayerId_Topmost);  // a sill lies over the foot of an outside wall
      context_->Display(t, AIS_Shaded, -1, Standard_False);
      context_->Deactivate(t);
      wallTints_.push_back(t);
    };
    TopoDS_Compound bearing;
    builder.MakeCompound(bearing);
    bool anyBearing = false;
    for (const BearingFace& b : bearingFaces_)
      if (*planCutZ_ > b.z0 && *planCutZ_ < b.z1) builder.Add(bearing, b.face), anyBearing = true;
    if (anyOutside) tint(outside, slate);
    if (anyBearing) tint(bearing, violet);
    std::vector<std::pair<std::string, Quantity_Color>> words;
    if (anyOutside) words.emplace_back("外壁", slate);
    if (anyInside) words.emplace_back(anyOutside ? "間仕切り" : "壁", Quantity_Color(Quantity_NOC_WHITE));
    if (anyBearing) words.emplace_back("筋かいや面材の耐力壁", violet);
    if (words.size() > 1) {
      for (const auto& [word, color] : words) {
        cornerWord(word, color, wallLegendWords_.size(), wallTints_);
        wallLegendWords_.push_back(word);
      }
    }
  }
  if (wallOutlineEdges_ == 0) return;
  wallOutlines_ = new AIS_Shape(compound);
  wallOutlines_->SetColor(Quantity_Color(0.05, 0.05, 0.08, Quantity_TOC_RGB));
  wallOutlines_->SetWidth(1.4);
  wallOutlines_->SetZLayer(Graphic3d_ZLayerId_Topmost);
  context_->Display(wallOutlines_, AIS_WireFrame, -1, Standard_False);
  context_->Deactivate(wallOutlines_);
}

std::string Viewport::roomTagShown(const std::string& tag) const {
  // docs/lanes/uiwin1.md: in a plan the area under the name, as the plan drawings write it (in one line a small room's
  // name ran over its walls).
  const auto gap = tag.rfind("  ");
  if (!planCutZ_ || gap == std::string::npos) return tag;
  return tag.substr(0, gap) + "\n" + tag.substr(gap + 2);
}

void Viewport::syncRoomTags() {
  // Only when a room is shown: its area follows the walls, whatever was edited.
  bool any = false;
  for (const auto& [id, label] : labels_) {
    const doc::Object* o = modeler_.document().find(id);
    const auto kind = o ? o->attributes.find("kind") : decltype(o->attributes.find("kind")){};
    if (o && kind != o->attributes.end() && kind->second == "room") any = true;
  }
  roomTags_.clear();
  roomOutlines_.clear();
  labelsStale_ = true;
  if (!any) return;
  if (planCutZ_)
    for (const doc::RoomInfo& r : doc::Modeler::roomsIn(modeler_.document()))
      if (labels_.count(r.id) && onPlanStorey(r.at.Z()))  // not the names of the storey above, cut away
        roomOutlines_[r.id] = r.innerKnown && r.inner.size() >= 3 ? r.inner : r.centre;
  for (const doc::RoomRow& r : doc::roomSchedule(modeler_.document()).rows) {
    roomTags_[r.id] = doc::roomTagText(r);
    const auto it = labels_.find(r.id);
    if (it == labels_.end()) continue;
    setViewLabel(it->second, roomTagShown(roomTags_[r.id]));
    context_->Redisplay(it->second, Standard_False);
  }
}

struct Viewport::MadeFittings {
  std::vector<draw::FittingSolid> solids;
  draw::FrameHoles holes;
};

std::shared_ptr<const Viewport::MadeFittings> Viewport::makeFittings(const doc::Document& document, const std::set<std::string>& walls) {
  const auto made = std::make_shared<MadeFittings>();
  made->solids = draw::fittingSolids(document, &walls, draw::FittingUse::Screen, &made->holes);
  const auto& solids = made->solids;
  // Lane sashmodel1: meshed at once, on every core, the sashes of one size once (each colour of each wall by itself: 1.2 s
  // on 例題H).
  if (!solids.empty()) {
    TopoDS_Compound all;
    BRep_Builder builder;
    builder.MakeCompound(all);
    std::set<const void*> plain;  // (made straight from their corners: the general mesher took 1.2 s on 例題E)
    bool more = false;
    for (const auto& s : solids) {
      if (s.shape.IsNull() || !plain.insert(s.shape.TShape().get()).second) continue;
      TopLoc_Location where;
      const TopExp_Explorer first(s.shape, TopAbs_FACE);
      if (first.More() && !BRep_Tool::Triangulation(TopoDS::Face(first.Current()), where).IsNull()) continue;  // a size met before
      if (!geom::meshStraight(s.shape.Located(TopLoc_Location()), 0.5, 0.5)) builder.Add(all, s.shape), more = true;
    }
    if (more) BRepMesh_IncrementalMesh(all, 0.5, Standard_False, 0.5, Standard_True);
  }
  return made;
}

std::set<std::string> Viewport::wallsWithFittings() const {
  std::set<std::string> shown;
  if (!planCutZ_)  // plans draw their symbols instead
    for (const doc::Object& o : modeler_.document().objects())
      if (o.attributes.count("opening_fittings") && modeler_.document().isVisible(o.id) && !hiddenInView(o)) shown.insert(o.id);
  return shown;
}

void Viewport::showOpenedInSlices(std::function<void()> whole) {
  whenWhole_ = std::move(whole);
  leaveJob(std::move(fittingsAhead_));  // another file opened before the one before it was there
  fittingsAhead_ = {};
  fittingsDue_ = false;
  fullSync_ = true;  // (two files opened one after the other: what is left of the first is taken away)
  if (view_.IsNull()) return;
  const doc::Document& document = modeler_.document();
  if (auto walls = wallsWithFittings(); walls.size() >= 8) {  // (a few are made sooner than a thread is started for them)
    fittingsAheadOf_ = walls;
    fittingsAheadSequence_ = document.sequence();
    fittingsAhead_ = std::async(std::launch::async, [walls = std::move(walls), copy = std::make_shared<const doc::Document>(document)] {
      return makeFittings(*copy, walls);
    });
  }
  scheduleSync();
}

void Viewport::syncFittings() {
  const std::set<std::string> shown = wallsWithFittings();
  // Lane permitspeed: the frames and glass are made of the document's objects and the openings shown alone: a selection,
  // a row of the permit workflow pressed, a mark given change none of them (0.4-0.6 s per click on 例題H).
  // Lane perfviewport: and an edit only those of the walls it touched (a beam moved: none; 0.3 s per edit on 例題H).
  // A wall's fittings are made of the wall (its world shape and openings), its fittings' settings and what stands on
  // it (a bay window: its shape and inputs): kept while those stay. A setting of the document (a tag hidden, a mark)
  // makes none again.
  const doc::Document& document = modeler_.document();
  std::map<doc::ObjectId, std::vector<const doc::Object*>> standing;
  for (const doc::Object& o : document.objects())
    if (const auto host = o.attributes.find("host"); host != o.attributes.end() && shown.count(host->second))
      standing[host->second].push_back(&o);
  // Lane guispeed1: every attribute of the wall (its build-up and which side is out tell where a cover and the frame go), and
  // whether what stands on it is shown (a bay window hidden draws no fitting).
  std::map<doc::ObjectId, WallFittings::Key> keys;
  for (const std::string& id : shown) {
    const doc::Object* wall = document.find(id);
    if (!wall) continue;
    WallFittings::Key key;
    key.world = document.worldShape(*wall);
    for (const auto& [k, v] : wall->attributes) key.fittings += "\n" + k + "=" + v;
    for (const doc::Object* on : standing[id]) {
      key.standing.push_back(document.worldShape(*on));
      key.standingInputs += on->id + (document.isVisible(on->id) ? "" : " hidden");
      for (const auto& [k, v] : on->attributes) key.standingInputs += "\n" + k + "=" + v;
    }
    keys.emplace(id, std::move(key));
  }
  const auto same = [](const WallFittings::Key& a, const WallFittings::Key& b) {
    if (a.fittings != b.fittings || a.standingInputs != b.standingInputs || a.standing.size() != b.standing.size() ||
        !sameLocatedShape(a.world, b.world))
      return false;
    for (std::size_t k = 0; k < a.standing.size(); ++k)
      if (!sameLocatedShape(a.standing[k], b.standing[k])) return false;
    return true;
  };
  // Lane guispeed1: a wall not shown now (all of them in a plan, a storey hidden) keeps its fittings off the screen: back in 3D
  // they were all made again (1 s on 例題H). They come back only if they are still those of the wall as it is then (`same`).
  for (auto it = fittings_.begin(); it != fittings_.end();) {
    const auto key = keys.find(it->first);
    if (key == keys.end() && document.find(it->first)) {
      if (it->second.on)
        for (const Handle(AIS_Shape)& f : it->second.shapes) context_->Erase(f, Standard_False);
      it->second.on = false;
      ++it;
    } else if (key == keys.end() || !same(key->second, it->second.key)) {
      for (const Handle(AIS_Shape)& f : it->second.shapes) context_->Remove(f, Standard_False);
      // Lane guispeed1: kept aside, the last two of a wall: an undo or a redo brings one back, as it was then (`same`).
      it->second.on = false;
      auto& before = fittingsBefore_[it->first];
      before.insert(before.begin(), std::move(it->second));
      if (before.size() > 2) before.pop_back();
      it = fittings_.erase(it);
    } else {
      if (!it->second.on)
        for (const Handle(AIS_Shape)& f : it->second.shapes) {
          context_->Display(f, AIS_Shaded, -1, Standard_False);
          context_->Deactivate(f);
        }
      it->second.on = true;
      ++it;
    }
  }
  std::set<std::string> make;
  for (const auto& [id, key] : keys) {
    if (fittings_.count(id)) continue;
    if (const auto aside = fittingsBefore_.find(id); aside != fittingsBefore_.end()) {
      auto& before = aside->second;
      const auto was = std::find_if(before.begin(), before.end(), [&, &now = key](const WallFittings& f) { return same(now, f.key); });
      if (was != before.end()) {
        for (const Handle(AIS_Shape)& f : was->shapes) {
          context_->Display(f, AIS_Shaded, -1, Standard_False);
          context_->Deactivate(f);
        }
        was->on = true;
        fittings_.emplace(id, std::move(*was));
        before.erase(was);
        continue;
      }
    }
    make.insert(id);
  }
  if (fittingsBefore_.size() > 300) fittingsBefore_.clear();
  if (!make.empty()) {
    std::shared_ptr<const MadeFittings> made;
    bool ahead = false;
    if (fittingsAhead_.valid()) {  // lane guispeed2
      made = fittingsAhead_.get();
      ahead = fittingsAheadSequence_ == document.sequence() &&
              std::includes(fittingsAheadOf_.begin(), fittingsAheadOf_.end(), make.begin(), make.end());
    }
    if (!ahead) made = makeFittings(document, make);
    const auto& solids = made->solids;
    const auto& holes = made->holes;
    for (const std::string& wall : make) {
      WallFittings& kept = fittings_[wall];  // kept even without any: nothing to make next time
      kept.key = keys.at(wall);
      if (const auto its = holes.find(wall); its != holes.end()) kept.holes = its->second;
      ++fittingWallBuilds_;
      // Each part of a finish as one shape (lane sashmodel1: the 障子 and the 取っ手 too, which the screen left out).
      std::set<std::pair<std::string, std::string>> looks;
      for (const auto& s : solids)
        if (s.host == wall && s.part != "symbol") looks.insert({s.part, s.finish});
      for (const auto& [part, finish] : looks) {
        TopoDS_Compound compound;
        BRep_Builder builder;
        builder.MakeCompound(compound);
        std::size_t n = 0;
        for (const auto& s : solids)
          if (s.host == wall && s.part == part && s.finish == finish) builder.Add(compound, s.shape), ++n;
        if (n == 0) continue;
        Handle(AIS_Shape) shape = new AIS_Shape(compound);
        const draw::FittingColor c = draw::fittingColor(part, finish);
        shape->SetColor(Quantity_Color(c.r, c.g, c.b, Quantity_TOC_RGB));
        if (c.opacity < 1.0) shape->SetTransparency(static_cast<float>(1.0 - c.opacity));
        context_->Display(shape, AIS_Shaded, -1, Standard_False);
        context_->Deactivate(shape);
        kept.shapes.push_back(shape);
        kept.solids += n;
      }
    }
  }
  fittingSolidCount_ = 0;
  for (const auto& [wall, kept] : fittings_)
    if (kept.on) fittingSolidCount_ += kept.solids;
  syncFrameHoles();
}

void Viewport::syncFrameHoles() {
  std::map<doc::ObjectId, std::vector<draw::FrameHole>> now;
  for (const auto& [wall, kept] : fittings_)
    if (kept.on && !kept.holes.empty()) now.emplace(wall, kept.holes);
  const auto same = [](const std::vector<draw::FrameHole>& a, const std::vector<draw::FrameHole>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const draw::FrameHole& x, const draw::FrameHole& y) {
      return x.foot.IsEqual(y.foot, 1e-6) && x.along.IsEqual(y.along, 1e-9, 1e-9) && x.w == y.w && x.h == y.h && x.side == y.side && x.head == y.head &&
             x.below == y.below && x.roomSide == y.roomSide && x.roomHead == y.roomHead && x.roomBelow == y.roomBelow;
    });
  };
  std::vector<doc::ObjectId> changed;
  for (const auto& [wall, holes] : now)
    if (const auto was = frameHoles_.find(wall); was == frameHoles_.end() || !same(was->second, holes)) changed.push_back(wall);
  for (const auto& [wall, holes] : frameHoles_)
    if (!now.count(wall)) changed.push_back(wall);
  frameHoles_ = std::move(now);
  for (const doc::ObjectId& wall : changed) {
    const auto found = entries_.find(wall);
    if (found == entries_.end()) continue;  // made with them when it is shown
    removeDisplay(found->second);
    releaseProto(found->second);
    entries_.erase(found);
    inference_.removeShape(wall);
    syncObject(wall);
  }
}

void Viewport::syncOpeningSymbols() {
  if (view_.IsNull()) return;
  syncFittings();
  if (!openingSymbols_.IsNull()) {
    context_->Remove(openingSymbols_, Standard_False);
    openingSymbols_.Nullify();
  }
  openingSymbolEdges_ = 0;
  for (const Handle(AIS_TextLabel)& tag : openingTags_) context_->Remove(tag, Standard_False);
  openingTags_.clear();
  openingTagTexts_.clear();
  openingTagPlaces_.clear();
  planLines_.clear();
  planSymbolOf_.clear();
  syncRoomTags();
  if (!planCutZ_) return syncNoteMarks();
  // The marks of the openings the plan cuts through, as in the schedule (docs/104).
  for (const doc::OpeningRow& r : doc::openingSchedule(modeler_.document()).rows) {
    const doc::Object* host = modeler_.document().find(r.host);
    if (!host || !modeler_.document().isVisible(host->id) || hiddenInView(*host)) continue;
    if (r.forStair || !inPlan(r)) continue;  // lane detailrest2: forStair has no mark
    const Handle(AIS_TextLabel) tag = viewLabel(r.mark);
    tag->SetPosition(gp_Pnt(r.center.X(), r.center.Y(), *planCutZ_ - 1.0).Translated(gp_Vec(r.normal) * 300.0));
    tag->SetHeight(13);
    tag->SetColor(Quantity_Color(0.05, 0.05, 0.08, Quantity_TOC_RGB));
    tag->SetHJustification(Graphic3d_HTA_CENTER);
    tag->SetVJustification(Graphic3d_VTA_CENTER);
    tag->SetZLayer(Graphic3d_ZLayerId_TopOSD);
    context_->Display(tag, 0, -1, Standard_False);
    openingTags_.push_back(tag);
    openingTagTexts_.push_back(QString::fromStdString(r.mark));
    openingTagPlaces_.push_back({gp_Pnt(r.center.X(), r.center.Y(), *planCutZ_ - 1.0), gp_Vec(r.normal)});
  }
  // Just under the cut (it would clip lines lying on it), drawn over the caps.
  draw::SymbolOptions options;
  options.z = *planCutZ_ - 1.0;
  options.skipOpening = hiddenOpeningSymbol_;  // docs/299
  auto edges = draw::openingSymbols(modeler_.document(), options);
  // Lane blankwalk1 (S12): and of the storey's the cut does not pass through (a 高窓 whose sill is over FL+1100, a 地窓), as on the
  // sheet: they could be neither seen nor chosen once made.
  // Not in a cut at a height of its own (no storey's plan): that shows what it cuts.
  if (planFloorZ_) {
    options.beyondCut = true;
    std::tie(options.storeyBottom, options.storeyTop) = planStorey();
    for (TopoDS_Edge& e : draw::openingSymbols(modeler_.document(), options)) edges.push_back(std::move(e));
  }
  // Where the layers of walls of a build-up meet (docs/124).
  for (const auto& [a, b] : doc::Modeler::wallLayerLines(modeler_.document(), *planCutZ_ - 1.0)) {
    BRepBuilderAPI_MakeEdge edge(a, b);
    if (edge.IsDone()) edges.push_back(edge.Edge());
  }
  // Stairs (docs/112): the walking line, its arrow and the break line where the plan cuts them.
  for (const doc::Object& o : modeler_.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "stair" || !modeler_.document().isVisible(o.id) || hiddenInView(o)) continue;
    const auto stair = doc::stairInWorld(modeler_.document(), o);
    if (!stair) continue;
    const auto marks = geom::stairPlanMarks(*stair, *planCutZ_);
    if (!marks) continue;
    const double z = *planCutZ_ - 1.0;
    auto at = [z](const gp_Pnt& p) { return gp_Pnt(p.X(), p.Y(), z); };
    auto add = [&](const gp_Pnt& a, const gp_Pnt& b) {
      if (a.Distance(b) < 1e-6) return;
      BRepBuilderAPI_MakeEdge edge(at(a), at(b));
      if (edge.IsDone()) edges.push_back(edge.Edge());
    };
    for (std::size_t i = 1; i < marks->walk.size(); ++i) add(marks->walk[i - 1], marks->walk[i]);
    for (const auto& [a, b] : marks->arrow) add(a, b);
    for (std::size_t i = 1; i < marks->breakLine.size(); ++i) add(marks->breakLine[i - 1], marks->breakLine[i]);
  }
  // Lane uxwalk1: the fixtures and devices of the storey at their true size, as the plan drawing has them. The screen had a
  // small cross and the name only: a basin in the way of a door was not seen until the sheet.
  {
    const double z = *planCutZ_ - 1.0;
    const auto line = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
      if (a.Distance(b) < 1e-3) return;
      BRepBuilderAPI_MakeEdge edge(gp_Pnt(a.X(), a.Y(), z), gp_Pnt(b.X(), b.Y(), z));
      if (edge.IsDone()) edges.push_back(edge.Edge());
    };
    for (const doc::Object& o : modeler_.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || (kind->second != "fixture" && kind->second != "device")) continue;
      const auto* note = std::get_if<doc::TextNote>(&o.recipe.base);
      if (!note || !modeler_.document().isVisible(o.id) || hiddenInView(o)) continue;
      const gp_Trsf world = modeler_.document().worldTransform(o);
      const gp_Pnt at = note->position.Transformed(world);
      if (!onPlanStorey(at.Z())) continue;
      std::vector<draw::Item> items;
      if (kind->second == "fixture") {
        const auto mirror = o.attributes.find("fixture_mirror");
        if (const auto placed = fixtureInPlan(o))
          items = draw::fixtureSymbol(*placed->product, placed->at, placed->front, mirror != o.attributes.end() && mirror->second == "1");
      } else if (const auto device = o.attributes.find("device"); device != o.attributes.end() && device->second != doc::kCeilingHatchKind) {
        items = draw::deviceSymbol(device->second, gp_Pnt2d(at.X(), at.Y()), planWay(o, "device_airflow", gp_Vec2d(1, 0), world), 50.0);  // as on a 1/50 sheet
      }
      if (!items.empty()) planSymbolOf_.insert(o.id);
      for (const draw::Item& item : items) {
        if (item.kind == draw::Item::Kind::Line || item.kind == draw::Item::Kind::Polyline || item.kind == draw::Item::Kind::Fill) {
          for (std::size_t i = 1; i < item.points.size(); ++i) line(item.points[i - 1], item.points[i]);
          if (item.points.size() > 2 && (item.closed || item.kind == draw::Item::Kind::Fill)) line(item.points.back(), item.points.front());
        } else if (item.kind == draw::Item::Kind::Arc) {
          const int n = std::max(4, static_cast<int>(std::ceil(std::abs(item.sweep) / 0.27)));
          const auto on = [&](int i) {
            const double a = item.start + item.sweep * i / n;
            return gp_Pnt2d(item.centre.X() + item.radius * std::cos(a), item.centre.Y() + item.radius * std::sin(a));
          };
          for (int i = 1; i <= n; ++i) line(on(i - 1), on(i));
        }
      }
    }
  }
  syncNoteMarks();
  if (edges.empty()) return;
  TopoDS_Compound compound;
  BRep_Builder builder;
  builder.MakeCompound(compound);
  for (const TopoDS_Edge& e : edges) {
    builder.Add(compound, e);
    const BRepAdaptor_Curve curve(e);
    const int pieces = curve.GetType() == GeomAbs_Line ? 1 : 8;
    const double first = curve.FirstParameter(), step = (curve.LastParameter() - first) / pieces;
    for (int i = 0; i < pieces; ++i) planLines_.emplace_back(curve.Value(first + step * i), curve.Value(first + step * (i + 1)));
  }
  openingSymbols_ = new AIS_Shape(compound);
  openingSymbols_->SetColor(Quantity_Color(0.05, 0.05, 0.08, Quantity_TOC_RGB));
  openingSymbols_->SetWidth(1.6);
  openingSymbols_->SetZLayer(Graphic3d_ZLayerId_Topmost);
  context_->Display(openingSymbols_, AIS_WireFrame, -1, Standard_False);
  context_->Deactivate(openingSymbols_);
  openingSymbolEdges_ = edges.size();
}

void Viewport::lockView(StandardView v) {
  if (view_.IsNull()) return;
  if (v != StandardView::Top) setPlanCut(std::nullopt);
  if (v == StandardView::Iso) {
    unlockView();
    return;
  }
  if (!lockedView_) perspectiveBeforeLock_ = isPerspective();
  lockedView_ = v;
  view_->Camera()->SetProjectionType(Graphic3d_Camera::Projection_Orthographic);
  setStandardView(v);
  viewLockSwitched();
  emit viewLockChanged();
}

void Viewport::turnElevation(int step) {
  static const StandardView ring[] = {StandardView::Front, StandardView::Right, StandardView::Back, StandardView::Left};
  int at = -1;
  for (int i = 0; i < 4; ++i) {
    if (lockedView_ && *lockedView_ == ring[i]) at = i;
  }
  lockView(at < 0 ? StandardView::Front : ring[((at + step) % 4 + 4) % 4]);
}

void Viewport::unlockView() {
  setPlanCut(std::nullopt);
  if (!lockedView_) return;
  lockedView_.reset();
  if (view_.IsNull()) return;
  view_->Camera()->SetProjectionType(perspectiveBeforeLock_ ? Graphic3d_Camera::Projection_Perspective
                                                            : Graphic3d_Camera::Projection_Orthographic);
  setStandardView(StandardView::Iso);
  viewLockSwitched();
  emit viewLockChanged();
}

bool Viewport::hiddenInView(const doc::Object& o) const {
  // A grid's own parts lie on the ground: an elevation shows its datums.
  if (workAxis() > 0 && o.attributes.count("grid_part") > 0) return true;
  return belowPlanFloor(o) || outsideStorey(o, storey_);
}

bool Viewport::outsideStorey(const doc::Object& o, const std::optional<StoreyShown>& storey) const {
  if (!storey) return false;
  const doc::ObjectKind kind = o.kind();
  if (kind != doc::ObjectKind::Solid && kind != doc::ObjectKind::Shell && kind != doc::ObjectKind::Face &&
      kind != doc::ObjectKind::Instance)
    return false;  // lines, notes, dimensions, grids: always shown
  const Bnd_Box box = modeler_.document().worldBounds(o);
  if (box.IsVoid()) return false;
  const double z0 = box.CornerMin().Z() + box.GetGap();
  // It starts in this storey: from 300 under its floor (the floor slab of the storey, whose top
  // is at the level) to 300 under the next floor (the floor above and the roof start there).
  if (z0 < storey->floor - 300.0) return true;
  return storey->ceiling && z0 >= *storey->ceiling - 300.0;
}

void Viewport::showStorey(std::optional<StoreyShown> storey) {
  if (storey == storey_) return;
  const std::optional<StoreyShown> before = storey_;
  storey_ = storey;
  if (view_.IsNull()) return;
  bool guidesChanged = false;
  for (const doc::Object& o : modeler_.document().objects())
    if (outsideStorey(o, before) != outsideStorey(o, storey_)) guidesChanged |= syncObject(o.id);
  if (guidesChanged) pushGuides();
  redraw();
  emit storeyShownChanged();
}

bool Viewport::belowPlanFloor(const doc::Object& o) const {
  return planFloorZ_ && storeyBelow(modeler_.document(), o, *planFloorZ_, planFloorDepth_);
}

bool Viewport::outOfPlan(const doc::Object& o) const {
  if (belowPlanFloor(o)) return true;
  const doc::ObjectKind kind = o.kind();
  if (!planCutZ_ || (kind != doc::ObjectKind::Solid && kind != doc::ObjectKind::Shell && kind != doc::ObjectKind::Face &&
                     kind != doc::ObjectKind::Instance))
    return false;
  const Bnd_Box box = modeler_.document().worldBounds(o);
  return !box.IsVoid() && box.CornerMin().Z() + box.GetGap() >= *planCutZ_;
}

bool Viewport::isDisplayed(const doc::ObjectId& id) const {
  const auto found = entries_.find(id);
  return found != entries_.end() && !found->second.erased;
}

void Viewport::setPlanFloor(std::optional<double> z, double depth) {
  const std::optional<double> floor = z && std::isfinite(*z) ? z : std::nullopt;
  const double under = std::isfinite(depth) && depth >= 0 ? depth : 400.0;
  if (floor == planFloorZ_ && under == planFloorDepth_) return;
  applyPlan(planCutZ_, floor, under);
}

void Viewport::viewLockSwitched() {
  // The grid's parts shown or not, as the view now wants them.
  const doc::Document& document = modeler_.document();
  bool guidesChanged = false;
  for (const doc::Object& o : document.objects()) {
    if (!o.attributes.count("grid_part")) continue;
    guidesChanged |= syncObject(o.id);
    syncLabel(o.id);
  }
  if (guidesChanged) pushGuides();
  refreshDatums();
  syncWorkGrid();  // C9-1 (docs/lanes/ux4.md)
  redraw();
}

void Viewport::pushGuides() {
  std::vector<gp_Lin> lines;
  for (const auto& [id, line] : guideLines_) lines.push_back(line);
  lines.insert(lines.end(), datumGuides_.begin(), datumGuides_.end());
  // In a plan (top view) the level's work plane is where one draws: level guides (grid lines)
  // cross there, not on the ground under the floor where solids would hide the crossings and
  // a joist corner next to them would win the snap.
  guidesLiftedTo_ = workAxis() == 0 ? std::optional<double>(workOffsets_[0]) : std::nullopt;
  if (guidesLiftedTo_)
    for (gp_Lin& l : lines)
      if (std::abs(l.Direction().Z()) < 1e-9) {
        gp_Pnt at = l.Location();
        at.SetZ(*guidesLiftedTo_);
        l.SetLocation(at);
      }
  inference_.setGuides(lines);
  syncHiddenGridLines();  // C9-1 段3 (docs/lanes/ux4.md)
}

void Viewport::syncHiddenGridLines() {
  if (view_.IsNull()) return;
  if (!hiddenGridLines_.IsNull()) context_->Remove(hiddenGridLines_, Standard_False);
  hiddenGridLines_.Nullify();
  hiddenGridLineCount_ = 0;
  if (workAxis() != 0) return;  // the plan only
  // The grid lines (通り芯) once more, over everything: where walls and posts stand on them they still show (as on
  // the plan drawings, where the centre lines run through the walls). Thin, the grid's colour, never picked.
  BRep_Builder builder;
  TopoDS_Compound lines;
  builder.MakeCompound(lines);
  const doc::Document& document = modeler_.document();
  for (const auto& [id, line] : guideLines_) {
    const doc::Object* o = document.find(id);
    const auto entry = entries_.find(id);
    if (!o || o->layer != "Grid" || entry == entries_.end() || entry->second.erased) continue;
    // A copy: adding the document's own edges to a compound would mark them as used (their "free" flag), and the
    // saved file would change.
    const TopoDS_Shape copy = BRepBuilderAPI_Copy(entry->second.canonicalWorld).Shape();
    for (TopExp_Explorer e(copy, TopAbs_EDGE); e.More(); e.Next()) {
      builder.Add(lines, e.Current());
      ++hiddenGridLineCount_;
    }
  }
  if (hiddenGridLineCount_ == 0) return;
  hiddenGridLines_ = new AIS_Shape(lines);
  const Quantity_Color color(0.35, 0.35, 0.40, Quantity_TOC_RGB);
  hiddenGridLines_->SetColor(color);
  hiddenGridLines_->Attributes()->SetWireAspect(new Prs3d_LineAspect(color, Aspect_TOL_DOTDASH, 1.0));
  hiddenGridLines_->SetInfiniteState(true);  // not part of "fit all"
  hiddenGridLines_->SetZLayer(Graphic3d_ZLayerId_Topmost);
  context_->Display(hiddenGridLines_, AIS_WireFrame, -1, Standard_False);  // -1: never picked
}

QStringList Viewport::elevationDatumNames() const { return datumNames_; }

void Viewport::refreshDatums() {
  if (view_.IsNull()) return;
  for (const auto& d : datums_) context_->Remove(d, Standard_False);
  datums_.clear();
  datumNames_.clear();
  const bool hadGuides = !datumGuides_.empty();
  datumGuides_.clear();
  const int axis = workAxis();
  if (axis <= 0) {  // 3D or the plan: nothing of this
    const std::optional<double> lift = axis == 0 ? std::optional<double>(workOffsets_[0]) : std::nullopt;
    if (hadGuides || lift != guidesLiftedTo_) pushGuides();
    return;
  }
  const doc::Document& document = modeler_.document();
  // Across the screen (h) and into it (n).
  const gp_Dir n = axis == 1 ? gp::DY() : gp::DX();
  const gp_Dir h = axis == 1 ? gp::DX() : gp::DY();
  // How far the lines go: the model, the grids and the levels, with room.
  double hMin = 1e300, hMax = -1e300, zMin = 1e300, zMax = -1e300;
  auto take = [&](double hv, double zv) {
    hMin = std::min(hMin, hv);
    hMax = std::max(hMax, hv);
    zMin = std::min(zMin, zv);
    zMax = std::max(zMax, zv);
  };
  struct Facing {
    gp_Pnt at;
    QString name;
  };
  std::vector<Facing> facing;
  for (const doc::Object& o : document.objects()) {
    if (!document.isVisible(o.id)) continue;
    const auto part = o.attributes.find("grid_part");
    if (part != o.attributes.end()) {
      if (part->second != "line") continue;
      const auto& line = std::get<doc::GuideLine>(o.recipe.base);
      const gp_Trsf world = document.worldTransform(o);
      const gp_Pnt p = line.point.Transformed(world);
      take(gp_Vec(p.XYZ()).Dot(gp_Vec(h)), p.Z());
      if (line.direction.Transformed(world).IsParallel(n, 1e-9)) facing.push_back({p, QString::fromStdString(o.name)});
      continue;
    }
    if (o.kind() == doc::ObjectKind::Guide || o.kind() == doc::ObjectKind::Annotation || o.isContainer() ||
        o.shape.IsNull()) {
      continue;
    }
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    take(axis == 1 ? x0 : y0, z0);
    take(axis == 1 ? x1 : y1, z1);
  }
  const auto& levels = document.settings().levels;
  for (const doc::FloorLevel& l : levels) {
    zMin = std::min(zMin, l.elevation);
    zMax = std::max(zMax, l.elevation);
  }
  if (facing.empty() && levels.empty()) {
    if (hadGuides) pushGuides();
    return;
  }
  if (hMin > hMax) hMin = -5000, hMax = 5000;
  if (zMin > zMax) zMin = 0, zMax = 3000;
  zMin = std::min(zMin, 0.0);
  const double margin = 0.08 * std::max(hMax - hMin, zMax - zMin) + 1000.0;
  const double depth = workOffset();
  auto at = [&](double hv, double zv) { return gp_Pnt(gp_XYZ(h.XYZ()) * hv + gp_XYZ(n.XYZ()) * depth + gp_XYZ(0, 0, zv)); };
  auto line = [&](const gp_Pnt& a, const gp_Pnt& b, const Quantity_Color& color) {
    Handle(AIS_Shape) ais = new AIS_Shape(straightEdge(a, b));
    ais->SetColor(color);
    ais->Attributes()->SetWireAspect(new Prs3d_LineAspect(color, Aspect_TOL_DOTDASH, 1.0));
    ais->SetInfiniteState(true);  // not part of "fit all"
    context_->Display(ais, AIS_WireFrame, -1, Standard_False);  // -1: never picked
    datums_.push_back(ais);
  };
  auto label = [&](const gp_Pnt& p, const QString& text, bool boxed, Graphic3d_HorizontalTextAlignment ha,
                   Graphic3d_VerticalTextAlignment va) {
    const Handle(AIS_TextLabel) t = viewLabel(text.toStdString());
    t->SetPosition(p);
    t->SetHeight(boxed ? 22 : 16);
    t->SetColor(Quantity_NOC_BLACK);
    t->SetHJustification(ha);
    t->SetVJustification(va);
    t->SetZLayer(Graphic3d_ZLayerId_TopOSD);
    if (boxed) {
      t->SetFontAspect(Font_FA_Bold);
      t->Attributes()->TextAspect()->Aspect()->SetDisplayType(Aspect_TODT_SUBTITLE);
      t->Attributes()->TextAspect()->Aspect()->SetColorSubTitle(Quantity_NOC_WHITE);
    }
    context_->Display(t, 0, -1, Standard_False);
    datums_.push_back(t);
  };
  // Levels: across the whole width, named at the left end.
  const Quantity_Color levelColor(0.15, 0.30, 0.65, Quantity_TOC_RGB);
  const double left = axis == 1 && *lockedView_ == StandardView::Back ? hMax + margin
                      : axis == 2 && *lockedView_ == StandardView::Left ? hMax + margin
                                                                        : hMin - margin;
  for (const doc::FloorLevel& l : levels) {
    line(at(hMin - margin, l.elevation), at(hMax + margin, l.elevation), levelColor);
    const QString name = QStringLiteral("▽%1  %2").arg(QString::fromStdString(l.name),
                                                         QString::fromStdString(units::formatLength(l.elevation, 0)));
    label(at(left, l.elevation), name, false, Graphic3d_HTA_LEFT, Graphic3d_VTA_BOTTOM);
    datumNames_ << QString::fromStdString(l.name);
    datumGuides_.push_back(gp_Lin(at(0, l.elevation), h));
  }
  // Grid lines facing the view: upright, from below GL to above the top.
  const Quantity_Color gridColor(0.35, 0.35, 0.40, Quantity_TOC_RGB);
  for (const Facing& f : facing) {
    const double hv = gp_Vec(f.at.XYZ()).Dot(gp_Vec(h));
    const double bottom = zMin - margin * 0.5, top = zMax + margin * 0.5;
    line(at(hv, bottom), at(hv, top), gridColor);
    label(at(hv, top), f.name, true, Graphic3d_HTA_CENTER, Graphic3d_VTA_BOTTOM);
    datumNames_ << f.name;
    datumGuides_.push_back(gp_Lin(at(hv, 0), gp::DZ()));
  }
  pushGuides();
}

int Viewport::workAxis() const {
  if (!lockedView_) return -1;
  switch (*lockedView_) {
    case StandardView::Top: return 0;
    case StandardView::Front:
    case StandardView::Back: return 1;
    case StandardView::Right:
    case StandardView::Left: return 2;
    default: return -1;
  }
}

gp_Pln Viewport::constructionPlane() const {
  switch (workAxis()) {
    case 0: return gp_Pln(gp_Pnt(0, 0, workOffsets_[0]), gp::DZ());
    case 1: return gp_Pln(gp_Pnt(0, workOffsets_[1], 0), gp::DY());
    case 2: return gp_Pln(gp_Pnt(workOffsets_[2], 0, 0), gp::DX());
    default: return gp_Pln(gp::Origin(), gp::DZ());
  }
}

void Viewport::setWorkOffset(double offset, const QString& name) {
  const int axis = workAxis();
  if (axis < 0 || !std::isfinite(offset)) return;
  workOffsets_[axis] = offset;
  workNames_[axis] = name;
  if (axis == 0) pushGuides();
  syncWorkGrid();  // C9-1 (docs/lanes/ux4.md)
  redraw();
  emit workPlaneChanged();
}

void Viewport::syncWorkGrid() {
  if (view_.IsNull()) return;
  const doc::WorkGrid grid = doc::workGridOf(modeler_.document());
  // 段4: the red / green / blue axis lines stand at the work axis' origin and turn with it (SketchUp's axes).
  const std::string axesKey = std::to_string(grid.axisAngle) + "," + std::to_string(grid.originX) + "," + std::to_string(grid.originY);
  if (axesKey != shownAxes_) {
    shownAxes_ = axesKey;
    gp_Trsf place;
    place.SetTransformation(doc::workAxisFrame(grid), gp_Ax3(gp::XOY()));  // model axes -> work axis
    for (const Handle(AIS_Shape)& axis : axes_) context_->SetLocation(axis, TopLoc_Location(place));
  }
  const bool show = workAxis() == 0 && grid.snap;
  const std::string key = show ? doc::workGridJson(grid) + "@" + std::to_string(workOffsets_[0]) : std::string();
  if (key == shownWorkGrid_) return;
  shownWorkGrid_ = key;
  if (!workGridShape_.IsNull()) context_->Remove(workGridShape_, Standard_False);
  workGridShape_.Nullify();
  workGridLines_ = 0;
  if (!show) return;
  // Over the model with room (at least 30 m around the axis' origin), in the work axis' frame; lifted 1 mm off the
  // work plane so a floor on it does not hide it, while the walls standing on it do.
  const gp_Ax3 frame = doc::workAxisFrame(grid, workOffsets_[0] + 1.0);
  const gp_Trsf toFrame = [&] {
    gp_Trsf t;
    t.SetTransformation(frame);  // world -> frame
    return t;
  }();
  double uMin = -30000, uMax = 30000, vMin = -30000, vMax = 30000;
  for (const auto& [id, entry] : entries_) {
    const doc::Object* o = modeler_.document().find(id);
    if (!o || o->kind() == doc::ObjectKind::Guide || entry.canonicalWorld.IsNull()) continue;
    const Bnd_Box b = geom::exactBounds(entry.canonicalWorld);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    for (int k = 0; k < 4; ++k) {
      const gp_Pnt p = gp_Pnt(k & 1 ? x1 : x0, k & 2 ? y1 : y0, 0).Transformed(toFrame);
      uMin = std::min(uMin, p.X() - 30000), uMax = std::max(uMax, p.X() + 30000);
      vMin = std::min(vMin, p.Y() - 30000), vMax = std::max(vMax, p.Y() + 30000);
    }
  }
  // At most about 400 lines each way: a finer grid is drawn every few nodes (the snap keeps every node).
  constexpr double kMaxLines = 400.0;
  double step = grid.pitch;
  while (std::max(uMax - uMin, vMax - vMin) / step > kMaxLines) step += grid.pitch;
  uMin = std::floor(uMin / step) * step, uMax = std::ceil(uMax / step) * step;
  vMin = std::floor(vMin / step) * step, vMax = std::ceil(vMax / step) * step;
  BRep_Builder builder;
  TopoDS_Compound lines;
  builder.MakeCompound(lines);
  const gp_Trsf fromFrame = toFrame.Inverted();
  const auto add = [&](double u0, double v0, double u1, double v1) {
    builder.Add(lines, straightEdge(gp_Pnt(u0, v0, 0).Transformed(fromFrame), gp_Pnt(u1, v1, 0).Transformed(fromFrame)));
    ++workGridLines_;
  };
  for (double u = uMin; u <= uMax + 1e-6; u += step) add(u, vMin, u, vMax);
  for (double v = vMin; v <= vMax + 1e-6; v += step) add(uMin, v, uMax, v);
  workGridShape_ = new AIS_Shape(lines);
  const Quantity_Color color(0.60, 0.68, 0.80, Quantity_TOC_RGB);  // a light blue: reads on the grey ground and on white floors
  workGridShape_->SetColor(color);
  workGridShape_->Attributes()->SetWireAspect(new Prs3d_LineAspect(color, Aspect_TOL_SOLID, 1.0));
  workGridShape_->SetInfiniteState(true);  // not part of "fit all"
  context_->Display(workGridShape_, AIS_WireFrame, -1, Standard_False);  // -1: never picked
}

double Viewport::workOffset() const {
  const int axis = workAxis();
  return axis < 0 ? 0.0 : workOffsets_[axis];
}

QString Viewport::workOffsetName() const {
  const int axis = workAxis();
  return axis < 0 ? QString() : workNames_[axis];
}

void Viewport::setPerspective(bool perspective) {
  if (view_.IsNull()) return;
  // Perspective is 3D: the fixed view ends (the direction stays).
  if (perspective && lockedView_) {
    if (planCutZ_) setPlanCut(std::nullopt);  // lane uxwalk3: as unlockView
    lockedView_.reset();
    viewLockSwitched();
    emit viewLockChanged();
  }
  view_->Camera()->SetProjectionType(perspective ? Graphic3d_Camera::Projection_Perspective
                                                 : Graphic3d_Camera::Projection_Orthographic);
  view_->Invalidate();
  redraw();
}

bool Viewport::isPerspective() const {
  return !view_.IsNull() && !view_->Camera()->IsOrthographic();
}

void Viewport::fitAll() {
  if (view_.IsNull()) return;
  // V3d's own FitAll() would also include long axes and drawing previews.
  Bnd_Box box;
  for (auto& [id, entry] : entries_) {
    // Guides are 200 m long: they would zoom far out.
    const doc::Object* o = modeler_.document().find(id);
    if (o && o->kind() == doc::ObjectKind::Guide) continue;
    // Lane guispeed1: worked out again only for a shape changed or moved since.
    if (entry.boundsOf.IsNull() || !entry.boundsOf.IsEqual(entry.canonicalWorld)) {
      entry.bounds = geom::exactBounds(entry.canonicalWorld);
      entry.boundsOf = entry.canonicalWorld;
    }
    box.Add(entry.bounds);
  }
  if (!roadHeightPlane_.IsNull()) box.Add(geom::exactBounds(roadHeightPlane_->Shape()));
  if (!neighborHeightEdges_.IsNull()) box.Add(geom::exactBounds(neighborHeightEdges_->Shape()));
  if (!heightDistrictCap_.IsNull()) box.Add(geom::exactBounds(heightDistrictCap_->Shape()));
  for (const auto& overlay : combinedHeightOverlays_)
    if (!overlay.IsNull()) box.Add(geom::exactBounds(overlay->Shape()));
  if (box.IsVoid()) {
    box.Add(gp_Pnt(-2000, -2000, 0));
    box.Add(gp_Pnt(8000, 8000, 3000));
  }
  view_->FitAll(box, 0.08, Standard_False);
  view_->ZFitAll();
  redraw();
}

// By the corners alone (the bounds of every shape took 0.1 s): fitAll() follows once all of it is there.
void Viewport::fitModel() {
  if (view_.IsNull()) return;
  const doc::Document& document = modeler_.document();
  Bnd_Box box;
  for (const doc::Object& o : document.objects())
    if (!o.shape.IsNull() && !o.isContainer() && o.kind() != doc::ObjectKind::Guide && document.isVisible(o.id))
      for (TopExp_Explorer at(document.worldShape(o), TopAbs_VERTEX); at.More(); at.Next()) box.Add(BRep_Tool::Pnt(TopoDS::Vertex(at.Current())));
  if (!box.IsVoid()) fitBox(box, 0.08);
}

void Viewport::fitWhenCropped() {
  if (view_.IsNull()) return;
  Bnd_Box box;
  for (const auto& [id, entry] : entries_)
    if (const doc::Object* o = modeler_.document().find(id); o && o->kind() != doc::ObjectKind::Guide && o->kind() != doc::ObjectKind::Annotation)
      box.Add(geom::exactBounds(entry.canonicalWorld));
  if (box.IsVoid()) return;
  const gp_Pnt a = box.CornerMin(), b = box.CornerMax();
  for (int i = 0; i < 8; ++i) {
    const snap::ScreenPoint p = project(gp_Pnt(i & 1 ? b.X() : a.X(), i & 2 ? b.Y() : a.Y(), i & 4 ? b.Z() : a.Z()));
    if (p.x < 0 || p.y < 0 || p.x > width() || p.y > height()) return fitAll();
  }
}

bool Viewport::fitWhenOutOfView(const doc::ObjectId& id) {
  if (view_.IsNull() || !isVisible()) return false;
  const TopoDS_Shape shape = modeler_.document().worldShape(id);
  if (shape.IsNull()) return false;
  // The outline only: drawn round things already there, the face has their outlines as holes, and those are in view.
  TopoDS_Shape outline = shape;
  if (const TopExp_Explorer face(shape, TopAbs_FACE); face.More()) outline = BRepTools::OuterWire(TopoDS::Face(face.Current()));
  int corners = 0, seen = 0;
  for (TopExp_Explorer at(outline, TopAbs_VERTEX); at.More(); at.Next()) {
    const snap::ScreenPoint p = project(BRep_Tool::Pnt(TopoDS::Vertex(at.Current())));
    ++corners;
    if (p.x >= 0 && p.y >= 0 && p.x <= width() && p.y <= height()) ++seen;
  }
  // Each corner is met once for each of its two edges.
  if (corners == 0 || seen > 2) return false;
  // Not fitAll(): it counts what is displayed, and the one just made may not be yet. The model itself is asked.
  const doc::Document& document = modeler_.document();
  Bnd_Box box = geom::exactBounds(shape);
  for (const doc::Object& o : document.objects())
    if (!o.isContainer() && o.kind() != doc::ObjectKind::Guide && o.kind() != doc::ObjectKind::Annotation && document.isVisible(o.id))
      box.Add(geom::exactBounds(document.worldShape(o)));
  view_->FitAll(box, 0.08, Standard_False);
  view_->ZFitAll();
  redraw();
  return true;
}

void Viewport::fitObjects(const std::vector<doc::ObjectId>& ids) {
  if (view_.IsNull()) return;
  Bnd_Box box;
  for (const auto& id : ids) {
    for (const doc::ObjectId& leaf : modeler_.document().subtree(id)) {
      box.Add(geom::exactBounds(modeler_.document().worldShape(leaf)));
    }
  }
  if (box.IsVoid()) {
    fitAll();
    return;
  }
  view_->FitAll(box, 0.15, Standard_False);
  view_->ZFitAll();
  redraw();
}

void Viewport::fitBox(const Bnd_Box& box, double margin) {  // lane smalltools
  if (view_.IsNull() || box.IsVoid()) return;
  view_->FitAll(box, margin, Standard_False);
  view_->ZFitAll();
  redraw();
}

void Viewport::storeCamera(doc::CameraState& state) const {
  if (view_.IsNull()) return;
  const Handle(Graphic3d_Camera)& c = view_->Camera();
  // Lane uxwalk1: fitted to a flat model from above (the site alone), OCCT puts the eye on the point looked at. The two say the
  // direction of the view in the file, so the eye is kept off it.
  gp_Pnt eye = c->Eye();
  if (eye.Distance(c->Center()) < 1.0) eye = c->Center().Translated(gp_Vec(c->Direction()).Multiplied(-10000.0));
  state.eye = {eye.X(), eye.Y(), eye.Z()};
  state.target = {c->Center().X(), c->Center().Y(), c->Center().Z()};
  state.up = {c->Up().X(), c->Up().Y(), c->Up().Z()};
  state.perspective = !c->IsOrthographic();
  state.scale = c->Scale();
}

void Viewport::restoreCamera(const doc::CameraState& state) {
  if (view_.IsNull()) return;
  // A saved camera is a view of its own: the fixed view ends, and its cut with it (lane uxwalk3: another file opened from a plan
  // showed in 3D with everything over the old plan's cut gone, and nothing said why).
  if (planCutZ_) setPlanCut(std::nullopt);
  if (lockedView_) {
    lockedView_.reset();
    viewLockSwitched();
    emit viewLockChanged();
  }
  const Handle(Graphic3d_Camera)& c = view_->Camera();
  c->SetProjectionType(state.perspective ? Graphic3d_Camera::Projection_Perspective
                                         : Graphic3d_Camera::Projection_Orthographic);
  gp_Pnt eye(state.eye[0], state.eye[1], state.eye[2]);
  const gp_Pnt target(state.target[0], state.target[1], state.target[2]);
  const gp_Dir up(state.up[0], state.up[1], state.up[2]);
  // Lane uxwalk1: a file saved with the eye on the target (see storeCamera): the plan it was (up along the ground), else level.
  if (eye.Distance(target) < 1.0)
    eye = target.Translated(std::abs(up.Z()) < 0.5 ? gp_Vec(0, 0, 10000) : gp_Vec(0, -10000, 0));
  c->SetEyeAndCenter(eye, target);
  c->SetUp(up);
  if (state.scale > 0) {
    c->SetScale(state.scale);
    view_->ZFitAll();
    view_->Invalidate();
    redraw();
  } else {
    fitAll();
  }
}

}  // namespace sbr::app
