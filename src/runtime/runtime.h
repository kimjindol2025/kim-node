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

namespace KimNode {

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

    // 이벤트 루프 (향후 구현)
    void runEventLoop();

    // 접근자
    JSContext* getContext() { return ctx_; }
    JSRuntime* getRuntime() { return rt_; }

private:
    JSRuntime* rt_;
    JSContext* ctx_;
    bool initialized_;

    // 파일 읽기
    char* readFile(const char* filename, size_t* out_len);

    // 예외 출력
    void printException();

    // 모듈 등록
    void registerModules();
};

// 전역 모듈 등록 함수
void registerConsole(JSContext* ctx);

} // namespace KimNode

#endif // KIMNODE_RUNTIME_H
