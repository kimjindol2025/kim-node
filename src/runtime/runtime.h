/**
 * kim-node Runtime Header
 * QuickJS 기반 JavaScript 런타임
 */
#ifndef KIMNODE_RUNTIME_H
#define KIMNODE_RUNTIME_H

extern "C" {
    #include "quickjs.h"
}

#include <string>
#include <unordered_map>
#include <memory>

namespace KimNode {

// Forward declaration
class EventLoop;

class Runtime {
public:
    Runtime();
    ~Runtime();

    // 초기화/정리
    bool init();
    void cleanup();

    // 실행
    int executeFile(const char* filename);
    int executeCode(const char* code, const char* filename = "<eval>");

    // 이벤트 루프
    void runEventLoop();
    EventLoop* getEventLoop() { return eventLoop_.get(); }

    // 접근자
    JSContext* getContext() { return ctx_; }
    JSRuntime* getRuntime() { return rt_; }

    // 전역 인스턴스 (require에서 사용)
    static Runtime* getInstance() { return instance_; }

    // 모듈 로드
    JSValue loadModule(const char* name);

private:
    JSRuntime* rt_;
    JSContext* ctx_;
    bool initialized_;
    std::string baseDir_;

    // 이벤트 루프
    std::unique_ptr<EventLoop> eventLoop_;

    // 모듈 캐시
    std::unordered_map<std::string, JSValue> moduleCache_;

    static Runtime* instance_;

    // 파일 읽기
    char* readFile(const char* filename, size_t* out_len);

    // 예외 출력
    void printException();

    // 모듈 등록
    void registerModules();
    void registerRequire();

    // 내장 모듈 생성
    JSValue getBuiltinModule(const char* name);
};

// 전역 모듈 등록 함수
void registerConsole(JSContext* ctx);
void registerTimers(JSContext* ctx);
void registerProcess(JSContext* ctx);

// 모듈 생성 함수
JSValue createFsModule(JSContext* ctx);
JSValue createPathModule(JSContext* ctx);
JSValue createProcessModule(JSContext* ctx);
JSValue createNetModule(JSContext* ctx);
JSValue createHttpModule(JSContext* ctx);
JSValue createEventsModule(JSContext* ctx);
JSValue createBufferModule(JSContext* ctx);
JSValue createStreamModule(JSContext* ctx);
JSValue createChildProcessModule(JSContext* ctx);
JSValue createOsModule(JSContext* ctx);
JSValue createCryptoModule(JSContext* ctx);
JSValue createUrlModule(JSContext* ctx);
JSValue createQuerystringModule(JSContext* ctx);
JSValue createUtilModule(JSContext* ctx);
JSValue createAssertModule(JSContext* ctx);
JSValue createWorkerThreadsModule(JSContext* ctx);
JSValue createSqliteModule(JSContext* ctx);
JSValue createClusterModule(JSContext* ctx);
JSValue createZlibModule(JSContext* ctx);
JSValue createVmModule(JSContext* ctx);
JSValue createDnsModule(JSContext* ctx);

// 네트워크 폴링 함수
void pollNetServers();
void pollNetSockets();
void pollHttpServers();
bool hasActiveHttpServers();

} // namespace KimNode

#endif // KIMNODE_RUNTIME_H
