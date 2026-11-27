#include "Language.hpp"
#include "Version.hpp"
#include "LibraryExport.hpp"
#include "DesktopVisuals.hpp"
#include "Project.hpp"
#include "Assistant.hpp"
#include "Package.hpp"
#include "Import.hpp"
#include "ObjectFields.hpp"

#include <commdlg.h>
#include <shlobj.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>

namespace magic {
namespace fs = std::filesystem;
namespace {

std::wstring NewGuid()
{
    GUID id{};
    wchar_t text[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, text, 40))
        throw std::runtime_error("Não foi possível criar o identificador da biblioteca.");
    return std::wstring(text+1, 36);
}

std::wstring CommandArgument(std::wstring_view value)
{
    std::wstring argument=L"\"";
    std::size_t slashes=0;
    for (const auto c : value) {
        if (c==L'\\') { ++slashes; continue; }
        argument.append(c==L'"' ? slashes*2+1 : slashes,L'\\');
        slashes=0;
        argument+=c;
    }
    argument.append(slashes*2,L'\\');
    argument+=L'"';
    return argument;
}

DWORD RunConverter(const fs::path& converter,std::wstring_view operation,
    std::initializer_list<std::wstring> args,std::wstring_view password={},
    std::wstring_view author={},bool commercial=false,std::string* diagnostic=nullptr)
{
    auto command=CommandArgument(converter.wstring())+L" "+std::wstring(operation);
    if (commercial) command+=L" -setcopyright "+CommandArgument(author)+L" Commercial 1.0";
    if (!password.empty()) {
        auto argument=CommandArgument(password);
        command+=L" -password "+argument;
        SecureZeroMemory(argument.data(),argument.size()*sizeof(wchar_t));
    }
    for (const auto& arg : args) command+=L" "+CommandArgument(arg);
    STARTUPINFOW startup{sizeof(startup)};
    struct Log {
        HANDLE file=INVALID_HANDLE_VALUE;
        ~Log() { if (file!=INVALID_HANDLE_VALUE) CloseHandle(file); }
    } log;
    if (diagnostic) {
        const auto temporary=fs::temp_directory_path()/(L"MagicObejct-Converter-"+NewGuid()+L".log");
        SECURITY_ATTRIBUTES access{sizeof(access),nullptr,TRUE};
        log.file=CreateFileW(temporary.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_DELETE,
            &access,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
        if (log.file==INVALID_HANDLE_VALUE) throw std::runtime_error("Falha ao preparar o diagnóstico do conversor.");
        startup.dwFlags=STARTF_USESTDHANDLES;
        startup.hStdOutput=startup.hStdError=log.file;
        startup.hStdInput=GetStdHandle(STD_INPUT_HANDLE);
    }
    PROCESS_INFORMATION process{};
    const auto launched=CreateProcessW(converter.c_str(),command.data(),nullptr,nullptr,diagnostic!=nullptr,
        CREATE_NO_WINDOW,nullptr,converter.parent_path().c_str(),&startup,&process);
    SecureZeroMemory(command.data(),command.size()*sizeof(wchar_t));
    if (!launched)
        throw std::runtime_error("Não foi possível iniciar o conversor da Graphisoft.");
    CloseHandle(process.hThread);
    DWORD status=ERROR_TIMEOUT;
    if (WaitForSingleObject(process.hProcess,120000)==WAIT_OBJECT_0)
        GetExitCodeProcess(process.hProcess,&status);
    else {
        TerminateProcess(process.hProcess,ERROR_TIMEOUT);
        WaitForSingleObject(process.hProcess,5000);
    }
    CloseHandle(process.hProcess);
    if (diagnostic) {
        SetFilePointer(log.file,0,nullptr,FILE_BEGIN);
        char buffer[16384]{};
        DWORD count{};
        if (ReadFile(log.file,buffer,sizeof(buffer),&count,nullptr)) diagnostic->assign(buffer,count);
    }
    return status;
}

void CompileObject(const fs::path& converter,const fs::path& xml,const fs::path& gsm,
    std::wstring_view password={},std::wstring_view author={},bool commercial=false)
{
    const auto status=RunConverter(converter,L"xml2libpart",{xml.wstring(),gsm.wstring()},password,author,commercial);
    std::error_code error;
    const auto size=fs::file_size(gsm,error);
    if (status!=0 || error || !size)
        throw std::runtime_error("O conversor não gerou o GSM. Código: "+std::to_string(status)+".");
    if (!password.empty()) {
        const auto probe=gsm.parent_path()/(L"validar-senha-"+NewGuid()+L".xml");
        RunConverter(converter,L"libpart2xml",{gsm.wstring(),probe.wstring()});
        if (fs::is_regular_file(probe)) {
            fs::remove(probe);
            throw std::runtime_error("O conversor gerou o objeto sem proteção. O arquivo não foi publicado.");
        }
        RunConverter(converter,L"libpart2xml",{gsm.wstring(),probe.wstring()},password);
        if (!fs::is_regular_file(probe))
            throw std::runtime_error("Não foi possível confirmar a senha do objeto. O arquivo não foi publicado.");
        fs::remove(probe);
    }
}

void Write(const fs::path& file, std::string_view bytes)
{
    std::ofstream stream(file, std::ios::binary);
    stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    stream.close();
    if (!stream)
        throw std::runtime_error("Não foi possível preparar os arquivos da biblioteca.");
}

void PublishRootContainer(const fs::path& packed,const fs::path& staged,const fs::path& destination)
{
    // GLCF version 1 represents the root as a FLDR named ".". The converter
    // instead names the only FLDR after the staging folder ("Biblioteca").
    constexpr unsigned Main=24, Folder=44, Name=104, FolderEnd=124;
    constexpr unsigned RemovedBytes=FolderEnd-Name-2;
    std::array<unsigned char,FolderEnd+4> header{};
    std::ifstream input(packed,std::ios::binary);
    input.read(reinterpret_cast<char*>(header.data()),header.size());
    const auto read32=[&](unsigned at) {
        std::uint32_t value=0;
        for (unsigned i=0;i<4;++i)
            value=(value<<8)|header[at+i];
        return value;
    };
    const auto write32=[&](unsigned at,std::uint32_t value) {
        for (unsigned i=0;i<4;++i)
            header[at+3-i]=static_cast<unsigned char>(value>>(i*8));
    };
    const auto tag=[&](unsigned at,const char* name) {
        return std::memcmp(header.data()+at,name,4)==0;
    };
    const auto size=fs::file_size(packed);
    if (!input || size>std::numeric_limits<std::uint32_t>::max() || !tag(0,"GLCF") ||
        header[8]!=0 || header[9]!=1 || !tag(Main,"MAIN") || !tag(Folder,"FLDR") || !tag(FolderEnd,"FILE") ||
        read32(Main+12)!=1 || read32(Main+16)!=size-Main || read32(Folder+16)!=size-Folder ||
        read32(Folder+20)!=2 || read32(Folder+24)!=28 || read32(Folder+28)!=32 ||
        read32(Folder+44)!=60 || read32(Name-10)!=26 || header[Name-2]!=0 || header[Name-1]!=10)
        throw std::runtime_error("O conversor gerou uma estrutura LCF incompatível com a exportação na raiz.");

    write32(Main+16,read32(Main+16)-RemovedBytes);
    write32(Folder+16,read32(Folder+16)-RemovedBytes);
    write32(Folder+28,read32(Folder+28)-RemovedBytes);
    write32(Folder+44,read32(Folder+44)-RemovedBytes);
    write32(Name-10,read32(Name-10)-RemovedBytes);
    header[Name-1]=1;
    header[Name]=0;
    header[Name+1]='.';
    input.seekg(FolderEnd);
    std::ofstream output(staged,std::ios::binary);
    output.write(reinterpret_cast<const char*>(header.data()),Name+2);
    output << input.rdbuf();
    output.close();
    if (!output || fs::file_size(staged)!=size-RemovedBytes ||
        !MoveFileExW(staged.c_str(),destination.c_str(),
            MOVEFILE_COPY_ALLOWED|MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Não foi possível gravar o LCF na estrutura de raiz.");
}

void SaveSymbolSheet(const fs::path& file,const claro::Symbols& symbols)
{
    constexpr int Width=864,Height=384,Column=Width/3;
    claro::Canvas image(Width,Height);
    std::fill(image.pixels.begin(),image.pixels.end(),0xffffffff);
    for (int view=0;view<3;++view) {
        const auto& drawing=symbols[view];
        if (drawing.empty()) continue;
        auto low=drawing.front().a, high=low;
        for (const auto& line : drawing)
            for (const auto point : {line.a,line.b}) {
                low={std::min(low.x,point.x),std::min(low.y,point.y)};
                high={std::max(high.x,point.x),std::max(high.y,point.y)};
            }
        const auto scale=std::min((Column-30.)/std::max(1e-8,high.x-low.x),
            (Height-34.)/std::max(1e-8,high.y-low.y));
        const auto project=[&](claro::Point2 p) -> claro::Point2 {
            return {(view+.5)*Column+scale*(p.x-(low.x+high.x)*.5),
                Height*.5-scale*(p.y-(low.y+high.y)*.5)};
        };
        for (const auto& line : drawing) {
            const auto a=project(line.a),b=project(line.b);
            const auto n=std::max(1,static_cast<int>(std::ceil(std::hypot(a.x-b.x,a.y-b.y))));
            const auto color=line.rgb<0 ? 0x243344u : static_cast<unsigned>(line.rgb);
            for (int i=0;i<=n;++i) {
                const auto t=static_cast<double>(i)/n;
                const auto x=std::lround(a.x+(b.x-a.x)*t),y=std::lround(a.y+(b.y-a.y)*t);
                if (x>=0 && x<Width && y>=0 && y<Height)
                    image.pixels[y*Width+x]=0xff000000|color;
            }
        }
    }
    if (!claro::SavePreviewPng(image,file))
        throw std::runtime_error("Não foi possível gerar a imagem dos símbolos 2D.");
}

std::string PictureSection(const std::vector<char>& png);

std::string ObjectXml(const claro::Choices& options, const std::map<int, claro::Surface>& surfaces,
    const std::string& guid,const std::string& logo,const std::string& symbols,const std::string& brand,
    const std::string& presentationLogo,int presentationWidth,int presentationHeight,const std::string& donationImage)
{
    std::ostringstream xml;
    xml.imbue(std::locale::classic());
    xml << std::setprecision(12);
    xml << R"XML(<?xml version="1.0" encoding="UTF-8"?>
<Symbol IsArchivable="false" IsPlaceable="true" MainGUID=")XML" << guid << R"XML(" MigrationValue="Normal" Owner="1196638531" Signature="1196644685" Version="46">
<Ancestry SectVersion="1" SectionFlags="0" SubIdent="0" Template="false">
  <MainGUID>F938E33A-329D-4A36-BE3E-85E126820996</MainGUID>
  <MainGUID>103E8D2C-8230-42E1-9597-46F84CCE28C0</MainGUID>
</Ancestry>
<ParamSection SectVersion="27" SectionFlags="0" SubIdent="0">
<ParamSectHeader><AutoHotspots>false</AutoHotspots>
<HoleBits><WDBit_3DFrame /></HoleBits><StatBits><STBit_UIDefault/><STBit_FixSize/><STBit_UIUseHierarchicalPages/></StatBits>
<WDLeftFrame>0</WDLeftFrame><WDRightFrame>0</WDRightFrame><WDTopFrame>0</WDTopFrame>
<WDBotFrame>0</WDBotFrame><LayFlags>65535</LayFlags><WDMirrorThickness>0</WDMirrorThickness><WDWallInset>0</WDWallInset>
</ParamSectHeader><Parameters>
)XML";
    const auto localized=[](const std::string& label) { return Utf8(desktop::Tr(FromUtf8(label).c_str())); };
    const auto parameter = [&](const char* type, std::string name, const std::string& label, double value) {
        xml << '<' << type << " Name=\"" << name << "\"><Description><![CDATA[\"" << localized(label)
            << "\"]]></Description><Value>" << value << "</Value></" << type << ">\n";
    };
    const auto bounds = claro::Measure(options.pieces);
    const auto size = claro::Dimensions(bounds);
    parameter("Length", "A", "Largura", size.x);
    parameter("Length", "B", "Profundidade", size.y);
    parameter("Length", "ZZYZX", "Altura", size.z);
    parameter("Boolean", "oo_lock", "Manter proporções", options.proportional ? 1 : 0);
    parameter("Integer", "oo_anchor", "Ponto fixo em planta", 0);
    parameter("RealNum", "oo_percent", "Escala uniforme (%)", 100);
    xml << R"XML(<Integer Name="gs_ui_current_page"><Description><![CDATA["Página atual"]]></Description>
<Flags><ParFlg_Hidden/></Flags><Value>1</Value></Integer>
)XML";
    parameter("Integer", "oo_symbol_2d", "Simbologia na planta", 0);
    parameter("Integer","oo_display","Representação 2D e 3D",0);
    parameter("Integer","oo_detail_3d","Qualidade da janela 3D",0);
    parameter("Boolean","oo_show_plan","Mostrar em planta",1);
    parameter("PenColor","oo_plan_pen","Caneta da linha em planta",1);
    parameter("LineType","oo_plan_line","Tipo de linha em planta",1);
    parameter("Integer","oo_elevation","Visibilidade em elevação",1);
    parameter("PenColor","oo_elev_pen","Caneta da linha em vista",1);
    parameter("Integer","oo_section","Visibilidade em corte",0);
    parameter("Integer","oo_elev_symbol","Simbologia em vista",0);
    parameter("Integer","oo_sect_symbol","Desenho do corte",0);
    parameter("Angle","oo_elev_angle","Orientação da elevação",0);
    parameter("Angle","oo_sect_angle","Orientação do corte",0);
    parameter("Boolean","oo_drawing_fill","Preencher símbolo em corte",0);
    parameter("PenColor","oo_drawing_pen","Caneta da trama do símbolo em corte",19);
    parameter("Boolean","oo_elev_drawing_fill","Preencher símbolo em vista",0);
    parameter("PenColor","oo_elev_drawing_pen","Caneta da trama em vista",19);
    parameter("FillPattern","oo_sect_fill","Trama de corte",1);
    parameter("PenColor","oo_sect_pen","Caneta da trama de corte",1);
    parameter("PenColor","oo_sect_bg","Caneta de fundo do corte",0);
    parameter("PenColor","oo_sect_edge","Contorno do corte",1);
    parameter("LineType","oo_sect_line","Tipo de linha em corte",1);
    parameter("Integer","oo_rot_basis","Referência dos eixos de rotação",0);
    parameter("Boolean", "oo_cover_2d", "Preencher em planta", 1);
    parameter("PenColor", "oo_cover_pen", "Preenchimento sólido", 19);
    parameter("Boolean", "oo_use_project_fill", "Trama do projeto", 0);
    parameter("FillPattern", "oo_cover_fill", "Tipo de trama em planta", 1);
    parameter("PenColor", "oo_cover_hatch_pen", "Caneta do padrão em planta", 1);
    parameter("PenColor", "oo_cover_bg", "Fundo da trama em planta", 19);
    parameter("Integer", "oo_pivot", "Pivô da rotação", 0);
    parameter("Boolean", "oo_reset_rotation", "Zerar rotação", 0);
    for (const char axis : {'x','y','z'}) {
        const auto coordinate=std::string(1,static_cast<char>(axis-'a'+'A'));
        parameter("Length", std::string("oo_pivot_") + axis, ("Pivô "+coordinate).c_str(), 0);
        parameter("Angle", std::string("oo_rot_") + axis, ("Rotação "+coordinate).c_str(), 0);
    }
    for (const auto& [id,surface] : surfaces) {
        const auto suffix=std::to_string(id);
        auto label=surface.name.empty() ? L"Superfície "+std::to_wstring(id) : surface.name.substr(0,64);
        for (auto& ch : label)
            if (ch<32 || ch==L'"' || ch==L']') ch=L' ';
        const auto description=Utf8(label);
        parameter("Boolean", "oo_do_" + suffix, "Substituir "+description, 0);
        parameter("Material", "oo_mat_" + suffix, description, 1);
    }
    const auto textParameter=[&](const char* key,const char* label,const char* value) {
        xml << "<String Name=\"" << key << "\"><Description><![CDATA[\"" << localized(label)
            << "\"]]></Description><Value><![CDATA[\"" << value << "\"]]></Value></String>\n";
    };
    textParameter("mo_type","Tipo de objeto",claro::ObjectTypes[0]);
    for (const auto& field : claro::ObjectFields)
        textParameter(field.key,field.label,field.options ? "-" : "");
    xml << "</Parameters></ParamSection>\n";
    const auto script = [&](const char* part, const std::string& code) {
        xml << "<Script_" << part << " SectVersion=\"20\" SectionFlags=\"0\" SubIdent=\"0\"><![CDATA["
            << code << "]]></Script_" << part << ">\n";
    };
    script("2D", claro::Script2D(options.symbols[0], bounds, {}, &options.symbols, &options.symbolFills,true));
    script("3D", claro::Script3D(options.pieces, bounds, {}, surfaces, options.silhouette,true,&options.symbols,&options.symbolFills));
    script("VL",claro::ParameterScript(size,true));
    const auto webAddress=[](const std::wstring& value) {
        const auto first=value.find_first_not_of(L" \t"),last=value.find_last_not_of(L" \t");
        if (first==std::wstring::npos) return std::wstring{};
        auto url=value.substr(first,last-first+1);
        if (url.find(L"://")==url.npos) url=L"https://"+url;
        const auto hostAt=url.find(L"://")+3;
        const bool web=_wcsnicmp(url.c_str(),L"https://",8)==0 || _wcsnicmp(url.c_str(),L"http://",7)==0;
        if (!web || hostAt>=url.size() || url.find_first_of(L" \t\r\n\"\\")!=url.npos ||
            url.find_first_of(L"/?#",hostAt)==hostAt || url.find(L"]]>")!=url.npos)
            throw std::runtime_error("Informe um endereço HTTP ou HTTPS válido em Site e Link do produto.");
        return url;
    };
    const auto productUrl=webAddress(options.author.productLink);
    const auto websiteUrl=webAddress(options.author.website);
    const auto brandLine=[&](std::ostringstream& out,int x,int y,int extent) {
        out << "UI_PICT_BUTTON UI_LINK, \"\", \"" << brand << "\", " << x << ", " << y << ", " << extent << ", "
            << extent << ", 703, \"" << Utf8(desktop::Repository) << "\"\n";
    };
    const auto donate=[&](std::ostringstream& out,int x,int y,int id,const std::string& label) {
        out << "UI_BUTTON UI_LINK, \"" << label << "\", " << x << ", " << y << ", 100, 21, " << id
            << ", \"" << Utf8(desktop::SupportPage) << "\"\n";
    };
    std::ostringstream presentation;
    if (!brand.empty()) {
        presentation << "UI_PAGE 1, -1, \"Apresentação\"\n"
                        "UI_OUTFIELD \"Criado com\", 12, 48, 196, 19, 2\n"
                        "UI_SEPARATOR 220, 28, 220, 232\n";
        brandLine(presentation,70,76,80);
        presentation << "UI_STYLE 2, 1\nUI_OUTFIELD \"MagicObject\", 12, 162, 196, 23, 2\nUI_STYLE 0, 0\n"
                     << "UI_OUTFIELD \"" << Utf8(desktop::Version) << "\", 12, 185, 196, 18, 2\n";
        if (donationImage.empty()) donate(presentation,60,207,705,"Doar");
        else presentation << "UI_PICT_BUTTON UI_LINK, \"\", \"" << donationImage << "\", "
            << 110-desktop::DonateWidth/2 << ", 207, " << desktop::DonateWidth << ", " << desktop::DonateHeight
            << ", 705, \"" << Utf8(desktop::SupportPage) << "\" UI_TOOLTIP \"Doar\"\n";
        if (!presentationLogo.empty()) {
            const auto w=presentationWidth,h=presentationHeight;
            presentation << (websiteUrl.empty() ? "UI_PICT " : "UI_PICT_BUTTON UI_LINK, \"\", ")
                         << '"' << presentationLogo << "\", " << 331-w/2 << ", " << 130-h/2 << ", " << w << ", " << h;
            if (!websiteUrl.empty()) presentation << ", 704, \"" << Utf8(websiteUrl) << "\"";
            presentation << '\n';
        }
    }
    std::ostringstream ui;
    if (!brand.empty()) ui << "FILE_DEPENDENCE \"" << brand << "\"\n";
    if (!logo.empty()) ui << "FILE_DEPENDENCE \"" << logo << "\"\n";
    if (!presentationLogo.empty()) ui << "FILE_DEPENDENCE \"" << presentationLogo << "\"\n";
    if (!donationImage.empty()) ui << "FILE_DEPENDENCE \"" << donationImage << "\"\n";
    std::istringstream settings(claro::SettingsScript(surfaces,size,symbols,true,presentation.str()));
    for (std::string line;std::getline(settings,line);) {
        if (line.rfind("UI_",0)==0) {
            for (std::size_t pos=0;(pos=line.find('"',pos))!=line.npos;) {
                const auto end=line.find('"',pos+1);
                if (end==line.npos) break;
                const auto text=localized(line.substr(pos+1,end-pos-1));
                line.replace(pos+1,end-pos-1,text);
                pos+=text.size()+2;
            }
        }
        ui << line << '\n';
    }
    const auto& author=options.author;
    if (!brand.empty() || !author.name.empty() || !author.email.empty() || !author.phone.empty() ||
        !author.region.empty() || !author.website.empty() || !author.productLink.empty() || !logo.empty()) {
        ui << "UI_PAGE 20, -1, \"" << localized("Autoria") << "\"\n";
        if (!brand.empty()) {
            brandLine(ui,14,12,28);
            ui << "UI_OUTFIELD \"" << localized("Criado com") << " MagicObject\", 51, 17, 187, 22\n";
            donate(ui,246,15,706,localized("Doar"));
        }
        ui << "UI_STYLE 2, 1\nUI_OUTFIELD \"" << localized("Autoria do objeto")
           << "\", 14, 47, 260, 25\nUI_STYLE 0, 0\n";
        int y=78;
        if (!logo.empty()) {
            const auto& image=author.logo;
            const double scale=std::min(158./std::max(1,image.previewWidth),56./std::max(1,image.previewHeight));
            ui << "UI_PICT \"" << logo << "\", 14, " << y
               << ", " << std::max(1,int(image.previewWidth*scale)) << ", " << std::max(1,int(image.previewHeight*scale)) << "\n";
            y+=std::max(1,int(image.previewHeight*scale))+9;
        }
        const auto gdlText=[](const std::wstring& value) {
            std::wstring expression=L"\"";
            for (std::size_t i=0;i<value.size();++i) {
                const auto ch=value[i];
                if (ch==L'"')
                    expression+=L"\" + `\"` + \"";
                else if (ch==L'\\')
                    expression+=L"\\\\";
                else {
                    if (ch==L'>' && i>=2 && value[i-1]==L']' && value[i-2]==L']')
                        expression+=L"\" + \"";
                    expression+=ch<32 ? L' ' : ch;
                }
            }
            expression+=L'"';
            return Utf8(expression);
        };
        constexpr int labelX=14;
        const int valueX=labelX+70;
        const auto contact=[&](const char* label,const std::wstring& value) {
            if (value.empty())
                return;
            ui << "UI_OUTFIELD \"" << localized(label) << "\", " << labelX << ", " << y << ", 66, 19\n"
               << "UI_OUTFIELD " << gdlText(value) << ", " << valueX << ", " << y << ", " << 435-valueX
               << ", 21 UI_TOOLTIP " << gdlText(value) << '\n';
            y+=22;
        };
        const auto link=[&](const char* label,const std::wstring& url,int id) {
            if (url.empty()) return;
            ui << "UI_BUTTON UI_LINK, \"" << localized(label) << "\", " << labelX << ", " << y << ", 155, 20, " << id << ", "
               << gdlText(url) << "\n";
            y+=22;
        };
        contact("Nome",author.name);
        contact("E-mail",author.email);
        contact("Telefone",author.phone);
        contact("Região",author.region);
        link("Abrir site",websiteUrl,701);
        link("Abrir link do produto",productUrl,702);
    }
    script("UI",ui.str());
    if (!author.name.empty()) {
        xml << "<Copyright SectVersion=\"1\" SectionFlags=\"0\" SubIdent=\"0\">\n<Author>";
        for (const auto c : Utf8(author.name)) {
            if (c=='&') xml << "&amp;";
            else if (c=='<') xml << "&lt;";
            else if (c=='>') xml << "&gt;";
            else if (static_cast<unsigned char>(c)>=32) xml << c;
        }
        xml << "</Author>\n<License><Type></Type><Version></Version></License>\n</Copyright>\n";
    }
    const auto nativeText=[&](const char* tag,int version,const std::wstring& value) {
        if (value.empty()) return;
        auto text=Utf8(value);
        text.erase(std::remove_if(text.begin(),text.end(),[](char c) {
            return static_cast<unsigned char>(c)<32 && c!='\n' && c!='\t';
        }),text.end());
        for (auto at=text.find("]]>");at!=text.npos;at=text.find("]]>",at+15)) text.replace(at,3,"]]]]><![CDATA[>");
        xml << '<' << tag << " SectVersion=\"" << version << "\" SectionFlags=\"0\" SubIdent=\"0\">\n"
            << "<![CDATA[" << text << "]]>\n</" << tag << ">\n";
    };
    nativeText("Comment",20,author.description);
    nativeText("Keywords",1,author.keywords);
    if (!options.referencePng.empty()) xml << PictureSection(options.referencePng) << '\n';
    xml << "</Symbol>\n";
    return xml.str();
}

}

std::optional<fs::path> FindLibraryConverter(HWND owner)
{
    PWSTR folder = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramFiles, 0, nullptr, &folder))) {
        const auto base = fs::path(folder) / L"Graphisoft";
        CoTaskMemFree(folder);
        for (const auto* version : {L"Archicad 28", L"Archicad 29"}) {
            const auto candidate = base / version / L"LP_XMLConverter.exe";
            std::error_code error;
            if (fs::is_regular_file(candidate, error))
                return candidate;
        }
    }
    if (MessageBoxW(owner, L"Para trabalhar com GSM e LCF, localize o LP_XMLConverter.exe da Graphisoft. Deseja procurar agora?",
        L"Exportação para Archicad", MB_YESNO | MB_ICONINFORMATION) != IDYES)
        return std::nullopt;
    std::array<wchar_t, 32768> path{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = L"Conversor da Graphisoft (LP_XMLConverter.exe)\0LP_XMLConverter.exe\0";
    dialog.lpstrTitle = L"Localizar LP_XMLConverter.exe";
    dialog.lpstrFile = path.data();
    dialog.nMaxFile = static_cast<DWORD>(path.size());
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&dialog))
        return std::nullopt;
    const fs::path selected(path.data());
    if (_wcsicmp(selected.filename().c_str(), L"LP_XMLConverter.exe") != 0)
        throw std::runtime_error("Selecione o executável LP_XMLConverter.exe da Graphisoft.");
    return selected;
}


namespace {

struct Secret {
    std::wstring value;
    ~Secret() { SecureZeroMemory(value.data(),value.size()*sizeof(wchar_t)); }
};

std::wstring ReadControl(HWND dialog,int id)
{
    const auto field=GetDlgItem(dialog,id);
    const auto size=GetWindowTextLengthW(field);
    std::wstring text(size+1,L'\0');
    text.resize(GetWindowTextW(field,text.data(),size+1));
    return text;
}

HWND Field(HWND dialog,const wchar_t* kind,const wchar_t* text,DWORD style,int id,int x,int y,int w,int h)
{
    if (kind[0]==L'B') style=(style&~BS_TYPEMASK)|BS_OWNERDRAW;
    const auto field=CreateWindowExW(kind[0]==L'E' ? WS_EX_CLIENTEDGE : 0,kind,text,WS_CHILD|WS_VISIBLE|style,
        x,y,w,h,dialog,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    SendMessageW(field,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
    return field;
}

template<class T>
INT_PTR LibraryDialog(HWND owner,DLGPROC proc,T& data,short width=315,short height=244)
{
    struct Template { DLGTEMPLATE header; WORD menu,kind,title; };
    const Template dialog{{WS_POPUP|WS_SYSMENU|WS_CAPTION|DS_MODALFRAME|DS_CENTER,0,0,0,0,width,height},0,0,0};
    return DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&dialog.header,owner,proc,reinterpret_cast<LPARAM>(&data));
}

struct PasswordDialog {
    bool unlock=false;
    Secret answer;
    static INT_PTR CALLBACK Proc(HWND dialog,UINT message,WPARAM w,LPARAM l)
    {
        if (message==WM_INITDIALOG) {
            const auto self=reinterpret_cast<PasswordDialog*>(l);
            SetWindowLongPtrW(dialog,DWLP_USER,l);
            desktop::SetDialogTheme(dialog,desktop::OwnerDark(GetParent(dialog)));
            SetWindowTextW(dialog,self->unlock ? desktop::Tr(L"Desbloquear objeto Archicad") : desktop::Tr(L"Proteção do objeto Archicad"));
            RECT rect{};
            GetClientRect(dialog,&rect);
            const auto width=rect.right-40;
            Field(dialog,L"STATIC",desktop::Tr(L"Senha"),0,0,20,20,100,20);
            const auto pass=Field(dialog,L"EDIT",L"",ES_PASSWORD|ES_AUTOHSCROLL|WS_TABSTOP,210,20,40,width,27);
            SendMessageW(pass,EM_SETLIMITTEXT,16,0);
            if (!self->unlock) {
                Field(dialog,L"STATIC",desktop::Tr(L"Confirme a senha"),0,0,20,75,160,20);
                const auto repeat=Field(dialog,L"EDIT",L"",ES_PASSWORD|ES_AUTOHSCROLL|WS_TABSTOP,211,20,95,width,27);
                SendMessageW(repeat,EM_SETLIMITTEXT,16,0);
                Field(dialog,L"STATIC",desktop::Tr(L"Use de 1 a 16 caracteres ASCII sem espaços."),0,0,20,129,width,28);
            }
            const auto bottom=rect.bottom-42;
            Field(dialog,L"BUTTON",desktop::Tr(L"Cancelar"),WS_TABSTOP,IDCANCEL,rect.right-252,bottom,76,26);
            Field(dialog,L"BUTTON",self->unlock ? desktop::Tr(L"Desbloquear") : desktop::Tr(L"Confirmar proteção"),BS_DEFPUSHBUTTON|WS_TABSTOP,IDOK,rect.right-166,bottom,146,26);
            SetFocus(pass);
            return FALSE;
        }
        if (message==WM_DRAWITEM) {
            desktop::DialogButton(*reinterpret_cast<DRAWITEMSTRUCT*>(l),desktop::DialogDark(dialog),
                w==IDOK ? desktop::Icon::Lock : desktop::Icon::None,w==IDOK);
            return TRUE;
        }
        if (const auto styled=desktop::DialogPalette(dialog,message,w,l)) return styled;
        if (message==WM_CLOSE || (message==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
            EndDialog(dialog,IDCANCEL);
            return TRUE;
        }
        if (message!=WM_COMMAND || LOWORD(w)!=IDOK) return FALSE;
        const auto self=reinterpret_cast<PasswordDialog*>(GetWindowLongPtrW(dialog,DWLP_USER));
        Secret first{ReadControl(dialog,210)}, second{ReadControl(dialog,211)};
        if (!self->unlock && first.value!=second.value) {
            MessageBoxW(dialog,desktop::Tr(L"As senhas precisam ser iguais."),desktop::Tr(L"Proteção do objeto Archicad"),MB_ICONINFORMATION);
            return TRUE;
        }
        if (first.value.empty() || (!self->unlock && std::any_of(first.value.begin(),first.value.end(),[](auto c){return c<33 || c>126;}))) {
            MessageBoxW(dialog,desktop::Tr(L"Use de 1 a 16 caracteres ASCII sem espaços."),desktop::Tr(L"Proteção do objeto Archicad"),MB_ICONINFORMATION);
            return TRUE;
        }
        self->answer.value=std::move(first.value);
        EndDialog(dialog,IDOK);
        return TRUE;
    }
};

struct XmlBlock { std::size_t begin,end,content,contentEnd; };

std::optional<XmlBlock> Section(std::string_view xml,std::string_view tag)
{
    const auto begin=xml.find("\n<"+std::string(tag)+" ");
    if (begin==xml.npos) return std::nullopt;
    const auto content=xml.find('>',begin);
    const auto close="</"+std::string(tag)+">";
    const auto contentEnd=xml.find("\n"+close,content);
    if (content==xml.npos || contentEnd==xml.npos) return std::nullopt;
    return XmlBlock{begin+1,contentEnd+1+close.size(),content+1,contentEnd};
}

std::string DecodedField(std::string text)
{
    const std::pair<const char*,const char*> entities[]={{"&lt;","<"},{"&gt;",">"},{"&quot;","\""},{"&apos;","'"},{"&amp;","&"}};
    for (const auto& [encoded,decoded] : entities)
        for (auto pos=text.find(encoded);pos!=text.npos;pos=text.find(encoded,pos+1))
            text.replace(pos,std::strlen(encoded),decoded);
    return text;
}

std::string EncodedField(const std::wstring& field)
{
    std::string value;
    for (const auto c : Utf8(field)) {
        if (c=='&') value+="&amp;";
        else if (c=='<') value+="&lt;";
        else if (c=='>') value+="&gt;";
        else if (static_cast<unsigned char>(c)>=32 || c=='\n' || c=='\r' || c=='\t') value+=c;
    }
    return value;
}

std::wstring ReadSection(std::string_view xml,std::string_view tag)
{
    const auto section=Section(xml,tag);
    if (!section) return {};
    auto text=xml.substr(section->content,section->contentEnd-section->content);
    const auto at=text.find("<![CDATA[");
    const auto end=text.rfind("]]>");
    if (at!=text.npos && end!=text.npos && end>=at+9) {
        auto result=std::string(text.substr(at+9,end-at-9));
        constexpr std::string_view split="]]]]><![CDATA[>";
        for (auto pos=result.find(split);pos!=result.npos;pos=result.find(split,pos+3))
            result.replace(pos,split.size(),"]]>");
        return FromUtf8(result);
    }
    const auto first=text.find_first_not_of(" \r\n\t");
    const auto last=text.find_last_not_of(" \r\n\t");
    return first==text.npos ? L"" : FromUtf8(DecodedField(std::string(text.substr(first,last-first+1))));
}

void ChangeSection(std::string& xml,std::string_view tag,const std::string& body)
{
    const auto section=Section(xml,tag);
    if (section) xml.replace(section->begin,section->end-section->begin,body);
    else if (!body.empty()) {
        const auto end=xml.rfind("</Symbol>");
        if (end==xml.npos) throw std::runtime_error("O conversor não produziu um objeto GDL editável.");
        xml.insert(end,body+"\n");
    }
}

std::vector<char> PreviewPicture(std::string_view xml)
{
    const auto picture=Section(xml,"Picture");
    if (!picture) return {};
    auto payload=xml.substr(picture->content,picture->contentEnd-picture->content);
    const auto first=payload.find("<![CDATA[");
    const auto last=payload.rfind("]]>");
    if (first==payload.npos || last==payload.npos || last<first+9) return {};
    const auto hex=[](char c) {
        if (c>='0' && c<='9') return c-'0';
        if (c>='A' && c<='F') return c-'A'+10;
        if (c>='a' && c<='f') return c-'a'+10;
        return -1;
    };
    auto high=-1;
    std::vector<char> bytes;
    for (const auto c : payload.substr(first+9,last-first-9)) {
        const auto digit=hex(c);
        if (digit<0) continue;
        if (high<0) high=digit;
        else {
            bytes.push_back(static_cast<char>(high*16+digit));
            high=-1;
        }
    }
    const auto separator=std::find(bytes.begin(),bytes.end(),'\0');
    return separator==bytes.end() ? std::vector<char>{} : std::vector<char>(separator+1,bytes.end());
}

struct NativeFields {
    std::wstring author, description, keywords;
    claro::Surface preview;
};

NativeFields ReadNativeFields(const std::string& xml)
{
    NativeFields fields;
    if (const auto copyright=Section(xml,"Copyright")) {
        const auto begin=xml.find("<Author>",copyright->content);
        const auto end=xml.find("</Author>",begin);
        if (begin<end && end<copyright->contentEnd)
            fields.author=FromUtf8(DecodedField(xml.substr(begin+8,end-begin-8)));
    }
    fields.description=ReadSection(xml,"Comment");
    fields.keywords=ReadSection(xml,"Keywords");
    fields.preview=claro::DecodeProjectImage(PreviewPicture(xml));
    return fields;
}

std::string PictureSection(const std::vector<char>& png)
{
    if (png.empty()) return {};
    const std::string mime("image/png\0",10);
    std::ostringstream picture;
    picture << "<Picture MIME=\"image/png\" SectVersion=\"19\" SectionFlags=\"0\" SubIdent=\"0\" length_in_bytes=\""
        << mime.size()+png.size() << "\" platform=\"Win\">\n<![CDATA[\n";
    constexpr char hex[]="0123456789ABCDEF";
    int column=0;
    const auto emit=[&](unsigned char byte) {
        picture << hex[byte>>4] << hex[byte&15];
        if (++column==32) { picture << '\n'; column=0; }
    };
    for (const auto byte : mime) emit(byte);
    for (const auto byte : png) emit(byte);
    picture << "\n]]>\n</Picture>";
    return picture.str();
}

void SetNativeFields(std::string& xml,const NativeFields& fields,bool changePicture)
{
    const auto author=EncodedField(fields.author);
    if (const auto copyright=Section(xml,"Copyright")) {
        const auto first=xml.find("<Author>",copyright->content);
        const auto last=xml.find("</Author>",first);
        if (first<last && last<copyright->contentEnd)
            xml.replace(first+8,last-first-8,author);
        else if (!author.empty()) xml.insert(copyright->content,"\n<Author>"+author+"</Author>");
    } else if (!author.empty()) {
        ChangeSection(xml,"Copyright","<Copyright SectVersion=\"1\" SectionFlags=\"0\" SubIdent=\"0\">\n<Author>"+
            author+"</Author>\n<License><Type></Type><Version></Version></License>\n</Copyright>");
    }
    const auto assign=[&](std::string tag,int version,const std::wstring& value) {
        auto text=Utf8(value);
        text.erase(std::remove_if(text.begin(),text.end(),[](char c) {
            return static_cast<unsigned char>(c)<32 && c!='\n' && c!='\t';
        }),text.end());
        for (auto pos=text.find("]]>");pos!=text.npos;pos=text.find("]]>",pos+15))
            text.replace(pos,3,"]]]]><![CDATA[>");
        ChangeSection(xml,tag,value.empty() ? "" : "<"+tag+" SectVersion=\""+std::to_string(version)+
            "\" SectionFlags=\"0\" SubIdent=\"0\">\n<![CDATA["+text+"]]>\n</"+tag+">");
    };
    assign("Comment",20,fields.description);
    assign("Keywords",1,fields.keywords);
    if (changePicture) ChangeSection(xml,"Picture",PictureSection(fields.preview.png));
}


std::optional<claro::ImportedSource> ReadStaticLibrary(std::string_view xml,
    const fs::path& part,const fs::path& source,const NativeFields& metadata)
{
    using namespace claro;
    const auto content=[](std::string_view data,std::string_view tag) -> std::string_view {
        const auto section=Section(data,tag);
        if (!section) return {};
        auto body=data.substr(section->content,section->contentEnd-section->content);
        const auto start=body.find("<![CDATA[");
        const auto end=body.rfind("]]>");
        if (start==body.npos || end==body.npos || end<start+9) return {};
        return body.substr(start+9,end-start-9);
    };
    const auto script=content(xml,"Script_3D");
    const auto standard=script.find("IF oo_simple THEN\n");
    const auto legacy=script.find("IF GLOB_VIEW_TYPE = 5 OR GLOB_PREVIEW_MODE = 1 THEN\n");
    const auto branch=standard!=script.npos ? standard : legacy;
    if (branch==script.npos || xml.find("Name=\"oo_symbol_2d\"")==xml.npos ||
        xml.find("Name=\"oo_pivot\"")==xml.npos || script.find("\nELSE\nBASE\n",branch)==script.npos)
        return std::nullopt;
    Model model;
    model.sourceFormat=L"Archicad";
    model.sourceUnit=L"metros";
    model.sourceMetersPerUnit=1.;
    model.sourceExtension=source.extension().wstring();
    const auto numberList=[](std::string value) {
        std::replace(value.begin(),value.end(),',',' ');
        std::istringstream stream(value);
        stream.imbue(std::locale::classic());
        std::vector<double> numbers;
        for (double number; stream>>number;) {
            if (!std::isfinite(number)) throw std::runtime_error("Coordenada inválida no objeto Archicad.");
            numbers.push_back(number);
        }
        return numbers;
    };
    const auto integer=[](double value) {
        if (value<=-2147483648. || value>2147483647. || value!=std::trunc(value))
            throw std::runtime_error("Índice inválido no objeto Archicad.");
        return static_cast<int>(value);
    };
    const auto materialSuffix=[&](std::string_view value) {
        const auto end=value.find_first_of("\" \t");
        const auto digits=value.substr(0,end);
        if (digits.empty() || digits.size()>10 ||
            std::any_of(digits.begin(),digits.end(),[](char c){return c<'0' || c>'9';}))
            throw std::runtime_error("Material incompatível no objeto Archicad.");
        return integer(std::stod(std::string(digits)));
    };

    std::istringstream materials(std::string(script.substr(0,branch)));
    std::map<int,std::string> textures;
    for (std::string line;std::getline(materials,line);) {
        if (line.rfind("DEFINE TEXTURE \"oo_img_",0)==0) {
            const auto id=materialSuffix(std::string_view(line).substr(23));
            const auto end=line.find('"',23), start=line.find('"',end+1);
            const auto close=line.find('"',start+1);
            if (end==line.npos || start==line.npos || close==line.npos) continue;
            const auto filename=line.substr(start+1,close-start-1);
            const auto path=fs::u8path(filename);
            if (path.has_parent_path() || path.has_root_path() || path.filename()!=path) continue;
            textures.emplace(id,filename);
            auto& surface=model.colors[id];
            const auto args=numberList(line.substr(close+1));
            if (args.size()>=3) {
                surface.width=args[0]; surface.height=args[1]; surface.textureMask=integer(args[2]);
            }
        } else if (line.rfind("DEFINE MATERIAL \"oo_src_",0)==0) {
            const auto id=materialSuffix(std::string_view(line).substr(24));
            const auto end=line.find('"',24);
            if (end==line.npos) continue;
            const auto args=numberList(line.substr(end+1));
            if (args.size()<4) continue;
            auto& surface=model.colors[id];
            surface.r=args[1]; surface.g=args[2]; surface.b=args[3];
        }
    }
    for (const auto& [id,filename] : textures) {
        auto& surface=model.colors[id];
        auto image=ReadTexture(part.parent_path()/fs::u8path(filename));
        surface.png=std::move(image.png);
        surface.preview=std::move(image.preview);
        surface.previewWidth=image.previewWidth;
        surface.previewHeight=image.previewHeight;
        surface.mipmaps=std::move(image.mipmaps);
        surface.textured=!surface.png.empty();
        surface.externalTexture=filename;
    }

    const auto full=script.find("\nELSE\nBASE\n",branch)+6;
    const auto end=script.rfind("\nENDIF\nDEL 8");
    if (end==script.npos || end<=full) return std::nullopt;
    std::istringstream geometry(std::string(script.substr(full,end-full)));
    struct MeshEdge { unsigned start,end; };
    std::vector<MeshEdge> edges;
    Piece piece;
    int material=0;
    const auto invalid=[]() { throw std::runtime_error("O corpo estático do objeto Archicad não pôde ser reconstruído."); };
    for (std::string line;std::getline(geometry,line);) {
        if (line=="BASE") {
            if (!piece.vertices.empty()) invalid();
            edges.clear();
        } else if (line.rfind("VERT ",0)==0) {
            const auto values=numberList(line.substr(5));
            if (values.size()!=3) invalid();
            piece.vertices.push_back({values[0],values[1],values[2]});
        } else if (line.rfind("EDGE ",0)==0) {
            const auto values=numberList(line.substr(5));
            if (values.size()<2) invalid();
            const auto a=integer(values[0]), b=integer(values[1]);
            if (a<1 || b<1 || std::size_t(a)>piece.vertices.size() || std::size_t(b)>piece.vertices.size()) invalid();
            edges.push_back({static_cast<unsigned>(a-1),static_cast<unsigned>(b-1)});
        } else if (line.rfind("IF oo_do_",0)==0) {
            material=materialSuffix(std::string_view(line).substr(9));
        } else if (line.rfind("PGON ",0)==0 || line.rfind("PGON{3} ",0)==0) {
            Triangle face{};
            face.mapped=line[4]=='{';
            const auto values=numberList(line.substr(face.mapped ? 8 : 5));
            if (values.size()!=(face.mapped ? 14 : 6) || values[0]!=3) invalid();
            std::array<unsigned,3> endpoint{};
            for (int i=0;i<3;++i) {
                const auto position=face.mapped ? 5+i*3 : 3+i;
                const auto edge=integer(values[position]);
                if (!edge || static_cast<std::size_t>(std::abs(edge))>edges.size()) invalid();
                const auto& definition=edges[std::abs(edge)-1];
                face.v[i]=edge>0 ? definition.start : definition.end;
                endpoint[i]=edge>0 ? definition.end : definition.start;
                if (face.mapped) face.uv[i]={values[position+1],values[position+2]};
            }
            if (endpoint[0]!=face.v[1] || endpoint[1]!=face.v[2] || endpoint[2]!=face.v[0]) invalid();
            face.material=material;
            piece.faces.push_back(face);
            model.colors.try_emplace(material);
        } else if (line=="BODY -1") {
            if (piece.faces.empty()) invalid();
            piece.sourceObject=static_cast<unsigned>(model.pieces.size()+1);
            model.pieces.push_back(std::move(piece));
            piece={};
        }
    }
    if (!piece.vertices.empty() || model.pieces.empty()) invalid();

    const auto ui=content(xml,"Script_UI");
    const auto metadataPage=ui.find("\nUI_PAGE 20, -1, ");
    auto state=std::make_shared<ProjectSettings>();
    state->source=source;
    state->detail=0;
    state->name=part.stem().wstring();
    state->dimensions=Dimensions(Measure(model.pieces));
    state->author.name=metadata.author;
    state->author.description=metadata.description;
    state->author.keywords=metadata.keywords;
    state->reference=metadata.preview;
    const auto firstString=[](std::string_view row,bool last=false) -> std::string {
        if (last) {
            const auto end=row.rfind('"');
            if (end==row.npos) return {};
            const auto start=row.rfind('"',end-1);
            return start==row.npos ? "" : std::string(row.substr(start+1,end-start-1));
        }
        const auto start=row.find('"');
        if (start==row.npos) return {};
        const auto end=row.find('"',start+1);
        return end==row.npos ? "" : std::string(row.substr(start+1,end-start-1));
    };
    if (metadataPage!=ui.npos) {
        std::istringstream fields(std::string(ui.substr(metadataPage+1)));
        std::wstring* contact=nullptr;
        for (std::string row; std::getline(fields,row);) {
            if (row.rfind("UI_PICT ",0)==0) {
                const auto logo=fs::u8path(firstString(row));
                if (!logo.empty() && !logo.has_parent_path() && !logo.has_root_path())
                    state->author.logo=ReadReference(part.parent_path()/logo);
            } else if (row.rfind("UI_OUTFIELD ",0)==0) {
                const auto value=FromUtf8(firstString(row));
                if (contact) { *contact=value; contact=nullptr; }
                else if ((value==L"Nome" || value==L"Name" || value==L"Nombre") && state->author.name.empty()) contact=&state->author.name;
                else if (value==L"E-mail" || value==L"Email" || value==L"Correo") contact=&state->author.email;
                else if (value==L"Telefone" || value==L"Phone" || value==L"Teléfono") contact=&state->author.phone;
                else if (value==L"Região" || value==L"Region" || value==L"Región") contact=&state->author.region;
            } else if (row.rfind("UI_BUTTON UI_LINK",0)==0) {
                if (row.find(", 701, ")!=row.npos) state->author.website=FromUtf8(firstString(row,true));
                if (row.find(", 702, ")!=row.npos) state->author.productLink=FromUtf8(firstString(row,true));
            }
        }
    }

    std::istringstream drawings(std::string(content(xml,"Script_2D")));
    Symbols symbols;
    SymbolFills coverage;
    std::optional<FillPolygon> polygon;
    std::vector<Point2> ring;
    int view=0;
    for (std::string line;std::getline(drawings,line);) {
        if (polygon && line.rfind("  ",0)==0) {
            const auto row=numberList(line);
            if (row.size()==3) {
                if (row[2]==-1.) {
                    if (ring.size()>=3) polygon->push_back(std::move(ring));
                    ring.clear();
                } else ring.push_back({row[0],row[1]});
                continue;
            }
        }
        if (polygon) {
            if (!polygon->empty() && ring.empty()) coverage[view].push_back(std::move(*polygon));
            polygon.reset();
            ring.clear();
        }
        if (line.rfind("POLY2_B ",0)==0 &&
            (line.find("oo_cover_pen")!=line.npos || line.find("oo_fill_foreground")!=line.npos)) {
            polygon.emplace();
            continue;
        }
        if (line.rfind("POLY2_ ",0)==0) {
            const auto points=numberList(line.substr(7));
            if (points.size()>=11 && points.size()==2+3*std::size_t(integer(points[0])) && points[1]==6.) {
                const auto count=integer(points[0]);
                const auto group=state->drawingGroup++;
                for (int i=0;i<count;++i) {
                    const auto a=2+3*i,b=2+3*((i+1)%count);
                    symbols[view].push_back({{points[a],points[a+1]},{points[b],points[b+1]},group,-1,true,false,true});
                }
            }
        } else if (line=="IF oo_symbol_2d = 1 THEN") view=1;
        else if (line=="IF oo_symbol_2d = 2 THEN") view=2;
        else if (line=="DEL 3") view=0;
        else if (line.rfind("LINE2 ",0)==0) {
            const auto points=numberList(line.substr(6));
            if (points.size()==4) symbols[view].push_back({{points[0],points[1]},{points[2],points[3]}});
        }
    }
    if (polygon && !polygon->empty() && ring.empty()) coverage[view].push_back(std::move(*polygon));
    for (int i=0;i<3;++i) {
        const auto key=std::pair{0,static_cast<Symbol>(i)};
        if (!symbols[i].empty()) state->drawings[key].push_back(std::move(symbols[i]));
        if (!coverage[i].empty() && state->drawings.count(key))
            state->coverage.emplace(key,std::make_pair(1,std::move(coverage[i])));
    }

    return ImportedSource{source,std::move(model),std::move(state)};
}


struct MetadataDialog {
    NativeFields fields;
    std::wstring title;
    bool changePicture=false, locked=false;
    Secret unlockPassword;
    static INT_PTR CALLBACK Proc(HWND dialog,UINT msg,WPARAM w,LPARAM l)
    {
        if (msg==WM_INITDIALOG) {
            const auto self=reinterpret_cast<MetadataDialog*>(l);
            SetWindowLongPtrW(dialog,DWLP_USER,l);
            desktop::SetDialogTheme(dialog,desktop::OwnerDark(GetParent(dialog)));
            SetWindowTextW(dialog,self->locked ? desktop::Tr(L"Desbloquear objeto Archicad") : desktop::Tr(L"Metadata · Objeto Archicad"));
            RECT r{}; GetClientRect(dialog,&r);
            auto width=r.right-40;
            if (self->locked) {
                Field(dialog,L"BUTTON",desktop::Tr(L"Arquivo protegido"),WS_TABSTOP|BS_OWNERDRAW,218,20,16,width,34);
                Field(dialog,L"STATIC",self->title.c_str(),SS_ENDELLIPSIS,0,20,61,width,24);
                Field(dialog,L"STATIC",desktop::Tr(L"Senha do objeto"),0,0,20,96,width,21);
                const auto password=Field(dialog,L"EDIT",L"",WS_TABSTOP|ES_PASSWORD|ES_AUTOHSCROLL,220,20,119,width,28);
                SendMessageW(password,EM_SETLIMITTEXT,16,0);
                Field(dialog,L"BUTTON",desktop::Tr(L"Cancelar"),WS_TABSTOP,IDCANCEL,r.right-232,r.bottom-45,95,31);
                Field(dialog,L"BUTTON",desktop::Tr(L"Desbloquear"),WS_TABSTOP,IDOK,r.right-128,r.bottom-45,108,31);
                SendMessageW(dialog,DM_SETDEFID,IDOK,0);
                SetFocus(password);
                return FALSE;
            }
            Field(dialog,L"STATIC",self->title.c_str(),SS_ENDELLIPSIS,0,20,12,width,24);
            Field(dialog,L"STATIC",desktop::Tr(L"Autor ou estúdio"),0,0,20,40,width,20);
            Field(dialog,L"EDIT",self->fields.author.c_str(),ES_AUTOHSCROLL|WS_TABSTOP,210,20,60,width,24);
            Field(dialog,L"STATIC",desktop::Tr(L"Descrição"),0,0,20,89,width,20);
            Field(dialog,L"EDIT",self->fields.description.c_str(),ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|WS_TABSTOP,211,20,109,width,42);
            Field(dialog,L"STATIC",desktop::Tr(L"Palavras-chave"),0,0,20,155,width,20);
            Field(dialog,L"EDIT",self->fields.keywords.c_str(),ES_AUTOHSCROLL|WS_TABSTOP,212,20,175,width,24);
            Field(dialog,L"STATIC",self->fields.preview.png.empty() ? desktop::Tr(L"Sem imagem de prévia") : desktop::Tr(L"Imagem de prévia incorporada"),
                0,216,20,208,width,20);
            Field(dialog,L"BUTTON",desktop::Tr(L"Substituir…"),WS_TABSTOP,213,20,230,93,24);
            Field(dialog,L"BUTTON",desktop::Tr(L"Remover imagem"),WS_TABSTOP,214,120,230,111,24);
            Field(dialog,L"BUTTON",desktop::Tr(L"Salvar imagem…"),WS_TABSTOP,215,238,230,111,24);
            EnableWindow(GetDlgItem(dialog,214),!self->fields.preview.png.empty());
            EnableWindow(GetDlgItem(dialog,215),!self->fields.preview.png.empty());
            const auto bottom=r.bottom-33;
            Field(dialog,L"BUTTON",desktop::Tr(L"Limpar metadata"),WS_TABSTOP,217,20,bottom,110,24);
            Field(dialog,L"BUTTON",desktop::Tr(L"Cancelar"),WS_TABSTOP,IDCANCEL,r.right-222,bottom,90,24);
            Field(dialog,L"BUTTON",desktop::Tr(L"Salvar cópia…"),BS_DEFPUSHBUTTON|WS_TABSTOP,IDOK,r.right-124,bottom,104,24);
            SendMessageW(dialog,DM_SETDEFID,IDOK,0);
            return TRUE;
        }
        const auto self=reinterpret_cast<MetadataDialog*>(GetWindowLongPtrW(dialog,DWLP_USER));
        if (!self) return FALSE;
        if (msg==WM_DRAWITEM) {
            desktop::DialogButton(*reinterpret_cast<DRAWITEMSTRUCT*>(l),desktop::DialogDark(dialog),
                w==218 ? desktop::Icon::Lock : w==217 ? desktop::Icon::Trash : desktop::Icon::None,w==IDOK);
            return TRUE;
        }
        if (const auto styled=desktop::DialogPalette(dialog,msg,w,l)) return styled;
        if (msg==WM_PAINT && !self->fields.preview.preview.empty()) {
            PAINTSTRUCT paint{};
            const auto dc=BeginPaint(dialog,&paint);
            auto& image=self->fields.preview;
            RECT r{}; GetClientRect(dialog,&r);
            constexpr auto top=260;
            const auto available=r.bottom-top-45;
            if (available>0) {
                const auto scale=std::min(140./image.previewWidth,double(available)/image.previewHeight);
                BITMAPINFO bitmap{};
                bitmap.bmiHeader={sizeof(BITMAPINFOHEADER),image.previewWidth,-image.previewHeight,1,32,BI_RGB};
                StretchDIBits(dc,20,top,std::max(1,int(image.previewWidth*scale)),std::max(1,int(image.previewHeight*scale)),
                    0,0,image.previewWidth,image.previewHeight,image.preview.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
            }
            EndPaint(dialog,&paint);
            return TRUE;
        }
        if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
            EndDialog(dialog,IDCANCEL);
            return TRUE;
        }
        if (msg!=WM_COMMAND) return FALSE;
        if (LOWORD(w)==IDOK || LOWORD(w)==218) {
            if (self->locked) {
                if (LOWORD(w)==IDOK) self->unlockPassword.value=ReadControl(dialog,220);
                EndDialog(dialog,IDRETRY);
                return TRUE;
            }
            self->fields.author=ReadControl(dialog,210);
            self->fields.description=ReadControl(dialog,211);
            self->fields.keywords=ReadControl(dialog,212);
            EndDialog(dialog,IDOK);
            return TRUE;
        }
        if (LOWORD(w)==217) {
            for (const int id : {210,211,212}) SetDlgItemTextW(dialog,id,L"");
            return TRUE;
        }
        if (LOWORD(w)==213 || LOWORD(w)==214) {
            if (LOWORD(w)==213) {
                const auto file=claro::AskReferencePath(dialog);
                if (!file) return TRUE;
                auto image=claro::ReadReference(*file);
                if (image.png.empty()) {
                    MessageBoxW(dialog,L"Não foi possível abrir a imagem.",desktop::Tr(L"Metadata"),MB_ICONWARNING);
                    return TRUE;
                }
                self->fields.preview=std::move(image);
            } else self->fields.preview={};
            self->changePicture=true;
            const bool has=!self->fields.preview.preview.empty();
            SetDlgItemTextW(dialog,216,has ? desktop::Tr(L"Imagem de prévia incorporada") : desktop::Tr(L"Sem imagem de prévia"));
            EnableWindow(GetDlgItem(dialog,214),has);
            EnableWindow(GetDlgItem(dialog,215),has);
            InvalidateRect(dialog,nullptr,TRUE);
            return TRUE;
        }
        if (LOWORD(w)==215 && !self->fields.preview.png.empty()) {
            wchar_t path[4096]=L"Imagem do objeto.png";
            OPENFILENAMEW save{sizeof(save)};
            save.hwndOwner=dialog; save.lpstrFile=path; save.nMaxFile=4096;
            save.lpstrFilter=L"Imagem PNG\0*.png\0"; save.lpstrDefExt=L"png";
            save.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR;
            if (GetSaveFileNameW(&save)) {
                try { Write(path,{self->fields.preview.png.data(),self->fields.preview.png.size()}); }
                catch (const std::exception& error) {
                    MessageBoxW(dialog,FromUtf8(error.what()).c_str(),desktop::Tr(L"Salvar imagem"),MB_ICONWARNING);
                }
            }
            return TRUE;
        }
        return FALSE;
    }
};
}
std::optional<std::wstring> AskLibraryPassword(HWND owner,bool unlock)
{
    PasswordDialog dialog{unlock};
    if (LibraryDialog(owner,PasswordDialog::Proc,dialog,208,unlock ? 64 : 102)!=IDOK) return std::nullopt;
    return std::move(dialog.answer.value);
}

std::optional<claro::ImportedSource> EditLibraryMetadata(HWND owner,const fs::path& source)
{
    const auto converter=FindLibraryConverter(owner);
    if (!converter) return std::nullopt;
    const bool container=_wcsicmp(source.extension().c_str(),L".lcf")==0;
    const auto workspace=fs::temp_directory_path()/(L"MagicObejct-Metadata-"+NewGuid());
    if (!fs::create_directory(workspace)) throw std::runtime_error("Falha ao preparar a cópia temporária da biblioteca.");
    struct Cleanup {
        const fs::path& folder;
        ~Cleanup() { std::error_code error; fs::remove_all(folder,error); }
    } cleanup{workspace};
    const auto extraction=workspace/L"Biblioteca";
    auto part=source;
    auto packRoot=extraction;
    if (container) {
        fs::create_directory(extraction);
        RunConverter(*converter,L"extractcontainer",{source.wstring(),extraction.wstring()});
        std::vector<fs::path> parts;
        for (const auto& entry : fs::recursive_directory_iterator(extraction))
            if (entry.is_regular_file() && _wcsicmp(entry.path().extension().c_str(),L".gsm")==0)
                parts.push_back(entry.path());
        if (parts.empty()) throw std::runtime_error("Nenhum objeto GSM foi encontrado no LCF.");
        auto root=fs::directory_iterator(extraction);
        if (root->is_directory()) {
            const auto child=root->path();
            if (++root==fs::directory_iterator()) packRoot=child;
        }
        part=parts.front();
        if (parts.size()>1) {
            std::vector<wchar_t> path(32768,L'\0');
            OPENFILENAMEW open{sizeof(open)};
            open.hwndOwner=owner; open.lpstrFile=path.data(); open.nMaxFile=static_cast<DWORD>(path.size());
            const auto initial=part.parent_path().wstring();
            open.lpstrInitialDir=initial.c_str();
            open.lpstrTitle=L"Selecione o objeto GSM dentro da biblioteca extraída";
            open.lpstrFilter=L"Objeto Archicad\0*.gsm\0";
            open.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
            if (!GetOpenFileNameW(&open)) return std::nullopt;
            const auto requested=fs::canonical(path.data());
            const auto match=std::find_if(parts.begin(),parts.end(),[&](const auto& p) {
                return _wcsicmp(fs::canonical(p).c_str(),requested.c_str())==0;
            });
            if (match==parts.end()) throw std::runtime_error("Selecione um objeto que pertença à biblioteca aberta.");
            part=*match;
        }
    }
    const auto xmlPath=workspace/L"objeto.xml";
    const auto args={part.wstring(),xmlPath.wstring()};
    std::string diagnostic;
    RunConverter(*converter,L"libpart2xml",args,{}, {},false,&diagnostic);
    if (!fs::is_regular_file(xmlPath) &&
        diagnostic.find("Could not decrypt")==diagnostic.npos && diagnostic.find("wrong password")==diagnostic.npos)
        throw std::runtime_error("O conversor não conseguiu ler o GSM. Verifique a versão do arquivo e do Archicad.");
    Secret password;
    while (!fs::is_regular_file(xmlPath)) {
        MetadataDialog locked{{},part.stem().wstring(),false,true};
        if (LibraryDialog(owner,MetadataDialog::Proc,locked,280,143)!=IDRETRY) return std::nullopt;
        SecureZeroMemory(password.value.data(),password.value.size()*sizeof(wchar_t));
        password.value.clear();
        if (locked.unlockPassword.value.empty()) {
            auto input=AskLibraryPassword(owner,true);
            if (!input) return std::nullopt;
            password.value=std::move(*input);
        } else password.value=std::move(locked.unlockPassword.value);
        RunConverter(*converter,L"libpart2xml",args,password.value);
        if (!fs::is_regular_file(xmlPath))
            MessageBoxW(owner,L"O conversor não abriu o objeto. Verifique a senha e a versão do arquivo.",
                desktop::Tr(L"Arquivo protegido"),MB_ICONWARNING);
    }
    std::ifstream stream(xmlPath,std::ios::binary);
    if (!stream) throw std::runtime_error("O conversor não abriu o objeto. Verifique a senha e a versão do arquivo.");
    std::string xml((std::istreambuf_iterator<char>(stream)),{});
    stream.close();
    MetadataDialog dialog{ReadNativeFields(xml),part.stem().wstring()};
    std::optional<claro::ImportedSource> editable;
    try { editable=ReadStaticLibrary(xml,part,source,dialog.fields); }
    catch (const std::exception& error) {
        MessageBoxW(owner,FromUtf8(error.what()).c_str(),L"Geometria do objeto Archicad",MB_ICONWARNING);
    }
    if (editable) return editable;
    const auto updated=LibraryDialog(owner,MetadataDialog::Proc,dialog);
    if (updated!=IDOK) return std::nullopt;
    auto copyName=source.stem().wstring()+L" - metadata"+source.extension().wstring();
    copyName.resize(32768,L'\0');
    const auto destinationFolder=source.parent_path().wstring();
    OPENFILENAMEW save{sizeof(save)};
    save.hwndOwner=owner; save.lpstrFile=copyName.data(); save.nMaxFile=static_cast<DWORD>(copyName.size());
    save.lpstrInitialDir=destinationFolder.c_str();
    save.lpstrFilter=container ? L"Biblioteca Archicad\0*.lcf\0" : L"Objeto Archicad\0*.gsm\0";
    save.lpstrDefExt=container ? L"lcf" : L"gsm";
    save.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_OVERWRITEPROMPT;
    if (!GetSaveFileNameW(&save)) return std::nullopt;
    const auto target=fs::path(copyName.c_str());
    if (_wcsicmp(target.c_str(),source.c_str())==0)
        throw std::runtime_error("Escolha outro nome para preservar o arquivo original.");
    if (!container && _wcsicmp(target.parent_path().c_str(),source.parent_path().c_str())!=0)
        throw std::runtime_error("Salve a cópia GSM na pasta original para preservar os vínculos dos arquivos de apoio.");
    SetNativeFields(xml,dialog.fields,dialog.changePicture);
    Write(xmlPath,xml);
    const auto compiled=workspace/L"Editado.gsm";
    CompileObject(*converter,xmlPath,compiled,password.value);
    if (container) {
        fs::copy_file(compiled,part,fs::copy_options::overwrite_existing);
        const auto result=claro::PackLcf(*converter,packRoot,workspace/L"Empacotado.lcf",target);
        if (result!=ERROR_SUCCESS) throw std::runtime_error("Falha ao gravar a cópia LCF.");
    } else if (!MoveFileExW(compiled.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_COPY_ALLOWED|MOVEFILE_WRITE_THROUGH)) {
        throw std::runtime_error("Falha ao gravar a cópia GSM.");
    }
    MessageBoxW(owner,target.c_str(),L"Cópia com metadata salva",MB_ICONINFORMATION);
    return std::nullopt;
}


void SaveLibraryObject(const fs::path& converter, const fs::path& destination, const claro::Choices& options,
    const claro::Model& model, bool container,std::wstring_view password)
{
    if (options.pieces.empty() || claro::Count(options.pieces) == 0)
        throw std::runtime_error("O modelo não contém triângulos para salvar.");
    const auto guid = NewGuid();
    const auto workspace = fs::temp_directory_path() / (L"MagicObejct-LCF-" + guid);
    if (!fs::create_directory(workspace))
        throw std::runtime_error("Não foi possível criar a pasta temporária da biblioteca.");
    struct Cleanup {
        const fs::path& folder;
        ~Cleanup() { std::error_code error; fs::remove_all(folder, error); }
    } cleanup{workspace};

    const auto library = workspace / L"Biblioteca";
    fs::create_directory(library);
    std::set<int> used;
    for (const auto& piece : options.pieces)
        for (const auto& face : piece.faces)
            used.insert(face.material);
    std::map<int, claro::Surface> surfaces;
    const auto suffix = fs::path(guid.substr(0, 8)).u8string();
    for (const auto id : used) {
        const auto entry = model.colors.find(id);
        auto& surface = surfaces[id];
        if (entry == model.colors.end())
            continue;
        const auto& original = entry->second;
        surface.name=original.name;
        surface.r = original.r;
        surface.g = original.g;
        surface.b = original.b;
        surface.width = original.width;
        surface.height = original.height;
        surface.textureMask = original.textureMask;
        if (!original.png.empty()) {
            surface.picture = "mo_" + suffix + "_" + std::to_string(id) + ".png";
            Write(library / fs::u8path(surface.picture), {original.png.data(), original.png.size()});
        }
    }
    const auto xml = workspace / L"objeto.xml";
    std::string logo,presentationLogo;
    int presentationWidth=0,presentationHeight=0;
    if (!options.author.logo.png.empty()) {
        logo="mo_"+suffix+"_autor.png";
        Write(library / fs::u8path(logo),{options.author.logo.png.data(),options.author.logo.png.size()});
        // UI_PICT_BUTTON clips to the button rectangle instead of scaling the source PNG.
        const auto fitted=claro::FitReferenceImage(options.author.logo.png,196,188);
        if (!fitted.png.empty() && fitted.previewWidth && fitted.previewHeight) {
            presentationLogo="mo_"+suffix+"_apresentacao.png";
            presentationWidth=fitted.previewWidth;
            presentationHeight=fitted.previewHeight;
            Write(library/fs::u8path(presentationLogo),{fitted.png.data(),fitted.png.size()});
        }
    }
    const auto symbols="mo_"+suffix+"_simbolos.png";
    SaveSymbolSheet(library/fs::u8path(symbols),options.symbols);
    const auto brand="mo_"+suffix+"_marca.png";
    {
        constexpr int size=96;
        claro::Canvas stamp(size,size);
        stamp.pixels=desktop::MarkPixels(size);
        if (stamp.pixels.empty()) throw std::runtime_error("Não foi possível preparar a marca do objeto.");
        const auto png=claro::EncodeReferenceCanvas(stamp,true);
        if (png.empty()) throw std::runtime_error("Não foi possível gravar a marca do objeto.");
        Write(library/fs::u8path(brand),{png.data(),png.size()});
    }
    std::string donationImage;
    {
        claro::Canvas button(desktop::DonateWidth,desktop::DonateHeight);
        button.pixels=desktop::DonatePixels(desktop::Tr(L"Doar"));
        if (!button.pixels.empty()) {
            const auto png=claro::EncodeReferenceCanvas(button,true);
            if (!png.empty()) {
                donationImage="mo_"+suffix+"_doar.png";
                Write(library/fs::u8path(donationImage),{png.data(),png.size()});
            }
        }
    }
    Write(xml, ObjectXml(options,surfaces,fs::path(guid).u8string(),logo,symbols,brand,
        presentationLogo,presentationWidth,presentationHeight,donationImage));
    const auto gsm = library / (destination.stem().wstring() + L".gsm");
    CompileObject(converter,xml,gsm,password,options.author.name,!password.empty());
    if (container) {
        const auto packed=workspace/L"Empacotado.lcf";
        const auto result = claro::PackLcf(converter,library,workspace/L"Biblioteca.lcf",packed);
        if (result != ERROR_SUCCESS)
            throw std::runtime_error("O conversor não gerou o LCF. Código: " + std::to_string(result) + ".");
        PublishRootContainer(packed,workspace/L"Raiz.lcf",destination);
        return;
    }
    std::vector<fs::path> published;
    published.reserve(surfaces.size());
    try {
        for (const auto& image : {symbols,logo,brand,presentationLogo,donationImage}) {
            if (image.empty()) continue;
            const auto filename=fs::u8path(image);
            const auto target=destination.parent_path()/filename;
            if (!CopyFileW((library/filename).c_str(),target.c_str(),TRUE))
                throw std::runtime_error("Não foi possível gravar uma imagem de apoio junto ao GSM.");
            published.push_back(target);
        }
        for (const auto& item : surfaces) {
            if (item.second.picture.empty())
                continue;
            const auto filename = fs::u8path(item.second.picture);
            const auto target = destination.parent_path() / filename;
            if (!CopyFileW((library/filename).c_str(),target.c_str(),TRUE))
                throw std::runtime_error("Não foi possível gravar uma textura junto ao GSM.");
            published.push_back(target);
        }
        if (!MoveFileExW(gsm.c_str(),destination.c_str(),MOVEFILE_COPY_ALLOWED|MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("O GSM foi criado, mas não pôde ser salvo no destino escolhido.");
    } catch (...) {
        for (const auto& file : published)
            DeleteFileW(file.c_str());
        throw;
    }
}

}

