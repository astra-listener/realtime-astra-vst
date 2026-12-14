// Inspect the exported effect through the host API, independently of the processor tests.
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/base/ibstream.h>
#include <algorithm>
#include <vector>
#include <cstring>
#include <iostream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#define REQUIRE(x) do { if (!(x)) { std::cerr << "Failed: " #x << '\n'; return 1; } } while(false)

namespace {
using namespace Steinberg;

// In-memory host stream for the exported VST3 component, owned by the test.
struct StateStream final : IBStream {
    std::vector<char> data;
    size_t position=0;
    uint32 refs=1;
    uint32 PLUGIN_API addRef() override { return ++refs; }
    uint32 PLUGIN_API release() override { return --refs; }
    tresult PLUGIN_API queryInterface(const TUID id,void** out) override {
        *out=nullptr;
        if (std::memcmp(id,IBStream_iid,sizeof(TUID)) && std::memcmp(id,FUnknown_iid,sizeof(TUID)))
            return kNoInterface;
        *out=static_cast<IBStream*>(this);
        addRef();
        return kResultOk;
    }
    tresult PLUGIN_API read(void* buffer,int32 count,int32* actual) override {
        if (count<0) return kInvalidArgument;
        auto n=std::min(size_t(count),data.size()-position);
        if (n) std::memcpy(buffer,data.data()+position,n);
        if (actual) *actual=int32(n);
        position+=n;
        return n ? kResultOk : kResultFalse;
    }
    tresult PLUGIN_API write(void* buffer,int32 count,int32* actual) override {
        if (count<0) return kInvalidArgument;
        if (position+count>data.size()) data.resize(position+count);
        if (count) std::memcpy(data.data()+position,buffer,count);
        position+=count;
        if (actual) *actual=count;
        return kResultOk;
    }
    tresult PLUGIN_API seek(int64 offset,int32 mode,int64* actual) override {
        int64 base=mode==kIBSeekCur ? int64(position) : mode==kIBSeekEnd ? int64(data.size()) : 0;
        if (offset < -base || offset>int64(data.size())-base) return kInvalidArgument;
        position=size_t(base+offset);
        if (actual) *actual=int64(position);
        return kResultOk;
    }
    tresult PLUGIN_API tell(int64* actual) override {
        *actual=int64(position);
        return kResultOk;
    }
};
}

int main(int argc,char** argv) {
    using namespace Steinberg;
    using namespace Steinberg::Vst;
    REQUIRE(argc==2);
   #ifdef _WIN32
    auto module=LoadLibraryA(argv[1]);
    REQUIRE(module);
    auto symbol=[&](const char* name){return GetProcAddress(module,name);};
    auto init=reinterpret_cast<bool(*)()>(symbol("InitDll"));
    auto closeModule=reinterpret_cast<bool(*)()>(symbol("ExitDll"));
    REQUIRE(init && init());
   #else
    auto module=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    REQUIRE(module);
    auto symbol=[&](const char* name){return dlsym(module,name);};
    auto init=reinterpret_cast<bool(*)(void*)>(symbol("ModuleEntry"));
    auto closeModule=reinterpret_cast<bool(*)()>(symbol("ModuleExit"));
    REQUIRE(init && init(module));
   #endif
    auto getFactory=reinterpret_cast<IPluginFactory*(PLUGIN_API*)()>(symbol("GetPluginFactory"));
    REQUIRE(getFactory);
    auto* factory=getFactory();
    REQUIRE(factory);
    bool found=false;
    for (int i=0;i<factory->countClasses();++i) {
        PClassInfo info{};
        REQUIRE(factory->getClassInfo(i,&info)==kResultOk);
        if (std::strcmp(info.category,kVstAudioEffectClass)!=0) continue;
        void* instance=nullptr;
        REQUIRE(factory->createInstance(info.cid,IComponent_iid,&instance)==kResultOk && instance);
        auto* component=static_cast<IComponent*>(instance);
        REQUIRE(component->initialize(nullptr)==kResultOk);
        REQUIRE(component->getBusCount(kAudio,kInput)==1);
        REQUIRE(component->getBusCount(kAudio,kOutput)==1);
        REQUIRE(component->getBusCount(kEvent,kInput)==1);
        REQUIRE(component->getBusCount(kEvent,kOutput)==0);
        BusInfo bus{};
        REQUIRE(component->getBusInfo(kEvent,kInput,0,bus)==kResultOk);
        REQUIRE(bus.channelCount==16 && (bus.flags&BusInfo::kDefaultActive));
        REQUIRE(component->activateBus(kEvent,kInput,0,true)==kResultOk);
        StateStream saved,restored;
        REQUIRE(component->getState(&saved)==kResultOk);
        // Edit a word in the stored prompt without changing its byte length.
        const char word[]="pianist";
        auto match=std::search(saved.data.begin(),saved.data.end(),word,word+7);
        REQUIRE(match!=saved.data.end());
        std::copy_n("teacher",7,match);
        saved.position=0;
        REQUIRE(component->setState(&saved)==kResultOk);
        REQUIRE(component->getState(&restored)==kResultOk && restored.data==saved.data);
        REQUIRE(component->terminate()==kResultOk);
        component->release();
        found=true;
    }
    factory->release();
    REQUIRE(found && closeModule && closeModule());
   #ifdef _WIN32
    FreeLibrary(module);
   #else
    dlclose(module);
   #endif
    std::cout << "VST3 audio in/out 16-channel MIDI input and state round trip verified\n";
}
