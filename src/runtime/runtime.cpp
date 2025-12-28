/**
 * kim-node Runtime Implementation
 * QuickJS 기반 JavaScript 런타임
 */
#include "runtime.h"
#include "event/loop.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <libgen.h>
#include <unistd.h>

namespace KimNode {

// 전역 인스턴스
Runtime* Runtime::instance_ = nullptr;

// 전역 이벤트 루프 (타이머 모듈에서 사용)
EventLoop* g_eventLoop = nullptr;

// 전역 argv (process 모듈에서 사용)
int g_argc = 0;
char** g_argv = nullptr;

// require() 함수 구현
static JSValue js_require(JSContext* ctx,
                           JSValueConst this_val,
                           int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "require: module name is required");
    }

    const char* name = JS_ToCString(ctx, argv[0]);
    if (!name) {
        return JS_EXCEPTION;
    }

    Runtime* runtime = Runtime::getInstance();
    if (!runtime) {
        JS_FreeCString(ctx, name);
        return JS_ThrowTypeError(ctx, "require: runtime not initialized");
    }

    JSValue result = runtime->loadModule(name);
    JS_FreeCString(ctx, name);

    return result;
}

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

    // 전역 인스턴스 설정
    instance_ = this;

    // 기본 디렉토리 설정
    char cwd[4096];
    if (getcwd(cwd, sizeof(cwd))) {
        baseDir_ = cwd;
    }

    // 이벤트 루프 생성
    eventLoop_ = std::make_unique<EventLoop>(ctx_);
    g_eventLoop = eventLoop_.get();

    // 모듈 등록
    registerModules();
    registerRequire();

    initialized_ = true;
    return true;
}

// HTTP 서버 정리 함수 (module_http.cpp)
void cleanupHttpServers();

void Runtime::cleanup() {
    // HTTP 서버 정리 (콜백 JS 값 해제)
    cleanupHttpServers();

    // 이벤트 루프 정리
    if (eventLoop_) {
        eventLoop_.reset();
        g_eventLoop = nullptr;
    }

    // 모듈 캐시 정리
    for (auto& pair : moduleCache_) {
        JS_FreeValue(ctx_, pair.second);
    }
    moduleCache_.clear();

    if (ctx_) {
        JS_FreeContext(ctx_);
        ctx_ = nullptr;
    }
    if (rt_) {
        JS_FreeRuntime(rt_);
        rt_ = nullptr;
    }

    if (instance_ == this) {
        instance_ = nullptr;
    }

    initialized_ = false;
}

void Runtime::registerModules() {
    // console 등록
    registerConsole(ctx_);

    // 타이머 등록 (setTimeout, setInterval 등)
    registerTimers(ctx_);

    // process 등록
    registerProcess(ctx_);
}

void Runtime::registerRequire() {
    JSValue global = JS_GetGlobalObject(ctx_);

    // require 함수 등록
    JS_SetPropertyStr(ctx_, global, "require",
        JS_NewCFunction(ctx_, js_require, "require", 1));

    // __dirname, __filename (나중에 파일 실행시 설정)
    JS_SetPropertyStr(ctx_, global, "__dirname",
        JS_NewString(ctx_, baseDir_.c_str()));
    JS_SetPropertyStr(ctx_, global, "__filename",
        JS_NewString(ctx_, ""));

    JS_FreeValue(ctx_, global);
}

JSValue Runtime::getBuiltinModule(const char* name) {
    if (strcmp(name, "fs") == 0) {
        return createFsModule(ctx_);
    }
    if (strcmp(name, "path") == 0) {
        return createPathModule(ctx_);
    }
    if (strcmp(name, "process") == 0) {
        return createProcessModule(ctx_);
    }
    if (strcmp(name, "net") == 0) {
        return createNetModule(ctx_);
    }
    if (strcmp(name, "http") == 0) {
        return createHttpModule(ctx_);
    }
    if (strcmp(name, "events") == 0) {
        return createEventsModule(ctx_);
    }
    if (strcmp(name, "buffer") == 0) {
        return createBufferModule(ctx_);
    }
    if (strcmp(name, "stream") == 0) {
        return createStreamModule(ctx_);
    }
    if (strcmp(name, "child_process") == 0) {
        return createChildProcessModule(ctx_);
    }
    if (strcmp(name, "os") == 0) {
        return createOsModule(ctx_);
    }
    if (strcmp(name, "crypto") == 0) {
        return createCryptoModule(ctx_);
    }
    if (strcmp(name, "url") == 0) {
        return createUrlModule(ctx_);
    }
    if (strcmp(name, "querystring") == 0) {
        return createQuerystringModule(ctx_);
    }
    if (strcmp(name, "util") == 0) {
        return createUtilModule(ctx_);
    }
    if (strcmp(name, "assert") == 0) {
        return createAssertModule(ctx_);
    }
    if (strcmp(name, "worker_threads") == 0) {
        return createWorkerThreadsModule(ctx_);
    }
    // sqlite 모듈 비활성화 (sqlite3-dev 필요)
    if (strcmp(name, "better-sqlite3") == 0 || strcmp(name, "sqlite3") == 0 || strcmp(name, "sqlite") == 0) {
        return createSqliteModule(ctx_);
        }
    if (strcmp(name, "cluster") == 0) {
        return createClusterModule(ctx_);
    }
    if (strcmp(name, "zlib") == 0) {
        return createZlibModule(ctx_);
    }
    if (strcmp(name, "vm") == 0) {
        return createVmModule(ctx_);
    }
    if (strcmp(name, "dns") == 0) {
        return createDnsModule(ctx_);
    }

    return JS_UNDEFINED;
}

JSValue Runtime::loadModule(const char* name) {
    // 캐시 확인
    auto it = moduleCache_.find(name);
    if (it != moduleCache_.end()) {
        return JS_DupValue(ctx_, it->second);
    }

    // 내장 모듈 확인
    JSValue builtin = getBuiltinModule(name);
    if (!JS_IsUndefined(builtin)) {
        moduleCache_[name] = JS_DupValue(ctx_, builtin);
        return builtin;
    }

    // 파일 모듈 로드
    std::string modulePath;

    if (name[0] == '.' || name[0] == '/') {
        // 상대/절대 경로
        if (name[0] == '/') {
            modulePath = name;
        } else {
            modulePath = baseDir_ + "/" + name;
        }

        // .js 확장자 추가
        if (modulePath.find(".js") == std::string::npos) {
            modulePath += ".js";
        }
    } else {
        // node_modules 경로 (간소화)
        modulePath = baseDir_ + "/node_modules/" + name + "/index.js";
    }

    // 파일 읽기
    size_t len;
    char* code = readFile(modulePath.c_str(), &len);
    if (!code) {
        return JS_ThrowTypeError(ctx_, "Cannot find module '%s'", name);
    }

    // CommonJS 래퍼
    std::string wrapped = "(function(exports, require, module, __filename, __dirname) {\n";
    wrapped += code;
    wrapped += "\n})";

    free(code);

    // 래퍼 함수 컴파일
    JSValue func = JS_Eval(ctx_, wrapped.c_str(), wrapped.length(),
                           modulePath.c_str(), JS_EVAL_TYPE_GLOBAL);

    if (JS_IsException(func)) {
        return func;
    }

    // module.exports 준비
    JSValue module = JS_NewObject(ctx_);
    JSValue exports = JS_NewObject(ctx_);
    JS_SetPropertyStr(ctx_, module, "exports", JS_DupValue(ctx_, exports));

    // __dirname, __filename 추출
    char* pathCopy = strdup(modulePath.c_str());
    char* dir = dirname(pathCopy);
    std::string dirStr = dir;
    free(pathCopy);

    // 래퍼 함수 호출
    JSValue args[5] = {
        exports,
        JS_GetGlobalObject(ctx_),  // require (global에서 가져옴)
        module,
        JS_NewString(ctx_, modulePath.c_str()),
        JS_NewString(ctx_, dirStr.c_str())
    };

    // require를 global에서 가져오기
    JSValue global = args[1];
    args[1] = JS_GetPropertyStr(ctx_, global, "require");
    JS_FreeValue(ctx_, global);

    JSValue result = JS_Call(ctx_, func, JS_UNDEFINED, 5, args);

    // 정리
    JS_FreeValue(ctx_, func);
    JS_FreeValue(ctx_, args[1]);  // require
    JS_FreeValue(ctx_, args[3]);  // __filename
    JS_FreeValue(ctx_, args[4]);  // __dirname

    if (JS_IsException(result)) {
        JS_FreeValue(ctx_, exports);
        JS_FreeValue(ctx_, module);
        return result;
    }

    JS_FreeValue(ctx_, result);

    // module.exports 반환
    JSValue finalExports = JS_GetPropertyStr(ctx_, module, "exports");

    // 캐시에 저장
    moduleCache_[name] = JS_DupValue(ctx_, finalExports);

    JS_FreeValue(ctx_, exports);
    JS_FreeValue(ctx_, module);

    return finalExports;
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
    JSValue stack = JS_GetPropertyStr(ctx_, exception, "stack");
    if (!JS_IsUndefined(stack)) {
        const char* stack_str = JS_ToCString(ctx_, stack);
        if (stack_str) {
            fprintf(stderr, "%s\n", stack_str);
            JS_FreeCString(ctx_, stack_str);
        }
    }
    JS_FreeValue(ctx_, stack);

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

    // 절대 경로로 변환
    char* realPath = realpath(filename, nullptr);
    if (!realPath) {
        fprintf(stderr, "[kim-node] Cannot read file: %s\n", filename);
        return 1;
    }

    // baseDir 업데이트
    char* pathCopy = strdup(realPath);
    char* dir = dirname(pathCopy);
    baseDir_ = dir;
    free(pathCopy);

    // __dirname, __filename 업데이트
    JSValue global = JS_GetGlobalObject(ctx_);
    JS_SetPropertyStr(ctx_, global, "__dirname",
        JS_NewString(ctx_, baseDir_.c_str()));
    JS_SetPropertyStr(ctx_, global, "__filename",
        JS_NewString(ctx_, realPath));
    JS_FreeValue(ctx_, global);

    size_t len;
    char* code = readFile(realPath, &len);
    free(realPath);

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
    if (eventLoop_) {
        eventLoop_->run();
    }
}

} // namespace KimNode
