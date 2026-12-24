#pragma once
#include <Windows.h>
#include <cstring>
#include <string>
#include <string_view>

namespace Aozora::PA::UI {
inline bool ConfirmEnabled(std::wstring_view setting) {
    return setting != L"0" && !(setting.size()==5 && _wcsnicmp(setting.data(),L"false",5)==0);
}

namespace RenameClipboard {
// Only inspect a bounded, terminated CF_UNICODETEXT block. Keep one extra
// character so the editor can report clipping after accounting for selection.
inline std::string Decode(std::wstring_view block) {
    const auto end=block.find(L'\0');
    if (end==block.npos) return {};
    std::wstring text;
    for (std::size_t i=0; i<end; ++i) {
        const auto ch=block[i];
        if (ch>=0xd800 && ch<=0xdbff) {
            if (++i>=end || block[i]<0xdc00 || block[i]>0xdfff) return {};
            if (text.size()<49) { text+=ch; text+=block[i]; }
        } else if (ch>=0xdc00 && ch<=0xdfff) return {};
        else if (text.size()<49) {
            if (ch==L'\r' || ch==L'\n' || ch==L'\t' || ch==0x2028 || ch==0x2029) {
                if (ch==L'\r' && i+1<end && block[i+1]==L'\n') ++i;
                text+=L' ';
            } else if (ch>=32 && (ch<127 || ch>159)) text+=ch;
        }
    }
    if (text.empty()) return {};
    char bytes[200];
    const auto count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),
        static_cast<int>(text.size()),bytes,sizeof(bytes),nullptr,nullptr);
    return std::string(bytes,static_cast<std::size_t>(count));
}
inline std::wstring Encode(std::string_view text) {
    if (text.empty() || text.size()>192 || text.find('\0')!=text.npos) return {};
    wchar_t wide[96];
    const auto count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),
        static_cast<int>(text.size()),wide,96);
    return std::wstring(wide,static_cast<std::size_t>(count));
}
struct Close { ~Close(){ CloseClipboard(); } };
struct Unlock { HGLOBAL block; ~Unlock(){ GlobalUnlock(block); } };
inline HWND Owner() {
    const auto window=GetForegroundWindow();
    DWORD pid=0;
    if (window) GetWindowThreadProcessId(window,&pid);
    return pid==GetCurrentProcessId()?window:nullptr;
}
inline std::string Read() {
    const auto window=Owner();
    if (!window || !OpenClipboard(window)) return {};
    Close close;
    const auto block=GetClipboardData(CF_UNICODETEXT);
    if (!block) return {};
    const auto size=GlobalSize(block);
    if (!size || size>1024*1024) return {};
    const auto* data=static_cast<const wchar_t*>(GlobalLock(block));
    if (!data) return {};
    Unlock unlock{block};
    return Decode({data,size/sizeof(wchar_t)});
}
inline bool Write(std::string_view selection) {
    const auto text=Encode(selection);
    const auto window=Owner();
    if (!window || text.empty()) return false;
    const auto bytes=(text.size()+1)*sizeof(wchar_t);
    const auto block=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if (!block) return false;
    if (auto* data=GlobalLock(block)) {
        std::memcpy(data,text.c_str(),bytes);
        GlobalUnlock(block);
        if (OpenClipboard(window)) {
            Close close;
            if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,block)) return true;
        }
    }
    GlobalFree(block);
    return false;
}
}
}
