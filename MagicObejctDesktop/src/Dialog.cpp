#include "Language.hpp"
#include "Version.hpp"
#include "Update.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Dialog.hpp"
#include "Project.hpp"
#include "LibraryExport.hpp"
#include "HardwarePreview.hpp"
#include "DesktopVisuals.hpp"
#include "MeshCleanup.hpp"
#include "Assistant.hpp"
#include "DrawingReview.hpp"
#include "ClayPresets.hpp"
#include "SceneTextures.hpp"
#include "Glb.hpp"
#include "PbrPreview.hpp"
#include <dwmapi.h>
#include "SketchUpSetup.hpp"
#include "Import.hpp"
#include "Package.hpp"
#include <commctrl.h>
#include <commdlg.h>
#include <ole2.h>
#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cwctype>
#include <future>
#include <thread>
#include <fstream>
#include <iomanip>
#include <locale>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <set>
#include <stdexcept>
#include <tuple>

namespace claro {
namespace {

enum class ThemeMode { System, Light, Dark };
ThemeMode themeMode=ThemeMode::System;
bool darkTheme=false;
COLORREF Ink = RGB(27, 34, 45);
COLORREF Muted = RGB(83,99,117);
COLORREF Paper = RGB(255, 255, 255);
COLORREF Background = RGB(236,242,248);
COLORREF Accent = RGB(26,93,171);
COLORREF Border = RGB(199,212,225);
COLORREF Selected = RGB(214,232,249);
COLORREF HeaderBackground = RGB(227,237,247);
COLORREF HeaderText = RGB(26,40,56);
COLORREF HeaderMuted = RGB(69,90,114);
constexpr std::array<COLORREF, 4> DetailColors{
    RGB(23, 27, 33), RGB(20, 99, 178), RGB(108, 60, 179), RGB(151, 103, 0)};
constexpr int DetailLimit = static_cast<int>(Detail::Maximum);
constexpr std::array<int,4> DetailMarks{0,40,70,DetailLimit};

COLORREF DetailColor(int reduction)
{
    constexpr std::array<COLORREF,4> darkColors{
        RGB(234,241,248),RGB(120,188,252),RGB(193,153,255),RGB(245,201,97)};
    const auto& colors=darkTheme ? darkColors : DetailColors;
    if (reduction<=40)
        return colors[reduction==0 ? 0 : 1];
    const int upper=reduction<=70 ? 2 : 3;
    const auto fraction=double(reduction-DetailMarks[upper-1])/(DetailMarks[upper]-DetailMarks[upper-1]);
    const auto a=colors[upper-1], b=colors[upper];
    const auto mix=[fraction](int from,int to) { return std::lround(from+(to-from)*fraction); };
    return RGB(mix(GetRValue(a),GetRValue(b)),mix(GetGValue(a),GetGValue(b)),mix(GetBValue(a),GetBValue(b)));
}
constexpr int ComboId = 201, ReplaceId = 202, NameId = 203, ApplyId = 204, CancelId = 205;
constexpr int ResetId = 206, DetailId = 220, PlanId = 230;
constexpr int CompareId = 207, SaveId = 208, RepeatId = 209, ImportId = 211;
constexpr int BatchId = 273, TextureFolderId = 274;
constexpr int SelectToolId = 275, PencilId = 276, EraserId = 277, JoinId = 278, ExplodeId = 279, HatchId = 280;
constexpr int PolylineId = 281, ExtendId = 282, EllipseId = 283, LassoId = 284, TextId = 285;
constexpr int TextInputId = 286, TextStyleId = 287;
constexpr int PointerId = 288, OrthoId = 289, AnnotationSizeId = 290, ApplyAnnotationSizeId = 291;
constexpr int SelectionMenuId = 292, LineMenuId = 293, ToolLabelId = 294, TextFillId = 295;
constexpr int RestoreTexturesId = 296;
constexpr int NextGroupId = 298, FitDrawingId = 330, Snap2DId = 333, SnapMoveId = 334, Tool3DId = 340;
constexpr int Tool3DCount = 7, RendererId = 356, QualityId = 357, PanelId = 360, Focus3DId = 367, OrbitId = 368, ThemeId = 369, AntiAliasId = 370, EnvironmentId = 371, CleanId = 372;
constexpr int PanelCount=7, ScalePresetsId=373, ResetSizeId=374, LocalModelId=375, RunAdviceId=376,
    AdviceTextId=377, AdviceGeometryId=378, AdviceNameId=379, AdviceScaleId=380, SceneSelectId=381,
    VisionId=382, AuthorNameId=383, AuthorEmailId=384, AuthorPhoneId=385, AuthorLogoId=386, ClearLogoId=387,
    AuthorRegionId=389, AuthorSiteId=390, AuthorProductId=391,
    ReferenceAxisId=392, ReferenceMeasureId=393, ReferenceUnitId=394, ApplyReferenceId=395,
    DownloadModelId=396, OpenOllamaId=397, ModelFolderId=398, PromptId=399, EngineSettingsId=400,
    CheckModelId=401;
constexpr int AuthorDescriptionId=437, AuthorKeywordsId=438;
constexpr std::array<int,8> AuthorFieldIds{AuthorNameId,AuthorEmailId,AuthorPhoneId,
    AuthorRegionId,AuthorSiteId,AuthorProductId,AuthorDescriptionId,AuthorKeywordsId};
enum class PreviewMode { Automatic, Gpu, Cpu };
PreviewMode lastPreviewMode = PreviewMode::Automatic;
int lastRenderQuality=1;
constexpr const wchar_t* Tool3DLabels[]{L"Modo de seleção",L"Mover seleção ou objeto",L"Apagar peças marcadas",
    L"Enquadrar 3D",L"Plano XY",L"Snap 3D",L"Pivô"};
constexpr int TransformAngleId=301;
constexpr int TransformApplyId=302, TransformCancelId=303, TransformMenuId=304;
constexpr int TransformWholeId=305, TransformPieceId=306, AxisButtonId=307, PivotButtonId=311;
constexpr int OffsetSliderId=314, AngleSliderId=317, ReduceMarkedId=318;
constexpr UINT ScrollLayoutMessage = WM_APP + 10;
constexpr int IndependentViewsId=404, LinkedViewsId=405;
constexpr int AlignCenterId=406, AlignGroundId=407, AlignCornerId=408, AlignVolumeId=409, AlignResetId=410;
constexpr int AlignMiddleId=411, AlignTopId=412, AlignVertexId=413;
constexpr int UndoScaleId=414, ResetReferenceScaleId=415, OllamaTrayId=416, PivotSliderId=417, MappingMaterialId=420, MappingScopeId=421, MappingEditId=422;
constexpr UINT_PTR NavigationTimer=9;
constexpr int AdviceMeshId=402, UndoAdviceSymbolId=403;
constexpr UINT TextureReviewMessage = WM_APP + 11, FinishUvMessage = WM_APP + 12;
constexpr UINT RepaintDetailMessage = WM_APP + 2;
const std::array<const wchar_t*,11> ToolNames{desktop::Tr(L"Seleção retangular"), desktop::Tr(L"Linha"), desktop::Tr(L"Borracha"),
    desktop::Tr(L"Unir"), desktop::Tr(L"Explodir"), desktop::Tr(L"Trama por região"), desktop::Tr(L"Polilinha"), desktop::Tr(L"Estender"), desktop::Tr(L"Seleção elíptica"), desktop::Tr(L"Laço"), desktop::Tr(L"Texto")};
constexpr int WandId=423, OpenProjectId=424, SaveProjectId=425, ClearMetadataId=426, AiStyleId=427, LibraryNameId=428;
constexpr std::array<int,7> ToolOrder{EraserId,ExtendId,JoinId,ExplodeId,WandId,HatchId,TextId};
constexpr std::array<int,4> SelectionModes{PointerId,SelectToolId,EllipseId,LassoId};
constexpr int Circle2DId=460,Ellipse2DId=461,Rectangle2DId=462,Freehand2DId=463,Bezier2DId=464;
constexpr std::array<int,7> LineModes{PencilId,PolylineId,Circle2DId,Ellipse2DId,Rectangle2DId,Freehand2DId,Bezier2DId};

constexpr bool ShapeTool(int id) { return id>=Circle2DId && id<=Bezier2DId; }

desktop::Icon DrawingGlyph(int id)
{
    using desktop::Icon;
    switch (id) {
        case PencilId: return Icon::Line;
        case PolylineId: return Icon::Polyline;
        case Circle2DId: return Icon::DrawCircle;
        case Ellipse2DId: return Icon::DrawEllipse;
        case Rectangle2DId: return Icon::DrawRectangle;
        case Freehand2DId: return Icon::Freehand;
        case Bezier2DId: return Icon::Bezier;
        default: return Icon::None;
    }
}

constexpr int AxonZoomId=432, AxonFitId=433, AxonAxesId=434, AxonCircleId=435, AxonGizmoId=436;
constexpr Symbol AxonSymbol=static_cast<Symbol>(3);

const wchar_t* ToolName(int id)
{
    if (id==AxonAxesId) return L"Linha com eixos projetados";
    if (id==AxonCircleId) return L"Círculo no plano XY";
    switch (id) {
        case PointerId: return desktop::Tr(L"Selecionar e mover");
        case SelectionMenuId: return L"Modos de seleção";
        case LineMenuId: return desktop::Tr(L"Linhas e formas");
        case Circle2DId: return desktop::Tr(L"Círculo");
        case Ellipse2DId: return desktop::Tr(L"Elipse");
        case Rectangle2DId: return desktop::Tr(L"Retângulo");
        case Freehand2DId: return desktop::Tr(L"Mão livre");
        case Bezier2DId: return desktop::Tr(L"Curva de Bézier");
        case OrthoId: return desktop::Tr(L"Ortho");
        case WandId: return L"Varinha mágica · traçar região fechada";
        default: return id>=SelectToolId && id<=TextId ? ToolNames[id-SelectToolId] : L"";
    }
}
constexpr int EditPlanId = 212, DxfId = 213, UndoId = 214, RestorePlanId = 215, DeletePlanId = 216;
constexpr int CropId = 217, ApplyCropId = 218, ResetCropId = 219, CameraId = 240, SliderId = 250;
constexpr int SaveReferenceId=431, CaptureReferenceId=439, ProtectExportId=440, UpdateNoticeId=441, DonateId=442;
constexpr int TwinMeshId=466, TwinSidesId=467, TwinPackageId=470;
constexpr int TwinMaterialId=471, TwinChannelId=472;
constexpr int PbrPanelId=488,PbrPickerId=489,PbrRoughId=490,PbrNormalId=491,PbrViewportPickerId=492,MappingPickerId=494;
constexpr int StudioTabId=476,StudioRotateId=477,StudioStrengthId=478,StudioBackdropId=479,StudioHdrId=480,StudioOpenHdrId=481,StudioExposureId=482,StudioPanoramaId=483,StudioOpacityId=484,StudioBlurId=485,StudioFovId=486,StudioPanoramaExposureId=487;
constexpr int DonateHeaderMinWidth=960, DonateWidth=101, OptionsId=449, MenuHeight=25, OptionsWidth=82;
constexpr int MenuUpdate=101, MenuHelp=102, MenuAbout=103, MenuExit=104, MenuSeparator=105;
struct OptionsAction {
    int command;
    const wchar_t* label;
    const wchar_t* shortcut;
    WPARAM key;
    bool ctrl=false, shift=false, separator=false;
};
constexpr OptionsAction OptionsActions[]{
    {ImportId,L"Abrir modelo",L"Ctrl+O",'O',true},
    {OpenProjectId,L"Abrir projeto",L"Ctrl+Shift+O",'O',true,true},
    {BatchId,L"Importar em lote",L"Ctrl+Shift+I",'I',true,true},
    {SaveProjectId,L"Salvar projeto",L"Ctrl+S",'S',true},
    {ApplyId,L"Exportar modelo",L"Ctrl+E",'E',true},
    {DxfId,L"Salvar DXF",L"Ctrl+Shift+D",'D',true,true},
    {MenuUpdate,L"Buscar atualizações",L"F5",VK_F5,false,false,true},
    {MenuHelp,L"Ajuda",L"F1",VK_F1},
    {MenuAbout,L"Sobre",L"",0},
    {MenuExit,L"Sair",L"Ctrl+Shift+Q",'Q',true,true,true},
};
constexpr int TransformActionsId=443, ExportTexturesId=448, TransformActionsHeight=116;
constexpr int ReferenceId = 256, RemoveReferenceId = 257, UseSelectionId = 258, UnitId = 259;
constexpr int Footer = 58;
constexpr int SidebarTop = 202+MenuHeight;
constexpr int ModeY = 249, NameY = 405, CropTrackY = 268, DimensionsY = 484, ModelPhotoY = 573;
constexpr UINT DropFileMessage = WM_APP + 1;
constexpr UINT_PTR PreviewTimer = 1, RegionTimer = 2, CameraTimer = 3, TextureTimer = 4, OrbitTimer = 5,
    TooltipTimer = 6, AssistantTimer = 7, ImportWaitTimer = 8, DrawingReviewTimer = 10, UpdateTimer=12,StudioLoadTimer=13;
std::shared_future<magic::UpdateCheck> releaseLookup;
bool releaseDismissed=false;
constexpr int EnlargeId = 260, FitSymbolId = 263;
constexpr int DimensionId = 264, MeasureUnitId = 267, ProportionId = 268, FactorId = 269, ApplyFactorId = 270;
constexpr int MappingY=88;
const wchar_t* SourceUnits[]{L"Unidade do arquivo",L"Milímetros",L"Centímetros",L"Metros",L"Polegadas",L"Pés"};
constexpr const wchar_t* DisplayUnits[]{L"m",L"cm",L"mm"};
constexpr double Vec3::* DimAxes[]{&Vec3::x, &Vec3::y, &Vec3::z};
constexpr int AssistantY=88, AuthorY=88;
std::wstring preferredLocalModel=L"qwen2.5:3b";
using PlanKey = std::pair<int, Symbol>;

std::wstring Number(std::size_t n)
{
    auto text = std::to_wstring(n);
    for (int i = static_cast<int>(text.size()) - 3; i > 0; i -= 3)
        text.insert(i, 1, L'.');
    return text;
}

std::optional<std::filesystem::path> DroppedPath(HDROP files)
{
    if (DragQueryFileW(files, 0xffffffff, nullptr, 0) != 1)
        return std::nullopt;
    const auto n = DragQueryFileW(files, 0, nullptr, 0);
    std::wstring path(n + 1, L'\0');
    return DragQueryFileW(files, 0, path.data(), n + 1) ? std::optional<std::filesystem::path>(path.c_str()) :
        std::nullopt;
}

class FileDropTarget final : public IDropTarget {
    const HWND window;
    std::optional<std::filesystem::path>& pending;
    ULONG refs = 1;
    bool canDrop = false;
    FORMATETC format{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};

    void UpdateEffect(DWORD* effect) const
    {
        *effect = canDrop ? *effect & DROPEFFECT_COPY : DROPEFFECT_NONE;
    }

public:
    FileDropTarget(HWND window, std::optional<std::filesystem::path>& pending) : window(window), pending(pending) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override
    {
        *out = nullptr;
        if (iid != IID_IUnknown && iid != IID_IDropTarget)
            return E_NOINTERFACE;
        *out = static_cast<IDropTarget*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const auto remaining = --refs;
        if (!remaining)
            delete this;
        return remaining;
    }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD, POINTL, DWORD* effect) override
    {
        canDrop = data && data->QueryGetData(&format) == S_OK;
        UpdateEffect(effect);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD* effect) override
    {
        UpdateEffect(effect);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override
    {
        canDrop = false;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD, POINTL, DWORD* effect) override
    {
        UpdateEffect(effect);
        if (!*effect)
            return S_OK;
        *effect = DROPEFFECT_NONE;
        STGMEDIUM storage{};
        if (data && SUCCEEDED(data->GetData(&format, &storage))) {
            try {
                pending = DroppedPath(reinterpret_cast<HDROP>(storage.hGlobal));
                if (pending && PostMessageW(window, DropFileMessage, 0, 0))
                    *effect = DROPEFFECT_COPY;
            } catch (...) {
                ReleaseStgMedium(&storage);
                return E_FAIL;
            }
            ReleaseStgMedium(&storage);
        }
        return S_OK;
    }
};

class Window {
    Model& model;
    const std::wstring& sourceName;
    const std::size_t instances;
    const bool moreGroups;
    const bool imported;
    const bool empty;
    Choices& output;
    SaveObject saveObject;
    HWND nextGroup = nullptr, openProject=nullptr, saveProject=nullptr, clearMetadata=nullptr, aiStyle=nullptr, donate=nullptr;
    std::array<HWND,2> alternateNames{};
    std::filesystem::path projectPath, projectTextureFolder;
    bool projectEmbedded=true;
    bool saving = false, savedCurrent = false;
    std::wstring saveStatus;
    HWND updateNotice=nullptr;
    HWND optionsButton=nullptr;
    std::future<magic::UpdateCheck> manualReleaseLookup;
    std::optional<magic::ReleaseUpdate> availableUpdate;
    std::future<std::filesystem::path> updaterDownload;
    Bounds bounds;
    std::size_t original;
    HWND hwnd = nullptr, combo = nullptr, edit = nullptr, replace = nullptr;
    HWND reset = nullptr, apply = nullptr, cancel = nullptr, save = nullptr;
    std::array<HWND,3> viewButtons{};
    HWND batch = nullptr, textureFolder = nullptr, restoreTextures = nullptr;
    HWND exportTextures=nullptr;
    std::array<HWND,5> transformActions{};
    HWND import = nullptr, editPlan = nullptr, exportDxf = nullptr, undo = nullptr, restorePlan = nullptr, deletePlan = nullptr;
    HWND crop = nullptr, applyCrop = nullptr, resetCrop = nullptr;
    HWND chooseReference = nullptr, removeReference = nullptr, saveReference=nullptr, captureReference=nullptr, protectExport=nullptr;
    HWND snap2DButton = nullptr, snapMoveButton = nullptr;
    std::map<HWND,const wchar_t*> tips;
    HWND hoveredButton=nullptr, visibleTip=nullptr;
    RECT tipBounds{};
    bool keyboardFocus=false;
    std::array<HWND,4> fitDrawing{};
    HWND axonAxes=nullptr,axonCircle=nullptr;
    std::array<std::array<HWND,Tool3DCount>,2> tools3D{};
    HWND rendering = nullptr, quality = nullptr, focusView = nullptr, inspectorScroll = nullptr, orbit = nullptr;
    enum class Appearance { Materials, Wire, XRay, XRayHidden };
    Appearance appearance = Appearance::Materials;
    HWND clayGallery=nullptr;
    std::uint32_t clayRgb = 0xd6c9ba;
    struct PaneClay { int preset=-2; std::uint32_t color=0; };
    std::array<PaneClay,2> paneClay{};
    int clayPane=1;
    bool reverseOrbit=false;
    int ClayTarget() const { return Split3D() ? activeView : (transform || cropOpen ? 0 : 1); }
    int clayPreset=0;
    bool orbitEnabled = false;
    ULONGLONG orbitTick = 0;
    HWND themeButton=nullptr, antiAlias=nullptr, environment=nullptr, cleanButton=nullptr;
    HBRUSH surfaceBrush=nullptr;
    COLORREF sceneTop=0,sceneBottom=0;
    bool sceneFollowsTheme=true, smoothEdges=true, cleanMesh=false;
    bool focus3D = false;
    std::array<HWND,PanelCount> panelTabs{};
    HWND twinMesh=nullptr,twinSides=nullptr,twinPackage=nullptr;
    HWND twinMaterial=nullptr,studioTab=nullptr,studioRotate=nullptr,studioStrength=nullptr,studioBackdrop=nullptr,studioHdr=nullptr,studioOpenHdr=nullptr,studioExposure=nullptr,studioPanorama=nullptr,studioOpacity=nullptr,studioBlur=nullptr,studioFov=nullptr,studioPanoramaExposure=nullptr;
    struct StudioPane {
        bool active=false,backdrop=true,panorama=false;
        int degrees=0,strength=65,exposure=0,opacity=100,blur=0,fov=55,panoramaExposure=-7;
        std::wstring hdrName,status;
        std::shared_ptr<const StudioEnvironment> environment;
        std::future<std::shared_ptr<const StudioEnvironment>> loading;
    };
    std::array<StudioPane,2> studioPanes{};
    bool StudioVisible() const { return !transform && !cropOpen && studioPanes[ClayTarget()].active &&
        appearance==Appearance::Materials && previewMode!=PreviewMode::Cpu; }
    bool StudioPanel() const { return StudioVisible() && inspectorTab==7; }
    HWND pbrPanelButton=nullptr,pbrPicker=nullptr,pbrRough=nullptr,pbrNormal=nullptr;
    std::array<HWND,4> pbrSlots{};
    std::array<HWND,2> pbrViewportPickers{};
    enum class MaterialPicker { None, Pbr, Mapping };
    MaterialPicker materialPicker=MaterialPicker::None;
    bool pbrPanelOpen=false;
    std::map<int,MaterialPbrEdit> pbrEdits;
    std::optional<Canvas> pbrSphere;
    int twinMaterialId=0;
    std::map<int,std::array<std::wstring,4>> pbrNames;
    std::map<int,magic::TwinmotionMaps> twinMaps;
    bool twinOptimized=true,twinDoubleSided=true;
    bool twinSeparateMaps=false;

    std::wstring twinStatus;
    HWND scalePresets=nullptr, resetSize=nullptr, localModel=nullptr, runAdvice=nullptr, adviceText=nullptr,
        adviceGeometry=nullptr, adviceMesh=nullptr, undoAdviceSymbol=nullptr, adviceName=nullptr,
        adviceScale=nullptr, sceneSelect=nullptr, vision=nullptr,
        addAuthorLogo=nullptr, clearAuthorLogo=nullptr;
    std::array<HWND,8> alignmentButtons{};
    std::array<HWND,3> pivotSliders{};
    bool choosingPivotVertex=false;
    std::wstring alignmentStatus;
    std::array<HWND,AuthorFieldIds.size()> authorFields{};
    HWND referenceAxis=nullptr,referenceMeasure=nullptr,referenceUnit=nullptr,applyReference=nullptr,undoScale=nullptr,resetReferenceScale=nullptr,
        downloadModel=nullptr,openOllama=nullptr,modelFolder=nullptr,promptField=nullptr,engineSettings=nullptr,ollamaTray=nullptr,
        checkModel=nullptr;
    std::wstring scaleStatus,engineStatus=L"Status não verificado",engineFolder;
    bool engineExpanded=false, ollamaOpen=false;
    int referenceAxisChoice=0, referenceUnitChoice=1;
    std::wstring assistantAction;
    int OllamaY() const { return AssistantY+384+(output.sceneObjects>1 ? 66 : 0); }
    int OllamaBodyHeight() const { return ollamaOpen ? 228+(engineExpanded ? 146 : 0) : 0; }
    enum class AssistantOperation { Review, Download, Test };
    AssistantOperation assistantOperation=AssistantOperation::Review;
    ULONGLONG assistantStarted=0, assistantElapsed=0;
    struct ModelProgress { std::mutex mutex; std::wstring text; };
    std::shared_ptr<ModelProgress> modelProgress;
    std::vector<unsigned> sourceObjects;
    unsigned isolatedObject=0;
    std::future<magic::ModelAdvice> assistantWorker;
    magic::ModelAdvice localAdvice;
    unsigned analysisObject=0;
    std::size_t analysisFaces=0;
    int inspectorTab = 0;
    int sidebarShift = 0;
    bool ModelPanel() const { return !transform && !cropOpen && inspectorTab==0; }
    bool SizePanel() const { return !transform && !cropOpen && inspectorTab==1; }
    bool AssistantPanel() const { return !transform && !cropOpen && inspectorTab==2; }
    bool AlignmentPanel() const { return !transform && !cropOpen && inspectorTab==3; }
    bool MappingPanel() const { return !transform && !cropOpen && inspectorTab==4; }
    bool TwinmotionPanel() const { return !transform && !cropOpen && inspectorTab==6; }
    bool MaterialsPanel() const { return TwinmotionPanel() && pbrPanelOpen; }
    bool AuthorPanel() const { return !transform && !cropOpen && inspectorTab==5; }

    HardwarePreview hardwarePreview;
    PreviewMode previewMode = lastPreviewMode;
    bool gpuFrame = false;
    bool showGrid=true, selecting3D=false, selectionExtend=false;
    int selection3DMode=0, snap2D=1, snap3D=0, selectionPane=0;
    int pivotHeight=1, renderQuality=lastRenderQuality, scrollTarget=0;
    bool pendingCopy=false, orbitModifier=false, scrollPending=false;
    HWND unit = nullptr;
    HWND measureUnit = nullptr, proportions = nullptr, factorEdit = nullptr, applyFactor = nullptr;
    std::array<HWND, 3> dimensions{};
    Vec3 targetSize{};
    double previousUnitFactor = 1.;
    int previousInputUnit = 0, displayUnitChoice=0;
    bool syncingSize = false;
    std::wstring dimensionError, dimensionStatus;
    struct ScaleState { Vec3 dimensions; int inputUnit; double metersPerUnit; };
    std::vector<ScaleState> scaleHistory;

    void RememberScale()
    {
        if (scaleHistory.size()==24) scaleHistory.erase(scaleHistory.begin());
        scaleHistory.push_back({targetSize,previousInputUnit,previousUnitFactor});
        EnableWindow(undoScale,TRUE);
    }

    void UndoScale()
    {
        if (scaleHistory.empty()) return;
        const auto state=scaleHistory.back();
        scaleHistory.pop_back();
        PreserveCameraScale();
        targetSize=state.dimensions;
        previousInputUnit=state.inputUnit;
        previousUnitFactor=state.metersPerUnit;
        RefreshMeasureLabels();
        savedCurrent=false;
        SyncSizeFields();
        scaleStatus=L"Escala anterior restaurada.";
        EnableWindow(undoScale,!scaleHistory.empty());
        Redraw();
    }
    HWND useSelection = nullptr, detailSlider = nullptr;
    HWND fitSymbol = nullptr;
    std::array<HWND,4> enlarge{};
    std::array<HWND, ToolOrder.size()> drawingTools{};
    HWND textInput = nullptr, textStyle = nullptr, operationProgress = nullptr, textFill = nullptr;
    std::wstring operationTitle, operationStatus;
    HWND axonSettings=nullptr;
    HWND selectionTool = nullptr, lineTool = nullptr, toolLabel = nullptr, orthoTool = nullptr;
    HWND annotationSize = nullptr, applyAnnotationSize = nullptr;
    LOGFONTW annotationFont{};
    COLORREF annotationColor = Ink;
    COLORREF hatchColor = Ink;
    HatchPattern hatchPattern=HatchPattern::Diagonal;
    std::array<COLORREF,16> customColors{};
    std::future<std::pair<Model,TextureSearch>> textureWorker;
    std::future<ImportedSource> importWorker;
    struct UvTarget {
        std::size_t full;
        magic::UvProjector projector;
        std::vector<Triangle> baseFaces;
        std::vector<Point2> projected;

        const std::vector<Point2>* PreviewProjection(const Piece& piece)
        {
            const auto& settings=projector.mapping;
            if (!magic::UvProjector::Wraps(settings.projection)) return nullptr;
            if (projected.empty()) {
                projected.reserve(piece.vertices.size());
                for (const auto vertex : piece.vertices)
                    projected.push_back(projector.ProjectPoint(vertex,settings.axis,settings.projection));
            }
            return &projected;
        }
    };
    struct UvDraft {
        int piece,material;
        magic::UvMapping mapping;
        std::map<std::pair<int,int>,UvTarget> targets;
        int checker=0;
        std::optional<Surface> replacement;
        std::optional<bool> retained;
        unsigned retainedRevision=0;
        int retainedQuality=0, retainedChecker=0;
        Vec3 retainedFactors{};
        std::set<int> retainedMarked;
        std::shared_ptr<const Canvas> retainedFrame;
        std::array<PreviewSceneCamera,2> retainedCameras{};
        std::shared_ptr<const Canvas> cpuFrame;
        PreviewSceneCamera cpuCamera{};
        Vec3 cpuFactors{};
        std::set<int> cpuMarked;
        unsigned cpuRevision=0, cpuNavigationRevision=0;
        int cpuQuality=0;
        bool cpuProxy=false, cpuSplit=false, sliderTracking=false;
    };
    struct UvEditor;
    std::array<std::optional<Surface>,3> uvCheckers;
    std::optional<UvDraft> uvDraft;
    std::unique_ptr<UvEditor> uvPanel;
    HWND mappingViewport=nullptr,uvPanelWindow=nullptr,mappingMaterialButton=nullptr,mappingPicker=nullptr,mappingScope=nullptr,mappingEdit=nullptr;
    int mappingPiece=-1,mappingMaterial=0;
    bool mapAll=true;
    std::wstring mappingStatus;
    static constexpr int MappingEditorY=MappingY+132, MappingEditorHeight=421;
    int MappingToolsY() const { return MappingEditorY+(uvPanelWindow ? MappingEditorHeight+12 : 7); }
    int MappingContentY() const { return MappingToolsY()+162; }
    struct TextureEdit {
        magic::UvMapping mapping;
        std::vector<std::pair<std::size_t,Triangle>> originalFaces;
    };
    std::map<std::pair<std::size_t,int>,TextureEdit> textureEdits;
    std::map<int,Surface> textureSearchOriginals;
    enum class TransformMode { Move, Rotate, Align };
    struct Transform {
        TransformMode mode;
        int piece;
        bool whole=false;
        int axis=0, snap=0, pivotChoice=0;
        double angle=0;
        Vec3 origin{}, pivot{}, offset{}, dragOffset{}, anchor{};
        POINT start{};
        bool drag=false, hasTarget=false, copy=false;
        int pane=0;
        std::set<int> members;
        bool Affects(int index) const
        {
            return whole || (members.empty() ? index==piece : members.count(index)!=0);
        }
        std::optional<Vec3> snapPoint;
    };
    std::optional<Transform> transform;
    struct TransformProjection {
        Vec3 right,up,toward,center,factors;
        Point2 screen;
        double diagonal,scale;
        bool perspective;
        Projected Point(Vec3 p) const {
            const auto v=ScaleAxes(p-center,factors);
            const auto depth=Dot(v,toward);
            const auto lens=perspective ? 1./std::max(.2,1.-depth/(diagonal*2.8)) : 1.;
            return {screen.x+Dot(v,right)*scale*lens,screen.y-Dot(v,up)*scale*lens,depth*lens,lens};
        }
    };
    std::optional<TransformProjection> transformProjection;
    std::array<std::optional<TransformProjection>,2> displayProjections;
    bool transformNeedsRender=false;
    HWND transformMenu=nullptr, transformWhole=nullptr, transformPiece=nullptr;
    HWND transformAngle=nullptr, transformApply=nullptr, transformCancel=nullptr;
    HWND angleSlider=nullptr, reduceMarked=nullptr;
    std::array<HWND,4> axisButtons{};
    std::array<HWND,3> pivotButtons{}, offsetSliders{};
    bool syncTransformAngle=false, reduceSelection=false;
    std::optional<Vec3> importAnchor;
    int drawingTool = PointerId;
    int selectionMode = PointerId, lineMode = PencilId;
    int hoveredTool = 0, lastTool = PointerId;
    int repeatDrawingCommand=0;
    std::vector<Point2> sketchPoints;
    bool freehandDragging=false;
    bool fillNewText = false;
    bool ortho = false;
    std::optional<unsigned> movingAnnotation;
    Point2 annotationDelta{};
    POINT annotationStart{};
    std::vector<POINT> lasso;
    std::optional<std::pair<std::size_t,bool>> extendSource;
    std::optional<Point2> pencil;
    unsigned polylineGroup = 0;
    POINT penCursor{};
    bool penShift = false, repaintDetailPending = false;
    unsigned nextDrawingGroup = 1;
    Surface reference;
    std::array<HWND, 2> modes{};
    std::array<HWND, 5> cameras{};
    std::array<HWND, 6> sliders{};
    HBRUSH background = CreateSolidBrush(Background);
    ULONG_PTR vectorDrawing = 0;
    HFONT normal = nullptr, bold = nullptr, heading = nullptr, smallFont = nullptr;
    RECT view{}, planView{}, photo{}, viewModesBand{};
    int previewBottom = 0, planTop = 0, planBottom = 0;
    int width = 0, height = 0, level = static_cast<int>(Detail::Balanced), scroll = 0, rightPanel = 0;
    std::future<magic::DrawingReview> drawingWorker;
    std::optional<magic::DrawingReview> pendingDrawing, appliedDrawing;
    unsigned long long drawingRevision=0;
    int drawingVariant=0, appliedVariant=0;
    std::wstring symbolStatus;
    bool refinedSymbols=false;
    HWND promptViewport=nullptr, adviceViewport=nullptr;
    int scrollGrab=0;
    std::set<int> marked;
    bool silhouette = false, done = false, accepted = false, dragging = false, moved = false;
    enum class ViewMode { Single,Independent,Linked };
    ViewMode viewMode=ViewMode::Independent;
    bool editing = false, selecting = false, cropOpen = false;
    bool enlarged = false, editorWasMaximized = false, panning = false, panningSymbol = false, boxDragging = false;
    POINT boxStart{}, boxEnd{};
    std::set<std::size_t> planSelection;
    std::map<unsigned,Point2> hatchSeeds;
    double axonAzimuth=45, axonElevation=35.2643897;
    bool isometric=true;
    unsigned axonRevision=0;
    Vec3 axonFactors{};
    std::vector<Line> axonLines;
    std::map<const Piece*,std::vector<unsigned char>> xrayEdges;
    unsigned xrayRevision=0, xrayNavigationRevision=0;
    Symbol symbol = Symbol::Top;
    std::map<PlanKey, std::vector<std::vector<Line>>> planEdits;
    struct CoverageEdit { std::size_t depth; std::vector<FillPolygon> fill; };
    std::map<PlanKey,CoverageEdit> coverageEdits;
    std::optional<Bounds> appliedRegion;
    std::vector<Piece> regionPieces;
    std::vector<std::size_t> regionIndices;
    std::array<POINT, 8> projectedCage{};
    std::optional<std::array<double, 4>> cropScreen;
    POINT previous{};
    struct View3D {
        int orientation=0;
        double azimuth=-.65, elevation=.48, zoom=1.;
        double fitDiagonal=0.;
        double targetAzimuth=-.65, targetElevation=.48;
        Point2 pan{};
        ULONGLONG zoomedAt=0;
    };
    std::array<View3D,2> views3D{};
    View3D cropView{}, linkedView{};
    int activeView=0, dragView=0, orbitView=0;
    bool cameraTicking = false;
    bool motionProxy = false;
    struct ModelScene {
        bool ready=false;
        unsigned requestedRevision=0,previewRevision=0;
        int quality=0;
        PreviewSceneStyle style{};
        bool split=false;
        Vec3 factors{};
        std::set<int> marked;
        std::shared_ptr<const Canvas> frame;
        std::array<PreviewSceneCamera,2> cameras{};
    };
    std::optional<ModelScene> modelGpuScene,modelCpuScene;
    bool regionTicking = false;
    std::array<double,4> symbolZoom{1,1,1,1};
    std::array<Point2,4> symbolPan{};
    std::optional<POINT> axonDrag;
    Point2 axonDragStartAngles{};
    struct SymbolPreview {
        Symbols lines;
        SymbolFills fills;
    };
    struct Preview {
        std::vector<std::vector<unsigned char>> structural;
        unsigned revision = 0;
        std::vector<Piece> mesh;
        std::shared_ptr<const SymbolPreview> plans;
        std::size_t faces = 0;
    };
    std::atomic<unsigned> requested{0};
    std::future<Preview> worker;
    struct BackgroundSymbols {
        unsigned revision;
        unsigned axonVersion;
        Vec3 scale;
        std::shared_ptr<const SymbolPreview> plans;
        std::vector<Line> axon;
    };
    std::future<BackgroundSymbols> symbolWorker;
    unsigned axonVersion=0;
    Preview preview;
    struct NavigationMesh {
        unsigned revision=0;
        std::vector<Piece> pieces;
        std::size_t faces=0;
    };
    NavigationMesh navigation;
    std::future<NavigationMesh> navigationWorker;
    std::array<std::shared_ptr<const SymbolPreview>,4> symbolCache{};
    std::shared_ptr<Canvas> image;
    bool uvFrameDirty=false, uvSplitFrame=false;
    HWND parent = nullptr;
    std::exception_ptr error;
    std::optional<std::filesystem::path> pendingDrop;

    double UnitFactor(int index) const
    {
        if (!unit)
            return 1.;
        constexpr double meters[]{1., .001, .01, 1., .0254, .3048};
        return index > 0 && index < 6 ? meters[index] / model.sourceMetersPerUnit.value_or(1.) : 1.;
    }

    double DisplayUnit() const
    {
        return displayUnitChoice==1 ? .01 : displayUnitChoice==2 ? .001 : 1.;
    }

    void RefreshMeasureLabels()
    {
        if (unit) SetWindowTextW(unit,desktop::Tr(SourceUnits[previousInputUnit]));
        if (measureUnit) SetWindowTextW(measureUnit,DisplayUnits[displayUnitChoice]);
    }

    void PickSourceUnit()
    {
        std::array<std::wstring,6> labels;
        for (int i=0;i<6;++i) {
            labels[i]=desktop::Tr(SourceUnits[i]);
            const auto change=UnitFactor(i)/previousUnitFactor;
            if (std::abs(change-1.)>1e-8)
                labels[i]+=L"  ·  ×"+FormatMeasure(change,5);
        }
        const auto choice=PickMenu(unit,{labels[0].c_str(),labels[1].c_str(),labels[2].c_str(),labels[3].c_str(),
            labels[4].c_str(),labels[5].c_str()},previousInputUnit,true);
        if (choice!=previousInputUnit) ChangeSourceUnit(choice);
    }

    Vec3 SourceSize() const
    {
        const auto size = (bounds.high - bounds.low) * UnitFactor(previousInputUnit);
        return {std::max(.001, size.x), std::max(.001, size.y), std::max(.001, size.z)};
    }

    Vec3 Factors() const
    {
        if (!unit)
            return {1, 1, 1};
        const auto size = Dimensions(bounds);
        return {targetSize.x / size.x, targetSize.y / size.y, targetSize.z / size.z};
    }

    static std::wstring FormatMeasure(double value,int precision=8)
    {
        std::wostringstream text;
        text.imbue(std::locale::classic());
        text << std::fixed << std::setprecision(precision) << value;
        auto str = text.str();
        str.erase(str.find_last_not_of(L'0') + 1);
        if (str.back() == L'.')
            str.pop_back();
        if (str==L"-0") return L"0";
        std::replace(str.begin(), str.end(), L'.', L',');
        return str;
    }

    static std::optional<double> ReadMeasure(HWND field)
    {
        wchar_t raw[48]{};
        GetWindowTextW(field, raw, static_cast<int>(std::size(raw)));
        std::wstring value(raw);
        std::replace(value.begin(), value.end(), L',', L'.');
        std::wistringstream input(value);
        input.imbue(std::locale::classic());
        double number;
        if (!(input >> number) || !std::isfinite(number))
            return std::nullopt;
        input >> std::ws;
        return input.eof() ? std::optional<double>(number) : std::nullopt;
    }

    void SyncSizeFields(HWND active = nullptr)
    {
        syncingSize = true;
        for (int i = 0; i < 3; ++i)
            if (dimensions[i] != active)
                SetWindowTextW(dimensions[i], FormatMeasure((targetSize.*DimAxes[i]) / DisplayUnit()).c_str());
        const auto source = SourceSize();
        const auto fx = targetSize.x / source.x, fy = targetSize.y / source.y, fz = targetSize.z / source.z;
        const auto uniform = std::max(std::abs(fx - fy), std::abs(fx - fz)) <= std::max(fx, 1.) * 1e-8;
        if (factorEdit != active)
            SetWindowTextW(factorEdit, uniform ? FormatMeasure(fx * 100.).c_str() : L"");
        syncingSize = false;
        dimensionError.clear();
        dimensionStatus.clear();
    }

    bool CommitDimension(int axis, bool typing = false)
    {
        const auto value = ReadMeasure(dimensions[axis]);
        const auto current = targetSize.*DimAxes[axis];
        if (value && std::abs(*value - current / DisplayUnit()) <= 5.1e-9) {
            if (!dimensionError.empty()) {
                dimensionError.clear();
                Redraw(false);
            }
            return true;
        }
        const auto next = value ? ResizeDimensions(targetSize, axis, *value * DisplayUnit(),
            SendMessageW(proportions, BM_GETCHECK, 0, 0) == BST_CHECKED) : std::nullopt;
        if (!next) {
            if (typing)
                return false;
            dimensionError = L"Informe medidas válidas de pelo menos 1 mm.";
            Redraw(false);
            return false;
        }
        if (scaleHistory.size()) {
            scaleHistory.clear();
            EnableWindow(undoScale,FALSE);
        }
        PreserveCameraScale();
        targetSize = *next;
        SyncSizeFields(typing ? dimensions[axis] : nullptr);
        savedCurrent=false;
        Redraw();
        return true;
    }

    void ApplyUniformScale()
    {
        const auto percent = ReadMeasure(factorEdit);
        const auto base = SourceSize();
        const auto next = percent ? ResizeDimensions(base, 0, base.x * *percent / 100., true) : std::nullopt;
        if (!next) {
            dimensionError = L"Informe um percentual que resulte em medidas válidas.";
            Redraw(false);
            return;
        }
        RememberScale();
        PreserveCameraScale();
        targetSize = *next;
        SyncSizeFields();
        dimensionStatus=L"Escala aplicada: "+FormatMeasure(*percent,3)+L"% da origem.";
        savedCurrent=false;
        Redraw();
    }

    bool CommitAllDimensions()
    {
        if (!unit)
            return true;
        for (int i = 0; i < 3; ++i)
            if (!CommitDimension(i)) {
                SetFocus(dimensions[i]);
                return false;
            }
        return true;
    }

    void ChangeSourceUnit(int choice)
    {
        const auto nextFactor = UnitFactor(choice);
        const auto resized = ResizeDimensions(targetSize, 0, targetSize.x * nextFactor / previousUnitFactor, true);
        if (!resized) {
            dimensionError = L"A unidade escolhida resultaria em medidas inválidas.";
            Redraw(false);
            return;
        }
        RememberScale();
        PreserveCameraScale();
        targetSize = *resized;
        savedCurrent=false;
        previousUnitFactor = nextFactor;
        previousInputUnit=choice;
        RefreshMeasureLabels();
        SyncSizeFields();
        Redraw();
    }

    static std::wstring ReadText(HWND control,int limit)
    {
        std::wstring text(limit+1,L'\0');
        text.resize(GetWindowTextW(control,text.data(),limit+1));
        return text;
    }

    void ResetDimensions()
    {
        const auto original=Dimensions(bounds);
        if (previousInputUnit || std::abs(targetSize.x-original.x)>1e-8 ||
                std::abs(targetSize.y-original.y)>1e-8 || std::abs(targetSize.z-original.z)>1e-8)
            RememberScale();
        PreserveCameraScale();
        previousInputUnit=0;
        RefreshMeasureLabels();
        previousUnitFactor=1.;
        targetSize=SourceSize();
        savedCurrent=false;
        SyncSizeFields();
        Redraw();
    }

    void ApplyScalePreset()
    {
        const auto option=PickMenu(scalePresets,{L"1% · reduzir 100 vezes",L"10% · reduzir 10 vezes",
            L"100% · tamanho da origem",L"1.000% · ampliar 10 vezes",L"10.000% · ampliar 100 vezes"},-1);
        if (option<0)
            return;
        constexpr const wchar_t* factors[]{L"1",L"10",L"100",L"1000",L"10000"};
        syncingSize=true;
        SetWindowTextW(factorEdit,factors[option]);
        syncingSize=false;
        ApplyUniformScale();
    }

    magic::ModelReview Review() const
    {
        return {sourceName,targetSize,original,Ready() ? preview.faces : 0,isolatedObject ? 1 : output.sceneObjects,level};
    }

    bool HasLocalAdvice() const
    {
        return localAdvice.proposal.has_value() && analysisObject==isolatedObject && analysisFaces==original;
    }

    magic::Advice SuggestedActions() const
    {
        auto baseline=magic::InspectModel(Review());
        if (!HasLocalAdvice())
            return baseline;
        auto advice=*localAdvice.proposal;
        if (advice.name.empty())
            advice.name=std::move(baseline.name);
        if (localAdvice.targetHeight>0 && targetSize.z>0) {
            const auto scale=localAdvice.targetHeight/targetSize.z;
            if (scale>=.001 && scale<=1000.)
                advice.scale=scale;
        }
        return advice;
    }

    std::wstring SuggestedName() const
    {
        auto name=SuggestedActions().name;
        if (isolatedObject && !HasLocalAdvice())
            name=name.substr(0,34)+L" - Objeto "+std::to_wstring(isolatedObject);
        return name;
    }

    std::array<std::wstring,3> LibraryNames() const
    {
        auto name=SuggestedName();
        const auto trim=[](std::wstring text,std::size_t max) {
            if (text.size()>max) text.resize(max);
            while (!text.empty() && std::wstring_view(L" ._-").find(text.back())!=std::wstring_view::npos) text.pop_back();
            return text;
        };
        auto words=sourceName+L" "+name;
        if (!words.empty()) CharLowerBuffW(words.data(),static_cast<DWORD>(words.size()));
        const auto has=[&](std::initializer_list<std::wstring_view> terms) {
            return std::any_of(terms.begin(),terms.end(),[&](auto t){return words.find(t)!=words.npos;});
        };
        const wchar_t* category=L"OBJETO";
        if (has({L"philodendron",L"planta",L"folhagem",L"vegetação",L"arbusto",L"árvore",L"bananeira",L"folha",L"plant",L"tree"}))
            category=L"VEGETAÇÃO";
        else if (has({L"luminária",L"pendente",L"arandela",L"abajur",L"lamp",L"spot"}))
            category=L"ILUMINAÇÃO";
        else if (has({L"geladeira",L"frigobar",L"micro-ondas",L"fogão",L"lava-louças",L"fridge"}))
            category=L"ELETROS";
        else if (has({L"tomada",L"interruptor",L"elétrico"}))
            category=L"ELÉTRICA";
        else if (has({L"torneira",L"chuveiro",L"registro",L"hidrául",L"sifão"}))
            category=L"HIDRÁULICA";
        else if (has({L"poltrona",L"cadeira",L"mesa",L"escrivaninha",L"banco",L"painel",L"sofá",L"chair",L"table",L"sofa",L"armário"}))
            category=L"MOBILIÁRIO";
        else if (has({L"espelho",L"quadro",L"escultura",L"decoração",L"mirror"}))
            category=L"DECORAÇÃO";
        else if (has({L"carro",L"veículo",L"interceptor",L"caminhão",L"automóvel",L"truck"}))
            category=L"VEÍCULO";
        const std::wstring prefix=std::wstring(category)+L"_";
        const std::wstring suffix=L"_"+std::wstring(category);
        for (auto& c : name)
            if (std::wstring_view(L"\\\\/:*?\"<>|").find(c)!=name.npos) c=L' ';
        if (name.size()>prefix.size() && _wcsnicmp(name.c_str(),prefix.c_str(),prefix.size())==0) name.erase(0,prefix.size());
        if (name.size()>suffix.size() && _wcsicmp(name.c_str()+name.size()-suffix.size(),suffix.c_str())==0) name.resize(name.size()-suffix.size());
        name=trim(std::move(name),49);
        if (name.empty()) name=L"Objeto";
        const auto shortName=trim(name,49-prefix.size());
        return {name,prefix+shortName,shortName+suffix};
    }

    void RefreshLibraryNames()
    {
        const auto names=LibraryNames();
        SetWindowTextW(adviceName,names[0].c_str());
        for (int i=0;i<2;++i) SetWindowTextW(alternateNames[i],names[i+1].c_str());
    }

    int ReferenceAxis() const
    {
        const auto index=referenceAxisChoice;
        return index==1 ? 0 : index==2 ? 1 : 2;
    }

    double ReferenceUnit() const
    {
        const auto index=referenceUnitChoice;
        return index==1 ? .01 : index==2 ? .001 : 1.;
    }

    void ApplyReference()
    {
        const auto value=ReadMeasure(referenceMeasure);
        const auto next=value ? ResizeDimensions(targetSize,ReferenceAxis(),*value*ReferenceUnit(),true) :
            std::nullopt;
        if (!next) {
            scaleStatus=L"Informe uma medida real válida.";
            SetFocus(referenceMeasure);
        } else {
            const int axis=ReferenceAxis();
            const auto unit=ReferenceUnit();
            const auto before=(targetSize.*DimAxes[axis])/unit;
            const auto after=((*next).*DimAxes[axis])/unit;
            if (std::abs(before-after)>1e-8) RememberScale();
            PreserveCameraScale();
            targetSize=*next;
            savedCurrent=false;
            SyncSizeFields();
            const wchar_t* axes[]{L"Largura",L"Profundidade",L"Altura"};
            const auto suffix=unit==.01 ? L" cm" : unit==.001 ? L" mm" : L" m";
            scaleStatus=std::wstring(axes[axis])+L": "+FormatMeasure(before,3)+L" → "+
                FormatMeasure(after,3)+suffix;
        }
        Redraw();
    }

    void FillReferenceSuggestion()
    {
        const auto advice=SuggestedActions();
        if (advice.scale==1.) {
            scaleStatus=L"Informe uma medida conhecida nos campos acima.";
            SetFocus(referenceMeasure);
        } else {
            const auto value=(targetSize.*DimAxes[ReferenceAxis()])*advice.scale/ReferenceUnit();
            SetWindowTextW(referenceMeasure,FormatMeasure(value,5).c_str());
            scaleStatus=L"Confira o valor e clique em Ajustar escala.";
        }
        Redraw(false);
    }

    static std::filesystem::path OllamaProgram()
    {
        const auto env=[](const wchar_t* name) {
            const auto size=GetEnvironmentVariableW(name,nullptr,0);
            std::wstring value(size,L'\0');
            const auto used=size ? GetEnvironmentVariableW(name,value.data(),size) : 0;
            value.resize(used<size ? used : 0);
            return value;
        };
        const auto find=[](const std::filesystem::path& dir) -> std::filesystem::path {
            if (!dir.is_absolute()) return {};
            for (auto name:{L"ollama app.exe",L"ollama.exe"}) {
                std::error_code error;
                auto file=dir/name;
                if (std::filesystem::is_regular_file(file,error)) return file;
            }
            return {};
        };
        if (const auto local=find(std::filesystem::path(env(L"LOCALAPPDATA"))/L"Programs"/L"Ollama"); !local.empty())
            return local;
        auto path=env(L"PATH");
        wchar_t userPath[32768]{};
        DWORD bytes=sizeof(userPath);
        if (RegGetValueW(HKEY_CURRENT_USER,L"Environment",L"Path",RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,
                nullptr,userPath,&bytes)==ERROR_SUCCESS)
            path+=std::wstring(L";")+userPath;
        std::wistringstream entries(path);
        std::wstring entry;
        while (std::getline(entries,entry,L';')) {
            if (entry.size()>=2 && entry.front()==L'"' && entry.back()==L'"') entry=entry.substr(1,entry.size()-2);
            if (auto file=find(entry); !file.empty()) return file;
        }
        return {};
    }

    static void StartOllama(const std::filesystem::path& program)
    {
        const bool cli=_wcsicmp(program.filename().c_str(),L"ollama.exe")==0;
        auto command=L"\""+program.wstring()+L"\""+(cli ? L" serve" : L"");
        STARTUPINFOW startup{sizeof(startup)};
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(program.c_str(),command.data(),nullptr,nullptr,FALSE,cli ? CREATE_NO_WINDOW : 0,
                nullptr,program.parent_path().c_str(),&startup,&process))
            throw std::runtime_error("Ollama encontrado, mas o Windows não conseguiu abri-lo.");
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }

    static bool WaitForOllama(const std::wstring& name)
    {
        for (int attempt=0;;++attempt) {
            try { return magic::LocalModelInstalled(name); }
            catch (const magic::OllamaUnavailable&) {
                if (attempt==15) throw;
                std::this_thread::sleep_for(std::chrono::milliseconds(400));
            }
        }
    }

    void AskAssistant(AssistantOperation operation=AssistantOperation::Review,bool waitForStart=false)
    {
        if (assistantWorker.valid())
            return;
        assistantOperation=operation;
        const bool reviewing=operation==AssistantOperation::Review;
        const bool download=operation==AssistantOperation::Download;
        preferredLocalModel=ReadText(localModel,95);
        if (reviewing)
            localAdvice={};
        auto review=Review();
        analysisObject=isolatedObject;
        analysisFaces=original;
        auto analysis=magic::InspectModel(review);
        std::vector<char> picture;
        if (reviewing && SendMessageW(vision,BM_GETCHECK,0,0)==BST_CHECKED) {
            if (image)
                picture=PreviewForAnalysis(*image,Split3D());
            if (picture.empty()) {
                SetWindowTextW(adviceText,L"Aguarde a prévia 3D antes de enviar uma imagem ao modelo local.");
                return;
            }
        }
        modelProgress=download ? std::make_shared<ModelProgress>() : nullptr;
        std::packaged_task<magic::ModelAdvice()> job([name=preferredLocalModel,review=std::move(review),
                analysis=std::move(analysis),picture=std::move(picture),
                instructions=ReadText(promptField,1200),progress=modelProgress,operation,waitForStart] {
            try {
                if (operation==AssistantOperation::Test) {
                    const bool installed=waitForStart ? WaitForOllama(name) : magic::LocalModelInstalled(name);
                    return magic::ModelAdvice{installed ? L"Ollama ativo · modelo instalado." :
                        L"Ollama ativo · modelo ausente.",std::nullopt,0.};
                }
                if (progress) {
                    try { magic::LocalModelInstalled(name); }
                    catch (const magic::OllamaUnavailable&) {
                        const auto program=OllamaProgram();
                        if (program.empty()) throw;
                        {
                            const std::lock_guard guard(progress->mutex);
                            progress->text=L"Iniciando o Ollama…";
                        }
                        StartOllama(program);
                        WaitForOllama(name);
                    }
                    magic::DownloadLocalModel(name,[&](std::wstring text) {
                        const std::lock_guard guard(progress->mutex);
                        progress->text=std::move(text);
                    });
                    return magic::ModelAdvice{L"Modelo "+name+L" disponível. Clique em Consultar modelo local.",std::nullopt,0.};
                }
                return magic::AskLocalModel(name,review,analysis,picture,instructions);
            } catch(const magic::OllamaUnavailable&) {
                const auto installed=!OllamaProgram().empty();
                return magic::ModelAdvice{installed ? L"Ollama sem conexão na porta 11434. Abra o Ollama e teste a conexão." :
                    L"Instale o Ollama para baixar modelos.",std::nullopt,0.,true};
            } catch(const std::exception& error) {
                return magic::ModelAdvice{magic::FromUtf8(error.what()),std::nullopt,0.};
            }
        });
        assistantWorker=job.get_future();
        std::thread(std::move(job)).detach();
        EnableWindow(runAdvice,FALSE);
        EnableWindow(downloadModel,FALSE);
        EnableWindow(checkModel,FALSE);
        EnableWindow(localModel,FALSE);
        if (reviewing) {
            assistantStarted=GetTickCount64();
            assistantElapsed=0;
            SetWindowTextW(adviceText,L"Analisando no Ollama…");
            Scroll(scroll+85);
        } else {
            engineStatus=download ? L"Preparando download…" : L"Testando conexão…";
            Redraw(false);
        }
        SetTimer(hwnd,AssistantTimer,125,nullptr);
    }

    void FinishAssistant()
    {
        if (!assistantWorker.valid())
            return;
        if (assistantWorker.wait_for(std::chrono::seconds(0))!=std::future_status::ready) {
            if (modelProgress) {
                std::wstring update;
                {
                    const std::lock_guard guard(modelProgress->mutex);
                    update.swap(modelProgress->text);
                }
                if (!update.empty()) {
                    engineStatus=std::move(update);
                    Redraw(false);
                }
            } else if (assistantOperation==AssistantOperation::Review) {
                const auto seconds=(GetTickCount64()-assistantStarted)/1000;
                if (seconds!=assistantElapsed) {
                    assistantElapsed=seconds;
                    SetWindowTextW(adviceText,(L"Analisando no Ollama… "+std::to_wstring(seconds)+L" s").c_str());
                }
            }
            return;
        }
        KillTimer(hwnd,AssistantTimer);
        auto response=assistantWorker.get();
        const bool reviewing=assistantOperation==AssistantOperation::Review;
        modelProgress.reset();
        const auto result=!reviewing || (analysisObject==isolatedObject && analysisFaces==original) ? response.message :
            L"O objeto ativo mudou. Consulte novamente para analisar a seleção atual.";
        if (reviewing && response.needsSetup) {
            ollamaOpen=engineExpanded=true;
            SetWindowTextW(engineSettings,L"Ocultar configuração da IA");
            engineStatus=response.message;
            Layout();
            Scroll(std::max(0,OllamaY()+130+sidebarShift-height+Footer+160));
        }
        if (reviewing) {
            localAdvice=std::move(response);
            RefreshLibraryNames();
            SetWindowTextW(adviceMesh,(L"Usar "+Number(SuggestedActions().reduction)+L"%").c_str());
        } else
            engineStatus=result;
        std::wstring lines;
        for (auto c : result) {
            if (c==L'\r') continue;
            if (c==L'\n') lines+=L'\r';
            lines+=c;
        }
        if (reviewing)
            SetWindowTextW(adviceText,lines.c_str());
        EnableWindow(runAdvice,TRUE);
        EnableWindow(downloadModel,TRUE);
        EnableWindow(checkModel,TRUE);
        EnableWindow(localModel,TRUE);
        SetWindowTextW(openOllama,OllamaProgram().empty() ? desktop::Tr(L"Baixar instalador") : desktop::Tr(L"Abrir Ollama"));
        Redraw(false);
    }

    void OpenOllama()
    {
        if (const auto runner=OllamaProgram(); !runner.empty()) {
            try {
                StartOllama(runner);
                AskAssistant(AssistantOperation::Test,true);
            } catch (const std::exception& error) {
                engineStatus=magic::FromUtf8(error.what());
            }
        } else {
            const auto started=ShellExecuteW(hwnd,L"open",L"https://ollama.com/download/OllamaSetup.exe",nullptr,nullptr,SW_SHOWNORMAL);
            engineStatus=reinterpret_cast<INT_PTR>(started)>32 ?
                L"Execute OllamaSetup.exe e teste a conexão." : L"Abra ollama.com/download/windows.";
        }
        Redraw(false);
    }

    void PopulateScene()
    {
        const auto groups=magic::SceneObjects(model.pieces);
        output.sceneObjects=groups.size();
        sourceObjects.clear();
        SendMessageW(sceneSelect,CB_RESETCONTENT,0,0);
        SendMessageW(sceneSelect,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(desktop::Tr(L"Cena completa")));
        for (const auto& [id,count] : groups) {
            sourceObjects.push_back(id);
            const auto label=L"Objeto "+Number(sourceObjects.size())+L" · "+Number(count)+L" triângulos";
            SendMessageW(sceneSelect,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
        }
        const auto found=std::find(sourceObjects.begin(),sourceObjects.end(),isolatedObject);
        SendMessageW(sceneSelect,CB_SETCURSEL,found==sourceObjects.end() ? 0 : found-sourceObjects.begin()+1,0);
    }

    Vec3 ExportOrigin() const
    {
        return AlignedOrigin(bounds,importAnchor.value_or(bounds.low),output.alignment);
    }

    void SyncPivotSliders()
    {
        const auto pivot=ExportOrigin();
        const auto extent=bounds.high-bounds.low;
        for (int i=0;i<3;++i) {
            const auto span=extent.*DimAxes[i];
            EnableWindow(pivotSliders[i],span>1e-10);
            const auto position=span>1e-10 ? std::lround(1000.*((pivot-bounds.low).*DimAxes[i])/span) : 500L;
            SendMessageW(pivotSliders[i],TBM_SETPOS,TRUE,std::clamp(position,-500L,1500L));
        }
    }

    void ApplyAlignment(int action)
    {
        using Horizontal=OriginAlignment::Horizontal;
        using Vertical=OriginAlignment::Vertical;
        auto& origin=output.alignment;
        if (action==AlignVertexId) {
            choosingPivotVertex=!choosingPivotVertex;
            alignmentStatus=choosingPivotVertex ? L"Clique perto de um vértice visível." : L"Seleção de vértice cancelada.";
            Redraw(false);
            return;
        }
        choosingPivotVertex=false;
        alignmentStatus.clear();
        switch (action) {
            case AlignCenterId: origin.xy=Horizontal::Center; origin.fraction[0].reset(); origin.fraction[1].reset(); break;
            case AlignGroundId: origin.z=Vertical::Base; origin.fraction[2].reset(); break;
            case AlignCornerId: origin={Horizontal::Corner,Vertical::Base}; break;
            case AlignVolumeId: origin={Horizontal::Center,Vertical::Middle}; break;
            case AlignResetId: origin={}; break;
            case AlignMiddleId: origin.z=Vertical::Middle; origin.fraction[2].reset(); break;
            case AlignTopId: origin.z=Vertical::Top; origin.fraction[2].reset(); break;
        }
        SyncPivotSliders();
        savedCurrent=false;
        Redraw();
    }

    const std::vector<Piece>& Source() const { return appliedRegion ? regionPieces : model.pieces; }

    void CaptureRegion(const Bounds& region)
    {
        regionIndices.clear();
        regionPieces.clear();
        for (std::size_t i=0; i<model.pieces.size(); ++i)
            if (PieceInRegion(model.pieces[i],region)) {
                regionIndices.push_back(i);
                regionPieces.push_back(model.pieces[i]);
            }
    }
    int SymbolVariant() const { return (silhouette ? 1 : 0)+(refinedSymbols ? 2 : 0); }
    PlanKey Key(Symbol projection) const { return {SymbolVariant(),projection}; }

    void FillPieces()
    {
        const auto title=marked.empty() ? desktop::Tr(L"Peças do modelo…") :
            marked.size()==1 ? L"Peça "+Number(*marked.begin()+1)+L"  ·  Seleção…" :
            Number(marked.size())+L" peças selecionadas…";
        SetWindowTextW(combo,title.c_str());
    }

    static LRESULT CALLBACK Dispatch(HWND handle, UINT message, WPARAM w, LPARAM l)
    {
        if (message == WM_NCCREATE) {
            auto* self = static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            self->hwnd = handle;
            SetWindowLongPtrW(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
        if (!self)
            return DefWindowProcW(handle, message, w, l);
        try {
            return self->OnMessage(message, w, l);
        } catch (...) {
            self->error = std::current_exception();
            self->done = true;
            return 0;
        }
    }

    static LRESULT CALLBACK SliderPaint(HWND control,UINT message,WPARAM w,LPARAM l,UINT_PTR, DWORD_PTR context)
    {
        auto& self=*reinterpret_cast<Window*>(context);
        if (message==WM_ERASEBKGND)
            return 1;
        if (message==WM_PAINT || message==WM_PRINTCLIENT) {
            PAINTSTRUCT paint{};
            const auto target=message==WM_PAINT ? BeginPaint(control,&paint) : reinterpret_cast<HDC>(w);
            RECT area{};
            GetClientRect(control,&area);
            const auto buffer=CreateCompatibleDC(target);
            const auto bitmap=CreateCompatibleBitmap(target,area.right,area.bottom);
            const auto previous=buffer && bitmap ? SelectObject(buffer,bitmap) : nullptr;
            NMCUSTOMDRAW draw{};
            draw.hdr.hwndFrom=control;
            draw.hdr.idFrom=GetDlgCtrlID(control);
            draw.dwDrawStage=CDDS_PREPAINT;
            draw.hdc=previous ? buffer : target;
            self.DrawSlider(draw);
            if (previous) {
                BitBlt(target,0,0,area.right,area.bottom,buffer,0,0,SRCCOPY);
                SelectObject(buffer,previous);
            }
            if (bitmap)
                DeleteObject(bitmap);
            if (buffer)
                DeleteDC(buffer);
            if (message==WM_PAINT)
                EndPaint(control,&paint);
            return 0;
        }
        const auto result=DefSubclassProc(control,message,w,l);
        if ((message==WM_MOUSEMOVE && GetCapture()==control) || message==WM_LBUTTONDOWN ||
            message==WM_LBUTTONUP || message==WM_KEYDOWN || message==WM_CAPTURECHANGED ||
            message==WM_ENABLE || message==WM_SETFOCUS || message==WM_KILLFOCUS || message==TBM_SETPOS)
            InvalidateRect(control,nullptr,FALSE);
        return result;
    }

    static LRESULT CALLBACK EditKeys(HWND control,UINT message,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR)
    {
        if (message==WM_NCDESTROY) RemoveWindowSubclass(control,EditKeys,id);
        if (message==WM_KEYDOWN && GetKeyState(VK_CONTROL)<0 &&
                (w=='A' || w=='C' || w=='V' || w=='X'))
            return 0; // TranslateMessage delivers the Ctrl combination as WM_CHAR.
        if (message==WM_CHAR) {
            switch (w) {
                case 1: SendMessageW(control,EM_SETSEL,0,-1); return 0; // Ctrl+A
                case 3: SendMessageW(control,WM_COPY,0,0); return 0; // Ctrl+C
                case 22: SendMessageW(control,WM_PASTE,0,0); return 0; // Ctrl+V
                case 24: SendMessageW(control,WM_CUT,0,0); return 0; // Ctrl+X
            }
        }
        return DefSubclassProc(control,message,w,l);
    }

    void StyleInput(HWND control,const wchar_t* kind)
    {
        if (_wcsicmp(kind,TRACKBAR_CLASSW)==0)
            SetWindowSubclass(control,SliderPaint,1,reinterpret_cast<DWORD_PTR>(this));
        else if (_wcsicmp(kind,L"EDIT")==0)
            SetWindowSubclass(control,EditKeys,41,0);
        else if (_wcsicmp(kind,L"COMBOBOX")==0) {
            COMBOBOXINFO info{sizeof(info)};
            if (GetComboBoxInfo(control,&info) && info.hwndItem) {
                wchar_t type[16]{};
                GetClassNameW(info.hwndItem,type,16);
                if (_wcsicmp(type,L"EDIT")==0)
                    SetWindowSubclass(info.hwndItem,EditKeys,41,0);
            }
        }
    }

    RECT ControlBounds(HWND control) const
    {
        RECT rect{};
        GetWindowRect(control,&rect);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<POINT*>(&rect),2);
        return rect;
    }

    void RepaintButton(HWND control)
    {
        if (control && GetParent(control)==hwnd) {
            const auto rect=ControlBounds(control);
            InvalidateRect(hwnd,&rect,FALSE);
        }
    }

    static LRESULT CALLBACK GlassButton(HWND control,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR context)
    {
        auto& window=*reinterpret_cast<Window*>(context);
        if (message==WM_ERASEBKGND)
            return 1;
        if (message==WM_PAINT) {
            PAINTSTRUCT paint{};
            BeginPaint(control,&paint);
            EndPaint(control,&paint);
            return 0;
        }
        if (message==WM_PRINTCLIENT)
            return 0;
        if (message==WM_MOUSEMOVE && window.hoveredButton!=control && !(w&MK_LBUTTON)) {
            window.SetButtonHover(control);
            TRACKMOUSEEVENT tracking{sizeof(tracking),TME_LEAVE,control,0};
            TrackMouseEvent(&tracking);
        } else if ((message==WM_MOUSELEAVE || message==WM_NCDESTROY) && window.hoveredButton==control) {
            window.SetButtonHover(nullptr);
        } else if (message==WM_LBUTTONDOWN) {
            window.SetKeyboardFocus(false);
            window.HideTip();
        }
        const auto result=DefSubclassProc(control,message,w,l);
        switch (message) {
            case WM_ENABLE: case WM_SETTEXT: case BM_SETCHECK: case BM_SETSTATE:
            case WM_SETFOCUS: case WM_KILLFOCUS: case WM_UPDATEUISTATE:
            case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_CAPTURECHANGED:
                window.RepaintButton(control);
                break;
        }
        if (message==WM_LBUTTONUP && window.hoveredButton==control && window.tips.count(control))
            SetTimer(window.hwnd,TooltipTimer,400,nullptr);
        return result;
    }

    struct ScrollTrack {
        int top, length, travel, range;
    };

    static ScrollTrack InspectorTrack(HWND control,int height)
    {
        SCROLLINFO info{sizeof(info),SIF_RANGE|SIF_PAGE|SIF_POS};
        GetScrollInfo(control,SB_CTL,&info);
        const int track=std::max(1,height-8);
        const int total=std::max(1,info.nMax-info.nMin+1);
        const int length=std::clamp(MulDiv(track,info.nPage,total),std::min(18,track),track);
        const int range=std::max(0,total-static_cast<int>(info.nPage));
        const int travel=track-length;
        const int top=4+(range ? MulDiv(info.nPos-info.nMin,travel,range) : 0);
        return {top,length,travel,range};
    }

    static LRESULT CALLBACK GlassScroll(HWND control,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data)
    {
        auto& window=*reinterpret_cast<Window*>(data);
        if (message==WM_ERASEBKGND)
            return 1;
        if (message==WM_PAINT || message==WM_PRINTCLIENT) {
            PAINTSTRUCT paint{};
            const auto target=message==WM_PAINT ? BeginPaint(control,&paint) : reinterpret_cast<HDC>(w);
            RECT area{};
            GetClientRect(control,&area);
            const auto buffer=CreateCompatibleDC(target);
            const auto bitmap=CreateCompatibleBitmap(target,area.right,area.bottom);
            const auto old=buffer && bitmap ? SelectObject(buffer,bitmap) : nullptr;
            const auto canvas=old ? buffer : target;
            const auto back=CreateSolidBrush(Background);
            FillRect(canvas,&area,back);
            DeleteObject(back);
            const int height=area.bottom;
            const int center=area.right/2;
            desktop::Glass(canvas,{center-3,3,center+3,height-3},Selected,Border,4);
            const auto thumb=InspectorTrack(control,height);
            if (thumb.range>0) {
                const bool dragging=GetCapture()==control;
                const int half=dragging ? 6 : 4;
                desktop::Glass(canvas,{center-half,thumb.top,center+half+1,thumb.top+thumb.length},
                    dragging ? Accent : Selected,Border,6,true);
            }
            if (old) {
                BitBlt(target,0,0,area.right,height,buffer,0,0,SRCCOPY);
                SelectObject(buffer,old);
            }
            if (bitmap)
                DeleteObject(bitmap);
            if (buffer)
                DeleteDC(buffer);
            if (message==WM_PAINT)
                EndPaint(control,&paint);
            return 0;
        }
        if (message==WM_LBUTTONDOWN || message==WM_LBUTTONDBLCLK ||
                (message==WM_MOUSEMOVE && GetCapture()==control)) {
            RECT area{};
            GetClientRect(control,&area);
            const auto thumb=InspectorTrack(control,area.bottom);
            const int y=GET_Y_LPARAM(l);
            if (message==WM_MOUSEMOVE) {
                if (thumb.travel>0)
                    window.Scroll(MulDiv(std::clamp(y-window.scrollGrab-4,0,thumb.travel),thumb.range,thumb.travel));
            } else if (y>=thumb.top && y<thumb.top+thumb.length) {
                window.scrollGrab=y-thumb.top;
                SetCapture(control);
                InvalidateRect(control,nullptr,FALSE);
            } else {
                const int page=std::max<int>(30,area.bottom-30);
                window.Scroll(window.scroll+(y<thumb.top ? -page : page));
            }
            return 0;
        }
        if (message==WM_LBUTTONUP) {
            if (GetCapture()==control) ReleaseCapture();
            InvalidateRect(control,nullptr,FALSE);
            return 0;
        }
        const auto result=DefSubclassProc(control,message,w,l);
        if (message==SBM_SETSCROLLINFO || message==WM_CAPTURECHANGED)
            InvalidateRect(control,nullptr,FALSE);
        return result;
    }

    HWND Control(const wchar_t* type, const wchar_t* label, DWORD style, int id, HFONT font, bool tabStop = true)
    {
        auto h = CreateWindowExW(0, type, label, WS_CHILD | WS_VISIBLE | (tabStop ? WS_TABSTOP : 0) | style,
            0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        if (!h)
            throw std::runtime_error("Falha ao criar controles da janela.");
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
        StyleInput(h,type);
        if (_wcsicmp(type,L"BUTTON")==0)
            SetWindowSubclass(h,GlassButton,37,reinterpret_cast<DWORD_PTR>(this));
        else if (_wcsicmp(type,L"SCROLLBAR")==0)
            SetWindowSubclass(h,GlassScroll,38,reinterpret_cast<DWORD_PTR>(this));
        return h;
    }

    static LRESULT CALLBACK EditViewport(HWND control,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data)
    {
        const auto& window=*reinterpret_cast<Window*>(data);
        if (message==WM_CTLCOLOREDIT || message==WM_CTLCOLORSTATIC) {
            SetBkColor(reinterpret_cast<HDC>(w),Paper);
            SetTextColor(reinterpret_cast<HDC>(w),Ink);
            return reinterpret_cast<LRESULT>(window.surfaceBrush);
        }
        if (message==WM_ERASEBKGND) return TRUE;
        if (message==WM_COMMAND) return SendMessageW(window.hwnd,message,w,l);
        return DefSubclassProc(control,message,w,l);
    }

    HWND ClipEditor(HWND editor)
    {
        const auto viewport=CreateWindowExW(WS_EX_CONTROLPARENT,L"STATIC",nullptr,WS_CHILD|WS_CLIPCHILDREN,
            0,0,0,0,hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
        if (!viewport) throw std::runtime_error("Falha ao criar a área de rolagem do Assistente.");
        SetWindowSubclass(viewport,EditViewport,39,reinterpret_cast<DWORD_PTR>(this));
        if (editor) SetParent(editor,viewport);
        return viewport;
    }

    void UpdateToolLabel()
    {
        SetWindowTextW(toolLabel,ToolName(hoveredTool ? hoveredTool : lastTool));
    }

    static LRESULT CALLBACK ToolMouse(HWND button, UINT message, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data)
    {
        auto& window = *reinterpret_cast<Window*>(data);
        if (message == WM_MOUSEMOVE && window.hoveredTool!=static_cast<int>(id)) {
            TRACKMOUSEEVENT leave{sizeof(leave),TME_LEAVE,button,0};
            TrackMouseEvent(&leave);
            window.hoveredTool = static_cast<int>(id);
            window.UpdateToolLabel();
        } else if (message == WM_MOUSELEAVE && window.hoveredTool==static_cast<int>(id)) {
            window.hoveredTool = 0;
            window.UpdateToolLabel();
        } else if (message == WM_NCDESTROY) {
            RemoveWindowSubclass(button,ToolMouse,id);
        }
        return DefSubclassProc(button,message,w,l);
    }

    template <std::size_t N>
    int ShowToolMenu(HWND button,const std::array<int,N>& modes,int current)
    {
        const auto menu = CreatePopupMenu();
        if (!menu)
            return 0;
        std::vector<HBITMAP> images;
        const auto screen=GetDC(button);
        const auto iconDc=CreateCompatibleDC(screen);
        for (const auto id : modes) {
            AppendMenuW(menu,MF_STRING | (current==id ? MF_CHECKED : MF_UNCHECKED),id,ToolName(id));
            const auto glyph=DrawingGlyph(id);
            if (!iconDc || glyph==desktop::Icon::None) continue;
            if (const auto bitmap=CreateCompatibleBitmap(screen,20,20)) {
                const auto previous=SelectObject(iconDc,bitmap);
                RECT iconRect{0,0,20,20};
                FillRect(iconDc,&iconRect,GetSysColorBrush(COLOR_MENU));
                desktop::DrawIcon(iconDc,glyph,1,1,18);
                SelectObject(iconDc,previous);
                MENUITEMINFOW item{sizeof(item)};
                item.fMask=MIIM_BITMAP;
                item.hbmpItem=bitmap;
                SetMenuItemInfoW(menu,id,FALSE,&item);
                images.push_back(bitmap);
            }
        }
        if (iconDc) DeleteDC(iconDc);
        if (screen) ReleaseDC(button,screen);
        RECT where{};
        GetWindowRect(button,&where);
        const auto chosen = TrackPopupMenu(menu,TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_TOPALIGN,
            where.left,where.bottom,0,hwnd,nullptr);
        DestroyMenu(menu);
        for (const auto bitmap:images) DeleteObject(bitmap);
        return static_cast<int>(chosen);
    }

    void Tip(HWND control,const wchar_t* text)
    {
        tips[control]=text;
    }

    void HideTip()
    {
        KillTimer(hwnd,TooltipTimer);
        if (!visibleTip)
            return;
        InvalidateRect(hwnd,&tipBounds,FALSE);
        visibleTip=nullptr;
    }

    void SetButtonHover(HWND control)
    {
        HideTip();
        RepaintButton(std::exchange(hoveredButton,control));
        RepaintButton(control);
        if (tips.count(control))
            SetTimer(hwnd,TooltipTimer,400,nullptr);
    }

    void ShowTip()
    {
        KillTimer(hwnd,TooltipTimer);
        if (!hoveredButton || !IsWindowVisible(hoveredButton) || (GetKeyState(VK_LBUTTON)&0x8000))
            return;
        const auto tip=tips.find(hoveredButton);
        if (tip==tips.end())
            return;
        const auto dc=GetDC(hwnd);
        SIZE size{};
        const auto font=SelectObject(dc,smallFont);
        GetTextExtentPoint32W(dc,tip->second,static_cast<int>(wcslen(tip->second)),&size);
        SelectObject(dc,font);
        ReleaseDC(hwnd,dc);
        const auto rect=ControlBounds(hoveredButton);
        const int w=std::min<int>(width-12,size.cx+24);
        const int h=std::max<int>(24,size.cy+10);
        const int x=std::clamp<int>((rect.left+rect.right-w)/2,6,width-w-6);
        const int y=rect.top>=h+10 ? rect.top-h-6 : rect.bottom+6;
        tipBounds={x,y,x+w,y+h};
        visibleTip=hoveredButton;
        InvalidateRect(hwnd,&tipBounds,FALSE);
    }

    void SetKeyboardFocus(bool enabled)
    {
        if (keyboardFocus!=enabled) {
            keyboardFocus=enabled;
            RepaintButton(GetFocus());
        }
    }

    void ApplyTheme()
    {
        DWORD appsLight=1, bytes=sizeof(appsLight);
        RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&appsLight,&bytes);
        darkTheme=themeMode==ThemeMode::Dark || (themeMode==ThemeMode::System && !appsLight);
        Ink=darkTheme ? RGB(234,241,248) : RGB(27,34,45);
        Muted=darkTheme ? RGB(167,183,202) : RGB(83,99,117);
        Paper=darkTheme ? RGB(29,37,48) : RGB(250,252,255);
        Background=darkTheme ? RGB(19,26,35) : RGB(236,242,248);
        Accent=darkTheme ? RGB(117,184,249) : RGB(26,93,171);
        Border=darkTheme ? RGB(67,83,101) : RGB(199,212,225);
        Selected=darkTheme ? RGB(39,65,90) : RGB(214,232,249);
        HeaderBackground=darkTheme ? RGB(23,32,45) : RGB(227,237,247);
        HeaderText=Ink;
        HeaderMuted=Muted;
        DeleteObject(background);
        DeleteObject(surfaceBrush);
        background=CreateSolidBrush(Background);
        surfaceBrush=CreateSolidBrush(Paper);
        const BOOL dark=darkTheme;
        if (FAILED(DwmSetWindowAttribute(hwnd,20,&dark,sizeof(dark))))
            DwmSetWindowAttribute(hwnd,19,&dark,sizeof(dark));
        if (sceneFollowsTheme) {
            sceneTop=darkTheme ? RGB(40,53,69) : RGB(247,251,255);
            sceneBottom=darkTheme ? RGB(27,36,48) : RGB(222,234,246);
        }
        image.reset();
        RedrawWindow(hwnd,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE);
    }

    static HRGN ControlRegion(int width,int height,int top,int bottom)
    {
        return top!=0 || bottom!=height ? CreateRectRgn(0,top,width,bottom) : nullptr;
    }

    static constexpr wchar_t ViewportSettingsKey[]=L"Software\\MagicObject\\Viewport";
    void LoadViewportSettings()
    {
        const auto get=[](const wchar_t* name,DWORD fallback) {
            DWORD value=fallback, bytes=sizeof(value);
            return RegGetValueW(HKEY_CURRENT_USER,ViewportSettingsKey,name,RRF_RT_REG_DWORD,nullptr,&value,&bytes)==ERROR_SUCCESS
                ? value : fallback;
        };
        sceneFollowsTheme=get(L"FollowTheme",1)!=0;
        sceneTop=get(L"TopColor",RGB(247,251,255));
        sceneBottom=get(L"BottomColor",RGB(191,214,232));
        smoothEdges=get(L"SmoothEdges",1)!=0;
        reverseOrbit=get(L"ReverseOrbit",0)!=0;
    }

    void SaveViewportSettings() const
    {
        const auto put=[](const wchar_t* name,DWORD value) {
            RegSetKeyValueW(HKEY_CURRENT_USER,ViewportSettingsKey,name,REG_DWORD,&value,sizeof(value));
        };
        put(L"FollowTheme",sceneFollowsTheme);
        put(L"TopColor",sceneTop);
        put(L"BottomColor",sceneBottom);
        put(L"SmoothEdges",smoothEdges);
        put(L"ReverseOrbit",reverseOrbit);
    }

    void CreateControls()
    {
        INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES | ICC_PROGRESS_CLASS | ICC_WIN95_CLASSES};
        InitCommonControlsEx(&controls);
        Gdiplus::GdiplusStartupInput graphics;
        Gdiplus::GdiplusStartup(&vectorDrawing,&graphics,nullptr);
        LoadViewportSettings();
        ApplyTheme();
        const HDC dc = GetDC(hwnd);
        const int dpi = GetDeviceCaps(dc, LOGPIXELSY);
        ReleaseDC(hwnd, dc);
        auto font = [dpi](int size, int weight) {
            return CreateFontW(-MulDiv(size, dpi, 96), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH, L"Segoe UI");
        };
        normal = font(13, FW_NORMAL);
        bold = font(13, FW_SEMIBOLD);
        heading = font(22, FW_SEMIBOLD);
        smallFont = font(12, FW_NORMAL);
        DragAcceptFiles(hwnd, TRUE);
        import = Control(L"BUTTON", desktop::Tr(L"Abrir modelo"), BS_OWNERDRAW, ImportId, bold);
        batch = Control(L"BUTTON", desktop::Tr(L"Importar em lote"), BS_OWNERDRAW, BatchId, bold);
        if (imported || !parent)
            openProject=Control(L"BUTTON",desktop::Tr(L"Abrir projeto"),BS_OWNERDRAW,OpenProjectId,smallFont);
        donate=Control(L"BUTTON",desktop::Tr(L"Doar"),BS_OWNERDRAW,DonateId,bold);
        optionsButton=Control(L"BUTTON",desktop::Tr(L"Arquivo"),BS_OWNERDRAW,OptionsId,bold);
        Tip(donate,desktop::Tr(L"Abrir a página de apoio no GitHub"));
        Tip(import,L"Abrir um modelo 3D");
        Tip(batch,L"Selecionar vários modelos para processar em fila");
        themeButton=Control(L"BUTTON",desktop::Tr(L"Tema"),BS_OWNERDRAW,ThemeId,smallFont);
        Tip(themeButton,desktop::Tr(L"Tema"));
        cancel = Control(L"BUTTON", desktop::Tr(L"Fechar"), BS_OWNERDRAW, CancelId, bold);
        updateNotice=Control(L"BUTTON",desktop::Tr(L"Atualização disponível"),BS_OWNERDRAW,UpdateNoticeId,smallFont);
        if (empty)
            return;
        combo = Control(L"BUTTON", L"", BS_OWNERDRAW, ComboId, normal);
        FillPieces();
        Tip(combo,L"Buscar e selecionar peças do modelo");
        reset = Control(L"BUTTON", desktop::Tr(L"Restaurar vista"), BS_OWNERDRAW, ResetId, smallFont);
        rendering = Control(L"BUTTON", desktop::Tr(L"Renderização ▾"), BS_OWNERDRAW, RendererId, smallFont);
        quality = Control(L"BUTTON", desktop::Tr(L"Qualidade"), BS_OWNERDRAW, QualityId, smallFont);
        Tip(rendering,L"Renderização da prévia 3D · Automático, GPU ou CPU");
        Tip(quality,L"Qualidade e visualização da prévia 3D");
        orbit=Control(L"BUTTON",desktop::Tr(L"Auto-orbitar"),BS_OWNERDRAW,OrbitId,smallFont);
        antiAlias=Control(L"BUTTON",desktop::Tr(L"Suavizar bordas"),BS_OWNERDRAW,AntiAliasId,smallFont);
        environment=Control(L"BUTTON",desktop::Tr(L"Configurações da viewport"),BS_OWNERDRAW,EnvironmentId,smallFont);
        cleanButton=Control(L"BUTTON",desktop::Tr(L"Limpar malha"),BS_AUTOCHECKBOX,CleanId,smallFont);
        SendMessageW(cleanButton,BM_SETCHECK,cleanMesh ? BST_CHECKED : BST_UNCHECKED,0);
        Tip(antiAlias,desktop::Tr(L"Suavizar bordas"));
        Tip(environment,desktop::Tr(L"Configurações da viewport"));
        Tip(cleanButton,L"Fundir vértices coincidentes e remover faces repetidas ou degeneradas");
        Tip(orbit,desktop::Tr(L"Iniciar ou pausar a órbita automática em perspectiva"));
        viewButtons[0]=Control(L"BUTTON",desktop::Tr(L"Única"),BS_OWNERDRAW|WS_GROUP,CompareId,smallFont);
        viewButtons[1]=Control(L"BUTTON",desktop::Tr(L"Independentes"),BS_OWNERDRAW,IndependentViewsId,smallFont);
        viewButtons[2]=Control(L"BUTTON",desktop::Tr(L"Sincronizadas"),BS_OWNERDRAW,LinkedViewsId,smallFont);
        Tip(viewButtons[0],desktop::Tr(L"Única"));
        Tip(viewButtons[1],desktop::Tr(L"Independentes"));
        Tip(viewButtons[2],desktop::Tr(L"Sincronizadas"));
        if (imported)
            textureFolder = Control(L"BUTTON", desktop::Tr(L"Buscar texturas…"), BS_OWNERDRAW, TextureFolderId, smallFont);
        restoreTextures=Control(L"BUTTON",desktop::Tr(L"Restaurar"),BS_OWNERDRAW,RestoreTexturesId,smallFont);
        EnableWindow(restoreTextures,FALSE);
        editPlan = Control(L"BUTTON", desktop::Tr(L"Editar desenho"), BS_OWNERDRAW|WS_GROUP, EditPlanId, smallFont);
        exportDxf = Control(L"BUTTON", desktop::Tr(L"Salvar DXF"), BS_OWNERDRAW, DxfId, smallFont);
        undo = Control(L"BUTTON", desktop::Tr(L"Desfazer"), BS_OWNERDRAW, UndoId, smallFont);
        restorePlan = Control(L"BUTTON", desktop::Tr(L"Restaurar"), BS_OWNERDRAW, RestorePlanId, smallFont);
        deletePlan = Control(L"BUTTON", desktop::Tr(L"Excluir seleção"), BS_OWNERDRAW, DeletePlanId, smallFont);
        crop = Control(L"BUTTON", desktop::Tr(L"Seleção por caixa"), BS_OWNERDRAW, CropId, normal);
        chooseReference = Control(L"BUTTON", desktop::Tr(L"Adicionar"), BS_OWNERDRAW, ReferenceId, smallFont);
        removeReference = Control(L"BUTTON", desktop::Tr(L"Remover"), BS_OWNERDRAW, RemoveReferenceId, smallFont);
        captureReference=Control(L"BUTTON",desktop::Tr(L"Do modelo"),BS_OWNERDRAW,CaptureReferenceId,smallFont);
        protectExport=Control(L"BUTTON",desktop::Tr(L"Proteger exportação Archicad"),BS_AUTOCHECKBOX,ProtectExportId,smallFont);
        saveReference=Control(L"BUTTON",desktop::Tr(L"Salvar imagem"),BS_OWNERDRAW,SaveReferenceId,smallFont);
        Tip(saveReference,L"Salvar a foto de referência como PNG");
        if (!reference.png.empty()) SetWindowTextW(chooseReference,desktop::Tr(L"Trocar"));
        transformMenu=Control(L"BUTTON",desktop::Tr(L"Transformar"),BS_OWNERDRAW,TransformMenuId,smallFont);
        transformWhole=Control(L"BUTTON",desktop::Tr(L"Objeto inteiro"),BS_CHECKBOX,TransformWholeId,bold);
        transformPiece=Control(L"BUTTON",desktop::Tr(L"Peça"),BS_CHECKBOX,TransformPieceId,bold);
        constexpr const wchar_t* axes[]{L"Livre",L"X",L"Y",L"Z"};
        const wchar_t* pivots[]{desktop::Tr(L"Centro"),L"Origem",L"Vértice"};
        for (int i=0;i<4;++i)
            axisButtons[i]=Control(L"BUTTON",axes[i],BS_CHECKBOX,AxisButtonId+i,smallFont);
        for (int i=0;i<3;++i)
            pivotButtons[i]=Control(L"BUTTON",pivots[i],BS_CHECKBOX,PivotButtonId+i,smallFont);
        for (int i=0;i<3;++i)
            offsetSliders[i]=Control(TRACKBAR_CLASSW,axes[i+1],TBS_NOTICKS,OffsetSliderId+i,smallFont);
        angleSlider=Control(TRACKBAR_CLASSW,L"Ângulo",TBS_NOTICKS,AngleSliderId,smallFont);
        SendMessageW(angleSlider,TBM_SETRANGEMIN,FALSE,-360);
        SendMessageW(angleSlider,TBM_SETRANGEMAX,TRUE,360);
        SendMessageW(angleSlider,TBM_SETPAGESIZE,0,15);
        reduceMarked=Control(L"BUTTON",desktop::Tr(L"Reduzir só peças marcadas"),BS_AUTOCHECKBOX,ReduceMarkedId,smallFont);
        transformAngle=Control(L"EDIT",L"0",WS_BORDER|ES_AUTOHSCROLL,TransformAngleId,normal);
        SendMessageW(transformAngle,EM_SETLIMITTEXT,16,0);
        transformApply=Control(L"BUTTON",desktop::Tr(L"Aplicar"),BS_OWNERDRAW,TransformApplyId,bold);
        transformCancel=Control(L"BUTTON",desktop::Tr(L"Cancelar"),BS_OWNERDRAW,TransformCancelId,smallFont);
        applyCrop = Control(L"BUTTON", desktop::Tr(L"Confirmar região"), BS_OWNERDRAW, ApplyCropId, normal);
        resetCrop = Control(L"BUTTON", desktop::Tr(L"Restaurar objeto inteiro"), BS_OWNERDRAW, ResetCropId, smallFont);
        const wchar_t* viewLabels[]{desktop::Tr(L"Ampliar planta"),desktop::Tr(L"Ampliar frontal"),desktop::Tr(L"Ampliar lateral"),desktop::Tr(L"Editar isométrica ou axonométrica")};
        for (int i=0;i<4;++i) {
            enlarge[i]=Control(L"BUTTON",viewLabels[i],BS_OWNERDRAW,i==3 ? AxonZoomId : EnlargeId+i,smallFont);
            fitDrawing[i]=Control(L"BUTTON",desktop::Tr(L"Enquadrar símbolo"),BS_OWNERDRAW,i==3 ? AxonFitId : FitDrawingId+i,smallFont);
            Tip(enlarge[i],viewLabels[i]);
            Tip(fitDrawing[i],desktop::Tr(L"Enquadrar símbolo"));
        }
        for (int pane=0;pane<2;++pane)
            for (int i=0;i<Tool3DCount;++i) {
                tools3D[pane][i]=Control(L"BUTTON",Tool3DLabels[i],BS_OWNERDRAW,
                    Tool3DId+pane*Tool3DCount+i,smallFont);
                Tip(tools3D[pane][i],Tool3DLabels[i]);
            }
        snap2DButton=Control(L"BUTTON",L"Snap ▾",BS_OWNERDRAW,Snap2DId,smallFont);
        Tip(snap2DButton,L"Definir encaixe no desenho");
        snapMoveButton=Control(L"BUTTON",L"Snaps ▾",BS_OWNERDRAW,SnapMoveId,smallFont);
        fitSymbol = Control(L"BUTTON", desktop::Tr(L"Enquadrar"), BS_OWNERDRAW, FitSymbolId, smallFont);
        auto tool = [&](int id) {
            auto button = Control(L"BUTTON",ToolName(id),BS_OWNERDRAW,id,smallFont);
            SetWindowSubclass(button,ToolMouse,id,reinterpret_cast<DWORD_PTR>(this));
            Tip(button,ToolName(id));
            return button;
        };
        selectionTool = tool(SelectionMenuId);
        lineTool = tool(LineMenuId);
        for (std::size_t i=0; i<ToolOrder.size(); ++i)
            drawingTools[i] = tool(ToolOrder[i]);
        orthoTool = tool(OrthoId);
        axonAxes=tool(AxonAxesId);
        axonCircle=tool(AxonCircleId);
        axonSettings=Control(L"BUTTON",desktop::Tr(L"Orientação da vista"),BS_OWNERDRAW,AxonGizmoId,smallFont);
        Tip(axonSettings,L"Orientação da vista · clique para ajustar ou arraste o eixo no desenho");
        toolLabel = Control(L"STATIC",ToolName(lastTool),SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_NOPREFIX,
            ToolLabelId,bold,false);
        textInput = Control(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, TextInputId, normal);
        SendMessageW(textInput, EM_SETLIMITTEXT, 128, 0);
        textStyle = Control(L"BUTTON", desktop::Tr(L"Formatar texto…"), BS_OWNERDRAW, TextStyleId, normal);
        textFill = Control(L"BUTTON",desktop::Tr(L"Preencher letras"),BS_AUTOCHECKBOX,TextFillId,normal);
        annotationSize = Control(L"EDIT",L"",WS_BORDER | ES_AUTOHSCROLL,AnnotationSizeId,normal);
        SendMessageW(annotationSize,EM_SETLIMITTEXT,18,0);
        applyAnnotationSize = Control(L"BUTTON",desktop::Tr(L"Aplicar"),BS_OWNERDRAW,ApplyAnnotationSizeId,smallFont);
        annotationFont.lfHeight = -22;
        wcscpy_s(annotationFont.lfFaceName,L"Segoe UI");
        const wchar_t* views[]{desktop::Tr(L"Perspectiva"),desktop::Tr(L"Frontal"),desktop::Tr(L"Lateral"),desktop::Tr(L"Superior"),desktop::Tr(L"Traseira")};
        for (int i=0;i<5;++i) {
            cameras[i]=Control(L"BUTTON",views[i],BS_OWNERDRAW,CameraId+i,smallFont);
            Tip(cameras[i],views[i]);
        }
        detailSlider = Control(TRACKBAR_CLASSW, desktop::Tr(L"Nível de detalhe"), TBS_NOTICKS, DetailId, smallFont);
        SendMessageW(detailSlider, TBM_SETRANGE, FALSE, MAKELONG(0,DetailLimit));
        SendMessageW(detailSlider, TBM_SETPAGESIZE, 0, 5);
        SendMessageW(detailSlider, TBM_SETPOS, TRUE, level);
        for (int i = 0; i < 6; ++i) {
            constexpr const wchar_t* labels[]{L"Largura mínima", L"Largura máxima", L"Profundidade mínima",
                L"Profundidade máxima", L"Altura mínima", L"Altura máxima"};
            sliders[i] = Control(TRACKBAR_CLASSW, labels[i], TBS_NOTICKS, SliderId + i, smallFont);
            SendMessageW(sliders[i], TBM_SETRANGE, FALSE, MAKELONG(0,100));
            SendMessageW(sliders[i], TBM_SETPOS, TRUE, i % 2 ? 100 : 0);
        }
        if (moreGroups)
            nextGroup = Control(L"BUTTON",desktop::Tr(L"Próximo objeto"),BS_OWNERDRAW,NextGroupId,smallFont);
        if (imported) {
            previousInputUnit=std::clamp(output.inputUnit,0,5);
            displayUnitChoice=std::clamp(output.displayUnit,0,2);
            unit=Control(L"BUTTON",desktop::Tr(SourceUnits[previousInputUnit]),BS_OWNERDRAW,UnitId,smallFont);
            measureUnit=Control(L"BUTTON",DisplayUnits[displayUnitChoice],BS_OWNERDRAW,MeasureUnitId,smallFont);
            Tip(unit,L"Corrigir a unidade de entrada. Alterará as dimensões reais.");
            Tip(measureUnit,L"Unidade de exibição. Mantém as dimensões reais.");
            previousUnitFactor=UnitFactor(previousInputUnit);
            const wchar_t* axes[]{desktop::Tr(L"Largura X"), desktop::Tr(L"Profundidade Y"), desktop::Tr(L"Altura Z")};
            for (int i = 0; i < 3; ++i) {
                dimensions[i] = Control(L"EDIT", axes[i], WS_BORDER | ES_AUTOHSCROLL, DimensionId + i, normal);
                SendMessageW(dimensions[i], EM_SETLIMITTEXT, 40, 0);
            }
            proportions = Control(L"BUTTON", desktop::Tr(L"Manter proporções"), BS_AUTOCHECKBOX, ProportionId, normal);
            SendMessageW(proportions, BM_SETCHECK, output.proportional ? BST_CHECKED : BST_UNCHECKED, 0);
            factorEdit = Control(L"EDIT", L"100", WS_BORDER | ES_AUTOHSCROLL, FactorId, normal);
            SendMessageW(factorEdit, EM_SETLIMITTEXT, 40, 0);
            SendMessageW(factorEdit,EM_SETCUEBANNER,FALSE,reinterpret_cast<LPARAM>(L"Misto"));
            applyFactor = Control(L"BUTTON", desktop::Tr(L"Aplicar"), BS_OWNERDRAW, ApplyFactorId, smallFont);
            scalePresets=Control(L"BUTTON",desktop::Tr(L"Escala rápida ▾"),BS_OWNERDRAW,ScalePresetsId,smallFont);
            resetSize=Control(L"BUTTON",desktop::Tr(L"Restaurar original"),BS_OWNERDRAW,ResetSizeId,smallFont);
            targetSize = output.originalDimensions.x > 0 ? output.originalDimensions : SourceSize();
            SyncSizeFields();
        }
        for (int i = 0; i < 2; ++i)
            modes[i] = Control(L"BUTTON", L"", BS_OWNERDRAW, PlanId + i, normal);
        aiStyle=Control(L"BUTTON",desktop::Tr(L"Aprimorar com a IA"),BS_OWNERDRAW,AiStyleId,smallFont);
        Tip(aiStyle,L"Revisar o desenho e procurar detalhes de textura para traçar nas vistas");
        edit = Control(L"EDIT", output.name.c_str(), WS_BORDER | ES_AUTOHSCROLL, NameId, normal);
        SendMessageW(edit, EM_SETLIMITTEXT, 49, 0);
        SetWindowTextW(cancel, desktop::Tr(L"Fechar"));
        apply = Control(L"BUTTON", desktop::Tr(L"Exportar"), BS_OWNERDRAW, ApplyId, bold);
        if (imported) saveProject=Control(L"BUTTON",desktop::Tr(L"Salvar projeto"),BS_OWNERDRAW,SaveProjectId,smallFont);
        focusView = Control(L"BUTTON", desktop::Tr(L"Ampliar 3D"), BS_OWNERDRAW, Focus3DId, smallFont);
        Tip(focusView,L"Alternar entre a prévia 3D ampliada e a área com símbolos 2D");
        const wchar_t* tabs[]{desktop::Tr(L"Modelo"),desktop::Tr(L"Transformar"),desktop::Tr(L"Assistente"),desktop::Tr(L"Alinhamento"),desktop::Tr(L"Mapeamento"),desktop::Tr(L"Metadata"),L"Twinmotion"};
        for (int i=0; i<PanelCount; ++i)
            panelTabs[i] = Control(L"BUTTON",tabs[i],BS_OWNERDRAW,PanelId+i,smallFont);
        twinMesh=Control(L"BUTTON",desktop::Tr(L"Malha otimizada"),BS_OWNERDRAW,TwinMeshId,smallFont);
        twinSides=Control(L"BUTTON",desktop::Tr(L"Dupla face: ativada"),BS_OWNERDRAW,TwinSidesId,smallFont);
        twinPackage=Control(L"BUTTON",desktop::Tr(L"GLB"),BS_OWNERDRAW,TwinPackageId,smallFont);
        studioTab=Control(L"BUTTON",desktop::Tr(L"Estilo"),BS_OWNERDRAW,StudioTabId,smallFont);
        studioRotate=Control(TRACKBAR_CLASSW,L"Azimute",TBS_NOTICKS,StudioRotateId,smallFont);
        studioStrength=Control(TRACKBAR_CLASSW,L"Intensidade",TBS_NOTICKS,StudioStrengthId,smallFont);
        studioHdr=Control(L"BUTTON",desktop::Tr(L"Predefinições HDRI"),BS_OWNERDRAW,StudioHdrId,smallFont);
        studioOpenHdr=Control(L"BUTTON",desktop::Tr(L"Abrir HDRI…"),BS_OWNERDRAW,StudioOpenHdrId,smallFont);
        studioPanorama=Control(L"BUTTON",desktop::Tr(L"Usar HDRI como fundo"),BS_AUTOCHECKBOX,StudioPanoramaId,smallFont);
        studioOpacity=Control(TRACKBAR_CLASSW,desktop::Tr(L"Opacidade do panorama"),TBS_NOTICKS,StudioOpacityId,smallFont);
        studioBlur=Control(TRACKBAR_CLASSW,desktop::Tr(L"Desfoque do panorama"),TBS_NOTICKS,StudioBlurId,smallFont);
        studioPanoramaExposure=Control(TRACKBAR_CLASSW,desktop::Tr(L"Exposição do panorama"),
            TBS_NOTICKS,StudioPanoramaExposureId,smallFont);
        SendMessageW(studioPanoramaExposure,TBM_SETRANGE,TRUE,MAKELONG(0,80));
        studioFov=Control(TRACKBAR_CLASSW,desktop::Tr(L"Abertura do panorama"),TBS_NOTICKS,StudioFovId,smallFont);
        SendMessageW(studioFov,TBM_SETRANGE,TRUE,MAKELONG(25,100));
        for (const auto slider:{studioOpacity,studioBlur})
            SendMessageW(slider,TBM_SETRANGE,TRUE,MAKELONG(0,100));
        studioExposure=Control(TRACKBAR_CLASSW,L"EV",TBS_NOTICKS,StudioExposureId,smallFont);
        SendMessageW(studioExposure,TBM_SETRANGE,TRUE,MAKELONG(0,80));
        studioBackdrop=Control(L"BUTTON",desktop::Tr(L"Fundo de estúdio"),BS_AUTOCHECKBOX,StudioBackdropId,smallFont);
        SendMessageW(studioRotate,TBM_SETRANGE,TRUE,MAKELONG(0,360));
        SendMessageW(studioStrength,TBM_SETRANGE,TRUE,MAKELONG(1,160));
        pbrPanelButton=Control(L"BUTTON",desktop::Tr(L"Materiais"),BS_OWNERDRAW,PbrPanelId,smallFont);
        pbrPicker=Control(L"BUTTON",desktop::Tr(L"Selecionar material na viewport"),BS_OWNERDRAW,PbrPickerId,smallFont);
        for (int pane=0;pane<2;++pane) {
            pbrViewportPickers[pane]=Control(L"BUTTON",desktop::Tr(L"Selecionar material na viewport"),
                BS_OWNERDRAW,PbrViewportPickerId+pane,smallFont);
            Tip(pbrViewportPickers[pane],desktop::Tr(L"Selecionar material na viewport"));
        }
        pbrRough=Control(L"BUTTON",L"",BS_OWNERDRAW,PbrRoughId,smallFont);
        pbrNormal=Control(L"BUTTON",L"",BS_OWNERDRAW,PbrNormalId,smallFont);
        twinMaterial=Control(L"BUTTON",desktop::Tr(L"Escolher material"),BS_OWNERDRAW,TwinMaterialId,smallFont);
        for (int channel=0;channel<4;++channel)
            pbrSlots[channel]=Control(L"BUTTON",L"",BS_OWNERDRAW,TwinChannelId+channel,smallFont);
        const wchar_t* transforms[]{L"Mover",L"Girar",L"Alinhar peça",L"Girar 90° em Z",L"Assentar em Z=0"};
        for (int i=0;i<static_cast<int>(transformActions.size());++i)
            transformActions[i]=Control(L"BUTTON",desktop::Tr(transforms[i]),BS_OWNERDRAW,TransformActionsId+i,smallFont);
        exportTextures=Control(L"BUTTON",desktop::Tr(L"Exportar"),BS_OWNERDRAW,ExportTexturesId,smallFont);
        Tip(exportTextures,desktop::Tr(L"Exportar texturas da cena"));
        localModel=Control(L"COMBOBOX",desktop::Tr(L"Modelo no Ollama"),CBS_DROPDOWN|CBS_AUTOHSCROLL|WS_VSCROLL,LocalModelId,normal);
        for (auto tag : {L"qwen2.5:3b",L"gemma3:4b",L"qwen2.5:7b"})
            SendMessageW(localModel,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(tag));
        SetWindowTextW(localModel,preferredLocalModel.c_str());
        runAdvice=Control(L"BUTTON",desktop::Tr(L"Consultar modelo local"),BS_OWNERDRAW,RunAdviceId,smallFont);
        adviceText=Control(L"EDIT",L"",ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY|WS_VSCROLL|WS_BORDER,AdviceTextId,normal);
        adviceGeometry=Control(L"BUTTON",desktop::Tr(L"Revisar símbolos 2D com IA"),BS_OWNERDRAW,AdviceGeometryId,smallFont);
        adviceMesh=Control(L"BUTTON",desktop::Tr(L"Usar sugestão"),BS_OWNERDRAW,AdviceMeshId,smallFont);
        undoAdviceSymbol=Control(L"BUTTON",desktop::Tr(L"Desfazer alteração dos símbolos 2D"),BS_OWNERDRAW,UndoAdviceSymbolId,smallFont);
        Tip(adviceGeometry,L"Comparar as três vistas da malha 3D com o desenho atual");
        Tip(undoAdviceSymbol,desktop::Tr(L"Desfazer alteração dos símbolos 2D"));
        EnableWindow(undoAdviceSymbol,FALSE);
        adviceName=Control(L"BUTTON",L"",BS_OWNERDRAW,AdviceNameId,smallFont);
        for (int i=0;i<2;++i) alternateNames[i]=Control(L"BUTTON",L"",BS_OWNERDRAW,LibraryNameId+i,smallFont);
        adviceScale=Control(L"BUTTON",desktop::Tr(L"Usar sugestão"),BS_OWNERDRAW,AdviceScaleId,smallFont);
        Tip(adviceMesh,L"Usar o percentual sugerido como meta para a prévia da malha");
        Tip(adviceName,L"Usar esta sugestão como nome do objeto");
        referenceAxis=Control(L"BUTTON",desktop::Tr(L"Altura Z"),BS_OWNERDRAW,ReferenceAxisId,smallFont);
        referenceMeasure=Control(L"EDIT",L"",ES_AUTOHSCROLL|ES_CENTER,ReferenceMeasureId,normal);
        SendMessageW(referenceMeasure,EM_SETLIMITTEXT,20,0);
        SendMessageW(referenceMeasure,EM_SETCUEBANNER,FALSE,reinterpret_cast<LPARAM>(L"Medida real"));
        referenceUnit=Control(L"BUTTON",L"cm",BS_OWNERDRAW,ReferenceUnitId,smallFont);
        Tip(referenceAxis,L"Eixo da dimensão usada como referência");
        Tip(referenceUnit,L"Unidade da medida de referência");
        applyReference=Control(L"BUTTON",desktop::Tr(L"Ajustar escala"),BS_OWNERDRAW,ApplyReferenceId,smallFont);
        undoScale=Control(L"BUTTON",desktop::Tr(L"Desfazer"),BS_OWNERDRAW,UndoScaleId,smallFont);
        resetReferenceScale=Control(L"BUTTON",desktop::Tr(L"Redefinir"),BS_OWNERDRAW,ResetReferenceScaleId,smallFont);
        Tip(undoScale,L"Voltar à escala aplicada anteriormente");
        Tip(resetReferenceScale,L"Restaurar as dimensões e a unidade do arquivo");
        EnableWindow(undoScale,FALSE);
        downloadModel=Control(L"BUTTON",desktop::Tr(L"Baixar modelo"),BS_OWNERDRAW,DownloadModelId,smallFont);
        openOllama=Control(L"BUTTON",OllamaProgram().empty() ? desktop::Tr(L"Baixar instalador") : desktop::Tr(L"Abrir Ollama"),
            BS_OWNERDRAW,OpenOllamaId,smallFont);
        modelFolder=Control(L"BUTTON",desktop::Tr(L"Pasta dos modelos"),BS_OWNERDRAW,ModelFolderId,smallFont);
        engineSettings=Control(L"BUTTON",desktop::Tr(L"Configurar IA"),BS_OWNERDRAW,EngineSettingsId,smallFont);
        ollamaTray=Control(L"BUTTON",desktop::Tr(L"Modelo local no Ollama"),BS_OWNERDRAW,OllamaTrayId,smallFont);
        Tip(ollamaTray,L"Mostrar ou recolher as opções do Ollama");
        SendMessageW(adviceText,EM_SETLIMITTEXT,32767,0);
        checkModel=Control(L"BUTTON",desktop::Tr(L"Testar conexão"),BS_OWNERDRAW,CheckModelId,smallFont);
        engineFolder=magic::LocalModelsPath().wstring();
        Tip(modelFolder,engineFolder.c_str());
        promptField=Control(L"EDIT",L"",WS_BORDER|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|ES_WANTRETURN,
            PromptId,normal);
        SendMessageW(promptField,EM_SETLIMITTEXT,1200,0);
        promptViewport=ClipEditor(promptField);
        adviceViewport=ClipEditor(adviceText);
        sceneSelect=Control(L"COMBOBOX",desktop::Tr(L"Grupos da cena"),CBS_DROPDOWNLIST|WS_VSCROLL,SceneSelectId,normal);
        PopulateScene();
        vision=Control(L"BUTTON",desktop::Tr(L"Incluir prévia (modelo com visão)"),BS_AUTOCHECKBOX,VisionId,smallFont);
        const wchar_t* alignLabels[]{desktop::Tr(L"Centro"),L"Base",desktop::Tr(L"Canto da base"),L"Centro 3D",desktop::Tr(L"Restaurar origem inicial"),
            desktop::Tr(L"Meio"),desktop::Tr(L"Topo"),desktop::Tr(L"Escolher vértice")};
        const wchar_t* alignTips[]{L"Centraliza o objeto em X=0 e Y=0 e mantém a altura do pivô",
            L"Coloca o ponto mais baixo do objeto em Z=0 e mantém X e Y",
            L"Usa o canto de menor X, Y e Z como origem",L"Usa o centro da caixa do objeto nos três eixos",
            L"Volta à referência de inserção do início da edição",
            L"Define Z no meio da altura e mantém X e Y",L"Define Z no topo e mantém X e Y",
            L"Usa um vértice visível na prévia como pivô do objeto inteiro"};
        for (int i=0;i<static_cast<int>(alignmentButtons.size());++i) {
            alignmentButtons[i]=Control(L"BUTTON",alignLabels[i],BS_OWNERDRAW,AlignCenterId+i,smallFont);
            Tip(alignmentButtons[i],alignTips[i]);
        }
        const std::wstring* authorValues[]{&output.author.name,&output.author.email,&output.author.phone,
            &output.author.region,&output.author.website,&output.author.productLink,&output.author.description,&output.author.keywords};
        for (std::size_t i=0;i<authorFields.size();++i) {
            authorFields[i]=Control(L"EDIT",authorValues[i]->c_str(),ES_AUTOHSCROLL|WS_BORDER,AuthorFieldIds[i],normal);
            SendMessageW(authorFields[i],EM_SETLIMITTEXT,i>=4 ? 245 : i==1 ? 100 : 64,0);
        }
        addAuthorLogo=Control(L"BUTTON",desktop::Tr(L"Escolher logo"),BS_OWNERDRAW,AuthorLogoId,smallFont);
        clearAuthorLogo=Control(L"BUTTON",desktop::Tr(L"Remover logo"),BS_OWNERDRAW,ClearLogoId,smallFont);
        clearMetadata=Control(L"BUTTON",desktop::Tr(L"Limpar metadata"),BS_OWNERDRAW,ClearMetadataId,smallFont);
        Tip(panelTabs[2],L"Assistente de modelo e cena");
        constexpr const wchar_t* pivotLabels[]{L"Pivô X",L"Pivô Y",L"Pivô Z"};
        for (int i=0;i<3;++i) {
            pivotSliders[i]=Control(TRACKBAR_CLASSW,pivotLabels[i],TBS_NOTICKS,PivotSliderId+i,smallFont);
            SendMessageW(pivotSliders[i],TBM_SETRANGEMIN,FALSE,-500);
            SendMessageW(pivotSliders[i],TBM_SETRANGEMAX,TRUE,1500);
            Tip(pivotSliders[i],pivotLabels[i]);
        }
        SyncPivotSliders();
        Tip(panelTabs[5],desktop::Tr(L"Metadata do objeto"));
        Tip(panelTabs[3],L"Alinhamento do pivô e origem de exportação");
        Tip(panelTabs[4],L"Texturas, UV e geometria");
        mappingViewport=ClipEditor(nullptr);
        mappingMaterialButton=Control(L"BUTTON",desktop::Tr(L"Escolher material"),BS_OWNERDRAW,MappingMaterialId,smallFont);
        const auto pickerLabel=desktop::Tr(L"Selecionar material na viewport");
        mappingPicker=Control(L"BUTTON",pickerLabel,BS_OWNERDRAW,MappingPickerId,smallFont);
        Tip(mappingPicker,pickerLabel);
        mappingScope=Control(L"BUTTON",desktop::Tr(L"Todas as peças do mesmo material"),BS_AUTOCHECKBOX,MappingScopeId,smallFont);
        SendMessageW(mappingScope,BM_SETCHECK,BST_CHECKED,0);
        mappingEdit=Control(L"BUTTON",desktop::Tr(L"Editar mapeamento"),BS_OWNERDRAW,MappingEditId,bold);
        Tip(mappingMaterialButton,L"Ver os materiais e a quantidade de peças");
        SyncMappingMaterial();
        inspectorScroll = Control(L"SCROLLBAR",desktop::Tr(L"Rolagem do painel de opções"),SBS_VERT,465,smallFont,false);
        Tip(apply,L"Abrir opções de exportação");
        Tip(crop,L"Selecionar uma região do modelo");
        Tip(reset,L"Restaurar o enquadramento");
        Tip(snapMoveButton,L"Escolher um encaixe para mover ou alinhar");
        Tip(transformMenu,L"Transformar · mover, girar ou alinhar");
        Tip(editPlan,L"Editar o símbolo 2D selecionado");
        Tip(fitSymbol,L"Enquadrar o desenho 2D");
        Tip(exportDxf,L"Exportar as quatro vistas e, opcionalmente, o modelo 3D em DXF");
        Tip(restoreTextures,L"Restaurar as texturas e os ajustes UV");
        if (textureFolder)
            Tip(textureFolder,L"Procurar as texturas em uma pasta");
        if (nextGroup)
            Tip(nextGroup,L"Avançar na fila de modelos");
    }

    void Layout(bool scrolling = false)
    {
        SetButtonHover(nullptr);
        RECT r{};
        GetClientRect(hwnd, &r);
        width = r.right;
        height = r.bottom;
        const int rightWidth = std::clamp(width * 32 / 100, 258, 345);
        const int left = 22, right = width - 31;
        rightPanel = right - rightWidth;
        const int split = rightPanel - 21, body = std::max(0, height - Footer);
        if (empty) {
            const auto cardLeft=std::max(30,width/2-350);
            const auto cardWidth=width-2*cardLeft;
            const auto buttonWidth=std::min(175,(cardWidth-84)/3);
            MoveWindow(import, cardLeft+31, height/2 + 43, buttonWidth, 45, TRUE);
            MoveWindow(batch, cardLeft+42+buttonWidth, height/2 + 43, buttonWidth, 45, TRUE);
            if (openProject) MoveWindow(openProject,cardLeft+53+2*buttonWidth,height/2+43,buttonWidth,45,TRUE);
            MoveWindow(optionsButton,22,1,OptionsWidth,MenuHeight-3,TRUE);
            MoveWindow(donate,width-cardLeft-24-DonateWidth,height/2-111,DonateWidth,34,TRUE);
            MoveWindow(updateNotice,cardLeft,height-44,166,31,TRUE);
            ShowWindow(updateNotice,availableUpdate ? SW_SHOWNA : SW_HIDE);
            MoveWindow(cancel, right - 96, height - 44, 96, 31, TRUE);
            MoveWindow(themeButton,right-34,MenuHeight+12,34,34,TRUE);
            return;
        }
        previewBottom = focus3D && !enlarged ? body-73 :
            std::clamp(148+MenuHeight+(body-148-MenuHeight)*56/100,226+MenuHeight,
                std::max(226+MenuHeight,body-(editing ? 220 : 186)));
        planTop = previewBottom + 110;
        planBottom = body - (editing ? 56 : 14);
        const int photoTop=ModelPhotoY;
        sidebarShift = SizePanel() ? SidebarTop - DimensionsY + 13 + TransformActionsHeight : SidebarTop - 88 + 10;
        if (inspectorTab==7 && !StudioVisible() && !transform && !cropOpen) inspectorTab=0;
        if (ModelPanel()) RefreshLibraryNames();
        if (AssistantPanel()) SetWindowTextW(adviceMesh,(L"Usar "+Number(SuggestedActions().reduction)+L"%").c_str());
        const int content = sidebarShift + (transform ? 464 : cropOpen ? 476 :
            SizePanel() ? DimensionsY+385 : MappingPanel() ? MappingContentY() :
            AssistantPanel() ? OllamaY()+OllamaBodyHeight()+206 :
            AuthorPanel() ? AuthorY+(output.protection ? 769 : 735) : AlignmentPanel() ? 525 : TwinmotionPanel() ? (MaterialsPanel() ? 490 : 300) : StudioPanel() ? (studioPanes[ClayTarget()].panorama ? 635 : 419) : ModelPhotoY+104);
        const int sidebarBottom=std::max(SidebarTop,body-12);
        SCROLLINFO info{sizeof(SCROLLINFO), SIF_RANGE | SIF_PAGE | SIF_POS};
        info.nMax = content - SidebarTop - 1;
        info.nPage = sidebarBottom-SidebarTop;
        scroll = std::clamp(scroll,0,std::max(0,content-sidebarBottom));
        info.nPos = scroll;
        const bool overflow = !enlarged && content>sidebarBottom;
        if (overflow) {
            SetScrollInfo(inspectorScroll,SB_CTL,&info,FALSE);
            if (!scrolling)
                SetWindowPos(inspectorScroll,nullptr,width-18,SidebarTop,13,std::max(1,sidebarBottom-SidebarTop),
                    SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOREDRAW|SWP_NOCOPYBITS);
        }
        if (((GetWindowLongPtrW(inspectorScroll,GWL_STYLE)&WS_VISIBLE)!=0) != overflow)
            SetWindowPos(inspectorScroll,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|
                SWP_NOREDRAW|(overflow ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
        struct Placement {
            HWND control;
            int x,y,w,h;
            bool visible;
            std::optional<std::array<int,3>> clip;
        };
        std::vector<Placement> placements;
        if (!enlarged) placements.reserve(scrolling ? 48 : 100);
        auto place = [&](HWND control, int x, int y, int w, int h, int listHeight = 0, bool shown = true,
                bool scrolls = true) {
            if (!control || (scrolling && !scrolls))
                return;
            if (scrolls)
                y += sidebarShift - scroll;
            const int ymin=std::max(0,(scrolls ? SidebarTop : 0)-y),ymax=std::min(h,(scrolls ? sidebarBottom : body)-y);
            const bool visible = shown && ymax > ymin;
            const bool wasVisible=(GetWindowLongPtrW(control,GWL_STYLE)&WS_VISIBLE)!=0;
            const bool wasFocused = GetFocus() == control;
            const int controlHeight=listHeight ? listHeight : h;
            if (!enlarged) {
                if (visible || wasVisible)
                    placements.push_back({control,x,y,std::max(1,w),controlHeight,visible,std::array{h,ymin,ymax}});
                return;
            }
            MoveWindow(control,x,y,std::max(1,w),controlHeight,TRUE);
            const auto region=visible ? ControlRegion(std::max(1,w),h,ymin,ymax) : nullptr;
            SetWindowRgn(control, region, FALSE);
            if (visible!=wasVisible)
                ShowWindow(control,visible ? SW_SHOWNA : SW_HIDE);
            if (!visible && wasFocused)
                SetFocus(hwnd);
        };
        const auto placeEditor=[&](HWND viewport,HWND editor,int x,int y,int w,int h,bool shown=true) {
            y+=sidebarShift-scroll;
            const int top=std::max(SidebarTop,y),bottom=std::min(sidebarBottom,y+h);
            if (!viewport || !editor) return;
            const bool visible=shown && top<bottom;
            if (visible || (GetWindowLongPtrW(viewport,GWL_STYLE)&WS_VISIBLE))
                placements.push_back({viewport,x,top,w,std::max(0,bottom-top),visible,std::nullopt});
            if (visible)
                SetWindowPos(editor,nullptr,0,y-top,w,h,
                    SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOREDRAW|SWP_NOCOPYBITS);
        };
        if (enlarged) {
            for (HWND child = GetWindow(hwnd, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
                if (child != editPlan && child != fitSymbol && child != deletePlan && child != undo &&
                    child != snap2DButton && child != restorePlan && child != exportDxf && child != selectionTool && child != lineTool &&
                    child != orthoTool && child != toolLabel && child != textFill &&
                    child != axonAxes && child != axonCircle && child != axonSettings &&
                    child != annotationSize && child != applyAnnotationSize && child != textInput && child != textStyle &&
                    std::find(drawingTools.begin(), drawingTools.end(), child) == drawingTools.end())
                    ShowWindow(child, SW_HIDE);
            }
            const bool writing = drawingTool == TextId;
            planView = {left, writing ? 174 : 137, right, body};
            view = {};
            place(editPlan, right - 149, 25, 149, 34, 0, true, false);
            place(exportDxf, right - 281, 25, 120, 34, 0, true, false);
            place(fitSymbol, right - 413, 25, 120, 34, 0, true, false);
            place(selectionTool,left,96,55,31,0,true,false);
            place(lineTool,left+61,96,55,31,0,true,false);
            int toolLeft = left+126;
            for (std::size_t i=0; i<drawingTools.size(); ++i) {
                const int toolWidth=ToolOrder[i]==HatchId ? 53 : 38;
                place(drawingTools[i],toolLeft,96,toolWidth,31,0,true,false);
                toolLeft += toolWidth+4;
            }
            place(orthoTool,toolLeft+5,96,65,31,0,true,false);
            place(snap2DButton,toolLeft+76,96,68,31,0,true,false);
            const bool axon=symbol==AxonSymbol;
            place(axonAxes,toolLeft+151,96,39,31,0,axon,false);
            place(axonCircle,toolLeft+195,96,39,31,0,axon,false);
            place(axonSettings,toolLeft+239,96,39,31,0,axon,false);
            const int labelLeft=toolLeft+(axon ? 284 : 153);
            place(toolLabel,labelLeft,96,right-labelLeft,31,0,true,false);
            const bool resizingText = drawingTool == PointerId && SelectedAnnotation().has_value();
            place(annotationSize,right-158,63,76,26,0,resizingText,false);
            place(applyAnnotationSize,right-74,63,74,26,0,resizingText,false);
            const int textWidth = std::min(370,right-left-300);
            place(textInput,left,136,textWidth,28,0,writing,false);
            place(textStyle,left+textWidth+8,136,130,28,0,writing,false);
            place(textFill,writing ? left+textWidth+150 : right-455,writing ? 136 : 63,147,27,
                0,writing || resizingText,false);
            for (const auto& [button, x, w] : {std::tuple<HWND, int, int>{deletePlan, left, 134},
                    {undo, left + 147, 108}, {restorePlan, left + 268, 116}}) {
                MoveWindow(button, x, height - 44, w, 31, TRUE);
                ShowWindow(button, SW_SHOW);
            }
            return;
        }
        ShowWindow(fitSymbol, SW_HIDE);
        ShowWindow(snap2DButton,SW_HIDE);
        ShowWindow(selectionTool,SW_HIDE);
        ShowWindow(lineTool,SW_HIDE);
        ShowWindow(toolLabel,SW_HIDE);
        ShowWindow(axonAxes,SW_HIDE);
        ShowWindow(axonCircle,SW_HIDE);
        ShowWindow(axonSettings,SW_HIDE);
        ShowWindow(textFill,SW_HIDE);
        ShowWindow(orthoTool,SW_HIDE);
        ShowWindow(annotationSize,SW_HIDE);
        ShowWindow(applyAnnotationSize,SW_HIDE);
        ShowWindow(textInput, SW_HIDE);
        ShowWindow(textStyle, SW_HIDE);
        for (const auto button : drawingTools)
            ShowWindow(button, SW_HIDE);
        view = {left, 149+MenuHeight, split, previewBottom};
        planView = focus3D ? RECT{} : RECT{left, planTop, split, planBottom};
        const int photoY = photoTop + sidebarShift - scroll;
        photo = ModelPanel() ? RECT{rightPanel, photoY, rightPanel + 54, photoY + 54} : RECT{};
        for (int i=0; i<3; ++i) {
            const int tabWidth=(rightWidth-12)/3;
            place(panelTabs[i], rightPanel+i*(tabWidth+6), 94+MenuHeight, tabWidth, 30, 0, !transform && !cropOpen, false);
        }
        const int tabHalf=(rightWidth-6)/2;
        const int secondaryWidth=rightWidth-12;
        const int assistantWidth=secondaryWidth*34/100,creditsWidth=secondaryWidth*30/100;
        place(panelTabs[3],rightPanel,129+MenuHeight,assistantWidth,29,0,!transform && !cropOpen,false);
        place(panelTabs[4],rightPanel+assistantWidth+6,129+MenuHeight,creditsWidth,29,0,!transform && !cropOpen,false);
        place(panelTabs[5],rightPanel+assistantWidth+creditsWidth+12,129+MenuHeight,
            secondaryWidth-assistantWidth-creditsWidth,29,0,!transform && !cropOpen,false);
        place(panelTabs[6],rightPanel,164+MenuHeight,StudioVisible() ? tabHalf : rightWidth,28,0,!transform && !cropOpen,false);
        place(studioTab,rightPanel+tabHalf+6,164+MenuHeight,tabHalf,28,0,StudioVisible(),false);
        if (StudioPanel()) {
            const auto& settings=studioPanes[ClayTarget()];
            SendMessageW(studioRotate,TBM_SETPOS,TRUE,settings.degrees);
            SendMessageW(studioStrength,TBM_SETPOS,TRUE,settings.strength);
            SendMessageW(studioBackdrop,BM_SETCHECK,settings.backdrop ? BST_CHECKED : BST_UNCHECKED,0);
            SendMessageW(studioExposure,TBM_SETPOS,TRUE,settings.exposure+40);
            SendMessageW(studioPanorama,BM_SETCHECK,settings.panorama ? BST_CHECKED : BST_UNCHECKED,0);
            SendMessageW(studioOpacity,TBM_SETPOS,TRUE,settings.opacity);
            SendMessageW(studioBlur,TBM_SETPOS,TRUE,settings.blur);
            SendMessageW(studioFov,TBM_SETPOS,TRUE,settings.fov);
            SendMessageW(studioPanoramaExposure,TBM_SETPOS,TRUE,settings.panoramaExposure+40);
        }
        place(studioHdr,rightPanel,135,tabHalf,28,0,StudioPanel());
        place(studioOpenHdr,rightPanel+tabHalf+6,135,tabHalf,28,0,StudioPanel());
        place(studioRotate,rightPanel,191,rightWidth,28,0,StudioPanel());
        place(studioStrength,rightPanel,243,rightWidth,28,0,StudioPanel());
        place(studioExposure,rightPanel,295,rightWidth,28,0,StudioPanel());
        const bool panSettings=StudioPanel() && studioPanes[ClayTarget()].panorama &&
            studioPanes[ClayTarget()].environment;
        const bool hdrLoaded=StudioPanel() && studioPanes[ClayTarget()].environment;
        place(studioPanorama,rightPanel,333,rightWidth,27,0,hdrLoaded);
        place(studioBackdrop,rightPanel,hdrLoaded ? 366 : 333,rightWidth,27,0,StudioPanel() && !panSettings);
        place(studioOpacity,rightPanel,423,rightWidth,27,0,panSettings);
        place(studioBlur,rightPanel,477,rightWidth,27,0,panSettings);
        place(studioFov,rightPanel,531,rightWidth,27,0,panSettings);
        place(studioPanoramaExposure,rightPanel,585,rightWidth,27,0,panSettings);
        const bool materials=MaterialsPanel(), twinOptions=TwinmotionPanel() && !materials;
        if (!MaterialPickerActive() && materialPicker!=MaterialPicker::None)
            SetMaterialPicker(MaterialPicker::None);
        place(twinMesh,rightPanel,159,(rightWidth-8)/2,28,0,twinOptions);
        place(twinSides,rightPanel+(rightWidth+8)/2,159,(rightWidth-8)/2,28,0,twinOptions);
        place(twinPackage,rightPanel,195,rightWidth,28,0,twinOptions);
        place(pbrPanelButton,rightPanel,materials ? 88 : 231,materials ? 114 : rightWidth,28,0,TwinmotionPanel());
        if (materials) RefreshPbrSlots();
        place(twinMaterial,rightPanel,122,rightWidth-39,28,0,materials);
        place(pbrPicker,rightPanel+rightWidth-32,122,32,28,0,materials);
        for (int channel=0;channel<4;++channel)
            place(pbrSlots[channel],rightPanel+(rightWidth+8)/2,290+30*channel,(rightWidth-8)/2,26,0,materials);
        place(pbrRough,rightPanel,416,(rightWidth-8)/2,27,0,materials);
        place(pbrNormal,rightPanel+(rightWidth+8)/2,416,(rightWidth-8)/2,27,0,materials);

        place(themeButton,right-36,18+MenuHeight,36,36,0,true,false);
        place(import,right-194,18+MenuHeight,148,36,0,true,false);
        place(batch,right-356,18+MenuHeight,154,36,0,true,false);
        place(openProject,right-493,18+MenuHeight,129,36,0,!transform && !cropOpen,false);
        place(focusView,split-126,109+MenuHeight,126,29,0,!cropOpen && !transform,false);
        ShowWindow(antiAlias,SW_HIDE);
        place(environment,split-165,109+MenuHeight,32,29,0,true,false);
        const int textureButtonWidth=(rightWidth-8)/2;
        place(mappingMaterialButton,rightPanel,MappingY+29,rightWidth-39,30,0,MappingPanel());
        place(mappingPicker,rightPanel+rightWidth-32,MappingY+29,32,30,0,MappingPanel() && !uvDraft);
        place(mappingScope,rightPanel,MappingY+64,rightWidth,24,0,MappingPanel());
        place(mappingEdit,rightPanel,MappingY+92,rightWidth,29,0,MappingPanel() && !uvDraft);
        place(textureFolder,rightPanel,MappingToolsY()+30,textureButtonWidth,30,0,MappingPanel());
        place(restoreTextures,rightPanel+textureButtonWidth+8,MappingToolsY()+30,textureButtonWidth,30,0,MappingPanel());
        place(exportTextures,right-111,MappingToolsY(),111,27,0,MappingPanel() && !uvDraft);
        for (int i = 0; i < 5; ++i) {
            place(cameras[i],left+i*40,109+MenuHeight,35,29,0,true,false);
        }
        const bool showTransform=!cropOpen && !transform;
        const bool narrowToolbar=split-left<635;
        const int transformWidth=narrowToolbar ? 31 : 128;
        const int resetWidth=narrowToolbar ? 31 : 137;
        const int resetLeft=split-resetWidth;
        const int qualityLeft=resetLeft-92;
        const int renderingLeft=qualityLeft-116;
        const int controlsLeft=resetLeft;
        place(combo,left,previewBottom+9,std::clamp(controlsLeft-left-8,48,255),23,0,true,false);
        for (int pane=0;pane<2;++pane) {
            const int x=pane ? (view.left+view.right)/2 : view.left;
            const bool compact=Compact3DTools();
            const int rows=Tool3DCount+(materials ? 1 : 0);
            const int step=std::clamp((view.bottom-view.top-24)/rows,16L,26L);
            const int top=view.top+(compact ? 4 : 23);
            const bool show=!cropOpen && !transform && (!pane || Split3D());
            for (int i=0;i<Tool3DCount;++i) {
                const int row=compact ? (i==0 ? 0 : 1) : i;
                place(tools3D[pane][i],x+5,top+row*(compact ? 21 : step),
                    24,compact ? 19 : step-2,0,show && (!compact || i==0 || i==3),false);
            }
            place(pbrViewportPickers[pane],x+5,top+(compact ? 42 : Tool3DCount*step),
                24,compact ? 19 : step-2,0,show && materials,false);
            EnableWindow(pbrViewportPickers[pane],!model.colors.empty());
        }
        place(rendering, renderingLeft, previewBottom + 8, 109, 26, 0, false, false);
        place(quality, qualityLeft, previewBottom + 8, 85, 26, 0, false, false);
        place(reset, resetLeft, previewBottom + 8, resetWidth, 26, 0, true, false);
        place(transformMenu,controlsLeft,previewBottom+8,transformWidth,26,0,false,false);
        constexpr int widths[]{39,39,39};
        viewModesBand={left,previewBottom+36,left+209,previewBottom+68};
        int modeX=left+77;
        for (int i=0;i<3;++i) {
            place(viewButtons[i],modeX,previewBottom+39,widths[i],25,0,!cropOpen && !transform,false);
            modeX+=widths[i]+4;
        }
        place(editPlan, split-263, planTop-38, 137, 30, 0, !focus3D, false);
        place(exportDxf, split-116, planTop-38, 116, 30, 0, !focus3D, false);
        for (int i = 0; i < 4; ++i) {
            const auto pane = SymbolPane(static_cast<Symbol>(i));
            place(enlarge[i], pane.right - 30, pane.top + 4, 24, 22, 0, !focus3D, false);
            place(fitDrawing[i],pane.right-56,pane.top+4,23,22,0,!focus3D,false);
        }
        place(deletePlan, left, planBottom + 5, 126, 27, 0, editing && !focus3D, false);
        place(undo, left + 134, planBottom + 5, 100, 27, 0, editing && !focus3D, false);
        place(restorePlan, left + 242, planBottom + 5, 114, 27, 0, editing && !focus3D, false);
        place(detailSlider, rightPanel, 142, rightWidth, 30, 0, ModelPanel() || cropOpen);
        place(reduceMarked,rightPanel,196,rightWidth,23,0,ModelPanel() && !marked.empty());
        for (int i = 0; i < 2; ++i)
            place(modes[i], rightPanel, ModeY + i * 41, rightWidth, 36, 0, ModelPanel());
        place(aiStyle,rightPanel,ModeY+82,rightWidth,36,0,ModelPanel());
        place(edit, rightPanel, NameY, rightWidth, 26, 0, ModelPanel());
        const bool rotating=transform && transform->mode==TransformMode::Rotate;
        const bool moving=transform && transform->mode==TransformMode::Move;
        const auto halfWidth=(rightWidth-6)/2;
        place(transformWhole,rightPanel,153,halfWidth,28,0,transform.has_value());
        place(transformPiece,rightPanel+halfWidth+6,153,rightWidth-halfWidth-6,28,0,transform.has_value());
        const int axisStart=rotating ? 1 : 0;
        for (int i=0;i<4;++i) {
            const auto n=4-axisStart;
            const auto a=std::max(0,i-axisStart);
            place(axisButtons[i],rightPanel+a*rightWidth/n,209,rightWidth/n-5,27,0,transform && i>=axisStart);
        }
        for (int i=0;i<3;++i)
            place(pivotButtons[i],rightPanel+i*rightWidth/3,260,rightWidth/3-5,28,0,rotating);
        place(snapMoveButton,rightPanel,234,124,29,0,transform && !rotating && !transform->copy);
        place(angleSlider,rightPanel,319,rightWidth-76,30,0,rotating);
        place(transformAngle,right-68,320,68,26,0,rotating);
        for (int i=0;i<3;++i)
            place(offsetSliders[i],rightPanel+29,297+39*i,rightWidth-122,29,0,moving);
        const int actionY=moving ? 422 : 382;
        place(transformApply,right-152,actionY,152,31,0,transform.has_value());
        place(transformCancel,rightPanel,actionY,110,31,0,transform.has_value());
        const int cropWidth = appliedRegion ? 236 : 194;
        place(crop,split-cropWidth,77+MenuHeight,cropWidth,29,0,true,false);
        place(orbit,split-cropWidth-133,77+MenuHeight,125,29,0,!cropOpen && !transform,false);
        place(unit,rightPanel,DimensionsY+305,rightWidth,28,0,SizePanel());
        for (int i=0;i<3;++i) {
            const auto cell=(rightWidth-12)/3;
            place(transformActions[i],rightPanel+i*(cell+6),DimensionsY-88,cell,27,0,SizePanel());
        }
        for (int i=3;i<5;++i)
            place(transformActions[i],rightPanel+(i-3)*(tabHalf+6),DimensionsY-51,tabHalf,28,0,SizePanel());
        if (SizePanel()) SetTransformActionsEnabled(Ready());
        place(measureUnit,right-67,DimensionsY+53,67,26,0,SizePanel());
        for (int i = 0; i < 3; ++i) {
            const int col = (rightWidth - 16) / 3;
            place(dimensions[i],rightPanel+i*(col+8),DimensionsY+103,col,28,0,SizePanel());
        }
        place(proportions,rightPanel,DimensionsY+140,rightWidth,24,0,SizePanel());
        place(factorEdit,right-142,DimensionsY+194,65,26,0,SizePanel());
        place(applyFactor,right-66,DimensionsY+194,66,27,0,SizePanel());
        place(scalePresets,rightPanel,DimensionsY+232,tabHalf,29,0,SizePanel());
        place(resetSize,rightPanel+tabHalf+6,DimensionsY+232,tabHalf,29,0,SizePanel());
        place(adviceGeometry,rightPanel,AssistantY+109,rightWidth-40,28,0,AssistantPanel());
        place(undoAdviceSymbol,rightPanel+rightWidth-34,AssistantY+109,34,28,0,AssistantPanel());
        place(adviceMesh,rightPanel,AssistantY+164,tabHalf,27,0,AssistantPanel());
        place(adviceName,rightPanel,NameY+51,rightWidth,26,0,ModelPanel());
        for (int i=0;i<2;++i) place(alternateNames[i],rightPanel,NameY+82+i*30,rightWidth,26,0,ModelPanel());
        const int referenceAxisWidth=std::min(123,rightWidth/2-8);
        place(referenceAxis,rightPanel,AssistantY+250,referenceAxisWidth,29,0,AssistantPanel() && imported);
        place(referenceMeasure,rightPanel+referenceAxisWidth+13,AssistantY+255,rightWidth-referenceAxisWidth-84,20,
            0,AssistantPanel() && imported);
        place(referenceUnit,right-58,AssistantY+250,58,29,0,AssistantPanel() && imported);
        place(applyReference,rightPanel,AssistantY+284,tabHalf,26,0,AssistantPanel() && imported);
        place(adviceScale,rightPanel+tabHalf+6,AssistantY+284,tabHalf,26,0,AssistantPanel() && imported);
        place(undoScale,rightPanel,AssistantY+316,tabHalf,26,0,AssistantPanel() && imported);
        place(resetReferenceScale,rightPanel+tabHalf+6,AssistantY+316,tabHalf,26,0,AssistantPanel() && imported);
        place(sceneSelect,rightPanel,AssistantY+403,rightWidth,27,215,AssistantPanel() && output.sceneObjects>1);
        const int alignHalf=tabHalf+6, heightButton=(rightWidth-12)/3;
        place(alignmentButtons[0],rightPanel,144,tabHalf,30,0,AlignmentPanel());
        place(alignmentButtons[2],rightPanel+alignHalf,144,tabHalf,30,0,AlignmentPanel());
        place(alignmentButtons[3],rightPanel,181,tabHalf,30,0,AlignmentPanel());
        place(alignmentButtons[7],rightPanel+alignHalf,181,tabHalf,30,0,AlignmentPanel());
        place(alignmentButtons[1],rightPanel,251,heightButton,28,0,AlignmentPanel());
        place(alignmentButtons[5],rightPanel+heightButton+6,251,heightButton,28,0,AlignmentPanel());
        place(alignmentButtons[6],rightPanel+2*(heightButton+6),251,heightButton,28,0,AlignmentPanel());
        for (int i=0;i<3;++i)
            place(pivotSliders[i],rightPanel+22,321+34*i,rightWidth-106,27,0,AlignmentPanel());
        place(alignmentButtons[4],rightPanel,435,rightWidth,29,0,AlignmentPanel());
        const int ollamaY=OllamaY();
        const bool showOllama=AssistantPanel() && ollamaOpen;
        const bool showEngine=showOllama && engineExpanded;
        const int engineHeight=showEngine ? 146 : 0;
        place(ollamaTray,rightPanel,ollamaY,rightWidth,32,0,AssistantPanel());
        place(localModel,rightPanel,ollamaY+60,rightWidth,27,160,showOllama);
        place(engineSettings,rightPanel,ollamaY+93,rightWidth,27,0,showOllama);
        place(downloadModel,rightPanel,ollamaY+161,tabHalf,27,0,showEngine);
        place(openOllama,rightPanel+tabHalf+6,ollamaY+161,tabHalf,27,0,showEngine);
        place(modelFolder,rightPanel,ollamaY+196,tabHalf,26,0,showEngine);
        place(checkModel,rightPanel+tabHalf+6,ollamaY+196,tabHalf,26,0,showEngine);
        place(vision,rightPanel,ollamaY+125+engineHeight,rightWidth,24,0,showOllama);
        placeEditor(promptViewport,promptField,rightPanel,ollamaY+171+engineHeight,rightWidth,47,showOllama);
        place(runAdvice,rightPanel,ollamaY+224+engineHeight,rightWidth,28,0,showOllama);
        placeEditor(adviceViewport,adviceText,rightPanel,ollamaY+52+OllamaBodyHeight(),rightWidth,142,AssistantPanel());
        placeEditor(mappingViewport,uvPanelWindow,rightPanel,MappingEditorY,rightWidth,MappingEditorHeight,MappingPanel());
        for (int i=0;i<static_cast<int>(authorFields.size());++i)
            place(authorFields[i],rightPanel,AuthorY+71+56*i,rightWidth,28,0,AuthorPanel());
        place(addAuthorLogo,rightPanel,AuthorY+522,tabHalf,30,0,AuthorPanel());
        place(protectExport,rightPanel,AuthorY+694,rightWidth,27,0,AuthorPanel());
        SendMessageW(protectExport,BM_SETCHECK,output.protection ? BST_CHECKED : BST_UNCHECKED,0);
        place(clearMetadata,rightPanel,AuthorY+652,rightWidth,28,0,AuthorPanel());
        place(clearAuthorLogo,rightPanel+tabHalf+6,AuthorY+522,tabHalf,30,0,
            AuthorPanel() && !output.author.logo.png.empty());
        for (int i = 0; i < 6; ++i) {
            const int sw = (rightWidth - 10) / 2;
            place(sliders[i], rightPanel + (i % 2) * (sw + 10), CropTrackY + (i / 2) * 42, sw, 25, 0, cropOpen);
        }
        place(applyCrop, rightPanel, 408, rightWidth, 27, 0, cropOpen);
        place(resetCrop, rightPanel, 441, rightWidth, 27, 0, cropOpen);
        const int addWidth=(rightWidth-72)/2;
        place(cleanButton,rightPanel,MappingToolsY()+110,rightWidth,28,0,MappingPanel());
        place(chooseReference,rightPanel+64,photoTop+25,addWidth,27,0,ModelPanel());
        place(captureReference,rightPanel+72+addWidth,photoTop+25,addWidth,27,0,ModelPanel());
        place(removeReference,rightPanel+64,photoTop+57,addWidth,26,0,ModelPanel() && !reference.png.empty());
        place(saveReference,rightPanel+72+addWidth,photoTop+57,addWidth,26,0,ModelPanel() && !reference.png.empty());
        if (!scrolling) {
            int footerRight=right;
            for (const auto& [button,w]:{std::pair<HWND,int>{cancel,100},{apply,125},{saveProject,166},{nextGroup,151}}) {
                if (!button) continue;
                placements.push_back({button,footerRight-w,height-45,w,32,true,std::nullopt});
                footerRight-=w+10;
            }
            placements.push_back({updateNotice,235,height-43,166,29,
                availableUpdate.has_value() && footerRight>=403,std::nullopt});
            placements.push_back({optionsButton,left,1,OptionsWidth,MenuHeight-3,true,std::nullopt});
            const bool header=width>=DonateHeaderMinWidth;
            const int donateX=header ? (320+right-493-DonateWidth)/2 : left;
            placements.push_back({donate,donateX,header ? 18+MenuHeight : height-43,DonateWidth,header ? 36 : 29,true,std::nullopt});
        }
        if (!placements.empty()) {
            const auto focus=GetFocus();
            for (const auto& item:placements) {
                if (!item.visible && focus && (focus==item.control || IsChild(item.control,focus))) {
                    SetFocus(hwnd);
                    break;
                }
            }
            const auto flags=[](bool visible) {
                return SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOREDRAW|SWP_NOCOPYBITS|
                    (visible ? SWP_SHOWWINDOW : SWP_HIDEWINDOW);
            };
            auto group=BeginDeferWindowPos(static_cast<int>(placements.size()));
            for (const auto& item:placements) {
                if (group)
                    group=DeferWindowPos(group,item.control,nullptr,item.x,item.y,item.w,item.h,flags(item.visible));
            }
            if (!group || !EndDeferWindowPos(group))
                for (const auto& item:placements)
                    SetWindowPos(item.control,nullptr,item.x,item.y,item.w,item.h,flags(item.visible));
            for (const auto& item:placements) {
                if (item.clip && item.visible) {
                    const auto [fullHeight,top,bottom]=*item.clip;
                    SetWindowRgn(item.control,ControlRegion(item.w,fullHeight,top,bottom),FALSE);
                }
            }
        }
        if (!scrolling) {
            image.reset();
            RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME|RDW_ALLCHILDREN);
        }
    }

    bool MeshReady() const { return preview.revision!=0 && preview.revision==requested.load(); }
    bool Ready() const { return preview.plans && MeshReady(); }

    void ChangePreviewMode(PreviewMode next)
    {
        if (next!=previewMode || (next!=PreviewMode::Cpu && !gpuFrame)) {
            InvalidateUvScene();
            hardwarePreview.Reset();
            gpuFrame=false;
            uvSplitFrame=false;
        }
        lastPreviewMode=previewMode=next;
        Redraw();
    }

    void StartNavigationMesh()
    {
        if (preview.revision!=requested.load() || original<100'000 || preview.faces<24'000 || navigationWorker.valid() ||
                navigation.revision==preview.revision) return;
        const auto reduction=std::clamp(100-static_cast<int>(1400000/preview.faces),25,static_cast<int>(Detail::Maximum));
        navigationWorker=std::async(std::launch::async,[this,revision=preview.revision,mesh=preview.mesh,
                reduction,format=model.sourceFormat]() mutable {
            for (auto& piece:mesh) {
                if (requested.load()!=revision) return NavigationMesh{};
                piece=Simplify(piece,static_cast<Detail>(reduction),format);
            }
            const auto faces=Count(mesh);
            return NavigationMesh{revision,std::move(mesh),faces};
        });
        SetTimer(hwnd,NavigationTimer,80,nullptr);
    }

    void FinishNavigationMesh()
    {
        if (!navigationWorker.valid() || navigationWorker.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
            return;
        KillTimer(hwnd,NavigationTimer);
        auto result=navigationWorker.get();
        if (result.revision && result.revision==preview.revision && result.revision==requested.load())
            navigation=std::move(result);
        else
            StartNavigationMesh();
    }

    void SchedulePreview()
    {
        ++requested;
        savedCurrent=false;
        SetTransformActionsEnabled(false);
        for (const auto button : {apply, exportDxf, editPlan})
            EnableWindow(button, FALSE);
        for (const auto button : enlarge)
            EnableWindow(button, FALSE);
        SetTimer(hwnd, PreviewTimer, 45, nullptr);
        Redraw(false);
    }

    void UpdatePreview()
    {
        if (symbolWorker.valid() && symbolWorker.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            auto result=symbolWorker.get();
            if (result.revision==requested.load() && result.revision==preview.revision && result.plans) {
                preview.plans=result.plans;
                symbolCache[SymbolVariant()]=result.plans;
                if (result.axonVersion==axonVersion) {
                    axonLines=std::move(result.axon);
                    axonFactors=result.scale;
                    axonRevision=result.revision;
                }
                KillTimer(hwnd, PreviewTimer);
                for (const auto button : {apply, exportDxf, editPlan})
                    EnableWindow(button,button!=apply || !uvDraft);
                for (const auto button : enlarge)
                    EnableWindow(button,TRUE);
                SetTransformActionsEnabled(true);
                Redraw(false);
                return;
            }
        }
        if (worker.valid()) {
            if (worker.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
                return;
            auto result=worker.get();
            if (result.revision==requested.load()) {
                preview=std::move(result);
                navigation={};
                if (mappingEdit) EnableWindow(mappingEdit,mappingPiece>=0 && MeshReady());
                Redraw();
                StartNavigationMesh();
            }
        }
        if (preview.revision && preview.revision==requested.load()) {
            if (symbolWorker.valid()) return;
            symbolWorker=std::async(std::launch::async,
                [this,revision=preview.revision,version=axonVersion,scale=Factors(),az=axonAzimuth,el=axonElevation,
                mesh=Source(),optimized=preview.mesh,outline=silhouette,refined=refinedSymbols,
                drawings=symbolCache[SymbolVariant()]]() mutable -> BackgroundSymbols {
                    if (!drawings) {
                        auto generated=std::make_shared<SymbolPreview>();
                        const auto generate=[&](int i) {
                            if (requested.load()==revision)
                                generated->lines[i]=MakeSymbol(mesh,outline,static_cast<Symbol>(i),&generated->fills[i],refined);
                        };
                        const auto processors=std::thread::hardware_concurrency();
                        if (Count(mesh)>=100'000 && processors>=4) {
                            auto front=std::async(std::launch::async|std::launch::deferred,generate,1);
                            if (processors>=8) {
                                auto side=std::async(std::launch::async|std::launch::deferred,generate,2);
                                generate(0);
                                side.get();
                            } else {
                                generate(0);
                                generate(2);
                            }
                            front.get();
                        } else for (int i=0;i<3;++i) generate(i);
                        drawings=std::move(generated);
                    }
                    if (requested.load()!=revision) return {};
                    return {revision,version,scale,std::move(drawings),
                        ProjectAxon(std::move(optimized),az,el,scale,outline)};
                });
            return;
        }
        worker = std::async(std::launch::async, [this, revision = requested.load(), mesh = Source(),
                selected = reduceSelection ? marked : std::set<int>{}, tier = static_cast<Detail>(level),
                sourceFormat = model.sourceFormat, cleanup=cleanMesh]() mutable {
            for (int i = 0; i < static_cast<int>(mesh.size()); ++i) {
                if (requested.load() != revision)
                    return Preview{};
                if (tier != Detail::Original && (selected.empty() || selected.count(i)))
                    mesh[i] = Simplify(mesh[i],tier,sourceFormat);
                if (cleanup)
                    mesh[i]=magic::CleanMesh(mesh[i]);
            }
            Preview result;
            if (cleanup) {
                result.structural.reserve(mesh.size());
                for (const auto& piece : mesh) {
                    if (requested.load()!=revision)
                        return Preview{};
                    result.structural.push_back(magic::StructuralEdges(piece));
                }
            }
            result.revision = revision;
            result.faces = Count(mesh);
            result.mesh = std::move(mesh);
            return result;
        });
    }

    const std::vector<Line>& Plan(Symbol projection)
    {
        const auto key = Key(projection);
        const auto edit = planEdits.find(key);
        if (edit != planEdits.end() && !edit->second.empty())
            return edit->second.back();
        if (projection==AxonSymbol) return AxonDrawing();
        static const std::vector<Line> emptyDrawing;
        const auto& exact=symbolCache[SymbolVariant()];
        const auto& drawings=exact ? exact : preview.plans;
        return drawings ? drawings->lines[static_cast<int>(projection)] : emptyDrawing;
    }

    bool DrawingMatches(const std::array<std::vector<Line>,4>& drawings,int variant,bool axon=true)
    {
        if (SymbolVariant()!=variant) return false;
        for (int i=0;i<(axon ? 4 : 3);++i)
            if (!magic::SameDrawing(Plan(static_cast<Symbol>(i)),drawings[i])) return false;
        return true;
    }

    void ApplySymbolAdvice()
    {
        if (drawingWorker.valid()) return;
        if (pendingDrawing) {
            const bool current=Ready() && DrawingMatches(pendingDrawing->before,drawingVariant);
            if (current) {
                for (int i=0;i<(pendingDrawing->hasAxon ? 4 : 3);++i) {
                    const auto key=Key(static_cast<Symbol>(i));
                    if (!magic::SameDrawing(pendingDrawing->before[i],pendingDrawing->after[i])) {
                        auto& history=planEdits[key];
                        history.push_back(pendingDrawing->after[i]);
                        if (i<3 && pendingDrawing->coverage[i])
                            coverageEdits.insert_or_assign(key,CoverageEdit{history.size(),*pendingDrawing->coverage[i]});
                    }
                }
                appliedVariant=drawingVariant;
                appliedDrawing=std::move(pendingDrawing);
                EnableWindow(undoAdviceSymbol,TRUE);
                symbolStatus=desktop::Tr(L"Proposta aplicada às vistas 2D.");
                savedCurrent=false;
                planSelection.clear();
            } else
                symbolStatus=desktop::Tr(L"O desenho mudou. Revise novamente.");
            pendingDrawing.reset();
            SetWindowTextW(adviceGeometry,desktop::Tr(L"Revisar símbolos 2D com IA"));
            Redraw(false);
            return;
        }
        if (!Ready()) {
            symbolStatus=desktop::Tr(L"Aguarde o cálculo das vistas antes de revisar.");
            Redraw(false);
            return;
        }
        Symbols before;
        std::array<bool,3> generated{};
        for (int i=0;i<3;++i) {
            const auto projection=static_cast<Symbol>(i);
            before[i]=Plan(projection);
            const auto history=planEdits.find(Key(projection));
            generated[i]=history==planEdits.end() || history->second.empty();
        }
        drawingRevision=requested.load();
        drawingVariant=SymbolVariant();
        const auto axon=Plan(AxonSymbol);
        std::packaged_task<magic::DrawingReview()> task([mesh=Source(),before=std::move(before),axon,
                az=axonAzimuth,el=axonElevation,factors=Factors(),style=silhouette,generated,
                colors=model.colors,engine=ReadText(localModel,95),prompt=ReadText(promptField,1200)]() mutable {
            return magic::ReviewDrawing(engine,mesh,std::move(before),style,prompt,generated,
                (!colors.empty()) ? &colors : nullptr,&axon,az,el,factors);
        });
        drawingWorker=task.get_future();
        std::thread(std::move(task)).detach();
        EnableWindow(adviceGeometry,FALSE);
        symbolStatus=desktop::Tr(L"Comparando as vistas com a malha 3D…");
        SetTimer(hwnd,DrawingReviewTimer,150,nullptr);
        Redraw(false);
    }

    void FinishDrawingReview()
    {
        if (!drawingWorker.valid() ||
                drawingWorker.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
        KillTimer(hwnd,DrawingReviewTimer);
        EnableWindow(adviceGeometry,TRUE);
        try {
            auto result=drawingWorker.get();
            if (drawingRevision!=requested.load() || !DrawingMatches(result.before,drawingVariant)) {
                symbolStatus=desktop::Tr(L"O desenho mudou. Revise novamente.");
            } else if (!result.joined && !result.restored && !result.simplifiedViews && !result.wovenViews) {
                symbolStatus=desktop::Tr(L"Revisão concluída · sem correções verificadas.");
                SetWindowTextW(adviceText,result.explanation.c_str());
            } else {
                if (result.wovenViews) {
                    symbolStatus=L"Trama sextavada proposta em "+Number(result.wovenViews)+L" vista(s).";
                } else if (result.simplifiedViews) {
                    symbolStatus=L"Contorno mais legível em "+Number(result.simplifiedViews)+
                        (result.simplifiedViews==1 ? L" vista" : L" vistas");
                    result.explanation=L"A proposta suaviza o contorno projetado e remove aberturas muito pequenas. "
                        L"Compare as miniaturas antes de aplicar.\r\n\r\n"+result.explanation;
                } else
                    symbolStatus=Number(result.joined)+L" unidos · "+Number(result.restored)+L" recuperados";
                SetWindowTextW(adviceText,result.explanation.c_str());
                pendingDrawing=std::move(result);
                SetWindowTextW(adviceGeometry,desktop::Tr(L"Aplicar proposta 2D"));
            }
        } catch(const magic::OllamaUnavailable&) {
            symbolStatus=L"Abra o Ollama para revisar os símbolos.";
        } catch(const std::exception& error) {
            const auto message=magic::FromUtf8(error.what());
            symbolStatus=message.find(L"visão")!=std::wstring::npos ?
                L"Selecione um modelo com visão (Gemma)." : L"Falha na análise visual. Veja a resposta.";
            SetWindowTextW(adviceText,message.c_str());
        }
        Redraw(false);
    }

    void UndoDrawingReview()
    {
        if (!appliedDrawing) return;
        if (!DrawingMatches(appliedDrawing->after,appliedVariant)) {
            symbolStatus=L"Desfaça primeiro as edições feitas depois da IA.";
            Redraw(false);
            return;
        }
        for (int i=0;i<(appliedDrawing->hasAxon ? 4 : 3);++i) {
            if (magic::SameDrawing(appliedDrawing->before[i],appliedDrawing->after[i])) continue;
            const auto key=Key(static_cast<Symbol>(i));
            const auto history=planEdits.find(key);
            if (history!=planEdits.end() && !history->second.empty()) {
                history->second.pop_back();
                if (i<3 && appliedDrawing->coverage[i]) coverageEdits.erase(key);
                if (history->second.empty()) planEdits.erase(history);
            }
        }
        planSelection.clear();
        ResetSymbolFeedback();
        symbolStatus=L"Traçado anterior restaurado.";
        savedCurrent=false;
        Redraw(false);
    }

    void ResetSymbolFeedback()
    {
        appliedDrawing.reset();
        pendingDrawing.reset();
        symbolStatus.clear();
        SetWindowTextW(adviceGeometry,desktop::Tr(L"Revisar símbolos 2D com IA"));
        EnableWindow(undoAdviceSymbol,FALSE);
    }

    void Redraw(bool resetImage = true)
    {
        if (resetImage)
            image.reset();
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    void SetMarked(std::set<int> selection)
    {
        marked=std::move(selection);
        FillPieces();
        planSelection.clear();
        Layout();
        if (reduceSelection)
            SchedulePreview();
        else
            Redraw();
    }

    void SelectPiece(int piece,bool extend=false)
    {
        if (piece>=static_cast<int>(Source().size()))
            return;
        auto selection=extend && piece>=0 ? marked : std::set<int>{};
        if (piece>=0 && !selection.erase(piece))
            selection.insert(piece);
        SetMarked(std::move(selection));
    }

    void Finish3DSelection(POINT mouse)
    {
        boxEnd=mouse;
        selecting3D=false;
        ReleaseCapture();
        if (!image)
            return;
        if (std::abs(boxEnd.x-boxStart.x)<4 && std::abs(boxEnd.y-boxStart.y)<4) {
            SelectPiece(PickPiece(mouse),selectionExtend);
            Redraw();
            return;
        }
        const int tool=selection3DMode==3 ? LassoId : selection3DMode==2 ? EllipseId : SelectToolId;
        if (tool==LassoId)
            lasso.push_back(mouse);
        const auto outline=SelectionOutline(tool);
        auto selection=selectionExtend ? marked : std::set<int>{};
        if (outline.size()>=3) {
            const auto area=CreatePolygonRgn(outline.data(),static_cast<int>(outline.size()),ALTERNATE);
            if (!area) {
                InvalidateRect(hwnd,&view,FALSE);
                return;
            }
            const auto pane=PreviewPane(selectionPane);
            RECT shapeBounds{},edges{};
            GetRgnBox(area,&shapeBounds);
            IntersectRect(&edges,&shapeBounds,&pane);
            const auto screenX=[&](int x){return view.left+x*(view.right-view.left)/image->width;};
            const auto screenY=[&](int y){return view.top+y*(view.bottom-view.top)/image->height;};
            const auto bufferX=[&](LONG x){return (x-view.left)*image->width/(view.right-view.left);};
            const auto bufferY=[&](LONG y){return (y-view.top)*image->height/(view.bottom-view.top);};
            const auto left=std::clamp(bufferX(edges.left),0L,long(image->width));
            const auto right=std::clamp(bufferX(edges.right)+1,0L,long(image->width));
            const auto top=std::clamp(bufferY(edges.top),0L,long(image->height));
            const auto bottom=std::clamp(bufferY(edges.bottom)+1,0L,long(image->height));
            for (int y=top;y<bottom;++y)
                for (int x=left;x<right;++x) {
                    const int owner=image->owners[y*image->width+x];
                    if (owner>=0 && !selection.count(owner)) {
                        const POINT point{screenX(x),screenY(y)};
                        if (PtInRect(&pane,point) && PtInRegion(area,point.x,point.y))
                            selection.insert(owner);
                    }
                }
            DeleteObject(area);
        }
        SetMarked(std::move(selection));
    }

    bool AllowGeometryEdit()
    {
        const auto edited=std::any_of(planEdits.begin(),planEdits.end(),[](const auto& entry){return !entry.second.empty();});
        return !edited || MessageBoxW(hwnd,L"Alterar a geometria vai recriar os símbolos 2D. Continuar?",
            L"Atualizar símbolos 2D",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES;
    }

    void FinishGeometryEdit(Vec3 factors,std::set<int> selection)
    {
        if (imported && !importAnchor)
            importAnchor=bounds.low;
        bounds=Measure(Source());
        original=Count(Source());
        if (unit) {
            targetSize=ScaleAxes(Dimensions(bounds),factors);
            SyncSizeFields();
        }
        preview={};
        symbolCache={};
        coverageEdits.clear();
        planEdits.clear();
        scaleHistory.clear();
        EnableWindow(undoScale,FALSE);
        ResetSymbolFeedback();
        marked.clear();
        FillPieces();
        SetMarked(std::move(selection));
        if (!reduceSelection)
            SchedulePreview();
    }

    void DeleteMarkedPieces()
    {
        if (uvDraft) EndUvEdit(false);
        if (marked.empty())
            return;
        if (marked.size()==Source().size()) {
            MessageBoxW(hwnd,L"Mantenha pelo menos uma peça para gerar o objeto.",L"Apagar peças",MB_OK|MB_ICONINFORMATION);
            return;
        }
        if (MessageBoxW(hwnd,L"Apagar as peças marcadas?",L"Apagar peças",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES ||
                !AllowGeometryEdit())
            return;
        const auto factors=Factors();
        std::set<std::size_t> removed;
        for (const auto i : marked)
            removed.insert(FullPieceIndex(i));
        const auto remapIndex=[&](std::size_t old) {
            return old-static_cast<std::size_t>(std::distance(removed.begin(),removed.lower_bound(old)));
        };
        if (appliedRegion) {
            std::vector<Piece> kept;
            std::vector<std::size_t> indices;
            for (std::size_t i=0;i<regionPieces.size();++i)
                if (!removed.count(regionIndices[i])) {
                    kept.push_back(std::move(regionPieces[i]));
                    indices.push_back(remapIndex(regionIndices[i]));
                }
            regionPieces=std::move(kept);
            regionIndices=std::move(indices);
        }
        // Remove anchors associated only with the discarded geometry.
        model.hotspots.erase(std::remove_if(model.hotspots.begin(),model.hotspots.end(),[&](Vec3 spot) {
            bool discarded=false;
            for (std::size_t i=0;i<model.pieces.size();++i) {
                const auto& vertices=model.pieces[i].vertices;
                const auto match=std::any_of(vertices.begin(),vertices.end(),[&](Vec3 v){return Dot(v-spot,v-spot)<1e-14;});
                if (match && !removed.count(i))
                    return false;
                discarded |= match;
            }
            return discarded;
        }),model.hotspots.end());
        for (auto i=removed.rbegin();i!=removed.rend();++i)
            model.pieces.erase(model.pieces.begin()+*i);
        decltype(textureEdits) adjusted;
        for (auto& [key, edit] : textureEdits)
            if (!removed.count(key.first))
                adjusted.emplace(std::pair{remapIndex(key.first),key.second},std::move(edit));
        textureEdits=std::move(adjusted);
        FinishGeometryEdit(factors,{});
    }

    bool Split3D() const { return viewMode!=ViewMode::Single && !cropOpen && (!transform || transform->copy); }

    void SelectViewMode(ViewMode mode)
    {
        if (mode==viewMode || cropOpen || transform) return;
        if (mode==ViewMode::Linked) linkedView=CameraFor(activeView);
        viewMode=mode;
        Layout();
        Redraw();
    }

    int ViewAt(POINT point) const
    {
        return Split3D() && point.x>=(view.left+view.right)/2 ? 1 : 0;
    }

    View3D& CameraFor(int pane)
    {
        if (cropOpen) return cropView;
        if (viewMode==ViewMode::Linked) return linkedView;
        if (transform && !transform->copy) return views3D[activeView];
        return views3D[Split3D() ? pane : 1];
    }

    void PreserveCameraScale()
    {
        const auto extent=ScaleAxes(bounds.high-bounds.low,Factors());
        const auto diagonal=std::max(std::sqrt(Dot(extent,extent)),1e-8);
        for (auto* state:{&views3D[0],&views3D[1],&linkedView})
            if (state->fitDiagonal<=0.) state->fitDiagonal=diagonal;
    }

    void OrientView(int pane,int orientation)
    {
        auto& state=CameraFor(pane);
        state.orientation=orientation;
        activeView=Split3D() ? pane : activeView;
        Redraw();
    }

    bool CameraShortcut(WPARAM key)
    {
        int orientation;
        switch (key) {
            case 'P': orientation=0; break;
            case 'R': orientation=2; break;
            case 'L': orientation=5; break;
            case 'T': orientation=3; break;
            case 'B': orientation=4; break;
            default: return false;
        }
        if (empty || enlarged || cropOpen || dragging || selecting3D || GetCapture() ||
                GetKeyState(VK_CONTROL)<0 || GetKeyState(VK_MENU)<0 || GetKeyState(VK_SHIFT)<0)
            return false;
        wchar_t kind[32]{};
        GetClassNameW(GetFocus(),kind,32);
        if (_wcsicmp(kind,L"Edit")==0 || SendMessageW(GetFocus(),CB_GETDROPPEDSTATE,0,0)) return false;
        POINT mouse{};
        if (!GetCursorPos(&mouse) || !ScreenToClient(hwnd,&mouse) || !PtInRect(&view,mouse)) return false;
        OrientView(ViewAt(mouse),orientation);
        return true;
    }

    RECT PreviewPane(int pane) const
    {
        RECT r=view;
        if (Split3D()) {
            const int middle=(view.left+view.right)/2;
            if (pane)
                r.left=middle;
            else
                r.right=middle;
        }
        return r;
    }

    int PickMenu(HWND button,std::initializer_list<const wchar_t*> labels,int checked,bool below=false)
    {
        return PickMenuItems(button,labels,checked,below);
    }

    template<class Labels>
    int PickMenuItems(HWND button,const Labels& labels,int checked,bool below)
    {
        const auto menu=CreatePopupMenu();
        if (!menu)
            return checked;
        unsigned id=0;
        for (const auto& label : labels) {
            ++id;
            AppendMenuW(menu,MF_STRING|(int(id)-1==checked ? MF_CHECKED : MF_UNCHECKED),id,
                std::wstring_view(label).data());
        }
        RECT rect{};
        GetWindowRect(button,&rect);
        const auto choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|(below ? TPM_RIGHTALIGN : 0),
            rect.right,below ? rect.bottom : rect.top,0,hwnd,nullptr);
        DestroyMenu(menu);
        return choice ? static_cast<int>(choice)-1 : checked;
    }

    int SnapMenu(HWND button,bool spatial,int selected)
    {
        constexpr const wchar_t* flat[]{L"Desligado",L"Extremidade",L"Meio do segmento",L"Perpendicular",
            L"Mais próximo",L"Interseção",L"Grade de 10 cm"};
        constexpr const wchar_t* solid[]{L"Desligado",L"Extremidade / vértice",L"Meio de aresta",L"Grade de 10 cm",
            L"Mais próximo da aresta",L"Centro da peça"};
        auto menu=CreatePopupMenu();
        if (!menu)
            return selected;
        const auto root=GetDC(hwnd);
        const auto dc=CreateCompatibleDC(root);
        HANDLE images[7]{};
        const int count=spatial ? static_cast<int>(std::size(solid)) : static_cast<int>(std::size(flat));
        for (int i=0;i<count;++i) {
            AppendMenuW(menu,MF_STRING|(i==selected ? MF_CHECKED : MF_UNCHECKED),i+1,spatial ? solid[i] : flat[i]);
            const auto bitmap=CreateCompatibleBitmap(root,16,16);
            if (!dc || !bitmap) {
                DeleteObject(bitmap);
                continue;
            }
            images[i]=bitmap;
            const auto old=SelectObject(dc,bitmap);
            const RECT area{0,0,16,16};
            FillRect(dc,&area,GetSysColorBrush(COLOR_MENU));
            using desktop::Icon;
            constexpr Icon flatIcons[]{Icon::Off,Icon::Vertex,Icon::Midpoint,Icon::Normal,Icon::Nearest,Icon::Intersect,Icon::Grid};
            constexpr Icon spatialIcons[]{Icon::Off,Icon::Vertex,Icon::Midpoint,Icon::Grid,Icon::Nearest,Icon::Center};
            desktop::DrawIcon(dc,spatial ? spatialIcons[i] : flatIcons[i],0,0,16);
            SelectObject(dc,old);
            MENUITEMINFOW item{};
            item.cbSize=sizeof(item);
            item.fMask=MIIM_BITMAP;
            item.hbmpItem=bitmap;
            SetMenuItemInfoW(menu,i+1,FALSE,&item);
        }
        DeleteDC(dc);
        ReleaseDC(hwnd,root);
        RECT rect{};
        GetWindowRect(button,&rect);
        const auto choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,rect.right,rect.top,0,hwnd,nullptr);
        DestroyMenu(menu);
        for (const auto image : images)
            if (image)
                DeleteObject(image);
        return choice ? static_cast<int>(choice)-1 : selected;
    }

    bool Compact3DTools() const
    {
        return view.bottom-view.top<190;
    }

    void Tool3D(int pane,int tool,bool fromMenu=false)
    {
        if (cropOpen || transform || (tool<3 && !Ready()))
            return;
        const auto button=tools3D[pane][Compact3DTools() ? 0 : tool];
        switch (tool) {
        case 0:
            if (Compact3DTools() && !fromMenu) {
                const auto action=PickMenu(button,{Tool3DLabels[0],Tool3DLabels[1],Tool3DLabels[2],Tool3DLabels[3],
                    Tool3DLabels[4],Tool3DLabels[5],Tool3DLabels[6]},-1);
                if (action>=0)
                    Tool3D(pane,action,true);
                return;
            }
            selection3DMode=PickMenu(button,{L"Clique / órbita",L"Retângulo",L"Elipse",L"Seleção livre"},selection3DMode);
            break;
        case 1:
            StartPieceTransform(marked.empty() ? -1 : *marked.begin(),TransformMode::Move,marked.size()>1);
            break;
        case 2:
            DeleteMarkedPieces();
            break;
        case 3:
            CameraFor(pane).pan={};
            CameraFor(pane).zoom=1.;
            CameraFor(pane).fitDiagonal=0.;
            Redraw();
            break;
        case 4:
            showGrid=!showGrid;
            break;
        case 5:
            snap3D=SnapMenu(button,true,snap3D);
            break;
        case 6:
            pivotHeight=PickMenu(button,{L"Base",desktop::Tr(L"Centro"),desktop::Tr(L"Topo")},pivotHeight);
            break;
        }
        if (!transform)
            Layout();
        InvalidateRect(hwnd,&view,FALSE);
    }

    void Text(HDC dc, std::wstring text, RECT where, HFONT font, COLORREF color, UINT flags = DT_LEFT)
    {
        const auto old = SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, color);
        DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &where,
            flags | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        SelectObject(dc, old);
    }

    void Box(HDC dc, RECT r, COLORREF fill, COLORREF stroke, int radius = 10)
    {
        auto brush = CreateSolidBrush(fill);
        auto pen = CreatePen(PS_SOLID, 1, stroke);
        const auto oldBrush = SelectObject(dc, brush), oldPen = SelectObject(dc, pen);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(brush);
        DeleteObject(pen);
    }

    void DrawButton(const DRAWITEMSTRUCT& draw,bool accentButton=false,bool composited=false,
        desktop::Icon prefix=desktop::Icon::None)
    {
        const int id = draw.CtlID;
        auto r = draw.rcItem;
        const auto dc = draw.hDC;
        if (!composited)
            FillRect(dc,&r,GetParent(draw.hwndItem)==uvPanelWindow ? surfaceBrush : background);
        const bool focused=(draw.itemState&ODS_FOCUS)!=0;
        if (id==OptionsId) {
            const bool active=focused || hoveredButton==draw.hwndItem || (draw.itemState&ODS_SELECTED)!=0;
            const auto brush=CreateSolidBrush(active ? HeaderBackground : Paper);
            FillRect(dc,&r,brush);
            DeleteObject(brush);
            wchar_t label[64]{};
            GetWindowTextW(draw.hwndItem,label,64);
            Text(dc,label,{r.left+6,r.top,r.right-14,r.bottom},normal,Ink);
            desktop::DrawIcon(dc,desktop::Icon::Chevron,r.right-13,(r.top+r.bottom-9)/2,9);
            return;
        }
        const auto kind=GetWindowLongPtrW(draw.hwndItem,GWL_STYLE)&BS_TYPEMASK;
        if (kind==BS_AUTOCHECKBOX || kind==BS_CHECKBOX) {
            const bool on=SendMessageW(draw.hwndItem,BM_GETCHECK,0,0)==BST_CHECKED;
            const int x=r.left+1, y=(r.top+r.bottom-16)/2;
            const auto active=on ? (darkTheme ? RGB(48,113,170) : RGB(34,104,181)) : Paper;
            desktop::Glass(dc,{x,y,x+16,y+16},active,focused || on ? Accent : Border,5,on,focused);
            if (on)
                desktop::DrawIcon(dc,desktop::Icon::Check,x+1,y+1,14,true);
            wchar_t label[90]{};
            GetWindowTextW(draw.hwndItem,label,90);
            Text(dc,label,{x+22,r.top,r.right-2,r.bottom},smallFont,
                draw.itemState&ODS_DISABLED ? Muted : Ink);
            return;
        }
        const bool modeCard = id >= PlanId && id < PlanId + 2;
        const bool cameraTab = id >= CameraId && id < CameraId + 5;
        const bool viewTab=id==CompareId || id==IndependentViewsId || id==LinkedViewsId;
        const bool menu = id==SelectionMenuId || id==LineMenuId || id==HatchId;
        const int icon = id==SelectionMenuId ? selectionMode : id==LineMenuId ? lineMode : id;
        const bool rail=id>=Tool3DId && id<Tool3DId+2*Tool3DCount;
        const int tool=rail ? (id-Tool3DId)%Tool3DCount : -1;
        const bool current = (viewTab && draw.hwndItem==viewButtons[static_cast<int>(viewMode)]) ||
            (modeCard && id - PlanId == static_cast<int>(silhouette)) ||
            (cameraTab && id - CameraId == CameraFor(activeView).orientation) || (id == EditPlanId && editing) || (id == CropId && cropOpen) ||
            (icon == drawingTool && ((icon >= SelectToolId && icon <= TextId) || ShapeTool(icon) || icon == PointerId || icon == WandId || icon==AxonAxesId || icon==AxonCircleId)) ||
            (id == OrthoId && ortho) || (id==OrbitId && orbitEnabled) || (id==AntiAliasId && smoothEdges) ||
            (tool==0 && selection3DMode) || (tool==4 && showGrid) || (tool==5 && snap3D);
        if (id >= PanelId && id < PanelId+PanelCount)
            accentButton = id == PanelId+inspectorTab;
        if (id==StudioTabId) accentButton=StudioPanel();
        const bool primary = accentButton || id == ApplyId || id == ImportId || id==TransformApplyId || id==RunAdviceId;
        const bool pressed=(draw.itemState&ODS_SELECTED)!=0;
        const bool hovered=hoveredButton==draw.hwndItem;
        const auto fill = pressed ? RGB(29,73,121) : darkTheme ? RGB(39,91,145) : Accent;
        const bool pbrPickerButton=id==PbrPickerId || (id>=PbrViewportPickerId && id<PbrViewportPickerId+2);
        const bool mappingPickerButton=id==MappingPickerId;
        const bool picker=pbrPickerButton || mappingPickerButton;
        const bool picking=(pbrPickerButton && materialPicker==MaterialPicker::Pbr) ||
            (mappingPickerButton && materialPicker==MaterialPicker::Mapping);
        const bool tinted=primary || (id==OrbitId && orbitEnabled) || picking;
        const auto material=id==DonateId ? (pressed ? RGB(215,190,136) : hovered ? RGB(242,224,182) : RGB(235,217,175)) :
            tinted ? (draw.itemState&ODS_DISABLED ? Border : fill) :
            current || pressed ? Selected : hovered ? HeaderBackground : Paper;
        desktop::Glass(dc,r,material,
            id==DonateId ? (focused ? RGB(132,99,37) : RGB(189,155,82)) :
            focused || current || (primary && !(draw.itemState&ODS_DISABLED)) ? Accent : Border,
            (r.bottom-r.top)*.47f,tinted || current,focused);
        using desktop::Icon;
        const std::array<Icon,11> editorIcons{Icon::Rectangle,Icon::Line,Icon::Erase,Icon::Join,Icon::Explode,
            Icon::Hatch,Icon::Polyline,Icon::Extend,Icon::Ellipse,Icon::Lasso,Icon::Text};
        const std::array<Icon,7> railIcons{Icon::Pointer,Icon::Move,Icon::Trash,Icon::Fit,Icon::Grid,Icon::Snap,Icon::Pivot};
        const bool fit=id==AxonFitId || (id>=FitDrawingId && id<FitDrawingId+3);
        const bool zoomButton=id==AxonZoomId || (id>=EnlargeId && id<EnlargeId+3);
        const bool editorIcon=icon==PointerId || icon==WandId || icon==AxonAxesId || icon==AxonCircleId || icon==AxonGizmoId ||
            ShapeTool(icon) || (icon>=SelectToolId && icon<=TextId);
        if (id==UndoAdviceSymbolId) {
            desktop::DrawIcon(dc,Icon::Undo,(r.left+r.right-18)/2,(r.top+r.bottom-18)/2,18,
                darkTheme && !(draw.itemState&ODS_DISABLED));
        } else if (picker) {
            desktop::DrawIcon(dc,Icon::Eyedropper,(r.left+r.right-18)/2,(r.top+r.bottom-18)/2,18,darkTheme);
        } else if (id==ThemeId || id==AntiAliasId || id==EnvironmentId) {
            const auto glyph=id==ThemeId ? (themeMode==ThemeMode::System ? Icon::Display :
                darkTheme ? Icon::Moon : Icon::Sun) : id==AntiAliasId ? Icon::Smooth : Icon::Gear;
            const int size=19;
            desktop::DrawIcon(dc,glyph,(r.left+r.right-size)/2,(r.top+r.bottom-size)/2,size,darkTheme);
        } else if (viewTab) {
            Gdiplus::Graphics graphics(dc);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            const bool single=id==CompareId, linked=id==LinkedViewsId;
            const float x=(r.left+r.right)*.5f, y=(r.top+r.bottom)*.5f;
            const auto pane=[&](float at,float width,const Gdiplus::Color& edge) {
                Gdiplus::SolidBrush fill(Gdiplus::Color(46,edge.GetR(),edge.GetG(),edge.GetB()));
                Gdiplus::Pen pen(edge,1.25f);
                graphics.FillRectangle(&fill,at,y-5.f,width,10.f);
                graphics.DrawRectangle(&pen,at,y-5.f,width,10.f);
            };
            if (single) pane(x-7.f,14.f,Gdiplus::Color(215,darkTheme ? 245 : 80,darkTheme ? 249 : 118,darkTheme ? 255 : 168));
            else {
                pane(x-10.f,8.f,Gdiplus::Color(255,71,121,218));
                pane(x+2.f,8.f,linked ? Gdiplus::Color(255,71,121,218) : Gdiplus::Color(255,55,159,140));
            }
        } else if ((id==TransformMenuId || id==ResetId) && r.right-r.left<60) {
            desktop::DrawIcon(dc,id==TransformMenuId ? Icon::Move : Icon::Fit,
                (r.left+r.right-18)/2,(r.top+r.bottom-18)/2,18);
        } else if (editorIcon || rail || fit || zoomButton) {
            auto glyph= Icon::Pointer;
            if (rail)
                glyph=railIcons[tool];
            else if (fit) glyph=Icon::Fit;
            else if (zoomButton) glyph=Icon::Zoom;
            else if (icon==WandId) glyph=Icon::Snap;
            else if (icon==AxonAxesId) glyph=Icon::Pivot;
            else if (icon==AxonCircleId) glyph=Icon::Orbit;
            else if (icon==AxonGizmoId) glyph=Icon::Cube;
            else if (ShapeTool(icon)) glyph=DrawingGlyph(icon);
            else if (icon!=PointerId) glyph=editorIcons[icon-SelectToolId];
            const int size=std::clamp<int>(r.bottom-r.top-3,13,22);
            desktop::DrawIcon(dc,glyph,(r.left+r.right-size)/2-(menu ? 7 : 0),(r.top+r.bottom-size)/2,size,
                darkTheme && (fit || zoomButton));
            if (menu)
                desktop::DrawIcon(dc,Icon::Chevron,r.right-18,(r.top+r.bottom-13)/2,13);
        } else {
            InflateRect(&r,-8,-3);
            Icon glyph=prefix;
            switch (id) {
                case ExportTexturesId: glyph=Icon::TextureExport; break;
                case TransformActionsId: glyph=Icon::Move; break;
                case TransformActionsId+1: case TransformActionsId+3: glyph=Icon::Orbit; break;
                case TransformActionsId+2: case TransformActionsId+4: glyph=Icon::Align; break;
                case DonateId: glyph=Icon::Heart; break;
                case OpenProjectId: case ImportId: glyph=Icon::Open; break;
                case BatchId: glyph=Icon::Batch; break;
                case ComboId: glyph=Icon::Layers; break;
                case SaveProjectId: case ApplyId: glyph=Icon::Save; break;
                case CropId: glyph=Icon::Box; break;
                case RendererId: glyph=Icon::Display; break;
                case QualityId: glyph=Icon::Layers; break;
                case Focus3DId: case ResetId: case FitSymbolId: glyph=Icon::Fit; break;
                case EditPlanId: glyph=Icon::Line; break;
                case DxfId: glyph=Icon::Save; break;
                case ClearMetadataId: case DeletePlanId: glyph=Icon::Trash; break;
                case UndoId: case UndoScaleId: case ResetReferenceScaleId: case RestorePlanId: case RestoreTexturesId: glyph=Icon::Undo; break;
                case SnapMoveId: case Snap2DId: glyph=Icon::Snap; break;
                case NextGroupId: glyph=Icon::Next; break;
                case ReferenceId: glyph=Icon::Image; break;
                case TextureFolderId: glyph=Icon::Open; break;
                case TransformMenuId: glyph=Icon::Move; break;
                case AiStyleId: case OrbitId: glyph=Icon::Orbit; break;
            }
            if (id>=PanelId && id<PanelId+PanelCount)
                glyph=std::array<Icon,PanelCount>{Icon::Cube,Icon::Move,Icon::Orbit,Icon::Pivot,Icon::UvMapping,Icon::Text,Icon::Save}[id-PanelId];
            if (cameraTab) {
                const auto face=std::array{Icon::ViewPerspective,Icon::ViewFront,Icon::ViewSide,Icon::ViewTop,Icon::ViewBack}[id-CameraId];
                desktop::DrawIcon(dc,face,(r.left+r.right-20)/2,(r.top+r.bottom-20)/2,20,current && darkTheme);
            } else if (modeCard) {
                const int i=id-PlanId, middle=(r.top+r.bottom)/2;
                desktop::DrawIcon(dc,i ? Icon::Box : Icon::Layers,r.left+1,middle-10,20);
                r.left+=30;
                Text(dc,i ? desktop::Tr(L"Só a silhueta") : desktop::Tr(L"Desenho completo"),{r.left,r.top,r.right,middle+1},bold,Ink);
                Text(dc,i ? desktop::Tr(L"Contorno e vazios") : desktop::Tr(L"Contorno e peças visíveis"),{r.left,middle-1,r.right,r.bottom},smallFont,Muted);
            } else {
                wchar_t label[90]{};
                GetWindowTextW(draw.hwndItem,label,90);
                const auto color=id==DonateId ? RGB(29,27,23) :
                    (draw.itemState&ODS_DISABLED) ? Muted : tinted ? RGB(249,252,255) : Ink;
                const bool dropdown=id==TransformMenuId || id==ReferenceAxisId || id==ReferenceUnitId ||
                    id==UnitId || id==MeasureUnitId || id==MappingMaterialId || id==OllamaTrayId || id==OptionsId;
                auto font=cameraTab || viewTab || id==ResetId || id==QualityId || id==RendererId || dropdown ||
                    (id>=PanelId && id<PanelId+PanelCount) ? smallFont : bold;
                SIZE size{};
                const auto previous=SelectObject(dc,font);
                GetTextExtentPoint32W(dc,label,static_cast<int>(wcslen(label)),&size);
                SelectObject(dc,previous);
                const bool isTab=id>=PanelId && id<PanelId+PanelCount;
                const int iconWidth=isTab ? 17 : 22;
                int reserve=(glyph==Icon::None ? 0 : iconWidth)+(dropdown ? 13 : 0);
                if (size.cx+reserve>r.right-r.left) {
                    glyph=Icon::None;
                    reserve=0;
                }
                if (size.cx>r.right-r.left && font!=smallFont) {
                    font=smallFont;
                    const auto previousFont=SelectObject(dc,font);
                    GetTextExtentPoint32W(dc,label,static_cast<int>(wcslen(label)),&size);
                    SelectObject(dc,previousFont);
                }
                const int start=std::max<int>(r.left,(r.left+r.right-size.cx-reserve)/2);
                if (glyph!=Icon::None)
                    desktop::DrawIcon(dc,glyph,start,(r.top+r.bottom-(isTab ? 15 : 18))/2,isTab ? 15 : 18,primary);
                if (dropdown) {
                    if (id==OllamaTrayId && !ollamaOpen) {
                        const auto oldPen=SelectObject(dc,GetStockObject(DC_PEN));
                        SetDCPenColor(dc,color);
                        const LONG x=r.right-8,y=(r.top+r.bottom)/2;
                        const POINT turn[]{{x-3,y-4},{x+1,y},{x-3,y+4}};
                        Polyline(dc,turn,3);
                        SelectObject(dc,oldPen);
                    } else
                        desktop::DrawIcon(dc,Icon::Chevron,r.right-12,(r.top+r.bottom-12)/2,12);
                }
                Text(dc,label,{glyph==Icon::None ? r.left : start+iconWidth,r.top,r.right-(dropdown ? 12 : 0),r.bottom},
                    font,color,glyph==Icon::None ? DT_CENTER : DT_LEFT);
            }
        }
    }

    Bounds CropBounds() const
    {
        const auto full = Measure(model.pieces);
        const auto size = full.high - full.low;
        auto pos = [&](int index) { return SendMessageW(sliders[index], TBM_GETPOS, 0, 0) / 100.; };
        return {full.low + Vec3{size.x * pos(0), size.y * pos(2), size.z * pos(4)},
                full.low + Vec3{size.x * pos(1), size.y * pos(3), size.z * pos(5)}};
    }

    void ApplyRegion(bool reset)
    {
        const auto factors = Factors();
        if (reset) {
            appliedRegion.reset();
            regionPieces.clear();
            regionIndices.clear();
            for (int i = 0; i < 6; ++i)
                SendMessageW(sliders[i], TBM_SETPOS, TRUE, i % 2 ? 100 : 0);
        } else {
            const auto area = CropBounds();
            auto selected = SelectRegion(model.pieces, area);
            if (selected.empty()) {
                MessageBoxW(hwnd, L"Nenhum centro de peça está dentro da caixa.", L"Selecionar região", MB_OK | MB_ICONINFORMATION);
                return;
            }
            appliedRegion = area;
            CaptureRegion(area);
        }
        isolatedObject=0;
        PopulateScene();
        RefreshScope(factors);
    }

    void ShowSceneObject()
    {
        const auto row=SendMessageW(sceneSelect,CB_GETCURSEL,0,0);
        if (!planEdits.empty() && MessageBoxW(hwnd,
            L"Salve o objeto atual antes de trocar de grupo se quiser conservar suas edições de simbologia. Trocar agora?",
            desktop::Tr(L"Grupos da cena"),MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES) {
            PopulateScene();
            return;
        }
        localAdvice={};
        scaleStatus.clear();
        SetWindowTextW(referenceMeasure,L"");
        assistantAction.clear();
        SetWindowTextW(adviceText,L"");
        if (row<1 || static_cast<std::size_t>(row)>sourceObjects.size()) {
            ApplyRegion(true);
            return;
        }
        const auto factors=Factors();
        isolatedObject=sourceObjects[row-1];
        regionIndices.clear();
        regionPieces.clear();
        for (std::size_t i=0;i<model.pieces.size();++i) {
            if (model.pieces[i].sourceObject!=isolatedObject)
                continue;
            regionIndices.push_back(i);
            regionPieces.push_back(model.pieces[i]);
        }
        if (regionPieces.empty()) {
            ApplyRegion(true);
            return;
        }
        appliedRegion=Measure(regionPieces);
        importAnchor.reset();
        for (auto& state:views3D) {
            state.pan={};
            state.zoom=1.;
        }
        RefreshScope(factors);
    }

    void RefreshScope(Vec3 factors)
    {
        cropOpen = false;
        bounds = Measure(Source());
        if (unit) {
            const auto resized = ScaleAxes(Dimensions(bounds), factors);
            targetSize = {std::max(.001, resized.x), std::max(.001, resized.y), std::max(.001, resized.z)};
            SyncSizeFields();
        }
        original = Count(Source());
        marked.clear();
        planSelection.clear();
        preview = {};
        symbolCache = {};
        coverageEdits.clear();
        planEdits.clear();
        scaleHistory.clear();
        EnableWindow(undoScale,FALSE);
        ResetSymbolFeedback();
        for (auto* state:{&views3D[0],&views3D[1],&linkedView}) state->fitDiagonal=0.;
        FillPieces();
        Layout();
        SchedulePreview();
    }

    RECT SymbolCard(int index) const
    {
        const int w=planView.right-planView.left-24;
        return {planView.left+w*index/4+8*index,planView.top,
            planView.left+w*(index+1)/4+8*index,planView.bottom};
    }

    RECT SymbolPane(Symbol projection) const
    {
        return enlarged ? planView : SymbolCard(static_cast<int>(projection));
    }

    static std::vector<Line> ProjectAxon(std::vector<Piece> projected,double azimuth,double elevation,Vec3 scale,bool outline)
    {
        constexpr double rad=.017453292519943295;
        const auto az=azimuth*rad, el=elevation*rad;
        const Vec3 right{std::cos(az),std::sin(az),0};
        const Vec3 toward{-std::sin(az)*std::cos(el),std::cos(az)*std::cos(el),std::sin(el)};
        const auto up=Cross(right,toward);
        for (auto& piece : projected)
            for (auto& v : piece.vertices) {
                const auto q=ScaleAxes(v,scale);
                v={Dot(q,right),Dot(q,up),Dot(q,toward)};
            }
        return MakeSymbol(projected,outline,Symbol::Top);
    }

    const std::vector<Line>& AxonDrawing()
    {
        const auto scale=Factors();
        if (axonDrag || !Ready()) return axonLines;
        if (axonRevision==preview.revision && scale.x==axonFactors.x &&
                scale.y==axonFactors.y && scale.z==axonFactors.z)
            return axonLines;
        axonLines=ProjectAxon(preview.mesh,axonAzimuth,axonElevation,scale,silhouette);
        axonFactors=scale;
        axonRevision=preview.revision;
        return axonLines;
    }

    Vec3 DrawingAxes(Symbol projection) const
    {
        return projection==AxonSymbol ? Vec3{1,1,1} : Orthographic(Factors(),projection);
    }

    std::array<Point2,3> AxonAxes() const
    {
        constexpr double rad=.017453292519943295;
        const auto az=axonAzimuth*rad, el=axonElevation*rad;
        return {{{std::cos(az),std::sin(az)*std::sin(el)},
            {std::sin(az),-std::cos(az)*std::sin(el)},{0,std::cos(el)}}};
    }

    RECT AxonGizmo() const
    {
        const auto pane=SymbolPane(AxonSymbol);
        const int right=enlarged ? pane.right-8 : pane.right-59;
        return {right-27,pane.top+2,right,pane.top+25};
    }

    bool CommitAxon(double az,double el,bool iso)
    {
        if (std::abs(az-axonAzimuth)<1e-7 && std::abs(el-axonElevation)<1e-7 && iso==isometric)
            return true;
        const bool edited=std::any_of(planEdits.begin(),planEdits.end(),[](const auto& value) {
            return value.first.second==AxonSymbol && !value.second.empty();
        });
        if (edited && MessageBoxW(hwnd,L"Mudar a orientação recalcula o traçado desta vista. Deseja substituir as edições deste símbolo?",
                desktop::Tr(L"Orientação da vista"),MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)
            return false;
        for (auto it=planEdits.begin();it!=planEdits.end();) {
            if (it->first.second==AxonSymbol) it=planEdits.erase(it);
            else ++it;
        }
        isometric=iso;
        axonAzimuth=std::remainder(az,360.);
        axonElevation=std::clamp(el,-85.,85.);
        axonRevision=0;
        ++axonVersion;
        planSelection.clear();
        pencil.reset();
        extendSource.reset();
        Fit2D(AxonSymbol);
        return true;
    }

    struct AxonAngles {
        double azimuth,elevation;
        bool isometric;
        const std::vector<Piece>& mesh;
        bool changing=false;
        enum { Iso=101, Free=102, Az=103, El=104, AzSlider=105, ElSlider=106, Preview=107,
            Dimetric=108, Reset=109 };

        static std::optional<double> Read(HWND dialog,int id)
        {
            wchar_t field[64]{};
            GetDlgItemTextW(dialog,id,field,64);
            std::wstring text=field;
            std::replace(text.begin(),text.end(),L',',L'.');
            std::wistringstream stream(text);
            stream.imbue(std::locale::classic());
            double value{};
            if (!(stream>>value) || !std::isfinite(value)) return std::nullopt;
            stream>>std::ws;
            return stream.eof() ? std::optional<double>(value) : std::nullopt;
        }

        static void PaintPreview(const DRAWITEMSTRUCT& item,const AxonAngles& state,bool dark)
        {
            const auto rect=item.rcItem;
            const auto dc=item.hDC;
            const int width=std::max(1,static_cast<int>(rect.right-rect.left));
            const int height=std::max(1,static_cast<int>(rect.bottom-rect.top));
            Canvas canvas(width,height);
            std::fill(canvas.pixels.begin(),canvas.pixels.end(),dark ? 0x202d3e : 0xe3effa);
            if (state.mesh.empty()) return;
            constexpr double rad=.0174532925199433;
            const auto az=state.azimuth*rad, el=state.elevation*rad;
            const Vec3 right{std::cos(az),std::sin(az),0};
            const Vec3 front{-std::sin(az)*std::cos(el),std::cos(az)*std::cos(el),std::sin(el)};
            const auto up=Cross(right,front);
            const auto box=Measure(state.mesh);
            const auto center=(box.low+box.high)*.5;
            const auto diag=box.high-box.low;
            const auto scale=.72*std::min(width,height)/std::max(std::sqrt(Dot(diag,diag)),1e-7);
            const auto project=[&](Vec3 p) -> Projected {
                p=p-center;
                return {width*.5+Dot(p,right)*scale,height*.49-Dot(p,up)*scale,Dot(p,front)};
            };
            for (const auto& piece : state.mesh) {
                for (const auto& face : piece.faces) {
                    const auto a=piece.vertices[face.v[0]],b=piece.vertices[face.v[1]],c=piece.vertices[face.v[2]];
                    const auto normal=Unit(Cross(b-a,c-a));
                    const auto shade=.58+.40*std::abs(Dot(normal,Unit(front+up*.6)));
                    const auto rgb=(unsigned(112*shade)<<16)|(unsigned(176*shade)<<8)|unsigned(230*shade);
                    canvas.Draw(project(a),project(b),project(c),0,rgb);
                }
            }
            BITMAPINFO image{};
            image.bmiHeader={sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
            StretchDIBits(dc,rect.left,rect.top,width,height,0,0,width,height,canvas.pixels.data(),&image,DIB_RGB_COLORS,SRCCOPY);
            const POINT pivot{rect.left+27,rect.bottom-25};
            constexpr Vec3 basis[]{{1,0,0},{0,1,0},{0,0,1}};
            constexpr COLORREF colors[]{RGB(223,91,106),RGB(49,170,115),RGB(63,138,219)};
            constexpr wchar_t labels[]{L'X',L'Y',L'Z'};
            SetBkMode(dc,TRANSPARENT);
            for (int axis=0;axis<3;++axis) {
                const auto pen=CreatePen(PS_SOLID,2,colors[axis]);
                const auto old=SelectObject(dc,pen);
                const POINT tip{pivot.x+LONG(15*Dot(basis[axis],right)),pivot.y-LONG(15*Dot(basis[axis],up))};
                MoveToEx(dc,pivot.x,pivot.y,nullptr);
                LineTo(dc,tip.x,tip.y);
                SelectObject(dc,old);
                DeleteObject(pen);
                SetTextColor(dc,colors[axis]);
                TextOutW(dc,tip.x+2,tip.y-6,&labels[axis],1);
            }
        }

        void Sync(HWND dialog,bool updateText=true,bool syncSliders=true)
        {
            changing=true;
            if (updateText) {
                SetDlgItemTextW(dialog,Az,FormatMeasure(azimuth,4).c_str());
                SetDlgItemTextW(dialog,El,FormatMeasure(elevation,4).c_str());
            }
            if (syncSliders) {
                SendDlgItemMessageW(dialog,AzSlider,TBM_SETPOS,TRUE,std::lround(azimuth*10));
                SendDlgItemMessageW(dialog,ElSlider,TBM_SETPOS,TRUE,std::lround(elevation*10));
            }
            EnableWindow(GetDlgItem(dialog,El),!isometric);
            EnableWindow(GetDlgItem(dialog,ElSlider),!isometric);
            for (const int id : {Iso,Free,Preview}) InvalidateRect(GetDlgItem(dialog,id),nullptr,TRUE);
            changing=false;
        }

        static INT_PTR CALLBACK Proc(HWND dialog,UINT msg,WPARAM w,LPARAM l)
        {
            if (msg==WM_INITDIALOG) {
                const auto self=reinterpret_cast<AxonAngles*>(l);
                SetWindowLongPtrW(dialog,DWLP_USER,l);
                desktop::SetDialogTheme(dialog,darkTheme);
                SetWindowTextW(dialog,desktop::Tr(L"Orientação do símbolo 2D"));
                RECT rect{}; GetClientRect(dialog,&rect);
                const auto field=[&](const wchar_t* kind,const wchar_t* label,DWORD style,int id,int x,int y,int width,int height) {
                    auto child=CreateWindowExW(kind[0]==L'E' ? WS_EX_CLIENTEDGE : 0,kind,label,
                        WS_CHILD|WS_VISIBLE|style,x,y,width,height,dialog,
                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
                    SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),FALSE);
                    return child;
                };
                const int right=rect.right-270;
                field(L"STATIC",desktop::Tr(L"Prévia paralela"),0,0,18,13,190,26);
                field(L"STATIC",L"",SS_OWNERDRAW,Preview,18,40,right-35,rect.bottom-103);
                field(L"BUTTON",desktop::Tr(L"Isométrica"),WS_TABSTOP|BS_OWNERDRAW,Iso,right,18,107,32);
                field(L"BUTTON",desktop::Tr(L"Axonométrica livre"),WS_TABSTOP|BS_OWNERDRAW,Free,right+115,18,136,32);
                field(L"STATIC",desktop::Tr(L"Azimute (°)"),0,0,right,72,129,20);
                field(L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,Az,right+176,68,74,27);
                field(TRACKBAR_CLASSW,desktop::Tr(L"Azimute"),WS_TABSTOP|TBS_NOTICKS,AzSlider,right,99,250,28);
                field(L"STATIC",desktop::Tr(L"Elevação (°)"),0,0,right,144,127,20);
                field(L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,El,right+176,140,74,27);
                field(TRACKBAR_CLASSW,desktop::Tr(L"Elevação"),WS_TABSTOP|TBS_NOTICKS,ElSlider,right,171,250,28);
                field(L"BUTTON",desktop::Tr(L"Dimétrica"),WS_TABSTOP|BS_OWNERDRAW,Dimetric,right,226,105,29);
                field(L"BUTTON",desktop::Tr(L"Restaurar ângulos"),WS_TABSTOP|BS_OWNERDRAW,Reset,right+113,226,137,29);
                field(L"BUTTON",desktop::Tr(L"Cancelar"),WS_TABSTOP|BS_OWNERDRAW,IDCANCEL,rect.right-235,rect.bottom-45,101,30);
                field(L"BUTTON",desktop::Tr(L"Aplicar"),WS_TABSTOP|BS_OWNERDRAW,IDOK,rect.right-124,rect.bottom-45,106,30);
                SendDlgItemMessageW(dialog,AzSlider,TBM_SETRANGEMIN,FALSE,-3600);
                SendDlgItemMessageW(dialog,AzSlider,TBM_SETRANGEMAX,TRUE,3600);
                SendDlgItemMessageW(dialog,ElSlider,TBM_SETRANGEMIN,FALSE,-850);
                SendDlgItemMessageW(dialog,ElSlider,TBM_SETRANGEMAX,TRUE,850);
                SendMessageW(dialog,DM_SETDEFID,IDOK,0);
                self->Sync(dialog);
                return TRUE;
            }
            auto* self=reinterpret_cast<AxonAngles*>(GetWindowLongPtrW(dialog,DWLP_USER));
            if (!self) return FALSE;
            if (msg==WM_DRAWITEM) {
                const auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
                if (w==Preview) PaintPreview(item,*self,darkTheme);
                else desktop::DialogButton(item,darkTheme,
                    w==Iso ? desktop::Icon::ViewPerspective : w==Free ? desktop::Icon::Orbit : desktop::Icon::None,
                    w==IDOK || (w==Iso && self->isometric) || (w==Free && !self->isometric));
                return TRUE;
            }
            if (const auto themed=desktop::DialogPalette(dialog,msg,w,l)) return themed;
            if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
                EndDialog(dialog,IDCANCEL); return TRUE;
            }
            if (msg==WM_NOTIFY) {
                const auto& note=*reinterpret_cast<NMCUSTOMDRAW*>(l);
                if ((note.hdr.idFrom==AzSlider || note.hdr.idFrom==ElSlider) && note.hdr.code==NM_CUSTOMDRAW) {
                    const auto control=note.hdr.hwndFrom;
                    const auto dc=note.hdc;
                    if (note.dwDrawStage==CDDS_PREPAINT) {
                        const auto brush=CreateSolidBrush(darkTheme ? RGB(19,26,36) : RGB(236,243,250));
                        RECT rect{},channel{},thumb{}; GetClientRect(control,&rect);
                        SendMessageW(control,TBM_GETCHANNELRECT,0,reinterpret_cast<LPARAM>(&channel));
                        SendMessageW(control,TBM_GETTHUMBRECT,0,reinterpret_cast<LPARAM>(&thumb));
                        const auto buffer=CreateCompatibleDC(dc);
                        const auto bitmap=CreateCompatibleBitmap(dc,rect.right,rect.bottom);
                        if (!buffer || !bitmap) {
                            if (bitmap) DeleteObject(bitmap);
                            if (buffer) DeleteDC(buffer);
                            DeleteObject(brush);
                            return FALSE;
                        }
                        const auto previous=SelectObject(buffer,bitmap);
                        FillRect(buffer,&rect,brush); DeleteObject(brush);
                        const auto x=(thumb.left+thumb.right)/2,y=(thumb.top+thumb.bottom)/2;
                        desktop::Glass(buffer,{channel.left,y-3,channel.right,y+4},darkTheme ? RGB(57,75,96) : RGB(194,219,240),
                            darkTheme ? RGB(64,89,115) : RGB(159,192,221),4.f);
                        desktop::Glass(buffer,{x-8,y-8,x+9,y+9},IsWindowEnabled(control) ? RGB(104,166,223) : RGB(102,117,132),
                            darkTheme ? RGB(150,194,233) : RGB(74,128,181),9.f,true,GetFocus()==control);
                        BitBlt(dc,0,0,rect.right,rect.bottom,buffer,0,0,SRCCOPY);
                        SelectObject(buffer,previous); DeleteObject(bitmap); DeleteDC(buffer);
                        SetWindowLongPtrW(dialog,DWLP_MSGRESULT,CDRF_SKIPDEFAULT);
                        return TRUE;
                    }
                    if (note.dwDrawStage==CDDS_ITEMPREPAINT) {
                        auto r=note.rc;
                        if (note.dwItemSpec==TBCD_CHANNEL) {
                            const auto y=(r.top+r.bottom)/2;
                            desktop::Glass(dc,{r.left,y-3,r.right,y+4},darkTheme ? RGB(57,75,96) : RGB(194,219,240),
                                darkTheme ? RGB(64,89,115) : RGB(159,192,221),4.f);
                        } else if (note.dwItemSpec==TBCD_THUMB) {
                            const auto x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
                            const bool active=IsWindowEnabled(control);
                            desktop::Glass(dc,{x-8,y-8,x+9,y+9},active ? RGB(104,166,223) : RGB(102,117,132),
                                darkTheme ? RGB(150,194,233) : RGB(74,128,181),9.f,true,GetFocus()==control);
                        }
                        SetWindowLongPtrW(dialog,DWLP_MSGRESULT,CDRF_SKIPDEFAULT);
                        return TRUE;
                    }
                }
            }
            if (msg==WM_HSCROLL) {
                const auto id=GetDlgCtrlID(reinterpret_cast<HWND>(l));
                const auto angle=SendMessageW(reinterpret_cast<HWND>(l),TBM_GETPOS,0,0)/10.;
                if (id==AzSlider) self->azimuth=self->isometric ? std::remainder(std::round((angle-45.)/90.)*90.+45.,360.) : angle;
                if (id==ElSlider) self->elevation=angle;
                self->Sync(dialog,true,LOWORD(w)!=TB_THUMBTRACK);
                if (const auto track=reinterpret_cast<HWND>(l)) InvalidateRect(track,nullptr,TRUE);
                return TRUE;
            }
            if (msg!=WM_COMMAND || self->changing) return FALSE;
            const auto id=LOWORD(w);
            if (id==Iso || id==Free || id==Dimetric || id==Reset) {
                self->isometric=id==Iso || id==Reset;
                if (self->isometric) {
                    self->azimuth=45; self->elevation=35.2643897;
                } else if (id==Dimetric) {
                    self->azimuth=30; self->elevation=20;
                }
                self->Sync(dialog);
                return TRUE;
            }
            if (id==IDOK || ((id==Az || id==El) && HIWORD(w)==EN_CHANGE)) {
                const auto az=Read(dialog,Az),el=Read(dialog,El);
                if (!az || !el || std::abs(*az)>360 || std::abs(*el)>85) {
                    if (id==IDOK) MessageBoxW(dialog,L"Confira o azimute e a elevação.",L"Orientação",MB_ICONINFORMATION);
                    return TRUE;
                }
                self->azimuth=self->isometric ? std::remainder(std::round((*az-45.)/90.)*90.+45.,360.) : *az;
                self->elevation=self->isometric ? 35.2643897 : *el;
                if (id==IDOK) EndDialog(dialog,IDOK);
                else self->Sync(dialog,false);
                return TRUE;
            }
            return FALSE;
        }
    };

    void EditAxonAngles()
    {
        if (!Ready()) return;
        struct Template { DLGTEMPLATE header; WORD menu,kind,title; };
        const Template box{{WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|DS_MODALFRAME|DS_CENTER,0,0,0,0,345,185},0,0,0};
        AxonAngles angles{axonAzimuth,axonElevation,isometric,preview.mesh};
        if (DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&box.header,hwnd,AxonAngles::Proc,
                reinterpret_cast<LPARAM>(&angles))==IDOK)
            CommitAxon(angles.azimuth,angles.elevation,angles.isometric);
    }

    Point2 PlanPixels(Point2 p, Symbol projection) const
    {
        const auto pane = SymbolPane(projection);
        const int pw = pane.right - pane.left, ph = pane.bottom - pane.top - 24;
        const auto factors = Factors();
        auto span=Orthographic(ScaleAxes(bounds.high-bounds.low,factors),projection);
        auto center=Orthographic((bounds.low+bounds.high)*.5,projection);
        if (projection==AxonSymbol) {
            const auto basis=AxonAxes();
            const auto mid=ScaleAxes((bounds.low+bounds.high)*.5,factors);
            const auto size=ScaleAxes(bounds.high-bounds.low,factors);
            center={basis[0].x*mid.x+basis[1].x*mid.y+basis[2].x*mid.z,
                basis[0].y*mid.x+basis[1].y*mid.y+basis[2].y*mid.z,0};
            span={std::abs(basis[0].x)*size.x+std::abs(basis[1].x)*size.y+std::abs(basis[2].x)*size.z,
                std::abs(basis[0].y)*size.x+std::abs(basis[1].y)*size.y+std::abs(basis[2].y)*size.z,0};
        }
        const auto index = static_cast<int>(projection);
        const auto axes=DrawingAxes(projection);
        const double scale = symbolZoom[index] * std::max(1.e-8,
            std::min((pw - 22.) / std::max(.0001, std::abs(span.x)),
            (ph - 16.) / std::max(.0001, std::abs(span.y))));
        return {pane.left + pw * .5 + (p.x - center.x) * std::abs(axes.x) * scale + symbolPan[index].x,
            pane.top + 24 + ph * .5 - (p.y - center.y) * std::abs(axes.y) * scale + symbolPan[index].y};
    }

    POINT PlanPoint(Point2 p, Symbol projection) const
    {
        const auto q = PlanPixels(p, projection);
        return {static_cast<LONG>(std::lround(q.x)), static_cast<LONG>(std::lround(q.y))};
    }

    Point2 DrawingPoint(POINT mouse,bool snap=true,bool* didSnap=nullptr)
    {
        if (didSnap)
            *didSnap=false;
        const auto v=Orthographic((bounds.low+bounds.high)*.5,symbol);
        const auto origin=PlanPixels({v.x,v.y},symbol);
        const auto step=PlanPixels({v.x+1,v.y+1},symbol);
        Point2 result{v.x+(mouse.x-origin.x)/(step.x-origin.x),v.y+(mouse.y-origin.y)/(step.y-origin.y)};
        if (!snap || !snap2D)
            return result;
        double best=100.;
        const auto probe=[&](Point2 p) {
            const auto q=PlanPixels(p,symbol);
            const auto dx=q.x-mouse.x,dy=q.y-mouse.y;
            const auto distance=dx*dx+dy*dy;
            if (distance<best) {
                best=distance;
                result=p;
                if (didSnap)
                    *didSnap=true;
            }
        };
        if (snap2D==6) {
            const auto axes=DrawingAxes(symbol);
            const auto grid=[](double value,double scale){return std::round(value*scale*10.)/(scale*10.);};
            probe({grid(result.x,std::abs(axes.x)),grid(result.y,std::abs(axes.y))});
            return result;
        }
        std::vector<const Line*> nearby;
        for (const auto& line : Plan(symbol)) {
            if (line.annotation || line.decoration)
                continue;
            if (snap2D==1) {
                probe(line.a);
                probe(line.b);
                continue;
            }
            if (snap2D==2) {
                probe({(line.a.x+line.b.x)*.5,(line.a.y+line.b.y)*.5});
                continue;
            }
            if (snap2D==3 && !pencil)
                continue;
            const auto a=PlanPixels(line.a,symbol), b=PlanPixels(line.b,symbol);
            const auto origin=snap2D==3 ? PlanPixels(*pencil,symbol) : Point2{double(mouse.x),double(mouse.y)};
            const double x=b.x-a.x,y=b.y-a.y,length=x*x+y*y;
            if (length<=1e-8)
                continue;
            const auto t=((origin.x-a.x)*x+(origin.y-a.y)*y)/length;
            const auto point=[&](double u) {
                return Point2{line.a.x+u*(line.b.x-line.a.x),line.a.y+u*(line.b.y-line.a.y)};
            };
            if (snap2D==3 && t>=0 && t<=1)
                probe(point(t));
            if (snap2D==4)
                probe(point(std::clamp(t,0.,1.)));
            if (snap2D==5 && nearby.size()<96) {
                const auto u=std::clamp(t,0.,1.);
                if (std::hypot(origin.x-a.x-u*x,origin.y-a.y-u*y)<=10.)
                    nearby.push_back(&line);
            }
        }
        for (std::size_t i=0;i<nearby.size();++i) {
            const auto& a=*nearby[i];
            const double ux=a.b.x-a.a.x,uy=a.b.y-a.a.y;
            for (std::size_t j=i+1;j<nearby.size();++j) {
                const auto& b=*nearby[j];
                const double vx=b.b.x-b.a.x,vy=b.b.y-b.a.y;
                const double d=ux*vy-uy*vx;
                if (std::abs(d)<1.e-14)
                    continue;
                const double dx=b.a.x-a.a.x,dy=b.a.y-a.a.y;
                const double t=(dx*vy-dy*vx)/d,q=(dx*uy-dy*ux)/d;
                if (t>=0 && t<=1 && q>=0 && q<=1)
                    probe({a.a.x+t*ux,a.a.y+t*uy});
            }
        }
        return result;
    }

    void Fit2D(Symbol projection)
    {
        const auto index=static_cast<int>(projection);
        symbolZoom[index]=1.;
        symbolPan[index]={};
        const auto& lines=Plan(projection);
        if (!lines.empty()) {
            auto low=PlanPixels(lines.front().a,projection),high=low;
            for (const auto& line : lines)
                for (const auto p : {line.a,line.b}) {
                    const auto q=PlanPixels(p,projection);
                    low={std::min(low.x,q.x),std::min(low.y,q.y)};
                    high={std::max(high.x,q.x),std::max(high.y,q.y)};
                }
            const auto pane=SymbolPane(projection);
            const double x=(pane.left+pane.right)*.5,y=(pane.top+24+pane.bottom)*.5;
            const auto zoom=std::clamp(std::min((pane.right-pane.left-22.)/std::max(high.x-low.x,1.),
                (pane.bottom-pane.top-42.)/std::max(high.y-low.y,1.)),.1,18.);
            symbolZoom[index]=zoom;
            symbolPan[index]={(x-(low.x+high.x)*.5)*zoom,(y-(low.y+high.y)*.5)*zoom};
        }
        InvalidateRect(hwnd,&planView,FALSE);
    }

    std::vector<POINT> SelectionOutline(int tool) const
    {
        if (tool == LassoId)
            return lasso;
        if (tool != EllipseId)
            return {{boxStart.x,boxStart.y},{boxEnd.x,boxStart.y},{boxEnd.x,boxEnd.y},{boxStart.x,boxEnd.y}};
        std::vector<POINT> outline;
        for (int i=0; i<48; ++i) {
            const double angle = i * 6.283185307179586 / 48.;
            outline.push_back({
                std::lround((boxStart.x + boxEnd.x + (boxEnd.x-boxStart.x)*std::cos(angle))*.5),
                std::lround((boxStart.y + boxEnd.y + (boxEnd.y-boxStart.y)*std::sin(angle))*.5)});
        }
        return outline;
    }

    static bool IntersectsSelection(POINT a, POINT b, const std::vector<POINT>& shape, HRGN region)
    {
        if (PtInRegion(region,a.x,a.y) || PtInRegion(region,b.x,b.y))
            return true;
        auto cross = [](POINT p, POINT q, POINT r) {
            return double(q.x-p.x)*(r.y-p.y) - double(q.y-p.y)*(r.x-p.x);
        };
        for (std::size_t i=0; i<shape.size(); ++i) {
            const auto c = shape[i], d = shape[(i+1)%shape.size()];
            if (std::max(a.x,b.x) < std::min(c.x,d.x) || std::max(c.x,d.x) < std::min(a.x,b.x) ||
                std::max(a.y,b.y) < std::min(c.y,d.y) || std::max(c.y,d.y) < std::min(a.y,b.y))
                continue;
            if (cross(a,b,c)*cross(a,b,d)<=0 && cross(c,d,a)*cross(c,d,b)<=0)
                return true;
        }
        return false;
    }

    std::optional<std::size_t> NearestLine(POINT point, bool geometryOnly = false)
    {
        const auto& lines = Plan(symbol);
        std::optional<std::size_t> nearest;
        double distance = 49.;
        for (std::size_t i=0; i<lines.size(); ++i) {
            if (geometryOnly && lines[i].decoration)
                continue;
            const auto a = PlanPixels(lines[i].a,symbol), b = PlanPixels(lines[i].b,symbol);
            const double dx=b.x-a.x, dy=b.y-a.y, length=dx*dx+dy*dy;
            const double t=length ? std::clamp(((point.x-a.x)*dx+(point.y-a.y)*dy)/length,0.,1.) : 0.;
            const double ex=point.x-a.x-dx*t, ey=point.y-a.y-dy*t;
            if (ex*ex+ey*ey < distance) {
                distance=ex*ex+ey*ey;
                nearest=i;
            }
        }
        return nearest;
    }

    void SelectLines(bool extend)
    {
        if (!extend)
            planSelection.clear();
        const auto& lines = Plan(symbol);
        const auto shape = SelectionOutline(drawingTool);
        const bool area = drawingTool == LassoId ? shape.size() >= 3 :
            std::abs(boxEnd.x-boxStart.x)>=4 || std::abs(boxEnd.y-boxStart.y)>=4;
        if (area) {
            const auto region = CreatePolygonRgn(shape.data(),static_cast<int>(shape.size()),ALTERNATE);
            for (std::size_t i=0; i<lines.size(); ++i)
                if (IntersectsSelection(PlanPoint(lines[i].a,symbol),PlanPoint(lines[i].b,symbol),shape,region))
                    planSelection.insert(i);
            DeleteObject(region);
        } else if (const auto nearest = NearestLine(boxEnd)) {
            const auto group = lines[*nearest].group;
            if (!planSelection.count(*nearest))
                planSelection.insert(*nearest);
            else if (group)
                for (std::size_t i=0; i<lines.size(); ++i) {
                    if (lines[i].group==group)
                        planSelection.erase(i);
                }
            else
                planSelection.erase(*nearest);
        }
        std::set<unsigned> selectedGroups;
        for (const auto i : planSelection)
            if (lines[i].group)
                selectedGroups.insert(lines[i].group);
        for (std::size_t i = 0; i < lines.size(); ++i)
            if (selectedGroups.count(lines[i].group))
                planSelection.insert(i);
    }

    std::optional<unsigned> SelectedAnnotation()
    {
        const auto& lines = Plan(symbol);
        std::optional<unsigned> group;
        for (const auto index : planSelection) {
            const auto& line = lines[index];
            if (!line.annotation || !line.group || (group && *group!=line.group))
                return std::nullopt;
            group = line.group;
        }
        return group;
    }

    struct AnnotationExtent { Point2 low, high; };

    std::map<unsigned,AnnotationExtent> AnnotationExtents()
    {
        std::map<unsigned,AnnotationExtent> boxes;
        for (const auto& line : Plan(symbol)) {
            if (!line.annotation || !line.group)
                continue;
            auto& box = boxes.try_emplace(line.group,AnnotationExtent{line.a,line.a}).first->second;
            for (const auto p : {line.a,line.b}) {
                box.low = {std::min(box.low.x,p.x),std::min(box.low.y,p.y)};
                box.high = {std::max(box.high.x,p.x),std::max(box.high.y,p.y)};
            }
        }
        return boxes;
    }

    void UpdateAnnotationSize()
    {
        if (const auto id = SelectedAnnotation()) {
            const auto box = AnnotationExtents().at(*id);
            const auto axes = DrawingAxes(symbol);
            SetWindowTextW(annotationSize,FormatMeasure((box.high.y-box.low.y)*std::abs(axes.y)*1000).c_str());
            SendMessageW(textFill,BM_SETCHECK,Plan(symbol)[*planSelection.begin()].filled ? BST_CHECKED : BST_UNCHECKED,0);
        }
        Layout();
        InvalidateRect(hwnd,nullptr,FALSE);
    }

    void ChangeTextFill()
    {
        const bool filled = SendMessageW(textFill,BM_GETCHECK,0,0)==BST_CHECKED;
        if (drawingTool==TextId) {
            fillNewText=filled;
        } else if (const auto group=SelectedAnnotation()) {
            auto lines=Plan(symbol);
            for (auto& line : lines)
                if (line.group==*group)
                    line.filled=filled;
            planEdits[Key(symbol)].push_back(std::move(lines));
            InvalidateRect(hwnd,&planView,FALSE);
        }
    }

    bool StartAnnotationDrag(POINT mouse)
    {
        const auto boxes = AnnotationExtents();
        for (auto it=boxes.rbegin(); it!=boxes.rend(); ++it) {
            const auto& [id,box] = *it;
            const auto a = PlanPixels(box.low,symbol), b = PlanPixels(box.high,symbol);
            if (mouse.x<a.x-4 || mouse.x>b.x+4 || mouse.y<b.y-4 || mouse.y>a.y+4)
                continue;
            planSelection.clear();
            const auto& lines = Plan(symbol);
            for (std::size_t i=0; i<lines.size(); ++i)
                if (lines[i].group==id)
                    planSelection.insert(i);
            annotationStart = mouse;
            annotationDelta = {};
            movingAnnotation = id;
            SetCapture(hwnd);
            UpdateAnnotationSize();
            return true;
        }
        return false;
    }

    void MoveAnnotation(POINT mouse)
    {
        const auto a=DrawingPoint(annotationStart,false), b=DrawingPoint(mouse,false);
        annotationDelta = {b.x-a.x,b.y-a.y};
        InvalidateRect(hwnd,&planView,FALSE);
    }

    void FinishAnnotationDrag(POINT mouse)
    {
        MoveAnnotation(mouse);
        if (std::abs(mouse.x-annotationStart.x)>2 || std::abs(mouse.y-annotationStart.y)>2) {
            auto lines = Plan(symbol);
            for (auto& line : lines) {
                if (line.group!=*movingAnnotation)
                    continue;
                for (auto* p : {&line.a,&line.b}) {
                    p->x += annotationDelta.x;
                    p->y += annotationDelta.y;
                }
            }
            planEdits[Key(symbol)].push_back(std::move(lines));
        }
        movingAnnotation.reset();
        ReleaseCapture();
        InvalidateRect(hwnd,&planView,FALSE);
    }

    void ResizeAnnotation()
    {
        const auto id = SelectedAnnotation();
        const auto requestedHeight = ReadMeasure(annotationSize);
        if (!id || !requestedHeight || *requestedHeight <= 0 || *requestedHeight > 1e7)
            return;
        const auto box = AnnotationExtents().at(*id);
        const auto axes = DrawingAxes(symbol);
        const auto sourceHeight = (box.high.y-box.low.y)*std::abs(axes.y)*1000;
        if (sourceHeight <= 0)
            return;
        const auto ratio = *requestedHeight/sourceHeight;
        auto lines = Plan(symbol);
        for (auto& line : lines) {
            if (line.group!=*id)
                continue;
            for (auto* p : {&line.a,&line.b}) {
                *p = {box.low.x+(p->x-box.low.x)*ratio,box.low.y+(p->y-box.low.y)*ratio};
            }
        }
        planEdits[Key(symbol)].push_back(std::move(lines));
        UpdateAnnotationSize();
    }

    bool DrawingLineTool() const
    {
        return drawingTool==PencilId || drawingTool==PolylineId || ShapeTool(drawingTool) ||
            drawingTool==AxonAxesId || drawingTool==AxonCircleId;
    }

    bool HasDrawingGesture() const { return pencil || extendSource || !sketchPoints.empty(); }

    void CancelDrawingGesture()
    {
        pencil.reset();
        extendSource.reset();
        sketchPoints.clear();
        if (std::exchange(freehandDragging,false) && GetCapture()==hwnd) ReleaseCapture();
    }

    std::vector<Point2> ShapePath(const std::vector<Point2>& points) const
    {
        if (points.size()<2) return {};
        const auto a=points[0],b=points[1];
        if (drawingTool==Freehand2DId || (drawingTool==Bezier2DId && points.size()<4)) return points;
        if (drawingTool==Rectangle2DId) {
            if (std::abs(a.x-b.x)<1e-9 || std::abs(a.y-b.y)<1e-9) return {};
            return {a,{b.x,a.y},b,{a.x,b.y},a};
        }
        std::vector<Point2> path;
        if (drawingTool==Bezier2DId) {
            constexpr int steps=96;
            path.reserve(steps+1);
            for (int i=0;i<=steps;++i) {
                const double t=double(i)/steps,u=1.-t;
                const double aWeight=u*u*u,bWeight=3*u*u*t,cWeight=3*u*t*t,dWeight=t*t*t;
                const auto c=points[2],d=points[3];
                path.push_back({a.x*aWeight+b.x*bWeight+c.x*cWeight+d.x*dWeight,
                                a.y*aWeight+b.y*bWeight+c.y*cWeight+d.y*dWeight});
            }
            return path;
        }
        Point2 center{(a.x+b.x)*.5,(a.y+b.y)*.5};
        Point2 radii{std::abs(b.x-a.x)*.5,std::abs(b.y-a.y)*.5};
        if (drawingTool==Circle2DId) {
            const auto axes=DrawingAxes(symbol);
            const double x=std::max(std::abs(axes.x),1e-9),y=std::max(std::abs(axes.y),1e-9);
            const auto radius=std::hypot((a.x-b.x)*x,(a.y-b.y)*y);
            center=a;
            radii={radius/x,radius/y};
        }
        if (radii.x<1e-9 || radii.y<1e-9) return {};
        constexpr int steps=120;
        path.reserve(steps+1);
        for (int i=0;i<steps;++i) {
            const auto angle=i*6.283185307179586/steps;
            path.push_back({center.x+radii.x*std::cos(angle),center.y+radii.y*std::sin(angle)});
        }
        path.push_back(path.front());
        return path;
    }

    void CommitShape()
    {
        const auto path=ShapePath(sketchPoints);
        if (path.size()>1) {
            auto lines=Plan(symbol);
            const auto before=lines.size();
            const auto group=nextDrawingGroup;
            for (std::size_t i=1;i<path.size();++i)
                if (std::hypot(path[i].x-path[i-1].x,path[i].y-path[i-1].y)>1e-9)
                    lines.push_back({path[i-1],path[i],group});
            if (lines.size()!=before) {
                ++nextDrawingGroup;
                planEdits[Key(symbol)].push_back(std::move(lines));
                planSelection.clear();
            }
        }
        CancelDrawingGesture();
        InvalidateRect(hwnd,&planView,FALSE);
    }

    void ShapeClick(POINT mouse)
    {
        const bool freehand=drawingTool==Freehand2DId;
        sketchPoints.push_back(DrawingPoint(mouse,!freehand));
        penCursor=mouse;
        if (freehand) {
            freehandDragging=true;
            SetCapture(hwnd);
        } else if (sketchPoints.size()==(drawingTool==Bezier2DId ? 4u : 2u)) CommitShape();
        InvalidateRect(hwnd,&planView,FALSE);
    }

    void SampleFreehand(POINT mouse,bool last=false)
    {
        if (!PtInRect(&planView,mouse)) return;
        const auto distance=std::hypot(mouse.x-penCursor.x,mouse.y-penCursor.y);
        if (distance<(last ? 1. : 2.)) return;
        sketchPoints.push_back(DrawingPoint(mouse,false));
        penCursor=mouse;
        InvalidateRect(hwnd,&planView,FALSE);
    }

    Point2 PenPoint(POINT mouse, bool shift, bool snap)
    {
        const auto point = DrawingPoint(mouse,snap);
        if (pencil && drawingTool==AxonAxesId) {
            const auto delta=Point2{point.x-pencil->x,point.y-pencil->y};
            double best=INFINITY;
            Point2 result=point;
            for (const auto axis : AxonAxes()) {
                const auto length=axis.x*axis.x+axis.y*axis.y;
                if (length<1e-9) continue;
                const auto scale=(delta.x*axis.x+delta.y*axis.y)/length;
                const Point2 p{pencil->x+axis.x*scale,pencil->y+axis.y*scale};
                const auto miss=std::hypot(point.x-p.x,point.y-p.y);
                if (miss<best) { best=miss; result=p; }
            }
            return result;
        }
        if (!pencil || drawingTool==AxonCircleId || (!ortho && !shift))
            return point;
        const auto axes = DrawingAxes(symbol);
        const double x = std::abs(axes.x), y = std::abs(axes.y);
        const auto fixed = ConstrainDirection({pencil->x*x,pencil->y*y},{point.x*x,point.y*y},ortho ? 4 : 8);
        return {fixed.x/x,fixed.y/y};
    }

    std::vector<Line> AxonCircle(Point2 center,Point2 edge,unsigned group) const
    {
        const auto basis=AxonAxes();
        const auto dx=edge.x-center.x, dy=edge.y-center.y;
        const auto det=basis[0].x*basis[1].y-basis[0].y*basis[1].x;
        if (std::abs(det)<.02) return {};
        const auto radius=std::hypot((dx*basis[1].y-dy*basis[1].x)/det,
            (basis[0].x*dy-basis[0].y*dx)/det);
        if (radius<1e-9) return {};
        constexpr int steps=72;
        const auto at=[&](int i) -> Point2 {
            const auto angle=i*6.283185307179586/steps;
            const auto x=radius*std::cos(angle),y=radius*std::sin(angle);
            return {center.x+basis[0].x*x+basis[1].x*y,center.y+basis[0].y*x+basis[1].y*y};
        };
        std::vector<Line> segments;
        segments.reserve(steps);
        for (int i=0;i<steps;++i) segments.push_back({at(i),at((i+1)%steps),group});
        return segments;
    }

    void DrawClick(POINT mouse, bool shift)
    {
        if (ShapeTool(drawingTool)) {
            ShapeClick(mouse);
            return;
        }
        const auto point = PenPoint(mouse,shift,true);
        if (!pencil) {
            pencil = point;
            penCursor = mouse;
            penShift = shift;
            if (drawingTool == PolylineId)
                polylineGroup = nextDrawingGroup++;
        } else if (std::hypot(point.x - pencil->x, point.y - pencil->y) > 1e-9) {
            auto lines = Plan(symbol);
            if (drawingTool==AxonCircleId) {
                auto circle=AxonCircle(*pencil,point,nextDrawingGroup);
                if (circle.empty()) {
                    MessageBoxW(hwnd,L"Incline a vista para desenhar no plano XY.",L"Círculo projetado",MB_ICONINFORMATION);
                    pencil.reset();
                    return;
                }
                ++nextDrawingGroup;
                lines.insert(lines.end(),circle.begin(),circle.end());
            } else lines.push_back({*pencil,point,drawingTool==PolylineId ? polylineGroup : 0});
            planEdits[Key(symbol)].push_back(std::move(lines));
            if (drawingTool == PolylineId)
                pencil = point;
            else
                pencil.reset();
        }
        InvalidateRect(hwnd, &planView, FALSE);
    }

    void ExtendClick(POINT mouse)
    {
        const auto hit = NearestLine(mouse,true);
        if (!hit)
            return;
        auto lines = Plan(symbol);
        if (!extendSource) {
            const auto a = PlanPixels(lines[*hit].a,symbol), b = PlanPixels(lines[*hit].b,symbol);
            const bool first = std::hypot(a.x-mouse.x,a.y-mouse.y) < std::hypot(b.x-mouse.x,b.y-mouse.y);
            extendSource = {*hit,first};
            planSelection = {*hit};
        } else if (*hit != extendSource->first) {
            const auto [source,first] = *extendSource;
            auto& line = lines[source];
            auto& endpoint = first ? line.a : line.b;
            const auto hitPoint = ExtendEndpoint(first ? line.b : line.a,endpoint,lines[*hit]);
            if (!hitPoint) {
                MessageBoxW(hwnd,L"O prolongamento da ponta escolhida não cruza essa linha.",
                    desktop::Tr(L"Estender"),MB_OK | MB_ICONINFORMATION);
                return;
            }
            endpoint = *hitPoint;
            planEdits[Key(symbol)].push_back(std::move(lines));
            extendSource.reset();
            planSelection.clear();
        }
        InvalidateRect(hwnd,&planView,FALSE);
    }

    int HatchRgb() const
    {
        return hatchColor==Ink ? -1 : (GetRValue(hatchColor)<<16) | (GetGValue(hatchColor)<<8) | GetBValue(hatchColor);
    }

    bool ChooseHatchColor(std::optional<int> current = std::nullopt)
    {
        CHOOSECOLORW palette{sizeof(palette)};
        palette.hwndOwner = hwnd;
        palette.Flags = CC_RGBINIT | CC_FULLOPEN;
        palette.lpCustColors = customColors.data();
        palette.rgbResult = !current ? hatchColor :
            *current < 0 ? Ink : RGB(*current>>16,(*current>>8)&255,*current&255);
        if (!ChooseColorW(&palette))
            return false;
        hatchColor = palette.rgbResult;
        return true;
    }

    std::optional<HatchPattern> ChooseHatchPattern()
    {
        const auto menu=CreatePopupMenu();
        if (!menu)
            return std::nullopt;
        constexpr std::array<const wchar_t*,5> names{L"Cor sólida",L"Diagonal",L"Horizontal",L"Vertical",L"Cruzada"};
        for (std::size_t i=0; i<names.size(); ++i)
            AppendMenuW(menu,MF_STRING | (i==static_cast<std::size_t>(hatchPattern) ? MF_CHECKED : MF_UNCHECKED),
                i+1,names[i]);
        RECT where{};
        GetWindowRect(GetDlgItem(hwnd,HatchId),&where);
        const auto chosen=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,where.left,where.bottom,0,hwnd,nullptr);
        DestroyMenu(menu);
        return chosen>0 && chosen<=static_cast<int>(names.size()) ?
            std::optional<HatchPattern>(static_cast<HatchPattern>(chosen-1)) : std::nullopt;
    }

    double HatchTolerance() const
    {
        const auto span=bounds.high-bounds.low;
        return std::max({span.x,span.y,span.z,.001})*.00015;
    }

    void SelectAllDrawing()
    {
        const auto& lines=Plan(symbol);
        for (std::size_t i=0;i<lines.size();++i) planSelection.insert(i);
        InvalidateRect(hwnd,&planView,FALSE);
    }

    static HENHMETAFILE DrawingMetafile(const std::vector<Line>& drawing)
    {
        auto low=drawing.front().a, high=low;
        for (const auto& line : drawing)
            for (const auto p : {line.a,line.b}) {
                low={std::min(low.x,p.x),std::min(low.y,p.y)};
                high={std::max(high.x,p.x),std::max(high.y,p.y)};
            }
        const auto scale=12000./std::max({high.x-low.x,high.y-low.y,1e-8});
        const auto pixel=[&](Point2 p) -> POINT {
            return {LONG(std::lround((p.x-low.x)*scale))+3,LONG(std::lround((high.y-p.y)*scale))+3};
        };
        const auto dc=CreateEnhMetaFileW(nullptr,nullptr,nullptr,L"MagicObject\0Símbolo 2D\0");
        if (!dc) return nullptr;
        const auto color=[](int rgb) {
            return rgb<0 ? RGB(0,0,0) : RGB((rgb>>16)&255,(rgb>>8)&255,rgb&255);
        };
        const auto prev=SelectObject(dc,GetStockObject(NULL_PEN));
        for (const auto& fill : DrawingFills(drawing)) {
            const auto brush=CreateSolidBrush(color(fill.rgb));
            if (!brush) continue;
            const auto previous=SelectObject(dc,brush);
            std::array<POINT,4> points{};
            std::transform(fill.corners.begin(),fill.corners.end(),points.begin(),pixel);
            Polygon(dc,points.data(),static_cast<int>(points.size()));
            SelectObject(dc,previous);
            DeleteObject(brush);
        }
        SelectObject(dc,prev);
        for (const auto& line : drawing) {
            if (line.filled && !line.annotation) continue;
            const auto pen=CreatePen(PS_SOLID,0,color(line.rgb));
            if (!pen) continue;
            const auto previous=SelectObject(dc,pen);
            const auto a=pixel(line.a),b=pixel(line.b);
            MoveToEx(dc,a.x,a.y,nullptr);
            LineTo(dc,b.x,b.y);
            SelectObject(dc,previous);
            DeleteObject(pen);
        }
        return CloseEnhMetaFile(dc);
    }

    void CopyDrawing()
    {
        if (planSelection.empty()) return;
        const auto& lines=Plan(symbol);
        std::vector<Line> selected;
        const auto scale=DrawingAxes(symbol);
        for (const auto index : planSelection) {
            auto line=lines[index];
            for (auto point : {&line.a,&line.b}) {
                point->x*=std::abs(scale.x);
                point->y*=std::abs(scale.y);
            }
            selected.push_back(line);
        }
        GUID id{};
        wchar_t name[40]{};
        std::error_code error;
        const auto folder=std::filesystem::temp_directory_path(error);
        if (error || FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,name,40)) return;
        const auto path=folder/(std::wstring(L"MagicObejct-Simbolo-")+name+L".dxf");
        const auto data=Dxf(selected);
        std::ofstream stream(path,std::ios::binary);
        stream.write(data.data(),static_cast<std::streamsize>(data.size()));
        stream.close();
        if (!stream) {
            MessageBoxW(hwnd,L"Não foi possível preparar o desenho para copiar.",desktop::Tr(L"Copiar desenho"),MB_ICONWARNING);
            return;
        }

        const auto file=path.wstring();
        const auto bytes=sizeof(DROPFILES)+(file.size()+2)*sizeof(wchar_t);
        const auto block=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,bytes);
        if (!block) return;
        auto* payload=static_cast<DROPFILES*>(GlobalLock(block));
        if (!payload) { GlobalFree(block); return; }
        payload->pFiles=sizeof(DROPFILES);
        payload->fWide=TRUE;
        std::copy(file.begin(),file.end(),reinterpret_cast<wchar_t*>(payload+1));
        GlobalUnlock(block);
        const auto metafile=DrawingMetafile(selected);
        bool copied=false, vectorCopied=false;
        if (OpenClipboard(hwnd)) {
            if (EmptyClipboard()) {
                copied=SetClipboardData(CF_HDROP,block)!=nullptr;
                vectorCopied=metafile && SetClipboardData(CF_ENHMETAFILE,metafile)!=nullptr;
            }
            CloseClipboard();
        }
        if (!copied) GlobalFree(block);
        if (metafile && !vectorCopied) DeleteEnhMetaFile(metafile);
        if (vectorCopied) {
            MessageBoxW(hwnd,L"Desenho copiado. No AutoCAD, use Colar especial (PASTESPEC) para tentar converter o vetor em entidades.",
                desktop::Tr(L"Copiar desenho"),MB_ICONINFORMATION);
            return;
        }
        MessageBoxW(hwnd,copied ?
            L"DXF vetorial copiado como arquivo. Cole em uma pasta ou abra o DXF no seu programa CAD." :
            L"Não foi possível acessar a área de transferência.",desktop::Tr(L"Copiar desenho"),
            copied ? MB_ICONINFORMATION : MB_ICONWARNING);
    }

    void TraceDrawingRegion(POINT mouse)
    {
        auto lines=Plan(symbol);
        const auto outline=HatchRegion(lines,DrawingPoint(mouse,false),HatchTolerance(),nextDrawingGroup,HatchPattern::Solid);
        if (outline.empty()) {
            MessageBoxW(hwnd,L"Clique dentro de uma região fechada para traçar o contorno.",L"Varinha mágica",MB_OK);
            return;
        }
        auto group=nextDrawingGroup++;
        const auto first=lines.size();
        std::optional<Point2> previous;
        for (auto edge : outline) {
            if (previous && std::hypot(edge.a.x-previous->x,edge.a.y-previous->y)>1e-9) {
                if (std::hypot(edge.b.x-previous->x,edge.b.y-previous->y)<=1e-9)
                    std::swap(edge.a,edge.b);
                else group=nextDrawingGroup++;
            }
            previous=edge.b;
            edge.group=group;
            edge.decoration=edge.filled=false;
            lines.push_back(edge);
        }
        planSelection.clear();
        for (std::size_t i=first;i<lines.size();++i) planSelection.insert(i);
        planEdits[Key(symbol)].push_back(std::move(lines));
        InvalidateRect(hwnd,&planView,FALSE);
    }

    void EditHatch(unsigned group,int color)
    {
        const auto seed=hatchSeeds.find(group);
        const auto pattern=ChooseHatchPattern();
        if (!pattern || !ChooseHatchColor(color)) return;
        auto lines=Plan(symbol);
        if (seed!=hatchSeeds.end()) {
            auto revised=HatchRegion(lines,seed->second,HatchTolerance(),group,*pattern);
            if (revised.empty()) {
                MessageBoxW(hwnd,L"O contorno da trama atual está aberto.",L"Editar trama",MB_ICONWARNING);
                return;
            }
            lines.erase(std::remove_if(lines.begin(),lines.end(),[&](const auto& line) { return line.group==group; }),lines.end());
            lines.insert(lines.end(),revised.begin(),revised.end());
        }
        for (auto& line : lines)
            if (line.group==group) line.rgb=HatchRgb();
        hatchPattern=*pattern;
        planEdits[Key(symbol)].push_back(std::move(lines));
        planSelection.clear();
        InvalidateRect(hwnd,&planView,FALSE);
    }

    void DrawingMenu(POINT mouse)
    {
        const auto& lines=Plan(symbol);
        const auto hit=NearestLine(mouse);
        const bool hasHatch=hit && lines[*hit].decoration && !lines[*hit].annotation && lines[*hit].group;
        const auto menu=CreatePopupMenu();
        if (!menu) return;
        AppendMenuW(menu,MF_STRING,1,L"Selecionar tudo  ·  Ctrl+A");
        AppendMenuW(menu,MF_STRING|(planSelection.empty() ? MF_GRAYED : 0),2,L"Copiar desenho  ·  Ctrl+C");
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING|(planSelection.empty() ? MF_GRAYED : 0),3,L"Unir linhas");
        AppendMenuW(menu,MF_STRING|(planSelection.empty() ? MF_GRAYED : 0),4,L"Explodir polilinhas");
        AppendMenuW(menu,MF_STRING|(hasHatch ? 0 : MF_GRAYED),5,L"Editar trama…");
        ClientToScreen(hwnd,&mouse);
        const auto action=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,mouse.x,mouse.y,0,hwnd,nullptr);
        DestroyMenu(menu);
        if (action==1) SelectAllDrawing();
        else if (action==2) CopyDrawing();
        else if (action==3 || action==4) SendMessageW(hwnd,WM_COMMAND,action==3 ? JoinId : ExplodeId,0);
        else if (action==5 && hasHatch) EditHatch(lines[*hit].group,lines[*hit].rgb);
    }

    void HatchClick(POINT mouse,bool editOnly=false)
    {
        auto lines=Plan(symbol);
        const auto point=DrawingPoint(mouse,false);
        const auto solid=std::any_of(lines.begin(),lines.end(),[](const auto& line){return line.filled && !line.annotation;});
        if (solid) {
            const auto fills=DrawingFills(lines);
            for (auto it=fills.rbegin(); it!=fills.rend(); ++it) {
                const auto& box=it->corners;
                if (point.y<box[0].y || point.y>box[3].y || box[3].y<=box[0].y)
                    continue;
                const auto t=(point.y-box[0].y)/(box[3].y-box[0].y);
                if (point.x<box[0].x+(box[3].x-box[0].x)*t || point.x>box[1].x+(box[2].x-box[1].x)*t)
                    continue;
                if (std::none_of(lines.begin(),lines.end(),[&](const auto& line) {
                        return line.group==it->group && line.filled && !line.annotation;
                    }))
                    continue;
                EditHatch(it->group,it->rgb);
                return;
            }
        }
        if (const auto index=NearestLine(mouse); index && lines[*index].decoration &&
                !lines[*index].annotation && lines[*index].group) {
            EditHatch(lines[*index].group,lines[*index].rgb);
            return;
        }
        if (editOnly) return;
        const auto span = bounds.high-bounds.low;
        auto hatch = HatchRegion(lines,point,std::max({span.x,span.y,span.z,.001})*.00015,
            nextDrawingGroup,hatchPattern);
        if (hatch.empty()) {
            MessageBoxW(hwnd,L"Clique dentro de uma região fechada pelas linhas do desenho.",L"Trama",MB_OK);
            return;
        }
        hatchSeeds[nextDrawingGroup++]=point;
        for (auto& line : hatch)
            line.rgb=HatchRgb();
        lines.insert(lines.end(),hatch.begin(),hatch.end());
        planEdits[Key(symbol)].push_back(std::move(lines));
        InvalidateRect(hwnd,&planView,FALSE);
    }

    void FormatAnnotation()
    {
        auto font = annotationFont;
        CHOOSEFONTW chooser{sizeof(chooser)};
        chooser.hwndOwner = hwnd;
        chooser.lpLogFont = &font;
        chooser.rgbColors = annotationColor;
        chooser.nSizeMin = 6;
        chooser.nSizeMax = 96;
        chooser.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_EFFECTS | CF_LIMITSIZE |
            CF_SCALABLEONLY | CF_NOVERTFONTS;
        if (ChooseFontW(&chooser)) {
            annotationFont = font;
            annotationColor = chooser.rgbColors;
        }
        SetFocus(textInput);
    }

    void InsertAnnotation(POINT mouse)
    {
        wchar_t label[129]{};
        const int length = GetWindowTextW(textInput,label,129);
        if (!length) {
            SetFocus(textInput);
            return;
        }
        const auto dc = CreateCompatibleDC(nullptr);
        if (!dc)
            return;
        const auto font = CreateFontIndirectW(&annotationFont);
        if (!font) {
            DeleteDC(dc);
            return;
        }
        SelectObject(dc,font);
        SetBkMode(dc,TRANSPARENT);
        SetTextAlign(dc,TA_LEFT | TA_BASELINE);
        const bool path = BeginPath(dc) && TextOutW(dc,0,0,label,length) && EndPath(dc) && FlattenPath(dc);
        const int count = path ? GetPath(dc,nullptr,nullptr,0) : 0;
        if (count > 0) {
            std::vector<POINT> points(count);
            std::vector<BYTE> commands(count);
            if (GetPath(dc,points.data(),commands.data(),count)==count) {
                auto lines = Plan(symbol);
                const auto originalCount = lines.size();
                const auto group = nextDrawingGroup++;
                const int rgb = annotationColor==Ink ? -1 : (GetRValue(annotationColor)<<16) |
                    (GetGValue(annotationColor)<<8) | GetBValue(annotationColor);
                const auto locate = [&](POINT p) { return DrawingPoint({p.x+mouse.x,p.y+mouse.y},false); };
                Point2 anchor{}, previousPoint{};
                for (int i=0; i<count; ++i) {
                    const auto point=locate(points[i]);
                    if (commands[i]==PT_MOVETO)
                        anchor=point;
                    else if ((commands[i] & ~PT_CLOSEFIGURE)==PT_LINETO) {
                        lines.push_back({previousPoint,point,group,rgb,true,true,fillNewText});
                        if (commands[i] & PT_CLOSEFIGURE)
                            lines.push_back({point,anchor,group,rgb,true,true,fillNewText});
                    }
                    previousPoint=point;
                }
                if (lines.size()>originalCount)
                    planEdits[Key(symbol)].push_back(std::move(lines));
            }
        }
        DeleteDC(dc);
        DeleteObject(font);
        InvalidateRect(hwnd,&planView,FALSE);
    }

    void EditPlan(int action)
    {
        const auto key = Key(symbol);
        if (action == DeletePlanId && !planSelection.empty()) {
            const auto& lines = Plan(symbol);
            std::vector<Line> remaining;
            for (std::size_t i=0; i<lines.size(); ++i)
                if (!planSelection.count(i))
                    remaining.push_back(lines[i]);
            planEdits[key].push_back(std::move(remaining));
        } else if (action == UndoId) {
            const auto found = planEdits.find(key);
            if (found != planEdits.end() && !found->second.empty()) {
                found->second.pop_back();
                const auto coverage=coverageEdits.find(key);
                if (coverage!=coverageEdits.end() && found->second.size()<coverage->second.depth)
                    coverageEdits.erase(coverage);
            }
        } else if (action == RestorePlanId) {
            planEdits.erase(key);
            coverageEdits.erase(key);
        } else if ((action == JoinId || action == ExplodeId) && !planSelection.empty()) {
            auto lines = Plan(symbol);
            if (action == ExplodeId) {
                for (const auto i : planSelection) {
                    lines[i].group = 0;
                    if (!lines[i].annotation) {
                        lines[i].filled=false;
                        lines[i].decoration=false;
                    }
                }
            } else {
                std::vector<std::size_t> selected;
                for (const auto index : planSelection)
                    if (!lines[index].filled && !lines[index].annotation) selected.push_back(index);
                const auto span=bounds.high-bounds.low;
                const auto tolerance=std::max({span.x,span.y,span.z,.001})*.0002;
                using Cell=std::pair<long long,long long>;
                struct Endpoint { std::size_t edge; Point2 point; };
                std::map<Cell,std::vector<Endpoint>> cells;
                std::vector<std::size_t> root(selected.size());
                for (std::size_t i=0;i<root.size();++i) root[i]=i;
                const auto find=[&](std::size_t i) {
                    while (i!=root[i]) { root[i]=root[root[i]]; i=root[i]; }
                    return i;
                };
                for (std::size_t i=0;i<selected.size();++i) {
                    const auto& line=lines[selected[i]];
                    for (const auto p : {line.a,line.b}) {
                        const auto x=std::llround(p.x/tolerance),y=std::llround(p.y/tolerance);
                        for (int dx=-1;dx<=1;++dx) for (int dy=-1;dy<=1;++dy) {
                            const auto bucket=cells.find({x+dx,y+dy});
                            if (bucket==cells.end()) continue;
                            for (const auto& neighbor : bucket->second)
                                if (std::hypot(p.x-neighbor.point.x,p.y-neighbor.point.y)<=tolerance)
                                    root[find(i)]=find(neighbor.edge);
                        }
                        cells[{x,y}].push_back({i,p});
                    }
                }
                std::map<std::size_t,std::vector<std::size_t>> components;
                for (std::size_t i=0;i<selected.size();++i) components[find(i)].push_back(selected[i]);
                bool joined=false;
                for (const auto& [id,part] : components) {
                    if (part.size()<2) continue;
                    const auto group=nextDrawingGroup++;
                    for (const auto index : part) lines[index].group=group;
                    joined=true;
                }
                if (!joined) {
                    MessageBoxW(hwnd,L"Selecione dois ou mais segmentos cujas pontas se tocam.",L"Unir linhas",MB_OK);
                    return;
                }
            }
            planEdits[key].push_back(std::move(lines));
        }
        pencil.reset();
        extendSource.reset();
        planSelection.clear();
        if (enlarged && drawingTool == PointerId)
            Layout();
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    struct WireTriangle {
        std::array<Projected,3> points;
        int left,right;
        unsigned char mask;
        bool highlighted;
    };

    static void DrawWires(Canvas& target,const std::vector<WireTriangle>& triangles,
        bool xray=false,bool dashed=false)
    {
        if (!xray)
            std::fill(target.pixels.begin(),target.pixels.end(),0xf7f9fc);
        else for (std::size_t i=0;i<target.pixels.size();++i)
            if (target.owners[i]>=0) {
                const auto c=target.pixels[i];
                target.pixels[i]=((c & 0x00fefefeu)>>1)+((darkTheme ? 0x2e5886u : 0xd9eeffu)&0x00fefefeu)/2u;
            }
        const auto drawTriangle=[&](const WireTriangle& triangle,int top,int bottom) {
            const auto color=triangle.highlighted ? 0x65a8e8u : darkTheme ? 0xaabdceu : 0x52677du;
            for (unsigned edge=0;edge<3;++edge) {
                if (!(triangle.mask&(1u<<edge)))
                    continue;
                const auto a=triangle.points[edge], b=triangle.points[(edge+1)%3];
                const double dx=b.x-a.x,dy=b.y-a.y;
                if (!std::isfinite(dx) || !std::isfinite(dy))
                    continue;
                double lo=0, hi=1;
                const auto limit=[&](double delta,double gap) {
                    if (std::abs(delta)<1e-9)
                        return gap>=0;
                    const auto t=gap/delta;
                    if (delta<0)
                        lo=std::max(lo,t);
                    else
                        hi=std::min(hi,t);
                    return lo<=hi;
                };
                if (!limit(-dx,a.x-triangle.left) || !limit(dx,triangle.right-1-a.x) ||
                    !limit(-dy,a.y) || !limit(dy,target.height-1-a.y))
                    continue;
                const int steps=std::max(1,static_cast<int>(std::ceil(std::max(std::abs(dx),std::abs(dy))*(hi-lo))));
                const double increment=(hi-lo)/steps, length=dashed ? std::hypot(dx,dy) : 0.;
                int first=0,last=steps;
                const auto initialY=a.y+dy*lo, stepY=dy*increment;
                if (std::abs(stepY)>1e-9 && (top || bottom!=target.height)) {
                    const double start=(top-.51-initialY)/stepY,end=(bottom-.49-initialY)/stepY;
                    first=static_cast<int>(std::clamp(std::floor(std::min(start,end)),0.,double(steps+1)));
                    last=static_cast<int>(std::clamp(std::ceil(std::max(start,end)),-1.,double(steps)));
                }
                for (int i=first;i<=last;++i) {
                    const auto t=lo+increment*i;
                    const int x=std::clamp(static_cast<int>(a.x+dx*t+.5),triangle.left,triangle.right-1);
                    const int y=std::clamp(static_cast<int>(a.y+dy*t+.5),0,target.height-1);
                    if (y<top || y>=bottom) continue;
                    const auto pixel=static_cast<std::size_t>(y)*target.width+x;
                    if (xray && a.z+(b.z-a.z)*t<target.depths[pixel]-0.015) {
                        if (!dashed || (int(length*t)/5)%2) continue;
                        target.pixels[pixel]=darkTheme ? 0x758ca7 : 0x7a91a9;
                    } else target.pixels[pixel]=color;
                }
            }
        };
        const unsigned workers=triangles.size()>=60'000 && target.height>=240 ?
            std::min(6u,std::max(1u,std::thread::hardware_concurrency())) : 1u;
        if (workers==1) {
            for (const auto& triangle:triangles) drawTriangle(triangle,0,target.height);
            return;
        }
        const int rows=(target.height+workers-1)/workers;
        std::vector<std::vector<std::size_t>> bins(workers);
        for (std::size_t i=0;i<triangles.size();++i) {
            const auto& p=triangles[i].points;
            const auto row=[&](double y) { return int(std::clamp(y+.5,0.,double(target.height-1)))/rows; };
            const auto first=row(std::min({p[0].y,p[1].y,p[2].y}));
            const auto last=row(std::max({p[0].y,p[1].y,p[2].y}));
            for (int band=first;band<=last;++band) bins[band].push_back(i);
        }
        const auto band=[&](unsigned index) {
            const int top=static_cast<int>(index)*rows,bottom=std::min(top+rows,target.height);
            for (const auto i:bins[index]) drawTriangle(triangles[i],top,bottom);
        };
        std::vector<std::future<void>> jobs;
        for (unsigned i=1;i<workers;++i) jobs.push_back(std::async(std::launch::async|std::launch::deferred,band,i));
        band(0);
        for (auto& job:jobs) job.get();
    }

    static INT_PTR CALLBACK ClayGallery(HWND dialog,UINT message,WPARAM w,LPARAM l)
    {
        static constexpr int first=500,columns=3,rows=6;
        static constexpr int count=static_cast<int>(desktop::ClayPresets.size());
        static_assert(count==columns*rows);
        if (message==WM_INITDIALOG) {
            auto& owner=*reinterpret_cast<Window*>(l);
            desktop::SetDialogTheme(dialog,darkTheme);
            SetWindowTextW(dialog,desktop::Tr(L"Estilos Clay"));
            SetWindowLongPtrW(dialog,DWLP_USER,l);
            RECT area{};
            GetClientRect(dialog,&area);
            constexpr int margin=12,gap=6;
            const int width=(area.right-2*margin-(columns-1)*gap)/columns;
            const int height=(area.bottom-2*margin-(rows-1)*gap)/rows;
            HWND focus=nullptr;
            for (int i=0;i<count;++i) {
                const auto button=CreateWindowW(L"BUTTON",desktop::Tr(desktop::ClayPresets[i].label),
                    WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,margin+(i%columns)*(width+gap),
                    margin+(i/columns)*(height+gap),width,height,dialog,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(first+i)),GetModuleHandleW(nullptr),nullptr);
                SendMessageW(button,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
                if (!focus || (owner.paneClay[owner.clayPane].preset==i)) focus=button;
            }
            SetFocus(focus);
            return FALSE;
        }
        auto* owner=reinterpret_cast<Window*>(GetWindowLongPtrW(dialog,DWLP_USER));
        if (!owner) return FALSE;
        if (message==WM_DRAWITEM && w>=first && w<first+count) {
            const auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
            const int index=static_cast<int>(w)-first;
            const auto dc=item.hDC;
            auto area=item.rcItem;
            const bool selected=owner->paneClay[owner->clayPane].preset==index;
            const bool focused=(item.itemState&ODS_FOCUS)!=0;
            const auto body=darkTheme ? RGB(19,26,36) : RGB(236,243,250);
            SetDCBrushColor(dc,body);
            FillRect(dc,&area,reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            InflateRect(&area,-1,-1);
            const auto tile=darkTheme ? RGB(29,39,52) : RGB(251,253,255);
            desktop::Glass(dc,area,tile,selected || focused ? RGB(93,158,218) :
                (darkTheme ? RGB(62,78,97) : RGB(195,211,227)),10.f,false,focused);
            static constexpr int size=192;
            static const auto images=[] {
                std::array<std::vector<std::uint32_t>,count> source{};
                const auto module=GetModuleHandleW(nullptr);
                const auto resource=FindResourceW(module,MAKEINTRESOURCEW(103),RT_RCDATA);
                const auto block=resource ? LoadResource(module,resource) : nullptr;
                const auto* bytes=static_cast<const char*>(block ? LockResource(block) : nullptr);
                if (!bytes) return source;
                const auto atlas=DecodeProjectImage({bytes,bytes+SizeofResource(module,resource)});
                if (atlas.previewWidth!=columns*size || atlas.previewHeight!=rows*size) return source;
                for (int style=0;style<count;++style) {
                    auto& pixels=source[style];
                    pixels.resize(size*size);
                    for (int y=0;y<size;++y) {
                        const auto at=(style/columns*size+y)*atlas.previewWidth+style%columns*size;
                        std::copy_n(atlas.preview.data()+at,size,pixels.data()+y*size);
                    }
                }
                return source;
            }();
            const int side=std::max(8,std::min({size,static_cast<int>(area.right-area.left)-12,
                static_cast<int>(area.bottom-area.top)-23}));
            if (!images[index].empty()) {
                Gdiplus::Bitmap image(size,size,size*4,PixelFormat32bppRGB,
                    reinterpret_cast<BYTE*>(const_cast<std::uint32_t*>(images[index].data())));
                Gdiplus::Graphics graphics(dc);
                graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
                const Gdiplus::Rect destination((area.left+area.right-side)/2,area.top+4,side,side);
                graphics.DrawImage(&image,destination,0,0,size,size,Gdiplus::UnitPixel);
            }
            area.top+=side+4;
            InflateRect(&area,-3,0);
            SetBkMode(dc,TRANSPARENT);
            SetTextColor(dc,darkTheme ? RGB(232,241,250) : RGB(29,49,74));
            const auto old=SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));
            DrawTextW(dc,desktop::Tr(desktop::ClayPresets[index].label),-1,&area,
                DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
            SelectObject(dc,old);
            return TRUE;
        }
        if (const auto styled=desktop::DialogPalette(dialog,message,w,l)) return styled;
        if (message==WM_CLOSE || (message==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
            DestroyWindow(dialog);
            return TRUE;
        }
        if (message==WM_NCDESTROY) owner->clayGallery=nullptr;
        if (message==WM_COMMAND && LOWORD(w)>=first && LOWORD(w)<first+count) {
            owner->clayPreset=LOWORD(w)-first;
            owner->clayRgb=desktop::ClayPresets[owner->clayPreset].color;
            owner->appearance=Appearance::Materials;
            owner->paneClay[owner->clayPane]={owner->clayPreset,owner->clayRgb};
            owner->studioPanes[owner->clayPane].active=false;
            owner->Layout();
            owner->RefreshQualityAppearance();
            return TRUE;
        }
        return FALSE;
    }

    void ShowClayGallery()
    {
        const auto title=std::wstring(desktop::Tr(L"Galeria de estilos…"))+L" · "+
            desktop::Tr(clayPane==0 ? L"Original" : L"Otimizada");
        if (clayGallery) {
            SetWindowTextW(clayGallery,title.c_str());
            RedrawWindow(clayGallery,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
            SetActiveWindow(clayGallery);
            return;
        }
        struct Template { DLGTEMPLATE header; WORD menu,kind,title; };
        const Template box{{WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|DS_MODALFRAME,
            WS_EX_TOOLWINDOW|WS_EX_CONTROLPARENT,0,0,0,222,330},0,0,0};
        clayGallery=CreateDialogIndirectParamW(GetModuleHandleW(nullptr),&box.header,hwnd,ClayGallery,
            reinterpret_cast<LPARAM>(this));
        if (!clayGallery) return;
        SetWindowTextW(clayGallery,title.c_str());
        RECT owner{},gallery{};
        GetWindowRect(hwnd,&owner);
        GetWindowRect(clayGallery,&gallery);
        MONITORINFO monitor{sizeof(monitor)};
        GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&monitor);
        const auto width=gallery.right-gallery.left,height=gallery.bottom-gallery.top;
        const auto area=monitor.rcWork;
        const auto x=owner.right+width+8<=area.right ? owner.right+8 : owner.right-width-20;
        SetWindowPos(clayGallery,HWND_TOP,std::clamp(x,area.left,std::max(area.left,area.right-width)),
            std::clamp(owner.top+70,area.top,std::max(area.top,area.bottom-height)),0,0,SWP_NOSIZE|SWP_SHOWWINDOW);
    }

    void UpdateQualityLabel()
    {
        SetWindowTextW(quality,appearance==Appearance::Wire ? L"Wireframe" :
            (appearance==Appearance::Materials && paneClay[ClayTarget()].preset!=-2) ? L"Clay" :
            appearance==Appearance::XRay || appearance==Appearance::XRayHidden ? L"Raio X" : desktop::Tr(L"Qualidade"));
    }

    void RefreshQualityAppearance()
    {
        modelGpuScene.reset();
        modelCpuScene.reset();
        UpdateQualityLabel();
        if (clayGallery) RedrawWindow(clayGallery,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
        Redraw();
    }

    struct ViewportMenuRow {
        std::wstring label;
        desktop::Icon icon;
        bool checked, submenu;
    };
    std::vector<ViewportMenuRow> viewportMenuRows;

    static std::vector<std::filesystem::path> StudioPresets()
    {
        wchar_t program[32768]{};
        if (!GetModuleFileNameW(nullptr,program,static_cast<DWORD>(std::size(program)))) return {};
        const auto directory=std::filesystem::path(program).parent_path()/L"HDRI";
        std::error_code error;
        std::vector<std::filesystem::path> paths;
        for (auto it=std::filesystem::directory_iterator(directory,error);
             !error && it!=std::filesystem::directory_iterator(); it.increment(error)) {
            const auto ext=it->path().extension().wstring();
            if (_wcsicmp(ext.c_str(),L".hdr")==0 || _wcsicmp(ext.c_str(),L".exr")==0)
                paths.push_back(it->path());
        }
        std::sort(paths.begin(),paths.end());
        return paths;
    }
    void StartStudioEnvironment(int pane,const std::filesystem::path& path)
    {
        auto& view=studioPanes[pane];
        std::packaged_task<std::shared_ptr<const StudioEnvironment>()> decode([path] {
            return LoadStudioEnvironment(path);
        });
        view.loading=decode.get_future();
        view.status=std::wstring(desktop::Tr(L"Carregando HDRI…"))+L" "+path.filename().wstring();
        view.hdrName=path.stem().wstring();
        std::thread(std::move(decode)).detach();
        SetTimer(hwnd,StudioLoadTimer,35,nullptr);
        Redraw(false);
    }
    void FinishStudioEnvironment()
    {
        bool pending=false,changed=false;
        for (auto& view:studioPanes) {
            if (!view.loading.valid()) continue;
            if (view.loading.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) {
                pending=true;
                continue;
            }
            try {
                view.environment=view.loading.get();
                view.status.clear();
            } catch (const std::exception&) {
                view.status=desktop::Tr(L"Não foi possível carregar o HDRI.");
            }
            changed=true;
        }
        if (!pending) KillTimer(hwnd,StudioLoadTimer);
        if (changed) {
            Layout();
            if (modelGpuScene) modelGpuScene->frame.reset();
            Redraw();
        }
    }
    void ChooseStudioEnvironment(bool custom)
    {
        if (custom) {
            wchar_t file[32768]{};
            OPENFILENAMEW dialog{sizeof(dialog)};
            dialog.hwndOwner=hwnd;
            dialog.lpstrFile=file;
            dialog.nMaxFile=static_cast<DWORD>(std::size(file));
            dialog.lpstrFilter=L"HDRI (*.hdr;*.exr)\0*.hdr;*.exr\0";
            dialog.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_FILEMUSTEXIST;
            if (GetOpenFileNameW(&dialog)) StartStudioEnvironment(ClayTarget(),file);
            return;
        }
        auto paths=StudioPresets();
        const auto menu=CreatePopupMenu();
        if (!menu) return;
        for (std::size_t i=0;i<paths.size();++i)
            AppendMenuW(menu,MF_STRING,i+1,paths[i].stem().c_str());
        if (paths.empty()) AppendMenuW(menu,MF_STRING|MF_GRAYED,0,desktop::Tr(L"Sem predefinições HDRI"));
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING,paths.size()+1,desktop::Tr(L"Iluminação de estúdio"));
        RECT rect{};
        GetWindowRect(studioHdr,&rect);
        const auto choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,rect.left,rect.bottom,0,hwnd,nullptr);
        DestroyMenu(menu);
        if (choice>0 && choice<=paths.size()) StartStudioEnvironment(ClayTarget(),paths[choice-1]);
        else if (choice==paths.size()+1) {
            auto& pane=studioPanes[ClayTarget()];
            pane.loading={};
            pane.hdrName.clear();
            pane.status.clear();
            pane.environment.reset();
            Layout();
            if (modelGpuScene) modelGpuScene->frame.reset();
            Redraw();
        }
    }

    void ViewportMenu()
    {
        const auto target=ClayTarget();
        const auto& selectedStyle=paneClay[target];
        const bool isClay=appearance==Appearance::Materials && selectedStyle.preset!=-2;
        const auto root=CreatePopupMenu();
        const auto menu=CreatePopupMenu();
        const auto renderer=CreatePopupMenu();
        const auto ambiance=CreatePopupMenu();
        const auto clay=CreatePopupMenu();
        if (!root || !menu || !renderer || !clay || !ambiance) {
            DestroyMenu(ambiance);
            DestroyMenu(root);
            DestroyMenu(renderer);
            DestroyMenu(menu);
            DestroyMenu(clay);
            return;
        }
        const auto add=[&](HMENU owner,UINT_PTR id,const wchar_t* text,bool checked=false,
                           desktop::Icon icon=desktop::Icon::None,bool submenu=false) {
            viewportMenuRows.push_back({desktop::Tr(text),icon,checked,submenu});
            AppendMenuW(owner,MF_OWNERDRAW|(submenu ? MF_POPUP : 0),id,
                reinterpret_cast<LPCWSTR>(viewportMenuRows.size()));
        };
        using desktop::Icon;
        add(root,reinterpret_cast<UINT_PTR>(ambiance),L"Ambiente 3D",false,Icon::Environment,true);
        const wchar_t* backgrounds[]{L"Acompanhar o tema",L"Sólido · branco gelo",L"Sólido · grafite",
            L"Gradiente · céu",L"Gradiente · noite",L"Escolher cor sólida…",L"Escolher duas cores…"};
        for (UINT i=0;i<std::size(backgrounds);++i)
            add(ambiance,40+i,desktop::Tr(backgrounds[i]),i==0 && sceneFollowsTheme);
        add(root,21,L"Suavizar bordas",smoothEdges,Icon::Smooth);
        add(root,22,L"Inverter órbita",reverseOrbit,Icon::Orbit);
        AppendMenuW(root,MF_SEPARATOR,0,nullptr);
        add(root,reinterpret_cast<UINT_PTR>(renderer),L"Renderizador",false,Icon::Display,true);
        add(root,reinterpret_cast<UINT_PTR>(menu),L"Qualidade",false,Icon::Layers,true);
        add(renderer,30,desktop::Tr(L"Automático"),previewMode==PreviewMode::Automatic);
        add(renderer,31,L"GPU · Direct3D 11",previewMode==PreviewMode::Gpu);
        add(renderer,32,L"CPU",previewMode==PreviewMode::Cpu);
        add(menu,1,L"Básico · cores sólidas",renderQuality==0);
        add(menu,2,L"Padrão · texturas",renderQuality==1);
        add(menu,3,L"Avançado · bordas suavizadas",renderQuality==2);
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        add(menu,4,L"Materiais do modelo",appearance==Appearance::Materials && !isClay && !studioPanes[target].active);
        if (previewMode!=PreviewMode::Cpu && hardwarePreview.Ready())
            add(menu,16,desktop::Tr(L"Estúdio · PBR"),studioPanes[target].active);
        add(clay,10,desktop::Tr(L"Galeria de estilos…"),isClay && selectedStyle.preset>=0);
        add(clay,15,desktop::Tr(L"Escolher outra cor…"),isClay && selectedStyle.preset<0);
        add(menu,reinterpret_cast<UINT_PTR>(clay),L"Clay · argila",isClay,Icon::None,true);
        add(menu,5,L"Wireframe · malha aramada",appearance==Appearance::Wire);
        add(menu,6,L"Raio X",appearance==Appearance::XRay);
        add(menu,7,L"Raio X · ocultas tracejadas",appearance==Appearance::XRayHidden);
        RECT where{};
        MENUINFO style{sizeof(style),MIM_BACKGROUND|MIM_APPLYTOSUBMENUS};
        const auto brush=CreateSolidBrush(Paper);
        style.hbrBack=brush;
        SetMenuInfo(root,&style);
        GetWindowRect(environment,&where);
        const auto choice=TrackPopupMenu(root,TPM_RETURNCMD,where.left,where.bottom,0,hwnd,nullptr);
        DestroyMenu(root);
        DeleteObject(brush);
        viewportMenuRows.clear();
        if (choice>=30 && choice<=32) {
            ChangePreviewMode(static_cast<PreviewMode>(choice-30));
            return;
        }
        if (choice>=40 && choice<=46) {
            ApplyEnvironment(choice-40);
            SaveViewportSettings();
            return;
        }
        if (choice==21 || choice==22) {
            if (choice==21) { smoothEdges=!smoothEdges; Redraw(); }
            if (choice==22) reverseOrbit=!reverseOrbit;
            SaveViewportSettings();
            return;
        }
        if (!choice)
            return;
        if (choice<=3)
            lastRenderQuality=renderQuality=choice-1;
        else if (choice==4) {
            appearance=Appearance::Materials;
            paneClay[target]={};
            studioPanes[target].active=false;
            Layout();
        }
        else if (choice==5)
            appearance=Appearance::Wire;
        else if (choice==6 || choice==7)
            appearance=choice==6 ? Appearance::XRay : Appearance::XRayHidden;
        else if (choice==16) {
            appearance=Appearance::Materials;
            paneClay[target]={};
            auto& pane=studioPanes[target];
            pane.active=true;
            if (!pane.environment && pane.hdrName.empty() && !pane.loading.valid()) {
                auto paths=StudioPresets();
                const auto neutral=std::find_if(paths.begin(),paths.end(),[](const auto& file) {
                    return file.stem()==L"studio_small_03_1k";
                });
                if (neutral!=paths.end()) StartStudioEnvironment(target,*neutral);
            }
            inspectorTab=7;
            scroll=0;
            Layout();
        }
        else if (choice==10) {
            clayPane=target;
            clayPreset=selectedStyle.preset;
            ShowClayGallery();
            return;
        } else {
            static COLORREF custom[16]{};
            CHOOSECOLORW picker{sizeof(picker)};
            picker.hwndOwner=hwnd;
            picker.rgbResult=RGB((clayRgb>>16)&255,(clayRgb>>8)&255,clayRgb&255);
            picker.lpCustColors=custom;
            picker.Flags=CC_RGBINIT|CC_FULLOPEN;
            if (!ChooseColorW(&picker))
                return;
            clayPreset=-1;
            clayRgb=(GetRValue(picker.rgbResult)<<16)|(GetGValue(picker.rgbResult)<<8)|GetBValue(picker.rgbResult);
            appearance=Appearance::Materials;
            paneClay[target]={clayPreset,clayRgb};
            studioPanes[target].active=false;
            Layout();
        }
        Layout();
        RefreshQualityAppearance();
    }

    void SetOrbit(bool enabled)
    {
        orbitEnabled=enabled;
        orbitTick=GetTickCount64();
        if (enabled) {
            orbitView=activeView;
            CameraFor(orbitView).orientation=0;
            SetTimer(hwnd,OrbitTimer,33,nullptr);
        } else {
            KillTimer(hwnd,OrbitTimer);
        }
        Redraw();
    }

    void OrbitFrame()
    {
        const auto now=GetTickCount64();
        const auto elapsed=std::min<ULONGLONG>(now-orbitTick,100);
        orbitTick=now;
        auto& state=CameraFor(orbitView);
        if (!orbitEnabled || enlarged || cropOpen || transform || state.orientation!=0 || dragging || panning ||
            selecting3D || cameraTicking ||
            IsIconic(hwnd))
            return;
        state.azimuth=std::remainder(state.azimuth+elapsed*.00017,6.283185307179586);
        state.targetAzimuth=state.azimuth;
        image.reset();
        InvalidateRect(hwnd,&view,FALSE);
    }

    COLORREF PickSceneColor(COLORREF initial,bool& accepted)
    {
        static COLORREF custom[16]{};
        CHOOSECOLORW chooser{sizeof(chooser)};
        chooser.hwndOwner=hwnd;
        chooser.rgbResult=initial;
        chooser.lpCustColors=custom;
        chooser.Flags=CC_RGBINIT|CC_FULLOPEN;
        accepted=ChooseColorW(&chooser)!=FALSE;
        return chooser.rgbResult;
    }

    void ApplyEnvironment(unsigned option)
    {
        if (!option) {
            sceneFollowsTheme=true;
            ApplyTheme();
            return;
        }
        const std::array<std::pair<COLORREF,COLORREF>,4> presets{{
            {RGB(245,249,252),RGB(245,249,252)},{RGB(43,49,57),RGB(43,49,57)},
            {RGB(242,249,254),RGB(187,212,234)},{RGB(66,85,106),RGB(28,39,54)}
        }};
        if (option<=4) {
            sceneTop=presets[option-1].first;
            sceneBottom=presets[option-1].second;
        } else {
            bool confirmed=false;
            const auto first=PickSceneColor(sceneTop,confirmed);
            if (!confirmed)
                return;
            const auto second=option==5 ? first : PickSceneColor(sceneBottom,confirmed);
            if (!confirmed)
                return;
            sceneTop=first;
            sceneBottom=second;
        }
        sceneFollowsTheme=false;
        Redraw();
    }

    COLORREF SceneText() const
    {
        return 3*GetRValue(sceneTop)+6*GetGValue(sceneTop)+GetBValue(sceneTop)>1400 ?
            RGB(31,47,66) : RGB(234,243,253);
    }

    void PaintEnvironment(Canvas& frame,bool wire,bool studio=false) const
    {
        for (int y=0;y<frame.height;++y) {
            const double amount=double(y)/std::max(1,frame.height-1);
            const auto mix=[amount](unsigned a,unsigned b){return static_cast<std::uint32_t>(std::lround(a+(double(b)-a)*amount));};
            const auto rgb=(mix(GetRValue(sceneTop),GetRValue(sceneBottom))<<16) |
                (mix(GetGValue(sceneTop),GetGValue(sceneBottom))<<8) | mix(GetBValue(sceneTop),GetBValue(sceneBottom));
            const auto end=static_cast<std::size_t>(y+1)*frame.width;
            if (studio) {
                const auto floor=std::clamp((amount-.54)*2.17,0.,1.);
                const auto light=static_cast<unsigned>(158+42*amount+37*floor*floor*(3.-2.*floor));
                const auto studioRgb=(light<<16)|((light+2)<<8)|(light+5);
                for (int x=0;x<frame.width;++x) {
                    const auto i=end-frame.width+x;
                    const auto pane=Split3D() && x<frame.width/2 ? 0 : 1;
                    const auto& settings=studioPanes[pane];
                    if (frame.owners[i]<0 && !(settings.active && settings.environment && settings.panorama && settings.opacity>0))
                        frame.pixels[i]=settings.active && settings.backdrop ? studioRgb : rgb;
                }
            } else for (auto i=end-frame.width;i<end;++i)
                if (wire ? (frame.pixels[i]&0xffffffu)==0xf7f9fcu : frame.owners[i]<0)
                    frame.pixels[i]=rgb;
        }
    }

    static void CopyPreviewColumns(Canvas& target,const Canvas& source,int left,int edge)
    {
        for (int y=0;y<target.height;++y) {
            const auto at=std::size_t(y)*target.width+left;
            const auto count=edge-left;
            std::copy_n(source.pixels.data()+at,count,target.pixels.data()+at);
            std::copy_n(source.depths.data()+at,count,target.depths.data()+at);
            std::copy_n(source.owners.data()+at,count,target.owners.data()+at);
            std::copy_n(source.materials.data()+at,count,target.materials.data()+at);
        }
    }

    void InvalidateUvScene()
    {
        modelGpuScene.reset();
        modelCpuScene.reset();
        if (uvDraft) {
            uvDraft->retained.reset();
            uvDraft->retainedFrame.reset();
            uvDraft->cpuFrame.reset();
        }
        hardwarePreview.ClearScene();
    }

    void ClearPreviewTextures()
    {
        InvalidateUvScene();
        hardwarePreview.ClearTextures();
    }

    bool PrepareGpuScene(Vec3 center,Vec3 factors,double diagonal,const Surface* checker,bool split,PreviewSceneStyle style={},bool studio=false)
    {
        auto* draft=uvDraft ? &*uvDraft : nullptr;
        const auto limit=(draft ? 256u : 320u)*1024u*1024u/(sizeof(PreviewSceneVertex)*3);
        const auto count=draft ? Count(Source()) : preview.faces+(split ? Count(Source()) : 0);
        if (count>limit) return false;
        std::vector<PreviewSceneVertex> vertices;
        std::vector<PreviewSceneBatch> batches;
        vertices.reserve(count*3);
        const auto color=[](const Surface& surface) {
            const auto byte=[](double value) {return std::uint32_t(std::clamp(value,0.,1.)*255.+.5);};
            return byte(surface.r)|(byte(surface.g)<<8)|(byte(surface.b)<<16);
        };
        const auto flags=[](const Surface* texture,bool selected) {
            return (texture ? 1u|((texture->textureMask&1) ? 2u : 0u) : 0u)|(selected ? 4u : 0u);
        };
        const bool xray=style.mode==PreviewSceneStyle::Mode::XRay || style.mode==PreviewSceneStyle::Mode::XRayHidden;
        const auto append=[&](const std::vector<Piece>& pieces,unsigned pane) {
            const bool studioPane=studio && pane && studioPanes[pane-1].active;
            for (int i=0;i<static_cast<int>(pieces.size());++i) {
                const auto& piece=pieces[i];
                const std::vector<unsigned char>* masks=nullptr;
                if (xray) {
                    auto [entry,inserted]=xrayEdges.try_emplace(&piece);
                    if (inserted) entry->second=magic::StructuralEdges(piece);
                    masks=&entry->second;
                }
                const bool selected=marked.count(i)!=0;
                static const Surface fallback;
                std::optional<int> currentMaterial;
                const Surface* surface=nullptr;
                const Surface* replacement=nullptr;
                const magic::TwinmotionMaps* catalogMaps=nullptr;
                UvTarget* target=nullptr;
                const std::vector<Point2>* projection=nullptr;
                for (std::size_t faceIndex=0;faceIndex<piece.faces.size();++faceIndex) {
                    const auto& face=piece.faces[faceIndex];
                    if (currentMaterial!=face.material) {
                        currentMaterial=face.material;
                        const auto found=model.colors.find(face.material);
                        surface=found==model.colors.end() ? &fallback : &found->second;
                        if (studioPane) {
                            const auto direct=twinMaps.find(face.material);
                            catalogMaps=direct==twinMaps.end() ? nullptr : &direct->second;
                        }
                        if (draft) {
                            const auto match=draft->targets.find({i,face.material});
                            target=match==draft->targets.end() ? nullptr : &match->second;
                            projection=target ? target->PreviewProjection(piece) : nullptr;
                        }
                        replacement=target && checker ? checker :
                            target && draft->replacement ? &*draft->replacement : surface;
                    }
                    const auto* originalTexture=style.mode==PreviewSceneStyle::Mode::Materials &&
                        renderQuality!=0 && face.mapped && !surface->preview.empty() ? surface : nullptr;
                    const auto* editedTexture=target && !replacement->preview.empty() ? replacement : originalTexture;
                    const auto available=[](const Surface& texture) -> const Surface* {
                        return texture.preview.empty() ? nullptr : &texture;
                    };
                    const auto* maps=face.mapped ? catalogMaps : nullptr;
                    const auto base=maps && available(maps->baseColor) ? available(maps->baseColor) :
                        studioPane && face.mapped ? available(*surface) : nullptr;
                    const auto* uniformRoughness=catalogMaps && catalogMaps->roughness.preview.size()==1 ?
                        &catalogMaps->roughness : nullptr;
                    const std::array<const Surface*,3> channels=maps ?
                        std::array{available(maps->normal),available(maps->roughness),available(maps->metallic)} :
                        std::array<const Surface*,3>{nullptr,uniformRoughness,nullptr};
                    if (batches.empty() || batches.back().original!=originalTexture || batches.back().edited!=editedTexture ||
                            batches.back().pane!=pane || batches.back().studioBase!=base || batches.back().studioMaps!=channels)
                        batches.push_back({originalTexture,editedTexture,static_cast<unsigned>(vertices.size()),0,pane,base,channels});
                    batches.back().count+=3;
                    const auto uv=target ? target->projector.Project(piece,target->baseFaces[faceIndex],projection) : face.uv;
                    const auto p=piece.vertices[face.v[0]],q=piece.vertices[face.v[1]],r=piece.vertices[face.v[2]];
                    const auto normal=Unit(Cross(ScaleAxes(q-p,factors),ScaleAxes(r-p,factors)));
                    const auto paint=color(*surface),editedPaint=color(*replacement);
                    unsigned studioMask=base ? 1u : 0u;
                    for (unsigned slot=0;slot<channels.size();++slot)
                        if (channels[slot]) studioMask|=2u<<slot;
                    const auto shaderFlags=flags(originalTexture,selected)|(flags(editedTexture,selected && !target)<<3)|
                        (target ? 64u : 0u)|(masks ? unsigned((*masks)[faceIndex])<<7 : 0u)|(studioMask<<16);
                    for (int corner=0;corner<3;++corner) {
                        const auto at=ScaleAxes(piece.vertices[face.v[corner]]-center,factors)*(1./diagonal);
                        auto n=normal;
                        if (studioPane && face.normals[corner]) {
                            const auto raw=UnpackNormal(face.normals[corner]);
                            const auto adjusted=Unit({raw.x/factors.x,raw.y/factors.y,raw.z/factors.z});
                            if (Dot(adjusted,normal)>0.) n=adjusted;
                        }
                        vertices.push_back({float(at.x),float(at.y),float(at.z),float(n.x),float(n.y),float(n.z),
                            float(face.uv[corner].x),float(-face.uv[corner].y),float(uv[corner].x),float(uv[corner].y),
                            paint,editedPaint,i+1,face.material,shaderFlags});
                    }
                }
            }
        };
        if (draft) append(Source(),0);
        else {
            if (split) append(Source(),1);
            append(preview.mesh,2);
        }
        return hardwarePreview.UploadScene(vertices,std::move(batches));
    }

    void Render3D(Canvas* capture=nullptr,bool referenceFrame=false)
    {
        const int w=(view.right-view.left)/(capture && Split3D() ? 2 : 1);
        const int h=view.bottom-view.top;
        if (w < 1 || h < 1)
            return;
        const auto now=GetTickCount64();
        const auto zooming=[now](const View3D& state) { return state.zoomedAt && now-state.zoomedAt<140; };
        const bool orbiting=orbitEnabled && !cropOpen && !transform && CameraFor(orbitView).orientation==0;
        const bool interacting=!referenceFrame && ((dragging && moved) || gizmoOrbit || cameraTicking || uvDraft ||
            (transform && transform->drag) || orbiting || zooming(CameraFor(0)) || zooming(CameraFor(1)));
        const bool heavy=original>=100'000;
        const auto useClay=[&](int pane) {
            return !capture && !uvDraft && appearance==Appearance::Materials && paneClay[pane].preset!=-2;
        };
        const int singlePane=transform || cropOpen ? 0 : 1;
        const bool clay=Split3D() ? useClay(0) || useClay(1) : useClay(singlePane);
        const bool studio=!capture && !uvDraft && !transform && !cropOpen && appearance==Appearance::Materials &&
            (Split3D() ? studioPanes[0].active || studioPanes[1].active : studioPanes[singlePane].active);
        const bool navigating=heavy && interacting && !transform && !uvDraft && renderQuality==0 &&
            appearance==Appearance::Materials && !clay && !studio &&
            preview.revision==requested.load();
        const bool lightweight=navigating && navigation.revision==preview.revision &&
            navigation.faces*4<=preview.faces*3;
        if (!capture) motionProxy=false;
        // Keep pixel density and mip selection stable when the camera moves.
        const double supersample=std::clamp(std::sqrt(4200000. / (double(w)*h)),1.,2.);
        const double resolution=capture ? std::min(1.,960./std::max(w,h)) :
            uvDraft || (studio && interacting) ? 1. : smoothEdges ? supersample : renderQuality==0 ? .7 : 1.;
        Canvas frameImage(std::max(1,static_cast<int>(w*resolution)),
            std::max(1,static_cast<int>(h*resolution)),true);
        const bool reuseOriginal=!capture && uvFrameDirty && uvSplitFrame && uvDraft && Split3D() && image &&
            image->width==frameImage.width && image->height==frameImage.height;
        if (!capture) cropScreen.reset();
        auto& target=frameImage;
        const bool xray=!capture && preview.revision!=0 && !uvDraft && (appearance==Appearance::XRay || appearance==Appearance::XRayHidden);
        if (xray && (xrayRevision!=requested.load() || xrayNavigationRevision!=navigation.revision)) {
            xrayEdges.clear();
            xrayRevision=requested.load();
            xrayNavigationRevision=navigation.revision;
        }
        const bool gpuAvailable=previewMode != PreviewMode::Cpu && hardwarePreview.Ready();
        const bool useGpu = !xray && gpuAvailable;
        const bool softwareUv=!capture && uvDraft && !useGpu;
        const auto& uvMotionMesh=navigation.revision && navigation.revision==preview.revision
            ? navigation.pieces : preview.mesh;
        const auto uvMotionFaces=&uvMotionMesh==&navigation.pieces ? navigation.faces : preview.faces;
        const bool uvProxy=softwareUv && heavy && (uvDraft->sliderTracking ||
            (dragging && moved) || cameraTicking || orbiting || zooming(CameraFor(0)) || zooming(CameraFor(1))) &&
            MeshReady() && uvMotionMesh.size()==Source().size() && uvMotionFaces && uvMotionFaces<=original/2;
        const bool wire=!capture && appearance==Appearance::Wire && !uvDraft;
        const auto clayStyle=[&](int pane) {
            const auto& value=paneClay[pane];
            return value.preset<0 ? desktop::ClayPreset{nullptr,value.color,.18,0} : desktop::ClayPresets[value.preset];
        };
        using SceneMode=PreviewSceneStyle::Mode;
        const auto sceneStyle=xray ? PreviewSceneStyle{appearance==Appearance::XRayHidden ? SceneMode::XRayHidden : SceneMode::XRay,
                0,0,0,false,darkTheme} : PreviewSceneStyle{};
        auto paneStyles=std::array{sceneStyle,sceneStyle};
        for (int pane=0;pane<2;++pane) {
            if (studio && studioPanes[pane].active) {
                const auto& view=studioPanes[pane];
                paneStyles[pane]={SceneMode::Studio,0x9e9fa3,float(view.degrees*.0174532925199433),
                    view.strength*.01f*std::exp2(view.exposure*.1f),false,darkTheme,view.environment,
                    view.panorama ? view.opacity*.01f : 0.f, view.blur*.075f};
                continue;
            }
            if (!useClay(pane)) continue;
            const auto style=clayStyle(pane);
            paneStyles[pane]={SceneMode::Clay,style.color,float(style.gloss),float(style.metal),style.iridescent};
        }
        std::vector<PreviewTriangle> triangles;
        std::vector<WireTriangle> wireTriangles;
        bool gpuDrawn=false;
        if (!capture && !reuseOriginal) displayProjections={};
        const auto frame = cropOpen ? Measure(model.pieces) : bounds;
        const auto center = (frame.high + frame.low) * .5;
        const auto factors = Factors();
        const auto delta = ScaleAxes(frame.high - frame.low, factors);
        const auto region = cropOpen ? std::optional<Bounds>(CropBounds()) : std::nullopt;
        const auto* checkerMap=uvDraft ? UvChecker(uvDraft->checker) : nullptr;
        const auto diagonal=std::max(std::sqrt(Dot(delta,delta)),1e-8);
        const auto projectionFor=[&](View3D& state,int left,int edge) {
            const int projection=state.orientation;
            constexpr double pi=3.141592653589793;
            const double az=projection==1 ? 0. : projection==2 ? -pi*.5 :
                projection==4 ? pi : projection==5 ? pi*.5 : state.azimuth;
            const double el=projection ? 0. : state.elevation;
            const bool vertical=projection==3 || projection==6;
            const Vec3 right=vertical ? Vec3{1,0,0} : Vec3{std::cos(az),std::sin(az),0};
            const Vec3 toward=vertical ? Vec3{0,0,projection==3 ? 1. : -1.} :
                Vec3{-std::sin(az)*std::cos(el),std::cos(az)*std::cos(el),std::sin(el)};
            if (state.fitDiagonal<=0.) state.fitDiagonal=diagonal;
            const double scale=std::min(edge-left,h-34)*.89*state.zoom/state.fitDiagonal;
            return TransformProjection{right,Cross(right,toward)*(vertical ? -1. : 1.),toward,center,factors,
                {(left+edge)*.5+state.pan.x,h*.54+state.pan.y},diagonal,scale,projection==0};
        };
        const auto paneCamera=[&](const TransformProjection& camera,int left,int edge,bool edited) {
            const auto light=Unit(camera.toward+camera.up*.7-camera.right*.55);
            const auto row=[](Vec3 direction,double value) -> std::array<float,4> {
                return {float(direction.x),float(direction.y),float(direction.z),float(value)};
            };
            const auto scale=camera.scale*diagonal*resolution;
            return PreviewSceneCamera{row(camera.right,2*scale/target.width),row(camera.up,2*scale/target.height),
                row(camera.toward,camera.perspective),{float(2*camera.screen.x*resolution/target.width-1),
                    float(1-2*camera.screen.y*resolution/target.height),float(edited),0.f},
                row(light,0),{},int(left*resolution),int(edge*resolution)};
        };
        if (!capture && uvDraft && useGpu && heavy && !cropOpen && !transform) {
            auto& draft=*uvDraft;
            if (!draft.retained || draft.retainedRevision!=requested.load() || draft.retainedQuality!=renderQuality ||
                draft.retainedChecker!=draft.checker ||
                draft.retainedFactors.x!=factors.x || draft.retainedFactors.y!=factors.y ||
                draft.retainedFactors.z!=factors.z || draft.retainedMarked!=marked) {
                draft.retainedFrame.reset();
                try {
                    draft.retained=PrepareGpuScene(center,factors,diagonal,checkerMap,Split3D());
                } catch (const std::bad_alloc&) { draft.retained=false; }
                draft.retainedRevision=requested.load();
                draft.retainedQuality=renderQuality;
                draft.retainedChecker=draft.checker;
                draft.retainedFactors=factors;
                draft.retainedMarked=marked;
            }
            if (*draft.retained) {
                std::array<PreviewSceneCamera,2> cameras{};
                std::array<PreviewSceneCamera,2> movingCameras{};
                std::array<bool,2> reuse{};
                unsigned moving=0;
                const auto panes=Split3D() ? 2u : 1u;
                const auto& uv=draft.mapping;
                const TextureRotation rotation(static_cast<int>(uv.angle));
                const std::array<float,4> uvTransform{float(rotation.cosine*uv.repeat),float(rotation.sine*uv.repeat),
                    float(.5+uv.offsetU),float(.5+uv.offsetV)};
                const bool sameSize=draft.retainedFrame && draft.retainedFrame->width==target.width &&
                    draft.retainedFrame->height==target.height;
                for (unsigned i=0;i<panes;++i) {
                    const auto left=i ? w/2 : 0,edge=panes==2 && !i ? w/2 : w;
                    auto camera=projectionFor(CameraFor(i),left,edge);
                    displayProjections[i]=camera;
                    const bool edited=panes==1 || i;
                    cameras[i]=paneCamera(camera,left,edge,edited);
                    if (edited) cameras[i].mapping=uvTransform;
                    reuse[i]=sameSize && cameras[i]==draft.retainedCameras[i];
                    if (!reuse[i]) movingCameras[moving++]=cameras[i];
                }
                if (!moving || hardwarePreview.DrawScene(target,movingCameras.data(),moving,8)) {
                    for (unsigned i=0;i<panes;++i)
                        if (reuse[i]) CopyPreviewColumns(target,*draft.retainedFrame,cameras[i].left,cameras[i].edge);
                    PaintEnvironment(target,false);
                    gpuFrame=true;
                    uvFrameDirty=false;
                    uvSplitFrame=false;
                    image=std::make_shared<Canvas>(std::move(frameImage));
                    draft.retainedFrame=image;
                    draft.retainedCameras=cameras;
                    return;
                }
                hardwarePreview.ClearScene();
                draft.retained=false;
                draft.retainedFrame.reset();
            }
        }
        if (!capture && !uvDraft && gpuAvailable && (heavy || clay || xray || studio) && MeshReady() && !cropOpen && !transform && !wire) {
            const bool split=Split3D();
            auto& cache=modelGpuScene ? *modelGpuScene : modelGpuScene.emplace();
            const auto geometryMode=[](SceneMode mode) { return mode==SceneMode::XRayHidden ? SceneMode::XRay : mode; };
            if (cache.requestedRevision!=requested.load() || cache.previewRevision!=preview.revision ||
                cache.quality!=renderQuality || geometryMode(cache.style.mode)!=geometryMode(sceneStyle.mode) ||
                cache.split!=split || cache.marked!=marked ||
                cache.factors.x!=factors.x || cache.factors.y!=factors.y || cache.factors.z!=factors.z) {
                cache={};
                cache.requestedRevision=requested.load();
                cache.previewRevision=preview.revision;
                cache.quality=renderQuality;
                cache.style=sceneStyle;
                cache.split=split;
                cache.factors=factors;
                cache.marked=marked;
                // Release the old upload before allocating the new one.
                hardwarePreview.ClearScene();
                try { cache.ready=PrepareGpuScene(center,factors,diagonal,nullptr,split,sceneStyle,studio); }
                catch (const std::bad_alloc&) { cache.ready=false; }
            }
            if (!(cache.style==sceneStyle)) {
                cache.style=sceneStyle;
                cache.frame.reset();
            }
            if (cache.ready) {
                std::array<PreviewSceneCamera,2> cameras{}, changed{};
                std::array<bool,2> reuse{};
                unsigned count=0;
                const bool sameSize=cache.frame && cache.frame->width==target.width && cache.frame->height==target.height;
                for (unsigned i=0;i<(split ? 2u : 1u);++i) {
                    const int left=i ? w/2 : 0,edge=split && !i ? w/2 : w;
                    const auto camera=projectionFor(CameraFor(i),left,edge);
                    displayProjections[i]=camera;
                    cameras[i]=paneCamera(camera,left,edge,false);
                    cameras[i].pane=split && !i ? 1 : 2;
                    if (studio && studioPanes[cameras[i].pane-1].active) {
                        const auto& settings=studioPanes[cameras[i].pane-1];
                        cameras[i].mapping[0]=float(settings.fov);
                        cameras[i].mapping[1]=settings.panoramaExposure*.1f;
                    }
                    reuse[i]=sameSize && cameras[i]==cache.cameras[i];
                    if (!reuse[i]) changed[count++]=cameras[i];
                }
                if (!count || hardwarePreview.DrawScene(target,changed.data(),count,8,sceneStyle,paneStyles.data())) {
                    for (unsigned i=0;i<(split ? 2u : 1u);++i)
                        if (reuse[i]) CopyPreviewColumns(target,*cache.frame,cameras[i].left,cameras[i].edge);
                    PaintEnvironment(target,false,studio);
                    gpuFrame=true;
                    uvFrameDirty=uvSplitFrame=false;
                    image=std::make_shared<Canvas>(std::move(frameImage));
                    cache.frame=image;
                    cache.cameras=cameras;
                    return;
                }
                cache.ready=false;
                cache.frame.reset();
                hardwarePreview.ClearScene();
            }
        }
        // The original pane is unaffected by UV edits and can survive an independent orbit.
        bool reuseCpuOriginal=false;
        PreviewSceneCamera cpuOriginal{};
        if (softwareUv && Split3D()) {
            auto& edit=*uvDraft;
            const auto camera=projectionFor(CameraFor(0),0,w/2);
            const bool useProxyForOriginal=uvProxy && (viewMode==ViewMode::Linked || orbitView==0 && orbiting ||
                dragView==0 && dragging || zooming(CameraFor(0)) || CameraFor(0).azimuth!=CameraFor(0).targetAzimuth ||
                CameraFor(0).elevation!=CameraFor(0).targetElevation);
            cpuOriginal=paneCamera(camera,0,w/2,false);
            reuseCpuOriginal=edit.cpuFrame && edit.cpuSplit && edit.cpuProxy==useProxyForOriginal &&
                edit.cpuFrame->width==target.width && edit.cpuFrame->height==target.height &&
                edit.cpuRevision==preview.revision && edit.cpuQuality==renderQuality && edit.cpuMarked==marked &&
                edit.cpuFactors.x==factors.x && edit.cpuFactors.y==factors.y && edit.cpuFactors.z==factors.z &&
                (!useProxyForOriginal || edit.cpuNavigationRevision==navigation.revision) &&
                edit.cpuCamera==cpuOriginal;
            motionProxy=useProxyForOriginal;
            displayProjections[0]=camera;
        }
        const bool cacheCpu=!capture && !uvDraft && (!useGpu || xray) && heavy && MeshReady() && !cropOpen && !transform &&
            !wire && (renderQuality!=0 || clay || xray);
        std::array<PreviewSceneCamera,2> cpuCameras{};
        std::array<bool,2> cpuReuse{};
        if (cacheCpu) {
            auto& cache=modelCpuScene ? *modelCpuScene : modelCpuScene.emplace();
            const bool split=Split3D();
            const bool compatible=cache.frame && cache.frame->width==target.width && cache.frame->height==target.height &&
                cache.previewRevision==preview.revision && cache.quality==renderQuality && cache.style==sceneStyle && cache.marked==marked &&
                cache.split==split && cache.factors.x==factors.x && cache.factors.y==factors.y && cache.factors.z==factors.z;
            for (unsigned i=0;i<(split ? 2u : 1u);++i) {
                const int left=i ? w/2 : 0,edge=split && !i ? w/2 : w;
                const auto camera=projectionFor(CameraFor(i),left,edge);
                displayProjections[i]=camera;
                cpuCameras[i]=paneCamera(camera,left,edge,false);
                cpuReuse[i]=compatible && cache.cameras[i]==cpuCameras[i];
            }
        }
        std::vector<Projected> projected;
        std::vector<Vec3> draft;
        auto render = [&](const std::vector<Piece>& pieces, int left, int edge, bool editUv,bool copyPass=false,
                          bool proxy=false) {
            auto& camera=CameraFor(left ? 1 : 0);
            auto current=camera;
            auto& state=capture ? current : camera;
            const int projection=state.orientation;
            const auto viewCamera=projectionFor(state,left,edge);
            const auto& right=viewCamera.right;
            const auto& up=viewCamera.up;
            const auto& toward=viewCamera.toward;
            const Vec3 light=Unit(toward+up*.7-right*.55);
            const int pane=Split3D() ? (left ? 1 : 0) : singlePane;
            const bool clay=useClay(pane);
            const auto style=clayStyle(pane);
            const Vec3 half=clay ? Unit(light+toward) : toward;
            const auto clipLeft=static_cast<int>(left*resolution),clipRight=static_cast<int>(edge*resolution);
            const bool placePiece=transform.has_value();
            if (!capture) displayProjections[left ? 1 : 0]=viewCamera;
            if (placePiece && (!transform->copy || transform->pane==(left ? 1 : 0)))
                transformProjection=viewCamera;
            auto project = [&](Vec3 v) { return viewCamera.Point(v); };
            if (region) {
                if (projection == 3) {
                    const auto lo = project(frame.low), hi = project(frame.high);
                    cropScreen = {lo.x + view.left, hi.x + view.left, hi.y + view.top, lo.y + view.top};
                }
                const auto box = *region;
                for (int i = 0; i < 8; ++i) {
                    const auto p = project({i & 1 ? box.high.x : box.low.x, i & 2 ? box.high.y : box.low.y,
                        i & 4 ? box.high.z : box.low.z});
                    projectedCage[i] = {static_cast<LONG>(p.x), static_cast<LONG>(p.y)};
                }
            }
            for (int i = 0; i < static_cast<int>(pieces.size()); ++i) {
                // A previous projected edit can overwrite the original UVs in the proxy.
                // Use the exact source for that piece when the user returns to Original UV.
                const auto full=proxy && editUv ? FullPieceIndex(i) : std::size_t{};
                const auto saved=proxy && editUv ? textureEdits.lower_bound({full,INT_MIN}) : textureEdits.end();
                const bool pieceProxy=proxy && !(editUv && uvDraft->mapping.projection==magic::UvProjection::Original &&
                    saved!=textureEdits.end() && saved->first.first==full);
                const auto& item=proxy && !pieceProxy ? Source()[i] : pieces[i];
                const bool excluded = region && !PieceInRegion(item, *region);
                const bool affected=placePiece && transform->Affects(i);
                if (copyPass && !affected)
                    continue;
                const bool moving=affected && (!transform->copy || copyPass);
                projected.clear();
                projected.reserve(item.vertices.size());
                draft.clear();
                if (moving) draft.reserve(item.vertices.size());
                for (const auto& v : item.vertices) {
                    if (moving)
                        draft.push_back(DraftVertex(v));
                    auto p = project(moving ? draft.back() : v);
                    p.x *= resolution;
                    p.y *= resolution;
                    projected.push_back(p);
                }
                const auto& vertices=moving ? draft : item.vertices;
                const bool markedPiece=placePiece ? moving : marked.count(i)!=0;
                const std::vector<unsigned char>* xrayMasks=nullptr;
                if (xray) {
                    auto [stored,newPiece]=xrayEdges.try_emplace(&item);
                    if (newPiece) stored->second=magic::StructuralEdges(item);
                    xrayMasks=&stored->second;
                }
                std::size_t faceIndex=0;
                std::optional<int> previousMaterial;
                const Surface* material=nullptr;
                const UvTarget* uvTarget=nullptr;
                const std::vector<Point2>* uvProjection=nullptr;
                static const Surface gray{.91,.92,.94},fallback;
                for (const auto& f : item.faces) {
                    const auto index=faceIndex++;
                    const auto a=f.v[0], b=f.v[1], c=f.v[2];
                    const auto &p=projected[a],&q=projected[b],&r=projected[c];
                    if (std::max({p.x,q.x,r.x})<clipLeft || std::min({p.x,q.x,r.x})>=clipRight ||
                            std::max({p.y,q.y,r.y})<0 || std::min({p.y,q.y,r.y})>=target.height)
                        continue;
                    // Clay triangles outside all sample centers cannot contribute a pixel.
                    if (clay && !useGpu &&
                            (std::ceil(std::min({p.x,q.x,r.x})-.5)>std::floor(std::max({p.x,q.x,r.x})-.5) ||
                             std::ceil(std::min({p.y,q.y,r.y})-.5)>std::floor(std::max({p.y,q.y,r.y})-.5)))
                        continue;
                    const auto normal = Unit(Cross(ScaleAxes(vertices[b] - vertices[a], factors),
                        ScaleAxes(vertices[c] - vertices[a], factors)));
                    const double shade = excluded ? .88 + .12 * std::abs(Dot(normal, light)) :
                        .55 + .45 * std::abs(Dot(normal, light));
                    if (previousMaterial!=f.material) {
                        const auto found=model.colors.find(f.material);
                        material=found==model.colors.end() ? &fallback : &found->second;
                        previousMaterial=f.material;
                        if (editUv && uvDraft) {
                            const auto match=uvDraft->targets.find({i,f.material});
                            uvTarget=match==uvDraft->targets.end() ? nullptr : &match->second;
                            uvProjection=uvTarget && !pieceProxy ? match->second.PreviewProjection(item) : nullptr;
                        }
                    }
                    const bool edited=uvTarget!=nullptr;
                    const bool highlight = !capture && !cropOpen && !edited && markedPiece;
                    const auto& color = edited && checkerMap ? *checkerMap :
                        edited && uvDraft->replacement ? *uvDraft->replacement :
                        excluded ? gray : *material;
                    auto channel = [shade](double x) { return static_cast<std::uint32_t>(std::clamp(x * shade * 255, 0., 255.)); };
                    const auto rgb=clay && !excluded ? desktop::ClayShade(style,normal,toward,light,half) :
                        (channel(color.r)<<16)|(channel(color.g)<<8)|channel(color.b);
                    const PreviewTriangle triangle{{p,q,r},
                        edited ? uvTarget->projector.Map(item,pieceProxy ? f : uvTarget->baseFaces[index],uvProjection) : f.uv,
                        !wire && !xray && !clay && (edited || ((capture || renderQuality!=0) && f.mapped)) &&
                            !excluded && !color.preview.empty() ? &color : nullptr,
                        shade,rgb,i,f.material,clipLeft,clipRight,highlight};
                    if (wire || xray) {
                        const unsigned char mask=xrayMasks ? (*xrayMasks)[index] :
                            editUv && cleanMesh && i<static_cast<int>(preview.structural.size()) &&
                            index<preview.structural[i].size() ? preview.structural[i][index] : 7u;
                        if (mask) wireTriangles.push_back({{p,q,r},clipLeft,clipRight,mask,highlight});
                    }
                    if (useGpu)
                        triangles.push_back(triangle);
                    else
                        triangle.Draw(target);
                }
            }
        };
        if (capture) {
            render(Source(),0,w,false);
        } else if (transform && !transform->copy) {
            render(Source(),0,w,false);
        } else if (cropOpen) {
            render(model.pieces, 0, w,false);
        } else {
            const auto& movingMesh=lightweight ? navigation.pieces : preview.mesh;
            if (Split3D() && !cpuReuse[0] && !reuseCpuOriginal && (!reuseOriginal || softwareUv)) {
                if (!softwareUv) motionProxy=navigating && (lightweight ? navigation.faces : preview.faces)<=original/2;
                render(motionProxy ? (softwareUv ? uvMotionMesh : movingMesh) : Source(),0,w/2,false);
            }
            if (!cpuReuse[Split3D() ? 1 : 0])
                render(uvDraft ? (uvProxy ? uvMotionMesh : Source()) : movingMesh,Split3D() ? w/2 : 0,w,true,false,uvProxy);
            if (transform && transform->copy) {
                if (Split3D())
                    render(Source(),0,w/2,false,true);
                render(preview.mesh,Split3D() ? w/2 : 0,w,true,true);
            }
        }
        if (useGpu)
            gpuDrawn = hardwarePreview.Draw(target,triangles,8,reuseOriginal && gpuFrame);
        if (useGpu && !gpuDrawn)
            for (const auto& triangle : triangles)
                triangle.Draw(target);
        if (wire || xray)
            DrawWires(target,wireTriangles,xray,appearance==Appearance::XRayHidden);
        if (capture) {
            for (std::size_t i=0;i<target.pixels.size();++i)
                target.pixels[i]=target.owners[i]<0 ? 0xffffffffu : 0xff000000u|target.pixels[i];
            *capture=std::move(frameImage);
        } else {
            if (reuseCpuOriginal)
                CopyPreviewColumns(target,*uvDraft->cpuFrame,0,cpuOriginal.edge);
            else if (reuseOriginal && !softwareUv) {
                // Only the edited pane changed. Preserve original color, depth and picking data.
                CopyPreviewColumns(target,*image,0,static_cast<int>((w/2)*resolution));
            }
            for (unsigned i=0;i<cpuReuse.size();++i)
                if (cpuReuse[i]) CopyPreviewColumns(target,*modelCpuScene->frame,cpuCameras[i].left,cpuCameras[i].edge);
            PaintEnvironment(target,wire);
            gpuFrame=gpuDrawn;
            image=std::make_shared<Canvas>(std::move(frameImage));
            uvFrameDirty=false;
            uvSplitFrame=uvDraft.has_value() && Split3D();
            if (cacheCpu) {
                auto& cache=*modelCpuScene;
                cache.frame=image;
                cache.cameras=cpuCameras;
                cache.previewRevision=preview.revision;
                cache.quality=renderQuality;
                cache.style=sceneStyle;
                cache.marked=marked;
                cache.split=Split3D();
                cache.factors=factors;
            }
            if (softwareUv) {
                auto& edit=*uvDraft;
                edit.cpuFrame=image;
                edit.cpuCamera=cpuOriginal;
                edit.cpuFactors=factors;
                edit.cpuMarked=marked;
                edit.cpuRevision=preview.revision;
                edit.cpuNavigationRevision=navigation.revision;
                edit.cpuQuality=renderQuality;
                edit.cpuProxy=motionProxy;
                edit.cpuSplit=Split3D();
            }
        }
    }

    std::optional<std::pair<int,int>> gizmoPress;
    POINT gizmoStart{};
    bool gizmoOrbit=false;

    struct GizmoPoint { int direction; double x,y,depth; };

    std::array<GizmoPoint,6> CameraGizmo(const TransformProjection& projection, RECT pane) const
    {
        std::array<GizmoPoint,6> points{};
        const double x = pane.right - 36., y = pane.top + 62.;
        const Vec3 axes[]{{1,0,0},{0,1,0},{0,0,1}};
        for (int i=0;i<6;++i) {
            const auto axis = axes[i%3] * (i<3 ? 1. : -1.);
            points[i] = {i,x+24.*Dot(axis,projection.right),y-24.*Dot(axis,projection.up),Dot(axis,projection.toward)};
        }
        std::stable_sort(points.begin(),points.end(),[](auto a,auto b) { return a.depth<b.depth; });
        return points;
    }

    void PaintCameraGizmos(HDC dc) const
    {
        if (cropOpen) return;
        const Gdiplus::Color colors[]{Gdiplus::Color(255,235,78,101),Gdiplus::Color(255,137,186,72),
            Gdiplus::Color(255,74,145,233)};
        Gdiplus::Graphics graphics(dc);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        for (int i=0;i<2;++i) {
            const auto pane = PreviewPane(i);
            if (!displayProjections[i] || pane.right-pane.left<110 || pane.bottom-pane.top<110) continue;
            if (gizmoOrbit && gizmoPress && gizmoPress->first==i) {
                const Gdiplus::RectF ring(float(pane.right-68),float(pane.top+30),64.f,64.f);
                Gdiplus::SolidBrush shade(Gdiplus::Color(42,255,255,255));
                Gdiplus::Pen outline(Gdiplus::Color(175,255,255,255),1.5f);
                graphics.FillEllipse(&shade,ring);
                graphics.DrawEllipse(&outline,ring);
            }
            const auto points = CameraGizmo(*displayProjections[i],pane);
            for (const auto& p : points) {
                Gdiplus::Pen pen(colors[p.direction%3],1.5f);
                if (p.direction<3)
                    graphics.DrawLine(&pen,float(pane.right-36),float(pane.top+62),float(p.x),float(p.y));
                const auto size = p.direction<3 ? 17.f : 12.f;
                Gdiplus::SolidBrush fill(p.direction<3 ? colors[p.direction] :
                    Gdiplus::Color(80,colors[p.direction%3].GetR(),colors[p.direction%3].GetG(),colors[p.direction%3].GetB()));
                const Gdiplus::RectF dot(float(p.x)-size*.5f,float(p.y)-size*.5f,size,size);
                graphics.FillEllipse(&fill,dot);
                if (p.direction>=3) graphics.DrawEllipse(&pen,dot);
                if (p.direction<3) {
                    const wchar_t label[]{wchar_t(L'X'+p.direction),L'\0'};
                    Gdiplus::Font font(L"Segoe UI",10.f,Gdiplus::FontStyleBold,Gdiplus::UnitPixel);
                    Gdiplus::SolidBrush ink(Gdiplus::Color(255,20,28,42));
                    Gdiplus::StringFormat format;
                    format.SetAlignment(Gdiplus::StringAlignmentCenter);
                    format.SetLineAlignment(Gdiplus::StringAlignmentCenter);
                    graphics.DrawString(label,1,&font,dot,&format,&ink);
                }
            }
        }
    }

    std::optional<std::pair<int,int>> HitCameraGizmo(POINT mouse)
    {
        if (cropOpen || enlarged || !PtInRect(&view,mouse)) return std::nullopt;
        for (int i=0;i<2;++i) {
            const auto pane = PreviewPane(i);
            if (!displayProjections[i] || pane.right-pane.left<110 || pane.bottom-pane.top<110 ||
                    !PtInRect(&pane,mouse)) continue;
            const auto points = CameraGizmo(*displayProjections[i],pane);
            for (auto point=points.rbegin();point!=points.rend();++point) {
                const double dx=mouse.x-point->x,dy=mouse.y-point->y;
                if (dx*dx+dy*dy<=81.) {
                    constexpr int views[]{2,1,3,5,4,6};
                    constexpr int opposite[]{0,4,5,6,1,2,3};
                    const auto axisView=views[point->direction];
                    const auto orientation=CameraFor(i).orientation;
                    return std::pair{i,axisView==orientation ? opposite[orientation] : axisView};
                }
            }
            const auto dx=mouse.x-(pane.right-36),dy=mouse.y-(pane.top+62);
            if (dx*dx+dy*dy<=32*32) return std::pair{i,-1};
        }
        return std::nullopt;
    }

    void PaintPreviewAxes(HDC dc)
    {
        const auto origin=imported ? ExportOrigin() : Vec3{};
        const auto span=bounds.high-bounds.low;
        const double size=std::max({span.x,span.y,span.z,.001});
        const auto marker=transform ? (transform->mode==TransformMode::Rotate ? transform->pivot :
            DraftVertex(transform->origin)) : PivotAt(TransformBounds());
        for (int i=0;i<2;++i) {
            if (!displayProjections[i])
                continue;
            const auto& camera=*displayProjections[i];
            const auto pane=PreviewPane(i);
            const int state=SaveDC(dc);
            IntersectClipRect(dc,pane.left+1,pane.top+24,pane.right-1,pane.bottom-1);
            const auto p=[&](Vec3 point) {
                const auto q=camera.Point(point);
                return POINT{view.left+static_cast<LONG>(std::lround(q.x)),
                    view.top+static_cast<LONG>(std::lround(q.y))};
            };
            const auto line=[&](POINT a,POINT b) {
                MoveToEx(dc,a.x,a.y,nullptr);
                LineTo(dc,b.x,b.y);
            };
            if (showGrid) {
                const auto groundLine=[&](POINT a,POINT b) {
                    const int span=std::max(std::abs(b.x-a.x),std::abs(b.y-a.y));
                    if (span<1)
                        return;
                    const int step=std::max(4,span/1600);
                    for (int t=0;t<span;t+=step) {
                        const auto x=a.x+std::lround(double(t)*(b.x-a.x)/span);
                        const auto y=a.y+std::lround(double(t)*(b.y-a.y)/span);
                        if (x<pane.left || x>=pane.right || y<pane.top || y>=pane.bottom)
                            continue;
                        const auto ix=(x-view.left)*image->width/(view.right-view.left);
                        const auto iy=(y-view.top)*image->height/(view.bottom-view.top);
                        if (image->owners[iy*image->width+ix]<0)
                            SetPixelV(dc,x,y,RGB(158,166,192));
                    }
                };
                for (int k=-4;k<=4;++k) {
                    const double offset=size*k*.25;
                    groundLine(p(origin+Vec3{-size,offset,0}),p(origin+Vec3{size,offset,0}));
                    groundLine(p(origin+Vec3{offset,-size,0}),p(origin+Vec3{offset,size,0}));
                }
            }
            const POINT zero=p(origin);
            const Vec3 axes[]{{size*.32,0,0},{0,size*.32,0},{0,0,size*.32}};
            const COLORREF colors[]{RGB(185,55,61),RGB(37,113,79),RGB(34,92,163)};
            constexpr const wchar_t* labels[]{L"X",L"Y",L"Z"};
            for (int axis=0;axis<3;++axis) {
                const auto end=p(origin+axes[axis]);
                if (std::abs(end.x-zero.x)+std::abs(end.y-zero.y)<4)
                    continue;
                const auto pen=CreatePen(PS_SOLID,1,colors[axis]);
                const auto previous=SelectObject(dc,pen);
                line(zero,end);
                SelectObject(dc,previous);
                DeleteObject(pen);
                Text(dc,labels[axis],{end.x+3,end.y-8,end.x+20,end.y+9},smallFont,colors[axis]);
            }
            Box(dc,{zero.x-2,zero.y-2,zero.x+3,zero.y+3},Paper,Muted,5);
            const auto pivot=p(marker);
            Box(dc,{pivot.x-4,pivot.y-4,pivot.x+5,pivot.y+5},Paper,Accent,9);
            if (selecting3D && i==selectionPane) {
                const auto points=SelectionOutline(selection3DMode==3 ? LassoId : selection3DMode==2 ? EllipseId : SelectToolId);
                if (points.size()>=2) {
                    const auto pen=CreatePen(PS_DOT,1,Accent);
                    const auto previous=SelectObject(dc,pen);
                    const auto brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
                    Polygon(dc,points.data(),static_cast<int>(points.size()));
                    SelectObject(dc,brush);
                    SelectObject(dc,previous);
                    DeleteObject(pen);
                }
            }
            RestoreDC(dc,state);
        }
    }

    void PaintSymbols(HDC dc)
    {
        const auto pen = CreatePen(PS_SOLID, 1, Ink);
        const auto activePen = CreatePen(PS_SOLID, 2, Accent);
        const auto prevPen = SelectObject(dc, pen);
        const wchar_t* symbolNames[]{desktop::Tr(L"Planta"),desktop::Tr(L"Frontal"),desktop::Tr(L"Lateral")};
        const bool showProposal=!enlarged && !editing && AssistantPanel() && Ready() && pendingDrawing &&
            DrawingMatches(pendingDrawing->before,drawingVariant);
        for (int index=0;index<4;++index) {
            const auto projection = static_cast<Symbol>(index);
            if (enlarged && projection != symbol)
                continue;
            const bool active = projection == symbol;
            const auto pane = SymbolPane(projection);
            Box(dc, pane, Paper, active ? Accent : Border);
            const bool axon=projection==AxonSymbol;
            const auto title=axon ? std::wstring(isometric ? desktop::Tr(L"Isométrica") : desktop::Tr(L"Axonométrica")) :
                std::wstring(symbolNames[index])+(showProposal ? L" · proposta" : L"");
            if (axon) {
                const auto gizmo=AxonGizmo();
                desktop::Glass(dc,gizmo,Selected,Border,7.f,true);
                const auto center=POINT{(gizmo.left+gizmo.right)/2,(gizmo.top+gizmo.bottom)/2};
                constexpr COLORREF colors[]{RGB(215,62,73),RGB(35,142,81),RGB(53,113,216)};
                const auto basis=AxonAxes();
                for (int axis=0;axis<3;++axis) {
                    const auto axisPen=CreatePen(PS_SOLID,2,colors[axis]);
                    const auto previous=SelectObject(dc,axisPen);
                    MoveToEx(dc,center.x,center.y,nullptr);
                    LineTo(dc,center.x+LONG(9*basis[axis].x),center.y-LONG(9*basis[axis].y));
                    SelectObject(dc,previous);
                    DeleteObject(axisPen);
                }
            }
            Text(dc,title,{pane.left+9,pane.top+4,axon ? AxonGizmo().left-3 : pane.right-8,pane.top+24},
                smallFont, active ? Accent : Ink);
            const int clip = SaveDC(dc);
            IntersectClipRect(dc, pane.left + 1, pane.top + 25, pane.right - 1, pane.bottom - 1);
            if (axon && !Ready()) { RestoreDC(dc,clip); continue; }
            const auto& segments=showProposal ? pendingDrawing->after[index] : Plan(projection);
            const auto shifted = [&](Point2 point,unsigned group) {
                if (active && movingAnnotation && group==*movingAnnotation)
                    point = {point.x+annotationDelta.x,point.y+annotationDelta.y};
                return point;
            };
            const auto locate=[&](Point2 point,unsigned group) {
                return PlanPoint(shifted(point,group),projection);
            };
            SelectObject(dc,GetStockObject(NULL_PEN));
            for (const auto& fill : DrawingFills(segments)) {
                std::array<POINT,4> points{};
                for (std::size_t i=0; i<points.size(); ++i)
                    points[i]=locate(fill.corners[i],fill.group);
                const auto color = fill.rgb<0 ? Ink : RGB(fill.rgb>>16,(fill.rgb>>8)&255,fill.rgb&255);
                const auto brush = CreateSolidBrush(color);
                const auto previousBrush = SelectObject(dc,brush);
                Polygon(dc,points.data(),static_cast<int>(points.size()));
                SelectObject(dc,previousBrush);
                DeleteObject(brush);
            }
            const auto rgba=[](COLORREF color) {
                return Gdiplus::Color(255,GetRValue(color),GetGValue(color),GetBValue(color));
            };
            std::optional<Gdiplus::Graphics> smooth;
            if (enlarged) {
                smooth.emplace(dc);
                smooth->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            }
            Gdiplus::Pen smoothPen(rgba(Ink),1.15f);
            for (std::size_t i = 0; i < segments.size(); ++i) {
                const auto& segment = segments[i];
                const bool marked = editing && active && planSelection.count(i);
                if (segment.filled && !segment.annotation && !marked)
                    continue;
                if (smooth) {
                    const auto color=marked ? Accent : segment.rgb<0 ? Ink :
                        RGB(segment.rgb>>16,(segment.rgb>>8)&255,segment.rgb&255);
                    smoothPen.SetColor(rgba(color));
                    smoothPen.SetWidth(marked ? 2.f : 1.15f);
                    const auto a=PlanPixels(shifted(segment.a,segment.group),projection);
                    const auto b=PlanPixels(shifted(segment.b,segment.group),projection);
                    smooth->DrawLine(&smoothPen,float(a.x),float(a.y),float(b.x),float(b.y));
                    continue;
                }
                const auto colored = !marked && segment.rgb >= 0 ? CreatePen(PS_SOLID,1,
                    RGB(segment.rgb>>16,(segment.rgb>>8)&255,segment.rgb&255)) : nullptr;
                SelectObject(dc, marked ? activePen : colored ? colored : pen);
                const auto a = locate(segment.a,segment.group), b = locate(segment.b,segment.group);
                MoveToEx(dc, a.x, a.y, nullptr);
                LineTo(dc, b.x, b.y);
                if (colored) {
                    SelectObject(dc,pen);
                    DeleteObject(colored);
                }
            }
            if (smooth && active && !sketchPoints.empty() && ShapeTool(drawingTool)) {
                auto points=sketchPoints;
                if (drawingTool!=Freehand2DId) points.push_back(DrawingPoint(penCursor,true));
                const auto path=ShapePath(points);
                smoothPen.SetColor(rgba(Accent));
                smoothPen.SetWidth(1.6f);
                for (std::size_t k=1;k<path.size();++k) {
                    const auto a=PlanPixels(path[k-1],projection),b=PlanPixels(path[k],projection);
                    smooth->DrawLine(&smoothPen,float(a.x),float(a.y),float(b.x),float(b.y));
                }
            }
            smooth.reset();
            if (enlarged && active && pencil) {
                const auto a = PlanPoint(*pencil, projection);
                const auto point=PenPoint(penCursor,penShift,true);
                const auto b=PlanPoint(point,projection);
                SelectObject(dc,activePen);
                if (drawingTool==AxonCircleId) {
                    for (const auto& line : AxonCircle(*pencil,point,0)) {
                        const auto from=PlanPoint(line.a,projection),to=PlanPoint(line.b,projection);
                        MoveToEx(dc,from.x,from.y,nullptr);
                        LineTo(dc,to.x,to.y);
                    }
                } else {
                    MoveToEx(dc,a.x,a.y,nullptr);
                    LineTo(dc,b.x,b.y);
                }
            }
            if (enlarged && active && !selecting && !panningSymbol && snap2D &&
                    DrawingLineTool() && drawingTool!=Freehand2DId && PtInRect(&pane,penCursor) &&
                    !(pencil && (ortho || penShift))) {
                bool snapped=false;
                const auto candidate=DrawingPoint(penCursor,true,&snapped);
                if (snapped) {
                    const auto at=PlanPoint(candidate,projection);
                    Box(dc,{at.x-4,at.y-4,at.x+5,at.y+5},Paper,Accent,snap2D==2 ? 9 : 2);
                }
            }
            if (selecting && active) {
                SelectObject(dc, GetStockObject(NULL_BRUSH));
                SelectObject(dc, activePen);
                const auto outline = SelectionOutline(drawingTool);
                if (outline.size() >= 3)
                    Polygon(dc,outline.data(),static_cast<int>(outline.size()));
            }
            RestoreDC(dc, clip);
        }
        SelectObject(dc, prevPen);
        DeleteObject(pen);
        DeleteObject(activePen);
    }

    void Present(HDC target,HDC frame,RECT dirty)
    {
        const int saved=SaveDC(target);
        for (HWND control=GetWindow(hwnd,GW_CHILD);control;control=GetWindow(control,GW_HWNDNEXT)) {
            if (!(GetWindowLongPtrW(control,GWL_STYLE)&WS_VISIBLE))
                continue;
            const auto bounds=ControlBounds(control);
            RECT area=bounds, region{}, intersect{};
            if (GetWindowRgnBox(control,&region)!=ERROR) {
                OffsetRect(&region,bounds.left,bounds.top);
                if (!IntersectRect(&area,&bounds,&region))
                    continue;
            }
            if (!IntersectRect(&intersect,&area,&dirty))
                continue;
            DWORD_PTR context=0;
            if (!GetWindowSubclass(control,GlassButton,37,&context)) {
                ExcludeClipRect(target,area.left,area.top,area.right,area.bottom);
                continue;
            }
            const auto pressed=SendMessageW(control,BM_GETSTATE,0,0)&BST_PUSHED;
            UINT state=pressed ? ODS_SELECTED : 0;
            if (!IsWindowEnabled(control))
                state|=ODS_DISABLED;
            if (keyboardFocus && GetFocus()==control)
                state|=ODS_FOCUS;
            const int clip=SaveDC(frame);
            IntersectClipRect(frame,area.left,area.top,area.right,area.bottom);
            DrawButton({ODT_BUTTON,static_cast<UINT>(GetDlgCtrlID(control)),0,ODA_DRAWENTIRE,state,control,frame,bounds,0},
                false,true);
            RestoreDC(frame,clip);
        }
        RECT intersect{};
        if (visibleTip && IntersectRect(&intersect,&tipBounds,&dirty)) {
            desktop::Glass(frame,tipBounds,darkTheme ? RGB(20,28,42) : RGB(253,254,255),Border,8.f,true);
            Text(frame,tips.at(visibleTip),tipBounds,smallFont,Ink,DT_CENTER);
        }
        BitBlt(target,dirty.left,dirty.top,dirty.right-dirty.left,dirty.bottom-dirty.top,frame,dirty.left,dirty.top,SRCCOPY);
        RestoreDC(target,saved);
    }

    void Paint(HDC supplied = nullptr)
    {
        PAINTSTRUCT ps{};
        const auto target = supplied ? supplied : BeginPaint(hwnd,&ps);
        if (supplied)
            ps.rcPaint={0,0,width,height};
        if (IsRectEmpty(&ps.rcPaint)) {
            if (!supplied)
                EndPaint(hwnd,&ps);
            return;
        }
        const auto dc=CreateCompatibleDC(target);
        const auto bitmap=CreateCompatibleBitmap(target,width,height);
        const auto old=SelectObject(dc,bitmap);
        const auto finish=[&] {
            Present(target,dc,ps.rcPaint);
            SelectObject(dc,old);
            DeleteObject(bitmap);
            DeleteDC(dc);
            if (!supplied)
                EndPaint(hwnd,&ps);
        };
        const RECT full{0,0,width,height};
        FillRect(dc,&full,background);
        if (!enlarged) {
            const RECT menuBar{0,0,width,MenuHeight-1};
            FillRect(dc,&menuBar,surfaceBrush);
            const RECT divider{0,MenuHeight-1,width,MenuHeight};
            const auto brush=CreateSolidBrush(Border);
            FillRect(dc,&divider,brush);
            DeleteObject(brush);
        }
        if (empty) {
            const int y = height / 2;
            const auto left=std::max(30,width/2-350);
            const auto right=width-left;
            const RECT hero{left,y-145,right,y+118};
            desktop::DrawHero(dc,hero,darkTheme);
            desktop::DrawMark(dc,left+31,y-114,38);
            Text(dc,L"MagicObject Desktop",{left+83,y-117,right-24,y-72},heading,HeaderText);
            Text(dc,desktop::Version,{left+85,y-79,right-24,y-58},smallFont,HeaderMuted);
            Text(dc,desktop::Tr(L"Otimize modelos para sua biblioteca do Archicad."),
                {left+31,y-56,right-24,y-22},normal,HeaderText);
            Text(dc,desktop::Tr(L"SKP, FBX, glTF/GLB, OBJ, STL, BLEND, RFA, DAE, GSM, LCF e ZIP"),
                {left+31,y-18,right-24,y+15},normal,HeaderMuted);
            Text(dc,desktop::Tr(L"Ou arraste um arquivo para esta janela."),
                {left+31,y+124,right-24,y+154},smallFont,Muted);
            finish();
            return;
        }
        if (enlarged) {
            Text(dc, desktop::Tr(L"Editar símbolo 2D"), {22, 20, width - 420, 60}, heading, Ink);
            const wchar_t* hint = L"Roda: zoom  ·  Botão do meio: Pan  ·  Delete: excluir seleção";
            switch (drawingTool) {
                case PointerId: hint = desktop::Tr(L"Espaço: seleção. Botão direito: repetir. Shift + botão direito: menu."); break;
                case PencilId: hint = L"Linha: clique nas pontas. Shift trava o ângulo em passos de 45°."; break;
                case PolylineId: hint = L"Polilinha: Shift trava o ângulo. Enter ou botão direito conclui."; break;
                case Circle2DId: hint=desktop::Tr(L"Clique no centro e depois na borda do círculo."); break;
                case Ellipse2DId: case Rectangle2DId: hint=desktop::Tr(L"Clique em dois cantos opostos."); break;
                case Bezier2DId: hint=desktop::Tr(L"Clique no início, em dois pontos de controle e no fim da curva."); break;
                case Freehand2DId: hint=desktop::Tr(L"Pressione e arraste para desenhar à mão livre."); break;
                case EraserId: hint = L"Borracha: clique numa linha ou arraste uma área."; break;
                case ExtendId: hint = extendSource ? L"Estender: clique na linha que serve de limite." :
                    L"Estender: clique perto da ponta que deseja prolongar."; break;
                case HatchId: hint = L"Clique em uma região fechada para criar a trama. Clique numa trama existente para mudar a cor."; break;
                case TextId: hint = L"Digite e formate o texto. Depois clique no desenho para posicioná-lo."; break;
            }
            const bool resizingText = drawingTool == PointerId && SelectedAnnotation().has_value();
            Text(dc,hint,{22,62,width-(resizingText ? 480 : 22),90},normal,Muted);
            if (resizingText)
                Text(dc,desktop::Tr(L"Altura do texto (mm)"),{width-316,63,width-187,89},smallFont,Muted,DT_RIGHT);
            PaintSymbols(dc);
            finish();
            return;
        }
        const int contentClip = SaveDC(dc);
        IntersectClipRect(dc, 0, 0, width, height - Footer);
        auto textAt = [&](std::wstring text, int x, int top, int right, int bottom, HFONT font, COLORREF color) {
            const auto offset = x >= rightPanel ? scroll - sidebarShift : 0;
            Text(dc, std::move(text), {x, top - offset, right, bottom - offset}, font, color);
        };
        const RECT commandBar{0,MenuHeight,width,72+MenuHeight};
        const auto headerBrush=CreateSolidBrush(HeaderBackground);
        FillRect(dc,&commandBar,headerBrush);
        DeleteObject(headerBrush);
        desktop::DrawMark(dc,22,16+MenuHeight,39);
        Text(dc,L"MagicObject Desktop",{75,9+MenuHeight,width-348,40+MenuHeight},bold,HeaderText);
        Text(dc,desktop::Version,{236,10+MenuHeight,315,40+MenuHeight},smallFont,HeaderMuted);
        const auto counter=output.fileBatch ? L"  ·  Fila " + Number(output.batchIndex) + L"/" +
            Number(output.batchTotal) : L"";
        const auto nextHeader=width>=DonateHeaderMinWidth ? donate : openProject ? openProject : batch;
        Text(dc,sourceName+model.sourceExtension+counter,{75,38+MenuHeight,ControlBounds(nextHeader).left-8,61+MenuHeight},normal,HeaderMuted);
        Text(dc,Split3D() ? desktop::Tr(L"Comparação 3D") : desktop::Tr(L"Prévia 3D"),
            {22,77+MenuHeight,view.right-235,105+MenuHeight},bold,Ink);
        if (!focus3D)
            Text(dc,desktop::Tr(L"Símbolos 2D"),{22,planTop-39,view.right-270,planTop-8},bold,Ink);
        Box(dc,{rightPanel-12,82+MenuHeight,width-22,height-Footer-10},Paper,transform ? Accent : Border,15);
        if (transform) {
            Box(dc,{rightPanel,94+MenuHeight,width-34,145+MenuHeight},Selected,Accent,9);
            Text(dc,desktop::Tr(L"Modo edição"),
                {rightPanel+10,95+MenuHeight,width-42,120+MenuHeight},bold,Accent);
            Text(dc,desktop::Tr(L"Aplique ou cancele para continuar."),
                {rightPanel+10,120+MenuHeight,width-42,144+MenuHeight},smallFont,Ink);
        }
        const auto count = preview.faces;
        const int sidebarClip = SaveDC(dc);
        IntersectClipRect(dc,rightPanel,SidebarTop,width,height-Footer-12);
        if (ModelPanel() || cropOpen) {
        textAt(desktop::Tr(L"Nível de detalhe"), rightPanel, 88, width - 120, 114, bold, Ink);
        constexpr const wchar_t* names[]{L"Original", L"Leve", L"Equilibrado", L"Máximo"};
        const auto preset=std::find(DetailMarks.begin(),DetailMarks.end(),level);
        const auto goal=std::wstring(desktop::Tr(L"Meta:"))+L" "+Number(level)+L"%";
        textAt(preset==DetailMarks.end() ? goal :
            std::wstring(desktop::Tr(names[preset-DetailMarks.begin()]))+(level ? L"  ·  "+goal : L""),
            rightPanel, 115, width - 22, 141, bold, Ink);
        std::wstring percentage = L"—";
        if (Ready()) {
            const int percent = static_cast<int>(std::lround(100. * (original - count) / original));
            percentage = (percent > 0 ? L"−" : L"") + std::to_wstring(percent) + L"%";
            textAt(Number(original) + L" → " + Number(count) + L" " + desktop::Tr(L"faces triangulares"),
                rightPanel, 174, width - 22, 200, smallFont, Muted);
        } else {
            textAt(desktop::Tr(L"Calculando a prévia…"), rightPanel, 174, width - 22, 200, smallFont, Muted);
        }
        Text(dc, percentage, {width - 118, 82 + sidebarShift - scroll, width - 22, 122 + sidebarShift - scroll},
            heading, DetailColor(level), DT_RIGHT);
        }
        if (SizePanel()) {
            textAt(desktop::Tr(L"Posição e orientação"),rightPanel,DimensionsY-TransformActionsHeight,width-22,
                DimensionsY-94,bold,Ink);
            textAt(desktop::Tr(L"Medidas do objeto"), rightPanel, DimensionsY,
                width - 22, DimensionsY + 22, bold, Ink);
            const auto dimensionsText=[&](Vec3 values,double divisor) {
                return FormatMeasure(values.x/divisor,3)+L" × "+FormatMeasure(values.y/divisor,3)+L" × "+
                    FormatMeasure(values.z/divisor,3);
            };
            const auto displayIndex=displayUnitChoice;
            const std::wstring suffix=displayIndex==1 ? L" cm" : displayIndex==2 ? L" mm" : L" m";
            textAt(L"Original  "+dimensionsText(Dimensions(bounds),DisplayUnit())+suffix,
                rightPanel,DimensionsY+25,width-31,DimensionsY+46,smallFont,Muted);
            if (unit) {
                const int col = (width-31-rightPanel-16)/3;
                textAt(desktop::Tr(L"Dimensões finais"),rightPanel,DimensionsY+53,width-105,DimensionsY+77,bold,Ink);
                const wchar_t* axes[]{desktop::Tr(L"Largura X"), desktop::Tr(L"Profundidade Y"), desktop::Tr(L"Altura Z")};
                for (int i = 0; i < 3; ++i) {
                    const auto x = rightPanel + i * (col + 8);
                    textAt(axes[i],x,DimensionsY+78,x+col,DimensionsY+101,smallFont,Muted);
                }
                textAt(desktop::Tr(L"Escala uniforme"),rightPanel,DimensionsY+171,width-30,DimensionsY+191,bold,Ink);
                textAt(desktop::Tr(L"Da origem (%)"),rightPanel,DimensionsY+193,width-177,DimensionsY+222,smallFont,Muted);
                if (!dimensionError.empty())
                    textAt(dimensionError,rightPanel,DimensionsY+331,width-30,DimensionsY+351,smallFont,
                        darkTheme ? RGB(255,171,155) : RGB(155,45,28));
                else if (!dimensionStatus.empty())
                    textAt(dimensionStatus,rightPanel,DimensionsY+331,width-30,DimensionsY+351,smallFont,Muted);
                std::wstring unitName = desktop::Tr(model.sourceUnit.c_str());
                if (unitName.empty())
                    unitName = model.sourceMetersPerUnit ? desktop::Tr(L"1 unidade = ") +
                        FormatMeasure(*model.sourceMetersPerUnit) + L" m" : desktop::Tr(L"sem declaração (metros)");
                textAt(desktop::Tr(L"Unidade de origem"),rightPanel,DimensionsY+265,width-30,DimensionsY+285,bold,Ink);
                textAt(desktop::Tr(L"Detectada no arquivo: ")+unitName,rightPanel,DimensionsY+283,width-30,
                    DimensionsY+305,smallFont,Muted);
                textAt(desktop::Tr(L"Reinterpretar altera o tamanho real."),rightPanel,DimensionsY+357,width-30,
                    DimensionsY+381,smallFont,Muted);
            }
        }
        if (AssistantPanel()) {
            const auto advice=SuggestedActions();
            textAt(HasLocalAdvice() ? L"Revisão · proposta do modelo local" : desktop::Tr(L"Revisão · análise geométrica"),
                rightPanel,AssistantY,width-31,AssistantY+23,bold,Ink);
            const int y=AssistantY+29+sidebarShift-scroll;
            RECT area{rightPanel,y,width-32,y+80};
            const auto font=SelectObject(dc,smallFont);
            SetTextColor(dc,Muted);
            SetBkMode(dc,TRANSPARENT);
            const auto summary=HasLocalAdvice() ?
                L"Nome sugerido: "+advice.name+L"\r\nMeta de malha: "+std::to_wstring(level)+L"% → "+
                    std::to_wstring(advice.reduction)+L"%\r\nSímbolo: "+(silhouette ? L"Silhueta" : L"Completo")+
                    L" → "+(advice.silhouette ? L"Silhueta" : L"Completo") : advice.summary;
            DrawTextW(dc,summary.c_str(),-1,&area,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS);
            SelectObject(dc,font);
            textAt(symbolStatus.empty() ? L"Compara o desenho com as vistas da malha 3D." : symbolStatus,
                rightPanel,AssistantY+138,width-31,AssistantY+162,smallFont,Muted);
            textAt(assistantAction,rightPanel,AssistantY+192,width-31,AssistantY+214,smallFont,Muted);
            textAt(desktop::Tr(L"Escala de referência"),rightPanel,AssistantY+222,width-31,AssistantY+244,bold,Ink);
            if (imported) {
                const int shift=sidebarShift-scroll;
                const int fieldLeft=rightPanel+std::min(123,(width-31-rightPanel)/2-8)+8;
                desktop::Glass(dc,{fieldLeft,AssistantY+250+shift,width-97,AssistantY+279+shift},Paper,Border,10.f);
            }
            textAt(scaleStatus.empty() ? L"Escolha um eixo e informe a medida real." : scaleStatus,
                rightPanel,AssistantY+345,width-31,AssistantY+369,smallFont,Muted);
            if (output.sceneObjects>1)
                textAt(L"Grupos da cena · "+Number(output.sceneObjects),
                    rightPanel,AssistantY+376,width-31,AssistantY+402,bold,Ink);
            const int ollamaY=OllamaY();
            const int engineHeight=engineExpanded ? 146 : 0;
            if (ollamaOpen) {
                textAt(L"Qwen · texto (1,9 GB)   |   Gemma · visão (3,4 GB)",rightPanel,ollamaY+34,width-31,
                    ollamaY+58,smallFont,Muted);
                if (engineExpanded) {
                    textAt(engineStatus,rightPanel,ollamaY+127,width-31,ollamaY+154,smallFont,Muted);
                    textAt(engineFolder,rightPanel,ollamaY+228,width-31,ollamaY+250,smallFont,Muted);
                }
                textAt(L"Prompt",rightPanel,ollamaY+150+engineHeight,width-31,ollamaY+170+engineHeight,smallFont,Ink);
            }
            textAt(L"Resposta",rightPanel,ollamaY+32+OllamaBodyHeight(),width-31,
                ollamaY+52+OllamaBodyHeight(),smallFont,Ink);
        }
        if (StudioPanel()) {
            const auto& settings=studioPanes[ClayTarget()];
            textAt(desktop::Tr(L"Estúdio · PBR"),rightPanel,88,width-31,110,bold,Ink);
            auto environmentName=settings.hdrName.empty() ? std::wstring(desktop::Tr(L"Iluminação de estúdio")) : settings.hdrName;
            if (settings.environment)
                environmentName+=L" · "+std::to_wstring(settings.environment->panoramaWidth)+L" × "+
                    std::to_wstring(settings.environment->panoramaHeight);
            textAt(settings.status.empty() ? environmentName : settings.status,rightPanel,109,width-31,133,smallFont,Muted);
            textAt(std::wstring(desktop::Tr(L"Rotação do ambiente"))+L" · "+Number(settings.degrees)+L"°",
                rightPanel,168,width-31,189,smallFont,Ink);
            textAt(std::wstring(desktop::Tr(L"Intensidade"))+L" · "+Number(settings.strength)+L"%",
                rightPanel,220,width-31,241,smallFont,Ink);
            textAt(std::wstring(desktop::Tr(L"Exposição"))+L" · "+FormatMeasure(settings.exposure*.1,1)+L" EV",
                rightPanel,272,width-31,293,smallFont,Ink);
            if (settings.panorama && settings.environment) {
                textAt(std::wstring(desktop::Tr(L"Opacidade do panorama"))+L" · "+Number(settings.opacity)+L"%",
                    rightPanel,399,width-31,422,smallFont,Ink);
                textAt(std::wstring(desktop::Tr(L"Desfoque do panorama"))+L" · "+Number(settings.blur)+L"%",
                    rightPanel,453,width-31,476,smallFont,Ink);
                textAt(std::wstring(desktop::Tr(L"Abertura do panorama"))+L" · "+Number(settings.fov)+L"°",
                    rightPanel,507,width-31,530,smallFont,Ink);
                textAt(std::wstring(desktop::Tr(L"Exposição do panorama"))+L" · "+FormatMeasure(settings.panoramaExposure*.1,1)+L" EV",
                    rightPanel,561,width-31,584,smallFont,Ink);
            }
        }
        if (MaterialsPanel()) {
            if (pbrSphere) {
                const auto& frame=*pbrSphere;
                const int x=(rightPanel+width-31-frame.width)/2;
                BITMAPINFO bitmap{};
                bitmap.bmiHeader={sizeof(BITMAPINFOHEADER),frame.width,-frame.height,1,32,BI_RGB};
                StretchDIBits(dc,x,153+sidebarShift-scroll,frame.width,frame.height,0,0,frame.width,frame.height,
                    frame.pixels.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
            }
            for (int channel=0;channel<4;++channel)
                textAt(desktop::Tr(PbrChannels[channel]),rightPanel,290+30*channel,
                    rightPanel+(width-rightPanel-24)/2,316+30*channel,smallFont,Ink);
            const auto status=materialPicker==MaterialPicker::Pbr ? std::wstring(desktop::Tr(L"Clique numa peça para selecionar o material.")) : twinStatus;
            textAt(status,rightPanel,449,width-31,477,smallFont,Muted);
        } else if (TwinmotionPanel()) {
            const auto original=Count(Source());
            const auto optimized=MeshReady() ? preview.faces : 0;
            const auto reduction=original && optimized<=original && MeshReady()
                ? Number(static_cast<std::size_t>(std::lround(100.*(1.-double(optimized)/original))))+L"%" : L"…";
            textAt(L"Twinmotion",rightPanel,88,width-31,110,bold,Ink);
            textAt(std::wstring(desktop::Tr(L"Original"))+L"  ·  "+Number(original),rightPanel,111,width-31,130,smallFont,Muted);
            textAt(std::wstring(desktop::Tr(L"Otimizada"))+L"  ·  "+(MeshReady() ? Number(optimized) : L"…")+
                L"  ·  "+reduction,rightPanel,131,width-31,151,smallFont,Muted);
            textAt(desktop::Tr(L"Use Exportar e escolha GLB."),rightPanel,263,width-31,290,smallFont,Muted);
        }
        if (AuthorPanel()) {
            textAt(desktop::Tr(L"Metadata do objeto"),rightPanel,AuthorY,width-31,AuthorY+25,bold,Ink);
            textAt(desktop::Tr(L"Visível nas definições do GSM e do LCF."),rightPanel,AuthorY+27,width-31,AuthorY+48,smallFont,Muted);
            const wchar_t* labels[]{desktop::Tr(L"Nome ou escritório"),desktop::Tr(L"E-mail de contato"),desktop::Tr(L"Telefone"),desktop::Tr(L"Região"),
                desktop::Tr(L"Site"),desktop::Tr(L"Link do produto"),desktop::Tr(L"Descrição"),desktop::Tr(L"Palavras-chave")};
            for (int i=0;i<static_cast<int>(authorFields.size());++i)
                textAt(labels[i],rightPanel,AuthorY+49+i*56,width-31,AuthorY+70+i*56,smallFont,Muted);
            if (output.protection)
                textAt(desktop::Tr(L"A proteção só afeta arquivos LCF e GSM."),rightPanel,AuthorY+725,width-31,AuthorY+755,smallFont,Muted);
            const auto& logo=output.author.logo;
            if (!logo.preview.empty()) {
                const auto scale=std::min(260./logo.previewWidth,86./logo.previewHeight);
                BITMAPINFO bitmap{};
                bitmap.bmiHeader={sizeof(BITMAPINFOHEADER),logo.previewWidth,-logo.previewHeight,1,32,BI_RGB};
                StretchDIBits(dc,rightPanel,AuthorY+560+sidebarShift-scroll,
                    std::max(1,int(logo.previewWidth*scale)),std::max(1,int(logo.previewHeight*scale)),0,0,
                    logo.previewWidth,logo.previewHeight,logo.preview.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
            }
        }
        if (AlignmentPanel()) {
            textAt(desktop::Tr(L"Origem do objeto"),rightPanel,88,width-31,110,bold,Ink);
            textAt(L"Pivô usado no modelo e na exportação.",rightPanel,111,width-31,135,smallFont,Muted);
            const auto pivot=ScaleAxes(ExportOrigin(),Factors());
            textAt(desktop::Tr(L"Altura do pivô"),rightPanel,225,width-31,249,bold,Ink);
            textAt(desktop::Tr(L"Pivô livre"),rightPanel,292,width-31,318,bold,Ink);
            const wchar_t* captions[]{L"X",L"Y",L"Z"};
            for (int i=0;i<3;++i) {
                textAt(captions[i],rightPanel,321+34*i,rightPanel+22,348+34*i,bold,Ink);
                textAt(FormatMeasure((pivot.*DimAxes[i])/DisplayUnit(),3)+L" "+DisplayUnits[displayUnitChoice],width-112,321+34*i,width-31,348+34*i,smallFont,Muted);
            }
            textAt(alignmentStatus.empty() ? L"Coordenadas no modelo antes de salvar." : alignmentStatus,
                rightPanel,475,width-31,505,smallFont,Muted);
        }
        if (MappingPanel()) {
            if (materialPicker==MaterialPicker::Mapping)
                textAt(desktop::Tr(L"Clique numa peça para selecionar o material."),
                    rightPanel,MappingY,width-31,MappingY+27,smallFont,Ink);
            else
                textAt(desktop::Tr(L"Material e mapeamento UV"),rightPanel,MappingY,width-31,MappingY+27,bold,Ink);
            if (uvDraft) {
                std::set<int> pieces;
                for (const auto& target : uvDraft->targets) pieces.insert(target.first.first);
                textAt(Number(pieces.size())+(pieces.size()==1 ? L" peça · prévia otimizada" : L" peças · prévia otimizada"),
                    rightPanel,MappingY+93,width-31,MappingY+123,smallFont,Muted);
            }
            const int tools=MappingToolsY();
            textAt(desktop::Tr(L"Texturas"),rightPanel,tools,width-31,tools+26,bold,Ink);
            const auto missing=std::count_if(model.colors.begin(),model.colors.end(),[](const auto& item){
                return item.second.textured && item.second.png.empty();
            });
            textAt(mappingStatus.empty() && missing ? Number(missing)+L" textura(s) pendente(s)" : mappingStatus,
                rightPanel,tools+62,width-31,tools+84,smallFont,Muted);
            textAt(desktop::Tr(L"Geometria"),rightPanel,tools+84,width-31,tools+109,bold,Ink);
            textAt(desktop::Tr(L"Conserva materiais e mapeamento UV"),rightPanel,tools+139,width-31,tools+161,smallFont,Muted);
        }
        if (ModelPanel()) {
            const int photoTop=ModelPhotoY;
            textAt(desktop::Tr(HasLocalAdvice() ? L"Sugestões da IA e da biblioteca" : L"Sugestões para a biblioteca"),
                rightPanel,NameY+30,width-31,NameY+50,smallFont,Muted);
            textAt(desktop::Tr(L"Foto de referência"),rightPanel+64,photoTop,width-22,photoTop+22,bold,Ink);
            FillRect(dc, &photo, surfaceBrush);
            FrameRect(dc, &photo, GetSysColorBrush(COLOR_3DLIGHT));
            if (reference.previewWidth > 0 && reference.previewHeight > 0) {
                const auto scale = 50. / std::max(reference.previewWidth, reference.previewHeight);
                const auto w = std::max(1, static_cast<int>(reference.previewWidth * scale));
                const auto h = std::max(1, static_cast<int>(reference.previewHeight * scale));
                BITMAPINFO info{};
                info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                info.bmiHeader.biWidth = reference.previewWidth;
                info.bmiHeader.biHeight = -reference.previewHeight;
                info.bmiHeader.biPlanes = 1;
                info.bmiHeader.biBitCount = 32;
                const auto mode = SetStretchBltMode(dc, HALFTONE);
                StretchDIBits(dc, photo.left + (54 - w) / 2, photo.top + (54 - h) / 2, w, h,
                    0, 0, reference.previewWidth, reference.previewHeight, reference.preview.data(),
                    &info, DIB_RGB_COLORS, SRCCOPY);
                SetStretchBltMode(dc, mode);
            } else {
                Text(dc, L"+", photo, heading, Muted, DT_CENTER);
                textAt(desktop::Tr(L"ou arraste um PNG, JPG ou BMP"), rightPanel, photoTop + 54, width - 22, photoTop + 74, smallFont, Muted);
            }
        }
        if (transform && !transform->copy) {
            const auto rotating=transform->mode==TransformMode::Rotate;
            const auto aligning=transform->mode==TransformMode::Align;
            const auto title=rotating ? L"Girar" : aligning ? L"Alinhar" : L"Mover";
            textAt(title+std::wstring(transform->whole ? L" objeto" : L" peça ")+
                (transform->whole ? L"" : transform->members.empty() ? Number(transform->piece+1) :
                    Number(transform->members.size())+L" (seleção)"),rightPanel,116,width-22,145,bold,Ink);
            textAt(L"Trava de eixo",rightPanel,185,width-22,207,smallFont,Muted);
            if (rotating)
                textAt(L"Pivô",rightPanel,237,width-22,258,smallFont,Muted);
            else if (transform->snap>0 && !transform->copy) {
                constexpr const wchar_t* label[]{L"",L"Extremidade / vértice",L"Meio de aresta",
                    L"Grade de 10 cm",L"Mais próximo da aresta",L"Centro da peça"};
                const auto top=266+sidebarShift-scroll;
                desktop::Glass(dc,{rightPanel,top,rightPanel+193,top+24},RGB(223,247,235),RGB(184,222,204),12);
                desktop::DrawIcon(dc,desktop::Icon::Check,rightPanel+8,top+5,14);
                Text(dc,label[transform->snap],{rightPanel+27,top,rightPanel+187,top+24},smallFont,RGB(23,110,75));
            }
            if (rotating)
                textAt(L"Ângulo (°)",rightPanel,292,width-22,316,smallFont,Muted);
            else {
                const auto f=[](double a) { return FormatMeasure(std::round(a*1000.)/1000.); };
                const auto p=transform->offset;
                if (aligning)
                    textAt(L"X "+f(p.x)+L"  ·  Y "+f(p.y)+L"  ·  Z "+f(p.z)+L" m",
                        rightPanel,306,width-22,331,smallFont,Muted);
                else for (int i=0;i<3;++i) {
                    textAt(std::wstring(1,L'X'+i),rightPanel,297+39*i,rightPanel+24,326+39*i,bold,Ink);
                    textAt(f(p.*DimAxes[i])+L" m",width-105,297+39*i,width-22,326+39*i,smallFont,Muted);
                }
            }
        } else if (ModelPanel()) {
            textAt(desktop::Tr(L"Estilo dos símbolos"), rightPanel, marked.empty() ? 214 : 222, width - 22, 246, bold, Ink);
            textAt(desktop::Tr(L"Nome do novo objeto"), rightPanel, NameY - 25, width - 22, NameY, bold, Ink);
        } else if (cropOpen) {
            textAt(L"Limites da caixa por eixo", rightPanel, 213, width - 22, 239, bold, Ink);
            constexpr const wchar_t* names[]{L"Largura (X)", L"Profundidade (Y)", L"Altura (Z)"};
            for (int i = 0; i < 3; ++i) {
                const auto from = SendMessageW(sliders[2*i], TBM_GETPOS, 0, 0);
                const auto to = SendMessageW(sliders[2*i+1], TBM_GETPOS, 0, 0);
                textAt(std::wstring(names[i]) + L" · " + std::to_wstring(from) + L"% a " + std::to_wstring(to) + L"%",
                    rightPanel, CropTrackY - 22 + i * 42, width - 22, CropTrackY + i * 42, smallFont, Muted);
            }
            textAt(L"Cinza: peças com centro fora da região", rightPanel, 379, width - 22, 405, smallFont, Muted);
        }
        RestoreDC(dc, sidebarClip);
        if (ps.rcPaint.left>=rightPanel-2 && ps.rcPaint.top>=SidebarTop &&
                ps.rcPaint.bottom<=height-Footer) {
            RestoreDC(dc,contentClip);
            finish();
            return;
        }
        if (editing)
            textAt(L"Selecione uma vista e arraste uma área. Delete exclui.", 22, planBottom+32, view.right,
                planBottom+53, smallFont, Muted);
        if (!cropOpen && !transform) {
            desktop::Glass(dc,viewModesBand,Paper,Border,12.f);
            Text(dc,desktop::Tr(L"Viewports"),{viewModesBand.left+9,viewModesBand.top,viewModesBand.left+72,viewModesBand.bottom},
                smallFont,Ink);
        }
        if (Ready() && !marked.empty() && !cropOpen && !transform) {
            std::size_t before = 0, after = 0;
            for (const auto i : marked) {
                before += Source()[i].faces.size();
                after += preview.mesh[i].faces.size();
            }
            const auto prefix = marked.size() == 1 ? L"Peça " + Number(*marked.begin() + 1) : L"Seleção";
            if (view.right-view.left>=598)
                Text(dc, prefix + L" · " + Number(before) + L" → " + Number(after) + L" triângulos",
                    {viewModesBand.right+12,view.bottom+38,view.right,view.bottom+63},smallFont,Muted);
        }
        if (transform && !transform->copy) {
            const auto message=transform->mode==TransformMode::Move ? L"Arraste na prévia ou ajuste o deslocamento nas barras X, Y e Z." :
                transform->mode==TransformMode::Align ? L"Clique na peça de destino. Clique na peça ativa para escolher a origem do encaixe." :
                L"Arraste a barra de ângulo. Para escolher um pivô, use Vértice e clique no modelo.";
            Text(dc,message,{22,view.bottom+36,view.right,view.bottom+59},smallFont,Muted);
        }
        if ((!image || transformNeedsRender || uvFrameDirty) && view.bottom > 0 && (cropOpen || !preview.mesh.empty())) {
            Render3D();
            transformNeedsRender=false;
        }
        if (image) {
            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = image->width;
            info.bmiHeader.biHeight = -image->height;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            SetStretchBltMode(dc,image->width>view.right-view.left ? HALFTONE : COLORONCOLOR);
            if (image->width>view.right-view.left)
                SetBrushOrgEx(dc,0,0,nullptr);
            StretchDIBits(dc, view.left, view.top, view.right - view.left, view.bottom - view.top,
                0, 0, image->width, image->height, ViewportPixels(), &info, DIB_RGB_COLORS, SRCCOPY);
            PaintPreviewAxes(dc);
            FrameRect(dc, &view, GetSysColorBrush(COLOR_3DLIGHT));
            if (Split3D()) {
                const int middle = (view.left + view.right) / 2;
                RECT line{middle, view.top, middle + 1, view.bottom};
                FillRect(dc, &line, GetSysColorBrush(COLOR_3DSHADOW));
                const int pad=Compact3DTools() ? 36 : 10;
                Text(dc,motionProxy ? L"Original · prévia leve" : L"Original · "+Number(original),
                    {view.left+pad,view.top+7,middle-5,view.top+26},smallFont,SceneText());
                Text(dc,std::wstring(desktop::Tr(L"Otimizado · "))+Number(count),
                    {middle+pad,view.top+7,view.right-(Compact3DTools() ? 82 : 123),view.top+26},smallFont,SceneText());
            }
            const wchar_t* mode = gpuFrame ? (Compact3DTools() ? L"GPU" : L"GPU · Direct3D 11") :
                previewMode == PreviewMode::Cpu || Compact3DTools() ? L"CPU" : L"CPU · sem GPU";
            const auto& studio=studioPanes[1];
            const bool panorama=previewMode!=PreviewMode::Cpu && appearance==Appearance::Materials &&
                studio.active && studio.environment && studio.panorama && studio.opacity>0;
            if (panorama)
                Box(dc,{view.right-117,view.top+6,view.right-7,view.top+27},RGB(24,33,46),RGB(65,80,100),6);
            Text(dc,mode,{view.right-113,view.top+7,view.right-12,view.top+26},
                smallFont,panorama ? RGB(240,246,255) : SceneText(),DT_RIGHT);
            PaintCameraGizmos(dc);
            if (transform && transformProjection && transform->snapPoint) {
                const auto p=transformProjection->Point(*transform->snapPoint);
                const int x=view.left+static_cast<int>(std::lround(p.x)), y=view.top+static_cast<int>(std::lround(p.y));
                const int clip=SaveDC(dc);
                IntersectClipRect(dc,view.left,view.top,view.right,view.bottom);
                Box(dc,{x-5,y-5,x+6,y+6},Paper,Accent,4);
                RestoreDC(dc,clip);
            }
            if (cropOpen) {
                const auto cagePen = CreatePen(PS_DOT, 1, Accent);
                const auto prev = SelectObject(dc, cagePen);
                const int state = SaveDC(dc);
                IntersectClipRect(dc, view.left, view.top, view.right, view.bottom);
                for (int i = 0; i < 8; ++i) {
                    for (int b : {1,2,4}) {
                        if (i & b)
                            continue;
                        const auto a = projectedCage[i], c = projectedCage[i|b];
                        MoveToEx(dc, view.left+a.x, view.top+a.y, nullptr);
                        LineTo(dc, view.left+c.x, view.top+c.y);
                    }
                }
                RestoreDC(dc, state);
                SelectObject(dc, prev);
                DeleteObject(cagePen);
                if (boxDragging) {
                    const auto brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
                    const auto pen = CreatePen(PS_SOLID, 2, Accent);
                    const auto previous = SelectObject(dc, pen);
                    Rectangle(dc, std::min(boxStart.x,boxEnd.x), std::min(boxStart.y,boxEnd.y),
                        std::max(boxStart.x,boxEnd.x), std::max(boxStart.y,boxEnd.y));
                    SelectObject(dc, previous);
                    SelectObject(dc, brush);
                    DeleteObject(pen);
                }
            }
        } else {
            Box(dc, view, Paper, Border);
            const auto panes=Split3D() ? 2 : 1;
            for (int pane=0;pane<panes;++pane) {
                auto area=PreviewPane(pane);
                if (pane==1) {
                    RECT divider{area.left,area.top+1,area.left+1,area.bottom-1};
                    FillRect(dc,&divider,GetSysColorBrush(COLOR_3DLIGHT));
                }
                area.left+=40;
                area.right-=12;
                Text(dc,desktop::Tr(L"Calculando a prévia…"),area,smallFont,Muted,DT_CENTER);
            }
        }
        if (!focus3D)
            PaintSymbols(dc);
        RestoreDC(dc, contentClip);
        const RECT footer{0,height-Footer,width,height};
        FillRect(dc,&footer,surfaceBrush);
        const RECT stripe{0,height-Footer,width,height-Footer+1};
        FillRect(dc,&stripe,GetSysColorBrush(COLOR_3DLIGHT));
        const auto status=saveStatus.empty() ?
            (output.fileBatch ? L"Fila de modelos   ·   "+Number(output.batchIndex)+L" de "+Number(output.batchTotal) :
                Number(original)+L" "+desktop::Tr(L"triângulos na origem")) : saveStatus;
        const int statusLeft=width>=DonateHeaderMinWidth ? 22 : 22+DonateWidth+12;
        const int statusRight=IsWindowVisible(updateNotice) ? 228 :
            width-31-(100+(apply ? 135 : 0)+(saveProject ? 176 : 0)+(nextGroup ? 161 : 0))-12;
        if (statusRight>statusLeft+32) {
            desktop::DrawIcon(dc,saveStatus.empty() ? desktop::Icon::Cube : desktop::Icon::Check,statusLeft,height-Footer/2-10,20);
            Text(dc,status,{statusLeft+28,height-Footer+3,statusRight,height-3},smallFont,Muted);
        }
        finish();
    }

    void Accept()
    {
        if (saving || !saveObject || !Ready() || !CommitAllDimensions())
            return;
        wchar_t name[64]{};
        GetWindowTextW(edit, name, 64);
        std::wstring text = name;
        const auto first = text.find_first_not_of(L" \t");
        if (first != std::wstring::npos)
            text = text.substr(first, text.find_last_not_of(L" \t") - first + 1);
        if (first == std::wstring::npos || text == L"." || text.back() == L'.' ||
            text.find_first_of(L"\\/:*?\"<>|") != std::wstring::npos) {
            MessageBoxW(hwnd, L"Informe um nome válido para o novo objeto.", L"MagicObejct Desktop", MB_OK | MB_ICONWARNING);
            SetFocus(edit);
            return;
        }
        output.name = std::move(text);
        struct SaveGuard {
            bool& running;
            ~SaveGuard() { running = false; }
        } guard{saving};
        saving = true;
        const auto previousDestination=output.destination;
        if (TwinmotionPanel()) output.destination=Destination::Glb;
        const auto result = saveObject(hwnd,[this](Destination destination) { PrepareOutput(destination); });
        if (!result.saved) output.destination=previousDestination;
        if (result.saved) {
            savedCurrent=true;
            saveStatus = result.batch ? L"Lote processado. Confira o relatório." :
                std::array<const wchar_t*,4>{L"Objeto GSM salvo.",L"Biblioteca LCF salva.",
                    L"Modelo GLB salvo.",L"Modelo FBX salvo."}[static_cast<unsigned>(output.destination)];
            if (nextGroup)
                EnableWindow(nextGroup, result.nextGroup);
            const RECT footer{0,height-Footer,width,height};
            InvalidateRect(hwnd,&footer,FALSE);
        }
    }

    void PrepareOutput(Destination destination)
    {
        output.pieces = preview.mesh;
        output.destination = destination;
        if (destination==Destination::Glb) {
            output.glbMaps=twinMaps;
            output.glbGroups.clear();
            output.glbTwoSided=twinDoubleSided;
            output.glbSeparateMaps=twinSeparateMaps;
            output.glbOriginal=!twinOptimized;
            if (output.glbOriginal) output.pieces=Source();
        }
        output.cleanMesh=cleanMesh;
        if (destination==Destination::Gsm || destination==Destination::Lcf)
            output.symbols=CollectSymbols(true,&output.symbolFills);
        output.detail = static_cast<Detail>(level);
        output.silhouette = silhouette;
        output.refinedSymbols=refinedSymbols;
        output.originalDimensions = Dimensions(bounds);
        output.region = appliedRegion;
        output.referencePng = reference.png;
        output.sceneObjects=magic::SceneObjects(model.pieces).size();
        if (imported) {
            const auto factors = Factors();
            output.scaleFactors=factors;
            const auto origin=ExportOrigin();
            for (auto& piece : output.pieces) {
                for (auto& v : piece.vertices)
                    v = ScaleAxes(v-origin,factors);
            }
            output.originalDimensions = targetSize;
            output.inputUnit = previousInputUnit;
            output.displayUnit=displayUnitChoice;
            output.proportional = SendMessageW(proportions, BM_GETCHECK, 0, 0) == BST_CHECKED;
        }
    }

    Symbols CollectSymbols(bool rebase, SymbolFills* fills = nullptr)
    {
        Symbols result;
        const auto factors = Factors();
        for (int i = 0; i < 3; ++i) {
            const auto projection = static_cast<Symbol>(i);
            result[i] = Plan(projection);
            const auto origin = rebase ? Orthographic(ExportOrigin(),projection) : Vec3{};
            const auto axes = Orthographic(factors, projection);
            const auto transformPoint = [&](Point2 p) {
                return Point2{(p.x - origin.x) * std::abs(axes.x), (p.y - origin.y) * std::abs(axes.y)};
            };
            for (auto& line : result[i]) {
                line.a = transformPoint(line.a);
                line.b = transformPoint(line.b);
            }
            if (fills) {
                const auto key=Key(projection);
                const auto coverage=coverageEdits.find(key);
                const auto history=planEdits.find(key);
                (*fills)[i]=coverage!=coverageEdits.end() && history!=planEdits.end() &&
                    history->second.size()>=coverage->second.depth ? coverage->second.fill : preview.plans->fills[i];
                for (auto& polygon : (*fills)[i])
                    for (auto& ring : polygon)
                        for (auto& point : ring)
                            point = transformPoint(point);
            }
        }
        return result;
    }

    void ExpandEditor(std::optional<Symbol> projection)
    {
        planSelection.clear();
        CancelDrawingGesture();
        lasso.clear();
        drawingTool = PointerId;
        selectionMode = PointerId;
        hoveredTool = 0;
        lastTool = PointerId;
        repeatDrawingCommand=0;
        UpdateToolLabel();
        if (projection) {
            if (uvDraft) EndUvEdit(false);
            if (pendingDrawing) ApplySymbolAdvice();
            symbol = *projection;
            editorWasMaximized = IsZoomed(hwnd);
            enlarged = editing = true;
            SetWindowTextW(editPlan, desktop::Tr(L"Voltar às vistas"));
            if (!editorWasMaximized)
                ShowWindow(hwnd, SW_MAXIMIZE);
        } else {
            enlarged = editing = false;
            SetWindowTextW(editPlan, desktop::Tr(L"Editar desenho"));
            if (!editorWasMaximized && IsZoomed(hwnd))
                ShowWindow(hwnd, SW_RESTORE);
        }
        Layout();
        RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
        SetFocus(hwnd);
    }

    void SetBoxFromPreview()
    {
        if (!cropScreen || std::abs(boxStart.x - boxEnd.x) < 4 || std::abs(boxStart.y - boxEnd.y) < 4)
            return;
        const auto& [left, right, top, bottom] = *cropScreen;
        if (right - left < 1 || bottom - top < 1)
            return;
        const auto position = [](double proportion) { return std::clamp(std::lround(100 * proportion), 0L, 100L); };
        const std::array<long, 4> limits{
            position((std::min(boxStart.x,boxEnd.x) - left) / (right - left)),
            position((std::max(boxStart.x,boxEnd.x) - left) / (right - left)),
            position((bottom - std::max(boxStart.y,boxEnd.y)) / (bottom - top)),
            position((bottom - std::min(boxStart.y,boxEnd.y)) / (bottom - top))};
        for (int i = 0; i < 4; ++i)
            SendMessageW(sliders[i], TBM_SETPOS, TRUE, limits[i]);
    }

    void CameraFrame()
    {
        bool stillMoving=false;
        const auto now=GetTickCount64();
        const auto animate=[&](View3D& state) {
            const auto dx=state.targetAzimuth-state.azimuth,dy=state.targetElevation-state.elevation;
            if (std::max(std::abs(dx),std::abs(dy))>=.0008) {
                state.azimuth+=dx*.58;
                state.elevation+=dy*.58;
                stillMoving=true;
            } else {
                state.azimuth=state.targetAzimuth;
                state.elevation=state.targetElevation;
            }
            if (state.zoomedAt && now-state.zoomedAt>=140) state.zoomedAt=0;
            stillMoving|=state.zoomedAt!=0;
        };
        if (cropOpen) animate(cropView);
        else if (viewMode==ViewMode::Linked) animate(linkedView);
        else for (auto& state:views3D) animate(state);
        if (!stillMoving) {
            KillTimer(hwnd, CameraTimer);
            cameraTicking = false;
        }
        image.reset();
        InvalidateRect(hwnd, &view, FALSE);
    }

    void QueueOrbitDelta(int pane,POINT from,POINT to)
    {
        auto& camera=CameraFor(pane);
        camera.targetAzimuth+=(to.x-from.x)*(reverseOrbit ? -.009 : .009);
        camera.targetElevation=std::clamp(camera.targetElevation+(to.y-from.y)*(reverseOrbit ? .008 : -.008),-1.48,1.48);
        AnimateCamera();
    }

    void AnimateCamera()
    {
        if (!cameraTicking) {
            cameraTicking=true;
            SetTimer(hwnd,CameraTimer,16,nullptr);
        }
    }

    void ImportFile(const std::filesystem::path& file)
    {
        if (uvDraft) EndUvEdit(false);
        if (importWorker.valid() || textureWorker.valid()) return;
        const auto ext=file.extension();
        if (_wcsicmp(ext.c_str(),L".gsm")==0 || _wcsicmp(ext.c_str(),L".lcf")==0) {
            try {
                if (auto source=magic::EditLibraryMetadata(hwnd,std::filesystem::absolute(file)); source && ConfirmProjectChanges()) {
                    output.input=std::move(*source);
                    done=accepted=true;
                }
            }
            catch (const std::exception& error) {
                MessageBoxW(hwnd,magic::FromUtf8(error.what()).c_str(),L"Metadata do Archicad",MB_ICONWARNING);
            }
            return;
        }
        const bool projectFile=_wcsicmp(file.extension().c_str(),L".magicob")==0;
        if (projectFile && !ConfirmProjectChanges()) return;
        if (!OfferSketchUpSetup(hwnd,file)) return;
        importWorker=std::async(std::launch::async,[file,projectFile] {
            if (projectFile) return ReadProject(file);
            RequireSketchUpReader(file);
            return ImportedSource{file,ImportModel(file)};
        });
        BeginProgress(projectFile ? desktop::Tr(L"Abrir projeto") : desktop::Tr(L"Importar modelo"),desktop::Tr(L"Lendo a geometria e verificando as texturas…"));
        SetTimer(hwnd,ImportWaitTimer,40,nullptr);
    }

    void FinishImport()
    {
        if (!importWorker.valid() || importWorker.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
            return;
        KillTimer(hwnd,ImportWaitTimer);
        EndProgress();
        try {
            output.input=importWorker.get();
            done = accepted = true;
        } catch (const std::exception& failure) {
            const auto len = MultiByteToWideChar(CP_UTF8, 0, failure.what(), -1, nullptr, 0);
            std::wstring reason(len > 0 ? len : 1, L'\0');
            if (len > 0)
                MultiByteToWideChar(CP_UTF8, 0, failure.what(), -1, reason.data(), len);
            MessageBoxW(hwnd, (L"Não foi possível importar o modelo.\n" + reason).c_str(),
                L"Importar arquivo", MB_ICONWARNING | MB_OK);
        }
    }

    void SetReference(const std::optional<std::filesystem::path>& file)
    {
        if (file) {
            auto next = ReadReference(*file);
            if (next.png.empty()) {
                MessageBoxW(hwnd, L"Não foi possível ler a imagem. Escolha um PNG, JPG ou BMP.",
                    desktop::Tr(L"Foto de referência"), MB_ICONWARNING | MB_OK);
                return;
            }
            reference = std::move(next);
        } else {
            reference = {};
        }
        RefreshReference();
    }

    void RefreshReference()
    {
        SetWindowTextW(chooseReference,reference.png.empty() ? desktop::Tr(L"Adicionar") : desktop::Tr(L"Trocar"));
        Layout();
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    bool PasteReference()
    {
        if (empty || enlarged || transform)
            return false;
        auto pasted=ReadClipboardReference(hwnd);
        if (pasted.png.empty())
            return false;
        reference=std::move(pasted);
        RefreshReference();
        return true;
    }

    std::map<std::wstring,std::vector<int>> PendingTextures() const
    {
        std::map<std::wstring,std::vector<int>> pending;
        for (const auto& [id,surface] : model.colors) {
            if (!surface.textured || !surface.png.empty()) continue;
            auto label=std::filesystem::u8path(surface.externalTexture).wstring();
            if (label.empty()) label=surface.name.empty() ? L"Material " + std::to_wstring(id) : surface.name;
            pending[std::move(label)].push_back(id);
        }
        return pending;
    }

    void RefreshTextureButton()
    {
        if (textureFolder)
            SetWindowTextW(textureFolder,PendingTextures().empty() ? desktop::Tr(L"Buscar texturas…") : L"Texturas pendentes…");
    }

    struct PiecePicker {
        struct Row {
            std::wstring name, material, searchKey, triangles;
        };
        Window& owner;
        std::set<int> selected;
        std::vector<Row> rows;
        HWND search=nullptr, list=nullptr;
        bool refreshing=false;
        static constexpr int SearchId=100, ListId=101, ClearId=102;

        static std::wstring SearchKey(std::wstring value)
        {
            CharLowerBuffW(value.data(),static_cast<DWORD>(value.size()));
            for (auto& character : value) {
                if (character==L'ç') character=L'c';
            }
            return value;
        }

        void Load()
        {
            rows.reserve(owner.Source().size());
            for (const auto& piece : owner.Source()) {
                std::map<int,std::size_t> usage;
                for (const auto& face : piece.faces)
                    ++usage[face.material];
                Row row;
                const auto index=std::to_wstring(rows.size()+1);
                row.name=L"Peça "+index;
                row.searchKey=row.name;
                row.triangles=Number(piece.faces.size());
                std::size_t largest=0;
                for (const auto& [id,count] : usage) {
                    const auto found=owner.model.colors.find(id);
                    if (found==owner.model.colors.end() || found->second.name.empty()) continue;
                    row.searchKey+=L" "+found->second.name;
                    if (count>largest) {
                        largest=count;
                        row.material=found->second.name;
                    }
                }
                if (row.material.empty()) row.material=L"—";
                row.searchKey=SearchKey(std::move(row.searchKey));
                rows.push_back(std::move(row));
            }
        }

        void RefreshStatus(HWND dialog)
        {
            const auto count=ListView_GetItemCount(list);
            const auto matches=Number(count)+(count==1 ? L" resultado" : L" resultados");
            const auto status=matches+L"  ·  "+(selected.empty() ? desktop::Tr(L"Objeto inteiro") :
                Number(selected.size())+(selected.size()==1 ? L" peça selecionada" : L" peças selecionadas"));
            SetDlgItemTextW(dialog,103,status.c_str());
            EnableWindow(GetDlgItem(dialog,ClearId),!selected.empty());
        }

        void Filter(HWND dialog)
        {
            auto query=SearchKey(ReadText(search,256));
            query.erase(0,query.find_first_not_of(L" \t"));
            if (!query.empty()) query.erase(query.find_last_not_of(L" \t")+1);
            constexpr std::wstring_view partPrefix=L"peca ";
            const std::wstring_view searchText=query;
            const auto digits=searchText.substr(searchText.compare(0,partPrefix.size(),partPrefix)==0 ? partPrefix.size() : 0);
            const bool byNumber=!digits.empty() && digits.find_first_not_of(L"0123456789")==std::wstring_view::npos;
            refreshing=true;
            SendMessageW(list,WM_SETREDRAW,FALSE,0);
            ListView_DeleteAllItems(list);
            for (std::size_t index=0;index<rows.size();++index) {
                auto& row=rows[index];
                if (byNumber ? std::to_wstring(index+1)!=digits : row.searchKey.find(query)==std::wstring::npos)
                    continue;
                LVITEMW item{};
                item.mask=LVIF_TEXT|LVIF_PARAM;
                item.iItem=ListView_GetItemCount(list);
                item.pszText=row.name.data();
                item.lParam=index;
                const auto position=ListView_InsertItem(list,&item);
                if (position<0) continue;
                ListView_SetItemText(list,position,1,row.material.data());
                ListView_SetItemText(list,position,2,row.triangles.data());
                ListView_SetCheckState(list,position,selected.count(static_cast<int>(index))!=0);
            }
            SendMessageW(list,WM_SETREDRAW,TRUE,0);
            InvalidateRect(list,nullptr,FALSE);
            refreshing=false;
            RefreshStatus(dialog);
        }

        static INT_PTR CALLBACK Proc(HWND dialog,UINT message,WPARAM w,LPARAM l)
        {
            if (message==WM_INITDIALOG) {
                auto& self=*reinterpret_cast<PiecePicker*>(l);
                SetWindowLongPtrW(dialog,DWLP_USER,l);
                SetWindowTextW(dialog,desktop::Tr(L"Peças do modelo"));
                StyleTextureWindow(dialog);
                RECT area{};
                GetWindowRect(self.owner.hwnd,&area);
                const auto display=MonitorFromWindow(self.owner.hwnd,MONITOR_DEFAULTTONEAREST);
                MONITORINFO monitor{sizeof(MONITORINFO)};
                GetMonitorInfoW(display,&monitor);
                const int width=640,height=464;
                const auto work=monitor.rcWork;
                SetWindowPos(dialog,HWND_TOP,
                    std::clamp((area.left+area.right-width)/2,work.left,std::max(work.left,work.right-width)),
                    std::clamp((area.top+area.bottom-height)/2,work.top,std::max(work.top,work.bottom-height)),
                    width,height,0);
                const auto control=[&](const wchar_t* kind,const wchar_t* title,DWORD style,
                        int id,int x,int y,int width,int height) {
                    auto handle=CreateWindowExW(0,kind,title,WS_CHILD|WS_VISIBLE|style,x,y,width,height,dialog,
                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
                    SendMessageW(handle,WM_SETFONT,reinterpret_cast<WPARAM>(self.owner.normal),FALSE);
                    return handle;
                };
                self.search=control(L"EDIT",L"",WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL,SearchId,24,97,576,29);
                self.owner.StyleInput(self.search,L"EDIT");
                SendMessageW(self.search,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(10,10));
                self.list=control(WC_LISTVIEWW,L"",WS_TABSTOP|LVS_REPORT|LVS_SHOWSELALWAYS|LVS_NOCOLUMNHEADER,
                    ListId,26,165,572,185);
                ListView_SetExtendedListViewStyle(self.list,LVS_EX_FULLROWSELECT|LVS_EX_CHECKBOXES|LVS_EX_DOUBLEBUFFER);
                ListView_SetBkColor(self.list,Paper);
                ListView_SetTextBkColor(self.list,Paper);
                ListView_SetTextColor(self.list,Ink);
                std::wstring part=desktop::Tr(L"Peça"), material=desktop::Tr(L"Material principal"), triangles=desktop::Tr(L"Triângulos");
                LVCOLUMNW column{LVCF_TEXT|LVCF_WIDTH|LVCF_FMT,LVCFMT_LEFT,125,part.data()};
                ListView_InsertColumn(self.list,0,&column);
                column.cx=310; column.pszText=material.data();
                ListView_InsertColumn(self.list,1,&column);
                column.cx=110; column.pszText=triangles.data(); column.fmt=LVCFMT_RIGHT;
                ListView_InsertColumn(self.list,2,&column);
                control(L"STATIC",L"",SS_LEFT,103,25,362,575,22);
                control(L"BUTTON",L"Limpar seleção",WS_TABSTOP|BS_OWNERDRAW,ClearId,24,390,150,32);
                control(L"BUTTON",desktop::Tr(L"Cancelar"),WS_TABSTOP|BS_OWNERDRAW,IDCANCEL,333,390,103,32);
                control(L"BUTTON",L"Aplicar seleção",WS_TABSTOP|BS_OWNERDRAW,IDOK,446,390,154,32);
                SendMessageW(dialog,DM_SETDEFID,IDOK,0);
                self.Filter(dialog);
                SetFocus(self.search);
                return FALSE;
            }
            auto* self=reinterpret_cast<PiecePicker*>(GetWindowLongPtrW(dialog,DWLP_USER));
            if (!self) return FALSE;
            if (message==WM_ERASEBKGND) return TRUE;
            if (message==WM_PAINT) {
                PAINTSTRUCT paint{};
                const auto dc=BeginPaint(dialog,&paint);
                RECT client{};
                GetClientRect(dialog,&client);
                FillRect(dc,&client,self->owner.background);
                desktop::Glass(dc,{24,21,66,63},Selected,Border,12.f,true);
                desktop::DrawIcon(dc,desktop::Icon::Layers,33,30,24,darkTheme);
                self->owner.Text(dc,desktop::Tr(L"Peças do modelo"),{80,16,600,44},self->owner.heading,Ink);
                self->owner.Text(dc,desktop::Tr(L"Marque uma ou mais peças para trabalhar na prévia."),
                    {80,44,600,68},self->owner.normal,Muted);
                self->owner.Text(dc,desktop::Tr(L"Buscar por número ou material"),{25,73,599,95},self->owner.smallFont,Muted);
                desktop::Glass(dc,{23,135,601,354},Paper,Border,9.f);
                self->owner.Text(dc,desktop::Tr(L"Peça"),{32,138,145,163},self->owner.bold,Muted);
                self->owner.Text(dc,desktop::Tr(L"Material principal"),{154,138,459,163},self->owner.bold,Muted);
                self->owner.Text(dc,desktop::Tr(L"Triângulos"),{464,138,568,163},self->owner.bold,Muted,DT_RIGHT);
                const auto divider=CreateSolidBrush(Border);
                RECT line{26,162,598,163};
                FillRect(dc,&line,divider);
                DeleteObject(divider);
                EndPaint(dialog,&paint);
                return TRUE;
            }
            if (message==WM_CTLCOLOREDIT || message==WM_CTLCOLORSTATIC) {
                const auto dc=reinterpret_cast<HDC>(w);
                SetTextColor(dc,message==WM_CTLCOLOREDIT ? Ink : Muted);
                if (message==WM_CTLCOLOREDIT) {
                    SetBkColor(dc,Paper);
                    return reinterpret_cast<INT_PTR>(self->owner.surfaceBrush);
                }
                SetBkMode(dc,TRANSPARENT);
                return reinterpret_cast<INT_PTR>(self->owner.background);
            }
            if (message==WM_DRAWITEM) {
                const auto& draw=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
                const auto glyph=draw.CtlID==IDOK ? desktop::Icon::Check : desktop::Icon::None;
                self->owner.DrawButton(draw,draw.CtlID==IDOK,false,glyph);
                return TRUE;
            }
            if (message==WM_NOTIFY && w==ListId && !self->refreshing) {
                const auto& change=*reinterpret_cast<NMLISTVIEW*>(l);
                if (change.hdr.code==LVN_ITEMCHANGED && change.iItem>=0 &&
                        (change.uChanged&LVIF_STATE) && ((change.uOldState^change.uNewState)&LVIS_STATEIMAGEMASK)) {
                    LVITEMW item{};
                    item.mask=LVIF_PARAM;
                    item.iItem=change.iItem;
                    if (ListView_GetItem(self->list,&item)) {
                        if (ListView_GetCheckState(self->list,change.iItem)) self->selected.insert(static_cast<int>(item.lParam));
                        else self->selected.erase(static_cast<int>(item.lParam));
                        self->RefreshStatus(dialog);
                    }
                }
            }
            if (message==WM_CLOSE) {
                EndDialog(dialog,IDCANCEL);
                return TRUE;
            }
            if (message!=WM_COMMAND) return FALSE;
            switch (LOWORD(w)) {
                case SearchId:
                    if (HIWORD(w)==EN_CHANGE && self->list) self->Filter(dialog);
                    return TRUE;
                case ClearId:
                    self->selected.clear();
                    self->Filter(dialog);
                    SetFocus(self->search);
                    return TRUE;
                case IDOK: case IDCANCEL:
                    EndDialog(dialog,LOWORD(w));
                    return TRUE;
            }
            return FALSE;
        }
    };

    void OpenPiecePicker()
    {
        PiecePicker picker{*this,marked};
        picker.Load();
        struct DialogTemplate { DLGTEMPLATE header; WORD menu,className,title; };
        const DialogTemplate spec{{WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|DS_MODALFRAME,
            0,0,0,0,280,155},0,0,0};
        if (DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&spec.header,hwnd,PiecePicker::Proc,
                reinterpret_cast<LPARAM>(&picker))==IDOK && picker.selected!=marked)
            SetMarked(std::move(picker.selected));
    }


    struct MissingTextureDialog {
        Window& owner;
        struct Row {
            std::wstring title, subtitle;
            std::vector<int> materials;
            bool recovered=false;
        };
        const TextureSearch* report=nullptr;
        std::vector<Row> rows;
        std::optional<std::filesystem::path> searchFolder;
        bool reviewAgain=false;
        HWND list=nullptr;
        static constexpr int ListId=100, SearchId=101, ReplaceId=102;

        static INT_PTR CALLBACK Proc(HWND dialog,UINT message,WPARAM w,LPARAM l)
        {
            if (message==WM_INITDIALOG) {
                auto& self=*reinterpret_cast<MissingTextureDialog*>(l);
                SetWindowLongPtrW(dialog,DWLP_USER,l);
                SetWindowTextW(dialog,self.report ? L"Buscar texturas" : desktop::Tr(L"Texturas ausentes"));
                RECT ownerRect{};
                GetWindowRect(self.owner.hwnd,&ownerRect);
                SetWindowPos(dialog,HWND_TOP,(ownerRect.left+ownerRect.right-592)/2,
                    (ownerRect.top+ownerRect.bottom-403)/2,592,403,0);
                StyleTextureWindow(dialog);
                const auto control=[&](const wchar_t* kind,const wchar_t* title,DWORD style,
                        int id,int x,int y,int width,int height) {
                    const auto handle=CreateWindowExW(0,kind,title,WS_CHILD|WS_VISIBLE|style,x,y,width,height,dialog,
                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
                    SendMessageW(handle,WM_SETFONT,reinterpret_cast<WPARAM>(self.owner.normal),FALSE);
                    return handle;
                };
                self.list=control(L"LISTBOX",L"",WS_TABSTOP|WS_VSCROLL|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|
                    LBS_NOINTEGRALHEIGHT|LBS_NOTIFY,ListId,28,112,520,180);
                if (!self.report)
                    control(L"BUTTON",desktop::Tr(L"Buscar na pasta…"),WS_TABSTOP|BS_OWNERDRAW,SearchId,22,316,180,35);
                if (!self.report || !self.owner.PendingTextures().empty())
                    control(L"BUTTON",self.report ? L"Resolver pendências…" : desktop::Tr(L"Substituir imagem…"),
                        WS_TABSTOP|BS_OWNERDRAW,ReplaceId,self.report ? 22 : 214,316,187,35);
                control(L"BUTTON",desktop::Tr(L"Fechar"),WS_TABSTOP|BS_OWNERDRAW,IDCANCEL,451,316,103,35);
                SendMessageW(dialog,DM_SETDEFID,GetDlgItem(dialog,ReplaceId) ? ReplaceId : IDCANCEL,0);
                self.Fill(dialog);
                SetFocus(self.list);
                return FALSE;
            }
            auto* self=reinterpret_cast<MissingTextureDialog*>(GetWindowLongPtrW(dialog,DWLP_USER));
            if (!self) return FALSE;
            if (message==WM_ERASEBKGND) return TRUE;
            if (message==WM_PAINT) {
                PAINTSTRUCT paint{};
                const auto dc=BeginPaint(dialog,&paint);
                RECT client{};
                GetClientRect(dialog,&client);
                FillRect(dc,&client,self->owner.background);
                desktop::Glass(dc,{22,19,64,61},Selected,Border,13.f,true);
                desktop::DrawIcon(dc,self->report ? desktop::Icon::Check : desktop::Icon::Image,31,28,24,darkTheme);
                self->owner.Text(dc,self->report ? desktop::Tr(L"Resultado da busca") : desktop::Tr(L"Texturas ausentes"),
                    {78,16,550,43},self->owner.heading,Ink);
                const auto subtitle=self->report
                    ? Number(self->report->found.size())+(self->report->found.size()==1 ? L" recuperada · " : L" recuperadas · ")+
                        Number(self->report->missing.size())+(self->report->missing.size()==1 ? L" pendente" : L" pendentes")
                    : self->rows.size()==1 ? L"1 imagem pendente" : Number(self->rows.size())+L" imagens pendentes";
                self->owner.Text(dc,subtitle,{79,43,551,64},self->owner.smallFont,Muted);
                std::wstring hint = self->report
                    ? (self->report->incomplete ? L"Parte da pasta não pôde ser lida." :
                        self->rows.empty() ? L"Nenhuma referência externa disponível para buscar." : L"Confira as imagens abaixo.")
                    : L"Procure pelo nome original ou selecione uma imagem substituta.";
                self->owner.Text(dc,hint,{23,72,552,95},self->owner.normal,Muted);
                desktop::Glass(dc,{22,106,554,298},Paper,Border,12.f);
                EndPaint(dialog,&paint);
                return TRUE;
            }
            if (message==WM_MEASUREITEM && w==ListId) {
                reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=44;
                return TRUE;
            }
            if (message==WM_CTLCOLORLISTBOX) {
                const auto dc=reinterpret_cast<HDC>(w);
                SetBkColor(dc,Paper);
                return reinterpret_cast<INT_PTR>(self->owner.surfaceBrush);
            }
            if (message==WM_DRAWITEM) {
                const auto& draw=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
                if (draw.CtlID==ListId) {
                    FillRect(draw.hDC,&draw.rcItem,self->owner.surfaceBrush);
                    if (draw.itemID<self->rows.size()) {
                        auto rowBox=draw.rcItem;
                        InflateRect(&rowBox,-3,-2);
                        const auto& row=self->rows[draw.itemID];
                        if (draw.itemState&ODS_SELECTED)
                            desktop::Glass(draw.hDC,rowBox,Selected,draw.itemState&ODS_FOCUS ? Accent : Border,8.f,true);
                        desktop::DrawIcon(draw.hDC,row.recovered ? desktop::Icon::Check : desktop::Icon::Image,
                            rowBox.left+10,rowBox.top+10,19,darkTheme);
                        const COLORREF titleColor=!self->report ? Ink : row.recovered ?
                            (darkTheme ? RGB(137,235,177) : RGB(18,105,59)) :
                            (darkTheme ? RGB(255,163,157) : RGB(162,40,45));
                        self->owner.Text(draw.hDC,row.title,{rowBox.left+39,rowBox.top+1,rowBox.right-10,rowBox.top+22},
                            self->owner.bold,titleColor);
                        self->owner.Text(draw.hDC,row.subtitle,{rowBox.left+39,rowBox.top+21,rowBox.right-10,rowBox.bottom-1},
                            self->owner.smallFont,Muted);
                    }
                } else {
                    const auto glyph=draw.CtlID==SearchId ? desktop::Icon::Open :
                        draw.CtlID==ReplaceId ? desktop::Icon::Image : desktop::Icon::None;
                    self->owner.DrawButton(draw,draw.CtlID==ReplaceId,false,glyph);
                }
                return TRUE;
            }
            if (message==WM_CLOSE || (message==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
                EndDialog(dialog,IDCANCEL);
                return TRUE;
            }
            if (message!=WM_COMMAND) return FALSE;
            if (LOWORD(w)==SearchId) {
                self->searchFolder=AskTextureFolder(dialog);
                if (self->searchFolder) EndDialog(dialog,IDOK);
                return TRUE;
            }
            if (LOWORD(w)==ReplaceId || (LOWORD(w)==ListId && HIWORD(w)==LBN_DBLCLK)) {
                if (self->report) {
                    if (GetDlgItem(dialog,ReplaceId)) {
                        self->reviewAgain=true;
                        EndDialog(dialog,IDOK);
                    }
                    return TRUE;
                }
                const auto index=SendMessageW(self->list,LB_GETCURSEL,0,0);
                if (index>=0 && static_cast<std::size_t>(index)<self->rows.size()) {
                    if (const auto file=AskReferencePath(dialog)) {
                        const auto replacement=ReadTexture(*file);
                        if (replacement.png.empty()) {
                            MessageBoxW(dialog,L"Não foi possível ler a imagem selecionada.",L"Substituir textura",
                                MB_OK|MB_ICONWARNING);
                            return TRUE;
                        }
                        self->owner.ReplaceTextureBindings(self->rows[index].materials,replacement);
                        self->Fill(dialog);
                        if (self->rows.empty()) EndDialog(dialog,IDOK);
                    }
                }
                return TRUE;
            }
            return FALSE;
        }

        void Fill(HWND dialog)
        {
            rows.clear();
            SendMessageW(list,LB_RESETCONTENT,0,0);
            if (report) {
                for (const auto& name:report->found) rows.push_back({name,L"Imagem recuperada",{},true});
                for (const auto& name:report->missing) rows.push_back({name,L"Imagem pendente"});
            } else {
                for (auto& [name,ids] : owner.PendingTextures()) {
                    auto label=std::filesystem::path(name).filename().wstring();
                    auto material=owner.model.colors.at(ids.front()).name;
                    if (material.empty()) material=L"Material "+Number(ids.front());
                    if (ids.size()>1) material+=L"  ·  +"+Number(ids.size()-1);
                    rows.push_back({std::move(label),std::move(material),std::move(ids)});
                }
            }
            for (const auto& row:rows)
                SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(row.title.c_str()));
            SendMessageW(list,LB_SETCURSEL,0,0);
            if (!report) EnableWindow(GetDlgItem(dialog,ReplaceId),!rows.empty());
            InvalidateRect(dialog,nullptr,FALSE);
        }
    };

    void ReplaceTextureBindings(const std::vector<int>& materials,const Surface& replacement)
    {
        for (const auto id:materials) {
            auto& surface=model.colors.at(id);
            textureSearchOriginals.try_emplace(id,surface);
            surface.externalTexture=replacement.externalTexture;
            surface.textured=true;
            surface.png=replacement.png;
            surface.preview=replacement.preview;
            surface.mipmaps=replacement.mipmaps;
            surface.previewWidth=replacement.previewWidth;
            surface.previewHeight=replacement.previewHeight;
            surface.textureMask=(surface.textureMask&~1)|(replacement.textureMask&1);
        }
        ClearPreviewTextures();
        EnableWindow(restoreTextures,TRUE);
        RefreshTextureButton();
        Redraw();
    }

    static void StyleTextureWindow(HWND dialog)
    {
        const BOOL dark=darkTheme;
        const int rounded=2;
        DwmSetWindowAttribute(dialog,20,&dark,sizeof(dark));
        DwmSetWindowAttribute(dialog,33,&rounded,sizeof(rounded));
    }

    void ReviewMissingTextures(const TextureSearch* report=nullptr)
    {
        if (!report && PendingTextures().empty()) return;
        MissingTextureDialog state{*this,report};
        struct DialogTemplate { DLGTEMPLATE header; WORD menu,className,title; };
        const DialogTemplate spec{{WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|DS_MODALFRAME,
            0,0,0,0,280,155},0,0,0};
        DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&spec.header,hwnd,
            MissingTextureDialog::Proc,reinterpret_cast<LPARAM>(&state));
        if (state.searchFolder) StartTextureSearch(*state.searchFolder);
        else if (state.reviewAgain) ReviewMissingTextures();
    }

    static INT_PTR CALLBACK PaintOperation(HWND dialog,UINT message,WPARAM,LPARAM l)
    {
        if (message==WM_INITDIALOG) {
            auto& self=*reinterpret_cast<Window*>(l);
            SetWindowLongPtrW(dialog,DWLP_USER,l);
            SetWindowTextW(dialog,self.operationTitle.c_str());
            StyleTextureWindow(dialog);
            RECT owner{};
            GetWindowRect(self.hwnd,&owner);
            SetWindowPos(dialog,HWND_TOP,(owner.left+owner.right-450)/2,(owner.top+owner.bottom-161)/2,450,161,0);
            return TRUE;
        }
        auto* self=reinterpret_cast<Window*>(GetWindowLongPtrW(dialog,DWLP_USER));
        if (self && message==WM_ERASEBKGND) return TRUE;
        if (message!=WM_PAINT || !self) return FALSE;
        PAINTSTRUCT paint{};
        const auto dc=BeginPaint(dialog,&paint);
        RECT client{};
        GetClientRect(dialog,&client);
        FillRect(dc,&client,self->background);
        desktop::Glass(dc,{21,16,59,54},Selected,Border,12.f,true);
        desktop::DrawIcon(dc,desktop::Icon::Open,29,24,22,darkTheme);
        self->Text(dc,self->operationTitle,{73,14,419,40},self->heading,Ink);
        self->Text(dc,self->operationStatus,{74,41,419,65},self->smallFont,Muted);
        const int left=22,right=client.right-22;
        const int span=std::max(1,right-left-72);
        const int cycle=static_cast<int>((GetTickCount64()/5)%(2*span));
        const int x=left+std::min(cycle,2*span-cycle);
        desktop::Glass(dc,{left,89,right,98},Selected,Border,4.f);
        desktop::Glass(dc,{x,89,x+72,98},Accent,Accent,4.f,true);
        EndPaint(dialog,&paint);
        return TRUE;
    }

    void BeginProgress(const wchar_t* title,const wchar_t* status)
    {
        operationTitle=title;
        operationStatus=status;
        struct DialogTemplate { DLGTEMPLATE header; WORD menu,className,title; };
        const DialogTemplate spec{{WS_POPUP|WS_CAPTION|WS_VISIBLE|DS_MODALFRAME,0,0,0,0,220,78},0,0,0};
        operationProgress=CreateDialogIndirectParamW(GetModuleHandleW(nullptr),&spec.header,hwnd,
            PaintOperation,reinterpret_cast<LPARAM>(this));
        EnableWindow(hwnd,FALSE);
    }

    void EndProgress()
    {
        EnableWindow(hwnd,TRUE);
        if (operationProgress) DestroyWindow(operationProgress);
        operationProgress=nullptr;
        SetActiveWindow(hwnd);
    }

    void StartTextureSearch(const std::filesystem::path& folder)
    {
        if (uvDraft) EndUvEdit(false);
        Model pending;
        for (const auto& [id,surface] : model.colors)
            if (!surface.externalTexture.empty() && surface.png.empty())
                pending.colors.emplace(id,surface);
        if (pending.colors.empty()) {
            const TextureSearch report;
            ReviewMissingTextures(&report);
            output.textureFolder = folder;
            return;
        }
        BeginProgress(L"Buscar texturas",L"Procurando imagens na pasta e nas subpastas…");
        output.textureFolder = folder;
        textureWorker = std::async(std::launch::async,[folder,pending=std::move(pending)]() mutable {
            auto report = SupplyTextures(pending,folder);
            return std::make_pair(std::move(pending),std::move(report));
        });
        SetTimer(hwnd,TextureTimer,40,nullptr);
    }

    void FinishTextureSearch()
    {
        if (!textureWorker.valid() ||
            textureWorker.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        KillTimer(hwnd,TextureTimer);
        EndProgress();
        try {
            auto [resolved,report] = textureWorker.get();
            for (auto& [id,surface] : resolved.colors)
                if (!surface.png.empty()) {
                    textureSearchOriginals.try_emplace(id,model.colors.at(id));
                    model.colors.at(id) = std::move(surface);
                }
            ClearPreviewTextures();
            EnableWindow(restoreTextures,!textureEdits.empty() || !textureSearchOriginals.empty());
            RefreshTextureButton();
            Redraw();
            ReviewMissingTextures(&report);
        } catch (...) {
            MessageBoxW(hwnd,L"Não foi possível concluir a busca nessa pasta.",L"Buscar texturas",MB_OK | MB_ICONWARNING);
        }
    }

    std::size_t FullPieceIndex(int local) const
    {
        if (!appliedRegion)
            return static_cast<std::size_t>(local);
        return local>=0 && static_cast<std::size_t>(local)<regionIndices.size() ?
            regionIndices[local] : model.pieces.size();
    }

    TextureEdit& RememberTexture(std::size_t piece,int material)
    {
        auto [it,inserted]=textureEdits.try_emplace({piece,material});
        if (inserted) {
            const auto& faces=model.pieces[piece].faces;
            for (std::size_t i=0; i<faces.size(); ++i)
                if (faces[i].material==material)
                    it->second.originalFaces.emplace_back(i,faces[i]);
        }
        EnableWindow(restoreTextures,TRUE);
        return it->second;
    }

    void RefreshTextures()
    {
        ClearPreviewTextures();
        RefreshTextureButton();
        if (appliedRegion)
            for (std::size_t i=0; i<regionIndices.size(); ++i)
                regionPieces[i]=model.pieces[regionIndices[i]];
        EnableWindow(restoreTextures,!textureEdits.empty() || !textureSearchOriginals.empty());
        image.reset();
        const auto revision=requested.load();
        SelectPiece(-1);
        if (revision==requested.load()) SchedulePreview();
    }

    bool MaterialInUse(int material) const
    {
        return std::any_of(model.pieces.begin(),model.pieces.end(),[&](const auto& piece) {
            return std::any_of(piece.faces.begin(),piece.faces.end(),[&](const auto& face){return face.material==material;});
        });
    }

    int SetPieceTexture(std::size_t full,int piece,int material,std::optional<Surface> texture,
        bool refresh=true,int existing=0)
    {
        auto& geometry=model.pieces[full];
        const auto base=model.colors.find(material);
        Surface changed;
        if (base!=model.colors.end()) {
            changed.r=base->second.r; changed.g=base->second.g; changed.b=base->second.b;
            changed.name=base->second.name;
            changed.width=base->second.width; changed.height=base->second.height;
            changed.textureMask=base->second.textureMask&~1;
        }
        if (texture) {
            changed.externalTexture=texture->externalTexture;
            changed.png=std::move(texture->png);
            changed.preview=std::move(texture->preview);
            changed.mipmaps=std::move(texture->mipmaps);
            changed.previewWidth=texture->previewWidth;
            changed.previewHeight=texture->previewHeight;
            changed.textureMask|=texture->textureMask&1;
            changed.textured=true;
        }
        const auto id=existing ? existing : model.colors.empty() ? 1 : std::max(1,model.colors.rbegin()->first+1);
        RememberTexture(full,material);
        auto saved=textureEdits.extract({full,material});
        const bool temporary=!saved.mapped().originalFaces.empty() &&
            material!=saved.mapped().originalFaces.front().second.material;
        saved.key().second=id;
        textureEdits.insert(std::move(saved));
        changed.name=(changed.name.empty() ? L"Superfície" : changed.name)+L" · peça "+Number(piece+1);
        const magic::UvProjector projector({},magic::UvBounds(geometry,material));
        for (auto& face : geometry.faces) {
            if (face.material!=material) continue;
            if (texture && !face.mapped) {
                face.uv=projector.Map(geometry,face);
                face.mapped=true;
            }
            face.material=id;
        }
        if (!existing) model.colors.emplace(id,std::move(changed));
        if (temporary && !MaterialInUse(material)) model.colors.erase(material);
        if (refresh) RefreshTextures();
        return id;
    }

    void RestoreTexture(std::optional<std::pair<std::size_t,int>> key = std::nullopt)
    {
        if (uvDraft) EndUvEdit(false);
        for (auto it=textureEdits.begin(); it!=textureEdits.end();) {
            if (key && it->first!=*key) {
                ++it;
                continue;
            }
            auto& full=model.pieces[it->first.first];
            for (const auto& [index,face] : it->second.originalFaces)
                full.faces[index]=face;
            if (!it->second.originalFaces.empty() && it->first.second!=it->second.originalFaces.front().second.material &&
                    !MaterialInUse(it->first.second))
                model.colors.erase(it->first.second);
            it=textureEdits.erase(it);
        }
        if (!key) {
            for (auto& [id,surface] : textureSearchOriginals)
                model.colors.at(id)=std::move(surface);
            textureSearchOriginals.clear();
            output.textureFolder.reset();
        }
        RefreshTextures();
    }

    std::vector<char> UvAnalysisImage(const UvDraft& draft,const Surface* checker)
    {
        const auto& piece=Source()[draft.piece];
        const auto& target=draft.targets.at({draft.piece,draft.material});
        const auto center=(target.projector.bounds.low+target.projector.bounds.high)*.5;
        const auto delta=target.projector.bounds.high-target.projector.bounds.low;
        const auto diagonal=std::max(1e-12,std::sqrt(Dot(delta,delta)));
        constexpr int size=420;
        Canvas frame(size,size);
        std::fill(frame.pixels.begin(),frame.pixels.end(),0xfff3f6fb);
        const Vec3 right{.8,.6,0.};
        const auto toward=Unit(Vec3{-.52,.73,.45});
        const auto up=Unit(Cross(right,toward));
        const auto point=[&](Vec3 p) {
            const auto v=p-center;
            return Projected{size*.5+Dot(v,right)*size*.84/diagonal,
                size*.5-Dot(v,up)*size*.84/diagonal,Dot(v,toward)};
        };
        for (std::size_t i=0;i<piece.faces.size();++i) {
            const auto& face=piece.faces[i];
            if (face.material!=draft.material) continue;
            frame.Draw(point(piece.vertices[face.v[0]]),point(piece.vertices[face.v[1]]),
                point(piece.vertices[face.v[2]]),0,0xffffff,checker,target.projector.Map(piece,target.baseFaces[i]));
        }
        return PreviewForAnalysis(frame,false);
    }

    const Surface* UvChecker(int choice)
    {
        if (!choice) return nullptr;
        auto& result=uvCheckers[choice-1];
        if (result) return &*result;
        result.emplace();
        constexpr int size=384;
        const int cells=choice==2 ? 6 : 8;
        const int tile=size/cells;
        result->previewWidth=result->previewHeight=size;
        result->preview.resize(size*size);
        Gdiplus::Bitmap bitmap(size,size,size*4,PixelFormat32bppARGB,
            reinterpret_cast<BYTE*>(result->preview.data()));
        Gdiplus::Graphics graphics(&bitmap);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
        const DWORD palette[]{0x284b87,0x159589,0xffdb79,0xfa866d,0xb94178,0x31445a,0x76a246,0x926bc4};
        Gdiplus::Font font(L"Segoe UI",15.f,Gdiplus::FontStyleBold,Gdiplus::UnitPixel);
        Gdiplus::Pen grid(Gdiplus::Color(102,255,255,255),1.f);
        Gdiplus::StringFormat centered;
        centered.SetAlignment(Gdiplus::StringAlignmentCenter);
        for (int row=0;row<cells;++row) {
            for (int column=0;column<cells;++column) {
                const int x=column*tile,y=row*tile;
                const auto color=choice==1 ? ((row+column)%2 ? 0xe1e5ec : 0x374153) :
                    palette[(row*3+column)%std::size(palette)];
                Gdiplus::SolidBrush fill(Gdiplus::Color(0xff000000|color));
                graphics.FillRectangle(&fill,x,y,tile,tile);
                graphics.DrawLine(&grid,x,y,x+tile,y);
                graphics.DrawLine(&grid,x,y,x,y+tile);
                if (choice==1) continue;
                const auto brightness=GetRValue(RGB((color>>16)&255,(color>>8)&255,color&255))+
                    2*((color>>8)&255)+(color&255);
                Gdiplus::SolidBrush ink(Gdiplus::Color(brightness>585 ? 0xff172234 : 0xffffffff));
                Gdiplus::Pen arrows(Gdiplus::Color(brightness>585 ? 0xff172234 : 0xffffffff),2.f);
                const auto label=choice==2 ? std::wstring(1,wchar_t(L'A'+row))+std::to_wstring(column+1) :
                    std::to_wstring(row*cells+column+1);
                const Gdiplus::RectF box(float(x),float(y+4),float(tile),23.f);
                graphics.DrawString(label.c_str(),-1,&font,box,&centered,&ink);
                const auto mid=x+tile/2, top=y+tile-20;
                graphics.DrawLine(&arrows,mid,top,mid,top+11);
                graphics.DrawLine(&arrows,mid,top,mid-4,top+4);
                graphics.DrawLine(&arrows,mid,top,mid+4,top+4);
            }
        }
        graphics.Flush(Gdiplus::FlushIntentionSync);
        MakeMipmaps(*result);
        return &*result;
    }

    struct UvEditor {
        Window& owner;
        HWND projection=nullptr, axis=nullptr, checker=nullptr;
        std::array<HWND,4> sliders{}, edits{};
        std::vector<std::pair<HWND,RECT>> controls;
        static constexpr int LogicalWidth=426;
        int cursorWidth=LogicalWidth;
        int X(int value) const { return static_cast<int>(std::lround(value*double(cursorWidth)/LogicalWidth)); }
        RECT Fit(RECT area) const { area.left=X(area.left); area.right=X(area.right); return area; }

        void Resize(HWND dialog)
        {
            RECT area{};
            GetClientRect(dialog,&area);
            cursorWidth=std::max(1L,area.right);
            for (const auto& [control,layout] : controls) {
                const auto fit=Fit(layout);
                SetWindowPos(control,nullptr,fit.left,fit.top,fit.right-fit.left,fit.bottom-fit.top,
                    SWP_NOZORDER|SWP_NOACTIVATE);
            }
        }
        std::future<magic::UvAdvice> worker;
        std::wstring status=L"Ajuste o mapa e confira o resultado na vista otimizada.";
        bool syncing=false;
        unsigned revision=0, requestedRevision=0;
        static constexpr int Projection=100,Axis=101,Checker=102,Search=103,Suggest=104,
            Reset=105,Orbit=106,Smaller=107,Larger=108,Slider=110,NumberField=120;
        static constexpr int FirstY=146,Row=34;
        static constexpr const wchar_t* Projections[]{L"UV original",L"Caixa por face",L"Planar",L"Esférica",L"Cilíndrica"};
        static constexpr const wchar_t* Axes[]{L"Eixo X",L"Eixo Y",L"Eixo Z"};
        static constexpr const wchar_t* Checkers[]{L"Textura original",L"Quadriculado",L"Grade A1 colorida",L"Grade numerada"};
        static constexpr std::array<double,4> Min{.1,0.,-2.,-2.},Max{20.,360.,2.,2.},Step{100.,1.,100.,100.};
        static constexpr std::array<double magic::UvMapping::*,4> Fields{
            &magic::UvMapping::repeat,&magic::UvMapping::angle,&magic::UvMapping::offsetU,&magic::UvMapping::offsetV};

        HWND Control(HWND dialog,const wchar_t* kind,const wchar_t* text,DWORD style,
            int id,int x,int y,int w,int h)
        {
            const auto handle=CreateWindowExW(0,kind,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,dialog,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
            SendMessageW(handle,WM_SETFONT,reinterpret_cast<WPARAM>(owner.normal),TRUE);
            owner.StyleInput(handle,kind);
            controls.push_back({handle,{x,y,x+w,y+h}});
            return handle;
        }

        void Refresh(HWND dialog)
        {
            syncing=true;
            const auto& draft=*owner.uvDraft;
            SetWindowTextW(projection,desktop::Tr(Projections[static_cast<int>(draft.mapping.projection)]));
            SetWindowTextW(axis,Axes[draft.mapping.axis]);
            SetWindowTextW(checker,Checkers[draft.checker]);
            const auto mode=draft.mapping.projection;
            EnableWindow(axis,mode!=magic::UvProjection::Original && mode!=magic::UvProjection::Box);
            for (int i=0;i<4;++i) {
                const auto value=draft.mapping.*Fields[i];
                SendMessageW(sliders[i],TBM_SETPOS,TRUE,std::lround(value*Step[i]));
                SetWindowTextW(edits[i],owner.FormatMeasure(value,3).c_str());
                InvalidateRect(sliders[i],nullptr,FALSE);
            }
            syncing=false;
            PaintChange(dialog);
        }

        void PaintChange(HWND dialog, bool cameraChanged=false)
        {
            if (cameraChanged) owner.image.reset();
            owner.uvFrameDirty=!cameraChanged;
            InvalidateRect(owner.hwnd,&owner.view,FALSE);
            const auto area=Fit({8,348,418,386});
            InvalidateRect(dialog,&area,FALSE);
        }

        void UpdateMapping(magic::UvMapping settings)
        {
            auto& draft=*owner.uvDraft;
            ++revision;
            const bool newProjection=settings.projection!=draft.mapping.projection || settings.axis!=draft.mapping.axis;
            if (newProjection) owner.InvalidateUvScene();
            draft.mapping=settings;
            for (auto& [key,target] : draft.targets) {
                if (newProjection) target.projected.clear();
                target.projector=magic::UvProjector(settings,target.projector.bounds);
            }
        }

        void SetMapping(HWND dialog,magic::UvMapping mapping)
        {
            UpdateMapping(mapping);
            Refresh(dialog);
        }

        void SuggestMapping(HWND dialog)
        {
            auto& draft=*owner.uvDraft;
            if (worker.valid()) return;
            if (!draft.checker) draft.checker=2;
            Refresh(dialog);
            const auto colors=owner.UvChecker(draft.checker);
            const auto picture=owner.UvAnalysisImage(draft,colors);
            if (picture.empty()) {
                status=L"Não foi possível preparar a vista do UV Checker.";
                PaintChange(dialog);
                return;
            }
            auto selected=ReadText(owner.localModel,95);
            std::packaged_task<magic::UvAdvice()> task([selected=std::move(selected),picture,
                    settings=draft.mapping] { return magic::ReviewUv(selected,picture,settings); });
            requestedRevision=revision;
            worker=task.get_future();
            std::thread(std::move(task)).detach();
            EnableWindow(GetDlgItem(dialog,Suggest),FALSE);
            status=L"Analisando a grade UV no Ollama…";
            PaintChange(dialog);
            SetTimer(dialog,1,150,nullptr);
        }

        static INT_PTR CALLBACK Proc(HWND dialog,UINT message,WPARAM w,LPARAM l)
        {
            if (message==WM_INITDIALOG) {
                auto& self=*reinterpret_cast<UvEditor*>(l);
                SetWindowLongPtrW(dialog,DWLP_USER,l);
                const DWORD button=WS_TABSTOP|BS_OWNERDRAW;
                self.projection=self.Control(dialog,L"BUTTON",L"",button,Projection,8,44,267,28);
                self.axis=self.Control(dialog,L"BUTTON",L"",button,Axis,284,44,134,28);
                self.checker=self.Control(dialog,L"BUTTON",L"",button,Checker,8,100,236,28);
                self.Control(dialog,L"BUTTON",L"Buscar imagem…",button,Search,253,100,165,28);
                for (int i=0;i<4;++i) {
                    self.sliders[i]=self.Control(dialog,TRACKBAR_CLASSW,L"",WS_TABSTOP|TBS_NOTICKS,Slider+i,
                        121,FirstY+Row*i,223,27);
                    SendMessageW(self.sliders[i],TBM_SETRANGEMIN,FALSE,std::lround(Min[i]*Step[i]));
                    SendMessageW(self.sliders[i],TBM_SETRANGEMAX,TRUE,std::lround(Max[i]*Step[i]));
                    self.edits[i]=self.Control(dialog,L"EDIT",L"",WS_TABSTOP|ES_CENTER|WS_BORDER,NumberField+i,
                        351,FirstY+Row*i+2,72,25);
                    SendMessageW(self.edits[i],EM_SETLIMITTEXT,10,0);
                }
                self.Control(dialog,L"BUTTON",L"Girar",button,Orbit,8,286,94,28);
                self.Control(dialog,L"BUTTON",L"−",button,Smaller,110,286,47,28);
                self.Control(dialog,L"BUTTON",L"+",button,Larger,165,286,47,28);
                self.Control(dialog,L"BUTTON",L"Sugerir com IA",button,Suggest,221,286,197,28);
                self.Control(dialog,L"BUTTON",L"Redefinir mapa",button,Reset,8,321,172,27);
                self.Control(dialog,L"BUTTON",desktop::Tr(L"Cancelar"),button,IDCANCEL,178,386,111,29);
                self.Control(dialog,L"BUTTON",desktop::Tr(L"Aplicar"),button,IDOK,297,386,121,29);
                self.Resize(dialog);
                self.Refresh(dialog);
                return TRUE;
            }
            auto* self=reinterpret_cast<UvEditor*>(GetWindowLongPtrW(dialog,DWLP_USER));
            if (!self || !self->owner.uvDraft) return FALSE;
            auto& draft=*self->owner.uvDraft;
            if (message==WM_SIZE) {
                self->Resize(dialog);
                return TRUE;
            }
            if (message==WM_ERASEBKGND) return TRUE;
            if (message==WM_PAINT) {
                PAINTSTRUCT paint{};
                const auto dc=BeginPaint(dialog,&paint);
                RECT client{};
                GetClientRect(dialog,&client);
                FillRect(dc,&client,self->owner.background);
                self->owner.Box(dc,client,Paper,Border,11);
                const auto text=[&](const wchar_t* label,RECT rect,HFONT font,COLORREF color) {
                    self->owner.Text(dc,label,self->Fit(rect),font,color);
                };
                text(L"Projeção",{8,16,275,40},self->owner.smallFont,Muted);
                text(L"Eixo",{284,16,418,40},self->owner.smallFont,Muted);
                text(L"UV Checker",{8,74,418,96},self->owner.smallFont,Muted);
                const wchar_t* labels[]{desktop::Tr(L"Repetição"),desktop::Tr(L"Rotação"),L"Deslocar U",L"Deslocar V"};
                for (int i=0;i<4;++i)
                    text(labels[i],{8,FirstY+Row*i,121,FirstY+Row*i+28},self->owner.smallFont,Ink);
                auto status=self->Fit({8,350,418,385});
                const auto font=SelectObject(dc,self->owner.smallFont);
                SetTextColor(dc,Muted);
                SetBkMode(dc,TRANSPARENT);
                DrawTextW(dc,self->status.c_str(),-1,&status,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS);
                SelectObject(dc,font);
                EndPaint(dialog,&paint);
                return TRUE;
            }
            if (message==WM_DRAWITEM) {
                const auto& draw=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
                const auto glyph=draw.CtlID==Search ? desktop::Icon::Open :
                    draw.CtlID==Suggest ? desktop::Icon::Orbit : draw.CtlID==Reset ? desktop::Icon::Undo : desktop::Icon::None;
                self->owner.DrawButton(draw,draw.CtlID==IDOK,false,glyph);
                if (draw.CtlID==Projection || draw.CtlID==Axis || draw.CtlID==Checker)
                    desktop::DrawIcon(draw.hDC,desktop::Icon::Chevron,draw.rcItem.right-14,
                        (draw.rcItem.top+draw.rcItem.bottom-12)/2,12);
                return TRUE;
            }
            if (message==WM_NOTIFY) {
                const auto& notification=*reinterpret_cast<NMHDR*>(l);
                if (notification.idFrom>=Slider && notification.idFrom<Slider+4 && notification.code==NM_CUSTOMDRAW) {
                    SetWindowLongPtrW(dialog,DWLP_MSGRESULT,self->owner.DrawSlider(*reinterpret_cast<NMCUSTOMDRAW*>(l)));
                    return TRUE;
                }
            }
            if (message==WM_CTLCOLOREDIT || message==WM_CTLCOLORSTATIC || message==WM_CTLCOLORLISTBOX) {
                const auto dc=reinterpret_cast<HDC>(w);
                SetTextColor(dc,Ink);
                SetBkColor(dc,Paper);
                return reinterpret_cast<INT_PTR>(self->owner.surfaceBrush);
            }
            if (message==WM_HSCROLL) {
                for (int i=0;i<4;++i) {
                    if (reinterpret_cast<HWND>(l)!=self->sliders[i]) continue;
                    const auto code=LOWORD(w);
                    if (code==TB_THUMBTRACK) draft.sliderTracking=true;
                    if ((code==TB_THUMBPOSITION || code==TB_ENDTRACK) &&
                            std::exchange(draft.sliderTracking,false)) self->PaintChange(dialog);
                    auto settings=draft.mapping;
                    settings.*Fields[i]=SendMessageW(self->sliders[i],TBM_GETPOS,0,0)/Step[i];
                    if (!magic::SameUvMapping(settings,draft.mapping)) self->SetMapping(dialog,settings);
                    return TRUE;
                }
            }
            if (message==WM_TIMER && w==1 && self->worker.valid() &&
                    self->worker.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
                KillTimer(dialog,1);
                EnableWindow(GetDlgItem(dialog,Suggest),TRUE);
                try {
                    const auto result=self->worker.get();
                    if (self->revision==self->requestedRevision) {
                        if (magic::SameUvMapping(result.mapping,draft.mapping)) {
                            self->status=L"A IA recomenda manter os parâmetros atuais.";
                        } else {
                            self->status=L"Sugestão carregada. Revise e aplique. "+result.explanation.substr(0,135);
                            self->SetMapping(dialog,result.mapping);
                        }
                    } else
                        self->status=L"O mapa mudou durante a análise. Solicite outra sugestão se quiser.";
                } catch (const magic::OllamaUnavailable&) {
                    self->status=L"Ollama indisponível. Abra o Ollama e tente de novo.";
                } catch (const std::exception& error) {
                    self->status=magic::FromUtf8(error.what()).substr(0,260);
                }
                self->PaintChange(dialog);
                return TRUE;
            }
            if (message==WM_CLOSE) {
                PostMessageW(self->owner.hwnd,FinishUvMessage,0,0);
                return TRUE;
            }
            if (message!=WM_COMMAND || self->syncing) return FALSE;
            const int id=LOWORD(w),event=HIWORD(w);
            if (id>=NumberField && id<NumberField+4 && event==EN_CHANGE) {
                const int i=id-NumberField;
                const auto value=ReadMeasure(self->edits[i]);
                if (value && *value>=Min[i] && *value<=Max[i]) {
                    auto settings=draft.mapping;
                    settings.*Fields[i]=i==1 ? std::round(*value) : *value;
                    self->UpdateMapping(settings);
                    SendMessageW(self->sliders[i],TBM_SETPOS,TRUE,std::lround(*value*Step[i]));
                    self->PaintChange(dialog);
                }
                return TRUE;
            }
            if (event==BN_CLICKED && (id==Projection || id==Axis || id==Checker)) {
                auto settings=draft.mapping;
                if (id==Projection)
                    settings.projection=static_cast<magic::UvProjection>(self->owner.PickMenu(self->projection,
                        {desktop::Tr(Projections[0]),desktop::Tr(Projections[1]),desktop::Tr(Projections[2]),desktop::Tr(Projections[3]),desktop::Tr(Projections[4])},
                        static_cast<int>(settings.projection),true));
                else if (id==Axis)
                    settings.axis=self->owner.PickMenu(self->axis,{Axes[0],Axes[1],Axes[2]},settings.axis,true);
                else
                    draft.checker=self->owner.PickMenu(self->checker,{Checkers[0],Checkers[1],Checkers[2],Checkers[3]},
                        draft.checker,true);
                self->SetMapping(dialog,settings);
                return TRUE;
            }
            switch (id) {
                case Search:
                    if (const auto file=AskReferencePath(dialog)) {
                        auto texture=ReadTexture(*file);
                        if (texture.png.empty()) self->status=L"Não foi possível ler a imagem selecionada.";
                        else {
                            self->owner.ClearPreviewTextures();
                            ++self->revision;
                            draft.replacement=std::move(texture);
                            draft.checker=0;
                            self->status=L"Imagem selecionada · "+file->filename().wstring().substr(0,150);
                        }
                        self->Refresh(dialog);
                    }
                    return TRUE;
                case Suggest:
                    self->SuggestMapping(dialog);
                    return TRUE;
                case Reset:
                    self->status=L"Parâmetros UV originais restaurados na prévia.";
                    self->SetMapping(dialog,{});
                    return TRUE;
                case Orbit: case Smaller: case Larger: {
                    auto& camera=self->owner.CameraFor(self->owner.Split3D() ? 1 : 0);
                    if (id==Orbit) {camera.orientation=0; camera.azimuth+=.65;}
                    else camera.zoom=std::clamp(camera.zoom*(id==Larger ? 1.25 : .8),.05,50.);
                    self->PaintChange(dialog,true);
                    return TRUE;
                }
                case IDOK:
                    for (int i=0;i<4;++i) {
                        const auto value=ReadMeasure(self->edits[i]);
                        if (!value || *value<Min[i] || *value>Max[i]) {
                            self->status=L"Verifique os valores destacados na edição do mapa.";
                            self->PaintChange(dialog);
                            SetFocus(self->edits[i]);
                            return TRUE;
                        }
                    }
                    PostMessageW(self->owner.hwnd,FinishUvMessage,1,0);
                    return TRUE;
                case IDCANCEL:
                    PostMessageW(self->owner.hwnd,FinishUvMessage,0,0);
                    return TRUE;
            }
            return FALSE;
        }
    };

    int OriginalMaterial(std::size_t full,int material) const
    {
        const auto edit=textureEdits.find({full,material});
        return edit!=textureEdits.end() && !edit->second.originalFaces.empty() ?
            edit->second.originalFaces.front().second.material : material;
    }

    std::vector<std::pair<int,int>> MappingMaterials() const
    {
        std::map<int,std::pair<int,int>> groups;
        const auto& source=Source();
        for (int i=0;i<static_cast<int>(source.size());++i) {
            std::set<int> materials;
            for (const auto& face : source[i].faces) materials.insert(face.material);
            for (const int material : materials) {
                const auto origin=OriginalMaterial(FullPieceIndex(i),material);
                auto [slot,fresh]=groups.try_emplace(origin,std::pair{i,material});
                if (!fresh && marked.count(i) && !marked.count(slot->second.first))
                    slot->second={i,material};
            }
        }
        std::vector<std::pair<int,int>> result;
        for (const auto& [group,choice] : groups) result.push_back(choice);
        return result;
    }

    std::wstring MaterialName(int material) const
    {
        const auto found=model.colors.find(material);
        return found==model.colors.end() || found->second.name.empty() ?
            L"Material "+std::to_wstring(material) : found->second.name;
    }

    bool ValidMappingMaterial() const
    {
        return mappingPiece>=0 && mappingPiece<static_cast<int>(Source().size()) &&
            std::any_of(Source()[mappingPiece].faces.begin(),Source()[mappingPiece].faces.end(),
                [&](const auto& face){return face.material==mappingMaterial;});
    }

    void SyncMappingMaterial(bool followSelection=false)
    {
        if (followSelection && marked.size()==1 && !uvDraft) {
            const int piece=*marked.begin();
            if (piece>=0 && piece<static_cast<int>(Source().size()) && !Source()[piece].faces.empty()) {
                const auto& faces=Source()[piece].faces;
                if (std::none_of(faces.begin(),faces.end(),[&](const auto& face){return face.material==mappingMaterial;}))
                    mappingMaterial=faces.front().material;
                mappingPiece=piece;
            }
        }
        if (!ValidMappingMaterial()) {
            const auto choices=MappingMaterials();
            const auto preferred=std::find_if(choices.begin(),choices.end(),[&](const auto& choice) {
                const auto found=model.colors.find(choice.second);
                return marked.count(choice.first) || (found!=model.colors.end() && found->second.textured);
            });
            std::tie(mappingPiece,mappingMaterial)=preferred!=choices.end() ? *preferred :
                choices.empty() ? std::pair{-1,0} : choices.front();
        }
        SetWindowTextW(mappingMaterialButton,mappingPiece>=0 ? MaterialName(mappingMaterial).c_str() : L"Sem material");
        EnableWindow(mappingMaterialButton,mappingPiece>=0 && !uvDraft);
        EnableWindow(mappingPicker,mappingPiece>=0 && MeshReady() && !uvDraft);
        EnableWindow(mappingScope,mappingPiece>=0 && !uvDraft);
        EnableWindow(mappingEdit,mappingPiece>=0 && MeshReady());
    }

    HMENU materialHoverMenu=nullptr;
    std::vector<int> materialMenuIds;
    std::optional<int> materialHover;
    std::vector<std::uint32_t> materialHoverPixels;

    UINT TrackMaterialMenu(HMENU menu,HWND button,std::vector<int> ids,bool alignRight=false)
    {
        materialHoverMenu=menu;
        materialMenuIds=std::move(ids);
        RECT area{};
        GetWindowRect(button,&area);
        const auto selected=TrackPopupMenu(menu,TPM_RETURNCMD|(alignRight ? TPM_RIGHTALIGN : TPM_LEFTALIGN),
            alignRight ? area.right : area.left,area.bottom,0,hwnd,nullptr);
        materialHoverMenu=nullptr;
        materialMenuIds.clear();
        SetMaterialHover(std::nullopt);
        return selected;
    }

    void SetMaterialHover(std::optional<int> id)
    {
        if (id==materialHover) return;
        materialHover=id;
        InvalidateRect(hwnd,&view,FALSE);
        UpdateWindow(hwnd);
    }

    const std::uint32_t* ViewportPixels()
    {
        if (!materialHover || image->materials.size()!=image->pixels.size() || image->owners.size()!=image->pixels.size())
            return image->pixels.data();
        std::set<int> aliases{*materialHover};
        for (const auto& [key,edit] : textureEdits)
            if (!edit.originalFaces.empty() && edit.originalFaces.front().second.material==*materialHover)
                aliases.insert(key.second);
        materialHoverPixels=image->pixels;
        for (std::size_t i=0;i<materialHoverPixels.size();++i) {
            if (image->owners[i]<0 || !aliases.count(image->materials[i])) continue;
            const auto rgb=materialHoverPixels[i];
            const unsigned light=((rgb>>16)&255)*3+((rgb>>8)&255)*6+(rgb&255);
            materialHoverPixels[i]=0xff000000u | ((16+light/46)<<16) | ((115+light/27)<<8) | (174+light/34);
        }
        return materialHoverPixels.data();
    }

    void ChooseMappingMaterial()
    {
        const auto list=MappingMaterials();
        if (list.empty()) return;
        const auto menu=CreatePopupMenu();
        if (!menu) return;
        std::vector<int> ids;
        const auto current=OriginalMaterial(FullPieceIndex(mappingPiece),mappingMaterial);
        for (std::size_t i=0;i<list.size();++i) {
            const auto [piece,material]=list[i];
            const auto group=OriginalMaterial(FullPieceIndex(piece),material);
            ids.push_back(group);
            auto name=MaterialName(group);
            AppendMenuW(menu,MF_STRING|(group==current ? MF_CHECKED : MF_UNCHECKED),i+1,name.c_str());
        }
        const auto choice=TrackMaterialMenu(menu,mappingMaterialButton,std::move(ids),true);
        DestroyMenu(menu);
        if (choice) {
            std::tie(mappingPiece,mappingMaterial)=list[choice-1];
            SyncMappingMaterial();
            Redraw(false);
        }
    }

    void EditTextureMapping(int piece,std::size_t full,int material)
    {
        if (uvDraft) EndUvEdit(false);
        if (piece<0 || full>=model.pieces.size() || !MeshReady()) return;
        mappingPiece=piece;
        mappingMaterial=material;
        inspectorTab=4;
        scroll=scrollTarget=0;
        const auto old=textureEdits.find({full,material});
        const auto settings=old==textureEdits.end() ? magic::UvMapping{} : old->second.mapping;
        uvDraft=UvDraft{piece,material,settings};
        InvalidateUvScene();
        StartNavigationMesh();
        const int group=OriginalMaterial(full,material);
        const auto original=model.colors.find(group);
        std::set<int> equivalent{group};
        if (original!=model.colors.end() && !original->second.png.empty()) {
            for (const auto& [id,surface] : model.colors)
                if (id!=group && surface.png==original->second.png) equivalent.insert(id);
        }
        for (int i=0;i<static_cast<int>(Source().size());++i) {
            if (!mapAll && i!=piece) continue;
            const auto index=FullPieceIndex(i);
            const auto& geometry=model.pieces[index];
            std::set<int> used;
            for (const auto& face : geometry.faces) used.insert(face.material);
            for (const auto id : used) {
                if (mapAll ? !equivalent.count(OriginalMaterial(index,id)) : id!=material) continue;
                auto [slot,inserted]=uvDraft->targets.try_emplace({i,id},UvTarget{
                    index,magic::UvProjector(settings,magic::UvBounds(geometry,id)),geometry.faces});
                const auto originalEdit=textureEdits.find({index,id});
                if (originalEdit!=textureEdits.end())
                    for (const auto& [j,face] : originalEdit->second.originalFaces)
                        slot->second.baseFaces[j]=face;
            }
        }
        if (!uvDraft->targets.count({piece,material})) {
            uvDraft.reset();
            return;
        }
        uvPanel=std::make_unique<UvEditor>(UvEditor{*this});
        struct DialogTemplate { DLGTEMPLATE header; WORD menu, className, title; };
        const DialogTemplate spec{{WS_CHILD|WS_VISIBLE|WS_CLIPCHILDREN|DS_CONTROL,WS_EX_CONTROLPARENT,0,0,0,220,195},0,0,0};
        uvPanelWindow=CreateDialogIndirectParamW(GetModuleHandleW(nullptr),&spec.header,mappingViewport,
            UvEditor::Proc,reinterpret_cast<LPARAM>(uvPanel.get()));
        if (!uvPanelWindow) {
            uvPanel.reset();
            uvDraft.reset();
            mappingStatus=L"Não foi possível abrir a edição UV.";
        }
        SyncMappingMaterial();
        EnableWindow(apply,!uvDraft && Ready());
        Layout();
        Redraw();
    }

    void EndUvEdit(bool commit)
    {
        if (!uvDraft) return;
        if (uvPanelWindow) DestroyWindow(uvPanelWindow);
        uvPanelWindow=nullptr;
        uvPanel.reset();
        ShowWindow(mappingViewport,SW_HIDE);
        ClearPreviewTextures();
        auto draft=std::move(*uvDraft);
        uvDraft.reset();
        bool changed=false;
        std::map<int,int> replaced;
        if (commit) {
            for (const auto& [key,target] : draft.targets) {
                const auto [piece,material]=key;
                const auto found=textureEdits.find({target.full,material});
                const auto previous=found==textureEdits.end() ? magic::UvMapping{} : found->second.mapping;
                if (magic::SameUvMapping(previous,draft.mapping) && !draft.replacement) continue;
                auto& saved=RememberTexture(target.full,material);
                auto& item=model.pieces[target.full];
                for (const auto& [index,original] : saved.originalFaces) {
                    auto& face=item.faces[index];
                    face.uv=target.projector.Map(item,target.baseFaces[index]);
                    face.mapped=true;
                }
                saved.mapping=draft.mapping;
                changed=true;
                if (draft.replacement) {
                    if (!replaced.count(material))
                        replaced[material]=SetPieceTexture(target.full,piece,material,*draft.replacement,false);
                    else
                        SetPieceTexture(target.full,piece,material,std::nullopt,false,replaced.at(material));
                    if (piece==mappingPiece && material==mappingMaterial) mappingMaterial=replaced.at(material);
                }
            }
        }
        mappingStatus=changed ? L"Mapeamento aplicado." : L"";
        if (changed) RefreshTextures();
        SyncMappingMaterial();
        EnableWindow(apply,Ready());
        Layout();
        Redraw();
    }


    static Vec3 InverseAxes(Vec3 point,Vec3 factors)
    {
        return {point.x/factors.x,point.y/factors.y,point.z/factors.z};
    }

    static Vec3 AxisOnly(Vec3 delta,int axis)
    {
        if (!axis)
            return delta;
        Vec3 result{};
        result.*DimAxes[axis-1]=delta.*DimAxes[axis-1];
        return result;
    }

    Vec3 DraftVertex(Vec3 point) const
    {
        const auto factors=Factors();
        auto scaled=ScaleAxes(point,factors);
        if (transform->mode==TransformMode::Rotate)
            scaled=RotateAbout(scaled,ScaleAxes(transform->pivot,factors),transform->axis,transform->angle);
        else
            scaled=scaled+transform->offset;
        return InverseAxes(scaled,factors);
    }

    Vec3 PieceCenter(int piece) const
    {
        const auto& vertices=Source()[piece].vertices;
        Vec3 low=vertices.front(),high=low;
        for (const auto v : vertices) {
            low={std::min(low.x,v.x),std::min(low.y,v.y),std::min(low.z,v.z)};
            high={std::max(high.x,v.x),std::max(high.y,v.y),std::max(high.z,v.z)};
        }
        return (low+high)*.5;
    }

    void PreviewTransform()
    {
        if (transform)
            transformNeedsRender=true;
        else
            image.reset();
        InvalidateRect(hwnd,nullptr,FALSE);
    }

    void ToggleTransformControls()
    {
        for (const auto item : {import,batch,textureFolder,restoreTextures,crop,combo,detailSlider,editPlan,exportDxf,
                chooseReference,removeReference,unit,measureUnit,proportions,factorEdit,
                applyFactor,apply})
            if (item)
                EnableWindow(item,!transform);
        for (const auto item : dimensions)
            if (item)
                EnableWindow(item,!transform);
        for (const auto item : enlarge)
            EnableWindow(item,!transform);
        EnableWindow(restoreTextures,!transform && (!textureEdits.empty() || !textureSearchOriginals.empty()));
        Layout();
        PreviewTransform();
    }

    void SyncTransformSliders()
    {
        if (!transform)
            return;
        const auto extent=ScaleAxes(Dimensions(bounds),Factors());
        const int range=static_cast<int>(std::clamp(std::ceil(std::max({extent.x,extent.y,extent.z})*1000.),1000.,1000000.));
        for (int i=0;i<3;++i) {
            const auto slider=offsetSliders[i];
            const auto value=transform->offset.*DimAxes[i]*1000.;
            const auto sliderRange=static_cast<int>(std::max(double(range),std::min(std::ceil(std::abs(value)),1.e8)));
            SendMessageW(slider,TBM_SETRANGEMIN,FALSE,-sliderRange);
            SendMessageW(slider,TBM_SETRANGEMAX,FALSE,sliderRange);
            SendMessageW(slider,TBM_SETPOS,TRUE,std::lround(std::clamp(value,-double(sliderRange),double(sliderRange))));
            EnableWindow(slider,!transform->axis || transform->axis==i+1);
        }
    }

    Bounds TransformBounds() const
    {
        if (transform ? transform->whole : marked.empty())
            return bounds;
        Bounds area{{INFINITY,INFINITY,INFINITY},{-INFINITY,-INFINITY,-INFINITY}};
        for (int i=0;i<static_cast<int>(Source().size());++i)
            if (transform ? transform->Affects(i) : marked.count(i)!=0)
                for (const auto p : Source()[i].vertices) {
                    area.low={std::min(area.low.x,p.x),std::min(area.low.y,p.y),std::min(area.low.z,p.z)};
                    area.high={std::max(area.high.x,p.x),std::max(area.high.y,p.y),std::max(area.high.z,p.z)};
                }
        return area;
    }

    Vec3 PivotAt(const Bounds& area) const
    {
        const auto& alignment=output.alignment;
        const bool isWhole=transform ? transform->whole : marked.empty();
        if (imported && isWhole && (alignment.vertex || std::any_of(alignment.fraction.begin(),alignment.fraction.end(),
                [](const auto& value){return value.has_value();}) || alignment.xy!=OriginAlignment::Horizontal::Initial ||
                alignment.z!=OriginAlignment::Vertical::Initial))
            return ExportOrigin();
        const auto midpoint=(area.low+area.high)*.5;
        return {midpoint.x,midpoint.y,pivotHeight==0 ? area.low.z : pivotHeight==2 ? area.high.z : midpoint.z};
    }

    void SelectTransformScope(bool whole)
    {
        auto& item=*transform;
        if ((whole && item.mode==TransformMode::Align) || (!whole && item.piece<0))
            return;
        item.whole=whole;
        item.origin=PivotAt(TransformBounds());
        item.pivot=item.pivotChoice==1 ? (imported ? ExportOrigin() : Vec3{}) : item.origin;
        item.anchor=item.origin;
        item.snapPoint.reset();
        PreviewTransform();
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
    }

    void SyncTransformChecks()
    {
        const auto check=[](HWND button,bool selected) {
            SendMessageW(button,BM_SETCHECK,selected ? BST_CHECKED : BST_UNCHECKED,0);
        };
        check(transformWhole,transform->whole);
        check(transformPiece,!transform->whole);
        for (int i=0;i<4;++i) {
            check(axisButtons[i],i==transform->axis);
        }
        for (int i=0;i<3;++i)
            check(pivotButtons[i],i==transform->pivotChoice);
    }

    void StartPieceTransform(int piece,TransformMode mode,bool grouped=false)
    {
        if (uvDraft) EndUvEdit(false);
        if (!Ready() || cropOpen || (piece<0 && mode==TransformMode::Align) ||
                (piece>=0 && static_cast<std::size_t>(piece)>=Source().size()))
            return;
        transform=Transform{mode,piece,piece<0};
        transform->snap=snap3D;
        if (grouped)
            transform->members=marked;
        transform->origin=transform->pivot=transform->anchor=PivotAt(TransformBounds());
        SetWindowTextW(transformPiece,grouped ? L"Peças marcadas" : desktop::Tr(L"Peça"));
        transform->axis=mode==TransformMode::Rotate ? 3 : 0;
        EnableWindow(transformWhole,mode!=TransformMode::Align);
        EnableWindow(transformPiece,piece>=0);
        SyncTransformChecks();
        SendMessageW(angleSlider,TBM_SETPOS,TRUE,0);
        SetWindowTextW(transformAngle,L"0");
        SyncTransformSliders();
        scroll=0;
        ToggleTransformControls();
    }

    void BeginCopy(POINT mouse,int hit)
    {
        if (hit<0)
            return;
        const int pane=ViewAt(mouse);
        if (!displayProjections[pane])
            return;
        Transform draft{TransformMode::Move,hit};
        if (marked.count(hit))
            draft.members=marked;
        draft.copy=true;
        draft.pane=pane;
        draft.drag=true;
        draft.snap=snap3D;
        draft.start=mouse;
        transform=std::move(draft);
        transformProjection=displayProjections[pane];
        transform->origin=PivotAt(TransformBounds());
        transform->anchor=NearestSnap(hit,mouse,snap3D).value_or(transform->origin);
        SetCapture(hwnd);
        PreviewTransform();
    }

    void EndCopy(bool commit)
    {
        const auto factors=Factors();
        std::vector<Piece> copies;
        if (commit && Dot(transform->offset,transform->offset)>1e-16) {
            for (int i=0;i<static_cast<int>(Source().size());++i)
                if (transform->Affects(i)) {
                    auto& copy=copies.emplace_back(Source()[i]);
                    for (auto& v : copy.vertices)
                        v=DraftVertex(v);
                }
        }
        transform.reset();
        transformProjection.reset();
        if (GetCapture()==hwnd)
            ReleaseCapture();
        if (copies.empty() || !AllowGeometryEdit()) {
            Redraw();
            return;
        }
        std::set<int> selection;
        for (auto& piece : copies) {
            selection.insert(static_cast<int>(Source().size()));
            if (appliedRegion) {
                regionIndices.push_back(model.pieces.size());
                regionPieces.push_back(piece);
            }
            model.pieces.push_back(std::move(piece));
        }
        FinishGeometryEdit(factors,std::move(selection));
    }

    void StopPieceTransform(bool commit)
    {
        if (!transform)
            return;
        if (commit && transform->mode==TransformMode::Align && !transform->hasTarget) {
            MessageBoxW(hwnd,L"Clique na peça de destino antes de aplicar.",L"Alinhar peça",MB_OK|MB_ICONINFORMATION);
            return;
        }
        if (commit && transform->mode==TransformMode::Rotate && !ReadMeasure(transformAngle)) {
            SetFocus(transformAngle);
            return;
        }
        const bool changed=commit && (transform->mode==TransformMode::Rotate ? std::fmod(transform->angle,360.)!=0. :
            Dot(transform->offset,transform->offset)>1e-16);
        if (changed && std::any_of(planEdits.begin(),planEdits.end(),[](const auto& entry){return !entry.second.empty();}) &&
            MessageBoxW(hwnd,L"Esta transformação recria os desenhos 2D e descarta as edições manuais dessas vistas. Aplicar?",
                L"Atualizar símbolos 2D",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)
            return;
        if (changed) {
            const auto factors=Factors();
            const int count=static_cast<int>(Source().size());
            std::vector<bool> movedHotspots(model.hotspots.size());
            if (imported && !importAnchor)
                importAnchor=bounds.low;
            for (int local=0;local<count;++local) {
                if (!transform->Affects(local))
                    continue;
                const auto full=FullPieceIndex(local);
                auto& piece=model.pieces[full];
                if (!transform->whole || appliedRegion) {
                    for (std::size_t i=0;i<model.hotspots.size();++i) {
                        if (movedHotspots[i])
                            continue;
                        auto& hotspot=model.hotspots[i];
                        const auto found=std::find_if(piece.vertices.begin(),piece.vertices.end(),[&](Vec3 vertex) {
                            const auto delta=vertex-hotspot;
                            return Dot(delta,delta)<1e-14;
                        });
                        if (found!=piece.vertices.end()) {
                            hotspot=DraftVertex(hotspot);
                            movedHotspots[i]=true;
                        }
                    }
                }
                for (auto& p : piece.vertices)
                    p=DraftVertex(p);
                if (transform->mode==TransformMode::Rotate)
                    for (auto& face : piece.faces)
                        for (auto& packed : face.normals) {
                            if (!packed) continue;
                            const auto raw=UnpackNormal(packed);
                            const Vec3 scaled{raw.x/factors.x,raw.y/factors.y,raw.z/factors.z};
                            packed=PackNormal(ScaleAxes(RotateAbout(scaled,{},transform->axis,transform->angle),factors));
                        }
                if (appliedRegion)
                    regionPieces[local]=piece;
            }
            if (transform->whole && !appliedRegion)
                for (auto& hotspot : model.hotspots)
                    hotspot=DraftVertex(hotspot);
            bounds=Measure(Source());
            if (unit) {
                const auto resized=ScaleAxes(Dimensions(bounds),factors);
                targetSize={std::max(.001,resized.x),std::max(.001,resized.y),std::max(.001,resized.z)};
                SyncSizeFields();
            }
            symbolCache={};
            coverageEdits.clear();
            planEdits.clear();
            scaleHistory.clear();
            EnableWindow(undoScale,FALSE);
            ResetSymbolFeedback();
            planSelection.clear();
        }
        const auto captured=transform->drag;
        transform.reset();
        transformProjection.reset();
        if (captured)
            ReleaseCapture();
        ToggleTransformControls();
        if (changed)
            SchedulePreview();
    }

    int PickPiece(POINT mouse,int excluded=-1,bool excludeAffected=false) const
    {
        if (!image || !PtInRect(&view,mouse))
            return -1;
        const int x=(mouse.x-view.left)*image->width/(view.right-view.left);
        const int y=(mouse.y-view.top)*image->height/(view.bottom-view.top);
        for (const int radius : {0,2,4,7}) {
            for (const int dx : {-radius,0,radius}) for (const int dy : {-radius,0,radius}) {
                const int sx=x+dx,sy=y+dy;
                if (sx<0 || sy<0 || sx>=image->width || sy>=image->height)
                    continue;
                const int candidate=image->owners[sy*image->width+sx];
                if (candidate>=0 && candidate!=excluded &&
                        (!excludeAffected || !transform || !transform->Affects(candidate)))
                    return candidate;
            }
        }
        return -1;
    }

    std::optional<Vec3> NearestSnap(int piece,POINT mouse,int kind,bool draft=false,
        const TransformProjection* camera=nullptr) const
    {
        if (!camera && transformProjection) camera=&*transformProjection;
        if (!camera || piece<0 || static_cast<std::size_t>(piece)>=Source().size() ||
                (kind!=1 && kind!=2 && kind!=4 && kind!=5))
            return std::nullopt;
        const auto& geometry=Source()[piece];
        std::optional<Vec3> best;
        double distance=196.;
        double depth=-INFINITY;
        auto probe=[&](Vec3 p) {
            const auto screen=camera->Point(draft ? DraftVertex(p) : p);
            const auto dx=screen.x+view.left-mouse.x,dy=screen.y+view.top-mouse.y;
            const auto d=dx*dx+dy*dy;
            if (d<distance || (best && std::abs(d-distance)<.01 && screen.z>depth)) {
                best=p;
                distance=d;
                depth=screen.z;
            }
        };
        if (kind==1) {
            for (const auto p : geometry.vertices)
                probe(p);
        } else if (kind==5) {
            probe(PieceCenter(piece));
        } else {
            for (const auto& face : geometry.faces)
                for (int i=0;i<3;++i) {
                    const auto a=geometry.vertices[face.v[i]], b=geometry.vertices[face.v[(i+1)%3]];
                    double t=.5;
                    if (kind==4) {
                        const auto p=camera->Point(draft ? DraftVertex(a) : a);
                        const auto q=camera->Point(draft ? DraftVertex(b) : b);
                        const auto x=q.x-p.x,y=q.y-p.y;
                        const auto length=x*x+y*y;
                        if (length>1e-8) {
                            const auto screen=std::clamp(((mouse.x-view.left-p.x)*x+(mouse.y-view.top-p.y)*y)/length,0.,1.);
                            t=screen*q.inverseW/((1-screen)*p.inverseW+screen*q.inverseW);
                        }
                    }
                    probe(a+(b-a)*t);
                }
        }
        return best;
    }

    void ChooseAlignmentVertex(POINT mouse)
    {
        if (!image && Ready()) Render3D();
        const auto& camera=displayProjections[ViewAt(mouse)];
        const auto pivot=camera ? NearestSnap(PickPiece(mouse),mouse,1,false,&*camera) : std::nullopt;
        if (pivot) {
            output.alignment={};
            output.alignment.vertex=*pivot;
            SyncPivotSliders();
            choosingPivotVertex=false;
            alignmentStatus=L"Vértice definido como pivô.";
            savedCurrent=false;
        } else {
            alignmentStatus=L"Clique mais perto de um vértice visível.";
        }
        Redraw();
    }

    void PieceTransformClick(POINT mouse)
    {
        if (!image || transformNeedsRender) {
            Render3D();
            transformNeedsRender=false;
        }
        const auto hit=PickPiece(mouse);
        auto& item=*transform;
        if (item.mode==TransformMode::Rotate) {
            if (item.pivotChoice==2 && hit>=0 && item.Affects(hit)) {
                if (const auto point=NearestSnap(hit,mouse,1,true)) {
                    item.pivot=*point;
                    item.snapPoint=*point;
                    PreviewTransform();
                }
            }
            return;
        }
        if (item.mode==TransformMode::Align) {
            if (hit<0)
                return;
            const auto point=NearestSnap(hit,mouse,item.snap,hit==item.piece);
            if (hit==item.piece) {
                item.origin=point.value_or(PieceCenter(hit));
                item.hasTarget=false;
                item.snapPoint=DraftVertex(item.origin);
            } else {
                auto target=point.value_or(PieceCenter(hit));
                if (item.snap==3) {
                    const auto factors=Factors();
                    const auto p=ScaleAxes(target,factors);
                    target=InverseAxes({std::round(10*p.x)/10,std::round(10*p.y)/10,std::round(10*p.z)/10},factors);
                }
                item.offset=AxisOnly(ScaleAxes(target-item.origin,Factors()),item.axis);
                item.hasTarget=true;
                item.snapPoint=target;
            }
            PreviewTransform();
            return;
        }
        if (hit<0 || !item.Affects(hit))
            return;
        item.anchor=NearestSnap(hit,mouse,item.snap,true).value_or(item.origin);
        item.dragOffset=item.offset;
        item.start=mouse;
        item.drag=true;
        item.snapPoint.reset();
        SetCapture(hwnd);
    }

    void DragPiece(POINT mouse)
    {
        auto& item=*transform;
        if (!transformProjection)
            return;
        const auto& camera=*transformProjection;
        const auto anchor=ScaleAxes(item.anchor,camera.factors);
        const auto original=InverseAxes(anchor+item.dragOffset,camera.factors);
        const auto lens=camera.Point(original).inverseW;
        auto delta=item.dragOffset+ScreenDrag(camera.right,camera.up,camera.scale*lens,
            {double(mouse.x-item.start.x),double(mouse.y-item.start.y)},item.axis);
        item.snapPoint.reset();
        if (item.snap==3) {
            const auto grid=[](double x) { return std::round(x*10.)/10.; };
            const auto target=anchor+delta;
            const auto snapped=Vec3{grid(target.x),grid(target.y),grid(target.z)};
            delta=AxisOnly(snapped-anchor,item.axis)+item.dragOffset-AxisOnly(item.dragOffset,item.axis);
            item.snapPoint=InverseAxes(anchor+delta,camera.factors);
        } else if (!item.whole) {
            const auto target=NearestSnap(PickPiece(mouse,-1,true),mouse,item.snap);
            if (target) {
            delta=AxisOnly(ScaleAxes(*target,camera.factors)-anchor,item.axis)+
                item.dragOffset-AxisOnly(item.dragOffset,item.axis);
            item.snapPoint=*target;
            }
        }
        item.offset=delta;
        if (!item.copy)
            SyncTransformSliders();
        PreviewTransform();
    }

    void PieceTransformOptions(int id)
    {
        if (!transform)
            return;
        auto& item=*transform;
        if (id>=AxisButtonId && id<AxisButtonId+4) {
            item.axis=id-AxisButtonId;
            if (item.mode!=TransformMode::Rotate)
                item.offset=AxisOnly(item.mode==TransformMode::Align && item.hasTarget && item.snapPoint ?
                    ScaleAxes(*item.snapPoint-item.origin,Factors()) : item.offset,item.axis);
            SyncTransformSliders();
        } else if (id>=PivotButtonId && id<PivotButtonId+3) {
            item.pivotChoice=id-PivotButtonId;
            item.pivot=item.pivotChoice==1 ? (imported ? ExportOrigin() : Vec3{}) : item.origin;
            item.snapPoint.reset();
        } else if (id==TransformAngleId && !syncTransformAngle) {
            const auto value=ReadMeasure(transformAngle);
            if (value) {
                item.angle=std::fmod(*value,360.);
                SendMessageW(angleSlider,TBM_SETPOS,TRUE,std::lround(std::abs(*value)<=360. ? *value : item.angle));
            }
        } else if (id==TransformWholeId || id==TransformPieceId) {
            SelectTransformScope(id==TransformWholeId);
        }
        SyncTransformChecks();
        PreviewTransform();
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
    }

    void PieceMenu()
    {
        const int piece=marked.size()==1 ? *marked.begin() : -1;
        const auto popup=CreatePopupMenu();
        if (!popup)
            return;
        AppendMenuW(popup,MF_STRING,1,marked.size()>1 ? L"Mover seleção…" : piece<0 ? L"Mover objeto inteiro…" : L"Mover peça…");
        AppendMenuW(popup,MF_STRING,2,marked.size()>1 ? L"Girar seleção…" : piece<0 ? L"Girar objeto inteiro…" : L"Girar peça…");
        if (piece>=0 && Source().size()>1)
            AppendMenuW(popup,MF_STRING,3,L"Alinhar a outra peça…");
        using desktop::Icon;
        const auto icons=AddMenuIcons(popup,std::array{Icon::Move,Icon::Orbit,Icon::Align});
        RECT where{};
        GetWindowRect(transformMenu,&where);
        const auto command=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_NONOTIFY,where.left,where.bottom,0,hwnd,nullptr);
        DestroyMenu(popup);
        for (const auto image : icons)
            if (image)
                DeleteObject(image);
        if (command)
            RunTransformAction(command-1);
    }

    void RunTransformAction(int action)
    {
        if (transform || (action==2 && (marked.size()!=1 || Source().size()<2)))
            return;
        const auto mode=action==2 ? TransformMode::Align :
            action==1 || action==3 ? TransformMode::Rotate : TransformMode::Move;
        StartPieceTransform(marked.empty() ? -1 : *marked.begin(),mode,marked.size()>1);
        if (!transform || action<3)
            return;
        if (action==3) {
            transform->angle=90;
            SetWindowTextW(transformAngle,L"90");
        } else {
            transform->offset={0,0,-TransformBounds().low.z*Factors().z};
        }
        StopPieceTransform(true);
    }

    void SetTransformActionsEnabled(bool ready)
    {
        for (std::size_t index=0;index<transformActions.size();++index) {
            const bool available=index!=2 || (marked.size()==1 && Source().size()>1);
            EnableWindow(transformActions[index],ready && available);
        }
    }

    static constexpr const wchar_t* PbrChannels[]{L"Cor base",L"Normal",L"Rugosidade",L"Metalicidade"};
    static constexpr Surface magic::TwinmotionMaps::* PbrMaps[]{
        &magic::TwinmotionMaps::baseColor,&magic::TwinmotionMaps::normal,
        &magic::TwinmotionMaps::roughness,&magic::TwinmotionMaps::metallic
    };
    void RefreshPbrSlots()
    {
        auto material=model.colors.find(twinMaterialId);
        if (material==model.colors.end()) material=model.colors.begin();
        if (material!=model.colors.end()) twinMaterialId=material->first;
        const auto label=material==model.colors.end() ? std::wstring(desktop::Tr(L"Escolher material")) :
            (material->second.name.empty() ? std::to_wstring(material->first) : material->second.name);
        SetWindowTextW(twinMaterial,label.c_str());
        const auto maps=twinMaps.find(twinMaterialId);
        const auto edit=pbrEdits.find(twinMaterialId);
        const int rough=edit==pbrEdits.end() ? -1 : edit->second.roughness;
        const int normal=edit==pbrEdits.end() ? 100 : edit->second.normalStrength;
        const auto roughLabel=std::wstring(desktop::Tr(L"Rugosidade"))+L" · "+
            (rough<0 ? std::wstring(desktop::Tr(L"Auto")) : std::to_wstring(rough)+L"%");
        const auto normalLabel=std::wstring(desktop::Tr(L"Normal"))+L" · "+std::to_wstring(normal)+L"%";
        SetWindowTextW(pbrRough,roughLabel.c_str());
        SetWindowTextW(pbrNormal,normalLabel.c_str());
        EnableWindow(pbrPicker,material!=model.colors.end());
        EnableWindow(pbrRough,material!=model.colors.end());
        EnableWindow(pbrNormal,maps!=twinMaps.end() && !maps->second.normal.png.empty());
        for (int channel=0;channel<4;++channel) {
            const bool assigned=edit!=pbrEdits.end() && !(edit->second.source.*PbrMaps[channel]).png.empty();
            const bool inherited=channel==0 && material!=model.colors.end() && !material->second.png.empty();
            const auto files=pbrNames.find(twinMaterialId);
            const auto* name=files!=pbrNames.end() ? &files->second[channel] : nullptr;
            const auto slotLabel=assigned ? (name && !name->empty() ? *name :
                std::wstring(desktop::Tr(L"Mapa aplicado")))+L" ▾" :
                std::wstring(desktop::Tr(inherited ? L"Do modelo" : L"Carregar imagem…"));
            SetWindowTextW(pbrSlots[channel],slotLabel.c_str());
            EnableWindow(pbrSlots[channel],material!=model.colors.end());
        }
    }
    void UpdatePbrSphere()
    {
        pbrSphere.reset();
        const auto surface=model.colors.find(twinMaterialId);
        if (surface==model.colors.end()) return;
        const auto maps=twinMaps.find(twinMaterialId);
        pbrSphere=RenderMaterialSphere(surface->second,maps==twinMaps.end() ? nullptr : &maps->second,
            GetRValue(Paper),GetGValue(Paper),GetBValue(Paper));
    }

    bool MaterialPickerActive() const
    {
        return (materialPicker==MaterialPicker::Pbr && MaterialsPanel()) ||
            (materialPicker==MaterialPicker::Mapping && MappingPanel() && !uvDraft);
    }

    void SetMaterialPicker(MaterialPicker picker)
    {
        materialPicker=picker;
        for (const auto control:{pbrPicker,pbrViewportPickers[0],pbrViewportPickers[1],mappingPicker})
            if (control) InvalidateRect(control,nullptr,FALSE);
        if (picker==MaterialPicker::None) SetCursor(LoadCursorW(nullptr,IDC_ARROW));
    }

    void PickViewportMaterial(POINT mouse)
    {
        if (!image && MeshReady()) Render3D();
        if (!image || image->materials.empty()) return;
        const int x=(mouse.x-view.left)*image->width/(view.right-view.left);
        const int y=(mouse.y-view.top)*image->height/(view.bottom-view.top);
        const auto at=std::size_t(y)*image->width+x;
        if (at>=image->owners.size() || at>=image->materials.size() || image->owners[at]<0) return;
        const int piece=image->owners[at], material=image->materials[at];
        if (materialPicker==MaterialPicker::Mapping) {
            if (piece>=static_cast<int>(Source().size())) return;
            mappingPiece=piece;
            mappingMaterial=material;
            SyncMappingMaterial();
        } else {
            if (!model.colors.count(material)) return;
            twinMaterialId=material;
            twinStatus.clear();
            RefreshPbrSlots();
            UpdatePbrSphere();
        }
        SetMaterialPicker(MaterialPicker::None);
        Redraw(false);
    }

    void CaptureViewportReference()
    {
        if (!Ready()) return;
        const auto option=PickMenu(captureReference,{desktop::Tr(L"Vista atual · fundo branco"),
            desktop::Tr(L"Vista atual · fundo da viewport"),desktop::Tr(L"Original · fundo branco")},-1,true);
        if (option<0) return;
        Canvas still(1,1);
        if (option==2) Render3D(&still);
        else {
            const int pane=Split3D() ? activeView : 0;
            {
                struct RestoreSelection {
                    std::set<int>& marked;
                    std::set<int> saved;
                    ~RestoreSelection() { marked.swap(saved); }
                } selection{marked,std::exchange(marked,{})};
                Render3D(nullptr,true);
                if (image) {
                    const auto& frame=*image;
                    const int split=Split3D() ? frame.width/2 : frame.width;
                    const int left=pane==1 ? split : 0;
                    const int right=Split3D() && pane==0 ? split : frame.width;
                    const int paneWidth=right-left;
                    if (paneWidth>0 && frame.height>0) {
                        const auto scale=std::min(1.,1200./std::max(paneWidth,frame.height));
                        still=Canvas(std::max(1,int(paneWidth*scale)),std::max(1,int(frame.height*scale)));
                        for (int y=0;y<still.height;++y) for (int x=0;x<still.width;++x) {
                            const auto at=std::size_t(y*frame.height/still.height)*frame.width+
                                left+x*paneWidth/still.width;
                            still.pixels[std::size_t(y)*still.width+x]=option==0 && frame.owners[at]<0 ?
                                0xffffffffu : 0xff000000u|frame.pixels[at];
                        }
                    }
                }
            }
            Redraw();
        }
        if (still.width<=1 || still.height<=1) return;
        auto next=DecodeProjectImage(EncodeReferenceCanvas(still));
        if (!next.png.empty()) {
            reference=std::move(next);
            savedCurrent=false;
            RefreshReference();
        }
    }

    void TwinmotionAction(int id)
    {
        if (!TwinmotionPanel()) return;
        bool changed=false;
        if (id==PbrPanelId) {
            pbrPanelOpen=!pbrPanelOpen;
            SetMaterialPicker(MaterialPicker::None);
            twinStatus.clear();
            SetWindowTextW(pbrPanelButton,desktop::Tr(pbrPanelOpen ? L"‹ Twinmotion" : L"Materiais"));
            Scroll(0);
            Layout();
        } else if (id==PbrPickerId || (id>=PbrViewportPickerId && id<PbrViewportPickerId+2)) {
            if (!MaterialsPanel()) return;
            SetMaterialPicker(materialPicker==MaterialPicker::Pbr ? MaterialPicker::None : MaterialPicker::Pbr);
            Redraw(false);
            return;
        } else if (id==TwinMaterialId) {
            const auto menu=CreatePopupMenu();
            if (!menu) return;
            std::vector<int> materials;
            for (const auto& [key,surface] : model.colors) {
                materials.push_back(key);
                const auto label=surface.name.empty() ? std::to_wstring(key) : surface.name;
                AppendMenuW(menu,MF_STRING|(key==twinMaterialId ? MF_CHECKED : 0),materials.size(),label.c_str());
            }
            const auto selected=TrackMaterialMenu(menu,twinMaterial,materials);
            DestroyMenu(menu);
            if (selected>0 && static_cast<std::size_t>(selected)<=materials.size()) {
                SetMaterialPicker(MaterialPicker::None);
                twinStatus.clear();
                twinMaterialId=materials[selected-1];
            }
        } else if (id>=TwinChannelId && id<TwinChannelId+4) {
            if (!model.colors.count(twinMaterialId)) return;
            const auto channel=id-TwinChannelId;
            auto& edit=pbrEdits[twinMaterialId];
            auto& slot=edit.source.*PbrMaps[channel];
            std::vector<std::wstring> choices{desktop::Tr(L"Carregar imagem…")};
            if (channel==1) choices.emplace_back(desktop::Tr(L"Converter bump em normal…"));
            if (!slot.png.empty()) choices.emplace_back(desktop::Tr(L"Remover mapa"));
            const int action=choices.size()==1 ? 0 : PickMenuItems(pbrSlots[channel],choices,-1,true);
            if (action>=0 && !slot.png.empty() && action==int(choices.size())-1) {
                slot={};
                pbrNames[twinMaterialId][channel].clear();
                if (channel==1) edit.bump=false;
                changed=true;
            } else if (action>=0) {
                if (const auto file=AskReferencePath(hwnd)) {
                    auto input=ReadTexture(*file);
                    if (input.png.empty() || input.preview.empty()) twinStatus=desktop::Tr(L"Não foi possível ler essa textura.");
                    else {
                        slot=std::move(input);
                        if (channel==1) edit.bump=action==1;
                        pbrNames[twinMaterialId][channel]=file->filename().wstring();
                        changed=true;
                    }
                }
            }
        } else if (id==PbrRoughId || id==PbrNormalId) {
            if (!model.colors.count(twinMaterialId)) return;
            auto& edit=pbrEdits[twinMaterialId];
            const bool rough=id==PbrRoughId;
            const std::vector<int> levels=rough ? std::vector<int>{-1,0,25,50,75,100} :
                std::vector<int>{0,25,50,100,150,200};
            auto& value=rough ? edit.roughness : edit.normalStrength;
            std::vector<std::wstring> labels;
            for (const int level:levels)
                labels.push_back(level<0 ? desktop::Tr(L"Auto") : std::to_wstring(level)+L"%");
            const auto selected=PickMenuItems(rough ? pbrRough : pbrNormal,labels,
                int(std::find(levels.begin(),levels.end(),value)-levels.begin()),true);
            if (selected>=0 && value!=levels[selected]) {
                value=levels[selected];
                changed=true;
            }
        } else if (id==TwinMeshId) {
            twinOptimized=!twinOptimized;
            SetWindowTextW(twinMesh,desktop::Tr(twinOptimized ? L"Malha otimizada" : L"Malha original"));
        } else if (id==TwinSidesId) {
            twinDoubleSided=!twinDoubleSided;
            SetWindowTextW(twinSides,desktop::Tr(twinDoubleSided ? L"Dupla face: ativada" : L"Dupla face: desativada"));
        } else if (id==TwinPackageId) {
            const auto option=PickMenu(twinPackage,{desktop::Tr(L"GLB"),desktop::Tr(L"GLB + mapas")},twinSeparateMaps,true);
            if (option>=0) {
                twinSeparateMaps=option==1;
                SetWindowTextW(twinPackage,desktop::Tr(twinSeparateMaps ? L"GLB + mapas" : L"GLB"));
            }
        }
        if (changed) {
            twinMaps.insert_or_assign(twinMaterialId,BakeMaterialPbr(pbrEdits.at(twinMaterialId)));
            twinStatus.clear();
            savedCurrent=false;
            if (studioPanes[0].active || studioPanes[1].active) ClearPreviewTextures();
        }
        RefreshPbrSlots();
        if (MaterialsPanel() && id!=PbrPickerId) UpdatePbrSphere();
        Redraw(changed && (studioPanes[0].active || studioPanes[1].active));
    }

    void ExportSceneTextureImages()
    {
        const auto textures=magic::CollectSceneTextures(Source(),model.colors);
        if (textures.empty()) {
            mappingStatus=desktop::Tr(L"Nenhuma textura disponível para exportar.");
            Redraw(false);
            return;
        }
        const auto folder=AskTextureFolder(hwnd,desktop::Tr(L"Escolher pasta para exportar texturas"));
        if (!folder)
            return;
        const auto written=magic::WriteSceneTextures(*folder,textures);
        mappingStatus=Number(written)+L" / "+Number(textures.size())+L" "+desktop::Tr(L"texturas exportadas em PNG");
        Redraw(false);
    }

    template<std::size_t N>
    std::array<HBITMAP,N> AddMenuIcons(HMENU menu,const std::array<desktop::Icon,N>& icons)
    {
        std::array<HBITMAP,N> images{};
        const auto root=GetDC(hwnd);
        if (!root)
            return images;
        const auto dc=CreateCompatibleDC(root);
        if (dc) {
            for (unsigned i=0;i<N;++i) {
                if (GetMenuState(menu,i+1,MF_BYCOMMAND)==UINT(-1))
                    continue;
                auto packed=CreateCompatibleBitmap(root,20,20);
                if (!packed)
                    continue;
                const auto old=SelectObject(dc,packed);
                const RECT area{0,0,20,20};
                FillRect(dc,&area,GetSysColorBrush(COLOR_MENU));
                desktop::DrawIcon(dc,icons[i],1,1,18);
                SelectObject(dc,old);
                MENUITEMINFOW item{sizeof(item)};
                item.fMask=MIIM_BITMAP;
                item.hbmpItem=packed;
                if (SetMenuItemInfoW(menu,i+1,FALSE,&item))
                    images[i]=packed;
                else
                    DeleteObject(packed);
            }
            DeleteDC(dc);
        }
        ReleaseDC(hwnd,root);
        return images;
    }

    void SurfaceMenu(POINT mouse)
    {
        if (uvDraft) return;
        if (transform || cropOpen || !Ready() || !PtInRect(&view,mouse))
            return;
        if (!image)
            Render3D();
        if (!image)
            return;
        const int x = (mouse.x-view.left)*image->width/(view.right-view.left);
        const int y = (mouse.y-view.top)*image->height/(view.bottom-view.top);
        const int index = y*image->width+x;
        const int piece = image->owners[index], material = image->materials[index];
        if (piece < 0 || piece >= static_cast<int>(Source().size()))
            return;
        const auto fullIndex=FullPieceIndex(piece);
        if (fullIndex>=model.pieces.size())
            return;
        auto& full=model.pieces[fullIndex];
        const auto key=std::pair{fullIndex,material};
        const auto old = model.colors.find(material);
        const bool hasTexture=old!=model.colors.end() && old->second.textured;
        const auto menu = CreatePopupMenu();
        if (!menu)
            return;
        AppendMenuW(menu,MF_STRING,1,L"Buscar textura…");
        AppendMenuW(menu,MF_STRING | (hasTexture ? MF_ENABLED : MF_GRAYED),2,L"Remover textura");
        AppendMenuW(menu,MF_STRING,3,L"Mapeamento de textura…");
        AppendMenuW(menu,MF_STRING | (textureEdits.count(key) ? MF_ENABLED : MF_GRAYED),4,L"Restaurar esta textura");
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING,5,L"Mover peça…");
        AppendMenuW(menu,MF_STRING,6,L"Girar peça…");
        if (Source().size()>1)
            AppendMenuW(menu,MF_STRING,7,L"Alinhar a outra peça…");
        using desktop::Icon;
        const auto icons=AddMenuIcons(menu,std::array{Icon::Image,Icon::Trash,Icon::Uv,Icon::Undo,
            Icon::Move,Icon::Orbit,Icon::Align});
        ClientToScreen(hwnd,&mouse);
        const auto item = TrackPopupMenu(menu,TPM_RETURNCMD | TPM_NONOTIFY,mouse.x,mouse.y,0,hwnd,nullptr);
        DestroyMenu(menu);
        for (const auto icon : icons)
            if (icon)
                DeleteObject(icon);
        if (!item)
            return;
        if (item>=5) {
            StartPieceTransform(piece,static_cast<TransformMode>(item-5));
            return;
        }
        if (item==3) {
            EditTextureMapping(piece,fullIndex,material);
            return;
        }
        if (item==4) {
            RestoreTexture(key);
            return;
        }
        if (item==2) {
            SetPieceTexture(fullIndex,piece,material,std::nullopt);
            return;
        }
        if (const auto file=AskReferencePath(hwnd)) {
            auto texture=ReadTexture(*file);
            if (texture.png.empty())
                MessageBoxW(hwnd,L"Não foi possível ler a imagem selecionada.",L"Buscar textura",MB_OK|MB_ICONWARNING);
            else
                SetPieceTexture(fullIndex,piece,material,std::move(texture));
        }
    }

    bool SaveProjectFile()
    {
        if (!imported || empty || transform || uvDraft || cropOpen || !CommitAllDimensions()) {
            MessageBoxW(hwnd,L"Conclua a edição atual antes de salvar o projeto.",desktop::Tr(L"Salvar projeto"),MB_ICONINFORMATION);
            return false;
        }
        if (pendingDrawing) ApplySymbolAdvice();
        auto target=projectPath;
        auto embed=projectEmbedded;
        if (target.empty()) {
            const bool library=_wcsicmp(output.sourceFile.extension().c_str(),L".gsm")==0 ||
                _wcsicmp(output.sourceFile.extension().c_str(),L".lcf")==0;
            struct OptionsDialog { DLGTEMPLATE header; WORD menu,kind,title; };
            const OptionsDialog box{{WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|DS_MODALFRAME|DS_CENTER,
                0,0,0,0,248,71},0,0,0};
            const auto choice=library ? IDYES : DialogBoxIndirectParamW(GetModuleHandleW(nullptr),
                &box.header,hwnd,CloseProjectDialog,2);
            if (choice!=IDYES && choice!=IDNO) return false;
            embed=choice==IDYES;
            const auto path=AskProjectPath(hwnd,true,output.sourceFile.stem().wstring()+L".magicob");
            if (!path) return false;
            target=*path;
        }
        wchar_t name[50]{};
        GetWindowTextW(edit,name,50);
        ProjectSettings settings;
        settings.name=name;
        settings.file=target;
        settings.source=output.sourceFile;
        settings.textureFolder=output.textureFolder.value_or(projectTextureFolder);
        settings.embedded=embed;
        settings.silhouette=silhouette;
        settings.clean=cleanMesh;
        settings.refined=refinedSymbols;
        settings.proportional=SendMessageW(proportions,BM_GETCHECK,0,0)==BST_CHECKED;
        settings.detail=level;
        settings.unit=previousInputUnit;
        settings.displayUnit=displayUnitChoice;
        settings.dimensions=targetSize;
        settings.alignment=output.alignment;
        settings.region=appliedRegion;
        settings.author=output.author;
        settings.reference=reference;
        settings.drawings=planEdits;
        for (const auto& [key,coverage] : coverageEdits)
            settings.coverage.emplace(key,std::make_pair(coverage.depth,coverage.fill));
        settings.hatchSeeds=hatchSeeds;
        settings.drawingGroup=nextDrawingGroup;
        settings.azimuth=axonAzimuth;
        settings.elevation=axonElevation;
        settings.isometric=isometric;
        for (const auto& [id,edit]:pbrEdits) {
            const auto& source=edit.source;
            if (edit.roughness>=0 || !source.baseColor.png.empty() || !source.normal.png.empty() ||
                !source.roughness.png.empty() || !source.metallic.png.empty())
                settings.pbrEdits.emplace(id,edit);
        }
        settings.pbrNames=pbrNames;
        try {
            WriteProject(settings,model);
        } catch (const std::exception& error) {
            MessageBoxW(hwnd,magic::FromUtf8(error.what()).c_str(),desktop::Tr(L"Salvar projeto"),MB_ICONWARNING);
            return false;
        }
        projectPath=target;
        projectEmbedded=embed;
        SetWindowTextW(hwnd,(std::wstring(desktop::Title)+L" · "+projectPath.filename().wstring()).c_str());
        saveStatus=L"Projeto salvo em "+projectPath.filename().wstring();
        Redraw(false);
        return true;
    }

    static INT_PTR CALLBACK CloseProjectDialog(HWND dialog,UINT msg,WPARAM w,LPARAM l)
    {
        if (msg==WM_INITDIALOG) {
            const bool exportDxf=l==1, saveProject=l==2;
            desktop::SetDialogTheme(dialog,darkTheme);
            SetWindowTextW(dialog,exportDxf ? desktop::Tr(L"Exportar DXF") : saveProject ? desktop::Tr(L"Salvar projeto") : desktop::Tr(L"Projeto MagicObject"));
            RECT area{}; GetClientRect(dialog,&area);
            const auto make=[&](const wchar_t* type,const wchar_t* title,DWORD style,int id,int x,int y,int w,int h) {
                const auto item=CreateWindowExW(0,type,title,WS_CHILD|WS_VISIBLE|style,x,y,w,h,dialog,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
                SendMessageW(item,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
                return item;
            };
            make(L"STATIC",exportDxf ? desktop::Tr(L"Incluir o modelo 3D original?") : saveProject ? desktop::Tr(L"Como guardar as texturas?") : desktop::Tr(L"Salvar o projeto antes de sair?"),0,0,18,18,area.right-36,25);
            const int left=18;
            const auto cancel=make(L"BUTTON",desktop::Tr(L"Cancelar"),WS_TABSTOP|BS_OWNERDRAW,IDCANCEL,left,63,91,32);
            make(L"BUTTON",exportDxf ? desktop::Tr(L"Só símbolos 2D") : saveProject ? desktop::Tr(L"Vincular texturas") : desktop::Tr(L"Sair sem salvar"),WS_TABSTOP|BS_OWNERDRAW,IDNO,left+100,63,126,32);
            make(L"BUTTON",exportDxf ? desktop::Tr(L"Incluir modelo 3D") : saveProject ? desktop::Tr(L"Incorporar texturas") : desktop::Tr(L"Salvar"),WS_TABSTOP|BS_OWNERDRAW,
                IDYES,left+235,63,area.right-left-253,32);
            SetFocus(cancel);
            SendMessageW(dialog,DM_SETDEFID,IDCANCEL,0);
            return FALSE;
        }
        if (msg==WM_DRAWITEM) {
            desktop::DialogButton(*reinterpret_cast<DRAWITEMSTRUCT*>(l),darkTheme,
                w==IDYES ? desktop::Icon::Save : desktop::Icon::None,w==IDYES);
            return TRUE;
        }
        if (const auto styled=desktop::DialogPalette(dialog,msg,w,l)) return styled;
        if (msg==WM_CLOSE) { EndDialog(dialog,IDCANCEL); return TRUE; }
        if (msg==WM_COMMAND && (LOWORD(w)==IDYES || LOWORD(w)==IDNO || LOWORD(w)==IDCANCEL)) {
            EndDialog(dialog,LOWORD(w)); return TRUE;
        }
        return FALSE;
    }

    bool ConfirmProjectChanges()
    {
        if (empty) return true;
        if (!imported)
            return MessageBoxW(hwnd,L"Encerrar a edição atual?",L"MagicObejct",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES;
        struct Template { DLGTEMPLATE header; WORD menu,kind,title; };
        const Template box{{WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|DS_MODALFRAME|DS_CENTER,0,0,0,0,220,71},0,0,0};
        const auto answer=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&box.header,hwnd,CloseProjectDialog,0);
        return answer==IDNO || (answer==IDYES && SaveProjectFile());
    }

    void ConfirmExit()
    {
        if (updaterDownload.valid()) return;
        if (saving || importWorker.valid() || textureWorker.valid())
            return;
        if (transform && transform->copy) {
            EndCopy(false);
            return;
        }
        if (pendingCopy) {
            pendingCopy=false;
            ReleaseCapture();
            return;
        }
        if (empty) {
            done=true;
            return;
        }
        if (ConfirmProjectChanges()) done=true;
    }

    struct ReleaseDialogData {
        const magic::ReleaseUpdate& release;
        bool installed=false;
    };

    static INT_PTR CALLBACK ReleaseDialog(HWND dialog,UINT msg,WPARAM w,LPARAM l)
    {
        if (msg==WM_INITDIALOG) {
            const auto& data=*reinterpret_cast<const ReleaseDialogData*>(l);
            const auto& release=data.release;
            desktop::SetDialogTheme(dialog,darkTheme);
            SetWindowTextW(dialog,desktop::Tr(data.installed ? L"Novidades desta versão" : L"Atualização disponível"));
            RECT rect{};
            GetClientRect(dialog,&rect);
            const auto make=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int id,int x,int y,int width,int height) {
                const auto child=CreateWindowW(cls,text,WS_CHILD|WS_VISIBLE|style,x,y,width,height,dialog,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
                SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
                return child;
            };
            auto version=std::wstring(L"MagicObject Desktop · ")+release.tag;
            make(L"STATIC",version.c_str(),0,0,18,15,rect.right-36,25);
            auto notes=release.notes.empty() ? std::wstring(desktop::Tr(L"Esta versão não inclui notas.")) : release.notes;
            for (std::size_t at=0;(at=notes.find(L'\n',at))!=notes.npos;at+=2)
                if (!at || notes[at-1]!=L'\r') notes.insert(at,1,L'\r');
            if (data.installed)
                make(L"STATIC",notes.c_str(),SS_NOPREFIX,100,18,43,rect.right-36,rect.bottom-94);
            else
                make(L"EDIT",notes.c_str(),WS_BORDER|WS_VSCROLL|WS_TABSTOP|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,
                    100,18,43,rect.right-36,rect.bottom-103);
            const auto y=rect.bottom-44;
            if (data.installed) {
                const auto close=make(L"BUTTON",desktop::Tr(L"Continuar"),BS_OWNERDRAW|WS_TABSTOP,
                    IDOK,rect.right-132,y,114,29);
                SetFocus(close);
                SendMessageW(dialog,DM_SETDEFID,IDOK,0);
                return FALSE;
            }
            make(L"BUTTON",desktop::Tr(L"Pular essa versão"),BS_OWNERDRAW|WS_TABSTOP,IDNO,18,y,137,29);
            make(L"BUTTON",desktop::Tr(L"Lembre-me mais tarde"),BS_OWNERDRAW|WS_TABSTOP,IDCANCEL,163,y,161,29);
            make(L"BUTTON",desktop::Tr(L"Atualizar"),BS_OWNERDRAW|WS_TABSTOP,IDYES,rect.right-132,y,114,29);
            return TRUE;
        }
        if (msg==WM_DRAWITEM) {
            desktop::DialogButton(*reinterpret_cast<DRAWITEMSTRUCT*>(l),darkTheme,desktop::Icon::None,w==IDYES || w==IDOK);
            return TRUE;
        }
        if (const auto styled=desktop::DialogPalette(dialog,msg,w,l)) return styled;
        if (msg==WM_CLOSE) { EndDialog(dialog,0); return TRUE; }
        if (msg==WM_COMMAND && (LOWORD(w)==IDYES || LOWORD(w)==IDNO || LOWORD(w)==IDCANCEL || LOWORD(w)==IDOK)) {
            EndDialog(dialog,LOWORD(w));
            return TRUE;
        }
        return FALSE;
    }

    void ShowInstalledNotes()
    {
        const auto key=std::wstring(L"Software\\MagicObject\\ReleaseNotes\\")+desktop::Version;
        HKEY saved{};
        DWORD disposition{};
        if (RegCreateKeyExW(HKEY_CURRENT_USER,key.c_str(),0,nullptr,REG_OPTION_NON_VOLATILE,
                KEY_QUERY_VALUE,nullptr,&saved,&disposition)!=ERROR_SUCCESS) return;
        RegCloseKey(saved);
        if (disposition!=REG_CREATED_NEW_KEY) return;
        magic::ReleaseUpdate release;
        release.tag=desktop::Version;
        release.notes=desktop::Tr(L"• Estúdio PBR com iluminação HDRI, fundo panorâmico opcional e captura da viewport.\n\n"
            L"• Editor de materiais com esfera de prévia, ajustes PBR e conta-gotas no Mapeamento.\n\n"
            L"• A aba Twinmotion é experimental e pode falhar em alguns casos. A importação de mapas depende da versão do Twinmotion.");
        const ReleaseDialogData data{release,true};
        struct Template { DLGTEMPLATE header; WORD menu,kind,title; };
        const Template box{{WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|DS_MODALFRAME|DS_CENTER,
            0,0,0,0,272,132},0,0,0};
        if (DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&box.header,hwnd,ReleaseDialog,
                reinterpret_cast<LPARAM>(&data))==-1)
            RegDeleteKeyW(HKEY_CURRENT_USER,key.c_str());
    }

    void ShowRelease()
    {
        if (!availableUpdate || updaterDownload.valid() || saving || importWorker.valid() || textureWorker.valid()) return;
        struct Template { DLGTEMPLATE header; WORD menu,kind,title; };
        const Template box{{WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER,0,0,0,0,284,168},0,0,0};
        const ReleaseDialogData data{*availableUpdate};
        const auto action=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&box.header,hwnd,
            ReleaseDialog,reinterpret_cast<LPARAM>(&data));
        if (action==IDNO || action==IDCANCEL) {
            magic::DeferUpdate(*availableUpdate,action==IDNO);
            releaseDismissed=true;
            availableUpdate.reset();
            Layout();
            return;
        }
        if (action!=IDYES) return;
        if (MessageBoxW(hwnd,desktop::Tr(L"Salve seus projetos para instalar a atualização. Continuar?"),
                desktop::Tr(L"Atualização disponível"),MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK) return;
        if (!empty && !SaveProjectFile()) return;
        auto release=*availableUpdate;
        updaterDownload=std::async(std::launch::async,[release] { return magic::DownloadUpdate(release); });
        SetWindowTextW(updateNotice,desktop::Tr(L"Baixando atualização…"));
        EnableWindow(updateNotice,FALSE);
        SetTimer(hwnd,UpdateTimer,180,nullptr);
    }

    static HWND MenuDialogControl(HWND dialog,const wchar_t* type,const wchar_t* text,int id,DWORD style,
                                  int x,int y,int width,int height)
    {
        const auto control=CreateWindowW(type,text,WS_CHILD|WS_VISIBLE|style,x,y,width,height,dialog,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        SendMessageW(control,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
        return control;
    }

    static int OptionsShortcut(WPARAM key)
    {
        if (GetKeyState(VK_MENU)<0) return 0;
        const bool ctrl=GetKeyState(VK_CONTROL)<0, shift=GetKeyState(VK_SHIFT)<0;
        for (const auto& action : OptionsActions)
            if (action.key==key && action.ctrl==ctrl && action.shift==shift)
                return action.command;
        return 0;
    }

    bool CanRunOptions(int command) const
    {
        if (command==MenuUpdate) return !manualReleaseLookup.valid() && !updaterDownload.valid();
        if (command==MenuHelp || command==MenuAbout || command==MenuExit) return true;
        const auto button=GetDlgItem(hwnd,command);
        return !transform && !enlarged && button && IsWindowVisible(button) && IsWindowEnabled(button);
    }

    static INT_PTR CALLBACK AboutDialog(HWND dialog,UINT msg,WPARAM w,LPARAM l)
    {
        constexpr int website=101,support=102;
        if (msg==WM_INITDIALOG) {
            desktop::SetDialogTheme(dialog,darkTheme);
            SetWindowTextW(dialog,desktop::Tr(L"Sobre o MagicObject"));
            RECT area{};
            GetClientRect(dialog,&area);
            MenuDialogControl(dialog,L"STATIC",L"MagicObject Desktop",0,0,78,19,area.right-94,24);
            MenuDialogControl(dialog,L"STATIC",desktop::Version,0,0,78,43,area.right-94,21);
            constexpr const wchar_t* labels[]{L"Plataforma",L"Renderização",L"Desenvolvimento",L"Licença"};
            constexpr const wchar_t* values[]{L"Windows x64",L"Direct3D 11 / CPU",L"Marcus Müller · 2026",L"GPL-3.0"};
            for (int i=0;i<4;++i) {
                MenuDialogControl(dialog,L"STATIC",desktop::Tr(labels[i]),0,0,20,86+24*i,125,20);
                MenuDialogControl(dialog,L"STATIC",values[i],0,0,155,86+24*i,area.right-174,20);
            }
            MenuDialogControl(dialog,L"BUTTON",L"github.com/marcusmuller/magicobject",website,BS_OWNERDRAW|WS_TABSTOP,
                20,187,area.right-40,29);
            const int y=area.bottom-47;
            MenuDialogControl(dialog,L"BUTTON",desktop::Tr(L"Doar"),support,BS_OWNERDRAW|WS_TABSTOP,20,y,110,30);
            MenuDialogControl(dialog,L"BUTTON",desktop::Tr(L"Fechar"),IDCANCEL,BS_OWNERDRAW|WS_TABSTOP,area.right-124,y,104,30);
            return TRUE;
        }
        if (msg==WM_PAINT) {
            PAINTSTRUCT paint{};
            const auto dc=BeginPaint(dialog,&paint);
            desktop::DrawMark(dc,20,17,45);
            EndPaint(dialog,&paint);
            return TRUE;
        }
        if (msg==WM_DRAWITEM) {
            const auto& item=*reinterpret_cast<const DRAWITEMSTRUCT*>(l);
            if (w==support) {
                auto rect=item.rcItem;
                InflateRect(&rect,-1,-1);
                desktop::Glass(item.hDC,rect,RGB(235,217,175),RGB(189,155,82),13.f);
                desktop::DrawIcon(item.hDC,desktop::Icon::Heart,rect.left+19,(rect.top+rect.bottom-16)/2,16);
                rect.left+=38;
                SetBkMode(item.hDC,TRANSPARENT);
                SetTextColor(item.hDC,RGB(29,27,23));
                const auto old=SelectObject(item.hDC,GetStockObject(DEFAULT_GUI_FONT));
                DrawTextW(item.hDC,desktop::Tr(L"Doar"),-1,&rect,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
                SelectObject(item.hDC,old);
            } else desktop::DialogButton(item,darkTheme);
            return TRUE;
        }
        if (const auto reply=desktop::DialogPalette(dialog,msg,w,l)) return reply;
        if (msg==WM_COMMAND && (LOWORD(w)==website || LOWORD(w)==support)) {
            ShellExecuteW(dialog,L"open",LOWORD(w)==support ? desktop::SupportPage : desktop::Repository,nullptr,nullptr,SW_SHOWNORMAL);
            return TRUE;
        }
        if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
            EndDialog(dialog,IDCANCEL);
            return TRUE;
        }
        return FALSE;
    }

    void RunOptions(int command)
    {
        if (!CanRunOptions(command)) return;
        if (command==MenuUpdate) {
            releaseDismissed=false;
            SetWindowTextW(optionsButton,desktop::Tr(L"Buscando…"));
            manualReleaseLookup=std::async(std::launch::async,magic::CheckForUpdate,false);
            SetTimer(hwnd,UpdateTimer,180,nullptr);
        } else if (command==MenuHelp) {
            constexpr wchar_t guidePt[]=L"https://github.com/marcusmuller/magicobject/blob/main/docs/GUIDE.pt-BR.md";
            constexpr wchar_t guideEn[]=L"https://github.com/marcusmuller/magicobject/blob/main/docs/GUIDE.en.md";
            ShellExecuteW(hwnd,L"open",std::wstring_view(desktop::LanguageTag())==L"pt" ? guidePt : guideEn,
                nullptr,nullptr,SW_SHOWNORMAL);
        } else if (command==MenuAbout) {
            struct Template { DLGTEMPLATE header; WORD menu,kind,title; };
            const Template about{{WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|DS_CENTER|DS_MODALFRAME,
                0,0,0,0,243,177},0,0,0};
            DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&about.header,hwnd,AboutDialog,0);
        } else if (command==MenuExit) {
            PostMessageW(hwnd,WM_CLOSE,0,0);
        } else {
            SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(command,BN_CLICKED),
                reinterpret_cast<LPARAM>(GetDlgItem(hwnd,command)));
        }
    }

    void OpenOptions()
    {
        const auto menu=CreatePopupMenu();
        if (!menu) return;
        for (const auto& action : OptionsActions) {
            if (action.separator) AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            auto label=std::wstring(desktop::Tr(action.label));
            if (*action.shortcut) label+=L"\t"+std::wstring(action.shortcut);
            AppendMenuW(menu,MF_STRING|(CanRunOptions(action.command) ? MF_ENABLED : MF_GRAYED),
                action.command,label.c_str());
        }
        RECT anchor{};
        GetWindowRect(optionsButton,&anchor);
        const auto command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,anchor.left,anchor.bottom,0,hwnd,nullptr);
        DestroyMenu(menu);
        if (command) RunOptions(static_cast<int>(command));
    }

    static INT_PTR CALLBACK UpdateStatusDialog(HWND dialog,UINT message,WPARAM w,LPARAM l)
    {
        if (message==WM_INITDIALOG) {
            desktop::SetDialogTheme(dialog,darkTheme);
            SetWindowTextW(dialog,desktop::Tr(L"Buscar atualizações"));
            RECT area{};
            GetClientRect(dialog,&area);
            MenuDialogControl(dialog,L"STATIC",reinterpret_cast<const wchar_t*>(l),0,0,
                16,16,area.right-32,42);
            MenuDialogControl(dialog,L"BUTTON",desktop::Tr(L"Fechar"),IDCANCEL,BS_OWNERDRAW|WS_TABSTOP,
                area.right-110,area.bottom-41,94,29);
            return TRUE;
        }
        if (message==WM_DRAWITEM) {
            desktop::DialogButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(l),darkTheme);
            return TRUE;
        }
        if (const auto reply=desktop::DialogPalette(dialog,message,w,l)) return reply;
        if (message==WM_CLOSE || (message==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
            EndDialog(dialog,IDCANCEL);
            return TRUE;
        }
        return FALSE;
    }

    void PollRelease()
    {
        using namespace std::chrono_literals;
        if (updaterDownload.valid()) {
            if (updaterDownload.wait_for(0ms)!=std::future_status::ready) return;
            KillTimer(hwnd,UpdateTimer);
            EnableWindow(updateNotice,TRUE);
            SetWindowTextW(updateNotice,desktop::Tr(L"Atualização disponível"));
            try {
                const auto path=updaterDownload.get();
                const auto restart=MessageBoxW(hwnd,desktop::Tr(L"Instalar agora e reabrir o MagicObject ao terminar?"),
                    desktop::Tr(L"Atualização disponível"),MB_YESNOCANCEL|MB_ICONQUESTION|MB_DEFBUTTON3);
                if (restart==IDCANCEL) { DeleteFileW(path.c_str()); return; }
                if (!magic::StartUpdateInstaller(path,restart==IDYES)) {
                    DeleteFileW(path.c_str());
                    throw std::runtime_error("setup");
                }
                output.nextGroup=false;
                output.input.reset();
                output.batchFiles.clear();
                done=true;
            } catch (...) {
                MessageBoxW(hwnd,desktop::Tr(L"Não foi possível preparar a atualização."),
                    desktop::Tr(L"Atualização disponível"),MB_ICONWARNING);
            }
            return;
        }
        if (manualReleaseLookup.valid()) {
            if (manualReleaseLookup.wait_for(0ms)!=std::future_status::ready) return;
            KillTimer(hwnd,UpdateTimer);
            const auto result=manualReleaseLookup.get();
            SetWindowTextW(optionsButton,desktop::Tr(L"Arquivo"));
            availableUpdate=result.update;
            Layout();
            if (availableUpdate) ShowRelease();
            else {
                struct Template { DLGTEMPLATE header; WORD menu,kind,title; };
                const Template box{{WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER,0,0,0,0,209,61},0,0,0};
                const auto message=desktop::Tr(result.reachedGitHub ? L"Você já tem a versão mais recente." :
                    L"Não foi possível consultar o GitHub.");
                DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&box.header,hwnd,UpdateStatusDialog,
                    reinterpret_cast<LPARAM>(message));
            }
            return;
        }
        if (!releaseLookup.valid() || releaseLookup.wait_for(0ms)!=std::future_status::ready) return;
        KillTimer(hwnd,UpdateTimer);
        if (const auto result=releaseLookup.get();!releaseDismissed && result.update) {
            availableUpdate=result.update;
            Layout();
        }
    }

    void HandleDrop(const std::filesystem::path& file)
    {
        if (transform)
            return;
        auto ext = file.extension().wstring();
        if (!ext.empty())
            CharLowerBuffW(ext.data(), static_cast<DWORD>(ext.size()));
        if (ext==L".dae" || ext==L".zip" || ext==L".fbx" || ext==L".skp" || ext==L".glb" ||
                ext==L".gltf" || ext==L".obj" || ext==L".stl" || ext==L".blend" || ext==L".rfa" || ext==L".gsm" || ext==L".lcf" || ext==L".magicob") {
            ImportFile(file);
        } else if (!empty && (ext == L".png" || ext == L".jpg" || ext == L".jpeg" || ext == L".bmp")) {
            SetReference(file);
        } else {
            MessageBoxW(hwnd, empty ? L"Arraste um modelo 3D aceito pela opção Abrir modelo." :
                L"Arraste um modelo aceito pela opção Abrir modelo ou um PNG, JPG ou BMP para adicionar uma foto.",
                L"MagicObejct Desktop", MB_ICONINFORMATION | MB_OK);
        }
    }

    LRESULT DrawSlider(const NMCUSTOMDRAW& draw)
    {
        if (draw.dwDrawStage != CDDS_PREPAINT)
            return CDRF_DODEFAULT;
        const auto control = draw.hdr.hwndFrom;
        const auto dc = draw.hdc;
        RECT area{}, r{};
        GetClientRect(control,&area);
        FillRect(dc,&area,GetParent(control)==hwnd || GetParent(control)==uvPanelWindow ? surfaceBrush : background);
        SendMessageW(control,TBM_GETCHANNELRECT,0,reinterpret_cast<LPARAM>(&r));
        const LONG y = (area.top + area.bottom) / 2;
        const bool detail = draw.hdr.idFrom == DetailId;
        const auto tier = detail ? std::clamp<int>(static_cast<int>(SendMessageW(
            draw.hdr.hwndFrom,TBM_GETPOS,0,0)),0,DetailLimit) : 0;
        const auto activeColor = detail ? DetailColor(tier) : Accent;
        r.left=std::max(11L,r.left);
        r.right=std::min(area.right-11,r.right);
        if (r.right<=r.left)
            return CDRF_SKIPDEFAULT;
        const auto min=SendMessageW(control,TBM_GETRANGEMIN,0,0);
        const auto max=SendMessageW(control,TBM_GETRANGEMAX,0,0);
        const auto value=SendMessageW(control,TBM_GETPOS,0,0);
        const auto span=std::max<LRESULT>(1,max-min);
        const LONG end=r.left+std::lround((r.right-r.left)*double(value-min)/span);
        desktop::Glass(dc,{r.left,y-3,r.right,y+3},Selected,Border,4);
        const bool upper=draw.hdr.idFrom>=SliderId && draw.hdr.idFrom<SliderId+6 && (draw.hdr.idFrom-SliderId)%2;
        const bool centered=(draw.hdr.idFrom>=PivotSliderId && draw.hdr.idFrom<PivotSliderId+3) ||
            (draw.hdr.idFrom>=OffsetSliderId && draw.hdr.idFrom<OffsetSliderId+3) ||
            draw.hdr.idFrom==AngleSliderId;
        const LONG middle=(r.left+r.right)/2;
        const RECT active{centered ? std::min(middle,end) : upper ? end : r.left,y-3,
            centered ? std::max(middle,end) : upper ? r.right : end,y+3};
        if (IsWindowEnabled(control) && active.right > active.left)
            desktop::Glass(dc,active,activeColor,activeColor,4);
        if (detail)
            for (const int mark : DetailMarks) {
                const LONG step = r.left + (r.right-r.left-1)*mark/DetailLimit;
                Box(dc,{step-1,y+7,step+2,y+10},Border,Border,3);
            }
        const auto thumbColor = IsWindowEnabled(control) ? activeColor : Muted;
        const bool held=GetCapture()==control;
        const int radius=held ? 11 : 8;
        const int width=held ? 13 : 10;
        desktop::Glass(dc,{end-width,y-radius,end+width,y+radius},Paper,thumbColor,12,true);
        desktop::Glass(dc,{end-3,y-3,end+3,y+3},thumbColor,thumbColor,4);
        return CDRF_SKIPDEFAULT;
    }

    void Scroll(int value)
    {
        if (empty || enlarged)
            return;
        scrollTarget=std::max(0,value);
        if (!scrollPending)
            scrollPending=PostMessageW(hwnd,ScrollLayoutMessage,0,0)!=FALSE;
    }

    LRESULT OnMessage(UINT message, WPARAM w, LPARAM l)
    {
        const POINT mouse{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        switch (message) {
        case WM_MENUSELECT:
            if (materialHoverMenu) {
                const auto row=LOWORD(w);
                const bool item=reinterpret_cast<HMENU>(l)==materialHoverMenu &&
                    !(HIWORD(w)&(MF_POPUP|MF_SEPARATOR)) && row>0 && row<=materialMenuIds.size();
                SetMaterialHover(item ? std::optional<int>(materialMenuIds[row-1]) : std::nullopt);
                return 0;
            }
            break;
        case TextureReviewMessage:
            if (!empty) ReviewMissingTextures();
            return 0;
        case WM_CREATE:
            CreateControls();
            if (!releaseLookup.valid()) releaseLookup=std::async(std::launch::async,magic::CheckForUpdate,true).share();
            SetTimer(hwnd,UpdateTimer,240,nullptr);
            RefreshTextureButton();
            if (!empty)
                SchedulePreview();
            return 0;
        case WM_TIMER:
            if (operationProgress && (w==TextureTimer || w==ImportWaitTimer))
                InvalidateRect(operationProgress,nullptr,FALSE);
            if (w == PreviewTimer && !IsIconic(hwnd))
                UpdatePreview();
            else if (w==StudioLoadTimer)
                FinishStudioEnvironment();
            else if (w==UpdateTimer)
                PollRelease();
            else if (w==NavigationTimer)
                FinishNavigationMesh();
            else if (w == TextureTimer)
                FinishTextureSearch();
            else if (w == ImportWaitTimer)
                FinishImport();
            else if (w == CameraTimer)
                CameraFrame();
            else if (w == OrbitTimer && !IsIconic(hwnd))
                OrbitFrame();
            else if (w == TooltipTimer)
                ShowTip();
            else if (w == AssistantTimer)
                FinishAssistant();
            else if (w == DrawingReviewTimer)
                FinishDrawingReview();
            else if (w == RegionTimer) {
                KillTimer(hwnd, RegionTimer);
                regionTicking = false;
                Redraw();
            }
            return 0;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
            if (themeMode==ThemeMode::System)
                ApplyTheme();
            return 0;
        case WM_SIZE:
            if (w != SIZE_MINIMIZED) Layout();
            return 0;
        case WM_GETMINMAXINFO: {
            auto& size = *reinterpret_cast<MINMAXINFO*>(l);
            size.ptMinTrackSize = {760, empty ? 485 : 540+MenuHeight};
            return 0;
        }
        case WM_ERASEBKGND:
            return TRUE;
        case WM_PAINT:
            Paint();
            return 0;
        case WM_PRINTCLIENT:
            Paint(reinterpret_cast<HDC>(w));
            return 0;
        case WM_MEASUREITEM: {
            auto& item=*reinterpret_cast<MEASUREITEMSTRUCT*>(l);
            if (item.CtlType!=ODT_MENU || !item.itemData || item.itemData>viewportMenuRows.size()) break;
            const auto& row=viewportMenuRows[item.itemData-1];
            const auto dc=GetDC(hwnd);
            const auto old=SelectObject(dc,smallFont);
            SIZE size{};
            GetTextExtentPoint32W(dc,row.label.c_str(),static_cast<int>(row.label.size()),&size);
            SelectObject(dc,old);
            ReleaseDC(hwnd,dc);
            item.itemWidth=size.cx+54;
            item.itemHeight=std::max<LONG>(24,size.cy+8);
            return TRUE;
        }
        case WM_DRAWITEM: {
            const auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
            if (item.CtlType!=ODT_MENU) {
                RepaintButton(item.hwndItem);
                return TRUE;
            }
            if (!item.itemData || item.itemData>viewportMenuRows.size()) break;
            const auto& row=viewportMenuRows[item.itemData-1];
            const auto brush=CreateSolidBrush(item.itemState&ODS_SELECTED ? Selected : Paper);
            FillRect(item.hDC,&item.rcItem,brush);
            DeleteObject(brush);
            const auto center=(item.rcItem.top+item.rcItem.bottom)/2;
            if (row.checked)
                desktop::DrawIcon(item.hDC,desktop::Icon::Check,item.rcItem.left+5,center-7,14,darkTheme);
            if (row.icon!=desktop::Icon::None)
                desktop::DrawIcon(item.hDC,row.icon,item.rcItem.left+23,center-8,16);
            auto label=item.rcItem;
            label.left+=44;
            label.right-=row.submenu ? 18 : 5;
            Text(item.hDC,row.label,label,smallFont,Ink);
            if (row.submenu && darkTheme) {
                const auto pen=CreatePen(PS_SOLID,1,Ink);
                const auto old=SelectObject(item.hDC,pen);
                const int x=item.rcItem.right-10;
                MoveToEx(item.hDC,x-3,center-3,nullptr);
                LineTo(item.hDC,x,center);
                LineTo(item.hDC,x-3,center+3);
                SelectObject(item.hDC,old);
                DeleteObject(pen);
            }
            return TRUE;
        }
        case WM_NOTIFY: {
            const auto& notification = *reinterpret_cast<NMHDR*>(l);
            if (notification.code == NM_CUSTOMDRAW && (notification.idFrom == DetailId ||
                    (notification.idFrom >= SliderId && notification.idFrom < SliderId + 6) ||
                    (notification.idFrom>=OffsetSliderId && notification.idFrom<=AngleSliderId)))
                return DrawSlider(*reinterpret_cast<NMCUSTOMDRAW*>(l));
            break;
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            SetBkColor(reinterpret_cast<HDC>(w),Paper);
            SetTextColor(reinterpret_cast<HDC>(w),Ink);
            return reinterpret_cast<LRESULT>(surfaceBrush);
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLORDLG:
            SetBkColor(reinterpret_cast<HDC>(w), Background);
            SetTextColor(reinterpret_cast<HDC>(w), reinterpret_cast<HWND>(l)==toolLabel ? Accent : Ink);
            return reinterpret_cast<LRESULT>(background);
        case WM_COMMAND: {
            if (LOWORD(w)==OptionsId && HIWORD(w)==BN_CLICKED) {
                OpenOptions();
                return 0;
            }
            if (LOWORD(w)==DonateId && HIWORD(w)==BN_CLICKED) {
                ShellExecuteW(hwnd,L"open",desktop::SupportPage,nullptr,nullptr,SW_SHOWNORMAL);
                return 0;
            }
            if (LOWORD(w)==UpdateNoticeId && HIWORD(w)==BN_CLICKED) {
                ShowRelease();
                return 0;
            }
            int id = LOWORD(w);
            if (visibleTip)
                HideTip();
            if (saving)
                return 0;
            if (id==NextGroupId && nextGroup && IsWindowEnabled(nextGroup)) {
                if (!savedCurrent && MessageBoxW(hwnd,L"Avançar para o próximo objeto e descartar as edições deste?",
                    L"Fila de modelos",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)
                    return 0;
                output.nextGroup = true;
                done = accepted = true;
                return 0;
            }
            if (transform && id==SnapMoveId) {
                transform->snap=SnapMenu(snapMoveButton,true,transform->snap);
                snap3D=transform->snap;
                SyncTransformChecks();
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            if (transform && ((id>=TransformAngleId && id<=TransformPieceId && id!=TransformMenuId) ||
                    (id>=AxisButtonId && id<PivotButtonId+3))) {
                if (id==TransformCancelId || id==TransformApplyId)
                    StopPieceTransform(id==TransformApplyId);
                else if (id!=TransformAngleId || HIWORD(w)==EN_CHANGE)
                    PieceTransformOptions(id);
                return 0;
            }
            if (id==ReduceMarkedId) {
                reduceSelection=SendMessageW(reduceMarked,BM_GETCHECK,0,0)==BST_CHECKED;
                SchedulePreview();
                return 0;
            }
            if (id==TransformMenuId) {
                PieceMenu();
                return 0;
            }
            if (id>=TransformActionsId && id<ExportTexturesId) {
                RunTransformAction(id-TransformActionsId);
                return 0;
            }
            if ((id==TwinMeshId || id==TwinSidesId || (id>=TwinPackageId && id<TwinChannelId+4) || (id>=PbrPanelId && id<PbrViewportPickerId+2)) && HIWORD(w)==BN_CLICKED) {
                TwinmotionAction(id);
                return 0;
            }
            if (id==ExportTexturesId) {
                ExportSceneTextureImages();
                return 0;
            }
            if (id==ThemeId) {
                themeMode=static_cast<ThemeMode>(PickMenu(themeButton,{desktop::Tr(L"Sistema"),desktop::Tr(L"Claro"),desktop::Tr(L"Escuro")},static_cast<int>(themeMode)));
                ApplyTheme();
                InvalidateRect(themeButton,nullptr,FALSE);
                return 0;
            }
            if (id==AntiAliasId) {
                smoothEdges=!smoothEdges;
                Redraw();
                InvalidateRect(antiAlias,nullptr,FALSE);
                return 0;
            }
            if (id==EnvironmentId) {
                ViewportMenu();
                return 0;
            }
            if (id==CleanId && !empty && !transform) {
                cleanMesh=SendMessageW(cleanButton,BM_GETCHECK,0,0)==BST_CHECKED;
                SchedulePreview();
                return 0;
            }
            if (transform && id!=CancelId && id!=ResetId &&
                (id<CameraId || id>=CameraId+5))
                return 0;
            if (enlarged && (id==SelectionMenuId || id==LineMenuId)) {
                if (id==SelectionMenuId) {
                    id=ShowToolMenu(selectionTool,SelectionModes,selectionMode);
                    if (id)
                        selectionMode=id;
                } else {
                    id=ShowToolMenu(lineTool,LineModes,lineMode);
                    if (id)
                        lineMode=id;
                }
                if (!id)
                    return 0;
            }
            if (enlarged && BN_CLICKED==HIWORD(w) && *ToolName(id)) {
                lastTool=id;
                hoveredTool=0;
                UpdateToolLabel();
            }
            if (id==OpenProjectId && HIWORD(w)==BN_CLICKED) {
                if (const auto file=AskProjectPath(hwnd,false)) ImportFile(*file);
                return 0;
            }
            if (id==SaveProjectId && HIWORD(w)==BN_CLICKED) {
                SaveProjectFile();
                return 0;
            }
            if (id == ComboId && HIWORD(w) == BN_CLICKED)
                OpenPiecePicker();
            if (id==UnitId && HIWORD(w)==BN_CLICKED && SizePanel())
                PickSourceUnit();
            if (id==MeasureUnitId && HIWORD(w)==BN_CLICKED && SizePanel()) {
                displayUnitChoice=PickMenu(measureUnit,{L"m · Metros",L"cm · Centímetros",L"mm · Milímetros"},displayUnitChoice,true);
                RefreshMeasureLabels();
                SyncSizeFields();
                Redraw(false);
            }
            if (!syncingSize && id >= DimensionId && id < DimensionId + 3) {
                if (HIWORD(w) == EN_CHANGE && GetFocus()==dimensions[id-DimensionId])
                    CommitDimension(id-DimensionId,true);
                else if (HIWORD(w) == EN_KILLFOCUS)
                    CommitDimension(id-DimensionId);
            }
            if (id == ApplyFactorId)
                ApplyUniformScale();
            if (id==ScalePresetsId)
                ApplyScalePreset();
            if (id==ResetSizeId)
                ResetDimensions();
            if (id==RunAdviceId)
                AskAssistant();
            if (id==DownloadModelId)
                AskAssistant(AssistantOperation::Download);
            if (id==CheckModelId)
                AskAssistant(AssistantOperation::Test);
            if (id==OllamaTrayId && HIWORD(w)==BN_CLICKED && AssistantPanel()) {
                ollamaOpen=!ollamaOpen;
                Layout();
                Redraw(false);
            }
            if (id==EngineSettingsId) {
                engineExpanded=!engineExpanded;
                SetWindowTextW(engineSettings,engineExpanded ? L"Ocultar configuração da IA" : desktop::Tr(L"Configurar IA"));
                Layout();
                if (engineExpanded && !assistantWorker.valid())
                    AskAssistant(AssistantOperation::Test);
                Redraw(false);
            }
            if (id==LocalModelId && (HIWORD(w)==CBN_SELCHANGE || HIWORD(w)==CBN_EDITCHANGE)) {
                engineStatus=L"Modelo alterado · teste a conexão.";
                Redraw(false);
            }
            if (id==OpenOllamaId)
                OpenOllama();
            if (id==ModelFolderId) {
                const auto folder=magic::LocalModelsPath();
                std::error_code error;
                if (std::filesystem::is_directory(folder,error))
                    ShellExecuteW(hwnd,L"open",folder.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
                else
                    MessageBoxW(hwnd,(L"Pasta de modelos do Ollama:\n"+folder.wstring()+
                        L"\nEla é criada no primeiro download.").c_str(),desktop::Tr(L"Pasta dos modelos"),MB_OK|MB_ICONINFORMATION);
            }
            if (id==AiStyleId && ModelPanel()) {
                inspectorTab=2;
                scroll=scrollTarget=0;
                Layout();
                ApplySymbolAdvice();
            }
            if (id==AdviceGeometryId)
                ApplySymbolAdvice();
            if (id==UndoAdviceSymbolId)
                UndoDrawingReview();
            if (id==AdviceMeshId) {
                level=SuggestedActions().reduction;
                assistantAction=L"Meta da malha ajustada para "+Number(level)+L"%. Compare as vistas.";
                reduceSelection=false;
                SendMessageW(reduceMarked,BM_SETCHECK,BST_UNCHECKED,0);
                SendMessageW(detailSlider,TBM_SETPOS,TRUE,level);
                SchedulePreview();
            }
            if ((id==AdviceNameId || id==LibraryNameId || id==LibraryNameId+1) && ModelPanel()) {
                const auto names=LibraryNames();
                const auto& name=names[id==AdviceNameId ? 0 : id-LibraryNameId+1];
                const bool unchanged=ReadText(edit,49)==name;
                SetWindowTextW(edit,name.c_str());
                if (!unchanged) savedCurrent=false;
                SetFocus(edit);
                SendMessageW(edit,EM_SETSEL,0,-1);
                Redraw(false);
            }
            if (id==AdviceScaleId)
                FillReferenceSuggestion();
            if (id==ApplyReferenceId)
                ApplyReference();
            if (id==UndoScaleId && imported)
                UndoScale();
            if (id==ResetReferenceScaleId && imported) {
                ResetDimensions();
                SetWindowTextW(referenceMeasure,L"");
                scaleStatus=L"Dimensões originais restauradas.";
                Redraw(false);
            }
            if ((id==ReferenceAxisId || id==ReferenceUnitId) && HIWORD(w)==BN_CLICKED && AssistantPanel()) {
                const bool axis=id==ReferenceAxisId;
                auto& choice=axis ? referenceAxisChoice : referenceUnitChoice;
                const wchar_t* axes[]{desktop::Tr(L"Altura Z"),desktop::Tr(L"Largura X"),desktop::Tr(L"Profundidade Y")};
                constexpr const wchar_t* units[]{L"m",L"cm",L"mm"};
                choice=axis ? PickMenu(referenceAxis,{axes[0],axes[1],axes[2]},choice) :
                    PickMenu(referenceUnit,{units[0],units[1],units[2]},choice);
                SetWindowTextW(axis ? referenceAxis : referenceUnit,axis ? axes[choice] : units[choice]);
                scaleStatus.clear();
                Redraw(false);
            }
            if (id==SceneSelectId && HIWORD(w)==CBN_SELCHANGE)
                ShowSceneObject();
            if (id>=AlignCenterId && id<=AlignVertexId && AlignmentPanel())
                ApplyAlignment(id);
            if (id==ClearMetadataId && AuthorPanel()) {
                if (MessageBoxW(hwnd,L"Limpar os dados de autoria e o logotipo deste objeto?",desktop::Tr(L"Metadata"),
                    MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES) {
                    output.author={};
                    for (const auto field : authorFields) SetWindowTextW(field,L"");
                    Layout();
                    Redraw(false);
                }
                return 0;
            }
            const auto authorField=std::find(AuthorFieldIds.begin(),AuthorFieldIds.end(),id);
            if (authorField!=AuthorFieldIds.end() && HIWORD(w)==EN_CHANGE) {
                std::wstring* fields[]{&output.author.name,&output.author.email,&output.author.phone,
                    &output.author.region,&output.author.website,&output.author.productLink,&output.author.description,&output.author.keywords};
                *fields[authorField-AuthorFieldIds.begin()]=ReadText(reinterpret_cast<HWND>(l),245);
            }
            if (id==AuthorLogoId || id==ClearLogoId) {
                if (id==ClearLogoId)
                    output.author.logo={};
                else if (const auto file=AskReferencePath(hwnd)) {
                    auto logo=ReadReference(*file);
                    if (logo.png.empty()) {
                        MessageBoxW(hwnd,L"O arquivo escolhido não pôde ser lido como imagem.",L"Logo da autoria",
                            MB_OK|MB_ICONWARNING);
                        return 0;
                    }
                    output.author.logo=std::move(logo);
                }
                Layout();
                Redraw(false);
            }
            if (id==ApplyId) {
                Accept();
                return 0;
            }
            if (id==BatchId && !transform) {
                auto files=AskBatchPaths(hwnd);
                if (!files.empty()) {
                    output.batchFiles=std::move(files);
                    done=accepted=true;
                }
                return 0;
            }
            if (id==Focus3DId && !transform && !cropOpen) {
                focus3D=!focus3D;
                SetWindowTextW(focusView,focus3D ? L"Mostrar 2D" : desktop::Tr(L"Ampliar 3D"));
                Layout();
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            if (id==StudioTabId && StudioVisible()) {
                inspectorTab=7;
                scroll=0;
                Layout();
                Redraw(false);
                return 0;
            }
            if ((id==StudioHdrId || id==StudioOpenHdrId) && StudioPanel()) {
                ChooseStudioEnvironment(id==StudioOpenHdrId);
                return 0;
            }
            if (id==StudioPanoramaId && StudioPanel()) {
                studioPanes[ClayTarget()].panorama=SendMessageW(studioPanorama,BM_GETCHECK,0,0)==BST_CHECKED;
                if (modelGpuScene) modelGpuScene->frame.reset();
                Layout();
                Redraw();
                return 0;
            }
            if (id==StudioBackdropId && StudioPanel()) {
                studioPanes[ClayTarget()].backdrop=SendMessageW(studioBackdrop,BM_GETCHECK,0,0)==BST_CHECKED;
                Redraw();
                return 0;
            }
            if (id>=PanelId && id<PanelId+PanelCount && HIWORD(w)==BN_CLICKED && !transform && !cropOpen) {
                choosingPivotVertex=false;
                if (uvDraft && id!=PanelId+4) EndUvEdit(false);
                inspectorTab=id-PanelId;
                if (MappingPanel()) SyncMappingMaterial(true);
                if (AlignmentPanel()) SyncPivotSliders();
                scroll=scrollTarget=0;
                Layout();
                for (const auto tab : panelTabs)
                    InvalidateRect(tab,nullptr,FALSE);
                InvalidateRect(hwnd,nullptr,FALSE);
                return 0;
            }
            if (uvDraft && (id==CropId || id==CleanId || (id>=PlanId && id<PlanId+2)))
                EndUvEdit(false);
            if (id==MappingPickerId && HIWORD(w)==BN_CLICKED && MappingPanel() && !uvDraft && MeshReady()) {
                SetMaterialPicker(materialPicker==MaterialPicker::Mapping ? MaterialPicker::None : MaterialPicker::Mapping);
                Redraw(false);
                return 0;
            }
            if (id==MappingMaterialId && MappingPanel() && !uvDraft) {
                SetMaterialPicker(MaterialPicker::None);
                ChooseMappingMaterial();
                Redraw(false);
            }
            if (id==MappingScopeId && MappingPanel() && !uvDraft)
                mapAll=SendMessageW(mappingScope,BM_GETCHECK,0,0)==BST_CHECKED;
            if (id==MappingEditId && MappingPanel() && !uvDraft && mappingPiece>=0)
                EditTextureMapping(mappingPiece,FullPieceIndex(mappingPiece),mappingMaterial);
            if (id == TextureFolderId) {
                if (!PendingTextures().empty())
                    ReviewMissingTextures();
                else if (const auto folder = AskTextureFolder(hwnd))
                    StartTextureSearch(*folder);
            }
            if (id==RestoreTexturesId && MessageBoxW(hwnd,L"Restaurar todas as texturas e coordenadas UV originais?",
                    desktop::Tr(L"Restaurar"),MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION)==IDYES)
                RestoreTexture();
            if (id == ImportId) {
                if (const auto file = AskImportPath(hwnd))
                    ImportFile(*file);
            }
            if (id == ReferenceId) {
                if (const auto file = AskReferencePath(hwnd))
                    SetReference(file);
            }
            if (id == RemoveReferenceId)
                SetReference(std::nullopt);
            if (id==CaptureReferenceId && !transform && !cropOpen && !uvDraft) {
                CaptureViewportReference();
                return 0;
            }
            if (id==ProtectExportId && HIWORD(w)==BN_CLICKED) {
                if (SendMessageW(protectExport,BM_GETCHECK,0,0)==BST_CHECKED) {
                    if (auto password=magic::AskLibraryPassword(hwnd)) {
                        output.protection=std::make_shared<ExportProtection>();
                        output.protection->password=std::move(*password);
                    }
                } else {
                    output.protection.reset();
                }
                Layout();
                Redraw(false);
                return 0;
            }
            if (id==SaveReferenceId && !reference.png.empty()) {
                wchar_t path[4096]=L"Foto de referência.png";
                OPENFILENAMEW save{sizeof(save)};
                save.hwndOwner=hwnd;
                save.lpstrFile=path;
                save.nMaxFile=static_cast<DWORD>(std::size(path));
                save.lpstrFilter=L"Imagem PNG (*.png)\0*.png\0";
                save.lpstrDefExt=L"png";
                save.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
                if (GetSaveFileNameW(&save)) {
                    std::ofstream file(path,std::ios::binary);
                    if (!file.write(reference.png.data(),reference.png.size()) || !file.flush())
                        MessageBoxW(hwnd,L"Não foi possível salvar a imagem.",desktop::Tr(L"Foto de referência"),MB_ICONWARNING);
                }
            }
            if (id == EditPlanId) {
                if (enlarged)
                    ExpandEditor(std::nullopt);
                else if (Ready())
                    ExpandEditor(symbol);
            }
            if (id==AxonGizmoId) EditAxonAngles();
            if (id==AxonZoomId && Ready()) ExpandEditor(AxonSymbol);
            if (id==AxonFitId) Fit2D(AxonSymbol);
            if ((id==AxonAxesId || id==AxonCircleId) && enlarged && symbol==AxonSymbol) {
                CancelDrawingGesture();
                drawingTool=repeatDrawingCommand=id;
                planSelection.clear();
                SetFocus(hwnd);
                InvalidateRect(hwnd,&planView,FALSE);
            }
            if (id >= EnlargeId && id < EnlargeId + 3 && Ready())
                ExpandEditor(static_cast<Symbol>(id - EnlargeId));
            if (id == FitSymbolId)
                Fit2D(symbol);
            if (id>=FitDrawingId && id<FitDrawingId+3)
                Fit2D(static_cast<Symbol>(id-FitDrawingId));
            if (id==Snap2DId) {
                snap2D=SnapMenu(snap2DButton,false,snap2D);
                InvalidateRect(hwnd,&planView,FALSE);
            }
            if (id>=Tool3DId && id<Tool3DId+2*Tool3DCount)
                Tool3D((id-Tool3DId)/Tool3DCount,(id-Tool3DId)%Tool3DCount);
            if (BN_CLICKED==HIWORD(w) && id==RendererId) {
                const auto selected = PickMenu(rendering, {L"Automático", L"GPU · Direct3D 11", L"CPU"},
                    static_cast<int>(previewMode));
                const auto next = static_cast<PreviewMode>(selected);
                ChangePreviewMode(next);
            }
            if (BN_CLICKED==HIWORD(w) && id==QualityId)
                ViewportMenu();
            if (BN_CLICKED==HIWORD(w) && id==OrbitId)
                SetOrbit(!orbitEnabled);
            if (id == DxfId && Ready() && CommitAllDimensions()) {
                const auto drawings = CollectSymbols(false);
                if (const auto file = AskDxfDestination(hwnd)) {
                    struct Template { DLGTEMPLATE header; WORD menu,kind,title; };
                    const Template box{{WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|DS_MODALFRAME|DS_CENTER,
                        0,0,0,0,238,71},0,0,0};
                    const auto include3D=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&box.header,hwnd,CloseProjectDialog,1);
                    if (include3D!=IDYES && include3D!=IDNO) return 0;
                    Model solid;
                    if (include3D==IDYES) {
                        solid.pieces=Source();
                        for (const auto& [id,material] : model.colors)
                            solid.colors.emplace(id,Surface{material.r,material.g,material.b});
                        for (auto& piece : solid.pieces)
                            for (auto& vertex : piece.vertices) vertex=ScaleAxes(vertex-ExportOrigin(),Factors());
                    }
                    const auto data = DxfSheet(drawings,include3D==IDYES ? &solid : nullptr,&Plan(AxonSymbol));
                    std::ofstream output(*file, std::ios::binary);
                    if (!output.write(data.data(), static_cast<std::streamsize>(data.size())) || !output.flush())
                        MessageBoxW(hwnd, desktop::Tr(L"Não foi possível gravar o DXF."), desktop::Tr(L"Salvar DXF"), MB_ICONWARNING | MB_OK);
                }
            }
            if (id == UndoId || id == RestorePlanId || id == DeletePlanId)
                EditPlan(id);
            if (enlarged && ((id>=SelectToolId && id<=TextId && id!=JoinId && id!=ExplodeId) ||
                    ShapeTool(id) || id==PointerId || id==WandId)) {
                if (id == HatchId) {
                    const auto& lines = Plan(symbol);
                    const auto selected = std::find_if(planSelection.begin(),planSelection.end(),[&](std::size_t i) {
                        return lines[i].decoration && !lines[i].annotation && lines[i].group;
                    });
                    const auto group = selected==planSelection.end() ? 0U : lines[*selected].group;
                    if (group) {
                        EditHatch(group,lines[*selected].rgb);
                        return 0;
                    }
                    const auto pattern=ChooseHatchPattern();
                    if (!pattern)
                        return 0;
                    if (!ChooseHatchColor())
                        return 0;
                    hatchPattern=*pattern;
                }
                CancelDrawingGesture();
                drawingTool=id;
                if (std::find(LineModes.begin(),LineModes.end(),id)!=LineModes.end()) lineMode=id;
                if (id!=PointerId && std::find(SelectionModes.begin(),SelectionModes.end(),id)==SelectionModes.end())
                    repeatDrawingCommand=id;
                if (id==PointerId) {
                    selectionMode=PointerId;
                    SetFocus(hwnd);
                }
                if (id == EraserId || id == ExtendId || id == TextId || id == HatchId)
                    planSelection.clear();
                if (id == TextId) {
                    SendMessageW(textFill,BM_SETCHECK,fillNewText ? BST_CHECKED : BST_UNCHECKED,0);
                    SetFocus(textInput);
                }
                if (id==PointerId)
                    UpdateAnnotationSize();
                else
                    Layout();
                RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
            }
            if (id == TextStyleId)
                FormatAnnotation();
            if (id == TextFillId)
                ChangeTextFill();
            if (id == ApplyAnnotationSizeId)
                ResizeAnnotation();
            if (id == OrthoId) {
                ortho = !ortho;
                InvalidateRect(orthoTool,nullptr,FALSE);
                InvalidateRect(hwnd,&planView,FALSE);
            }
            if (id == JoinId || id == ExplodeId) {
                if (enlarged && !planSelection.empty()) repeatDrawingCommand=id;
                EditPlan(id);
            }
            if (id == CropId) {
                cropOpen = !cropOpen;
                if (cropOpen) {
                    cropView={};
                    cropView.orientation=3;
                }
                SetWindowTextW(crop, cropOpen ? L"Fechar seleção" :
                    appliedRegion ? L"Ajustar seleção por caixa" : desktop::Tr(L"Seleção por caixa"));
                if (cropOpen)
                    scroll=0;
                Layout();
                Redraw();
            }
            if (id == ApplyCropId || id == ResetCropId) {
                ApplyRegion(id == ResetCropId);
                SetWindowTextW(crop, appliedRegion ? L"Ajustar seleção por caixa" : desktop::Tr(L"Seleção por caixa"));
            }
            if (id == CancelId)
                ConfirmExit();
            if (id==CompareId) SelectViewMode(ViewMode::Single);
            if (id==IndependentViewsId) SelectViewMode(ViewMode::Independent);
            if (id==LinkedViewsId) SelectViewMode(ViewMode::Linked);
            if (id == ResetId) {
                CameraFor(activeView)={};
                Redraw();
            }
            if (id >= CameraId && id < CameraId + 5) {
                OrientView(activeView,id-CameraId);
            }
            if (id >= PlanId && id < PlanId + 2) {
                ResetSymbolFeedback();
                refinedSymbols=false;
                silhouette = id == PlanId + 1;
                planSelection.clear();
                SchedulePreview();
            }
            return 0;
        }
        case WM_DROPFILES: {
            const auto files = reinterpret_cast<HDROP>(w);
            struct FinishDrop { HDROP files; ~FinishDrop() { DragFinish(files); } } finish{files};
            if (const auto path = DroppedPath(files))
                HandleDrop(*path);
            return 0;
        }
        case FinishUvMessage:
            EndUvEdit(w!=0);
            return 0;
        case DropFileMessage:
            if (auto path = std::exchange(pendingDrop, std::nullopt))
                HandleDrop(*path);
            return 0;
        case ScrollLayoutMessage: {
            scrollPending=false;
            if (enlarged || scroll==scrollTarget) return 0;
            scroll=scrollTarget;
            Layout(true);
            const RECT sidebar{rightPanel-2,SidebarTop,width,height-Footer};
            RedrawWindow(hwnd,&sidebar,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_FRAME|RDW_UPDATENOW);
            return 0;
        }
        case RepaintDetailMessage: {
            repaintDetailPending = false;
            const RECT headingArea{rightPanel,SidebarTop,width,143+sidebarShift-scroll};
            InvalidateRect(hwnd,&headingArea,FALSE);
            InvalidateRect(detailSlider,nullptr,FALSE);
            return 0;
        }
        case WM_VSCROLL: {
            if (reinterpret_cast<HWND>(l)!=inspectorScroll)
                return 0;
            SCROLLINFO bar{sizeof(SCROLLINFO), SIF_TRACKPOS};
            GetScrollInfo(inspectorScroll, SB_CTL, &bar);
            const auto action = LOWORD(w);
            if (action == SB_THUMBTRACK || action == SB_THUMBPOSITION)
                Scroll(bar.nTrackPos);
            else if (action == SB_LINEUP || action == SB_LINEDOWN)
                Scroll((scrollPending ? scrollTarget : scroll) + (action == SB_LINEUP ? -30 : 30));
            else if (action == SB_PAGEUP || action == SB_PAGEDOWN)
                Scroll((scrollPending ? scrollTarget : scroll) + (action == SB_PAGEUP ? -(height - 80) : height - 80));
            else if (action == SB_TOP || action == SB_BOTTOM)
                Scroll(action == SB_TOP ? 0 : 10000);
            return 0;
        }
        case WM_HSCROLL: {
            const auto styleSlider=reinterpret_cast<HWND>(l);
            if (StudioPanel() && (styleSlider==studioRotate || styleSlider==studioStrength || styleSlider==studioExposure || styleSlider==studioOpacity || styleSlider==studioBlur || styleSlider==studioFov || styleSlider==studioPanoramaExposure)) {
                const int value=static_cast<int>(SendMessageW(styleSlider,TBM_GETPOS,0,0));
                auto& settings=studioPanes[ClayTarget()];
                if (styleSlider==studioRotate) settings.degrees=value;
                else if (styleSlider==studioStrength) settings.strength=value;
                else if (styleSlider==studioExposure) settings.exposure=value-40;
                else if (styleSlider==studioOpacity) settings.opacity=value;
                else if (styleSlider==studioBlur) settings.blur=value;
                else if (styleSlider==studioFov) settings.fov=value;
                else settings.panoramaExposure=value-40;
                if (modelGpuScene) modelGpuScene->frame.reset();
                Redraw();
                return 0;
            }
            const auto control=reinterpret_cast<HWND>(l);
            const auto pivotAxis=GetDlgCtrlID(control)-PivotSliderId;
            if (AlignmentPanel() && pivotAxis>=0 && pivotAxis<3 && control==pivotSliders[pivotAxis]) {
                output.alignment.fraction[pivotAxis]=SendMessageW(control,TBM_GETPOS,0,0)/1000.;
                alignmentStatus.clear();
                savedCurrent=false;
                Redraw();
                return 0;
            }
            const auto slider = reinterpret_cast<HWND>(l);
            const auto controlId=GetDlgCtrlID(slider);
            if (transform && controlId>=OffsetSliderId && controlId<=AngleSliderId) {
                const auto position=SendMessageW(slider,TBM_GETPOS,0,0);
                if (controlId==AngleSliderId) {
                    transform->angle=static_cast<double>(position);
                    syncTransformAngle=true;
                    SetWindowTextW(transformAngle,std::to_wstring(position).c_str());
                    syncTransformAngle=false;
                } else {
                    const auto axis=controlId-OffsetSliderId;
                    auto value=position/1000.;
                    if (transform->snap==3) {
                        const auto origin=ScaleAxes(transform->origin,Factors()).*DimAxes[axis];
                        value=std::round(10*(origin+value))/10-origin;
                    }
                    transform->offset.*DimAxes[axis]=value;
                    transform->snapPoint.reset();
                }
                PreviewTransform();
                InvalidateRect(slider,nullptr,FALSE);
                return 0;
            }
            if (slider == detailSlider) {
                const auto next = static_cast<int>(SendMessageW(detailSlider, TBM_GETPOS, 0, 0));
                if (next != level) {
                    level = next;
                    planSelection.clear();
                    SchedulePreview();
                }
                if (!repaintDetailPending)
                    repaintDetailPending = PostMessageW(hwnd,RepaintDetailMessage,0,0) != FALSE;
                return 0;
            }
            const auto index = GetDlgCtrlID(slider) - SliderId;
            if (index >= 0 && index < 6) {
                const auto pos = SendMessageW(slider, TBM_GETPOS, 0, 0);
                const auto neighbor = sliders[index ^ 1];
                const auto other = SendMessageW(neighbor, TBM_GETPOS, 0, 0);
                if ((index % 2 == 0 && pos > other) || (index % 2 == 1 && pos < other))
                    SendMessageW(neighbor, TBM_SETPOS, TRUE, pos);
                InvalidateRect(slider,nullptr,FALSE);
                if (!regionTicking) {
                    regionTicking = true;
                    SetTimer(hwnd, RegionTimer, 40, nullptr);
                }
            }
            return 0;
        }
        case WM_CLOSE:
            if (!importWorker.valid() && !textureWorker.valid()) ConfirmExit();
            return 0;
        case WM_RBUTTONUP:
            if (enlarged && PtInRect(&planView,mouse)) {
                if (!(w&MK_SHIFT) && drawingTool==Bezier2DId)
                    SendMessageW(hwnd,WM_COMMAND,PointerId,0);
                else if ((w&MK_SHIFT) || (!HasDrawingGesture() && !repeatDrawingCommand))
                    DrawingMenu(mouse);
                else if (HasDrawingGesture()) {
                    CancelDrawingGesture();
                    InvalidateRect(hwnd,&planView,FALSE);
                } else SendMessageW(hwnd,WM_COMMAND,repeatDrawingCommand,0);
            } else if (!enlarged) {
                SurfaceMenu(mouse);
            }
            return 0;
        case WM_SETCURSOR: {
            POINT cursor{};
            if (MaterialPickerActive() && GetCursorPos(&cursor) &&
                ScreenToClient(hwnd,&cursor) && PtInRect(&view,cursor)) {
                static const HCURSOR eyedropper=LoadCursorW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(104));
                SetCursor(eyedropper ? eyedropper : LoadCursorW(nullptr,IDC_ARROW));
                return TRUE;
            }
            break;
        }
        case WM_LBUTTONDBLCLK:
            if (!enlarged || !DrawingLineTool()) {
                if (enlarged && drawingTool==PointerId && Ready() && PtInRect(&planView,mouse))
                    HatchClick(mouse,true);
                return 0;
            }
            [[fallthrough]];
        case WM_LBUTTONDOWN:
        case WM_MBUTTONDOWN: {
            if (message==WM_LBUTTONDOWN && MaterialPickerActive() && PtInRect(&view,mouse)) {
                PickViewportMaterial(mouse);
                return 0;
            }
            if (message==WM_LBUTTONDOWN) {
                if (const auto orientation=HitCameraGizmo(mouse)) {
                    gizmoPress=orientation;
                    gizmoStart=previous=mouse;
                    gizmoOrbit=false;
                    SetCapture(hwnd);
                    return 0;
                }
            }
            if (choosingPivotVertex && AlignmentPanel() && message==WM_LBUTTONDOWN &&
                    PtInRect(&view,mouse) && !(w & (MK_SHIFT|MK_CONTROL))) {
                ChooseAlignmentVertex(mouse);
                return 0;
            }
            if (transform && message==WM_LBUTTONDOWN && PtInRect(&view,mouse) && !(w & (MK_SHIFT|MK_CONTROL))) {
                PieceTransformClick(mouse);
                return 0;
            }
            if (transform && PtInRect(&planView,mouse))
                return 0;
            const bool drawLine=enlarged && DrawingLineTool();
            const bool panGesture = message == WM_MBUTTONDOWN || ((w & MK_SHIFT) && !drawLine);
            if (!transform && !enlarged && !panGesture && mouse.y >= SidebarTop && mouse.y < height - Footer && PtInRect(&photo, mouse)) {
                if (const auto file = AskReferencePath(hwnd))
                    SetReference(file);
            } else if (mouse.y < height - Footer && PtInRect(&planView, mouse)) {
                const auto gizmo=AxonGizmo();
                if (!panGesture && Ready() && (!enlarged || symbol==AxonSymbol) && PtInRect(&gizmo,mouse)) {
                    axonDrag=mouse;
                    axonDragStartAngles={axonAzimuth,axonElevation};
                    SetCapture(hwnd);
                    return 0;
                }
                for (int i=0;i<4;++i) {
                    const auto projection = static_cast<Symbol>(i);
                    if (enlarged && projection != symbol)
                        continue;
                    const auto pane = SymbolPane(projection);
                    if (!PtInRect(&pane, mouse))
                        continue;
                    if (symbol != projection)
                        planSelection.clear();
                    symbol = projection;
                    if (panGesture) {
                        panning = panningSymbol = true;
                        previous = mouse;
                        SetCapture(hwnd);
                    } else if (Ready() && editing && mouse.y >= pane.top + 25) {
                        if (enlarged && DrawingLineTool()) {
                            DrawClick(mouse,(w & MK_SHIFT)!=0);
                        } else if (enlarged && drawingTool == ExtendId) {
                            ExtendClick(mouse);
                        } else if (enlarged && drawingTool == WandId) {
                            TraceDrawingRegion(mouse);
                        } else if (enlarged && drawingTool == HatchId) {
                            HatchClick(mouse);
                        } else if (enlarged && drawingTool == TextId) {
                            InsertAnnotation(mouse);
                        } else if (enlarged && drawingTool == PointerId && StartAnnotationDrag(mouse)) {
                            SetFocus(hwnd);
                        } else {
                            selecting = true;
                            boxStart = boxEnd = mouse;
                            lasso = {mouse};
                            SetCapture(hwnd);
                        }
                    }
                    if (drawingTool != TextId || GetWindowTextLengthW(textInput))
                        SetFocus(hwnd);
                    InvalidateRect(hwnd, &planView, FALSE);
                    break;
                }
            } else if (mouse.y < height - Footer && PtInRect(&view, mouse)) {
                const bool middle=message==WM_MBUTTONDOWN;
                dragView=ViewAt(mouse);
                if (Split3D() && activeView!=dragView) {
                    activeView=dragView;
                    UpdateQualityLabel();
                    if (studioPanes[0].active || studioPanes[1].active) Layout();
                }
                orbitModifier=!middle && (w&MK_CONTROL)!=0 && !cropOpen;
                pendingCopy=!middle && (w&MK_SHIFT)!=0 && !orbitModifier && !cropOpen && !transform && Ready();
                if (cropOpen && cropView.orientation==3 && !middle) {
                    boxDragging=true;
                    boxStart=boxEnd=mouse;
                } else if (!cropOpen && !transform && !middle && !pendingCopy && !orbitModifier && selection3DMode && Ready()) {
                    selecting3D=true;
                    selectionExtend=false;
                    selectionPane=ViewAt(mouse);
                    boxStart=boxEnd=mouse;
                    lasso={mouse};
                } else {
                    dragging=!pendingCopy;
                    panning=middle;
                    panningSymbol=false;
                }
                moved = false;
                previous = mouse;
                SetCapture(hwnd);
                SetFocus(hwnd);
            }
            return 0;
        }
        case WM_MOUSEMOVE:
            if (gizmoPress) {
                if (!gizmoOrbit && (std::abs(mouse.x-gizmoStart.x)>=4 || std::abs(mouse.y-gizmoStart.y)>=4)) {
                    gizmoOrbit=true;
                    activeView=gizmoPress->first;
                    CameraFor(activeView).orientation=0;
                    orbitEnabled=false;
                    KillTimer(hwnd,OrbitTimer);
                    InvalidateRect(orbit,nullptr,FALSE);
                }
                if (gizmoOrbit && (mouse.x!=previous.x || mouse.y!=previous.y)) {
                    QueueOrbitDelta(gizmoPress->first,previous,mouse);
                    previous=mouse;
                }
                return 0;
            }
            if (freehandDragging) {
                SampleFreehand(mouse);
                return 0;
            }
            if (axonDrag) {
                axonAzimuth=std::remainder(axonDragStartAngles.x+(mouse.x-axonDrag->x)*.6,360.);
                axonElevation=std::clamp(axonDragStartAngles.y-(mouse.y-axonDrag->y)*.5,-85.,85.);
                const auto gizmo=AxonGizmo();
                InvalidateRect(hwnd,&gizmo,FALSE);
                return 0;
            }
            if (pendingCopy && (std::abs(mouse.x-previous.x)>=4 || std::abs(mouse.y-previous.y)>=4)) {
                pendingCopy=false;
                BeginCopy(previous,PickPiece(previous));
            }
            if (transform && transform->drag) {
                DragPiece(mouse);
                return 0;
            }
            if (movingAnnotation) {
                MoveAnnotation(mouse);
                return 0;
            }
            if (!panningSymbol && !selecting && enlarged && DrawingLineTool()) {
                penCursor = mouse;
                penShift = (w & MK_SHIFT)!=0;
                InvalidateRect(hwnd, &planView, FALSE);
            }
            if (panningSymbol) {
                auto& offset = symbolPan[static_cast<int>(symbol)];
                offset.x += mouse.x - previous.x;
                offset.y += mouse.y - previous.y;
                previous = mouse;
                InvalidateRect(hwnd, &planView, FALSE);
                return 0;
            }
            if (selecting3D) {
                boxEnd=mouse;
                if (selection3DMode==3 && (std::abs(mouse.x-lasso.back().x)>=3 ||
                        std::abs(mouse.y-lasso.back().y)>=3))
                    lasso.push_back(mouse);
                InvalidateRect(hwnd,&view,FALSE);
                return 0;
            }
            if (boxDragging) {
                boxEnd = mouse;
                InvalidateRect(hwnd, &view, FALSE);
                return 0;
            }
            if (selecting) {
                boxEnd = mouse;
                if (drawingTool == LassoId && (std::abs(mouse.x-lasso.back().x)>=3 ||
                        std::abs(mouse.y-lasso.back().y)>=3))
                    lasso.push_back(mouse);
                InvalidateRect(hwnd, &planView, FALSE);
                return 0;
            }
            if (dragging && (mouse.x != previous.x || mouse.y != previous.y)) {
                auto& state=CameraFor(dragView);
                if (panning) {
                    state.pan.x += mouse.x - previous.x;
                    state.pan.y += mouse.y - previous.y;
                    AnimateCamera();
                } else if (state.orientation==0) {
                    QueueOrbitDelta(dragView,previous,mouse);
                }
                previous = mouse;
                moved = true;
            }
            return 0;
        case WM_LBUTTONUP:
        case WM_MBUTTONUP:
            if (gizmoPress && message==WM_LBUTTONUP) {
                const auto [pane,mode]=*gizmoPress;
                const bool click=!gizmoOrbit;
                gizmoPress.reset();
                gizmoOrbit=false;
                ReleaseCapture();
                if (click && mode>=0) OrientView(pane,mode);
                InvalidateRect(hwnd,&view,FALSE);
                return 0;
            }
            if (freehandDragging && message==WM_LBUTTONUP) {
                SampleFreehand(mouse,true);
                CommitShape();
                return 0;
            }
            if (axonDrag) {
                const bool drag=std::abs(mouse.x-axonDrag->x)+std::abs(mouse.y-axonDrag->y)>4;
                const auto az=axonAzimuth, el=axonElevation;
                axonAzimuth=axonDragStartAngles.x;
                axonElevation=axonDragStartAngles.y;
                axonDrag.reset();
                ReleaseCapture();
                if (drag) CommitAxon(az,el,false);
                else EditAxonAngles();
                InvalidateRect(hwnd,&planView,FALSE);
                return 0;
            }
            if (pendingCopy) {
                pendingCopy=false;
                ReleaseCapture();
                return 0;
            }
            if (transform && transform->drag && message==WM_LBUTTONUP) {
                DragPiece(mouse);
                if (transform->copy) {
                    EndCopy(true);
                    return 0;
                }
                transform->drag=false;
                ReleaseCapture();
                PreviewTransform();
                return 0;
            }
            if (movingAnnotation) {
                FinishAnnotationDrag(mouse);
                return 0;
            }
            if (selecting3D) {
                Finish3DSelection(mouse);
                return 0;
            }
            if (boxDragging) {
                boxEnd = mouse;
                SetBoxFromPreview();
                boxDragging = false;
                ReleaseCapture();
                Redraw();
                return 0;
            }
            if (panningSymbol) {
                ReleaseCapture();
                return 0;
            }
            if (selecting) {
                selecting = false;
                boxEnd = mouse;
                if (drawingTool == LassoId && (mouse.x!=lasso.back().x || mouse.y!=lasso.back().y))
                    lasso.push_back(mouse);
                ReleaseCapture();
                SelectLines((w & MK_CONTROL) != 0);
                if (enlarged && drawingTool == EraserId)
                    EditPlan(DeletePlanId);
                if (enlarged && drawingTool == PointerId)
                    UpdateAnnotationSize();
                InvalidateRect(hwnd, &planView, FALSE);
                return 0;
            }
            if (dragging) {
                dragging = false;
                if (!cropOpen && !panning && !moved && image && Ready() && PtInRect(&view, mouse)) {
                    const int x = (mouse.x - view.left) * image->width / (view.right - view.left);
                    const int y = (mouse.y - view.top) * image->height / (view.bottom - view.top);
                    const int index = y * image->width + x;
                    SelectPiece(image->owners[index], orbitModifier);
                }
                ReleaseCapture();
                image.reset();
                InvalidateRect(hwnd, &view, FALSE);
            }
            return 0;
        case WM_CAPTURECHANGED:
            if (gizmoPress) {
                gizmoPress.reset();
                gizmoOrbit=false;
                InvalidateRect(hwnd,&view,FALSE);
            }
            if (std::exchange(freehandDragging,false)) {
                sketchPoints.clear();
                InvalidateRect(hwnd,&planView,FALSE);
            }
            if (axonDrag) {
                axonAzimuth=axonDragStartAngles.x;
                axonElevation=axonDragStartAngles.y;
                axonDrag.reset();
                InvalidateRect(hwnd,&planView,FALSE);
            }
            if (transform && transform->copy)
                EndCopy(false);
            else if (transform)
                transform->drag=false;
            pendingCopy=false;
            movingAnnotation.reset();
            dragging = false;
            selecting = false;
            boxDragging = panning = panningSymbol = selecting3D = false;
            return 0;
        case WM_MOUSEWHEEL: {
            auto point = mouse;
            ScreenToClient(hwnd, &point);
            const auto steps = GET_WHEEL_DELTA_WPARAM(w) / 120.;
            if (PtInRect(&planView,point)) {
                for (int i=0;i<4;++i) {
                    const auto projection = static_cast<Symbol>(i);
                    if (enlarged && symbol != projection)
                        continue;
                    const auto pane = SymbolPane(projection);
                    if (!PtInRect(&pane, point))
                        continue;
                    const auto previousZoom = symbolZoom[i];
                    symbolZoom[i] = std::clamp(previousZoom * std::pow(1.22, steps), .45, 18.);
                    const auto ratio = symbolZoom[i] / previousZoom;
                    const auto x = point.x - (pane.left + pane.right) * .5;
                    const auto y = point.y - (pane.top + 24 + pane.bottom) * .5;
                    symbolPan[i] = {x + (symbolPan[i].x - x) * ratio, y + (symbolPan[i].y - y) * ratio};
                    InvalidateRect(hwnd, &planView, FALSE);
                    break;
                }
            } else if (point.y < height - Footer && !(GET_KEYSTATE_WPARAM(w) & MK_CONTROL) && PtInRect(&view, point)) {
                auto& state=CameraFor(ViewAt(point));
                state.zoom=std::clamp(state.zoom*std::pow(1.14,steps),.4,3.8);
                state.zoomedAt=GetTickCount64();
                AnimateCamera();
                image.reset();
                InvalidateRect(hwnd, &view, FALSE);
            } else if (point.x>=rightPanel-12 && point.y>=SidebarTop && point.y<height-Footer) {
                Scroll((scrollPending ? scrollTarget : scroll) - GET_WHEEL_DELTA_WPARAM(w) / 120 * 66);
            }
            return 0;
        }
        }
        return DefWindowProcW(hwnd, message, w, l);
    }

public:
    Window(Model& model, const std::wstring& name, Choices& result, std::size_t instances, bool moreGroups,
           bool imported, SaveObject submit) :
        model(model), sourceName(name), instances(instances), moreGroups(moreGroups), imported(imported),
        empty(model.pieces.empty()), output(result), saveObject(std::move(submit)),
        bounds(Measure(model.pieces)), original(Count(model.pieces)), level(static_cast<int>(result.detail)),
        refinedSymbols(result.refinedSymbols), silhouette(result.silhouette)
    {
        cleanMesh=result.cleanMesh;
        if (const auto& project=result.project) {
            pbrEdits=project->pbrEdits;
            pbrNames=project->pbrNames;
            for (const auto& [material,edit]:pbrEdits)
                twinMaps.emplace(material,BakeMaterialPbr(edit));
            projectPath=project->file;
            projectEmbedded=project->embedded;
            projectTextureFolder=project->textureFolder;
            reference=std::move(project->reference);
            planEdits=std::move(project->drawings);
            hatchSeeds=std::move(project->hatchSeeds);
            nextDrawingGroup=project->drawingGroup;
            axonAzimuth=project->azimuth;
            axonElevation=project->elevation;
            isometric=project->isometric;
            for (auto& [key,data] : project->coverage)
                coverageEdits.emplace(key,CoverageEdit{data.first,std::move(data.second)});
        }
        if (result.region) {
            CaptureRegion(*result.region);
            if (!regionPieces.empty()) {
                appliedRegion = result.region;
                bounds = Measure(regionPieces);
                original = Count(regionPieces);
            }
        }
    }

    ~Window()
    {
        ++requested;
        if (worker.valid())
            worker.wait();
        if (navigationWorker.valid())
            navigationWorker.wait();
        if (symbolWorker.valid())
            symbolWorker.wait();
        for (auto font : {normal, bold, heading, smallFont})
            DeleteObject(font);
        DeleteObject(background);
        DeleteObject(surfaceBrush);
        if (vectorDrawing)
            Gdiplus::GdiplusShutdown(vectorDrawing);

    }

    bool Run(HWND owner)
    {
        parent = owner;
        HINSTANCE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Dispatch), &module);
        const wchar_t* className = L"MagicObejct.Dialog.1";
        WNDCLASSW cls{};
        cls.style=CS_HREDRAW|CS_VREDRAW|CS_DBLCLKS;
        cls.hInstance = module;
        cls.lpfnWndProc = Dispatch;
        cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        cls.hIcon = LoadIconW(module, MAKEINTRESOURCEW(101));
        cls.lpszClassName = className;
        if (!RegisterClassW(&cls))
            throw std::runtime_error("Falha ao registrar a janela.");
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        GetMonitorInfoW(MonitorFromWindow(parent, MONITOR_DEFAULTTOPRIMARY), &monitor);
        const auto screen = monitor.rcWork;
        const int w = std::min<int>(empty ? 780 : 1220, screen.right - screen.left - 24);
        const int h = std::min<int>(empty ? 490 : 840, screen.bottom - screen.top - 24);
        hwnd = CreateWindowExW(WS_EX_CONTROLPARENT | WS_EX_APPWINDOW, className, desktop::Title,
            WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME,
            screen.left + (screen.right - screen.left - w) / 2, screen.top + (screen.bottom - screen.top - h) / 2,
            w, h, parent, nullptr, module, this);
        const BOOL wasEnabled = parent ? IsWindowEnabled(parent) : FALSE;
        if (hwnd && !error) {
            const auto ole = OleInitialize(nullptr);
            bool dropRegistered = false;
            if (SUCCEEDED(ole)) {
                auto* target = new FileDropTarget(hwnd, pendingDrop);
                dropRegistered = SUCCEEDED(RegisterDragDrop(hwnd, target));
                target->Release();
            }
            if (wasEnabled)
                EnableWindow(parent, FALSE);
            ShowWindow(hwnd, SW_SHOW);
            SetFocus(empty ? import : combo);
            ShowInstalledNotes();
            if (!empty && !PendingTextures().empty())
                PostMessageW(hwnd,TextureReviewMessage,0,0);
            MSG msg{};
            while (!done) {
                const int status = GetMessageW(&msg, nullptr, 0, 0);
                if (status <= 0) {
                    if (status == 0)
                        PostQuitMessage(static_cast<int>(msg.wParam));
                    break;
                }
                if (clayGallery && (msg.hwnd==clayGallery || IsChild(clayGallery,msg.hwnd)) &&
                        IsDialogMessageW(clayGallery,&msg)) continue;
                if (msg.message==WM_KEYDOWN && (msg.hwnd==hwnd || IsChild(hwnd,msg.hwnd))) {
                    if (const auto command=OptionsShortcut(msg.wParam); command && CanRunOptions(command)) {
                        if (!(msg.lParam&(1L<<30))) RunOptions(command);
                        continue;
                    }
                }
                if (msg.message==WM_KEYDOWN && (msg.wParam==VK_TAB || msg.wParam==VK_SPACE ||
                    (msg.wParam>=VK_LEFT && msg.wParam<=VK_DOWN))) {
                    SetKeyboardFocus(true);
                    HideTip();
                } else if (msg.message==WM_LBUTTONDOWN || msg.message==WM_RBUTTONDOWN) {
                    SetKeyboardFocus(false);
                    HideTip();
                }
                if (msg.message==WM_KEYDOWN && msg.wParam==VK_SPACE && enlarged &&
                        GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_MENU)>=0) {
                    wchar_t kind[24]{};
                    GetClassNameW(GetFocus(),kind,24);
                    if (_wcsicmp(kind,L"Edit")!=0) {
                        if (!(msg.lParam&(1L<<30))) SendMessageW(hwnd,WM_COMMAND,PointerId,0);
                        continue;
                    }
                }
                if (msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE && MaterialPickerActive()) {
                    SetMaterialPicker(MaterialPicker::None);
                    Redraw(false);
                    continue;
                }
                if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE &&
                    !SendMessageW(GetFocus(), CB_GETDROPPEDSTATE, 0, 0)) {
                    if (!(msg.lParam & (1L<<30))) {
                        if (enlarged) {
                            if (drawingTool!=PointerId || HasDrawingGesture())
                                SendMessageW(hwnd,WM_COMMAND,PointerId,0);
                            if (GetCapture()==hwnd) ReleaseCapture();
                            InvalidateRect(hwnd,&planView,FALSE);
                        } else if (uvDraft) EndUvEdit(false);
                        else if (choosingPivotVertex) ApplyAlignment(AlignVertexId);
                        else ConfirmExit();
                    }
                    continue;
                }
                if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
                    if (GetFocus()==promptField && GetKeyState(VK_CONTROL)<0) {
                        AskAssistant();
                        continue;
                    }
                    if (transform && GetFocus()==transformAngle) {
                        StopPieceTransform(true);
                        continue;
                    }
                    if (enlarged && drawingTool == PolylineId && pencil) {
                        pencil.reset();
                        InvalidateRect(hwnd,&planView,FALSE);
                        continue;
                    }
                    const auto focused = GetDlgCtrlID(GetFocus());
                    if (focused == AnnotationSizeId) {
                        ResizeAnnotation();
                        continue;
                    }
                    if (focused >= DimensionId && focused < DimensionId + 3) {
                        CommitDimension(focused - DimensionId);
                        continue;
                    }
                    if (focused == FactorId) {
                        ApplyUniformScale();
                        continue;
                    }
                    if (focused==ReferenceMeasureId) {
                        ApplyReference();
                        continue;
                    }
                }
                if (msg.message==WM_KEYDOWN && GetKeyState(VK_CONTROL)>=0 &&
                        !(msg.lParam&(1L<<30)) && CameraShortcut(msg.wParam))
                    continue;
                if (pencil && enlarged && msg.wParam == VK_SHIFT &&
                        (msg.message == WM_KEYDOWN || msg.message == WM_KEYUP)) {
                    penShift = msg.message == WM_KEYDOWN;
                    InvalidateRect(hwnd,&planView,FALSE);
                }
                if (msg.message==WM_KEYDOWN && enlarged && GetKeyState(VK_CONTROL)<0 &&
                    (msg.wParam=='A' || msg.wParam=='C')) {
                    wchar_t focusClass[24]{};
                    GetClassNameW(GetFocus(),focusClass,24);
                    if (_wcsicmp(focusClass,L"Edit")!=0) {
                        if (msg.wParam=='A') SelectAllDrawing();
                        else CopyDrawing();
                        continue;
                    }
                }
                if (msg.message==WM_KEYDOWN && msg.wParam=='V'  && GetKeyState(VK_CONTROL)<0) {
                    wchar_t focusClass[24]{};
                    GetClassNameW(GetFocus(),focusClass,24);
                    if (_wcsicmp(focusClass,L"Edit")!=0 && PasteReference())
                        continue;
                }
                if (msg.message == WM_KEYDOWN && editing && GetFocus() == hwnd) {
                    if (msg.wParam == VK_DELETE) {
                        EditPlan(DeletePlanId);
                        continue;
                    }
                    if (msg.wParam == 'Z' && GetKeyState(VK_CONTROL) < 0) {
                        EditPlan(UndoId);
                        continue;
                    }
                }
                if (!IsDialogMessageW(hwnd, &msg)) {
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
            }
            if (dropRegistered)
                RevokeDragDrop(hwnd);
            if (SUCCEEDED(ole))
                OleUninitialize();
            if (wasEnabled)
                EnableWindow(parent, TRUE);
        }
        if (hwnd)
            DestroyWindow(hwnd);
        UnregisterClassW(className, module);
        if (error)
            std::rethrow_exception(error);
        if (!hwnd)
            throw std::runtime_error("Falha ao abrir a janela.");
        return accepted;
    }
};

} // namespace

bool Configure(HWND parent, Model& model, const std::wstring& sourceName, Choices& choices,
    std::size_t instances, bool moreGroups, bool imported, SaveObject saveObject)
{
    magic::ConsolidateSceneMeshes(model);
    return Window(model, sourceName, choices, instances, moreGroups, imported, std::move(saveObject)).Run(parent);
}

} // namespace claro



