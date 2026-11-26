#include "Update.hpp"
#include "Assistant.hpp"
#include "Language.hpp"
#include "Version.hpp"
#include <winhttp.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <objbase.h>
#include <rapidjson/document.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <regex>
#include <stdexcept>

namespace magic {
namespace {
constexpr wchar_t StateKey[]=L"Software\\MagicObject\\Updates";
constexpr wchar_t AssetPrefix[]=L"https://github.com/marcusmuller/magicobject/releases/download/";
constexpr std::size_t MaxInstaller=128*1024*1024;

struct Internet {
    HINTERNET value{};
    ~Internet() { if (value) WinHttpCloseHandle(value); }
};

std::string Get(const wchar_t* host,const wchar_t* route,std::size_t limit,bool metadata)
{
    Internet session{WinHttpOpen(L"MagicObject Desktop",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0)};
    Internet conn{session.value ? WinHttpConnect(session.value,host,INTERNET_DEFAULT_HTTPS_PORT,0) : nullptr};
    Internet request{conn.value ? WinHttpOpenRequest(conn.value,L"GET",route,nullptr,WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE) : nullptr};
    if (!request.value) throw std::runtime_error("HTTP");
    WinHttpSetTimeouts(request.value,3000,3000,5000,metadata ? 5000 : 20000);
    DWORD redirect=metadata ? WINHTTP_OPTION_REDIRECT_POLICY_NEVER : WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    if (!WinHttpSetOption(request.value,WINHTTP_OPTION_REDIRECT_POLICY,&redirect,sizeof(redirect)))
        throw std::runtime_error("redirect policy");
    if (!WinHttpSendRequest(request.value,metadata ? L"Accept: application/vnd.github+json\r\n" : nullptr,
            metadata ? DWORD(-1) : 0,nullptr,0,0,0) || !WinHttpReceiveResponse(request.value,nullptr))
        throw std::runtime_error("download");
    DWORD status=0,bytes=sizeof(status);
    if (!WinHttpQueryHeaders(request.value,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,&status,&bytes,WINHTTP_NO_HEADER_INDEX) || status!=200)
        throw std::runtime_error("response");
    std::string result;
    std::array<char,65536> chunk{};
    for (;;) {
        DWORD count=0;
        if (!WinHttpReadData(request.value,chunk.data(),static_cast<DWORD>(chunk.size()),&count))
            throw std::runtime_error("response");
        if (count==0) return result;
        if (result.size()+count>limit) throw std::runtime_error("response size");
        result.append(chunk.data(),count);
    }
}

auto VersionOf(const std::string& value) -> std::optional<std::array<int,3>>
{
    static const std::regex version(R"(^[vV]?(?:[bB][eE][tT][aA][ -]?)?(\d{1,5})[.,](\d{1,5})(?:\.(\d{1,5}))?(?:-beta(?:[.-](\d{1,5}))?)?$)");
    std::smatch match;
    if (!std::regex_match(value,match,version)) return {};
    return std::array{std::stoi(match[1]),std::stoi(match[2]),match[3].matched ? std::stoi(match[3]) :
        match[4].matched ? std::stoi(match[4]) : 0};
}

std::optional<ReleaseUpdate> ParseRelease(const rapidjson::Value& release)
{
    if (!release.IsObject() || !release.HasMember("tag_name") || !release["tag_name"].IsString() ||
            !release.HasMember("assets") || !release["assets"].IsArray()) return {};
    if (release.HasMember("draft") && release["draft"].IsTrue()) return {};
    const std::string tag=release["tag_name"].GetString();
    const auto current=VersionOf(Utf8(desktop::Version)).value();
    auto installed=current;
    installed[2]=desktop::BuildRevision;
    const auto version=VersionOf(tag);
    if (!version || *version<=installed) return {};
    for (const auto& a:release["assets"].GetArray()) {
        if (!a.IsObject()) continue;
        const auto string=[&](const char* key)->std::string {
            return a.HasMember(key) && a[key].IsString() ? a[key].GetString() : "";
        };
        const auto name=string("name");
        const auto url=FromUtf8(string("browser_download_url"));
        const auto digest=string("digest");
        constexpr std::string_view suffix="-Setup-Windows-x64.exe";
        if (name.rfind("MagicObject-Desktop-",0)!=0 || name.size()<=suffix.size() ||
            name.compare(name.size()-suffix.size(),suffix.size(),suffix)!=0 ||
            url.rfind(AssetPrefix,0)!=0 || !std::regex_match(digest,std::regex("sha256:[0-9a-f]{64}")) ||
            !a.HasMember("size") || !a["size"].IsUint() || !a["size"].GetUint() || a["size"].GetUint()>MaxInstaller) continue;
        return ReleaseUpdate{FromUtf8(tag),release.HasMember("body") && release["body"].IsString()
            ? FromUtf8(release["body"].GetString()) : L"",url,digest,a["size"].GetUint()};
    }
    return {};
}
}

std::optional<ReleaseUpdate> CheckForUpdate()
{
    try {
        const auto body=Get(L"api.github.com",L"/repos/marcusmuller/magicobject/releases?per_page=20",2*1024*1024,true);
        rapidjson::Document json;
        json.Parse(body.data(),body.size());
        if (!json.IsArray()) return {};
        wchar_t skipped[128]{},deferred[128]{};
        DWORD bytes=sizeof(skipped);
        RegGetValueW(HKEY_CURRENT_USER,StateKey,L"Skip",RRF_RT_REG_SZ,nullptr,skipped,&bytes);
        bytes=sizeof(deferred);
        RegGetValueW(HKEY_CURRENT_USER,StateKey,L"Later",RRF_RT_REG_SZ,nullptr,deferred,&bytes);
        ULONGLONG until=0;
        bytes=sizeof(until);
        RegGetValueW(HKEY_CURRENT_USER,StateKey,L"Until",RRF_RT_REG_QWORD,nullptr,&until,&bytes);
        const auto now=std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::optional<ReleaseUpdate> latest;
        for (const auto& record:json.GetArray())
            if (auto update=ParseRelease(record);update &&
                (!latest || VersionOf(Utf8(update->tag))>VersionOf(Utf8(latest->tag))))
                latest=std::move(update);
        if (latest && (latest->tag==skipped || (latest->tag==deferred && until>static_cast<ULONGLONG>(now))))
            return {};
        return latest;
    } catch (...) {
        return {};
    }
}

void DeferUpdate(const ReleaseUpdate& release,bool skip)
{
    RegSetKeyValueW(HKEY_CURRENT_USER,StateKey,skip ? L"Skip" : L"Later",REG_SZ,release.tag.c_str(),
        static_cast<DWORD>((release.tag.size()+1)*sizeof(wchar_t)));
    if (!skip) {
        const auto next=static_cast<ULONGLONG>(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()))+86400;
        RegSetKeyValueW(HKEY_CURRENT_USER,StateKey,L"Until",REG_QWORD,&next,sizeof(next));
    }
}

std::filesystem::path DownloadUpdate(const ReleaseUpdate& release)
{
    if (release.url.rfind(AssetPrefix,0)!=0 || release.size>MaxInstaller || !release.size) throw std::runtime_error("asset");
    const auto route=release.url.substr(sizeof(L"https://github.com")/sizeof(wchar_t)-1);
    auto bytes=Get(L"github.com",route.c_str(),release.size,false);
    if (bytes.size()!=release.size || bytes.rfind("MZ",0)!=0) throw std::runtime_error("installer size");
    std::array<UCHAR,32> hash{};
    const auto status=BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,reinterpret_cast<PUCHAR>(bytes.data()),
        static_cast<ULONG>(bytes.size()),hash.data(),static_cast<ULONG>(hash.size()));
    if (status<0) throw std::runtime_error("sha256");
    const char hex[]="0123456789abcdef";
    std::string digest="sha256:";
    for (const auto byte:hash) {
        digest+=hex[byte>>4];
        digest+=hex[byte&15];
    }
    if (release.digest!=digest) throw std::runtime_error("installer digest");
    GUID id{};
    wchar_t guid[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,guid,ARRAYSIZE(guid))) throw std::runtime_error("temporary path");
    const auto path=std::filesystem::temp_directory_path()/(std::wstring(L"MagicObject-update-")+guid+L".exe");
    const auto file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file==INVALID_HANDLE_VALUE) throw std::runtime_error("temporary file");
    DWORD count=0;
    const bool written=WriteFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&count,nullptr) && count==bytes.size();
    CloseHandle(file);
    if (!written) {
        DeleteFileW(path.c_str());
        throw std::runtime_error("installer write");
    }
    return path;
}

bool StartUpdateInstaller(const std::filesystem::path& installer,bool restart)
{
    std::wstring path(32768,L'\0');
    const auto size=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if (!size || size>=path.size()) return false;
    const auto dir=std::filesystem::path(path.substr(0,size)).parent_path();
    auto arguments=L"--quiet --cleanup-installer --dir=\""+dir.wstring()+L"\" --lang="+desktop::LanguageTag()+
        L" --wait-pid="+std::to_wstring(GetCurrentProcessId());
    if (!std::filesystem::is_regular_file(dir/L".magicobject-files")) arguments+=L" --portable";
    if (restart) arguments+=L" --launch";
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",installer.c_str(),arguments.c_str(),
        dir.c_str(),SW_HIDE))>32;
}
}
