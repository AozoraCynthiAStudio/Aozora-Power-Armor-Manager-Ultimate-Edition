#pragma once
#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include <cstring>
#include <Windows.h>

namespace Aozora::PA::UI::Locale {
using Table=std::map<std::string,std::string,std::less<>>;
inline std::string Code(std::string_view language) {
    if (language.empty() || language.size()>24) return "en";
    std::string code;
    for (char c:language) {
        if (c>='A' && c<='Z') c=static_cast<char>(c+32);
        if (!(c>='a' && c<='z') && !(c>='0' && c<='9') && c!='_' && c!='-') return "en";
        code+=c;
    }
    return code;
}
inline std::vector<std::string> Candidates(std::string_view raw) {
    const auto language=Code(raw);
    std::vector<std::string> result{"en"};
    auto add=[&](const std::string& c) {
        if (!c.empty() && std::find(result.begin(),result.end(),c)==result.end()) result.push_back(c);
    };
    if (language=="zh_cn" || language=="zh-cn" || language=="zh_hans" || language=="zh-hans") add("cn");
    const auto pos=language.find_first_of("_-");
    if (pos!=std::string::npos && language.substr(0,pos)!="zh") add(language.substr(0,pos));
    add(language);
    return result;
}
inline constexpr size_t Limit=1024*1024;
inline bool Wide(std::string_view b) {return b.starts_with("\xff\xfe");}
inline std::string Decode(std::string_view b) {
    if (b.empty() || b.size()>Limit) return {};
    if (Wide(b)) {
        b.remove_prefix(2);
        if (b.empty() || b.size()%2) return {};
        std::wstring wide(b.size()/2,L'\0');
        std::memcpy(wide.data(),b.data(),b.size());
        if (wide.find(L'\0')!=std::wstring::npos) return {};
        const auto n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),static_cast<int>(wide.size()),nullptr,0,nullptr,nullptr);
        if (n<=0) return {};
        std::string text(n,'\0');
        if (WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),static_cast<int>(wide.size()),text.data(),n,nullptr,nullptr)!=n) return {};
        return text;
    }
    if (b.starts_with("\xef\xbb\xbf")) b.remove_prefix(3);
    if (b.empty() || b.find('\0')!=std::string_view::npos ||
        !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,b.data(),static_cast<int>(b.size()),nullptr,0)) return {};
    return std::string(b);
}
inline size_t Merge(Table& out,std::string_view text) {
    size_t accepted=0;
    while (!text.empty()) {
        const auto end=text.find_first_of("\r\n");
        const auto line=text.substr(0,end);
        const auto tab=line.find('\t');
        if (tab!=std::string_view::npos && tab>6 && line.starts_with("$APMU_") &&
            line.find_first_not_of(" \t",tab+1)!=std::string_view::npos) {
            out[std::string(line.substr(0,tab))]=line.substr(tab+1);
            ++accepted;
        }
        if (end==std::string_view::npos) break;
        text.remove_prefix(end+1);
    }
    return accepted;
}
inline std::string Flatten(const Table& table) {
    std::string result;
    for (const auto& [key,value]:table) result+=key+"\t"+value+"\n";
    return result;
}
}
