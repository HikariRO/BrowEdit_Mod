#pragma once
#include "HroMinimapPath.h"
#include <windows.h>
#include <commdlg.h>
#include <vector>
#include <stdexcept>
#pragma comment(lib, "Comdlg32.lib")
namespace hro_file_dialog {
// UTF-16 native dialogs; no ANSI codepage conversion or working-directory change.
// An empty path means the user cancelled. Dialog errors are reported separately.
inline std::filesystem::path choose(bool save,const wchar_t* filter,
    const wchar_t* title,const std::filesystem::path& initial={}) {
    std::vector<wchar_t> filename(32768,L'\0');
    auto native=initial.native();
    if(native.size()<filename.size())std::copy(native.begin(),native.end(),filename.begin());
    OPENFILENAMEW ofn{};
    ofn.lStructSize=sizeof(ofn);
    ofn.hwndOwner=GetActiveWindow();
    ofn.lpstrFilter=filter;
    ofn.nFilterIndex=1;
    ofn.lpstrFile=filename.data();
    ofn.nMaxFile=static_cast<DWORD>(filename.size());
    ofn.lpstrTitle=title;
    ofn.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_HIDEREADONLY|
        (save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save)ofn.lpstrDefExt=L"bmp";
    BOOL ok=save?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn);
    if(ok)return std::filesystem::path(filename.data());
    const DWORD error=CommDlgExtendedError();
    if(error)throw std::runtime_error("Windows file dialog error: "+std::to_string(error));
    return {};
}
}
