/**
 * kim-node Timers Module
 * setTimeout, setInterval, clearTimeout, clearInterval
 */
extern "C" {
    #include "quickjs.h"
}

#include "event/loop.h"
#include <cstdio>

namespace KimNode {

// 전역 이벤트 루프 접근 (runtime에서 설정)
extern EventLoop* g_eventLoop;

// setTimeout(callback, delay)
static JSValue js_setTimeout(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) {
        return JS_ThrowTypeError(ctx, "setTimeout: callback must be a function");
    }

    int64_t delay = 0;
    if (argc >= 2) {
        JS_ToInt64(ctx, &delay, argv[1]);
    }
    if (delay < 0) delay = 0;

    if (!g_eventLoop) {
        return JS_ThrowTypeError(ctx, "setTimeout: event loop not initialized");
    }

    int id = g_eventLoop->setTimeout(argv[0], delay);
    return JS_NewInt32(ctx, id);
}

// setInterval(callback, interval)
static JSValue js_setInterval(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) {
        return JS_ThrowTypeError(ctx, "setInterval: callback must be a function");
    }

    int64_t interval = 0;
    if (argc >= 2) {
        JS_ToInt64(ctx, &interval, argv[1]);
    }
    if (interval < 1) interval = 1;  // 최소 1ms

    if (!g_eventLoop) {
        return JS_ThrowTypeError(ctx, "setInterval: event loop not initialized");
    }

    int id = g_eventLoop->setInterval(argv[0], interval);
    return JS_NewInt32(ctx, id);
}

// clearTimeout(id)
static JSValue js_clearTimeout(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_UNDEFINED;
    }

    int32_t id;
    if (JS_ToInt32(ctx, &id, argv[0]) < 0) {
        return JS_UNDEFINED;
    }

    if (g_eventLoop) {
        g_eventLoop->clearTimer(id);
    }

    return JS_UNDEFINED;
}

// clearInterval(id) - clearTimeout과 동일
static JSValue js_clearInterval(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    return js_clearTimeout(ctx, this_val, argc, argv);
}

// queueMicrotask(callback)
static JSValue js_queueMicrotask(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) {
        return JS_ThrowTypeError(ctx, "queueMicrotask: callback must be a function");
    }

    if (g_eventLoop) {
        g_eventLoop->queueMicrotask(argv[0]);
    }

    return JS_UNDEFINED;
}

// 타이머 함수들 등록
void registerTimers(JSContext* ctx) {
    JSValue global = JS_GetGlobalObject(ctx);

    JS_SetPropertyStr(ctx, global, "setTimeout",
        JS_NewCFunction(ctx, js_setTimeout, "setTimeout", 2));
    JS_SetPropertyStr(ctx, global, "setInterval",
        JS_NewCFunction(ctx, js_setInterval, "setInterval", 2));
    JS_SetPropertyStr(ctx, global, "clearTimeout",
        JS_NewCFunction(ctx, js_clearTimeout, "clearTimeout", 1));
    JS_SetPropertyStr(ctx, global, "clearInterval",
        JS_NewCFunction(ctx, js_clearInterval, "clearInterval", 1));
    JS_SetPropertyStr(ctx, global, "queueMicrotask",
        JS_NewCFunction(ctx, js_queueMicrotask, "queueMicrotask", 1));

    JS_FreeValue(ctx, global);
}

} // namespace KimNode
