/**
 * kim-node process Module
 * process.nextTick, process.exit, process.argv, process.env
 */
extern "C" {
    #include "quickjs.h"
}

#include "event/loop.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

extern char** environ;

namespace KimNode {

// 전역 이벤트 루프
extern EventLoop* g_eventLoop;

// 전역 argv (main에서 설정)
extern int g_argc;
extern char** g_argv;

// process.nextTick(callback)
static JSValue js_process_nextTick(JSContext* ctx,
                                    JSValueConst this_val,
                                    int argc, JSValueConst* argv) {
    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) {
        return JS_ThrowTypeError(ctx, "nextTick: callback must be a function");
    }

    if (g_eventLoop) {
        g_eventLoop->nextTick(argv[0]);
    }

    return JS_UNDEFINED;
}

// process.exit(code)
static JSValue js_process_exit(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    int32_t code = 0;
    if (argc >= 1) {
        JS_ToInt32(ctx, &code, argv[0]);
    }

    exit(code);
    return JS_UNDEFINED;  // 도달 안 함
}

// process.cwd()
static JSValue js_process_cwd(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    char cwd[4096];
    if (getcwd(cwd, sizeof(cwd))) {
        return JS_NewString(ctx, cwd);
    }
    return JS_NewString(ctx, "");
}

// process.chdir(path)
static JSValue js_process_chdir(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "chdir: path is required");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }

    int result = chdir(path);
    JS_FreeCString(ctx, path);

    if (result != 0) {
        return JS_ThrowTypeError(ctx, "chdir: cannot change directory");
    }

    return JS_UNDEFINED;
}

// process.hrtime()
static JSValue js_process_hrtime(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);

    JSValue arr = JS_NewArray(ctx);
    JS_SetPropertyUint32(ctx, arr, 0, JS_NewInt64(ctx, ts.tv_sec));
    JS_SetPropertyUint32(ctx, arr, 1, JS_NewInt64(ctx, ts.tv_nsec));

    return arr;
}

// process 객체 생성
JSValue createProcessModule(JSContext* ctx) {
    JSValue process = JS_NewObject(ctx);

    // 메서드
    JS_SetPropertyStr(ctx, process, "nextTick",
        JS_NewCFunction(ctx, js_process_nextTick, "nextTick", 1));
    JS_SetPropertyStr(ctx, process, "exit",
        JS_NewCFunction(ctx, js_process_exit, "exit", 1));
    JS_SetPropertyStr(ctx, process, "cwd",
        JS_NewCFunction(ctx, js_process_cwd, "cwd", 0));
    JS_SetPropertyStr(ctx, process, "chdir",
        JS_NewCFunction(ctx, js_process_chdir, "chdir", 1));
    JS_SetPropertyStr(ctx, process, "hrtime",
        JS_NewCFunction(ctx, js_process_hrtime, "hrtime", 0));

    // 속성
    JS_SetPropertyStr(ctx, process, "platform", JS_NewString(ctx, "linux"));
    JS_SetPropertyStr(ctx, process, "arch", JS_NewString(ctx, "x64"));
    JS_SetPropertyStr(ctx, process, "pid", JS_NewInt32(ctx, getpid()));

    // process.version
    JS_SetPropertyStr(ctx, process, "version", JS_NewString(ctx, "v0.2.0"));

    // process.versions
    JSValue versions = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, versions, "kim-node", JS_NewString(ctx, "0.2.0"));
    JS_SetPropertyStr(ctx, versions, "quickjs", JS_NewString(ctx, "2024-12"));
    JS_SetPropertyStr(ctx, process, "versions", versions);

    // process.argv
    JSValue argv = JS_NewArray(ctx);
    for (int i = 0; i < g_argc; i++) {
        JS_SetPropertyUint32(ctx, argv, i, JS_NewString(ctx, g_argv[i]));
    }
    JS_SetPropertyStr(ctx, process, "argv", argv);

    // process.env
    JSValue env = JS_NewObject(ctx);
    for (char** ep = environ; *ep; ep++) {
        char* eq = strchr(*ep, '=');
        if (eq) {
            std::string key(*ep, eq - *ep);
            JS_SetPropertyStr(ctx, env, key.c_str(), JS_NewString(ctx, eq + 1));
        }
    }
    JS_SetPropertyStr(ctx, process, "env", env);

    return process;
}

// process를 global에 등록
void registerProcess(JSContext* ctx) {
    JSValue global = JS_GetGlobalObject(ctx);
    JS_SetPropertyStr(ctx, global, "process", createProcessModule(ctx));
    JS_FreeValue(ctx, global);
}

} // namespace KimNode
