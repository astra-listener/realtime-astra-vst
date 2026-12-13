// Inspect the exported effect through the host API, independently of the processor tests.
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <cstring>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#define REQUIRE(x) do { if (!(x)) { std::cerr << "Failed: " #x << '\n'; return 1; } } while(false)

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
    std::cout << "VST3 audio in/out and 16-channel MIDI input verified\n";
}
