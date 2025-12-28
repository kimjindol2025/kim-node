/**
 * kim-node console Module
 * console.log, console.error, console.warn 등
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>

namespace KimNode {

// 값을 문자열로 출력
static void printValue(JSContext* ctx, JSValueConst val, FILE* stream) {
    // 객체 여부 확인
    if (JS_IsObject(val) && !JS_IsFunction(ctx, val)) {
        // JSON.stringify 사용
        JSValue global = JS_GetGlobalObject(ctx);
        JSValue json = JS_GetPropertyStr(ctx, global, "JSON");
        JSValue stringify = JS_GetPropertyStr(ctx, json, "stringify");

        JSValue args[1] = { JS_DupValue(ctx, val) };
        JSValue result = JS_Call(ctx, stringify, json, 1, args);

        if (!JS_IsException(result)) {
            const char* str = JS_ToCString(ctx, result);
            if (str) {
                fprintf(stream, "%s", str);
                JS_FreeCString(ctx, str);
            }
        } else {
            // JSON 실패시 toString
            const char* str = JS_ToCString(ctx, val);
            if (str) {
                fprintf(stream, "%s", str);
                JS_FreeCString(ctx, str);
            }
        }

        JS_FreeValue(ctx, result);
        JS_FreeValue(ctx, args[0]);
        JS_FreeValue(ctx, stringify);
        JS_FreeValue(ctx, json);
        JS_FreeValue(ctx, global);
    } else {
        // 기본 값: 직접 문자열 변환
        const char* str = JS_ToCString(ctx, val);
        if (str) {
            fprintf(stream, "%s", str);
            JS_FreeCString(ctx, str);
        }
    }
}

// console.log
static JSValue js_console_log(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    for (int i = 0; i < argc; i++) {
        if (i > 0) fprintf(stdout, " ");
        printValue(ctx, argv[i], stdout);
    }
    fprintf(stdout, "\n");
    fflush(stdout);
    return JS_UNDEFINED;
}

// console.error
static JSValue js_console_error(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    for (int i = 0; i < argc; i++) {
        if (i > 0) fprintf(stderr, " ");
        printValue(ctx, argv[i], stderr);
    }
    fprintf(stderr, "\n");
    fflush(stderr);
    return JS_UNDEFINED;
}

// console.warn (error와 동일)
static JSValue js_console_warn(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    return js_console_error(ctx, this_val, argc, argv);
}

// console.info (log와 동일)
static JSValue js_console_info(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    return js_console_log(ctx, this_val, argc, argv);
}

// console.debug (log와 동일)
static JSValue js_console_debug(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    return js_console_log(ctx, this_val, argc, argv);
}

// console 객체 등록
void registerConsole(JSContext* ctx) {
    JSValue global = JS_GetGlobalObject(ctx);
    JSValue console = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, console, "log",
        JS_NewCFunction(ctx, js_console_log, "log", 1));
    JS_SetPropertyStr(ctx, console, "error",
        JS_NewCFunction(ctx, js_console_error, "error", 1));
    JS_SetPropertyStr(ctx, console, "warn",
        JS_NewCFunction(ctx, js_console_warn, "warn", 1));
    JS_SetPropertyStr(ctx, console, "info",
        JS_NewCFunction(ctx, js_console_info, "info", 1));
    JS_SetPropertyStr(ctx, console, "debug",
        JS_NewCFunction(ctx, js_console_debug, "debug", 1));

    JS_SetPropertyStr(ctx, global, "console", console);
    JS_FreeValue(ctx, global);
}

} // namespace KimNode
