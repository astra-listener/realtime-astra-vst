#pragma once
#include "Engine.h"

namespace astra {
// Editor-owned. The network thread receives only a bounded display snapshot.
// It has no link back to the processor, editor, transport or credentials.
class Companion final {
public:
    Companion()=default;
    ~Companion();
    Companion(const Companion&)=delete;
    Companion& operator=(const Companion&)=delete;
    static juce::StringArray addresses();
    S start(const S& address);
    void stop();
    bool active() const { return worker.joinable(); }
    int viewers() const { return connected.load(); }
    const S& url() const { return link; }
    void publish(const View&);
    static bool visible(const Turn&);
    static std::string snapshot(const View&);
private:
    std::thread worker;
    std::atomic<bool> stopping{false};
    std::atomic<int> connected{0};
    S link;
    std::mutex mutex;
    std::string latest;
    uint64_t revision=0;
    void serve(uintptr_t listener,std::string key);
};
}
