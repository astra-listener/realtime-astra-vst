#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <winsock2.h>
 #include <ws2tcpip.h>
 #include <bcrypt.h>
 #include <iphlpapi.h>
#else
 #include <arpa/inet.h>
 #include <fcntl.h>
 #include <unistd.h>
 #include <sys/socket.h>
 #include <fstream>
#endif
#include "Companion.h"
#include "AstraWeb.h"

namespace astra {
namespace {
#if JUCE_WINDOWS
using Socket=SOCKET;
constexpr auto invalid=INVALID_SOCKET;
bool nonblocking(Socket s) { u_long on=1; return ioctlsocket(s,FIONBIO,&on)==0; }
bool blocked() { return WSAGetLastError()==WSAEWOULDBLOCK; }
void closeSocket(Socket s) { closesocket(s); }
constexpr int sendFlags=0;
#else
using Socket=int;
constexpr int invalid=-1;
bool nonblocking(Socket s) { return fcntl(s,F_SETFL,O_NONBLOCK)==0; }
bool blocked() { return errno==EWOULDBLOCK || errno==EAGAIN || errno==EINTR; }
void closeSocket(Socket s) { ::close(s); }
constexpr int sendFlags=MSG_NOSIGNAL;
#endif

S pairingKey() {
    unsigned char bytes[16];
   #if JUCE_WINDOWS
    if (BCryptGenRandom(nullptr,bytes,sizeof(bytes),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0) return {};
   #else
    if (!std::ifstream("/dev/urandom",std::ios::binary).read(reinterpret_cast<char*>(bytes),sizeof(bytes))) return {};
   #endif
    return S::toHexString(bytes,sizeof(bytes),0).toLowerCase();
}

bool localNetwork(uint32_t address) {
    auto a=address>>24, b=(address>>16)&255;
    return a==127 || a==10 || (a==192 && b==168) || (a==172 && b>=16 && b<=31);
}

S timestamp(double seconds) {
    return S(int(seconds)/60)+":"+S(int(seconds)%60).paddedLeft('0',2);
}

using namespace std::chrono_literals;
constexpr auto headers="Cache-Control: no-store\r\nConnection: close\r\n"
    "Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'\r\n"
    "X-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n"
    "Cross-Origin-Resource-Policy: same-origin\r\n";

struct Client {
    Socket socket=invalid;
    enum Stage { reading, file, events } stage=reading;
    std::string request,out;
    size_t offset=0;
    uint64_t version=0;
    Time last=Clock::now();
    void discard() {
        if (socket!=invalid) closeSocket(socket);
        *this={};
    }
    void resource(const char* mime,const char* data,int length) {
        stage=file;
        out=std::string("HTTP/1.1 200 OK\r\n")+headers+"Content-Type: "+mime+"\r\nContent-Length: "
            +std::to_string(length)+"\r\n\r\n";
        out.append(data,size_t(length));
    }
    void respond(const std::string& path,const std::string& feed) {
        if (path=="/") resource("text/html; charset=utf-8",AstraWeb::index_html,AstraWeb::index_htmlSize);
        else if (path=="/app.js") resource("text/javascript; charset=utf-8",AstraWeb::app_js,AstraWeb::app_jsSize);
        else if (path=="/app.css") resource("text/css; charset=utf-8",AstraWeb::app_css,AstraWeb::app_cssSize);
        else if (path==feed) {
            stage=events;
            out=std::string("HTTP/1.1 200 OK\r\n")+headers+"Content-Type: text/event-stream\r\n\r\n";
        } else {
            stage=file;
            out=std::string("HTTP/1.1 404 Not Found\r\n")+headers+"Content-Length: 0\r\n\r\n";
        }
    }
    // One nonblocking read/write per pass. A slow peer cannot stall the DAW
    // or grow a queue of stale observations.
    bool step(const std::string& feed,const std::string& state,uint64_t serial,Time now) {
        char buffer[4096];
        auto count=::recv(socket,buffer,sizeof(buffer),0);
        if (count==0 || (count<0 && !blocked())) return false;
        if (count>0) {
            if (stage!=reading || request.size()+size_t(count)>8192) return false;
            request.append(buffer,size_t(count));
            if (request.find("\r\n\r\n")!=std::string::npos) {
                auto end=request.find(' ',4);
                if (!request.starts_with("GET ") || end==std::string::npos ||
                    request.substr(end,8)!=" HTTP/1.") respond("",feed);
                else respond(request.substr(4,end-4),feed);
                request.clear();
            }
        }
        if (stage==events && out.empty()) {
            if (serial!=version) {
                out="data: "+state+"\n\n";
                version=serial;
            } else if (now-last>=2s) out="event: pulse\ndata: 1\n\n";
        }
        if (now-last>5s) return false;
        if (!out.empty()) {
            auto n=::send(socket,out.data()+offset,int(out.size()-offset),sendFlags);
            if (n<0) return blocked();
            if (!n) return false;
            offset+=size_t(n);
            last=now;
            if (offset==out.size()) {
                if (stage==file) return false;
                out.clear();
                offset=0;
            }
        }
        return true;
    }
};
}

bool Companion::visible(const Turn& t) {
    auto text=t.result.text.trim();
    return text.isNotEmpty() && (t.result.status=="complete"
        || (t.result.status=="pending" && !S("[QUIET]").startsWith(text)));
}

std::string Companion::snapshot(const View& view) {
    juce::Array<juce::var> comments;
    for (auto it=view.rows.rbegin();it!=view.rows.rend() && comments.size()<6;++it) {
        if (!visible(*it)) continue;
        juce::var entry(new juce::DynamicObject());
        auto* obj=entry.getDynamicObject();
        obj->setProperty("id",S(it->session)+"-"+S(it->number));
        obj->setProperty("range",timestamp(it->start)+" - "+timestamp(it->end));
        obj->setProperty("text",it->result.text.substring(0,2048));
        obj->setProperty("streaming",it->result.status=="pending");
        comments.add(entry);
    }
    juce::var payload(new juce::DynamicObject());
    auto* obj=payload.getDynamicObject();
    obj->setProperty("comments",comments);
    obj->setProperty("active",view.running);
    obj->setProperty("mode",view.config.live?"Live":"Mock");
    obj->setProperty("state",view.finishing?"Finishing":!view.running?"Stopped":"Listening");
    return juce::JSON::toString(payload,true).toStdString();
}

void Companion::publish(const View& view) {
    auto value=snapshot(view);
    std::lock_guard lock(mutex);
    if (value!=latest) {
        latest=std::move(value);
        ++revision;
    }
}

juce::StringArray Companion::addresses() {
    juce::StringArray result;
   #if JUCE_WINDOWS
    // Prefer the home network over host-only virtual adapters. Enumerating
    // gateways needs no probe, DNS lookup or connection to the Internet.
    ULONG size=16384;
    std::vector<unsigned char> storage;
    for (int attempt=0;attempt<3;++attempt) {
        storage.resize(size);
        auto* adapters=reinterpret_cast<IP_ADAPTER_ADDRESSES*>(storage.data());
        auto status=GetAdaptersAddresses(AF_INET,GAA_FLAG_INCLUDE_GATEWAYS,nullptr,adapters,&size);
        if (status==ERROR_BUFFER_OVERFLOW) continue;
        if (status!=NO_ERROR) break;
        for (bool gateway:{true,false}) {
            for (auto* a=adapters;a;a=a->Next) {
                if (a->OperStatus!=IfOperStatusUp || (a->FirstGatewayAddress!=nullptr)!=gateway) continue;
                for (auto* u=a->FirstUnicastAddress;u;u=u->Next) {
                    auto* ip=reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr);
                    if (!ip || ip->sin_family!=AF_INET) continue;
                    auto host=ntohl(ip->sin_addr.s_addr);
                    char address[INET_ADDRSTRLEN];
                    if (localNetwork(host) && (host>>24)!=127 &&
                        inet_ntop(AF_INET,&ip->sin_addr,address,sizeof(address)))
                        result.addIfNotAlreadyThere(S(address)+"  "+S(a->FriendlyName));
                }
            }
        }
        break;
    }
    if (result.isEmpty())
   #endif
    for (auto& ip:juce::IPAddress::getAllAddresses()) {
        in_addr addr{};
        auto text=ip.toString();
        if (inet_pton(AF_INET,text.toRawUTF8(),&addr)==1 && localNetwork(ntohl(addr.s_addr))
            && !text.startsWith("127.")) result.addIfNotAlreadyThere(text);
    }
    result.add("127.0.0.1");
    return result;
}

Companion::~Companion() { stop(); }

S Companion::start(const S& host) {
    stop();
    sockaddr_in address{};
    address.sin_family=AF_INET;
    if (inet_pton(AF_INET,host.toRawUTF8(),&address.sin_addr)!=1 ||
        !localNetwork(ntohl(address.sin_addr.s_addr))) return "Choose a private network address.";
    auto key=pairingKey();
    if (key.length()!=32) return "Could not generate a private pairing link.";
   #if JUCE_WINDOWS
    WSADATA info{};
    if (WSAStartup(MAKEWORD(2,2),&info)!=0) return "Windows networking unavailable.";
    int size=sizeof(address);
   #else
    socklen_t size=sizeof(address);
   #endif
    auto listener=::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if (listener!=invalid && nonblocking(listener)
        && ::bind(listener,reinterpret_cast<sockaddr*>(&address),sizeof(address))==0
        && ::listen(listener,12)==0
        && ::getsockname(listener,reinterpret_cast<sockaddr*>(&address),&size)==0) {
        link="http://"+host+":"+S(int(ntohs(address.sin_port)))+"/#"+key;
        stopping=false;
        publish({});
        try {
            worker=std::thread(&Companion::serve,this,uintptr_t(listener),key.toStdString());
            return {};
        } catch (...) { link.clear(); }
    }
    if (listener!=invalid) closeSocket(listener);
   #if JUCE_WINDOWS
    WSACleanup();
   #endif
    return "Cannot listen here. Choose another network.";
}

void Companion::stop() {
    if (!active()) return;
    stopping=true;
    worker.join();
   #if JUCE_WINDOWS
    WSACleanup();
   #endif
    link.clear();
    latest.clear();
    connected=0;
}

void Companion::serve(uintptr_t raw,std::string key) {
    auto listener=Socket(raw);
    std::array<Client,12> clients;
    auto feed="/events/"+key;
    uint64_t serial=0;
    std::string state;
    while (!stopping) {
        {
            std::lock_guard lock(mutex);
            if (serial!=revision) { serial=revision; state=latest; }
        }
        auto now=Clock::now();
        int viewers=0;
        for (auto& c:clients) {
            if (c.socket!=invalid && !c.step(feed,state,serial,now)) c.discard();
            if (c.stage==Client::events) ++viewers;
        }
        connected=viewers;
        for (auto& c:clients) {
            if (c.socket!=invalid) continue;
            sockaddr_in remote{};
           #if JUCE_WINDOWS
            int length=sizeof(remote);
           #else
            socklen_t length=sizeof(remote);
           #endif
            auto s=::accept(listener,reinterpret_cast<sockaddr*>(&remote),&length);
            if (s==invalid) break;
            if (!localNetwork(ntohl(remote.sin_addr.s_addr)) || !nonblocking(s)) {
                closeSocket(s);
                continue;
            }
            c.socket=s;
            c.last=now;
        }
        std::this_thread::sleep_for(20ms);
    }
    for (auto& c:clients) c.discard();
    closeSocket(listener);
}
}
