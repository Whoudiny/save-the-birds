#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <intrin.h>
#include <atomic>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include "vise.h"
#include "auto_prepare.hpp"
#ifndef STB_DIAGNOSTICS
#define STB_DIAGNOSTICS 0
#endif
namespace {
constexpr uintptr_t kProducer=0x03988600,kGate=0x00905200,kReturn=0x039886D6,kBird=0x04FB8930,kModel=0x04E929D0;
constexpr uintptr_t kAnimal=0x04FAB120,kRequest=0x04BE4600,kDead=0x00437550,kMotion=0x050F21C0;
constexpr uintptr_t kHealth=0x002BA4E0,kSetHealth=0x04BEFAE0,kBlockGetup=0x04BEF370;
constexpr uint8_t healthBytes[]={0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x0f,0xb6,0x41,0x30,0x4c,0x89,0xc6};
constexpr uint8_t setHealthBytes[]={0x56,0x57,0x55,0x53,0x48,0x83,0xec,0x68,0xc5,0xf8,0x29,0x7c,0x24,0x50};
constexpr uint8_t getupBytes[]={0x48,0x85,0xc9,0x74,0x0b,0x8b,0x89,0x9c,0,0,0,0xe9,0x30,0xe6,0xa2,0xff};
constexpr int knockoutMs=7500; constexpr float strikeFraction=0.30f;
constexpr uint8_t animalBytes[]={0x89,0xc8,0x25,0,0,0x3e,0,0x3d,0,0,6,0};
constexpr uint8_t requestBytes[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec};
constexpr uint8_t deadBytes[]={0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x40,0xb6,1,0x48,0x85,0xc9};
constexpr uint8_t motionBytes[]={0x89,0xc8,0x25,0,0,0x3e,0,0x3d,0,0,6,0};
constexpr uint64_t kImageSize=184995840;
constexpr uint8_t producerBytes[]={0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0x88,0,0,0};
constexpr uint8_t gateBytes[]={0x48,0x83,0xec,0x28,0xe8,0x47,0x37,0x6b,0x04,0x48,0x8b,0x48,0x20,0x48,0x8b,0x50,0x28};
constexpr uint8_t callerBytes[]={0xe8,0x2a,0xcb,0xf7,0xfc,0x84,0xc0};
constexpr uint8_t birdBytes[]={0x48,0x83,0xec,0x28,0xe8,0x17,0,0,0};
constexpr uint8_t modelBytes[]={0x81,0xe1,0xff,0xff,0x3f,0,0x81,0xf9,0xff,0xff,0x3f,0};
using ProducerFn=void(*)(void*,void*,void*,uint64_t);
using GateFn=uint8_t(*)(void*);
using ModelFn=void*(*)(uint32_t);
using RequestFn=uint8_t(*)(void*,const void*);
static const vise_host_api_v1* api=nullptr;
static uintptr_t base=0;
static void* origGate=nullptr,*origProducer=nullptr;
static vise_handle_t hGate{},hProducer{},hTick{};
static std::atomic<bool> active{false};
static std::atomic<unsigned> faults{0},vetoes{0},dropped{0},excluded{0};
static unsigned coalesced=0;
struct Scope {void* animal;uint8_t other;bool allowed;};
static thread_local Scope scope{};
struct Record{uint64_t ms,model;uint32_t id;uint8_t other;};
constexpr size_t kCapacity=256;
static Record ring[kCapacity]{};
static SRWLOCK lock=SRWLOCK_INIT;
static size_t head=0,count=0,overflow=0;
static uint64_t startMs=0;
static double elapsed=0,nextStatus=60;
static bool stopping=false,finished=false;
static void log(const char* s) noexcept {if(api&&api->log)api->log(api->ctx,VISE_LOG_INFO,{s,std::strlen(s)});}
template<class T> static T read(const void* p,size_t off) noexcept {T v;std::memcpy(&v,static_cast<const uint8_t*>(p)+off,sizeof v);return v;}
static bool match(uintptr_t rva,const uint8_t* bytes,size_t n) noexcept{
    __try{return std::memcmp(reinterpret_cast<const void*>(base+rva),bytes,n)==0;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static Scope classify(void* animal,void* other) noexcept {
    Scope s{animal,0,false};
    if(!animal)return s;
    __try {
        // 0 = no other entity (world geometry); 4 = object. 2 vehicles, 3 peds, others excluded.
        if(other){s.other=read<uint8_t>(other,0x30);if(s.other!=4){excluded.fetch_add(1,std::memory_order_relaxed);return s;}}
        s.allowed=true;return s;
    } __except(EXCEPTION_EXECUTE_HANDLER){faults.fetch_add(1,std::memory_order_relaxed);return s;}
}
static bool birdRecord(void* a,Record& r) noexcept {
    __try{
        auto ped=reinterpret_cast<void*>(read<uintptr_t>(a,8)&~uintptr_t(0xf));
        if(!ped||read<uint8_t>(ped,0x30)!=3||!reinterpret_cast<GateFn>(base+kBird)(a))return false;
        r.id=read<uint32_t>(ped,0x9c);
        const auto arch=read<void*>(ped,0x20);
        if(arch){auto info=reinterpret_cast<ModelFn>(base+kModel)(read<uint32_t>(arch,0x5c));if(info)r.model=read<uint64_t>(info,0x60);}
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER){faults.fetch_add(1,std::memory_order_relaxed);return false;}
}
static void enqueue(const Record& r) noexcept {
    if(!TryAcquireSRWLockExclusive(&lock)){dropped.fetch_add(1,std::memory_order_relaxed);return;}
    // Same-frame duplicate callbacks can saturate the ring. Keep raw veto counter unchanged.
    if(count){const auto& tail=ring[(head+count-1)%kCapacity];if(tail.id==r.id&&tail.model==r.model&&tail.ms==r.ms&&tail.other==r.other){++coalesced;ReleaseSRWLockExclusive(&lock);return;}}
    if(count==kCapacity)++overflow;else {ring[(head+count)%kCapacity]=r;++count;}
    ReleaseSRWLockExclusive(&lock);
}
static uint8_t gateDetour(void* a) noexcept{
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    const auto result=reinterpret_cast<GateFn>(origGate)(a);
    // Do not change any of the other 27+ stock callers, even if the same animal is being processed.
    if(!result||!active.load(std::memory_order_relaxed)||caller!=base+kReturn||!scope.allowed||scope.animal!=a)return result;
    Record r{};r.other=scope.other;
    if(!birdRecord(a,r))return result;
    if(!active.load(std::memory_order_relaxed))return result;
    r.ms=GetTickCount64()-startMs;
    vetoes.fetch_add(1,std::memory_order_relaxed);enqueue(r);
    return 0; // native collision-death eligibility gate only
}
static void producerDetour(void* animal,void* other,void* contact,uint64_t token) noexcept{
    const auto prev=scope;
    scope=active.load(std::memory_order_relaxed)?classify(animal,other):Scope{};
    __try{reinterpret_cast<ProducerFn>(origProducer)(animal,other,contact,token);}
    __finally{scope=prev;}
}
// Collision eligibility contacts, NOT proven fatal decisions; bounded transient event state only.
// No cross-thread pointers; repeat only after a verified live ragdoll exit and fresh contacts.
struct Trial {uint32_t id;uint64_t model,first,last,asked,readyAfter;uint8_t contacts,phase;bool observed;};
static Trial trials[64]{};
// Aggregate counters only in the test candidate. No entity histories, IDs or event logs.
static unsigned requests=0,accepted=0,recovered=0,ragdolled=0,rearms=0,repeated=0,rejected=0,skipped=0,unconfirmed=0;
static unsigned injuryWrites=0,lethalTargets=0,injurySkipped=0,injuryConfirmed=0,getupBlocks=0;
static uint64_t nextPoll=0;
static constexpr unsigned maxConcurrent=12;
static constexpr uint64_t recoveryCooldown=500,failedCooldown=2000,candidateLifetime=5000;
static unsigned occupiedPending=0;
// Returns 0 for absent/recycled/dead; 1 for alive; 2 for alive and native ragdoll.
static unsigned resolveTrial(const Trial& t,void*& ped) noexcept {
    ped=nullptr;
    __try {
        auto a=reinterpret_cast<ModelFn>(base+kAnimal)(t.id);if(!a)return 0;
        Record r{};if(!birdRecord(a,r)||r.id!=t.id||r.model!=t.model)return 0;
        auto p=reinterpret_cast<void*>(read<uintptr_t>(a,8)&~uintptr_t(0xf));
        if(!p||reinterpret_cast<GateFn>(base+kDead)(p))return 0;
        auto motion=reinterpret_cast<ModelFn>(base+kMotion)(t.id);if(!motion)return 0;
        ped=p;return (read<uint32_t>(motion,0x4ac)&15u)==6u?2u:1u;
    } __except(EXCEPTION_EXECUTE_HANDLER){faults.fetch_add(1,std::memory_order_relaxed);return 0;}
}
static bool requestRagdoll(void* ped) noexcept {
    // Request selector verified at 04BE473F; this branch reads only selector and two duration ints.
    // Both durations are experimental; engine owns task allocation, submission, recovery.
    alignas(16) uint32_t request[32]{};request[0]=0x4349e22b;request[1]=knockoutMs;request[2]=knockoutMs;
    __try{return reinterpret_cast<RequestFn>(base+kRequest)(ped,request)!=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){faults.fetch_add(1,std::memory_order_relaxed);active.store(false);return false;}
}
// Same-build native health getter and SET_ENTITY_HEALTH ped branch; no synthetic hit counter.
// Apply once when a requested ragdoll is actually observed, not per callback or on failed requests.
static void applyImpact(const Trial& t,void* ped) noexcept {
    using HealthFn=void(*)(void*,float*,float*);
    using SetHealthFn=void(*)(void*,int,const void*,unsigned);
    using BlockFn=void(*)(void*,int);
    __try {
        if(!active.load(std::memory_order_relaxed)||reinterpret_cast<GateFn>(base+kDead)(ped))return;
        reinterpret_cast<BlockFn>(base+kBlockGetup)(ped,knockoutMs);++getupBlocks;
        float hp=0,maxHp=0;
        auto get=reinterpret_cast<HealthFn>(base+kHealth);get(ped,&hp,&maxHp);
        if(!std::isfinite(hp)||!std::isfinite(maxHp)||hp<=0||maxHp<1||maxHp>1000||hp>maxHp+1){++injurySkipped;return;}
        const int damage=static_cast<int>(std::ceil(maxHp*strikeFraction));
        const int target=(std::max)(0,static_cast<int>(hp)-damage);
        alignas(16) const uint64_t source[2]={0,0};
        reinterpret_cast<SetHealthFn>(base+kSetHealth)(ped,target,source,0);++injuryWrites;
        if(target==0){++lethalTargets;return;} // No further raw pointer use after a potentially lethal write.
        void* fresh=nullptr;if(!resolveTrial(t,fresh)||fresh!=ped)return;
        float after=0,afterMax=0;get(fresh,&after,&afterMax);
        if(std::isfinite(after)&&after<=static_cast<float>(target)+0.5f)++injuryConfirmed;
    } __except(EXCEPTION_EXECUTE_HANDLER){faults.fetch_add(1,std::memory_order_relaxed);active.store(false);}
}
static void resetContact(Trial& t,uint64_t now,uint64_t cooldown) noexcept {
    t.phase=0;t.contacts=0;t.first=0;t.last=now;t.readyAfter=now+cooldown;t.observed=false;
}
static void consider(const Record& r) noexcept {
    if(!active.load(std::memory_order_relaxed)||faults.load()>=8||!r.id||!r.model)return;
    const uint64_t now=GetTickCount64()-startMs;
    if(now<r.ms||now-r.ms>300)return;
    Trial* target=nullptr;Trial* empty=nullptr;
    for(auto& t:trials){
        if(t.id==r.id&&t.model==r.model){target=&t;break;}
        if(!empty&&(!t.id||(t.phase==0&&now>=t.readyAfter&&now-t.last>candidateLifetime)))empty=&t;
    }
    if(!target){if(!empty)return;*empty={r.id,r.model,r.ms,r.ms,0,0,1,0,false};return;}
    auto& t=*target;if(t.phase!=0||r.ms<t.readyAfter)return;
    if(t.contacts&&r.ms==t.last)return;
    if(!t.contacts||r.ms<t.last||r.ms-t.first>250){t.first=r.ms;t.contacts=1;}else if(t.contacts<255)++t.contacts;
    t.last=r.ms;
    // The native collision eligibility callback can fire repeatedly on a single strike.
    // Require two distinct contact timestamps to avoid a duplicate callback being a crash.
    if(t.contacts<2||occupiedPending>=maxConcurrent)return;
    void* ped=nullptr;const unsigned state=resolveTrial(t,ped);
    if(state!=1){++skipped;resetContact(t,now,failedCooldown);return;}
    ++requests;if(t.asked)++repeated;t.asked=now;t.observed=false;
    if(requestRagdoll(ped)){++accepted;++occupiedPending;t.phase=1;}
    else{++rejected;resetContact(t,now,failedCooldown);}
}
static void pollTrials() noexcept {
    const uint64_t now=GetTickCount64()-startMs;if(now<nextPoll)return;nextPoll=now+100;
    for(auto& t:trials){
        if(!t.id)continue;
        if(t.phase==0){if(now>=t.readyAfter&&now-t.last>candidateLifetime)t={};continue;}
        void* ped=nullptr;const unsigned state=resolveTrial(t,ped);
        if(!state){--occupiedPending;t={};continue;}
        if(state==2&&!t.observed){t.observed=true;++ragdolled;applyImpact(t,ped);}
        if(t.observed&&state==1){++recovered;++rearms;--occupiedPending;resetContact(t,now,recoveryCooldown);continue;}
        if(now-t.asked>=14000){++unconfirmed;--occupiedPending;resetContact(t,now,failedCooldown);}
    }
}
static void drain(size_t limit) noexcept{
    for(size_t i=0;i<limit;i++){
        Record r{};AcquireSRWLockExclusive(&lock);
        if(!count){ReleaseSRWLockExclusive(&lock);break;}
        r=ring[head];head=(head+1)%kCapacity;--count;ReleaseSRWLockExclusive(&lock);
        consider(r);
    }
}
static void status(const char* tag) noexcept{
    AcquireSRWLockShared(&lock);auto n=count,o=overflow;auto c=coalesced;ReleaseSRWLockShared(&lock);
    char s[600]{};std::snprintf(s,sizeof s,"[STB Gate 1.1.0] %s elapsed=%.1f vetoes=%u excluded_contacts=%u faults=%u queued=%zu overflow=%zu drops=%u requests=%u accepted=%u ragdolled=%u exited_alive=%u rearmed=%u repeated=%u coalesced=%u rejected=%u skipped=%u unconfirmed=%u active_reactions=%u injury_writes=%u lethal_targets=%u injury_skipped=%u injury_confirmed=%u getup_blocks=%u",tag,elapsed,vetoes.load(),excluded.load(),faults.load(),n,o,dropped.load(),requests,accepted,ragdolled,recovered,rearms,repeated,c,rejected,skipped,unconfirmed,occupiedPending,injuryWrites,lethalTargets,injurySkipped,injuryConfirmed,getupBlocks);log(s);
}
static bool remove(vise_handle_t& h) noexcept{
    if(!h.id)return true;
    auto st=api->unregister_hook(api->ctx,h);
    if(st==VISE_ERR_UNAVAILABLE)return false;
    if(st!=VISE_OK)log("[STB Gate 1.1.0] unhook error; inactive forwarding until host cleanup");
    h={};return true;
}
static void VISE_CALL tick(void*,double dt) noexcept {
    if(finished)return;
    if(dt>0&&dt<=1)elapsed+=dt;
    drain(8);pollTrials();
    if constexpr(STB_DIAGNOSTICS!=0){if(!stopping&&elapsed>=nextStatus){status("STATUS");nextStatus+=60;}}
    if(!stopping&&(faults.load()>=8||!active.load())){active.store(false);stopping=true;log("[STB Gate 1.1.0] fault limit; stock eligibility restored");}
    if(stopping){const bool a=remove(hProducer),b=remove(hGate);if(a&&b){drain(kCapacity);status("COMPLETE");finished=true;}}
}
static vise_status_t install(uintptr_t rva,void* detour,void** original,const uint8_t* bytes,size_t n,vise_handle_t& handle) noexcept{
    vise_hook_desc_v1 d{};d.size=sizeof d;d.target_rva=rva;d.detour=detour;d.original=original;d.expected=bytes;d.expected_len=static_cast<uint32_t>(n);return api->register_hook(api->ctx,&d,&handle);
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info){
    constexpr size_t need=offsetof(vise_host_api_v1,unregister_hook)+sizeof(host->unregister_hook);
    if(!host||host->size<need||host->abi_major!=1||host->abi_minor<6||!info)return VISE_ERR_ABI_MISMATCH;
    *info={};info->size=sizeof(*info);info->abi_major=1;info->abi_minor=6;info->name={"Save The Birds collision gate",29};info->version={"1.1.0",5};info->author={"Save The Birds",14};api=host;
    vise_target_image_info_v1 i{};i.size=sizeof i;
    if(host->target_image(host->ctx,&i)!=VISE_OK||i.coff_timestamp!=0x6AF783D4||i.image_size!=kImageSize||i.build.len!=7||!i.build.data||std::memcmp(i.build.data,"1.0.2.1",7)!=0)return VISE_ERR_NOT_SUPPORTED;
    base=static_cast<uintptr_t>(i.base_address);
    if(!base||!match(kReturn-5,callerBytes,sizeof callerBytes)||!match(kBird,birdBytes,sizeof birdBytes)||!match(kModel,modelBytes,sizeof modelBytes)||!match(kAnimal,animalBytes,sizeof animalBytes)||!match(kRequest,requestBytes,sizeof requestBytes)||!match(kDead,deadBytes,sizeof deadBytes)||!match(kMotion,motionBytes,sizeof motionBytes)||!match(kHealth,healthBytes,sizeof healthBytes)||!match(kSetHealth,setHealthBytes,sizeof setHealthBytes)||!match(kBlockGetup,getupBytes,sizeof getupBytes))return VISE_ERR_NOT_SUPPORTED;
    const auto prep=stb_prepare::startup(base);
    if(prep!=stb_prepare::Result::ready){
        if(prep==stb_prepare::Result::created){
            log("[STB 1.1.0] Local damage data generated; restart the game to activate Save The Birds. Gameplay hooks not installed.");
            MessageBoxW(nullptr,L"Setup complete. Close and restart the game once to activate Save The Birds.",L"Save The Birds",MB_OK|MB_ICONINFORMATION|MB_SETFOREGROUND);
        }else if(prep==stb_prepare::Result::conflict){
            log("[STB 1.1.0] Conflicting damage override; existing file left untouched; mod inactive.");
            MessageBoxW(nullptr,L"An incompatible damage override already exists. Save The Birds is inactive and did not change the file.",L"Save The Birds",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND);
        }else{
            log("[STB 1.1.0] Local damage preparation unavailable; mod inactive; no gameplay hooks installed.");
            MessageBoxW(nullptr,L"Save The Birds could not prepare the required damage file. The mod is inactive. Check your game build and select your own common.rpf on the next launch.",L"Save The Birds",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND);
        }
        return VISE_OK;
    }
    int32_t supported=0;if(host->query_capability(host->ctx,{"hooks",5},&supported)!=VISE_OK||!supported)return VISE_ERR_NOT_SUPPORTED;
    auto st=host->register_tick(host->ctx,tick,nullptr,&hTick);if(st!=VISE_OK)return st;
    st=install(kGate,reinterpret_cast<void*>(&gateDetour),&origGate,gateBytes,sizeof gateBytes,hGate);
    if(st!=VISE_OK){host->unregister_tick(host->ctx,hTick);return st;}
    st=install(kProducer,reinterpret_cast<void*>(&producerDetour),&origProducer,producerBytes,sizeof producerBytes,hProducer);
    if(st!=VISE_OK){stopping=true;log("[STB Gate 1.1.0] producer hook unavailable; stock gate unchanged");return VISE_OK;}
    startMs=GetTickCount64();active.store(true);
    log("[STB Gate 1.1.0] START bird-only repeatable native ragdoll; 7500ms native ragdoll/getup block; 30% stock max health per observed reaction; no lifetime hit counter");return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*){active.store(false);drain(kCapacity);if constexpr(STB_DIAGNOSTICS!=0)status("SHUTDOWN");}










