#include "Protocol.h"
#include <thread>
#if JUCE_WINDOWS
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#include <condition_variable>
#endif

namespace astra {
using namespace std::chrono_literals;
#if JUCE_WINDOWS
namespace {
struct Handle {
    HINTERNET value;
    ~Handle() { if (value) WinHttpCloseHandle(value); }
};

// WinHTTP can still be using the body and read buffer after cancellation.
// HANDLE_CLOSING is its last callback. Keep all request storage alive until then.
struct Operation {
    std::mutex lock;
    std::condition_variable changed;
    DWORD last=0, length=0, error=0;
    NetworkTimes times;
    char buffer[16384];
    bool websocket=false;
    WINHTTP_WEB_SOCKET_BUFFER_TYPE kind{};
    static void CALLBACK notify(HINTERNET,DWORD_PTR context,DWORD status,void* info,DWORD size) {
        if (!context) return;
        auto& self=*reinterpret_cast<Operation*>(context);
        std::lock_guard guard(self.lock);
        auto now=Clock::now();
        // Progress notifications must never overwrite completion signals.
        if (status==WINHTTP_CALLBACK_STATUS_CONNECTING_TO_SERVER) { self.times.connecting=now; return; }
        if (status==WINHTTP_CALLBACK_STATUS_CONNECTED_TO_SERVER) { self.times.connected=now; return; }
        if (status==WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE) self.times.uploaded=now;
        if (status==WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE) self.times.headers=now;
        if (status==WINHTTP_CALLBACK_STATUS_READ_COMPLETE && size && self.times.body==Time{})
            self.times.body=now;
        if (self.websocket && status==WINHTTP_CALLBACK_STATUS_READ_COMPLETE && info && size==sizeof(WINHTTP_WEB_SOCKET_STATUS)) {
            auto& read=*static_cast<WINHTTP_WEB_SOCKET_STATUS*>(info);
            self.kind=read.eBufferType;
            size=read.dwBytesTransferred;
        }
        if (status==WINHTTP_CALLBACK_STATUS_HANDLE_CREATED) return;
        self.last=status;
        self.length=size;
        if (status==WINHTTP_CALLBACK_STATUS_REQUEST_ERROR)
            self.error=static_cast<WINHTTP_ASYNC_RESULT*>(info)->dwError;
        self.changed.notify_one();
    }
    bool wait(DWORD wanted,const Cancel& cancelled,Time deadline) {
        std::unique_lock guard(lock);
        while (last!=wanted && last!=WINHTTP_CALLBACK_STATUS_REQUEST_ERROR) {
            if (cancelled()) return false;
            if (Clock::now()>=deadline) { error=ERROR_WINHTTP_TIMEOUT; return false; }
            changed.wait_for(guard,25ms);
        }
        return std::exchange(last,0u)==wanted;
    }
};
struct Request {
    HINTERNET value;
    Operation& op;
    ~Request() {
        WinHttpCloseHandle(value);
        std::unique_lock guard(op.lock);
        op.changed.wait(guard,[this]{ return op.last==WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING; });
    }
};

Http live(const std::string& body,const Cancel& cancelled,const Sink& sink) {
    auto deadline=Clock::now()+45s;
    auto key=juce::SystemStats::getEnvironmentVariable("OPENAI_API_KEY",{}).trim();
    if (key.isEmpty() || key.containsAnyOf("\r\n")) return {401};
    S headers=("Content-Type: application/json\r\nAuthorization: Bearer "+key+"\r\n");
    Http network{0,"network error"};
    Handle session{WinHttpOpen(L"AstraListener/0.8.0",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                nullptr,nullptr,WINHTTP_FLAG_ASYNC)};
    if (!session.value || !WinHttpSetTimeouts(session.value,10000,10000,45000,45000)) return network;
    Handle host{WinHttpConnect(session.value,L"api.openai.com",INTERNET_DEFAULT_HTTPS_PORT,0)};
    if (!host.value) return network;
    Operation op;
    Handle raw{WinHttpOpenRequest(host.value,L"POST",L"/v1/responses",nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE)};
    auto h=raw.value;
    DWORD disable=WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES;
    auto context=reinterpret_cast<DWORD_PTR>(&op);
    if (!h || !WinHttpSetOption(h,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable))
        || !WinHttpSetOption(h,WINHTTP_OPTION_CONTEXT_VALUE,&context,sizeof(context))
        || WinHttpSetStatusCallback(h,Operation::notify,
            WINHTTP_CALLBACK_FLAG_SENDREQUEST_COMPLETE | WINHTTP_CALLBACK_FLAG_HEADERS_AVAILABLE |
            WINHTTP_CALLBACK_FLAG_READ_COMPLETE | WINHTTP_CALLBACK_FLAG_REQUEST_ERROR |
            WINHTTP_CALLBACK_FLAG_CONNECT_TO_SERVER | WINHTTP_CALLBACK_FLAG_HANDLES,0)==WINHTTP_INVALID_STATUS_CALLBACK) return network;
    Request request{std::exchange(raw.value,nullptr),op};
    auto failure=[&]() -> Http {
        std::lock_guard guard(op.lock);
        return {0,op.error==ERROR_WINHTTP_TIMEOUT ? "timeout" : "network error",-1,op.times};
    };
    if (cancelled() || !WinHttpSendRequest(h,headers.toWideCharPointer(),DWORD(-1),const_cast<char*>(body.data()),
                DWORD(body.size()),DWORD(body.size()),context)
        || !op.wait(WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE,cancelled,deadline)
        || cancelled() || !WinHttpReceiveResponse(h,nullptr)
        || !op.wait(WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE,cancelled,deadline)) return failure();

    DWORD code=0, size=sizeof(code);
    if (!WinHttpQueryHeaders(h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&size,nullptr))
        return network;
    Http out{int(code)};
    wchar_t retry[128]{};
    size=sizeof(retry);
    if (code==429 && WinHttpQueryHeaders(h,WINHTTP_QUERY_RETRY_AFTER,nullptr,retry,&size,nullptr)) {
        S value(retry);
        SYSTEMTIME date{};
        if (value.containsOnly("0123456789.") && value.containsAnyOf("0123456789"))
            out.retry=std::min(value.getDoubleValue(),4294967295.);
        else if (WinHttpTimeToSystemTime(retry,&date)) {
            juce::Time when(date.wYear,date.wMonth-1,date.wDay,date.wHour,date.wMinute,date.wSecond,0,false);
            out.retry=std::max(0.,(when-juce::Time::getCurrentTime()).inSeconds());
        }
    }
    std::string problem;
    while (!cancelled()) {
        if (Clock::now()>=deadline) return {0,"timeout",-1,op.times};
        if (!WinHttpReadData(h,op.buffer,sizeof(op.buffer),nullptr)
            || !op.wait(WINHTTP_CALLBACK_STATUS_READ_COMPLETE,cancelled,deadline)) return failure();
        if (!op.length) break;
        if (code==200) {
            if (!sink({op.buffer,op.length})) break;
        } else {
            problem.append(op.buffer,op.length);
            if (problem.size()>65536) break;
        }
    }
    if (!problem.empty()) {
        auto e=juce::JSON::parse(S::fromUTF8(problem.data(),int(problem.size())))["error"];
        out.error=e["code"].toString();
        if (out.error.isEmpty()) out.error=e["type"].toString();
    }
    out.times=op.times;
    return out;
}
}
#endif


#if JUCE_WINDOWS
namespace {
// WinHTTP notifies on its own threads. The socket and upgrade request use
// separate contexts so closing the request cannot signal a socket read.
struct Socket {
    Handle session{},host{};
    Operation op;
    HINTERNET ws=nullptr;
    ~Socket() { close(); }
    void close() {
        if (ws) { Request finish{std::exchange(ws,nullptr),op}; }
    }
    Http connect(const Cancel& cancelled,Time deadline) {
        auto key=juce::SystemStats::getEnvironmentVariable("OPENAI_API_KEY",{}).trim();
        if (key.isEmpty() || key.containsAnyOf("\r\n")) return {401};
        S headers="Authorization: Bearer "+key+"\r\n";
        Http failed{0,"WebSocket handshake failed"};
        session.value=WinHttpOpen(L"AstraListener/0.8.0",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  nullptr,nullptr,WINHTTP_FLAG_ASYNC);
        if (!session.value || !WinHttpSetTimeouts(session.value,10000,10000,45000,45000)) return failed;
        host.value=WinHttpConnect(session.value,L"api.openai.com",INTERNET_DEFAULT_HTTPS_PORT,0);
        if (!host.value) return failed;
        Operation upgrade;
        Handle raw{WinHttpOpenRequest(host.value,L"GET",L"/v1/responses",nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE)};
        auto h=raw.value;
        DWORD disable=WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES;
        auto context=reinterpret_cast<DWORD_PTR>(&upgrade);
        if (!h || !WinHttpSetOption(h,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable))
            || !WinHttpSetOption(h,WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET,nullptr,0)
            || !WinHttpSetOption(h,WINHTTP_OPTION_CONTEXT_VALUE,&context,sizeof(context))
            || WinHttpSetStatusCallback(h,Operation::notify,
                WINHTTP_CALLBACK_FLAG_SENDREQUEST_COMPLETE | WINHTTP_CALLBACK_FLAG_HEADERS_AVAILABLE |
                WINHTTP_CALLBACK_FLAG_CONNECT_TO_SERVER | WINHTTP_CALLBACK_FLAG_HANDLES |
                WINHTTP_CALLBACK_FLAG_READ_COMPLETE | WINHTTP_CALLBACK_FLAG_WRITE_COMPLETE |
                WINHTTP_CALLBACK_FLAG_REQUEST_ERROR,0)==WINHTTP_INVALID_STATUS_CALLBACK) return failed;
        Request request{std::exchange(raw.value,nullptr),upgrade};
        if (cancelled() || !WinHttpSendRequest(h,headers.toWideCharPointer(),DWORD(-1),nullptr,0,0,context)
            || !upgrade.wait(WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE,cancelled,deadline)
            || !WinHttpReceiveResponse(h,nullptr)
            || !upgrade.wait(WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE,cancelled,deadline)) return failed;
        DWORD code=0, size=sizeof(code);
        if (!WinHttpQueryHeaders(h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&size,nullptr))
            return failed;
        if (code!=101) return {int(code),"WebSocket upgrade refused"};
        op.websocket=true;
        ws=WinHttpWebSocketCompleteUpgrade(h,reinterpret_cast<DWORD_PTR>(&op));
        if (!ws) return failed;
        return {101,{},-1,upgrade.times};
    }
    Http exchange(const std::string& body,const Cancel& cancelled,const Sink& sink) {
        auto deadline=Clock::now()+90s;
        Http result{101};
        if (!ws) {
            result=connect(cancelled,deadline);
            if (!ws) return result;
        }
        auto failure=[&]() -> Http {
            close(); // complete outstanding async operations before returning the body
            return {0,cancelled()?"cancelled":"WebSocket interrupted. Take stopped.",-1,result.times};
        };
        if (cancelled() || WinHttpWebSocketSend(ws,WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,
                const_cast<char*>(body.data()),DWORD(body.size()))!=NO_ERROR
            || !op.wait(WINHTTP_CALLBACK_STATUS_WRITE_COMPLETE,cancelled,deadline)) return failure();
        result.times.uploaded=Clock::now();
        std::string message;
        while (!cancelled() && Clock::now()<deadline) {
            if (WinHttpWebSocketReceive(ws,op.buffer,sizeof(op.buffer),nullptr,nullptr)!=NO_ERROR ||
                !op.wait(WINHTTP_CALLBACK_STATUS_READ_COMPLETE,cancelled,deadline)) return failure();
            if (result.times.body==Time{}) result.times.body=Clock::now();
            if (op.kind!=WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE &&
                op.kind!=WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) return failure();
            if (op.length>sizeof(op.buffer) || message.size()+op.length>2*1024*1024) return failure();
            message.append(op.buffer,op.length);
            if (op.kind==WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) {
                // Feed one whole WebSocket JSON event to the existing SSE parser.
                if (!sink("data: "+message+"\n\n")) return result;
                message.clear();
            }
        }
        return failure();
    }
};
}
#endif
Transport openSocket() {
   #if JUCE_WINDOWS
    return [socket=std::make_shared<Socket>()](const Config&,const std::string& body,const Cancel& cancel,const Sink& sink) {
        return socket->exchange(body,cancel,sink);
    };
   #else
    return send;
   #endif
}

Http send(const Config& config,const std::string& body,const Cancel& cancelled,const Sink& sink) {
    if (config.live) {
       #if JUCE_WINDOWS
        return live(body,cancelled,sink);
       #else
        return {0,"Live requires Windows"};
       #endif
    }
    if (config.mock==Mock::slow)
        for (int i=0;i<1300 && !cancelled();++i) std::this_thread::sleep_for(10ms);
    if (cancelled()) return {0,"cancelled"};
    if (config.mock==Mock::timeout) return {0,"timeout"};
    if (config.mock==Mock::unauthorized) return {401};
    if (config.mock==Mock::limited) return {429,{},30};
    if (config.mock==Mock::broken) { sink("data: {oops}\n\n"); return {200}; }
    std::string text=config.mock==Mock::quiet ? "[QUIET]" : "Simulated observation";
    std::string events="data: {\"type\":\"response.output_text.delta\",\"delta\":\""+text+"\"}\n\n"
        "data: {\"type\":\"response.completed\",\"response\":{\"model\":\"mock\",\"status\":\"completed\","
        "\"output\":[{\"type\":\"message\",\"content\":[{\"type\":\"output_text\",\"text\":\""+text+"\"}]}],"
        "\"usage\":{\"input_tokens\":1000,\"input_tokens_details\":{\"cached_tokens\":0},"
        "\"output_tokens\":200,\"output_tokens_details\":{\"reasoning_tokens\":80}}}}\n\n";
    for (size_t i=0;i<events.size() && !cancelled();i+=13)
        if (!sink(std::string_view(events).substr(i,13))) break;
    return {200};
}
}
