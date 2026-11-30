#pragma once
#include <switch.h>
#include <array>
#include <algorithm>
#include <cstddef>
#include <iterator>
// sys-clk API v4 wire ABI, independently wrapped from the upstream public IPC
// specification: retronx-team/sys-clk common/include/sysclk/{ipc,clock_manager,board}.h.
// Original interface: Beer-Ware license, p-sam, natinusala, m4x.
namespace ul::glassnx {
struct ClockContext {
    u8 enabled; u8 padding[7];u64 applicationId;u32 profile;
    u32 freqs[3],realFreqs[3],overrideFreqs[3],temps[3];s32 power[2];u32 ramLoad[2];
};
static_assert(sizeof(ClockContext)==88 && offsetof(ClockContext,profile)==16);
struct ClockProfiles {u32 mhz[5][3];};
static_assert(sizeof(ClockProfiles)==60);
inline constexpr u32 ClockPresets[3][3]={{0,0,0},{1122,384,1600},{1224,460,1600}};
class ClockClient {
    Service srv{};
public:
    ClockClient()=default;
    ClockClient(const ClockClient&)=delete;
    ~ClockClient(){if(serviceIsActive(&srv))serviceClose(&srv);}
    bool Open(){
        // Same availability probe as upstream sys-clk client; do not wait for absent service.
        Handle handle=INVALID_HANDLE;
        const auto name=smEncodeName("sys:clk");
        if(R_SUCCEEDED(smRegisterService(&handle,name,false,1))){
            smUnregisterService(name);svcCloseHandle(handle);return false;
        }
        if(R_FAILED(smGetService(&srv,"sys:clk")))return false;
        u32 version=0;return R_SUCCEEDED(serviceDispatchOut(&srv,0,version))&&version==4;
    }
    bool Read(ClockContext &out){return R_SUCCEEDED(serviceDispatchOut(&srv,2,out))&&out.profile<5;}
    bool GetProfiles(u64 id,ClockProfiles &out){return R_SUCCEEDED(serviceDispatchInOut(&srv,5,id,out));}
    bool SetProfiles(u64 id,const ClockProfiles &profiles){
        struct {u64 id;ClockProfiles profiles;u32 padding;} in{id,profiles,0};
        static_assert(sizeof(in)==72);
        return R_SUCCEEDED(serviceDispatchIn(&srv,6,in));
    }
    bool Supports(u32 module,u32 hz){
        struct {u32 module,maxCount;} in{module,32};
        u32 count=0;std::array<u32,32> values{};
        const auto rc=serviceDispatchInOut(&srv,11,in,count,
            .buffer_attrs={SfBufferAttr_HipcAutoSelect|SfBufferAttr_Out},
            .buffers={{values.data(),values.size()*sizeof(u32)}});
        return R_SUCCEEDED(rc)&&count<=values.size()&&std::find(values.begin(),values.begin()+count,hz)!=values.begin()+count;
    }
};
}
