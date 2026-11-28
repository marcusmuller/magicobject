#include "Package.hpp"

#include <commdlg.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <cwchar>
#include <vector>

namespace claro {

static std::optional<std::filesystem::path> AskFile(HWND owner, const std::wstring& suggestion,
    const wchar_t* filter, const wchar_t* extension, const wchar_t* title)
{
    std::vector<wchar_t> name(32768, L'\0');
    wcsncpy_s(name.data(), name.size(), suggestion.c_str(), _TRUNCATE);
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = filter;
    dialog.lpstrFile = name.data();
    dialog.nMaxFile = static_cast<DWORD>(name.size());
    dialog.lpstrDefExt = extension;
    dialog.lpstrTitle = title;
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetSaveFileNameW(&dialog))
        return std::nullopt;
    return std::filesystem::path(name.data());
}

std::optional<std::filesystem::path> AskLcfDestination(HWND owner, const std::wstring& suggestion)
{
    return AskFile(owner, suggestion, L"Biblioteca Archicad (*.lcf)\0*.lcf\0", L"lcf", L"Salvar biblioteca LCF");
}

std::optional<std::filesystem::path> AskDxfDestination(HWND owner)
{
    return AskFile(owner, L"Simbolo em planta.dxf", L"Desenho DXF (*.dxf)\0*.dxf\0", L"dxf", L"Salvar símbolo em planta");
}

std::optional<std::filesystem::path> AskGlbDestination(HWND owner,const std::wstring& suggestion,const wchar_t* title)
{
    return AskFile(owner,suggestion,L"glTF Binary (*.glb)\0*.glb\0",L"glb",title);
}

static std::optional<std::filesystem::path> AskFolder(HWND owner, const wchar_t* title)
{
    using Microsoft::WRL::ComPtr;
    const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    struct ComScope { HRESULT value; ~ComScope() { if (SUCCEEDED(value)) CoUninitialize(); } } com{initialized};
    ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
        return std::nullopt;
    FILEOPENDIALOGOPTIONS options = 0;
    if (FAILED(dialog->GetOptions(&options)) ||
        FAILED(dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST)))
        return std::nullopt;
    dialog->SetTitle(title);
    ComPtr<IShellItem> item;
    PWSTR path = nullptr;
    if (FAILED(dialog->Show(owner)) || FAILED(dialog->GetResult(&item)) ||
        FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
        return std::nullopt;
    std::filesystem::path result(path);
    CoTaskMemFree(path);
    return result;
}

std::optional<std::filesystem::path> AskGsmFolder(HWND owner)
{
    return AskFolder(owner, L"Escolher pasta para o GSM e suas texturas");
}

std::optional<std::filesystem::path> AskTextureFolder(HWND owner,const wchar_t* title)
{
    return AskFolder(owner,title);
}

DWORD PackLcf(const std::filesystem::path& converter, const std::filesystem::path& source,
              const std::filesystem::path& stagingFile, const std::filesystem::path& destination)
{
    // These are Windows paths. A filename cannot contain quotes.
    auto quote = [](const std::filesystem::path& path) {
        return L"\"" + path.wstring() + L"\"";
    };
    auto command = quote(converter) + L" createcontainer " + quote(stagingFile) + L" " + quote(source);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(converter.c_str(), command.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, converter.parent_path().c_str(), &startup, &process))
        return GetLastError();
    CloseHandle(process.hThread);
    const auto waited = WaitForSingleObject(process.hProcess, 120000);
    DWORD result = ERROR_TIMEOUT;
    if (waited == WAIT_OBJECT_0) {
        if (!GetExitCodeProcess(process.hProcess, &result))
            result = GetLastError();
    } else {
        TerminateProcess(process.hProcess, ERROR_TIMEOUT);
        WaitForSingleObject(process.hProcess, 3000);
    }
    CloseHandle(process.hProcess);
    if (result != ERROR_SUCCESS)
        return result;
    std::error_code error;
    const auto size = std::filesystem::file_size(stagingFile, error);
    if (error || !size)
        return ERROR_INVALID_DATA;
    if (!MoveFileExW(stagingFile.c_str(), destination.c_str(),
                     MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return GetLastError();
    return ERROR_SUCCESS;
}

}
