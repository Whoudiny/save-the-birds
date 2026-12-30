#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cwchar>
#include <string>
#include "vise.h"
namespace {
constexpr size_t imageSize=184995840;
uint8_t* base=nullptr;
alignas(16) uint8_t ped[0xb0]{};
uint8_t motion[0x4b0]{}, animal[16]{}, arch[0x70]{}, model[0x70]{}, object[0x40]{}, vehicle[0x40]{}, person[0x40]{}, unknown[0x40]{}, contact[16]{};
template<class T> void put(void* p,size_t off,T v){std::memcpy(static_cast<uint8_t*>(p)+off,&v,sizeof v);}
using Gate=uint8_t(*)(void*);
unsigned ragRequests=0,writes=0,blocks=0;float hp=20,maxHp=20;bool invalidHealth=false;bool dead=false,requestSuccess=true;
void* lookupAnimal(uint32_t id){return id==0x60021?animal:nullptr;}
void* lookupMotion(uint32_t id){return id==0x60021?motion:nullptr;}
uint8_t isDead(void* p){assert(p==ped);return dead?1:0;}
uint8_t request(void* p,const uint32_t* a){assert(p==ped&&a[0]==0x4349e22b&&a[1]==7500&&a[2]==7500);++ragRequests;return requestSuccess?1:0;}
void getHealth(void* p,float* a,float* b){assert(p==ped);*a=invalidHealth?0:hp;*b=maxHp;}
void setHealth(void* p,int v,const uint64_t* source,unsigned flag){assert(p==ped&&v>=0&&v<hp&&source[0]==0&&source[1]==0&&flag==0);hp=static_cast<float>(v);++writes;if(v==0)dead=true;}
void block(void* p,int ms){assert(p==ped&&ms==7500);++blocks;}
using Producer=void(*)(void*,void*,void*,uint64_t);
Gate gate=nullptr,thunk=nullptr;Producer producer=nullptr;
uint8_t stock=1,result=255;unsigned forwards=0,produced=0,installs=0,removes=0;bool badBuild=false,partial=false,unavailableOnce=true;
vise_tick_fn tickCb=nullptr;void* tickUser=nullptr;std::string logs;
uint8_t gateOriginal(void* a){assert(a==animal);++forwards;return stock;}
void producerOriginal(void* a,void* other,void* hit,uint64_t t){assert(a==animal&&hit==contact&&t==0x1122334455667788ull);assert(!other||other==object||other==vehicle||other==person||other==unknown);++produced;result=thunk(a);}
void VISE_CALL log(void*,vise_log_level_t,vise_str_view_t s){logs.append(s.data,s.len);logs+='\n';}
vise_status_t VISE_CALL regTick(void*,vise_tick_fn f,void* u,vise_handle_t* h){tickCb=f;tickUser=u;*h={1,1};return VISE_OK;}
vise_status_t VISE_CALL unregTick(void*,vise_handle_t){tickCb=nullptr;return VISE_OK;}
vise_status_t VISE_CALL capability(void*,vise_str_view_t n,int32_t* present){*present=n.len==5&&!std::memcmp(n.data,"hooks",5);return VISE_OK;}
vise_status_t VISE_CALL image(void*,vise_target_image_info_v1* i){i->coff_timestamp=badBuild?0:0x6AF783D4;i->base_address=reinterpret_cast<uintptr_t>(base);i->image_size=imageSize;i->build={"1.0.2.1",7};return VISE_OK;}
uint8_t* page(uintptr_t rva){auto p=base+rva;assert(VirtualAlloc(p,4096,MEM_COMMIT,PAGE_EXECUTE_READWRITE)==reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(p)&~uintptr_t(4095)));return p;}
vise_status_t VISE_CALL regHook(void*,const vise_hook_desc_v1* d,vise_handle_t* h){
    ++installs;assert(d->size==sizeof *d&&d->original&&d->expected);
    if(d->target_rva==0x00905200){
        assert(d->expected_len==17&&d->expected[0]==0x48);*d->original=reinterpret_cast<void*>(&gateOriginal);gate=reinterpret_cast<Gate>(d->detour);
        // Real x64 call from the exact mocked game RVA; jump to DLL detour.
        auto p=page(d->target_rva);p[0]=0x48;p[1]=0xb8;put(p,2,reinterpret_cast<uint64_t>(gate));p[10]=0xff;p[11]=0xe0;FlushInstructionCache(GetCurrentProcess(),p,12);
        *h={2,1};return VISE_OK;
    }
    assert(d->target_rva==0x03988600&&d->expected_len==15);
    if(partial)return VISE_ERR_NOT_SUPPORTED;
    *d->original=reinterpret_cast<void*>(&producerOriginal);producer=reinterpret_cast<Producer>(d->detour);*h={3,1};return VISE_OK;
}
vise_status_t VISE_CALL unregHook(void*,vise_handle_t h){assert(h.id==2||h.id==3);++removes;if(unavailableOnce){unavailableOnce=false;return VISE_ERR_UNAVAILABLE;}return VISE_OK;}
void jump(uintptr_t rva,void* fn){auto p=base+rva;p[0]=0x48;p[1]=0xb8;put(p,2,reinterpret_cast<uint64_t>(fn));p[10]=0xff;p[11]=0xe0;FlushInstructionCache(GetCurrentProcess(),p,12);}
void setup(){
    base=static_cast<uint8_t*>(VirtualAlloc(nullptr,imageSize,MEM_RESERVE,PAGE_NOACCESS));assert(base);
    auto b=page(0x04FB8930);const uint8_t bird[]={0x48,0x83,0xec,0x28,0xe8,0x17,0,0,0,0x48,0x83,0xc4,0x28,0xc3};std::memcpy(b,bird,sizeof bird);b[0x20]=0x8a;b[0x21]=0x01;b[0x22]=0xc3;
    const uint8_t m[]={0x81,0xe1,0xff,0xff,0x3f,0,0x81,0xf9,0xff,0xff,0x3f,0};auto mp=page(0x04E929D0);std::memcpy(mp,m,sizeof m);mp[12]=0x48;mp[13]=0xb8;put(mp,14,reinterpret_cast<uint64_t>(model));mp[22]=0xc3;
    auto t=page(0x039886CD);const uint8_t call[]={0x48,0x83,0xec,0x28,0xe8,0x2a,0xcb,0xf7,0xfc,0x84,0xc0,0x48,0x83,0xc4,0x28,0xc3};std::memcpy(t,call,sizeof call);thunk=reinterpret_cast<Gate>(t);FlushInstructionCache(GetCurrentProcess(),nullptr,0);
    const uint8_t lookup[]={0x89,0xc8,0x25,0,0,0x3e,0,0x3d,0,0,6,0};std::memcpy(page(0x04FAB120),lookup,sizeof lookup);std::memcpy(page(0x050F21C0),lookup,sizeof lookup);
    const uint8_t req[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec};std::memcpy(page(0x04BE4600),req,sizeof req);
    const uint8_t deadSig[]={0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x40,0xb6,1,0x48,0x85,0xc9};std::memcpy(page(0x00437550),deadSig,sizeof deadSig);
    const uint8_t getSig[]={0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x0f,0xb6,0x41,0x30,0x4c,0x89,0xc6};std::memcpy(page(0x002BA4E0),getSig,sizeof getSig);
    const uint8_t setSig[]={0x56,0x57,0x55,0x53,0x48,0x83,0xec,0x68,0xc5,0xf8,0x29,0x7c,0x24,0x50};std::memcpy(page(0x04BEFAE0),setSig,sizeof setSig);
    const uint8_t blockSig[]={0x48,0x85,0xc9,0x74,0x0b,0x8b,0x89,0x9c,0,0,0,0xe9,0x30,0xe6,0xa2,0xff};std::memcpy(page(0x04BEF370),blockSig,sizeof blockSig);
    animal[0]=1;put(animal,8,reinterpret_cast<uintptr_t>(ped)|3u);put(ped,0x30,uint8_t(3));put(ped,0x9c,uint32_t(0x60021));put(ped,0x20,static_cast<void*>(arch));put(arch,0x5c,uint32_t(7));put(model,0x60,uint64_t(0x984A14C449F3CDB2));
    object[0x30]=4;vehicle[0x30]=2;person[0x30]=3;unknown[0x30]=0;
}
void run(void* other,uint8_t expected){producer(animal,other,contact,0x1122334455667788ull);assert(result==expected);}
}
int wmain(int argc,wchar_t** argv){
    assert(argc==2||argc==3);bool fault=argc==3&&std::wcscmp(argv[2],L"fault")==0;bool deadCase=argc==3&&std::wcscmp(argv[2],L"dead")==0;bool reject=argc==3&&std::wcscmp(argv[2],L"reject")==0;bool stale=argc==3&&std::wcscmp(argv[2],L"stale")==0;bool small=argc==3&&std::wcscmp(argv[2],L"small")==0;bool injured=argc==3&&std::wcscmp(argv[2],L"injured")==0;bool invalid=argc==3&&std::wcscmp(argv[2],L"invalid")==0;partial=argc==3&&!fault&&!deadCase&&!reject&&!stale&&!small&&!injured&&!invalid;setup();if(small){hp=maxHp=10;}if(injured)hp=13;if(invalid)invalidHealth=true;
    auto dll=LoadLibraryW(argv[1]);assert(dll);auto init=reinterpret_cast<vise_plugin_entry_fn>(GetProcAddress(dll,"vise_plugin_init"));auto shutdown=reinterpret_cast<vise_plugin_shutdown_fn>(GetProcAddress(dll,"vise_plugin_shutdown"));assert(init&&shutdown);
    vise_host_api_v1 host{};host.size=sizeof host;host.abi_major=1;host.abi_minor=10;host.log=log;host.register_tick=regTick;host.unregister_tick=unregTick;host.query_capability=capability;host.target_image=image;host.register_hook=regHook;host.unregister_hook=unregHook;
    vise_plugin_info_v1 info{};badBuild=true;assert(init(&host,&info)==VISE_ERR_NOT_SUPPORTED&&installs==0);badBuild=false;
    auto caller=base+0x039886D1;auto byte=*caller;*caller=0xcc;assert(init(&host,&info)==VISE_ERR_NOT_SUPPORTED&&installs==0);*caller=byte;
    assert(init(&host,&info)==VISE_OK&&installs==2&&gate&&tickCb);
    jump(0x04FAB120,reinterpret_cast<void*>(&lookupAnimal));jump(0x050F21C0,reinterpret_cast<void*>(&lookupMotion));jump(0x04BE4600,reinterpret_cast<void*>(&request));jump(0x00437550,reinterpret_cast<void*>(&isDead));jump(0x002BA4E0,reinterpret_cast<void*>(&getHealth));jump(0x04BEFAE0,reinterpret_cast<void*>(&setHealth));jump(0x04BEF370,reinterpret_cast<void*>(&block));
    if(partial){assert(gate(animal)==1);assert(thunk(animal)==1);tickCb(tickUser,1);tickCb(tickUser,1);assert(removes==2&&logs.find("vetoes=0")!=std::string::npos);}
    else if(fault){assert(producer);put(animal,8,uintptr_t(0x10));for(unsigned i=0;i<8;i++)run(nullptr,1);tickCb(tickUser,1);tickCb(tickUser,1);assert(removes==3&&logs.find("faults=8")!=std::string::npos);run(nullptr,1);}
    else if(deadCase||reject||stale){dead=deadCase;requestSuccess=!reject;run(object,0);Sleep(25);run(object,0);Sleep(25);run(object,0);if(stale)Sleep(350);tickCb(tickUser,1);assert(ragRequests==(reject?1u:0u));if(!stale){run(object,0);Sleep(25);run(object,0);Sleep(25);run(object,0);tickCb(tickUser,1);assert(ragRequests==(reject?1u:0u));}}
    else if(small||injured||invalid){
        const unsigned n=small?4:injured?3:1;for(unsigned i=0;i<n;i++){run(object,0);Sleep(25);run(object,0);Sleep(25);tickCb(tickUser,1);put(motion,0x4ac,uint32_t(6));Sleep(120);tickCb(tickUser,1);Sleep(120);tickCb(tickUser,1);assert(blocks==i+1&&writes==(invalid?0:i+1));put(motion,0x4ac,uint32_t(0));Sleep(120);tickCb(tickUser,1);Sleep(520);}assert(invalid?(!dead&&hp==20):(dead&&hp==0));
    }else{
        assert(producer);assert(gate(animal)==1);assert(thunk(animal)==1);
        run(vehicle,1);run(person,1);run(unknown,1);animal[0]=0;run(nullptr,1);animal[0]=1;stock=0;run(nullptr,0);stock=1;
        assert(thunk(animal)==1);tickCb(tickUser,1);assert(ragRequests==0);
        auto hit=[&](){run(object,0);Sleep(25);run(object,0);Sleep(25);tickCb(tickUser,1);};
        auto exitRag=[&](){put(motion,0x4ac,uint32_t(6));Sleep(120);tickCb(tickUser,1);put(motion,0x4ac,uint32_t(0));Sleep(120);tickCb(tickUser,1);};
        hit();assert(ragRequests==1);hit();assert(ragRequests==1);exitRag();hit();assert(ragRequests==1);
        assert(hp==14&&writes==1&&blocks==1); for(unsigned i=2;i<=3;i++){Sleep(520);hit();assert(ragRequests==i);exitRag();assert(hp==20.0f-6.0f*i&&writes==i&&blocks==i);}
        for(unsigned i=0;i<2701;i++)tickCb(tickUser,1);
        assert(removes==0); // no 45-minute timeout, no lifetime cap
        Sleep(520);hit();assert(ragRequests==4);exitRag();assert(dead&&hp==0&&writes==4&&blocks==4);Sleep(520);hit();assert(ragRequests==4&&writes==4);
        for(unsigned i=0;i<270;i++)run(nullptr,0);
        assert(logs.find("id=0x")==std::string::npos); // no per-entity telemetry
    }
    if(deadCase||reject||stale||partial||fault)assert(writes==0&&blocks==0);
    shutdown(&host);FreeLibrary(dll);VirtualFree(base,0,MEM_RELEASE);
    puts(deadCase?"PASS: dead bird excluded":reject?"PASS: rejected request is not retried":stale?"PASS: stale queued contacts ignored":fault?"PASS: faults preserve stock and auto-disable":partial?"PASS: partial hook registration preserves stock":"PASS: real DLL, 7500ms, four 30% injury episodes, no damage to dead birds, no timer or individual telemetry, scoped forwarding");
}







