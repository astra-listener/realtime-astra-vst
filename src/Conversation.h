#pragma once
#include "Protocol.h"

namespace astra {
// Owned by a single take. Only one request worker at a time may touch it.
class Conversation {
public:
    struct Request {
        std::string item,body;
        double start=0,end=0,origin=0,reserve=0;
        bool replay=false;
        bool fits(double spent,int budget) const { return spent+reserve<=budget; }
    };
    Request prepare(Clip&);
    void commit(Request&&,const Result&);
    Transport wire;
private:
    struct Entry {
        double start;
        std::string input,reply;
    };
    std::deque<Entry> turns;
    S parent;
    double cursor=0;
    int tokens=0;
};
Transport openSocket();
}
