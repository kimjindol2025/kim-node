/**
 * kim-node Runtime Implementation
 * QuickJS 기반 JavaScript 런타임
 */
#include "runtime.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace KimNode {

Runtime::Runtime() : rt_(nullptr), ctx_(nullptr), initialized_(false) {
}

Runtime::~Runtime() {
    cleanup();
}

bool Runtime::init() {
    if (initialized_) {
        return true;
    }

    // 런타임 생성
    rt_ = JS_NewRuntime();
    if (!rt_) {
        fprintf(stderr, "[kim-node] Failed to create JS runtime\n");
        return false;
    }

    // 메모리 제한 (256MB)
    JS_SetMemoryLimit(rt_, 256 * 1024 * 1024);

    // 컨텍스트 생성
    ctx_ = JS_NewContext(rt_);
    if (!ctx_) {
        fprintf(stderr, "[kim-node] Failed to create JS context\n");
        JS_FreeRuntime(rt_);
        rt_ = nullptr;
        return false;
    }

    // 모듈 등록
    registerModules();

    initialized_ = true;
    return true;
}

void Runtime::cleanup() {
    if (ctx_) {
        JS_FreeContext(ctx_);
        ctx_ = nullptr;
    }
    if (rt_) {
        JS_FreeRuntime(rt_);
        rt_ = nullptr;
    }
    initialized_ = false;
}

void Runtime::registerModules() {
    // console 등록
    registerConsole(ctx_);
}

char* Runtime::readFile(const char* filename, size_t* out_len) {
    FILE* f = fopen(filename, "rb");
    if (!f) {
        return nullptr;
    }

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* buf = (char*)malloc(len + 1);
    if (!buf) {
        fclose(f);
        return nullptr;
    }

    size_t read_len = fread(buf, 1, len, f);
    fclose(f);

    buf[read_len] = '\0';
    if (out_len) {
        *out_len = read_len;
    }

    return buf;
}

void Runtime::printException() {
    JSValue exception = JS_GetException(ctx_);

    const char* str = JS_ToCString(ctx_, exception);
    if (str) {
        fprintf(stderr, "Error: %s\n", str);
        JS_FreeCString(ctx_, str);
    }

    // 스택 트레이스
    if (JS_IsError(ctx_, exception)) {
        JSValue stack = JS_GetPropertyStr(ctx_, exception, "stack");
        if (!JS_IsUndefined(stack)) {
            const char* stack_str = JS_ToCString(ctx_, stack);
            if (stack_str) {
                fprintf(stderr, "%s\n", stack_str);
                JS_FreeCString(ctx_, stack_str);
            }
        }
        JS_FreeValue(ctx_, stack);
    }

    JS_FreeValue(ctx_, exception);
}

int Runtime::executeCode(const char* code, const char* filename) {
    if (!initialized_) {
        fprintf(stderr, "[kim-node] Runtime not initialized\n");
        return 1;
    }

    JSValue result = JS_Eval(ctx_, code, strlen(code), filename, JS_EVAL_TYPE_GLOBAL);

    if (JS_IsException(result)) {
        printException();
        JS_FreeValue(ctx_, result);
        return 1;
    }

    JS_FreeValue(ctx_, result);
    return 0;
}

int Runtime::executeFile(const char* filename) {
    if (!initialized_) {
        fprintf(stderr, "[kim-node] Runtime not initialized\n");
        return 1;
    }

    size_t len;
    char* code = readFile(filename, &len);
    if (!code) {
        fprintf(stderr, "[kim-node] Cannot read file: %s\n", filename);
        return 1;
    }

    JSValue result = JS_Eval(ctx_, code, len, filename, JS_EVAL_TYPE_GLOBAL);
    free(code);

    if (JS_IsException(result)) {
        printException();
        JS_FreeValue(ctx_, result);
        return 1;
    }

    JS_FreeValue(ctx_, result);
    return 0;
}

void Runtime::runEventLoop() {
    // TODO: Week 3에서 epoll 기반 이벤트 루프 구현
    // 현재는 동기 실행만 지원
}

} // namespace KimNode
