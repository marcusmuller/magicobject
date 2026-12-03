#include "Language.hpp"
#include "DrawingReview.hpp"
#include "Assistant.hpp"
#include <clipper2/clipper.h>

#include <windows.h>
#include <ole2.h>
using std::min;
using std::max;
#include <gdiplus.h>
#include <rapidjson/document.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

namespace magic {
namespace {

using namespace claro;
constexpr int Panel=210, Height=248;
constexpr std::uint32_t White=0xfff6f8fc, Ink=0xff182836, Blue=0xff2f57bc, Repair=0xffb72d53;
using Key=std::pair<long long,long long>;

bool Plain(const claro::Line& line)
{
    return !line.group && !line.decoration && !line.annotation && !line.filled && line.rgb<0;
}

double Length(const claro::Line& line)
{
    return std::hypot(line.b.x-line.a.x,line.b.y-line.a.y);
}

Point2 Between(const claro::Line& line,double t)
{
    return {line.a.x+(line.b.x-line.a.x)*t,line.a.y+(line.b.y-line.a.y)*t};
}

void JoinLines(std::vector<claro::Line>& sketch,Bounds bounds)
{
    if (sketch.empty()) return;
    const auto extent=bounds.high-bounds.low;
    const double step=std::max({extent.x,extent.y,1e-8})*1e-6;
    const auto key=[&](Point2 point) -> Key {
        return {std::llround((point.x-bounds.low.x)/step),std::llround((point.y-bounds.low.y)/step)};
    };
    std::map<Key,std::vector<std::size_t>> neighbors;
    std::set<std::pair<Key,Key>> duplicates;
    std::vector<bool> retired(sketch.size(),false);
    for (std::size_t i=0;i<sketch.size();++i) {
        const auto& line=sketch[i];
        if (!Plain(line)) continue;
        const auto a=key(line.a), b=key(line.b);
        if (a==b || !duplicates.emplace(std::min(a,b),std::max(a,b)).second) {
            retired[i]=true;
            continue;
        }
        neighbors[a].push_back(i);
        neighbors[b].push_back(i);
    }
    std::vector<claro::Line> clean;
    clean.reserve(sketch.size());
    for (std::size_t i=0;i<sketch.size();++i) {
        if (retired[i]) continue;
        auto line=sketch[i];
        if (!Plain(line)) {
            clean.push_back(line);
            continue;
        }
        retired[i]=true;
        const auto follow=[&](Point2& end,const Point2& other) {
            for (;;) {
                const auto at=key(end);
                const auto& adjacent=neighbors.at(at);
                if (adjacent.size()!=2) return;
                const auto candidate=!retired[adjacent[0]] ? adjacent[0] : adjacent[1];
                if (retired[candidate]) return;
                const auto& segment=sketch[candidate];
                const auto next=key(segment.a)==at ? segment.b : segment.a;
                const auto ax=end.x-other.x, ay=end.y-other.y, bx=next.x-end.x, by=next.y-end.y;
                const auto product=std::hypot(ax,ay)*std::hypot(bx,by);
                if (product==0 || ax*bx+ay*by<=0 || std::abs(ax*by-ay*bx)>product*.012) return;
                // Keep the merged line within the quantization tolerance of its original join.
                if (std::abs(ax*by-ay*bx)>step*std::hypot(ax+bx,ay+by)*3) return;
                end=next;
                retired[candidate]=true;
            }
        };
        follow(line.a,line.b);
        follow(line.b,line.a);
        clean.push_back(line);
    }
    sketch=std::move(clean);
}

struct Projection {
    Bounds bounds;
    double scale;
    Projection(Bounds scene,Symbol symbol)
    {
        const auto a=Orthographic(scene.low,symbol), b=Orthographic(scene.high,symbol);
        bounds={{std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)},
            {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)}};
        const auto delta=bounds.high-bounds.low;
        scale=184./std::max({delta.x,delta.y,1e-8});
    }
    Point2 Screen(Point2 p) const
    {
        const auto center=(bounds.low+bounds.high)*.5;
        return {Panel*.5+(p.x-center.x)*scale,Height*.55-(p.y-center.y)*scale};
    }
};

template<class Plot>
void Trace(Point2 a,Point2 b,Plot plot)
{
    const int count=std::max(1,static_cast<int>(std::ceil(std::hypot(b.x-a.x,b.y-a.y))));
    for (int i=0;i<=count;++i) {
        const auto t=double(i)/count;
        plot(static_cast<int>(std::lround(a.x+(b.x-a.x)*t)),static_cast<int>(std::lround(a.y+(b.y-a.y)*t)));
    }
}

struct Mask {
    std::vector<unsigned char> cells=std::vector<unsigned char>(Panel*Height,0);
    bool Get(Point2 p) const
    {
        const auto x=std::lround(p.x),y=std::lround(p.y);
        return x>=0 && x<Panel && y>=0 && y<Height && cells[y*Panel+x];
    }
    void Draw(const Projection& camera,const claro::Line& line,int tolerance)
    {
        Trace(camera.Screen(line.a),camera.Screen(line.b),[&](int x,int y) {
            for (int j=std::max(0,y-tolerance);j<std::min(Height,y+tolerance+1);++j)
                for (int i=std::max(0,x-tolerance);i<std::min(Panel,x+tolerance+1);++i)
                    cells[j*Panel+i]=1;
        });
    }
};

// Preserve distinct masses and large openings while removing fine cuts below normal symbol resolution.
std::vector<claro::Line> LegibleOutline(const Projection& camera,const std::vector<FillPolygon>& input,
    std::vector<FillPolygon>& fill)
{
    using namespace Clipper2Lib;
    constexpr double Grid=1000000.;
    const double quantum=184./(camera.scale*Grid);
    const auto origin=camera.bounds.low;
    Paths64 paths;
    for (const auto& polygon : input) {
        for (std::size_t i=0;i<polygon.size();++i) {
            Path64 ring;
            for (const auto& p : polygon[i])
                ring.emplace_back(std::llround((p.x-origin.x)/quantum),std::llround((p.y-origin.y)/quantum));
            if (ring.size()<3) continue;
            if ((Area(ring)>0)!=(i==0)) std::reverse(ring.begin(),ring.end());
            paths.push_back(std::move(ring));
        }
    }
    const double originalArea=Area(paths);
    if (originalArea<=0.) return {};
    auto closed=InflatePaths(InflatePaths(paths,4500.,JoinType::Round,EndType::Polygon),
        -4500.,JoinType::Round,EndType::Polygon);
    Paths64 cleaned;
    for (auto& path : closed) {
        const auto area=Area(path);
        if (area<0 && -area<.00026*Grid*Grid) continue;
        const auto simpler=SimplifyPath(path,1900.);
        cleaned.push_back(simpler.size()>=3 && Area(simpler)*area>0 ? simpler : std::move(path));
    }
    if (cleaned.empty() || Area(cleaned)>originalArea*1.22 || Area(cleaned)<originalArea*.91)
        return {};
    Clipper64 clipper;
    clipper.AddSubject(cleaned);
    PolyTree64 tree;
    clipper.Execute(ClipType::Union,FillRule::NonZero,tree);
    std::vector<claro::Line> drawing;
    const auto decode=[&](const Path64& path) {
        std::vector<Point2> loop;
        for (const auto point : path) loop.push_back({origin.x+point.x*quantum,origin.y+point.y*quantum});
        for (std::size_t i=0;i<loop.size();++i) drawing.push_back({loop[i],loop[(i+1)%loop.size()]});
        return loop;
    };
    const auto append=[&](const auto& visit,const PolyPath64& outer) -> void {
        const auto index=fill.size();
        fill.push_back({decode(outer.Polygon())});
        for (const auto& hole : outer) fill[index].push_back(decode(hole->Polygon()));
        for (const auto& hole : outer)
            for (const auto& island : *hole)
                visit(visit,*island);
    };
    for (const auto& outer : tree) append(append,*outer);
    return drawing;
}

std::vector<claro::Line> OpenGaps(const Projection& camera,const std::vector<claro::Line>& drawing,
    const Mask& reference)
{
    struct Endpoint { Point2 position, inner, screen; };
    std::map<Key,std::vector<Endpoint>> endpoints;
    for (const auto& line : drawing) {
        if (!Plain(line)) continue;
        const auto add=[&](Point2 position,Point2 inner) {
            const auto p=camera.Screen(position);
            endpoints[{std::llround(p.x*20),std::llround(p.y*20)}].push_back({position,inner,p});
        };
        add(line.a,line.b);
        add(line.b,line.a);
    }
    std::vector<Endpoint> open;
    for (const auto& entry : endpoints)
        if (entry.second.size()==1) open.push_back(entry.second.front());
    std::vector<claro::Line> links;
    const auto toward=[](Point2 tip,Point2 inner,double dx,double dy,double span) {
        const auto x=tip.x-inner.x,y=tip.y-inner.y;
        return x*dx+y*dy>=.96*std::hypot(x,y)*span;
    };
    for (std::size_t i=0;i<open.size();++i) {
        const auto& a=open[i];
        for (std::size_t j=i+1;j<open.size();++j) {
            const auto& b=open[j];
            if (b.screen.x-a.screen.x>16.1) break;
            const auto pixels=std::hypot(b.screen.x-a.screen.x,b.screen.y-a.screen.y);
            if (pixels<.6 || pixels>16.) continue;
            const auto dx=b.position.x-a.position.x,dy=b.position.y-a.position.y;
            const auto span=std::hypot(dx,dy);
            if (!toward(a.position,a.inner,dx,dy,span) || !toward(b.position,b.inner,-dx,-dy,span))
                continue;
            const claro::Line bridge{a.position,b.position};
            bool supported=true;
            for (int step=1;step<8;++step)
                if (!reference.Get(camera.Screen(Between(bridge,step/8.)))) { supported=false; break; }
            if (supported) links.push_back(bridge);
        }
    }
    std::stable_sort(links.begin(),links.end(),[](const auto& a,const auto& b){return Length(a)<Length(b);});
    return links;
}

std::vector<claro::Line> Propose(const Projection& camera,const std::vector<claro::Line>& current,
    std::vector<claro::Line> reference)
{
    JoinLines(reference,camera.bounds);
    Mask occupied;
    for (const auto& stroke : current)
        if (Plain(stroke)) occupied.Draw(camera,stroke,1);
    std::vector<claro::Line> found;
    for (const auto& line : reference) {
        const auto pixels=Length(line)*camera.scale;
        if (pixels<4.) continue;
        const auto steps=static_cast<int>(std::ceil(pixels));
        int first=-1;
        for (int i=0;i<=steps;++i) {
            const auto t=double(i)/steps;
            if (i<steps && !occupied.Get(camera.Screen(Between(line,(i+.5)/steps)))) {
                if (first<0) first=i;
            } else if (first>=0) {
                if (i-first>=4) {
                    // Extend a short way into both adjoining strokes, up to the original edge endpoints.
                    found.push_back({Between(line,std::max(0.,double(first-2)/steps)),
                        Between(line,std::min(1.,t+2./steps))});
                }
                first=-1;
            }
        }
    }
    std::stable_sort(found.begin(),found.end(),[](const auto& a,const auto& b){return Length(a)>Length(b);});
    Mask support;
    for (const auto& line : reference)
        support.Draw(camera,line,2);
    std::vector<claro::Line> proposals;
    auto gaps=OpenGaps(camera,current,support);
    for (const auto& bridge : gaps) {
        if (occupied.Get(camera.Screen(Between(bridge,.5)))) continue;
        proposals.push_back(bridge);
        occupied.Draw(camera,bridge,2);
        if (proposals.size()==4) break;
    }
    for (const auto& candidate : found) {
        if (occupied.Get(camera.Screen(Between(candidate,.5)))) continue;
        proposals.push_back(candidate);
        occupied.Draw(camera,candidate,3);
        if (proposals.size()==8) break;
    }
    return proposals;
}

std::vector<char> Evidence(const std::vector<Piece>& mesh,Symbol symbol,const Projection& camera,
    const std::vector<claro::Line>& drawing,const std::vector<claro::Line>& proposals)
{
    Canvas frame(Panel*2,Height);
    std::fill(frame.pixels.begin(),frame.pixels.end(),White);
    const auto project=[&](Vec3 point) {
        const auto view=Orthographic(point,symbol);
        const auto pixel=camera.Screen({view.x,view.y});
        return Projected{pixel.x,pixel.y,view.z};
    };
    const Vec3 viewLight=Unit({-.5,-.65,.7});
    const std::array<std::array<int,3>,6> colors{{{157,183,210},{210,171,141},{110,174,163},
        {187,156,204},{208,190,131},{139,163,193}}};
    for (std::size_t i=0;i<mesh.size();++i) {
        const auto& piece=mesh[i];
        std::vector<Projected> vertices;
        vertices.reserve(piece.vertices.size());
        for (const auto vertex : piece.vertices) vertices.push_back(project(vertex));
        for (const auto& face : piece.faces) {
            const auto a=vertices[face.v[0]], b=vertices[face.v[1]], c=vertices[face.v[2]];
            const auto n=Unit(Cross({b.x-a.x,b.y-a.y,(b.z-a.z)*camera.scale},
                {c.x-a.x,c.y-a.y,(c.z-a.z)*camera.scale}));
            const auto shade=.64+.36*std::abs(Dot(n,viewLight));
            const auto& rgb=colors[i%colors.size()];
            const auto color=(static_cast<std::uint32_t>(rgb[0]*shade)<<16) |
                (static_cast<std::uint32_t>(rgb[1]*shade)<<8) | static_cast<std::uint32_t>(rgb[2]*shade);
            frame.Draw(a,b,c,static_cast<int>(i),color,nullptr,{},1.,0,Panel);
        }
    }
    Gdiplus::Bitmap bitmap(frame.width,frame.height,frame.width*4,PixelFormat32bppRGB,
        reinterpret_cast<BYTE*>(frame.pixels.data()));
    Gdiplus::Graphics graphics(&bitmap);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::Font font(L"Segoe UI",12.f,Gdiplus::FontStyleBold,Gdiplus::UnitPixel);
    Gdiplus::SolidBrush ink{Gdiplus::Color(Ink)}, labelBg{Gdiplus::Color(White)};
    Gdiplus::Pen drawn(Gdiplus::Color(Blue),1.1f), newLine(Gdiplus::Color(Repair),2.2f);
    Gdiplus::Pen divider(Gdiplus::Color(255,200,212,226),1.f);
    graphics.DrawLine(&divider,Panel,0,Panel,Height);
    const wchar_t* names[]{L"Planta",L"Frontal",L"Lateral"};
    const auto title=std::wstring(names[static_cast<int>(symbol)])+L" · referência 3D";
    graphics.DrawString(title.c_str(),-1,&font,Gdiplus::PointF(9,7),&ink);
    graphics.DrawString(L"Símbolo · propostas em rosa",-1,&font,Gdiplus::PointF(Panel+8,7),&ink);
    const auto draw=[&](const claro::Line& line,Gdiplus::Pen& pen) {
        const auto a=camera.Screen(line.a), b=camera.Screen(line.b);
        graphics.DrawLine(&pen,float(Panel+a.x),float(a.y),float(Panel+b.x),float(b.y));
    };
    for (const auto& line : drawing)
        if (Plain(line)) draw(line,drawn);
    for (const auto& candidate : proposals)
        draw(candidate,newLine);
    for (std::size_t i=0;i<proposals.size();++i) {
        const auto midpoint=camera.Screen(Between(proposals[i],.5));
        const auto x=float(Panel+midpoint.x+3),y=float(midpoint.y-15);
        graphics.FillRectangle(&labelBg,x,y,16.f,16.f);
        const auto index=std::to_wstring(i+1);
        graphics.DrawString(index.c_str(),-1,&font,Gdiplus::PointF(x,y),&ink);
    }
    graphics.Flush(Gdiplus::FlushIntentionSync);
    return PreviewForAnalysis(frame,false);
}


struct WeaveMaterial {
    int id;
    const Surface* texture;
};

std::vector<WeaveMaterial> WeaveMaterials(const std::vector<Piece>& mesh,const std::map<int,Surface>* colors)
{
    if (!colors) return {};
    std::map<int,double> area;
    for (const auto& piece : mesh)
        for (const auto& face : piece.faces) {
            const auto it=colors->find(face.material);
            if (!face.mapped || it==colors->end() || it->second.preview.empty()) continue;
            const auto normal=Cross(piece.vertices[face.v[1]]-piece.vertices[face.v[0]],
                piece.vertices[face.v[2]]-piece.vertices[face.v[0]]);
            area[face.material]+=std::sqrt(Dot(normal,normal));
        }
    std::vector<std::pair<double,int>> ranking;
    for (const auto& [id,value] : area) ranking.emplace_back(value,id);
    std::sort(ranking.rbegin(),ranking.rend());
    std::vector<WeaveMaterial> result;
    for (const auto& [size,id] : ranking) {
        const auto& texture=colors->at(id);
        if (size>0 && texture.previewWidth>0 && texture.previewHeight>0) result.push_back({id,&texture});
        if (result.size()==8) break;
    }
    return result;
}

std::vector<char> Swatches(const std::vector<WeaveMaterial>& materials)
{
    constexpr int W=120,H=145;
    Canvas frame(W*static_cast<int>(std::min<std::size_t>(4,materials.size())),H*(materials.size()>4 ? 2 : 1));
    std::fill(frame.pixels.begin(),frame.pixels.end(),White);
    for (std::size_t i=0;i<materials.size();++i) {
        const auto& image=*materials[i].texture;
        for (int y=0;y<110;++y)
            for (int x=0;x<110;++x) {
                const auto pixel=image.preview[(y*image.previewHeight/110)*image.previewWidth+x*image.previewWidth/110];
                const auto row=y+5+H*(i/4), col=x+5+W*(i%4);
                frame.pixels[row*frame.width+col]=(pixel>>24)==0 ? White : pixel;
            }
    }
    Gdiplus::Bitmap bitmap(frame.width,frame.height,frame.width*4,PixelFormat32bppRGB,
        reinterpret_cast<BYTE*>(frame.pixels.data()));
    Gdiplus::Graphics graphics(&bitmap);
    Gdiplus::Font font(L"Segoe UI",16.f,Gdiplus::FontStyleBold,Gdiplus::UnitPixel);
    Gdiplus::SolidBrush ink{Gdiplus::Color(Ink)};
    for (std::size_t i=0;i<materials.size();++i) {
        const auto label=std::to_wstring(i+1);
        graphics.DrawString(label.c_str(),-1,&font,Gdiplus::PointF(float(8+W*(i%4)),float(118+H*(i/4))),&ink);
    }
    graphics.Flush(Gdiplus::FlushIntentionSync);
    return PreviewForAnalysis(frame,false);
}

std::vector<claro::Line> DrawWeave(const std::vector<Piece>& mesh,const Projection& camera,Symbol view,int material)
{
    Canvas coverage(Panel,Height,true);
    for (const auto& piece : mesh) {
        std::vector<Projected> points;
        points.reserve(piece.vertices.size());
        for (auto vertex : piece.vertices) {
            const auto p=Orthographic(vertex,view);
            const auto pixel=camera.Screen({p.x,p.y});
            points.push_back({pixel.x,pixel.y,p.z});
        }
        for (const auto& face : piece.faces)
            coverage.Draw(points[face.v[0]],points[face.v[1]],points[face.v[2]],0,0,nullptr,{},1.,0,Panel,face.material);
    }
    int lowX=Panel,highX=0,lowY=Height,highY=0,area=0;
    const auto filled=[&](int x,int y) {
        const auto i=y*Panel+x;
        return coverage.owners[i]>=0 && coverage.materials[i]==material;
    };
    const auto visible=[&](int x,int y) {
        return x>=1 && x<Panel-1 && y>=1 && y<Height-1 &&
            filled(x,y) && filled(x-1,y) && filled(x+1,y) && filled(x,y-1) && filled(x,y+1);
    };
    for (int y=1;y<Height-1;++y)
        for (int x=1;x<Panel-1;++x)
            if (visible(x,y)) {
                ++area;
                lowX=std::min(lowX,x); highX=std::max(highX,x);
                lowY=std::min(lowY,y); highY=std::max(highY,y);
            }
    if (area<180 || highX-lowX<14 || highY-lowY<14) return {};
    const auto radius=std::max(3.,std::max(highX-lowX,highY-lowY)/28.);
    const auto center=(camera.bounds.low+camera.bounds.high)*.5;
    const auto point=[&](Point2 pixel) -> Point2 {
        return {center.x+(pixel.x-Panel*.5)/camera.scale,center.y-(pixel.y-Height*.55)/camera.scale};
    };
    std::vector<claro::Line> result;
    constexpr double pi=3.141592653589793;
    for (int row=0;lowY+row*radius*1.5<highY+radius;++row)
        for (int col=-1;lowX+col*radius*std::sqrt(3.)<highX+radius;++col) {
            const Point2 cell{lowX+(col+(row%2)*.5)*radius*std::sqrt(3.),lowY+row*radius*1.5};
            const auto at=[&](int i) -> Point2 {
                return {cell.x+radius*std::cos(pi/6+i*pi/3),cell.y+radius*std::sin(pi/6+i*pi/3)};
            };
            for (const int edge : {0,1,2}) {
                const auto a=at(edge),b=at(edge+1);
                const claro::Line edgeLine{a,b};
                constexpr int samples=24;
                int start=-1;
                for (int step=0;step<=samples;++step) {
                    const auto q=Between(edgeLine,(step+.5)/samples);
                    if (step<samples && visible(int(std::lround(q.x)),int(std::lround(q.y)))) {
                        if (start<0) start=step;
                    } else if (start>=0) {
                        if (step-start>=3)
                            result.push_back({point(Between(edgeLine,double(start)/samples)),
                                point(Between(edgeLine,double(step)/samples)),0,-1,true,false,false});
                        start=-1;
                    }
                }
            }
        }
    // Recover the perimeter of the visible texture area as a continuous drafting contour.
    using namespace Clipper2Lib;
    Paths64 runs;
    for (int y=lowY;y<=highY;++y) {
        int start=-1;
        for (int x=lowX;x<=highX+1;++x) {
            if (x<=highX && filled(x,y)) { if (start<0) start=x; }
            else if (start>=0) {
                runs.push_back({{start,y},{x,y},{x,y+1},{start,y+1}});
                start=-1;
            }
        }
    }
    const auto contours=SimplifyPaths(Union(runs,FillRule::NonZero),1.15);
    for (const auto& ring : contours) {
        if (std::abs(Area(ring))<12.) continue;
        for (std::size_t i=0;i<ring.size();++i) {
            const auto a=ring[i], b=ring[(i+1)%ring.size()];
            result.push_back({point({double(a.x),double(a.y)}),point({double(b.x),double(b.y)}),0,-1,true,false,false});
        }
    }
    return result;
}

} // namespace

bool SameDrawing(const std::vector<claro::Line>& a,const std::vector<claro::Line>& b)
{
    return a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin(),[](const auto& x,const auto& y) {
        return std::tie(x.a.x,x.a.y,x.b.x,x.b.y,x.group,x.rgb,x.decoration,x.annotation,x.filled)==
            std::tie(y.a.x,y.a.y,y.b.x,y.b.y,y.group,y.rgb,y.decoration,y.annotation,y.filled);
    });
}

DrawingReview ReviewDrawing(const std::wstring& model,const std::vector<claro::Piece>& mesh,
    claro::Symbols current,bool silhouette,const std::wstring& instructions,std::array<bool,3> generated,const std::map<int,claro::Surface>* colors,
    const std::vector<claro::Line>* axon,double azimuth,double elevation,Vec3 factors)
{
    struct GraphicsScope {
        ULONG_PTR token=0;
        GraphicsScope() {
            Gdiplus::GdiplusStartupInput input;
            Gdiplus::GdiplusStartup(&token,&input,nullptr);
        }
        ~GraphicsScope() { if (token) Gdiplus::GdiplusShutdown(token); }
    } graphics;
    if (!graphics.token) throw std::runtime_error("Não foi possível preparar as imagens das vistas.");
    DrawingReview review;
    for (int i=0;i<3;++i) review.before[i]=std::move(current[i]);
    review.hasAxon=axon!=nullptr;
    if (axon) review.before[3]=*axon;
    review.after=review.before;
    const auto bounds=claro::Measure(mesh);
    std::vector<Piece> modelAxon;
    Bounds axonBounds{};
    if (axon) {
        constexpr double rad=.0174532925199433;
        const auto az=azimuth*rad,el=elevation*rad;
        const Vec3 right{std::cos(az),std::sin(az),0};
        const Vec3 toward{-std::sin(az)*std::cos(el),std::cos(az)*std::cos(el),std::sin(el)};
        const auto up=Cross(right,toward);
        modelAxon=mesh;
        for (auto& piece : modelAxon)
            for (auto& p : piece.vertices) {
                const auto v=ScaleAxes(p,factors);
                p={Dot(v,right),Dot(v,up),Dot(v,toward)};
            }
        axonBounds=Measure(modelAxon);
    }
    const int viewsCount=axon ? 4 : 3;
    const auto viewType=[](int i) { return i==3 ? Symbol::Top : static_cast<Symbol>(i); };
    const auto viewBounds=[&](int i) { return i==3 ? axonBounds : bounds; };
    const auto geometry=[&](int i) -> const std::vector<Piece>& { return i==3 ? modelAxon : mesh; };
    std::array<std::vector<claro::Line>,4> candidates;
    std::vector<std::vector<char>> images;
    std::ostringstream prompt;
    prompt << "Você é revisor de simbologia CAD. Compare as imagens na ordem planta, frontal, lateral e axonométrica quando disponível. "
        "À esquerda está a projeção da malha 3D original com peças sombreadas. À direita o desenho atual "
        "em azul e trechos candidatos em rosa, numerados na própria vista. "
        "Selecione apenas trechos que completam uma linha interrompida ou representam uma aresta útil "
        "e realmente visível no 3D. Preserve vazios e evite duplicatas ou detalhes poluídos. "
        "Os IDs recomeçam em cada imagem. Devolva arrays de IDs para planta, frontal e lateral "
        "e para axonometria quando existir. Resuma em português o que muda no desenho, sem explicar o formato ou o sistema de IDs. Se nada for convincente, devolva arrays vazios. "
        "Disponíveis por vista: ";
    for (int i=0;i<viewsCount;++i) {
        const auto symbol=viewType(i);
        const Projection camera(viewBounds(i),symbol);
        auto& drawing=review.after[i];
        const auto before=drawing.size();
        JoinLines(drawing,camera.bounds);
        review.joined+=static_cast<unsigned>(before-drawing.size());
        auto original=MakeSymbol(geometry(i),silhouette,symbol);
        {
            auto detail=MakeSymbol(geometry(i),false,symbol);
            Mask support;
            for (const auto& line : detail) support.Draw(camera,line,1);
            const auto repairs=OpenGaps(camera,drawing,support);
            std::set<Key> used;
            const auto endpoint=[&](Point2 p) -> Key {
                const auto q=camera.Screen(p);
                return {std::llround(q.x*20),std::llround(q.y*20)};
            };
            unsigned repaired=0;
            for (const auto& bridge : repairs) {
                const auto a=endpoint(bridge.a),b=endpoint(bridge.b);
                if (used.count(a) || used.count(b)) continue;
                used.insert(a); used.insert(b);
                drawing.push_back(bridge);
                if (++repaired==12) break;
            }
            review.restored+=repaired;
            if (i==3 || generated[i]) original=std::move(detail);
            candidates[i]=Propose(camera,drawing,std::move(original));
        }
        images.push_back(Evidence(geometry(i),symbol,camera,drawing,candidates[i]));
        prompt << candidates[i].size() << (i+1==viewsCount ? ". " : ", ");
    }
    if (!instructions.empty())
        prompt << "Preferência de desenho informada pelo usuário: " << Utf8(instructions) << '.';
    const auto materials=WeaveMaterials(mesh,colors);
    if (!materials.empty()) {
        images.push_back(Swatches(materials));
        prompt << " Nomes das amostras (use somente como contexto): ";
        for (std::size_t i=0;i<materials.size();++i)
            prompt << i+1 << "= " << Utf8(materials[i].texture->name.substr(0,85)) << "; ";
        prompt << " A última imagem contém amostras de texturas numeradas separadamente. "
            "Indique em trama_material o número de UMA amostra que mostre aberturas hexagonais regulares de palhinha, "
            "como tela de encosto de cadeira. Se for madeira, tecido fechado, grade quadrada ou se tiver dúvida, use 0. "
            "Escolha com base na imagem, não pela categoria do objeto.";
    }
    constexpr auto schema=R"({"type":"object","properties":{"planta":{"type":"array","items":{"type":"integer","minimum":1,"maximum":8},"maxItems":8},"frontal":{"type":"array","items":{"type":"integer","minimum":1,"maximum":8},"maxItems":8},"lateral":{"type":"array","items":{"type":"integer","minimum":1,"maximum":8},"maxItems":8},"axonometria":{"type":"array","items":{"type":"integer","minimum":1,"maximum":8},"maxItems":8},"explicacao":{"type":"string"},"trama_material":{"type":"integer","minimum":0,"maximum":8}},"required":["planta","frontal","lateral","explicacao"]})";
    rapidjson::Document data;
    const bool hasCandidates=std::any_of(candidates.begin(),candidates.end(),[](const auto& list){return !list.empty();});
    if (hasCandidates || !materials.empty()) {
        try {
            const auto response=AskVision(model,prompt.str(),schema,images);
            data.Parse(response.data(),response.size());
        } catch (const std::exception& error) {
            review.explanation=L"Revisão geométrica concluída. Modelo visual indisponível. "+FromUtf8(error.what());
        }
    }
    if (!data.IsObject()) data.SetObject();
    const char* views[]{"planta","frontal","lateral","axonometria"};
    bool rejectedSelection=false;
    for (int i=0;i<viewsCount;++i) {
        const auto field=data.FindMember(views[i]);
        if (field==data.MemberEnd() || !field->value.IsArray()) continue;
        std::set<unsigned> added;
        for (const auto& item : field->value.GetArray()) {
            if (!item.IsUint() || !item.GetUint() || item.GetUint()>candidates[i].size()) {
                rejectedSelection=true;
                continue;
            }
            if (!added.insert(item.GetUint()).second) continue;
            review.after[i].push_back(candidates[i][item.GetUint()-1]);
            ++review.restored;
        }
    }
    for (int i=0;i<viewsCount;++i) {
        const auto count=review.after[i].size();
        JoinLines(review.after[i],Projection(viewBounds(i),viewType(i)).bounds);
        review.joined+=static_cast<unsigned>(count-review.after[i].size());
    }
    const auto explanation=data.FindMember("explicacao");
    if (rejectedSelection)
        review.explanation=review.restored ? desktop::Tr(L"Trechos recuperados e conferidos com a projeção 3D.") :
            desktop::Tr(L"Nenhum trecho adicional foi confirmado nas vistas.");
    else if (explanation!=data.MemberEnd() && explanation->value.IsString())
        review.explanation=FromUtf8(explanation->value.GetString());
    const auto weave=data.FindMember("trama_material");
    const WeaveMaterial* selected=nullptr;
    const auto namedWeave=[](std::wstring name) {
        if (!name.empty()) CharLowerBuffW(name.data(),static_cast<DWORD>(name.size()));
        for (const auto* word : {L"palhinha",L"palha trançada",L"cane webbing",L"rattan weave",L"trama cadeira",L"trama de cadeira"})
            if (name.find(word)!=name.npos) return true;
        return false;
    };
    auto declared=std::find_if(materials.begin(),materials.end(),[&](const auto& entry) {
        return namedWeave(entry.texture->name);
    });
    if (declared!=materials.end() && std::none_of(std::next(declared),materials.end(),[&](const auto& entry) {
            return namedWeave(entry.texture->name);
        })) selected=&*declared;
    if (!selected && weave!=data.MemberEnd() && weave->value.IsUint() && weave->value.GetUint()>0 &&
            weave->value.GetUint()<=materials.size()) selected=&materials[weave->value.GetUint()-1];
    if (selected) {
        const auto& material=*selected;
        for (int i=0;i<viewsCount;++i) {
            const auto view=viewType(i);
            auto& drawing=review.after[i];
            if (std::any_of(drawing.begin(),drawing.end(),[](const auto& line){return line.decoration && !line.group;}))
                continue;
            auto pattern=DrawWeave(geometry(i),Projection(viewBounds(i),view),view,material.id);
            if (pattern.empty()) continue;
            ++review.wovenViews;
            drawing.insert(drawing.end(),pattern.begin(),pattern.end());
        }
        if (review.wovenViews)
            review.explanation=(review.restored ? review.explanation+L"\r\n\r\n" : std::wstring{})+
                desktop::Tr(L"Foi proposto um traçado sextavado editável na área visível da textura de palhinha.");
    }
    if (review.explanation.empty())
        review.explanation=review.restored || review.joined ?
            desktop::Tr(L"Trechos revisados com apoio das projeções 3D.") :
            desktop::Tr(L"A geometria dos símbolos já está coerente com o modelo.");
    return review;
}

} // namespace magic
