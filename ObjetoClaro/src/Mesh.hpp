#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace claro {

struct Vec3 { double x, y, z; };
Vec3 operator+(Vec3 a, Vec3 b);
Vec3 operator-(Vec3 a, Vec3 b);
Vec3 operator*(Vec3 a, double scale);
Vec3 ScaleAxes(Vec3 value, Vec3 factors);
Vec3 RotateAbout(Vec3 point,Vec3 pivot,int axis,double degrees);
std::optional<Vec3> ResizeDimensions(Vec3 current, int axis, double meters, bool proportional);
double Dot(Vec3 a, Vec3 b);
Vec3 Cross(Vec3 a, Vec3 b);
Vec3 Unit(Vec3 a);

struct Surface {
    double r = .65, g = .69, b = .72;
    std::wstring name;
    int projectIndex = 0;
    bool textured = false;
    std::vector<char> png;
    std::vector<std::uint32_t> preview;
    int previewWidth = 0, previewHeight = 0;
    std::vector<std::vector<std::uint32_t>> mipmaps;
    std::string picture;
    std::string externalTexture;
    double width = 1, height = 1;
    int textureMask = 0;
};
struct Point2 { double x, y; };
Vec3 ScreenDrag(Vec3 right,Vec3 up,double scale,Point2 delta,int axis);
struct TextureRotation {
    double cosine, sine;
    explicit TextureRotation(int degrees);
    std::array<Point2,3> Apply(const std::array<Point2,3>& uv) const;
};
struct Triangle {
    std::array<unsigned, 3> v;
    int material;
    std::array<Point2, 3> uv{};
    bool mapped = false;
    std::array<std::uint32_t,3> normals{};
};
std::uint32_t PackNormal(Vec3 normal);
Vec3 UnpackNormal(std::uint32_t normal);
struct Piece {
    std::vector<Vec3> vertices;
    std::vector<Triangle> faces;
    unsigned sourceObject = 0;
};
struct Model {
    std::vector<Piece> pieces;
    std::map<int, Surface> colors;
    std::vector<Vec3> hotspots;
    std::optional<double> sourceMetersPerUnit;
    std::wstring sourceUnit;
    std::wstring sourceFormat;
    std::wstring sourceExtension;
};
struct Bounds { Vec3 low, high; };
struct Line {
    Point2 a, b;
    unsigned group = 0;
    int rgb = -1;
    bool decoration = false, annotation = false, filled = false;
};
struct DrawingFill { std::array<Point2,4> corners; unsigned group; int rgb; };
std::vector<DrawingFill> DrawingFills(const std::vector<Line>& lines);
Point2 ConstrainDirection(Point2 start, Point2 end, int divisions);
std::optional<std::vector<Point2>> JoinDrawingLines(const std::vector<Line>& lines, double tolerance);
std::vector<Line> HatchOutline(const std::vector<Point2>& outline, unsigned group);
enum class HatchPattern { Solid, Diagonal, Horizontal, Vertical, Crossed };
std::vector<Line> HatchRegion(const std::vector<Line>& drawing, Point2 seed, double tolerance, unsigned group,
    HatchPattern pattern=HatchPattern::Diagonal);
std::optional<Point2> ExtendEndpoint(Point2 start, Point2 end, Line limit);
struct DrawingLabel { Point2 at; double height; std::string text; };
using Symbols = std::array<std::vector<Line>, 3>;
// The first ring is the exterior. The remaining rings are holes.
using FillPolygon = std::vector<std::vector<Point2>>;
using SymbolFills = std::array<std::vector<FillPolygon>, 3>;
enum class Symbol { Top, Front, Side };
enum class Detail { Original = 0, Light = 40, Balanced = 70, Maximum = 90 };

std::size_t Count(const std::vector<Piece>& pieces);
Bounds Measure(const std::vector<Piece>& pieces);
bool Equivalent(const Model& a, const Model& b);
std::vector<Piece> SplitShells(Piece source);
Piece Simplify(const Piece& source, Detail level, std::wstring_view sourceFormat = {});
Vec3 Orthographic(Vec3 p, Symbol projection);
std::vector<Line> MakeSymbol(const std::vector<Piece>& mesh, bool silhouette, Symbol projection,
    std::vector<FillPolygon>* fill = nullptr, bool refined = false);
Vec3 Dimensions(const Bounds& bounds);
std::string Script2D(const std::vector<Line>& lines, const Bounds& bounds, const std::vector<Vec3>& hotspots,
    const Symbols* saved = nullptr, const SymbolFills* coverage = nullptr,bool projectFill = false);
std::string Script3D(const std::vector<Piece>& pieces, const Bounds& bounds, const std::vector<Vec3>& hotspots,
                     const std::map<int, Surface>& surfaces, bool elevationSilhouette = false,bool displayControls = false,
                     const Symbols* saved = nullptr,const SymbolFills* coverage = nullptr);
std::string SettingsScript(const std::map<int, Surface>& surfaces, Vec3 original,
    const std::string& symbolPicture = {},bool projectFill = false,const std::string& introduction = {});
std::string ParameterScript(Vec3 original,bool displayControls = false);
void MakeMipmaps(Surface& surface);
std::string Dxf(const std::vector<Line>& lines, const std::vector<DrawingLabel>& labels = {},
    const std::vector<Line>& guides = {});
std::string DxfSheet(const Symbols& views, const Model* solid = nullptr,
    const std::vector<Line>* axonometric = nullptr);
std::vector<Piece> SelectRegion(const std::vector<Piece>& pieces, const Bounds& region);
bool PieceInRegion(const Piece& piece, const Bounds& region);

struct Projected { double x, y, z, inverseW = 1.; };
struct Canvas {
    int width, height;
    std::vector<float> depths;
    std::vector<int> owners;
    std::vector<int> materials;
    std::vector<std::uint32_t> pixels;

    Canvas(int width, int height, bool pickMaterials = false);
    void Draw(Projected a, Projected b, Projected c, int owner, std::uint32_t color = 0,
              const Surface* texture = nullptr, const std::array<Point2, 3>& uv = {}, double light = 1,
              int left = 0, int right = 0, int material = 0, bool highlighted = false);
};

} // namespace claro
