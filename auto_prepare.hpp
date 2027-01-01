#pragma once
#include <Windows.h>
#include <bcrypt.h>
#include <commdlg.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <array>
#include <limits>
extern "C" {
#include "third_party/puff/puff.h"
}

namespace stb_prepare {
namespace fs = std::filesystem;
constexpr char stock_hash[]="E85E3CB797D46BE1E806E5FF27362697054B6F708680730E53EE7C1D44C069AE";
constexpr char result_hash[]="F1C14E29806635DE1732B00D8105F39DD07D6D246BE55281F607DEFA7F6C7991";
constexpr wchar_t relative_damage[]=L"mods\\common\\data\\damage\\default_damage_modifiers.meta";
enum class Result { ready, created, unavailable, conflict };
inline std::string hash(const std::string& bytes) {
    if(bytes.size()>0xffffffffu) throw std::runtime_error("hash size");
    BCRYPT_ALG_HANDLE alg=nullptr;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0) throw std::runtime_error("hash initialization");
    std::array<unsigned char,32> out{};
    auto rc=BCryptHash(alg,nullptr,0,reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data())),static_cast<ULONG>(bytes.size()),out.data(),static_cast<ULONG>(out.size()));
    BCryptCloseAlgorithmProvider(alg,0);
    if(rc<0) throw std::runtime_error("hash computation");
    constexpr char digits[]="0123456789ABCDEF";std::string s; s.reserve(64);
    for(auto v:out){s.push_back(digits[v>>4]);s.push_back(digits[v&15]);}
    return s;
}
inline std::string block(std::ifstream& f,std::streamoff offset,size_t packed,size_t expected) {
    std::vector<unsigned char> buf(packed); f.seekg(offset);
    f.read(reinterpret_cast<char*>(buf.data()),static_cast<std::streamsize>(packed));
    if(!f||packed<6||buf[0]!=0x78||buf[1]!=0xda) throw std::runtime_error("unsupported stock block");
    std::string result(expected,'\0'); unsigned long in=static_cast<unsigned long>(packed-6),out=static_cast<unsigned long>(expected);
    if(puff(reinterpret_cast<unsigned char*>(result.data()),&out,buf.data()+2,&in)!=0 || out!=expected || in!=packed-6) throw std::runtime_error("invalid stock block");
    return result;
}
inline void unique_replace(std::string& s,const std::string& a,const std::string& b) {
    auto pos=s.find(a);if(pos==std::string::npos||s.find(a,pos+a.size())!=std::string::npos) throw std::runtime_error("unexpected XML anchor");
    s.replace(pos,a.size(),b);
}
inline std::string payload(const fs::path& archive) {
    if(fs::file_size(archive)!=6642192) throw std::runtime_error("unsupported common.rpf");
    std::ifstream f(archive,std::ios::binary);if(!f) throw std::runtime_error("cannot read common.rpf");
    auto raw=block(f,0x70000,5106,65536);raw+=block(f,0x71400,3020,38546);
    if(hash(raw)!=stock_hash) throw std::runtime_error("stock hash mismatch");
    for(const char* name:{"MediumAnimals_Modifiers","SmallAnimals_Modifiers"}) {
        auto start=raw.find(std::string("<Name>")+name+"</Name>");if(start==std::string::npos) throw std::runtime_error("missing damage chain");
        auto stop=raw.find("</Modifiers>",start);if(stop==std::string::npos) throw std::runtime_error("missing modifier list");
        auto part=raw.substr(start,stop-start);
        unique_replace(part,"<Item>SmallMediumBirds_InstantKill</Item>","<Item>SmallMediumBirds_InstantKill</Item>\r\n        <Item>STB_BirdCollisionZero</Item>\r\n        <Item>STB_BirdFallScale</Item>");
        raw.replace(start,stop-start,part);
    }
    const char* tmpl=R"STB(    <Item type="CDamageModifierMultiply">
      <Name>MODIFIER_NAME</Name>
      <Condition type="CDamageConditionAnd">
        <Conditions>
          <Item type="CDamageConditionVictimIsBird" />
          <Item type="CDamageConditionFromDamageType">
            <DamageTypes>
              <Item>DAMAGE_TYPE</Item>
            </DamageTypes>
          </Item>
        </Conditions>
      </Condition>
      <NextModifier type="NULL" />
      <TrackUsage value="false" />
      <NextModifierPolicy>AlwaysApply</NextModifierPolicy>
      <ValueType>ArmourOrHealthDamage</ValueType>
      <Value value="MULTIPLIER" />
    </Item>)STB";
    std::string crlf;for(const char* q=tmpl;*q;++q){if(*q=='\r')continue;if(*q=='\n')crlf+="\r\n";else crlf+=*q;}crlf+="\r\n";
    auto make=[&](const char* name,const char* type,const char* mult){auto s=crlf;unique_replace(s,"MODIFIER_NAME",name);unique_replace(s,"DAMAGE_TYPE",type);unique_replace(s,"MULTIPLIER",mult);return s;};
    unique_replace(raw,"  </DamageModifiers>",make("STB_BirdCollisionZero","COLLISION","0.000000")+make("STB_BirdFallScale","FALL","0.350000")+"  </DamageModifiers>");
    if(hash(raw)!=result_hash) throw std::runtime_error("generated hash mismatch");
    return raw;
}
inline bool verified(const fs::path& p) {
    if(!fs::is_regular_file(p)||fs::file_size(p)>120000) return false;
    std::ifstream f(p,std::ios::binary);
    if(!f) return false;
    std::string bytes((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());
    return !f.bad()&&hash(bytes)==result_hash;
}
inline Result prepare(const fs::path& root,const fs::path& archive) noexcept {
    try {
        auto dest=root/relative_damage;
        if(fs::exists(dest)) return verified(dest)?Result::ready:Result::conflict;
        if(archive.empty()) return Result::unavailable;
        auto bytes=payload(archive);
        fs::create_directories(dest.parent_path());
        auto tmp=dest;tmp+=L".stb-";tmp+=std::to_wstring(GetCurrentProcessId());tmp+=L"-";tmp+=std::to_wstring(GetTickCount64());tmp+=L".tmp";
        HANDLE handle=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(handle==INVALID_HANDLE_VALUE) return Result::unavailable;
        DWORD n=0;bool ok=WriteFile(handle,bytes.data(),static_cast<DWORD>(bytes.size()),&n,nullptr)!=0&&n==bytes.size()&&FlushFileBuffers(handle)!=0;
        CloseHandle(handle);
        if(ok) ok=MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH)!=0;
        if(!ok) {DeleteFileW(tmp.c_str());return fs::exists(dest)?Result::conflict:Result::unavailable;}
        return verified(dest)?Result::created:Result::unavailable;
    } catch(...) {return Result::unavailable;}
}
inline fs::path module_path(HMODULE h) {
    std::wstring buf(32768,L'\0');DWORD n=GetModuleFileNameW(h,buf.data(),static_cast<DWORD>(buf.size()));
    if(!n||n>=buf.size()) return {};
    buf.resize(n);return fs::path(buf);
}
inline fs::path own_root() {
    static const char marker=0; HMODULE h=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&marker),&h))return {};
    auto p=module_path(h);
    if(p.empty()||_wcsicmp(p.parent_path().filename().c_str(),L"plugins")!=0)return {};
    return p.parent_path().parent_path();
}
inline fs::path choose_archive(const fs::path& root,uintptr_t game_base) {
    // Only probe directly related directories, never scan the user's drives.
    for(const auto& dir:{module_path(reinterpret_cast<HMODULE>(game_base)).parent_path(),module_path(nullptr).parent_path(),root,root/L"game"}) {
        if(dir.empty()) continue;
        auto p=dir/L"common.rpf";
        std::error_code ec;
        if(fs::is_regular_file(p,ec)&&fs::file_size(p,ec)==6642192) return p;
    }
    std::wstring file(32768,L'\0');OPENFILENAMEW of{};of.lStructSize=sizeof(of);of.lpstrFilter=L"Game archive (common.rpf)\0common.rpf\0\0";of.lpstrFile=file.data();of.nMaxFile=static_cast<DWORD>(file.size());of.lpstrTitle=L"Save The Birds: select your GTA VI common.rpf";of.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY;
    if(!GetOpenFileNameW(&of))return {};
    return fs::path(file.c_str());
}
inline Result startup(uintptr_t game_base) noexcept {
    try {
        auto root=own_root();if(root.empty())return Result::unavailable;
        auto result=prepare(root,{});
        if(result==Result::ready||result==Result::conflict)return result;
        if(MessageBoxW(nullptr,L"Save The Birds needs to generate its local damage file once. It will read your own game archive without editing it. A restart is required after preparation. Continue?",L"Save The Birds - First-time setup",MB_OKCANCEL|MB_ICONINFORMATION|MB_SETFOREGROUND)!=IDOK)return Result::unavailable;
        return prepare(root,choose_archive(root,game_base));
    }catch(...){return Result::unavailable;}
}
}
