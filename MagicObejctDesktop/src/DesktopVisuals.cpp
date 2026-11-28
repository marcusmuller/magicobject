#include "DesktopVisuals.hpp"

#include <ole2.h>
#include <dwmapi.h>
#include <algorithm>
#include <cstring>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#include <sstream>

namespace desktop {
namespace {
using namespace Gdiplus;

struct Symbol { unsigned rgb; const char* path; };
constexpr Symbol symbols[]{
    {0, ""},
#define ICON(name, color, path) {color, path},
#include "Icons.inc"
#undef ICON
};

void PaintPath(GraphicsPath& path,const char* description)
{
    std::istringstream input(description);
    PointF at;
    char command;
    while (input >> command) {
        PointF to, a, b;
        switch (command) {
            case 'M': input >> at.X >> at.Y; path.StartFigure(); break;
            case 'L': input >> to.X >> to.Y; path.AddLine(at,to); at=to; break;
            case 'C':
                input >> a.X >> a.Y >> b.X >> b.Y >> to.X >> to.Y;
                path.AddBezier(at,a,b,to);
                at=to;
                break;
            case 'Z': path.CloseFigure(); break;
        }
    }
}

void Shape(Graphics& graphics, const Gdiplus::Color& color, std::initializer_list<PointF> corners)
{
    SolidBrush brush(color);
    graphics.FillPolygon(&brush,corners.begin(),static_cast<INT>(corners.size()));
}

void Cube(Graphics& g)
{
    Shape(g,Color(255,201,191,255),{{4,7},{12,3},{20,7},{12,11}});
    Shape(g,Color(255,144,119,249),{{4,7},{12,11},{12,21},{4,17}});
    Shape(g,Color(255,76,223,199),{{12,11},{20,7},{20,17},{12,21}});
}

void RoundedPath(GraphicsPath& shape,const RectF& bounds,float radius)
{
    const auto x=bounds.X, y=bounds.Y, w=bounds.Width, h=bounds.Height;
    const auto d=std::min({radius*2,w,h});
    shape.AddArc(x,y,d,d,180,90);
    shape.AddArc(x+w-d,y,d,d,270,90);
    shape.AddArc(x+w-d,y+h-d,d,d,0,90);
    shape.AddArc(x,y+h-d,d,d,90,90);
    shape.CloseFigure();
}
}

static void PaintIcon(Graphics& g, Icon icon, int x, int y, int size, bool inverse)
{
    if (icon==Icon::None)
        return;
    const auto& symbol=symbols[static_cast<unsigned>(icon)];
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(static_cast<REAL>(x),static_cast<REAL>(y));
    g.ScaleTransform(size/24.f,size/24.f);
    GraphicsPath path;
    PaintPath(path,symbol.path);
    const auto rgb=inverse ? 0xe3f2ff : symbol.rgb;
    const Color tone(255,(rgb>>16)&255,(rgb>>8)&255,rgb&255);
    SolidBrush wash(Color(24,tone.GetR(),tone.GetG(),tone.GetB()));
    g.FillPath(&wash,&path);
    Pen pen(tone,1.75f);
    pen.SetLineJoin(LineJoinRound);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    g.DrawPath(&pen,&path);
}

void DrawIcon(HDC dc, Icon icon, int x, int y, int size, bool inverse)
{
    Graphics graphics(dc);
    PaintIcon(graphics,icon,x,y,size,inverse);
}

static void PaintMark(Gdiplus::Graphics& g,int x,int y,int size)
{
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(static_cast<REAL>(x),static_cast<REAL>(y));
    g.ScaleTransform(size/24.f,size/24.f);
    GraphicsPath tile;
    tile.AddArc(0,0,10,10,180,90);
    tile.AddArc(14,0,10,10,270,90);
    tile.AddArc(14,14,10,10,0,90);
    tile.AddArc(0,14,10,10,90,90);
    tile.CloseFigure();
    LinearGradientBrush brush(PointF(0,0),PointF(24,24),Color(255,87,65,194),Color(255,33,28,72));
    g.FillPath(&brush,&tile);
    Cube(g);
}

void DrawMark(HDC dc, int x, int y, int size)
{
    Graphics g(dc);
    PaintMark(g,x,y,size);
}

template<class Paint>
static std::vector<std::uint32_t> DrawPixels(int width,int height,Paint paint)
{
    ULONG_PTR token{};
    const GdiplusStartupInput input;
    if (GdiplusStartup(&token,&input,nullptr)!=Ok) return {};
    struct Session { ULONG_PTR token; ~Session() { GdiplusShutdown(token); } } session{token};
    Bitmap bitmap(width,height,PixelFormat32bppARGB);
    {
        Graphics canvas(&bitmap);
        canvas.Clear(Color(0,0,0,0));
        paint(canvas);
    }
    BitmapData data{};
    const Rect box(0,0,width,height);
    if (bitmap.LockBits(&box,ImageLockModeRead,PixelFormat32bppARGB,&data)!=Ok) return {};
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width)*height);
    for (int row=0;row<height;++row)
        std::memcpy(pixels.data()+static_cast<std::size_t>(row)*width,
            static_cast<const char*>(data.Scan0)+row*data.Stride,static_cast<std::size_t>(width)*4);
    bitmap.UnlockBits(&data);
    return pixels;
}

std::vector<std::uint32_t> MarkPixels(int size)
{
    return DrawPixels(size,size,[size](Graphics& canvas){PaintMark(canvas,0,0,size);});
}

std::vector<std::uint32_t> DonatePixels(const wchar_t* text)
{
    return DrawPixels(DonateWidth,DonateHeight,[text](Graphics& canvas) {
        canvas.SetSmoothingMode(SmoothingModeAntiAlias);
        canvas.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        GraphicsPath shape;
        const RectF bounds(1.f,1.f,DonateWidth-2.f,DonateHeight-2.f);
        RoundedPath(shape,bounds,10.f);
        LinearGradientBrush gold(bounds,Color(255,247,232,198),Color(255,225,203,157),LinearGradientModeVertical);
        canvas.FillPath(&gold,&shape);
        Pen border(Color(255,184,150,79),1.f);
        canvas.DrawPath(&border,&shape);
        FontFamily family(L"Segoe UI");
        Font font(&family,11.f,FontStyleBold,UnitPixel);
        StringFormat format(StringFormat::GenericTypographic());
        RectF measured;
        canvas.MeasureString(text,-1,&font,PointF(),&format,&measured);
        const auto left=(DonateWidth-measured.Width-18.f)*.5f;
        const SolidBrush ink(Color(255,39,32,22));
        canvas.DrawString(text,-1,&font,PointF(left+19.f,5.f),&format,&ink);
        GraphicsPath heart;
        PaintPath(heart,symbols[static_cast<int>(Icon::Heart)].path);
        canvas.TranslateTransform(left,5.f);
        canvas.ScaleTransform(.59f,.59f);
        Pen outline(Color(255,112,74,36),2.f);
        outline.SetLineJoin(LineJoinRound);
        canvas.DrawPath(&outline,&heart);
    });
}

void DrawHero(HDC dc, RECT area, bool dark)
{
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    GraphicsPath hero;
    RoundedPath(hero,RectF(float(area.left),float(area.top),
        float(area.right-area.left),float(area.bottom-area.top)),12.f);
    LinearGradientBrush sky(PointF(float(area.left),float(area.top)),PointF(float(area.right),float(area.bottom)),
        dark ? Color(255,23,32,45) : Color(255,242,249,254),
        dark ? Color(255,40,66,94) : Color(255,202,226,247));
    g.FillPath(&sky,&hero);

}

void Glass(HDC dc, RECT area, COLORREF base, COLORREF edge, float radius, bool lifted, bool focused)
{
    const REAL w=float(area.right-area.left), h=float(area.bottom-area.top);
    if (w<=1 || h<=1)
        return;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeHighQuality);
    const auto color=[](COLORREF value) {
        return Color(226,GetRValue(value),GetGValue(value),GetBValue(value));
    };
    const auto light=[](BYTE component,float mix) {
        return BYTE(component+(255-component)*mix);
    };
    const bool dark=GetRValue(base)+GetGValue(base)+GetBValue(base)<285;
    const float reflection=dark ? .13f : .44f;
    const auto top=Color(dark ? 214 : 212,light(GetRValue(base),reflection),light(GetGValue(base),reflection),
        light(GetBValue(base),reflection));
    const auto bottom=color(base);
    const float x=float(area.left)+1.f,y=float(area.top)+1.f;
    GraphicsPath shape;
    RoundedPath(shape,RectF(x,y,w-2,h-2),radius);
    if (lifted) {
        GraphicsPath shadow;
        shadow.AddPath(&shape,FALSE);
        Matrix offset;
        offset.Translate(0,1.f);
        shadow.Transform(&offset);
        SolidBrush diffuse(Color(dark ? 22 : 18,16,38,60));
        g.FillPath(&diffuse,&shadow);
    }
    LinearGradientBrush gradient(PointF(x,y),PointF(x,y+h),top,bottom);
    g.FillPath(&gradient,&shape);
    Pen contour(color(edge),focused ? 1.75f : 1.f);
    g.DrawPath(&contour,&shape);
    if (h>12) {
        LinearGradientBrush reflection(PointF(x,y),PointF(x+w,y+h*.65f),
            Color(dark ? 88 : 148,255,255,255),Color(0,255,255,255));
        Pen rim(&reflection,.8f);
        GraphicsPath inner;
        RoundedPath(inner,RectF(x+1,y+1,w-4,h-4),std::max(1.f,radius-1.f));
        g.DrawPath(&rim,&inner);
    }
}
void SetDialogTheme(HWND dialog,bool dark)
{
    struct GraphicsLifetime {
        ULONG_PTR token=0;
        GraphicsLifetime() {
            GdiplusStartupInput input;
            GdiplusStartup(&token,&input,nullptr);
        }
        ~GraphicsLifetime() { if (token) GdiplusShutdown(token); }
    };
    static const GraphicsLifetime graphics;
    SetPropW(dialog,L"MagicDialogTheme",reinterpret_cast<HANDLE>(static_cast<INT_PTR>(dark ? 2 : 1)));
    const BOOL caption=dark;
    const int rounded=2;
    DwmSetWindowAttribute(dialog,20,&caption,sizeof(caption));
    DwmSetWindowAttribute(dialog,33,&rounded,sizeof(rounded));
}

bool DialogDark(HWND dialog)
{
    return reinterpret_cast<INT_PTR>(GetPropW(dialog,L"MagicDialogTheme"))==2;
}

bool OwnerDark(HWND owner)
{
    BOOL dark=FALSE;
    if (owner && SUCCEEDED(DwmGetWindowAttribute(owner,20,&dark,sizeof(dark)))) return dark!=FALSE;
    DWORD light=1,bytes=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&bytes);
    return light==0;
}

INT_PTR DialogPalette(HWND dialog,UINT message,WPARAM w,LPARAM)
{
    const bool dark=DialogDark(dialog);
    static const auto darkBody=CreateSolidBrush(RGB(19,26,36)),lightBody=CreateSolidBrush(RGB(236,243,250));
    static const auto darkEdit=CreateSolidBrush(RGB(33,45,60)),lightEdit=CreateSolidBrush(RGB(251,253,255));
    const auto body=dark ? darkBody : lightBody;
    const auto dc=reinterpret_cast<HDC>(w);
    if (message==WM_ERASEBKGND) {
        RECT area{};
        GetClientRect(dialog,&area);
        FillRect(dc,&area,body);
        return TRUE;
    }
    if (message==WM_CTLCOLORSTATIC || message==WM_CTLCOLOREDIT || message==WM_CTLCOLORDLG) {
        SetTextColor(dc,dark ? RGB(229,239,250) : RGB(26,46,69));
        SetBkColor(dc,message==WM_CTLCOLOREDIT ? (dark ? RGB(33,45,60) : RGB(251,253,255)) :
            (dark ? RGB(19,26,36) : RGB(236,243,250)));
        return reinterpret_cast<INT_PTR>(message==WM_CTLCOLOREDIT ? (dark ? darkEdit : lightEdit) : body);
    }
    return FALSE;
}

void DialogButton(const DRAWITEMSTRUCT& item,bool dark,Icon icon,bool active,COLORREF background)
{
    const auto dc=item.hDC;
    auto area=item.rcItem;
    const bool focus=(item.itemState&ODS_FOCUS)!=0;
    const bool selected=(item.itemState&ODS_SELECTED)!=0 || active;
    const bool disabled=(item.itemState&ODS_DISABLED)!=0;
    const auto body=CreateSolidBrush(background!=CLR_INVALID ? background : dark ? RGB(19,26,36) : RGB(236,243,250));
    FillRect(dc,&area,body); DeleteObject(body);
    InflateRect(&area,-1,-1);
    Glass(dc,area,selected ? (dark ? RGB(54,100,143) : RGB(205,229,249)) :
        (dark ? RGB(37,48,62) : RGB(249,252,255)),
        selected || focus ? (dark ? RGB(114,171,223) : RGB(83,145,198)) :
        (dark ? RGB(68,87,108) : RGB(186,207,224)),12.f,true,focus);
    wchar_t label[110]{};
    GetWindowTextW(item.hwndItem,label,110);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,disabled ? RGB(122,133,147) : dark ? RGB(230,240,253) : RGB(27,50,77));
    const auto font=reinterpret_cast<HFONT>(SendMessageW(item.hwndItem,WM_GETFONT,0,0));
    const auto old=font ? SelectObject(dc,font) : nullptr;
    if (icon!=Icon::None) {
        DrawIcon(dc,icon,area.left+10,(area.top+area.bottom-16)/2,16,dark && icon!=Icon::Lock);
        area.left+=32;
    }
    DrawTextW(dc,label,-1,&area,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_END_ELLIPSIS);
    if (old) SelectObject(dc,old);
}

}
