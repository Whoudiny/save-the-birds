#include "auto_prepare.hpp"
#include <iostream>
int wmain(int argc,wchar_t** argv){
    if(argc!=3)return 2;
    using namespace stb_prepare;
    fs::path stock=argv[1],root=argv[2];
    if(fs::exists(root))return 3;
    fs::create_directories(root);
    auto r=prepare(root/L"fresh",stock);
    if(r!=Result::created||!verified(root/L"fresh"/relative_damage)){std::cerr<<"fresh generation failed "<<int(r)<<"\n";return 4;}
    std::cout<<"fresh generation: PASS ";std::ifstream f(root/L"fresh"/relative_damage,std::ios::binary);std::string data((std::istreambuf_iterator<char>(f)),{});std::cout<<hash(data)<<"\n";
    if(prepare(root/L"fresh",{})!=Result::ready)return 5;
    std::cout<<"second launch readiness: PASS\n";
    fs::create_directories(root/L"conflict"/fs::path(relative_damage).parent_path());
    auto conflict=root/L"conflict"/relative_damage;{std::ofstream cf(conflict,std::ios::binary);cf<<"unrelated mod content";}
    if(prepare(root/L"conflict",stock)!=Result::conflict)return 6;
    {std::ifstream cf(conflict,std::ios::binary);std::string actual((std::istreambuf_iterator<char>(cf)),{});if(actual!="unrelated mod content")return 7;}
    std::cout<<"conflict preserved: PASS\n";
    auto invalid=root/L"invalid.rpf";{std::ofstream file(invalid,std::ios::binary);file<<"bad";}
    if(prepare(root/L"invalid",invalid)!=Result::unavailable||fs::exists(root/L"invalid"/relative_damage))return 8;
    std::cout<<"unsupported archive no output: PASS\n";
    if(prepare(root/L"cancel",{})!=Result::unavailable||fs::exists(root/L"cancel"/relative_damage))return 9;
    std::cout<<"no archive no output: PASS\n";
    return 0;
}

