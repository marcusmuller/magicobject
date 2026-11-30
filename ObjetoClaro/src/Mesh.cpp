#include "Mesh.hpp"
#include "ObjectFields.hpp"
#include "DxfTemplate.hpp"

#include <clipper2/clipper.h>
#include <meshoptimizer.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <iomanip>
#include <limits>
#include <locale>
#include <numeric>
#include <set>
#include <sstream>
#include <tuple>
#include <unordered_map>

namespace claro {

Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 operator*(Vec3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
Vec3 ScaleAxes(Vec3 value, Vec3 factors)
{
    return {value.x * factors.x, value.y * factors.y, value.z * factors.z};
}

std::optional<Vec3> ResizeDimensions(Vec3 current, int axis, double meters, bool proportional)
{
    constexpr double Vec3::* axes[]{&Vec3::x, &Vec3::y, &Vec3::z};
    if (axis < 0 || axis >= 3 || !std::isfinite(meters) || meters < .001)
        return std::nullopt;
    const auto member = axes[axis];
    if (proportional) {
        if (current.*member <= 0)
            return std::nullopt;
        current = current * (meters / (current.*member));
    } else {
        current.*member = meters;
    }
    for (const auto component : axes)
        if (!std::isfinite(current.*component) || current.*component < .001 - 1e-12 ||
                current.*component > 10000000.)
            return std::nullopt;
    return current;
}
double Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 Cross(Vec3 a, Vec3 b) { return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x}; }
Vec3 Unit(Vec3 a)
{
    const double length = std::sqrt(Dot(a, a));
    return length > 0 ? a * (1 / length) : Vec3{};
}

Vec3 RotateAbout(Vec3 point,Vec3 pivot,int axis,double degrees)
{
    const auto radians=degrees*(3.141592653589793/180.);
    const Vec3 normal=axis==1 ? Vec3{1,0,0} : axis==2 ? Vec3{0,1,0} : Vec3{0,0,1};
    const auto offset=point-pivot;
    const auto c=std::cos(radians);
    return pivot+offset*c+Cross(normal,offset)*std::sin(radians)+normal*(Dot(normal,offset)*(1-c));
}

Vec3 ScreenDrag(Vec3 right,Vec3 up,double scale,Point2 delta,int axis)
{
    if (scale<1e-12)
        return {};
    if (!axis)
        return right*(delta.x/scale)-up*(delta.y/scale);
    const Vec3 direction=axis==1 ? Vec3{1,0,0} : axis==2 ? Vec3{0,1,0} : Vec3{0,0,1};
    const auto x=Dot(direction,right), y=-Dot(direction,up);
    const auto length=x*x+y*y;
    return length<1e-8 ? Vec3{} : direction*((delta.x*x+delta.y*y)/(length*scale));
}

std::optional<std::vector<Point2>> JoinDrawingLines(const std::vector<Line>& lines, double tolerance)
{
    if (lines.empty())
        return std::nullopt;
    const auto near = [=](Point2 a, Point2 b) { return std::hypot(a.x - b.x, a.y - b.y) <= tolerance; };
    std::deque<Point2> chain{lines.front().a, lines.front().b};
    std::vector<bool> used(lines.size());
    used[0] = true;
    for (std::size_t n = 1; n < lines.size(); ++n) {
        bool attached = false;
        for (std::size_t i = 1; i < lines.size() && !attached; ++i) {
            if (used[i])
                continue;
            const auto [a,b] = std::pair{lines[i].a, lines[i].b};
            if (near(chain.back(), a))
                chain.push_back(b);
            else if (near(chain.back(), b))
                chain.push_back(a);
            else if (near(chain.front(), b))
                chain.push_front(a);
            else if (near(chain.front(), a))
                chain.push_front(b);
            else
                continue;
            used[i] = attached = true;
        }
        if (!attached)
            return std::nullopt;
    }
    if (near(chain.front(), chain.back()))
        chain.back() = chain.front();
    return std::vector<Point2>(chain.begin(), chain.end());
}

static std::vector<Line> HatchContours(const std::vector<std::vector<Point2>>& contours,unsigned group,Point2 direction)
{
    const auto& outline = contours.front();
    if (outline.size() < 4 || outline.front().x != outline.back().x || outline.front().y != outline.back().y)
        return {};
    const auto height = [=](Point2 p) { return p.y*direction.x-p.x*direction.y; };
    const auto along = [=](Point2 p) { return p.x*direction.x+p.y*direction.y; };
    const auto sample = [=](double x,double y) {
        return Point2{x*direction.x-y*direction.y,x*direction.y+y*direction.x};
    };
    const auto [lo, hi] = std::minmax_element(outline.begin(), outline.end(),
        [&](Point2 a, Point2 b) { return height(a) < height(b); });
    std::vector<Line> result;
    const auto span = height(*hi) - height(*lo);
    if (span <= 0.)
        return result;
    for (int i = 1; i <= 24; ++i) {
        const auto y = height(*lo) + span * i / 25.;
        std::vector<double> crossings;
        for (const auto& contour : contours) {
            for (std::size_t j = 1; j < contour.size(); ++j) {
                const auto a = contour[j-1], b = contour[j];
                const auto ya = height(a), yb = height(b);
                if ((ya <= y && yb > y) || (yb <= y && ya > y))
                    crossings.push_back(along(a)+(y-ya)*(along(b)-along(a))/(yb-ya));
            }
        }
        std::sort(crossings.begin(), crossings.end());
        for (std::size_t j = 1; j < crossings.size(); j += 2)
            if (crossings[j] > crossings[j-1])
                result.push_back({sample(crossings[j-1],y),sample(crossings[j],y),group,-1,true});
    }
    return result;
}

std::vector<Line> HatchOutline(const std::vector<Point2>& outline, unsigned group)
{
    constexpr double d=.7071067811865475;
    return HatchContours({outline},group,{d,d});
}

static double Cross2(Point2 a, Point2 b) { return a.x*b.y - a.y*b.x; }
static Point2 Difference(Point2 a, Point2 b) { return {a.x-b.x, a.y-b.y}; }
static Point2 Along(Point2 a, Point2 b, double t) { return {a.x + (b.x-a.x)*t, a.y + (b.y-a.y)*t}; }

TextureRotation::TextureRotation(int degrees)
{
    const double radians = -(degrees%360) * (3.141592653589793/180.);
    cosine=std::cos(radians);
    sine=std::sin(radians);
}

std::array<Point2,3> TextureRotation::Apply(const std::array<Point2,3>& uv) const
{
    std::array<Point2,3> rotated;
    for (std::size_t i=0; i<uv.size(); ++i) {
        const auto u=uv[i].x-.5, v=uv[i].y-.5;
        rotated[i]={.5+u*cosine-v*sine,.5+u*sine+v*cosine};
    }
    return rotated;
}

std::vector<DrawingFill> DrawingFills(const std::vector<Line>& lines)
{
    std::map<unsigned,std::vector<const Line*>> groups;
    for (const auto& line : lines)
        if (line.filled && line.group && line.a.y!=line.b.y)
            groups[line.group].push_back(&line);
    std::vector<DrawingFill> fills;
    // Sweep between glyph vertices. Winding restores the counters in letters like A and O.
    for (const auto& [id,edges] : groups) {
        std::vector<double> heights;
        for (const auto* edge : edges) {
            heights.push_back(edge->a.y);
            heights.push_back(edge->b.y);
        }
        std::sort(heights.begin(),heights.end());
        heights.erase(std::unique(heights.begin(),heights.end()),heights.end());
        auto xAt = [](const Line& edge,double y) {
            return edge.a.x+(edge.b.x-edge.a.x)*(y-edge.a.y)/(edge.b.y-edge.a.y);
        };
        for (std::size_t i=1; i<heights.size(); ++i) {
            const auto lo = heights[i-1], hi = heights[i], mid = (lo+hi)*.5;
            std::vector<std::pair<double,const Line*>> crossings;
            for (const auto* edge : edges)
                if (mid>std::min(edge->a.y,edge->b.y) && mid<std::max(edge->a.y,edge->b.y))
                    crossings.emplace_back(xAt(*edge,mid),edge);
            std::sort(crossings.begin(),crossings.end(),[](const auto& a,const auto& b) { return a.first<b.first; });
            int winding = 0;
            const Line* left = nullptr;
            for (const auto& [x,edge] : crossings) {
                const int previous = winding;
                winding += edge->b.y>edge->a.y ? 1 : -1;
                if (!previous)
                    left = edge;
                if (!winding && x>xAt(*left,mid))
                    fills.push_back({{{{xAt(*left,lo),lo},{xAt(*edge,lo),lo},{xAt(*edge,hi),hi},
                        {xAt(*left,hi),hi}}},id,left->rgb});
            }
        }
    }
    return fills;
}

Point2 ConstrainDirection(Point2 start, Point2 end, int divisions)
{
    const auto v = Difference(end,start);
    const auto step = 6.283185307179586 / divisions;
    const auto angle = std::round(std::atan2(v.y,v.x)/step)*step;
    const auto x = std::cos(angle), y = std::sin(angle);
    const auto length = v.x*x + v.y*y;
    return {start.x+length*x,start.y+length*y};
}

static std::optional<Point2> Intersection(Line a, Line b)
{
    const auto u = Difference(a.b, a.a), v = Difference(b.b, b.a), delta = Difference(b.a, a.a);
    const double det = Cross2(u,v);
    if (std::abs(det) <= 1e-12 * std::hypot(u.x,u.y) * std::hypot(v.x,v.y))
        return std::nullopt;
    return Point2{Cross2(delta,v)/det, Cross2(delta,u)/det};
}

std::optional<Point2> ExtendEndpoint(Point2 start, Point2 end, Line limit)
{
    const auto hit = Intersection({start,end}, limit);
    if (!hit || hit->x <= 1. + 1e-8 || hit->y < -1e-8 || hit->y > 1. + 1e-8)
        return std::nullopt;
    return Along(start,end,hit->x);
}

static bool InsideContour(const std::vector<Point2>& contour, Point2 seed)
{
    bool inside = false;
    for (std::size_t i = 1; i < contour.size(); ++i) {
        const auto a = contour[i-1], b = contour[i];
        if ((a.y > seed.y) != (b.y > seed.y) &&
            seed.x < a.x + (seed.y-a.y)*(b.x-a.x)/(b.y-a.y))
            inside = !inside;
    }
    return inside;
}

std::vector<Line> HatchRegion(const std::vector<Line>& drawing,Point2 seed,double tolerance,unsigned group,
    HatchPattern pattern)
{
    struct Edge { Line line; std::vector<double> cuts; };
    std::vector<Edge> edges;
    for (auto line : drawing) {
        if (line.decoration || std::hypot(line.a.x-line.b.x,line.a.y-line.b.y) < tolerance)
            continue;
        if (line.a.x > line.b.x)
            std::swap(line.a,line.b);
        edges.push_back({line,{0,1}});
    }
    std::sort(edges.begin(),edges.end(),[](const Edge& a,const Edge& b) { return a.line.a.x < b.line.a.x; });
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const auto a = edges[i].line;
        for (std::size_t j = i+1; j < edges.size() && edges[j].line.a.x <= a.b.x + tolerance; ++j) {
            const auto b = edges[j].line;
            if (std::max(a.a.y,a.b.y) + tolerance < std::min(b.a.y,b.b.y) ||
                std::max(b.a.y,b.b.y) + tolerance < std::min(a.a.y,a.b.y))
                continue;
            if (const auto hit = Intersection(a,b); hit && hit->x >= -1e-8 && hit->x <= 1.+1e-8 &&
                    hit->y >= -1e-8 && hit->y <= 1.+1e-8) {
                edges[i].cuts.push_back(std::clamp(hit->x,0.,1.));
                edges[j].cuts.push_back(std::clamp(hit->y,0.,1.));
            }
        }
    }
    using Grid = std::pair<long long,long long>;
    std::map<Grid,int> grid;
    std::vector<Point2> nodes;
    std::vector<std::vector<int>> neighbors;
    auto node = [&](Point2 p) {
        const auto x = std::llround((p.x-seed.x)/tolerance), y = std::llround((p.y-seed.y)/tolerance);
        for (int dx=-1; dx<=1; ++dx)
            for (int dy=-1; dy<=1; ++dy) {
                const auto found = grid.find({x+dx,y+dy});
                if (found != grid.end()) {
                    const auto q = nodes[found->second];
                    if (std::hypot(q.x-p.x,q.y-p.y) <= tolerance)
                        return found->second;
                }
            }
        const auto id = static_cast<int>(nodes.size());
        grid[{x,y}] = id;
        nodes.push_back(p);
        neighbors.emplace_back();
        return id;
    };
    std::set<std::pair<int,int>> links;
    for (auto& edge : edges) {
        std::sort(edge.cuts.begin(),edge.cuts.end());
        int a = node(edge.line.a);
        for (std::size_t i=1; i<edge.cuts.size(); ++i) {
            const int b = node(Along(edge.line.a,edge.line.b,edge.cuts[i]));
            if (a != b && links.emplace(std::min(a,b),std::max(a,b)).second) {
                neighbors[a].push_back(b);
                neighbors[b].push_back(a);
            }
            a = b;
        }
    }
    for (std::size_t i=0; i<nodes.size(); ++i) {
        const auto center = nodes[i];
        auto angle = [&](int q) { return std::atan2(nodes[q].y-center.y,nodes[q].x-center.x); };
        std::sort(neighbors[i].begin(),neighbors[i].end(),[&](int a,int b){ return angle(a)<angle(b); });
    }
    std::vector<std::pair<double,std::vector<Point2>>> faces;
    std::set<std::pair<int,int>> visited;
    for (int from=0; from<static_cast<int>(nodes.size()); ++from) {
        for (const auto to : neighbors[from]) {
            std::vector<Point2> contour;
            auto a=from, b=to;
            double area=0.;
            while (visited.emplace(a,b).second) {
                contour.push_back(nodes[a]);
                area += Cross2(Difference(nodes[a],seed),Difference(nodes[b],seed));
                const auto& next = neighbors[b];
                const auto reverse = std::find(next.begin(),next.end(),a)-next.begin();
                a=b;
                b=next[(reverse+next.size()-1)%next.size()];
            }
            if (a==from && b==to && area > tolerance*tolerance && contour.size()>=3) {
                contour.push_back(contour.front());
                faces.emplace_back(area,std::move(contour));
            }
        }
    }
    std::sort(faces.begin(),faces.end(),[](const auto& a,const auto& b){ return a.first<b.first; });
    const auto outer = std::find_if(faces.begin(),faces.end(),[&](const auto& face){ return InsideContour(face.second,seed); });
    if (outer==faces.end())
        return {};
    std::vector<std::vector<Point2>> contours{outer->second};
    for (auto it=std::make_reverse_iterator(outer); it!=faces.rend(); ++it) {
        const auto& candidate = it->second;
        if (!std::all_of(candidate.begin(),candidate.end(),[&](Point2 p){ return InsideContour(outer->second,p); }))
            continue;
        if (std::none_of(contours.begin()+1,contours.end(),[&](const auto& hole){ return InsideContour(hole,candidate.front()); }))
            contours.push_back(candidate);
    }
    if (pattern==HatchPattern::Solid) {
        std::vector<Line> boundary;
        for (std::size_t i=0; i<contours.size(); ++i) {
            const auto& contour=contours[i];
            for (std::size_t j=1; j<contour.size(); ++j)
                boundary.push_back({contour[i ? j : j-1],contour[i ? j-1 : j],group,-1,true,false,true});
        }
        return boundary;
    }
    constexpr double d=.7071067811865475;
    const auto direction=pattern==HatchPattern::Horizontal ? Point2{1,0} :
        pattern==HatchPattern::Vertical ? Point2{0,1} : Point2{d,d};
    auto result=HatchContours(contours,group,direction);
    if (pattern==HatchPattern::Crossed) {
        auto crossing=HatchContours(contours,group,{d,-d});
        result.insert(result.end(),crossing.begin(),crossing.end());
    }
    return result;
}

std::size_t Count(const std::vector<Piece>& pieces)
{
    std::size_t count = 0;
    for (const auto& piece : pieces)
        count += piece.faces.size();
    return count;
}

Bounds Measure(const std::vector<Piece>& pieces)
{
    const double inf = std::numeric_limits<double>::infinity();
    Bounds result{{inf, inf, inf}, {-inf, -inf, -inf}};
    for (const auto& piece : pieces) {
        for (const auto& v : piece.vertices) {
            result.low = {std::min(result.low.x, v.x), std::min(result.low.y, v.y), std::min(result.low.z, v.z)};
            result.high = {std::max(result.high.x, v.x), std::max(result.high.y, v.y), std::max(result.high.z, v.z)};
        }
    }
    return result;
}

bool Equivalent(const Model& a, const Model& b)
{
    auto close = [](double x, double y) { return std::abs(x - y) < 1e-7; };
    auto samePoint = [&](Vec3 x, Vec3 y) { return close(x.x, y.x) && close(x.y, y.y) && close(x.z, y.z); };
    if (a.pieces.size() != b.pieces.size() || a.colors.size() != b.colors.size() ||
        a.hotspots.size() != b.hotspots.size())
        return false;
    if (!std::equal(a.hotspots.begin(), a.hotspots.end(), b.hotspots.begin(), samePoint))
        return false;
    for (std::size_t i = 0; i < a.pieces.size(); ++i) {
        const auto& x = a.pieces[i];
        const auto& y = b.pieces[i];
        if (x.faces.size() != y.faces.size() || x.vertices.size() != y.vertices.size() ||
            !std::equal(x.vertices.begin(), x.vertices.end(), y.vertices.begin(), samePoint))
            return false;
        for (std::size_t j = 0; j < x.faces.size(); ++j) {
            const auto& f = x.faces[j];
            const auto& g = y.faces[j];
            if (f.v != g.v || f.material != g.material || f.mapped != g.mapped)
                return false;
            if (f.mapped && !std::equal(f.uv.begin(), f.uv.end(), g.uv.begin(), [&](Point2 u, Point2 v) {
                return close(u.x, v.x) && close(u.y, v.y);
            }))
                return false;
        }
    }
    for (const auto& [id, x] : a.colors) {
        const auto found = b.colors.find(id);
        if (found == b.colors.end())
            return false;
        const auto& y = found->second;
        if (x.name != y.name || x.projectIndex != y.projectIndex || x.textured != y.textured ||
            x.png != y.png || x.textureMask != y.textureMask || !close(x.width, y.width) || !close(x.height, y.height) ||
            !close(x.r, y.r) || !close(x.g, y.g) || !close(x.b, y.b))
            return false;
    }
    return true;
}

static Piece Compact(const std::vector<Vec3>& vertices, const std::vector<Triangle>& faces)
{
    Piece result;
    std::unordered_map<unsigned, unsigned> remap;
    for (auto face : faces) {
        for (auto& index : face.v) {
            auto [it, inserted] = remap.try_emplace(index, static_cast<unsigned>(result.vertices.size()));
            if (inserted)
                result.vertices.push_back(vertices[index]);
            index = it->second;
        }
        result.faces.push_back(face);
    }
    return result;
}

std::vector<Piece> SplitShells(Piece source)
{
    using Position = std::array<double, 3>;
    std::map<Position, unsigned> unique;
    std::vector<unsigned> parents(source.vertices.size());
    std::vector<unsigned> welded(source.vertices.size());
    std::iota(parents.begin(), parents.end(), 0);
    for (unsigned i = 0; i < source.vertices.size(); ++i) {
        const auto v = source.vertices[i];
        welded[i] = unique.try_emplace({v.x, v.y, v.z}, i).first->second;
    }
    auto root = [&](unsigned i) {
        while (parents[i] != i) {
            parents[i] = parents[parents[i]];
            i = parents[i];
        }
        return i;
    };
    std::vector<Triangle> valid;
    for (auto f : source.faces) {
        for (auto& i : f.v)
            i = welded[i];
        const auto normal = Cross(source.vertices[f.v[1]] - source.vertices[f.v[0]],
                                  source.vertices[f.v[2]] - source.vertices[f.v[0]]);
        if (Dot(normal, normal) <= 1e-32)
            continue;
        parents[root(f.v[1])] = root(f.v[0]);
        parents[root(f.v[2])] = root(f.v[0]);
        valid.push_back(f);
    }
    std::map<unsigned, std::vector<Triangle>> shells;
    for (const auto& f : valid)
        shells[root(f.v[0])].push_back(f);
    std::vector<Piece> result;
    result.reserve(shells.size());
    for (const auto& entry : shells) {
        result.push_back(Compact(source.vertices, entry.second));
        result.back().sourceObject=source.sourceObject;
    }
    return result;
}

std::uint32_t PackNormal(Vec3 normal)
{
    if (!std::isfinite(normal.x) || !std::isfinite(normal.y) || !std::isfinite(normal.z) || Dot(normal,normal)<1e-16)
        return 0;
    normal=Unit(normal);
    const auto encode=[](double x) { return std::uint32_t(std::lround(std::clamp(x,-1.,1.)*511.+512.)); };
    return encode(normal.x)|(encode(normal.y)<<10)|(encode(normal.z)<<20);
}

Vec3 UnpackNormal(std::uint32_t normal)
{
    const auto decode=[](unsigned x) { return (double(x&1023u)-512.)/511.; };
    return normal ? Unit({decode(normal),decode(normal>>10),decode(normal>>20)}) : Vec3{};
}

Piece Simplify(const Piece& source, Detail level, std::wstring_view sourceFormat)
{
    if (level == Detail::Original || source.faces.size() < 8)
        return source;
    const bool sketchUp = sourceFormat.rfind(L"SKP",0)==0;
    const auto reduction = std::clamp(static_cast<int>(level),0,static_cast<int>(Detail::Maximum));
    constexpr int presets[] = {0,40,70,90};
    constexpr float tolerances[] = {0.f,.006f,.018f,.048f};
    const auto upper = std::max(1,static_cast<int>(std::lower_bound(std::begin(presets),std::end(presets),
        reduction)-std::begin(presets)));
    const auto fraction = static_cast<float>(reduction-presets[upper-1])/(presets[upper]-presets[upper-1]);
    const float error = tolerances[upper-1]+fraction*(tolerances[upper]-tolerances[upper-1]);
    const double ratio = (100-reduction)/100.;
    const auto origin = source.vertices.front();
    std::set<unsigned> extremal;
    for (const auto axis : {&Vec3::x, &Vec3::y, &Vec3::z}) {
        const auto [low, high] = std::minmax_element(source.vertices.begin(), source.vertices.end(),
            [axis](const Vec3& a, const Vec3& b) { return a.*axis < b.*axis; });
        if ((*low).*axis == (*high).*axis)
            continue;
        extremal.insert(static_cast<unsigned>(low - source.vertices.begin()));
        extremal.insert(static_cast<unsigned>(high - source.vertices.begin()));
    }
    std::map<std::pair<int, bool>, std::vector<const Triangle*>> groups;
    for (const auto& f : source.faces)
        groups[{f.material, f.mapped}].push_back(&f);
    std::vector<Triangle> faces;
    for (const auto& [group, input] : groups) {
        const auto [material, mapped] = group;
        std::vector<unsigned> indices, originalVertex, normals;
        std::vector<unsigned char> locks;
        std::vector<Point2> coordinates;
        std::vector<float> positions, uv;
        std::map<std::tuple<unsigned, long long, long long,std::uint32_t>, unsigned> vertices;
        for (const auto* face : input) {
            for (int i = 0; i < 3; ++i) {
                const auto index = face->v[i];
                const auto t = face->uv[i];
                const auto precision=sketchUp ? 1e5 : 1e7;
                const auto key = std::make_tuple(index, std::llround(t.x * precision), std::llround(t.y * precision),face->normals[i]);
                const auto [found, inserted] = vertices.try_emplace(key, static_cast<unsigned>(originalVertex.size()));
                if (inserted) {
                    const auto v = source.vertices[index] - origin;
                    positions.insert(positions.end(), {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)});
                    uv.insert(uv.end(), {static_cast<float>(t.x), static_cast<float>(t.y)});
                    coordinates.push_back(t);
                    originalVertex.push_back(index);
                    normals.push_back(face->normals[i]);
                    locks.push_back(extremal.count(index) ? meshopt_SimplifyVertex_Lock : 0);
                }
                indices.push_back(found->second);
            }
        }
        std::vector<unsigned> simplified(indices.size());
        const auto target = std::max<std::size_t>(2, static_cast<std::size_t>(indices.size() / 3 * ratio)) * 3;
        std::size_t count = 0;
        if (target < indices.size()) {
            constexpr float weights[] = {.35f, .35f};
            count = meshopt_simplifyWithAttributes(simplified.data(), indices.data(), indices.size(),
                positions.data(), originalVertex.size(), 3 * sizeof(float), mapped ? uv.data() : nullptr,
                mapped ? 2 * sizeof(float) : 0, weights, mapped ? 2 : 0, locks.data(), target, error,
                meshopt_SimplifyLockBorder);
            const bool stalledCollada = sourceFormat == L"DAE" && mapped && count >= indices.size() * .98;
            const bool denseFbx = sourceFormat == L"FBX" && reduction>70;
            if ((sketchUp && reduction>=40 || stalledCollada || denseFbx) && count>target*(denseFbx ? 1.1 : 1.25)) {
                std::vector<unsigned> relaxed(indices.size());
                const auto retry=[&](unsigned options) {
                    const auto reduced=meshopt_simplifyWithAttributes(relaxed.data(),indices.data(),indices.size(),
                        positions.data(),originalVertex.size(),3*sizeof(float),mapped ? uv.data() : nullptr,
                        mapped ? 2*sizeof(float) : 0,weights,mapped ? 2 : 0,locks.data(),target,error,options);
                    if (reduced>=3 && reduced<count) {
                        count=reduced;
                        simplified.swap(relaxed);
                    }
                };
                retry(meshopt_SimplifyLockBorder | meshopt_SimplifyPermissive);
                // At high FBX targets, open leaves and UV charts can exhaust the locked-border pass.
                // Keep the error budget, UV weights and extrema while allowing boundary collapses.
                if (denseFbx && count>target*1.1)
                    retry(meshopt_SimplifyPermissive | meshopt_SimplifyRegularize);
            }
        }
        if (count < 3 || count >= indices.size()) {
            for (const auto* face : input)
                faces.push_back(*face);
            continue;
        }
        for (std::size_t i = 0; i < count; i += 3) {
            const auto a = simplified[i], b = simplified[i + 1], c = simplified[i + 2];
            faces.push_back({{originalVertex[a], originalVertex[b], originalVertex[c]}, material,
                {coordinates[a], coordinates[b], coordinates[c]}, mapped,{normals[a],normals[b],normals[c]}});
        }
    }
    auto result=Compact(source.vertices,faces);
    result.sourceObject=source.sourceObject;
    return result;
}

Canvas::Canvas(int w, int h, bool pickMaterials) :
    width(w), height(h), depths(static_cast<std::size_t>(w) * h, -std::numeric_limits<float>::infinity()),
    owners(depths.size(), -1), materials(pickMaterials ? depths.size() : 0), pixels(depths.size(), 0xf7f9fc)
{
}

void MakeMipmaps(Surface& surface)
{
    surface.mipmaps.clear();
    int width = surface.previewWidth, height = surface.previewHeight;
    if (width < 1 || height < 1 || surface.preview.empty())
        return;
    const auto* pixels = &surface.preview;
    while (width > 1 || height > 1) {
        const int nextWidth = std::max(1, width / 2), nextHeight = std::max(1, height / 2);
        std::vector<std::uint32_t> next(std::size_t(nextWidth) * nextHeight);
        for (int y = 0; y < nextHeight; ++y) {
            for (int x = 0; x < nextWidth; ++x) {
                std::array<unsigned, 4> sum{};
                int count = 0;
                for (int sy = y * height / nextHeight; sy < (y + 1) * height / nextHeight; ++sy) {
                    for (int sx = x * width / nextWidth; sx < (x + 1) * width / nextWidth; ++sx) {
                        const auto pixel = (*pixels)[sy * width + sx];
                        for (int c = 0; c < 4; ++c)
                            sum[c] += (pixel >> (c * 8)) & 255;
                        ++count;
                    }
                }
                for (int c = 0; c < 4; ++c)
                    next[y * nextWidth + x] |= (sum[c] / count) << (c * 8);
            }
        }
        surface.mipmaps.push_back(std::move(next));
        pixels = &surface.mipmaps.back();
        width = nextWidth;
        height = nextHeight;
    }
}

void Canvas::Draw(Projected a, Projected b, Projected c, int owner, std::uint32_t color,
                  const Surface* texture, const std::array<Point2, 3>& uv, double light, int left, int right, int material,
                  bool highlighted)
{
    // Skip subpixel triangles whose bounding box cannot cover any sample center.
    const int x0 = std::max(left, static_cast<int>(std::ceil(std::min({a.x, b.x, c.x})-.5)));
    const int y0 = std::max(0, static_cast<int>(std::ceil(std::min({a.y, b.y, c.y})-.5)));
    const int x1 = std::min((right > 0 ? right : width) - 1, static_cast<int>(std::floor(std::max({a.x, b.x, c.x})-.5)));
    const int y1 = std::min(height - 1, static_cast<int>(std::floor(std::max({a.y, b.y, c.y})-.5)));
    if (x0>x1 || y0>y1)
        return;
    const auto bx=b.x-a.x, by=b.y-a.y, cx=c.x-a.x, cy=c.y-a.y;
    const double det = bx*cy-by*cx;
    if (std::abs(det) < 1e-10)
        return;
    int mip = 0;
    if (texture && !texture->mipmaps.empty()) {
        const auto u1 = uv[1].x - uv[0].x, u2 = uv[2].x - uv[0].x;
        const auto v1 = uv[1].y - uv[0].y, v2 = uv[2].y - uv[0].y;
        const double dxU = (u1 * (c.y - a.y) - u2 * (b.y - a.y)) / det;
        const double dyU = (u2 * (b.x - a.x) - u1 * (c.x - a.x)) / det;
        const double dxV = (v1 * (c.y - a.y) - v2 * (b.y - a.y)) / det;
        const double dyV = (v2 * (b.x - a.x) - v1 * (c.x - a.x)) / det;
        const double footprint = std::max(std::hypot(dxU * texture->previewWidth, dxV * texture->previewHeight),
            std::hypot(dyU * texture->previewWidth, dyV * texture->previewHeight));
        mip = std::clamp(static_cast<int>(std::log2(std::max(1., footprint))), 0,
            static_cast<int>(texture->mipmaps.size()));
    }
    const auto inv=1./det;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const double px = x + .5 - a.x;
            const double py = y + .5 - a.y;
            const double u = (px*cy-py*cx)*inv;
            const double v = (bx*py-by*px)*inv;
            if (u < 0 || v < 0 || u + v > 1)
                continue;
            const auto depth = static_cast<float>(a.z + u * (b.z - a.z) + v * (c.z - a.z));
            const auto index = static_cast<std::size_t>(y) * width + x;
            if (depth > depths[index]) {
                auto pixel = color;
                if (texture && !texture->preview.empty()) {
                    const auto q0 = (1 - u - v) * a.inverseW, q1 = u * b.inverseW, q2 = v * c.inverseW;
                    const auto divisor = q0 + q1 + q2;
                    const auto s = (q0 * uv[0].x + q1 * uv[1].x + q2 * uv[2].x) / divisor;
                    const auto t = (q0 * uv[0].y + q1 * uv[1].y + q2 * uv[2].y) / divisor;
                    const int tw = std::max(1, texture->previewWidth >> mip), th = std::max(1, texture->previewHeight >> mip);
                    const auto& texels = mip ? texture->mipmaps[mip - 1] : texture->preview;
                    const double sx = (s - std::floor(s)) * tw - .5, sy = (1 - (t - std::floor(t))) * th - .5;
                    const int x0 = static_cast<int>(std::floor(sx)), y0 = static_cast<int>(std::floor(sy));
                    const double fx = sx - x0, fy = sy - y0;
                    auto address = [](int i, int size, bool mirror, double coordinate) {
                        if (mirror) {
                            i = std::clamp(i, 0, size - 1);
                            return std::fmod(std::abs(std::floor(coordinate)), 2.) >= 1. ? size - 1 - i : i;
                        }
                        return (i % size + size) % size;
                    };
                    const auto at = [&](int x, int y) {
                        return texels[address(y, th, (texture->textureMask & 256) != 0, t) * tw +
                            address(x, tw, (texture->textureMask & 128) != 0, s)];
                    };
                    const auto a0 = at(x0,y0), b0 = at(x0+1,y0), c0 = at(x0,y0+1), d0 = at(x0+1,y0+1);
                    auto sample = [&](int shift, double light) {
                        const auto ab = (1-fx) * ((a0 >> shift) & 255) + fx * ((b0 >> shift) & 255);
                        const auto cd = (1-fx) * ((c0 >> shift) & 255) + fx * ((d0 >> shift) & 255);
                        return static_cast<unsigned>(((1-fy) * ab + fy * cd) * light);
                    };
                    if ((texture->textureMask & 1) && sample(24, 1) < 128)
                        continue;
                    pixel = (sample(16,light) << 16) | (sample(8,light) << 8) | sample(0,light);
                }
                if (highlighted) {
                    const auto tint = [pixel](int shift,unsigned value) {
                        return ((3*((pixel>>shift)&255)+value+2)/4)<<shift;
                    };
                    pixel = tint(16,139) | tint(8,74) | tint(0,222);
                }
                depths[index] = depth;
                owners[index] = owner;
                if (!materials.empty())
                    materials[index] = material;
                pixels[index] = pixel;
            }
        }
    }
}

// Recover edges between separately visible layers inside the same component.
static void AppendDepthContours(const Canvas& depth,const Bounds& bounds,double scale,std::vector<Line>& lines)
{
    using namespace Clipper2Lib;
    const int width=depth.width,height=depth.height;
    const auto index=[width](int x,int y){return y*width+x;};
    std::vector<unsigned char> ink(width*height),edges(width*height);
    const auto screen=[&](Point2 p) {
        return Point2{2+(p.x-bounds.low.x)*scale,2+(p.y-bounds.low.y)*scale};
    };
    for (const auto& line:lines) {
        const auto a=screen(line.a),b=screen(line.b);
        const int steps=std::max(1,int(std::ceil(std::max(std::abs(b.x-a.x),std::abs(b.y-a.y)))));
        for (int i=0;i<=steps;++i) {
            const auto t=double(i)/steps;
            const int x=int(std::floor(a.x+(b.x-a.x)*t)),y=int(std::floor(a.y+(b.y-a.y)*t));
            for (int v=std::max(0,y-2);v<std::min(height,y+2);++v)
                for (int u=std::max(0,x-2);u<std::min(width,x+2);++u) ink[index(u,v)]=1;
        }
    }
    constexpr std::array<int,4> dx{1,0,-1,0},dy{0,1,0,-1};
    constexpr std::array<unsigned char,4> bit{1,2,4,8};
    const auto add=[&](int x,int y,int direction) {
        edges[index(x,y)]|=bit[direction];
        edges[index(x+dx[direction],y+dy[direction])]|=bit[(direction+2)%4];
    };
    const auto jump=[&](int here,int stride) {
        const int owner=depth.owners[here];
        if (owner<0 || ink[here] || ink[here+stride] || depth.owners[here+stride]!=owner ||
                depth.owners[here-stride]!=owner || depth.owners[here+stride*2]!=owner) return false;
        const auto near=depth.depths[here],far=depth.depths[here+stride];
        const auto amount=std::abs(near-far);
        return amount*scale>=3.4 &&
            std::max(std::abs(depth.depths[here-stride]-near),std::abs(depth.depths[here+stride*2]-far))<amount*.48;
    };
    for (int y=2;y<height-3;++y) for (int x=2;x<width-3;++x) {
        const int at=index(x,y);
        if (jump(at,1)) add(x+1,y,1);
        if (jump(at,width)) add(x,y+1,0);
    }
    const auto trace=[&](int x,int y) {
        Path64 path{{x,y}};
        const auto start=index(x,y);
        int at=start;
        while (edges[at]) {
            const auto direction=static_cast<int>(std::find_if(bit.begin(),bit.end(),
                [&](auto flag){return edges[at]&flag;})-bit.begin());
            edges[at]&=~bit[direction];
            x+=dx[direction];
            y+=dy[direction];
            at=index(x,y);
            edges[at]&=~bit[(direction+2)%4];
            path.emplace_back(x,y);
            if (at==start || (edges[at]&(edges[at]-1))) break;
        }
        if (path.size()<10) return;
        const bool closed=path.front()==path.back();
        auto clean=RamerDouglasPeucker(path,.74);
        const auto point=[&](Point64 cell) {
            return Point2{bounds.low.x+(cell.x-2)/scale,bounds.low.y+(cell.y-2)/scale};
        };
        for (std::size_t i=1;i<clean.size();++i)
            lines.push_back({point(clean[i-1]),point(clean[i])});
        if (closed && clean.size()>2 && clean.front()!=clean.back()) lines.push_back({point(clean.back()),point(clean.front())});
    };
    for (int y=2;y<height-2;++y) for (int x=2;x<width-2;++x) {
        const auto active=edges[index(x,y)];
        if (active && !(active&(active-1))) trace(x,y);
    }
    for (int y=2;y<height-2;++y) for (int x=2;x<width-2;++x)
        while (edges[index(x,y)]) trace(x,y);
}

static std::vector<Line> MakePlan(const std::vector<Piece>& pieces, bool silhouette, std::vector<FillPolygon>* fill,
    bool refined,Symbol projection)
{
    using namespace Clipper2Lib;
    if (fill)
        fill->clear();
    if (pieces.empty())
        return {};
    auto bounds=Measure(pieces);
    if (projection!=Symbol::Top) {
        const auto a=Orthographic(bounds.low,projection),b=Orthographic(bounds.high,projection);
        bounds={{std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)},
                {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)}};
    }
    const double span = std::max({bounds.high.x - bounds.low.x, bounds.high.y - bounds.low.y, 1e-8});
    const double quantum = span / 10000000;
    auto encode = [&](Vec3 v) { return Point64(std::llround((v.x - bounds.low.x) / quantum),
                                               std::llround((v.y - bounds.low.y) / quantum)); };
    auto decode = [&](Point64 p) { return Point2{p.x * quantum + bounds.low.x, p.y * quantum + bounds.low.y}; };
    constexpr int resolution = 720;
    const double scale = (resolution - 4) / span;
    auto project = [&](Vec3 v) { return Projected{2 + (v.x - bounds.low.x) * scale,
                                                 2 + (v.y - bounds.low.y) * scale, v.z - bounds.low.z}; };
    Canvas top(resolution, resolution);
    Paths64 footprints;
    std::vector<Paths64> parts;
    std::vector<Vec3> transformed;
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        const auto& piece = pieces[i];
        if (projection!=Symbol::Top) {
            transformed.resize(piece.vertices.size());
            std::transform(piece.vertices.begin(),piece.vertices.end(),transformed.begin(),
                           [projection](Vec3 point) {return Orthographic(point,projection);});
        }
        const auto& vertices=projection==Symbol::Top ? piece.vertices : transformed;
        constexpr std::size_t batchSize = 2048;
        Paths64 triangles;
        triangles.reserve(std::min(piece.faces.size(),batchSize));
        Paths64 partial;
        const auto mergeBatch = [&] {
            auto merged = Union(triangles, FillRule::NonZero);
            partial.insert(partial.end(),std::make_move_iterator(merged.begin()),std::make_move_iterator(merged.end()));
            triangles.clear();
        };
        for (const auto& f : piece.faces) {
            const auto a=vertices[f.v[0]],b=vertices[f.v[1]],c=vertices[f.v[2]];
            Path64 path{encode(a), encode(b), encode(c)};
            const double area = Area(path);
            if (area == 0)
                continue;
            if (area < 0)
                std::reverse(path.begin(), path.end());
            triangles.push_back(std::move(path));
            if (triangles.size() == batchSize && piece.faces.size() > batchSize)
                mergeBatch();
            if (!silhouette)
                top.Draw(project(a), project(b), project(c), static_cast<int>(i));
        }
        if (!partial.empty())
            mergeBatch();
        auto rings = Union(partial.empty() ? triangles : partial, FillRule::NonZero);
        footprints.insert(footprints.end(), rings.begin(), rings.end());
        parts.push_back(std::move(rings));
    }
    // Close narrow projection seams before simplifying the closed boundaries.
    // Work in projection-relative units so the same DAE unit has no effect.
    constexpr double seam = 6500.0;
    const auto exactOutline = Union(footprints, FillRule::NonZero);
    auto outline = InflatePaths(InflatePaths(exactOutline, seam, JoinType::Miter, EndType::Polygon),
        -seam, JoinType::Miter, EndType::Polygon);
    Paths64 simplified;
    for (const auto& ring : outline) {
        const auto area = Area(ring);
        if (area < 0) {
            double perimeter = 0;
            for (std::size_t i = 0; i < ring.size(); ++i) {
                const auto a = ring[i], b = ring[(i + 1) % ring.size()];
                perimeter += std::hypot(double(b.x - a.x), double(b.y - a.y));
            }
            if (-area <= seam * .55 * perimeter)
                continue;
        }
        const auto tolerance=(silhouette ? 2600.0 : 1700.0)*(refined ? 2. : 1.);
        auto clean = SimplifyPath(ring,tolerance);
        if (clean.size() >= 3 && Area(clean) * area > 0)
            simplified.push_back(std::move(clean));
        else
            simplified.push_back(ring);
    }
    std::vector<Line> result;
    Paths64 rings;
    if (fill) {
        Clipper64 clipper;
        clipper.AddSubject(simplified);
        PolyTree64 tree;
        clipper.Execute(ClipType::Union, FillRule::NonZero, tree);
        const auto appendRing = [&](FillPolygon& polygon, const Path64& path) {
            auto& ring = polygon.emplace_back();
            ring.reserve(path.size());
            for (const auto p : path)
                ring.push_back(decode(p));
        };
        const auto appendFill = [&](const auto& visit, const PolyPath64& shell) -> void {
            auto& polygon = fill->emplace_back();
            appendRing(polygon, shell.Polygon());
            for (const auto& hole : shell)
                appendRing(polygon, hole->Polygon());
            for (const auto& hole : shell)
                for (const auto& island : *hole)
                    visit(visit, *island);
        };
        for (const auto& shell : tree)
            appendFill(appendFill, *shell);
        rings = PolyTreeToPaths64(tree);
    } else {
        rings = Union(simplified, FillRule::NonZero);
    }
    for (const auto& ring : rings) {
        for (std::size_t j = 0; j < ring.size(); ++j)
            result.push_back({decode(ring[j]), decode(ring[(j + 1) % ring.size()])});
    }
    if (silhouette)
        return result;

    const auto coveredByModel=[&](double x,double y) {
        const auto point=encode({bounds.low.x+(x-2)/scale,bounds.low.y+(y-2)/scale,0.});
        bool inside=false;
        for (const auto& ring:exactOutline) {
            const auto where=PointInPolygon(point,ring);
            if (where==PointInPolygonResult::IsOn) return true;
            if (where==PointInPolygonResult::IsInside) inside=!inside;
        }
        return inside;
    };
    // Keep component contours only where the overhead depth buffer sees
    // the component beside a different component. Outer rings are exact.
    for (std::size_t i = 0; i < parts.size(); ++i) {
        for (const auto& ring : SimplifyPaths(parts[i],refined ? 700. : 350.)) {
            Paths64 runs;
            const auto owner=static_cast<int>(i);
            const auto label = [&](double x, double y) {
                const int cx=std::clamp(static_cast<int>(x),0,resolution-1);
                const int cy=std::clamp(static_cast<int>(y),0,resolution-1);
                return top.owners[cy*resolution+cx];
            };
            const auto probe=[&](double x,double y,double nx,double ny) {
                bool visible=false, supported=false;
                const bool covered=label(x,y)>=0;
                for (const double offset:{.85,1.35,2.15,3.2}) {
                    if (offset>2. && !covered) break;
                    const int left=label(x+nx*offset,y+ny*offset),right=label(x-nx*offset,y-ny*offset);
                    if (left!=owner && right!=owner) continue;
                    supported|=covered;
                    // The far probe can support a join but cannot create a new visible run.
                    if (offset<=2.15 && left>=0 && right>=0 && left!=right) visible=true;
                }
                return std::pair{visible,supported};
            };
            const auto canConnect=[&](Point64 previous,Point64 end,Point64 start,Point64 next) {
                if (end==start) return true;
                const auto dx=double(start.x-end.x),dy=double(start.y-end.y);
                const auto distance=std::hypot(dx,dy);
                const auto pixels=distance*quantum*scale;
                if (pixels>14.) return false;
                const auto aligns=[&](Point64 a,Point64 b) {
                    const auto x=double(b.x-a.x),y=double(b.y-a.y);
                    return x*dx+y*dy>=.94*distance*std::hypot(x,y);
                };
                if (!aligns(previous,end) || !aligns(start,next)) return false;
                const auto a=decode(end),b=decode(start);
                const int samples=std::max(3,int(std::ceil(pixels*2)));
                for (int k=0;k<samples;++k) {
                    const auto t=(k+.5)/samples;
                    const auto p=project({a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,0.});
                    if (!probe(p.x,p.y,-dy/distance,dx/distance).second || !coveredByModel(p.x,p.y)) return false;
                }
                return true;
            };
            const auto emitLine=[&](Point2 a,Point2 b) {
                const auto first=encode({a.x,a.y,0}),last=encode({b.x,b.y,0});
                if (first==last) return;
                if (runs.empty() || !canConnect(runs.back()[runs.back().size()-2],runs.back().back(),first,last))
                    runs.push_back({first,last});
                else {
                    if (runs.back().back()!=first) runs.back().push_back(first);
                    runs.back().push_back(last);
                }
            };
            for (std::size_t j = 0; j < ring.size(); ++j) {
                const auto a = decode(ring[j]);
                const auto b = decode(ring[(j + 1) % ring.size()]);
                const auto start = project({a.x, a.y, 0});
                const auto end = project({b.x, b.y, 0});
                const double dx = end.x - start.x, dy = end.y - start.y;
                const double length = std::hypot(dx, dy);
                if (length < .2)
                    continue;
                const int steps = static_cast<int>(std::ceil(length));
                auto point = [&](double t) { return Point2{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; };
                int begin=-1,lastVisible=-1;
                const auto emit=[&] {
                    if (begin>=0 && lastVisible-begin+1>=std::min(2,steps))
                        emitLine(point(double(begin)/steps),point(double(lastVisible+1)/steps));
                    begin=lastVisible=-1;
                };
                for (int k = 0; k <= steps; ++k) {
                    bool visible=false, supported=false;
                    if (k < steps) {
                        const double t = (k + .5) / steps;
                        const double x = start.x + dx * t, y = start.y + dy * t;
                        const double nx=-dy/length,ny=dx/length;
                        std::tie(visible,supported)=probe(x,y,nx,ny);
                    }
                    if (visible) {
                        if (begin<0) begin=k;
                        lastVisible=k;
                    } else if (begin>=0 && (!supported || k-lastVisible>9 ||
                        !coveredByModel(start.x+dx*(k+.5)/steps,start.y+dy*(k+.5)/steps))) emit();
                }
            }
            if (runs.size()>1 && canConnect(runs.back()[runs.back().size()-2],runs.back().back(),
                    runs.front().front(),runs.front()[1])) {
                auto& tail=runs.back();
                const auto skip=tail.back()==runs.front().front() ? 1 : 0;
                tail.insert(tail.end(),runs.front().begin()+skip,runs.front().end());
                runs.front().clear();
            }
            for (const auto& path:runs) {
                if (path.empty()) continue;
                if (path.front()!=path.back()) {
                    double length=0.;
                    for (std::size_t j=1;j<path.size() && length<2.1;++j)
                        length+=std::hypot(double(path[j].x-path[j-1].x),double(path[j].y-path[j-1].y))*quantum*scale;
                    if (length<2.1) continue;
                }
                const auto clean=SimplifyPath(path,refined ? 2250. : 1450.,path.front()==path.back());
                for (std::size_t j=1;j<clean.size();++j)
                    result.push_back({decode(clean[j-1]),decode(clean[j])});
                if (path.front()==path.back() && clean.size()>2 && clean.front()!=clean.back())
                    result.push_back({decode(clean.back()),decode(clean.front())});
            }
        }
    }
    AppendDepthContours(top,bounds,scale,result);
    return result;
}

static std::ostringstream Script()
{
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::fixed << std::setprecision(9);
    return stream;
}

Vec3 Orthographic(Vec3 p, Symbol projection)
{
    if (projection == Symbol::Front)
        return {p.x, p.z, p.y};
    if (projection == Symbol::Side)
        return {-p.y, p.z, p.x};
    return p;
}

std::vector<Line> MakeSymbol(const std::vector<Piece>& mesh, bool silhouette, Symbol projection,
    std::vector<FillPolygon>* fill,bool refined)
{
    return MakePlan(mesh,silhouette,fill,refined,projection);
}

static std::string WriteDxf(const std::vector<Line>& lines, const std::vector<DrawingLabel>& labels,
    const std::vector<Line>& guides, const Model* solid = nullptr, double solidX = 0)
{
    auto entities = Script();
    Point2 low{INFINITY, INFINITY}, high{-INFINITY, -INFINITY};
    auto n = std::size_t{0x100};
    auto handle = [](std::size_t value) {
        std::ostringstream stream;
        stream << std::uppercase << std::hex << value;
        return stream.str();
    };
    const auto include = [&](Point2 p) {
        low = {std::min(low.x, p.x), std::min(low.y, p.y)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y)};
    };
    const auto writeLine = [&](const Line& line, const char* layer) {
        include(line.a);
        include(line.b);
        entities << "0\nLINE\n5\n" << handle(n++) << "\n330\n" << DxfModelSpaceOwner <<
            "\n100\nAcDbEntity\n8\n" << layer;
        if (line.rgb >= 0)
            entities << "\n420\n" << line.rgb;
        entities << "\n100\nAcDbLine\n10\n" << line.a.x
            << "\n20\n" << line.a.y << "\n30\n0\n11\n" << line.b.x << "\n21\n"
            << line.b.y << "\n31\n0\n";
    };
    for (const auto& fill : DrawingFills(lines)) {
        entities << "0\nSOLID\n5\n" << handle(n++) << "\n330\n" << DxfModelSpaceOwner
                 << "\n100\nAcDbEntity\n8\n0\n";
        if (fill.rgb>=0)
            entities << "420\n" << fill.rgb << '\n';
        entities << "100\nAcDbTrace\n";
        constexpr int order[]{0,1,3,2};
        for (int i=0; i<4; ++i) {
            const auto p=fill.corners[order[i]];
            include(p);
            entities << 10+i << '\n' << p.x << '\n' << 20+i << '\n' << p.y << '\n' << 30+i << "\n0\n";
        }
    }
    std::map<unsigned, std::vector<Line>> joined;
    for (const auto& line : lines)
        if (line.filled && !line.annotation)
            continue;
        else if (line.group)
            joined[line.group].push_back(line);
        else
            writeLine(line, "0");
    for (const auto& [id, segments] : joined) {
        const auto path = segments.front().decoration ? std::nullopt : JoinDrawingLines(segments, 1e-9);
        if (!path || path->size() < 3) {
            for (const auto& segment : segments)
                writeLine(segment, "0");
            continue;
        }
        const auto closed = path->front().x == path->back().x && path->front().y == path->back().y;
        const auto count = path->size() - (closed ? 1 : 0);
        entities << "0\nLWPOLYLINE\n5\n" << handle(n++) << "\n330\n" << DxfModelSpaceOwner
                 << "\n100\nAcDbEntity\n8\n0\n100\nAcDbPolyline\n90\n" << count << "\n70\n" << closed << '\n';
        for (std::size_t i = 0; i < count; ++i) {
            include((*path)[i]);
            entities << "10\n" << (*path)[i].x << "\n20\n" << (*path)[i].y << '\n';
        }
    }
    for (const auto& line : guides)
        writeLine(line, "MOLDURAS");
    for (const auto& label : labels) {
        include(label.at);
        include({label.at.x + label.height * label.text.size(), label.at.y + label.height});
        entities << "0\nTEXT\n5\n" << handle(n++) << "\n330\n" << DxfModelSpaceOwner
                 << "\n100\nAcDbEntity\n8\n0\n100\nAcDbText\n10\n" << label.at.x
                 << "\n20\n" << label.at.y << "\n30\n0\n40\n" << label.height << "\n1\n"
                 << label.text << "\n100\nAcDbText\n";
    }
    double minZ=0., maxZ=0.;
    if (solid && !solid->pieces.empty()) {
        const auto bounds=Measure(solid->pieces);
        const auto offset=bounds.low;
        const auto span=bounds.high-bounds.low;
        const auto quantum=std::max({span.x,span.y,span.z,.001})*1.e-7;
        using VertexKey=std::array<long long,3>;
        using EdgeKey=std::pair<VertexKey,VertexKey>;
        struct EdgeUse { Vec3 normal; int material; unsigned uses; bool feature; };
        std::map<EdgeKey,EdgeUse> edges;
        const auto key=[&](Vec3 p) -> VertexKey {
            p=p-offset;
            return {std::llround(p.x/quantum),std::llround(p.y/quantum),std::llround(p.z/quantum)};
        };
        const auto edge=[&](const Piece& piece,const Triangle& face,int i) -> EdgeKey {
            const auto a=key(piece.vertices[face.v[i]]),b=key(piece.vertices[face.v[(i+1)%3]]);
            return a<b ? EdgeKey{a,b} : EdgeKey{b,a};
        };
        for (const auto& piece : solid->pieces)
            for (const auto& face : piece.faces) {
                const auto a=piece.vertices[face.v[0]],b=piece.vertices[face.v[1]],c=piece.vertices[face.v[2]];
                const auto normal=Unit(Cross(b-a,c-a));
                for (int i=0;i<3;++i) {
                    auto [where,first]=edges.try_emplace(edge(piece,face,i),EdgeUse{normal,face.material,0,false});
                    auto& use=where->second;
                    ++use.uses;
                    if (!first && (use.material!=face.material || Dot(use.normal,normal)<.82)) use.feature=true;
                }
            }
        for (const auto& piece : solid->pieces)
            for (const auto& face : piece.faces) {
                const auto material=solid->colors.find(face.material);
                const Surface fallback;
                const auto& color=material==solid->colors.end() ? fallback : material->second;
                const auto channel=[](double value) { return int(std::clamp(value,0.,1.)*255.+.5); };
                const auto rgb=(channel(color.r)<<16)|(channel(color.g)<<8)|channel(color.b);
                entities << "0\n3DFACE\n5\n" << handle(n++) << "\n330\n" << DxfModelSpaceOwner
                    << "\n100\nAcDbEntity\n8\nMODELO_3D\n420\n" << rgb << "\n100\nAcDbFace\n";
                for (int i=0;i<4;++i) {
                    auto p=piece.vertices[face.v[std::min(i,2)]];
                    p.x+=solidX-offset.x;
                    p.y-=offset.y;
                    include({p.x,p.y});
                    minZ=std::min(minZ,p.z);
                    maxZ=std::max(maxZ,p.z);
                    entities << 10+i << '\n' << p.x << '\n' << 20+i << '\n' << p.y << '\n' << 30+i << '\n' << p.z << '\n';
                }
                constexpr int bits[]{1,2,8};
                int invisible=4;
                for (int i=0;i<3;++i) {
                    const auto& use=edges.at(edge(piece,face,i));
                    if (use.uses>1 && !use.feature) invisible|=bits[i];
                }
                entities << "70\n" << invisible << '\n';
            }
    }
    if (lines.empty() && labels.empty() && guides.empty() && !solid) {
        low = {0, 0};
        high = {1, 1};
    }
    std::string result(DxfTemplate);
    const auto replace = [&](std::string_view tag, const std::string& value) {
        for (auto pos = result.find(tag); pos != std::string::npos; pos = result.find(tag, pos + value.size()))
            result.replace(pos, tag.size(), value);
    };
    const auto number = [&](std::string_view tag, double value) {
        auto text = Script();
        text << value;
        replace(tag, text.str());
    };
    number("@MINX@", low.x); number("@MINY@", low.y);
    number("@MAXX@", high.x); number("@MAXY@", high.y);
    number("@MINZ@",minZ); number("@MAXZ@",maxZ);
    number("@CENTERX@", (low.x + high.x) * .5); number("@CENTERY@", (low.y + high.y) * .5);
    number("@HEIGHT@", std::max({high.x - low.x, high.y - low.y, .001}) * 1.4);
    if (!guides.empty() || solid) {
        auto layers="70\n"+std::to_string(2+!guides.empty()+bool(solid))+'\n';
        const auto addLayer=[&](const char* id,const char* name,int color) {
            layers+="0\nLAYER\n5\n"+std::string(id)+"\n330\n1\n100\nAcDbSymbolTableRecord\n"
                "100\nAcDbLayerTableRecord\n2\n"+name+"\n70\n0\n62\n"+
                std::to_string(color)+"\n6\nContinuous\n370\n-3\n390\n13\n";
        };
        if (!guides.empty()) addLayer("F0","MOLDURAS",8);
        if (solid) addLayer("F1","MODELO_3D",7);
        replace("70\n2\n0\nLAYER\n5\n27\n",layers+"0\nLAYER\n5\n27\n");
    }
    replace("@SEED@", handle(n));
    replace("@ENTITIES@\n", entities.str());
    return result;
}

std::string Dxf(const std::vector<Line>& lines,const std::vector<DrawingLabel>& labels,
    const std::vector<Line>& guides)
{
    return WriteDxf(lines,labels,guides);
}

std::string DxfSheet(const Symbols& views, const Model* solid, const std::vector<Line>* axonometric)
{
    const auto viewCount=axonometric ? 4 : 3;
    const auto drawing=[&](int i) -> const std::vector<Line>& { return i<3 ? views[i] : *axonometric; };
    std::array<Point2, 4> low, high;
    double scale = .001;
    double maxHeight = 0;
    for (int i = 0; i < viewCount; ++i) {
        low[i] = {INFINITY, INFINITY};
        high[i] = {-INFINITY, -INFINITY};
        for (const auto& line : drawing(i))
            for (const auto p : {line.a, line.b}) {
                low[i] = {std::min(low[i].x, p.x), std::min(low[i].y, p.y)};
                high[i] = {std::max(high[i].x, p.x), std::max(high[i].y, p.y)};
            }
        if (drawing(i).empty())
            low[i] = high[i] = {0, 0};
        scale = std::max({scale, high[i].x - low[i].x, high[i].y - low[i].y});
        maxHeight = std::max(maxHeight, high[i].y - low[i].y);
    }
    constexpr const char* titles[]{"Planta", "Frontal", "Lateral", "Axonometria"};
    const auto height = scale * .06;
    std::vector<Line> sheet;
    std::vector<DrawingLabel> labels;
    std::vector<Line> guides;
    double x = 0;
    const auto bottomTitle = maxHeight + height * .9;
    const auto topTitle = bottomTitle + height * 2.;
    const auto padding = scale * .13;
    auto heading=[&](const char* name,double titleWidth,bool divider) {
        labels.push_back({{x + height*.5,bottomTitle + height*.5},height,name});
        const Point2 a{x,bottomTitle}, b{x+titleWidth,bottomTitle}, c{x+titleWidth,topTitle}, d{x,topTitle};
        guides.insert(guides.end(), {{a,b},{b,c},{c,d},{d,a}});
        if (divider)
            guides.push_back({{x + titleWidth + padding, -padding},{x + titleWidth + padding,topTitle}});
        x += titleWidth + padding * 2.;
    };
    unsigned groupOffset = 0;
    for (int i = 0; i < viewCount; ++i) {
        unsigned maxGroup = 0;
        for (const auto& line : drawing(i)) {
            const auto move = [&](Point2 p) { return Point2{x + p.x - low[i].x, p.y - low[i].y}; };
            sheet.push_back({move(line.a), move(line.b), line.group ? groupOffset + line.group : 0,
                line.rgb,line.decoration,line.annotation,line.filled});
            maxGroup = std::max(maxGroup, line.group);
        }
        groupOffset += maxGroup;
        heading(titles[i],std::max(high[i].x-low[i].x,height*8.),i+1<viewCount || solid);
    }
    if (solid && !solid->pieces.empty()) {
        const auto solidX=x;
        const auto span=Measure(solid->pieces);
        heading("Modelo 3D",std::max(span.high.x-span.low.x,height*8.),false);
        return WriteDxf(sheet,labels,guides,solid,solidX);
    }
    return WriteDxf(sheet,labels,guides);
}

bool PieceInRegion(const Piece& piece, const Bounds& region)
{
    Bounds b{{INFINITY,INFINITY,INFINITY},{-INFINITY,-INFINITY,-INFINITY}};
    for (const auto v : piece.vertices) {
        b.low = {std::min(v.x,b.low.x),std::min(v.y,b.low.y),std::min(v.z,b.low.z)};
        b.high = {std::max(v.x,b.high.x),std::max(v.y,b.high.y),std::max(v.z,b.high.z)};
    }
    const auto p = (b.low + b.high) * .5;
    return p.x >= region.low.x && p.x <= region.high.x && p.y >= region.low.y && p.y <= region.high.y &&
        p.z >= region.low.z && p.z <= region.high.z;
}

std::vector<Piece> SelectRegion(const std::vector<Piece>& pieces, const Bounds& region)
{
    std::vector<Piece> selection;
    for (const auto& piece : pieces)
        if (PieceInRegion(piece, region))
            selection.push_back(piece);
    return selection;
}

Vec3 Dimensions(const Bounds& bounds)
{
    const auto size = bounds.high - bounds.low;
    return {std::max(.001, size.x), std::max(.001, size.y), std::max(.001, size.z)};
}

static void Frame(std::ostream& script, const Bounds& bounds)
{
    const auto a = bounds.low;
    const auto d = Dimensions(bounds);
    script << "oo_x = " << a.x << "\noo_y = " << a.y << "\noo_z = " << a.z
           << "\noo_sx = MAX(A, 0.001) / " << d.x << "\noo_sy = MAX(B, 0.001) / "
           << d.y << "\noo_sz = MAX(ZZYZX, 0.001) / " << d.z << '\n'
           << "oo_px = oo_x\noo_py = oo_y\noo_pz = oo_z\n"
              "IF oo_anchor = 1 THEN\n  oo_px = 0\n  oo_py = 0\nENDIF\n"
              "IF oo_anchor = 2 THEN\n"
           << "  oo_px = " << (bounds.low.x + bounds.high.x) * .5 << '\n'
           << "  oo_py = " << (bounds.low.y + bounds.high.y) * .5 << "\nENDIF\n"
              "oo_x = oo_px + (oo_x - oo_px) * oo_sx\n"
              "oo_y = oo_py + (oo_y - oo_py) * oo_sy\n";
}

static void RotationPivot(std::ostream& script)
{
    script << R"GDL(oo_rx = 0
oo_ry = 0
oo_rz = 0
IF oo_pivot = 1 THEN
    oo_rx = oo_x
    oo_ry = oo_y
    oo_rz = oo_z
ENDIF
IF oo_pivot = 2 OR oo_pivot = 3 THEN
    oo_rx = oo_x + A/2
    oo_ry = oo_y + B/2
    oo_rz = oo_z
    IF oo_pivot = 3 THEN oo_rz = oo_z + ZZYZX/2
ENDIF
IF oo_pivot = 4 THEN
    oo_rx = oo_pivot_x
    oo_ry = oo_pivot_y
    oo_rz = oo_pivot_z
ENDIF
)GDL";
}

std::string Script2D(const std::vector<Line>& lines, const Bounds& bounds, const std::vector<Vec3>& hotspots,
    const Symbols* saved, const SymbolFills* coverage,bool projectFill)
{
    auto script = Script();
    auto hasFill = [](const auto& drawing) {
        return std::any_of(drawing.begin(),drawing.end(),[](const Line& line) { return line.filled; });
    };
    if (coverage || hasFill(lines) || (saved && std::any_of(saved->begin(),saved->end(),hasFill)))
        script << "DEFINE SOLID_FILL \"oo_symbol_solid\"\n";
    Frame(script, bounds);
    if (projectFill) {
        script << "IF oo_display = 2 OR NOT(oo_show_plan) THEN END\n"
                  "PEN oo_plan_pen\nSET LINE_TYPE oo_plan_line\n"
                  "oo_fill_index = GLOB_FILL_INDEX_SOLID\n"
                  "oo_fill_foreground = oo_cover_pen\n"
                  "oo_fill_background = oo_cover_pen\n"
                  "IF oo_use_project_fill THEN\n"
                  "    oo_fill_index = oo_cover_fill\n"
                  "    oo_fill_foreground = oo_cover_hatch_pen\n"
                  "    oo_fill_background = oo_cover_bg\n"
                  "ENDIF\n";
    }
    const auto emit = [&](const std::vector<Line>& drawing, int view) {
        if (coverage && !(*coverage)[view].empty()) {
            script << "IF oo_cover_2d THEN\n";
            if (projectFill)
                script << "FILL oo_fill_index\n";
            else
                script << "FILL \"oo_symbol_solid\"\n";
            for (const auto& polygon : (*coverage)[view]) {
                std::size_t count = 0;
                for (const auto& ring : polygon)
                    count += ring.size() + 1;
                script << "POLY2_B " << count << ", 2 + 64, "
                       << (projectFill ? "oo_fill_foreground, oo_fill_background" : "oo_cover_pen, oo_cover_pen");
                for (const auto& ring : polygon) {
                    for (const auto p : ring)
                        script << ",\n  " << p.x << ", " << p.y << ", 0";
                    script << ",\n  " << ring.front().x << ", " << ring.front().y << ", -1";
                }
                script << '\n';
            }
            script << "ENDIF\n";
        }
        const auto fills = DrawingFills(drawing);
        if (!fills.empty()) {
            script << "FILL \"oo_symbol_solid\"\n";
            for (const auto& fill : fills) {
                auto vertices=fill.corners;
                const auto end=std::unique(vertices.begin(),vertices.end(),[](Point2 a,Point2 b) {
                    return a.x==b.x && a.y==b.y;
                });
                script << "POLY2_ " << end-vertices.begin() << ", 6";
                for (auto it=vertices.begin(); it!=end; ++it) {
                    const auto p=*it;
                    script << ", " << p.x << ", " << p.y << ", 0";
                }
                script << '\n';
            }
        }
        for (const auto& line : drawing)
            if (!line.filled || line.annotation)
                script << "LINE2 " << line.a.x << ", " << line.a.y << ", " << line.b.x << ", " << line.b.y << '\n';
    };
    if (coverage) {
        RotationPivot(script);
        // The flat symbol can be rotated in its own plane. Other rotations
        // require a live projection of the transformed 3D model.
        script << R"GDL(oo_tilted = (oo_rot_x <> 0 AND oo_rot_x <> 360) OR (oo_rot_y <> 0 AND oo_rot_y <> 360)
oo_turned = oo_rot_z <> 0 AND oo_rot_z <> 360
IF oo_tilted OR (oo_symbol_2d <> 0 AND oo_turned) THEN
    oo_projection = 3
    oo_azimuth = 270
    IF oo_symbol_2d = 1 THEN oo_projection = 4
    IF oo_symbol_2d = 2 THEN
        oo_projection = 4
        oo_azimuth = 0
    ENDIF
    oo_method = 2
    oo_parts = 8
    IF oo_cover_2d THEN
        oo_method = 3 + 32 + 1024
        oo_parts = 4 + 8
    ENDIF
    PROJECT2{4} oo_projection, oo_azimuth, 0, 1, 0,
        oo_method, oo_parts,
        )GDL";
        const auto index=projectFill ? "oo_fill_index" : "GLOB_FILL_INDEX_SOLID";
        const auto background=projectFill ? "oo_fill_background" : "oo_cover_pen";
        const auto viewPen=projectFill ? "oo_plan_pen" : "SYMB_VIEW_PEN";
        for (int pass=0;pass<2;++pass)
            script << index << (projectFill ? ", oo_fill_foreground, " : ", oo_cover_pen, ") << background
                   << ", 0, 0, 0, " << viewPen << (projectFill ? ", oo_plan_line" : ", 1")
                   << (pass==0 ? ",\n        " : "\n");
        script << R"GDL(    END
ENDIF
)GDL";
    }
    if (saved) {
        for (int i = 1; i < 3; ++i) {
            const auto horizontalAnchor = i == 1 ? "oo_px" : "-oo_py";
            script << "IF oo_symbol_2d = " << i << " THEN\nHOTSPOT2 0, 0, 1\n"
                   << "ADD2 " << horizontalAnchor << ", oo_pz\nMUL2 " << (i == 1 ? "oo_sx" : "oo_sy")
                   << ", oo_sz\nADD2 " << (i == 1 ? "-oo_px" : "oo_py") << ", -oo_pz\n";
            emit((*saved)[i], i);
            script << "DEL 3\nEND\nENDIF\n";
        }
    }
    script << "HOTSPOT2 0, 0, 1\n";
    if (coverage)
        script << "ADD2 oo_rx, oo_ry\nROT2 oo_rot_z\nADD2 -oo_rx, -oo_ry\n";
    script << "HOTSPOT2 oo_x, oo_y + B/2, 2, A, 129\n"
              "HOTSPOT2 oo_x - 1, oo_y + B/2, 3, A, 3\n"
              "HOTSPOT2 oo_x + A, oo_y + B/2, 4, A, 2\n"
              "HOTSPOT2 oo_x + A/2, oo_y, 5, B, 129\n"
              "HOTSPOT2 oo_x + A/2, oo_y - 1, 6, B, 3\n"
              "HOTSPOT2 oo_x + A/2, oo_y + B, 7, B, 2\n"
              "ADD2 oo_px, oo_py\nMUL2 oo_sx, oo_sy\nADD2 -oo_px, -oo_py\n";
    int id = 100;
    std::map<std::pair<double, double>, bool> seen;
    for (const auto v : hotspots) {
        if ((std::abs(v.x) > 1e-7 || std::abs(v.y) > 1e-7) && seen.emplace(std::make_pair(v.x, v.y), true).second)
            script << "HOTSPOT2 " << v.x << ", " << v.y << ", " << id++ << '\n';
    }
    for (const auto x : {bounds.low.x, bounds.high.x}) {
        for (const auto y : {bounds.low.y, bounds.high.y}) {
            if ((std::abs(x) > 1e-7 || std::abs(y) > 1e-7) && seen.emplace(std::make_pair(x, y), true).second)
                script << "HOTSPOT2 " << x << ", " << y << ", " << id++ << '\n';
        }
    }
    emit(lines, 0);
    script << (coverage ? "DEL 6\n" : "DEL 3\n");
    return script.str();
}

std::string SettingsScript(const std::map<int, Surface>& surfaces, Vec3 original, const std::string& symbolPicture,
    bool projectFill,const std::string& introduction)
{
    auto script = Script();
    script << "UI_DIALOG \"MagicObject\"\nUI_CURRENT_PAGE gs_ui_current_page\n";
    script << introduction;
    const auto objectPage=introduction.empty() ? 1 : 19;
    script << "UI_PAGE " << objectPage << ", -1, \"Objeto e superfícies\"\n";
    auto sizes = Script();
    sizes << std::setprecision(3) << original.x << " x " << original.y << " x " << original.z;
    auto size = sizes.str();
    std::replace(size.begin(), size.end(), '.', ',');
    if (projectFill) {
        script << "UI_BUTTON UI_FUNCTION, \"Restaurar tamanho original\", 8, 11, 178, 22, 310\n"
                  "UI_BUTTON UI_FUNCTION, \"Aplicar escala\", 195, 11, 136, 22, 311\n"
               << "UI_OUTFIELD \"Original: " << size << " m\", 8, 42, 420, 20\n"
                  "UI_LISTFIELD 21, 0, 68, 444, 199, 0\n";
        int item=1;
        for (const auto* field : {"A","B","ZZYZX","oo_lock","oo_anchor","oo_percent"})
            script << "UI_LISTITEM " << item++ << ", 21, \"" << field << "\"\n";
    } else {
        script <<
                  "UI_OUTFIELD \"Largura\", 12, 10, 122, 18\nUI_INFIELD \"A\", 137, 10, 105, 19\n"
                  "UI_OUTFIELD \"Profundidade\", 12, 34, 122, 18\nUI_INFIELD \"B\", 137, 34, 105, 19\n"
                  "UI_OUTFIELD \"Altura\", 12, 58, 122, 18\nUI_INFIELD \"ZZYZX\", 137, 58, 105, 19\n"
                  "UI_OUTFIELD \"Manter proporções\", 253, 10, 130, 18\nUI_INFIELD \"oo_lock\", 385, 10, 21, 19\n"
                  "UI_BUTTON UI_FUNCTION, \"Restaurar tamanho original\", 250, 34, 161, 21, 310\n"
                  "UI_OUTFIELD \"Ponto fixo em planta\", 12, 86, 131, 18\nUI_INFIELD \"oo_anchor\", 148, 85, 263, 20\n";
        script << "UI_OUTFIELD \"Original: " << size << " m\", 12, 108, 390, 17\n"
                  "UI_OUTFIELD \"Escala uniforme (%)\", 12, 128, 131, 18\n"
                  "UI_INFIELD \"oo_percent\", 148, 128, 96, 19\n"
                  "UI_BUTTON UI_FUNCTION, \"Aplicar\", 250, 128, 88, 21, 311\n";
    }
    if (projectFill && !surfaces.empty()) {
        script << "UI_PAGE 7, " << objectPage << ", \"Substituição de superfícies\"\n"
                  "UI_LISTFIELD 1, 0, 0, 444, 270, 0, \"Superfície\", \"Substituição\"\n";
    } else if (!projectFill) {
        script << "UI_OUTFIELD \"Marque para substituir uma superfície original\", 12, 154, 390, 18\n"
                  "UI_LISTFIELD 1, 12, 177, 405, 105\n";
    }
    int item = 1;
    for (const auto& [number, surface] : surfaces) {
        script << "UI_LISTITEM " << item++ << ", 1, \"oo_do_" << number << "\"\n"
               << "UI_LISTITEM " << item++ << ", 1, \"oo_mat_" << number << "\"\n";
    }
    if (projectFill) {
        script << "UI_PAGE 2, -1, \"Simbologia 2D\"\n";
        script << "UI_LISTFIELD 2, 0, 0, 444, 270, 0, \"Opção\", \"Valor\"\n";
        int item=1;
        for (const auto* field : {"oo_symbol_2d","oo_plan_pen","oo_plan_line","oo_cover_2d","oo_cover_pen",
                "oo_use_project_fill","oo_cover_fill","oo_cover_hatch_pen","oo_cover_bg","oo_elev_symbol","oo_elev_pen",
                "oo_elev_drawing_fill","oo_elev_drawing_pen"})
            script << "UI_LISTITEM " << item++ << ", 2, \"" << field << "\"\n";
        if (!symbolPicture.empty()) {
            script << "UI_PAGE 8, 2, \"Prévias 2D\"\n"
                      "UI_OUTFIELD \"Planta\", 8, 12, 142, 19, 2\n"
                      "UI_OUTFIELD \"Frontal\", 150, 12, 144, 19, 2\n"
                      "UI_OUTFIELD \"Lateral\", 294, 12, 142, 19, 2\n"
                   << "FILE_DEPENDENCE \"" << symbolPicture << "\"\n"
                   << "UI_PICT \"" << symbolPicture << "\", 8, 37, 432, 192\n";
        }
    } else if (!symbolPicture.empty()) {
        constexpr int height=158;
        script << "UI_PAGE 2, -1, \"Símbolos 2D salvos\"\n"
               << "UI_OUTFIELD \"Planta\", 12, 10, 116, 20\n"
               << "UI_OUTFIELD \"Frontal\", 142, 10, 116, 20\n"
               << "UI_OUTFIELD \"Lateral\", 272, 10, 116, 20\n"
               << "FILE_DEPENDENCE \"" << symbolPicture << "\"\n"
               << "UI_PICT \"" << symbolPicture << "\", 12, 34, 390, " << height << "\n"
               << "UI_OUTFIELD \"Símbolo exibido na planta\", 12, " << height+43 << ", 180, 20\n"
               << "UI_INFIELD \"oo_symbol_2d\", 197, " << height+41 << ", 205, 22\n";
        script << "UI_OUTFIELD \"Trama sólida\", 12, 236, 115, 20\n"
                      "UI_INFIELD \"oo_cover_2d\", 130, 235, 21, 20\n"
                      "UI_OUTFIELD \"Cor da trama\", 197, 236, 110, 20\n"
                      "UI_INFIELD \"oo_cover_pen\", 312, 235, 24, 22\n";
    }
    script << "UI_PAGE " << (!projectFill && symbolPicture.empty() ? 2 : 3) << ", -1, \"Pivô e rotação\"\n";
    if (projectFill) {
        script << "UI_LISTFIELD 3, 0, 0, 444, 270, 0, \"Opção\", \"Valor\"\n"
                  "UI_LISTITEM 1, 3, \"oo_pivot\"\nUI_LISTITEM 2, 3, \"oo_rot_basis\"\n"
                  "IF oo_pivot = 4 THEN\n"
                  "  UI_LISTITEM 3, 3, \"oo_pivot_x\"\nUI_LISTITEM 4, 3, \"oo_pivot_y\"\nUI_LISTITEM 5, 3, \"oo_pivot_z\"\n"
                  "ENDIF\nUI_LISTITEM 6, 3, \"oo_rot_x\"\nUI_LISTITEM 7, 3, \"oo_rot_y\"\nUI_LISTITEM 8, 3, \"oo_rot_z\"\n"
                  "UI_LISTITEM 9, 3, \"oo_reset_rotation\"\n";
    } else {
        script << R"GDL(
UI_OUTFIELD "Pivô da rotação", 12, 14, 140, 20
UI_INFIELD "oo_pivot", 154, 13, 163, 23
)GDL";
        script << R"GDL(IF oo_pivot = 4 THEN
    UI_OUTFIELD "Pivô X", 12, 77, 101, 18
    UI_OUTFIELD "Pivô Y", 123, 77, 101, 18
    UI_OUTFIELD "Pivô Z", 234, 77, 101, 18
    UI_INFIELD "oo_pivot_x", 12, 96, 96, 21
    UI_INFIELD "oo_pivot_y", 123, 96, 96, 21
    UI_INFIELD "oo_pivot_z", 234, 96, 96, 21
    _rot_y = 128
ELSE
    _rot_y = 76
ENDIF
UI_OUTFIELD "Inclinar em X", 12, _rot_y, 142, 20
UI_INFIELD "oo_rot_x", 154, _rot_y, 102, 21
UI_OUTFIELD "Inclinar em Y", 12, _rot_y + 26, 142, 20
UI_INFIELD "oo_rot_y", 154, _rot_y + 26, 102, 21
UI_OUTFIELD "Girar em Z", 12, _rot_y + 52, 142, 20
UI_INFIELD "oo_rot_z", 154, _rot_y + 52, 102, 21
UI_BUTTON UI_FUNCTION, "Zerar rotação", 154, _rot_y + 81, 128, 23, 312
)GDL";
    }
    if (projectFill) {
        script << "UI_PAGE 5, -1, \"Representação do objeto\"\n"
                  "UI_LISTFIELD 5, 0, 0, 444, 270, 0, \"Opção\", \"Valor\"\n";
        int item=1;
        const auto option=[&](const char* id) { script << "UI_LISTITEM " << item++ << ", 5, \"" << id << "\"\n"; };
        for (const auto* id : {"oo_display","oo_detail_3d","oo_show_plan","oo_elevation","oo_section"})
            option(id);
        script << "UI_PAGE 6, 5, \"Símbolos em corte e elevação\"\n"
                  "UI_LISTFIELD 6, 0, 0, 444, 270, 0, \"Opção\", \"Valor\"\n";
        item=1;
        for (const auto* id : {"oo_elev_angle","oo_sect_symbol","oo_sect_angle",
                "oo_drawing_fill","oo_drawing_pen","oo_sect_fill","oo_sect_pen","oo_sect_bg","oo_sect_edge","oo_sect_line"})
            script << "UI_LISTITEM " << item++ << ", 6, \"" << id << "\"\n";
    }
    script << "UI_PAGE 10, -1, \"Dados do objeto\"\n";
    if (!projectFill)
        script << "UI_OUTFIELD \"Tipo de objeto\", 12, 12, 176, 20\nUI_INFIELD \"mo_type\", 194, 12, 212, 22\n";
    script << "UI_LISTFIELD 10, " << (projectFill ? "0, 0, 444, 270" : "4, 50, 438, 238")
           << ", 0, \"Dados\", \"Valor\"\n";
    int objectField=1;
    if (projectFill)
        script << "UI_LISTITEM " << objectField++ << ", 10, \"mo_type\"\n";
    for (const auto& field : ObjectFields) {
        if (field.type>0) continue;
        if (field.type==-1) script << "IF mo_type <> \"Vegetação\" THEN\n";
        script << "UI_LISTITEM " << objectField++ << ", 10, \"" << field.key << "\"\n";
        if (field.type==-1) script << "ENDIF\n";
    }
    for (const bool supplementary : {false,true}) {
        const int page=supplementary ? 12 : 11;
        script << "UI_PAGE " << page << ", 10, \""
            << (supplementary ? "Dados complementares" : "Dados técnicos") << "\"\n"
            << "UI_LISTFIELD " << page << ", 0, 0, 444, 270, 0, \"Campo\", \"Valor\"\n";
        int item=1;
        for (int i=0;i<static_cast<int>(std::size(ObjectTypes));++i) {
            script << "IF mo_type = \"" << ObjectTypes[i] << "\"";
            if (i==0) script << " OR mo_type = \"-\"";
            script << " THEN\n";
            for (const auto& field : ObjectFields) {
                if (field.type!=i+1 || field.supplementary!=supplementary) continue;
                script << "UI_LISTITEM " << item++ << ", " << page << ", \"" << field.key << "\"\n";
            }
            script << "ENDIF\n";
        }
    }
    return script.str();
}

std::string ParameterScript(Vec3 original,bool displayControls)
{
    auto script = Script();
    if (displayControls) {
        script << "IF oo_reset_rotation THEN\n"
                  "    PARAMETERS oo_rot_x = 0, oo_rot_y = 0, oo_rot_z = 0, oo_reset_rotation = 0\n"
                  "ENDIF\n";
        script << "VALUES{2} \"oo_display\" 0, \"2D e 3D\", 1, \"Somente 2D\", 2, \"Somente 3D\"\n"
                  "VALUES{2} \"oo_rot_basis\" 0, \"Eixos do projeto\", 1, \"Eixos locais do objeto\"\n"
                  "VALUES{2} \"oo_detail_3d\" 0, \"Completa\", 1, \"Simplificada\"\n";
        for (const auto* field : {"oo_elev_symbol","oo_sect_symbol"})
            script << "VALUES{2} \"" << field << "\" 0, \"Modelo 3D\", 1, \"Símbolo Planta\", 2, \"Símbolo Frontal\", 3, \"Símbolo Lateral\"\n";
        for (const auto* field : {"oo_elev_angle","oo_sect_angle"})
            script << "VALUES \"" << field << "\" RANGE [0, 360]\n";
        for (const auto* field : {"oo_elevation","oo_section"})
            script << "VALUES{2} \"" << field << "\" 0, \"Completo\", 1, \"Simplificado\", 2, \"Oculto\"\n";
    }
    script << "VALUES \"A\" RANGE [0.001, )\nVALUES \"B\" RANGE [0.001, )\n"
              "VALUES \"ZZYZX\" RANGE [0.001, )\n"
              "VALUES{2} \"oo_symbol_2d\" 0, \"Planta\", 1, \"Frontal\", 2, \"Lateral\"\n"
              "VALUES \"oo_percent\" RANGE (0, )\n"
              "VALUES{2} \"oo_pivot\" 0, \"Ponto de inserção\", 1, \"Canto da base\", 2, \"Centro da base\", "
              "3, \"Centro do objeto\", 4, \"Personalizado\"\n"
              "VALUES \"oo_rot_x\" RANGE [0, 360]\n"
              "VALUES \"oo_rot_y\" RANGE [0, 360]\n"
              "VALUES \"oo_rot_z\" RANGE [0, 360]\n"
              "IF GLOB_UI_BUTTON_ID = 312 THEN PARAMETERS oo_rot_x = 0, oo_rot_y = 0, oo_rot_z = 0\n"
              "VALUES{2} \"oo_anchor\" 0, \"Canto da base\", 1, \"Inserção\", 2, \"Centro da base\"\n"
              "oo_a0 = " << original.x << "\noo_b0 = " << original.y << "\noo_z0 = " << original.z << '\n'
           << "IF GLOB_UI_BUTTON_ID = 310 THEN\n"
              "  PARAMETERS A = oo_a0, B = oo_b0, ZZYZX = oo_z0, oo_percent = 100\n"
              "ENDIF\n"
              "IF GLOB_UI_BUTTON_ID = 311 THEN\n"
              "  oo_scale = MAX(oo_percent / 100, 0.001 / MIN(oo_a0, MIN(oo_b0, oo_z0)))\n"
              "  PARAMETERS A = oo_a0 * oo_scale, B = oo_b0 * oo_scale, ZZYZX = oo_z0 * oo_scale\n"
              "ELSE\n"
              "  IF oo_lock AND GLOB_UI_BUTTON_ID <> 310 THEN\n"
              "    oo_scale = 0\n"
              "    IF GLOB_MODPAR_NAME = \"A\" THEN oo_scale = A / oo_a0\n"
              "    IF GLOB_MODPAR_NAME = \"B\" THEN oo_scale = B / oo_b0\n"
              "    IF GLOB_MODPAR_NAME = \"ZZYZX\" THEN oo_scale = ZZYZX / oo_z0\n"
              "    IF oo_scale > 0 THEN\n"
              "      oo_scale = MAX(oo_scale, 0.001 / MIN(oo_a0, MIN(oo_b0, oo_z0)))\n"
              "      PARAMETERS A = oo_a0 * oo_scale, B = oo_b0 * oo_scale, ZZYZX = oo_z0 * oo_scale\n"
              "    ENDIF\n  ENDIF\nENDIF\n";
    script << "VALUES \"mo_type\" \"-\"";
    for (const auto* type : ObjectTypes)
        script << ", \""<<type<<"\"";
    script << '\n';
    for (const auto& field : ObjectFields) {
        if (!field.options)
            continue;
        script << "VALUES \"" << field.key << "\" \"-\"";
        std::istringstream options(field.options);
        for (std::string option; std::getline(options,option,'|'); )
            script << ", \"" << option << "\"";
        script << '\n';
    }
    return script.str();
}

std::string Script3D(const std::vector<Piece>& pieces, const Bounds& bounds, const std::vector<Vec3>& hotspots,
                     const std::map<int, Surface>& surfaces, bool elevationSilhouette,bool displayControls,
                     const Symbols* saved,const SymbolFills* coverage)
{
    auto script = Script();
    if (displayControls)
        script << "IF GLOB_VIEW_TYPE <> 2 THEN\n"
                  "  IF oo_display = 1 AND GLOB_VIEW_TYPE <> 4 AND GLOB_VIEW_TYPE <> 5 THEN END\n"
                  "  IF oo_display = 2 AND (GLOB_VIEW_TYPE = 4 OR GLOB_VIEW_TYPE = 5) THEN END\n"
                  "  IF GLOB_VIEW_TYPE = 4 AND oo_section = 2 THEN END\n"
                  "  IF GLOB_VIEW_TYPE = 5 AND oo_elevation = 2 THEN END\n"
                  "ENDIF\n"
                  "IF GLOB_VIEW_TYPE = 5 THEN PEN oo_elev_pen\n"
                  "IF GLOB_VIEW_TYPE = 4 THEN SECT_ATTRS oo_sect_fill, oo_sect_bg, oo_sect_pen, oo_sect_edge, oo_sect_line\n";
    Frame(script, bounds);
    for (const auto& [id, s] : surfaces) {
        if (s.projectIndex > 0)
            continue;
        if (!s.picture.empty()) {
            script << "DEFINE TEXTURE \"oo_img_" << id << "\" \"" << s.picture << "\", "
                   << s.width << ", " << s.height << ", " << s.textureMask << ", 0\n";
        }
        script << "DEFINE MATERIAL \"oo_src_" << id << "\" 22, " << s.r << ", " << s.g << ", " << s.b
               << ", 0, 0, ";
        if (s.picture.empty())
            script << 0;
        else
            script << "IND(TEXTURE, \"oo_img_" << id << "\")";
        script << '\n';
    }
    RotationPivot(script);
    script << "HOTSPOT 0, 0, 0, 1\n"
              "ADD oo_rx, oo_ry, oo_rz\n";
    if (displayControls)
        script << "oo_basis_angle = 0\nIF oo_rot_basis = 0 THEN oo_basis_angle = SYMB_ROTANGLE\n"
                  "ROTZ oo_rot_z - oo_basis_angle\nROTY oo_rot_y\nROTX oo_rot_x\nROTZ oo_basis_angle\n";
    else
        script << "ROTZ oo_rot_z\nROTY oo_rot_y\nROTX oo_rot_x\n";
    script << "ADD -oo_rx, -oo_ry, -oo_rz\n"
              "HOTSPOT oo_x, oo_y, oo_z, 2, A, 129\n"
              "HOTSPOT oo_x - 1, oo_y, oo_z, 3, A, 3\n"
              "HOTSPOT oo_x + A, oo_y, oo_z, 4, A, 2\n"
              "HOTSPOT oo_x + A, oo_y, oo_z, 5, B, 129\n"
              "HOTSPOT oo_x + A, oo_y - 1, oo_z, 6, B, 3\n"
              "HOTSPOT oo_x + A, oo_y + B, oo_z, 7, B, 2\n"
              "HOTSPOT oo_x, oo_y, oo_z, 8, ZZYZX, 129\n"
              "HOTSPOT oo_x, oo_y, oo_z - 1, 9, ZZYZX, 3\n"
              "HOTSPOT oo_x, oo_y, oo_z + ZZYZX, 10, ZZYZX, 2\n"
              "ADD oo_px, oo_py, oo_pz\nMUL oo_sx, oo_sy, oo_sz\nADD -oo_px, -oo_py, -oo_pz\n";
    int hotspot = 100;
    for (const auto v : hotspots) {
        if (Dot(v, v) > 1e-12)
            script << "HOTSPOT " << v.x << ", " << v.y << ", " << v.z << ", " << hotspot++ << '\n';
    }
    if (displayControls && saved) {
        script << "oo_doc_symbol = 0\n"
                  "IF GLOB_VIEW_TYPE = 4 THEN\n"
                  "    oo_doc_symbol = oo_sect_symbol\n"
                  "    oo_doc_angle = oo_sect_angle\n"
                  "    oo_doc_pen = oo_sect_edge\n"
                  "    oo_doc_fill = oo_drawing_fill\n"
                  "    oo_doc_fill_pen = oo_drawing_pen\n"
                  "ENDIF\n"
                  "IF GLOB_VIEW_TYPE = 5 THEN\n"
                  "    oo_doc_symbol = oo_elev_symbol\n"
                  "    oo_doc_angle = oo_elev_angle\n"
                  "    oo_doc_pen = oo_elev_pen\n"
                  "    oo_doc_fill = oo_elev_drawing_fill\n"
                  "    oo_doc_fill_pen = oo_elev_drawing_pen\n"
                  "ENDIF\n"
                  "IF (GLOB_VIEW_TYPE = 4 OR GLOB_VIEW_TYPE = 5) AND oo_display = 1 AND oo_doc_symbol = 0 THEN oo_doc_symbol = 2\n"
                  "IF oo_doc_symbol >= 1 AND oo_doc_symbol <= 3 THEN\n"
                  "    ADDY " << (bounds.low.y+bounds.high.y)*.5 << "\n"
                  "    ROTZ oo_doc_angle\n"
                  "    IF oo_doc_symbol = 1 THEN GOSUB 4601\n"
                  "    IF oo_doc_symbol = 2 THEN GOSUB 4602\n"
                  "    IF oo_doc_symbol = 3 THEN GOSUB 4603\n"
                  "    DEL 10\n"
                  "    END\n"
                  "ENDIF\n";
    }
    const auto writeBodies = [&](const std::vector<Piece>& geometry, bool elevation) {
        for (const auto& piece : geometry) {
            script << "BASE\n";
            for (const auto& v : piece.vertices)
                script << "VERT " << v.x << ", " << v.y << ", " << v.z << '\n';
            struct Edge { unsigned a, b; int first, second; };
            std::map<std::pair<unsigned, unsigned>, std::vector<int>> index;
            std::vector<Edge> edges;
            std::vector<std::array<int, 3>> polygons;
            for (const auto& f : piece.faces) {
                std::array<int, 3> references{};
                const int polygon = static_cast<int>(polygons.size()) + 1;
                for (int i = 0; i < 3; ++i) {
                    const auto a = f.v[i], b = f.v[(i + 1) % 3];
                    auto& candidates = index[std::minmax(a, b)];
                    for (const int candidate : candidates) {
                        auto& edge = edges[candidate - 1];
                        if (edge.second == 0 && edge.a == b) {
                            edge.second = polygon;
                            references[i] = -candidate;
                            break;
                        }
                    }
                    if (references[i] == 0) {
                        edges.push_back({a, b, polygon, 0});
                        references[i] = static_cast<int>(edges.size());
                        candidates.push_back(references[i]);
                    }
                }
                polygons.push_back(references);
            }
            std::vector<Vec3> normals;
            normals.reserve(piece.faces.size());
            for (const auto& face : piece.faces) {
                const auto& f = face.v;
                normals.push_back(Unit(Cross(piece.vertices[f[1]] - piece.vertices[f[0]],
                    piece.vertices[f[2]] - piece.vertices[f[0]])));
            }
            for (const auto& e : edges) {
                int status=0; // Visible boundary or crease.
                if (e.second) {
                    const bool sameMaterial=piece.faces[e.first - 1].material == piece.faces[e.second - 1].material;
                    const double cosine=Dot(normals[e.first - 1],normals[e.second - 1]);
                    if (elevation && sameMaterial && cosine>.9999)
                        status=1;
                    else if (!displayControls || (sameMaterial && cosine>=.94))
                        status=2; // Smooth edge. Archicad can still use it to find contours.
                }
                script << "EDGE " << e.a + 1 << ", " << e.b + 1 << ", " << e.first << ", " << e.second
                       << ", " << status << '\n';
            }
            int last = -2;
            for (std::size_t i = 0; i < polygons.size(); ++i) {
                const int material = piece.faces[i].material;
                if (last != material) {
                    const auto& surface = surfaces.at(material);
                    script << "IF oo_do_" << material << " THEN\n  MATERIAL oo_mat_" << material << "\nELSE\n  MATERIAL ";
                    if (surface.projectIndex > 0)
                        script << surface.projectIndex;
                    else
                        script << "\"oo_src_" << material << "\"";
                    script << "\nENDIF\n";
                    last = material;
                }
                const auto& e = polygons[i];
                const auto& face = piece.faces[i];
                if (face.mapped) {
                    script << "PGON{3} 3, 0, 2, 0, 4";
                    for (int k = 0; k < 3; ++k)
                        script << ", " << e[k] << ", " << face.uv[k].x << ", " << face.uv[k].y;
                    script << '\n';
                } else {
                    script << "PGON 3, 0, 2, " << e[0] << ", " << e[1] << ", " << e[2] << '\n';
                }
            }
            script << "BODY -1\n";
        }
    };
    std::vector<Piece> elevations;
    elevations.reserve(pieces.size());
    for (const auto& piece : pieces)
        elevations.push_back(Simplify(piece, displayControls || elevationSilhouette ? Detail::Maximum : Detail::Balanced));
    if (displayControls)
        script << "oo_simple = 0\n"
                  "IF (GLOB_VIEW_TYPE = 3 OR GLOB_VIEW_TYPE = 6 OR GLOB_PREVIEW_MODE = 1) AND oo_detail_3d = 1 THEN oo_simple = 1\n"
                  "IF GLOB_VIEW_TYPE = 4 AND oo_section = 1 THEN oo_simple = 1\n"
                  "IF GLOB_VIEW_TYPE = 5 AND oo_elevation = 1 THEN oo_simple = 1\n"
                  "IF oo_simple THEN\n";
    else
        script << "IF GLOB_VIEW_TYPE = 5 OR GLOB_PREVIEW_MODE = 1 THEN\n";
    writeBodies(elevations, true);
    script << "ELSE\n";
    writeBodies(pieces, false);
    script << "ENDIF\nDEL 8\n";
    if (displayControls && saved) {
        script << "END\n";
        for (int i=0;i<3;++i) {
            script << 4601+i << ":\n"
                   << "IF oo_doc_fill THEN\n"
                      "    PEN oo_doc_fill_pen\n"
                      "    MATERIAL 0\n";
            const auto fills=DrawingFills((*saved)[i]);
            for (const auto& cell : fills) {
                script << "PLANE 4";
                for (const auto p : cell.corners) script << ", " << p.x << ", 0, " << p.y;
                script << '\n';
            }
            if (fills.empty() && coverage) {
                for (const auto& polygon : (*coverage)[i]) {
                    std::size_t count=0;
                    for (const auto& ring : polygon)
                        if (ring.size()>=3) count+=ring.size()+(polygon.size()>1);
                    if (count<3) continue;
                    script << "PLANE_ " << count;
                    for (const auto& ring : polygon) {
                        if (ring.size()<3) continue;
                        for (const auto p : ring) script << ",\n    " << p.x << ", 0, " << p.y << ", 0";
                        if (polygon.size()>1)
                            script << ",\n    " << ring.front().x << ", 0, " << ring.front().y << ", -1";
                    }
                    script << '\n';
                }
            }
            script << "ENDIF\nPEN oo_doc_pen\n";
            for (const auto& line : (*saved)[i])
                if (!line.filled || line.annotation)
                    script << "LIN_ " << line.a.x << ", -0.00001, " << line.a.y << ", "
                           << line.b.x << ", -0.00001, " << line.b.y << '\n';
            script << "RETURN\n";
        }
    }
    return script.str();
}

} // namespace claro
