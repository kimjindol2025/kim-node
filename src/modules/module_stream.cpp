/**
 * kim-node Stream Module
 * Readable/Writable 스트림
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <queue>

namespace KimNode {

// EventEmitter 메서드 (module_events.cpp에서 복사)
static JSValue js_stream_on(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv);
static JSValue js_stream_emit(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv);

// 공통 on 메서드
static JSValue js_stream_on(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    if (argc < 2) return this_val;

    const char* event = JS_ToCString(ctx, argv[0]);
    if (!event) return this_val;

    JSValue events = JS_GetPropertyStr(ctx, this_val, "_events");
    if (JS_IsUndefined(events)) {
        events = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, this_val, "_events", events);
    }

    JSValue listeners = JS_GetPropertyStr(ctx, events, event);
    if (JS_IsUndefined(listeners)) {
        listeners = JS_NewArray(ctx);
        JS_SetPropertyStr(ctx, events, event, listeners);
    }

    uint32_t len;
    JSValue lenVal = JS_GetPropertyStr(ctx, listeners, "length");
    JS_ToUint32(ctx, &len, lenVal);
    JS_FreeValue(ctx, lenVal);

    JS_SetPropertyUint32(ctx, listeners, len, JS_DupValue(ctx, argv[1]));

    JS_FreeValue(ctx, listeners);
    JS_FreeValue(ctx, events);
    JS_FreeCString(ctx, event);

    return this_val;
}

// 공통 emit 메서드
static JSValue js_stream_emit(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;

    const char* event = JS_ToCString(ctx, argv[0]);
    if (!event) return JS_FALSE;

    JSValue events = JS_GetPropertyStr(ctx, this_val, "_events");
    if (JS_IsUndefined(events)) {
        JS_FreeCString(ctx, event);
        return JS_FALSE;
    }

    JSValue listeners = JS_GetPropertyStr(ctx, events, event);
    if (JS_IsUndefined(listeners)) {
        JS_FreeValue(ctx, events);
        JS_FreeCString(ctx, event);
        return JS_FALSE;
    }

    uint32_t len;
    JSValue lenVal = JS_GetPropertyStr(ctx, listeners, "length");
    JS_ToUint32(ctx, &len, lenVal);
    JS_FreeValue(ctx, lenVal);

    for (uint32_t i = 0; i < len; i++) {
        JSValue listener = JS_GetPropertyUint32(ctx, listeners, i);
        int argCount = argc - 1;
        JSValue* args = argCount > 0 ? (JSValue*)(argv + 1) : nullptr;
        JSValue result = JS_Call(ctx, listener, this_val, argCount, args);
        JS_FreeValue(ctx, result);
        JS_FreeValue(ctx, listener);
    }

    JS_FreeValue(ctx, listeners);
    JS_FreeValue(ctx, events);
    JS_FreeCString(ctx, event);

    return JS_TRUE;
}

// ============== Readable Stream ==============

// readable.read(size?)
static JSValue js_readable_read(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    JSValue buffer = JS_GetPropertyStr(ctx, this_val, "_buffer");
    if (JS_IsUndefined(buffer) || JS_IsNull(buffer)) {
        return JS_NULL;
    }

    // 버퍼에서 데이터 반환하고 비우기
    JS_SetPropertyStr(ctx, this_val, "_buffer", JS_NULL);
    return buffer;
}

// readable.push(chunk)
static JSValue js_readable_push(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;

    if (JS_IsNull(argv[0])) {
        // EOF
        JSValue emitArgs[1] = { JS_NewString(ctx, "end") };
        js_stream_emit(ctx, this_val, 1, emitArgs);
        JS_FreeValue(ctx, emitArgs[0]);
        return JS_TRUE;
    }

    JS_SetPropertyStr(ctx, this_val, "_buffer", JS_DupValue(ctx, argv[0]));

    // data 이벤트 발생
    JSValue emitArgs[2] = { JS_NewString(ctx, "data"), JS_DupValue(ctx, argv[0]) };
    js_stream_emit(ctx, this_val, 2, emitArgs);
    JS_FreeValue(ctx, emitArgs[0]);
    JS_FreeValue(ctx, emitArgs[1]);

    return JS_TRUE;
}

// readable.pipe(destination)
static JSValue js_readable_pipe(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1) return JS_EXCEPTION;

    JS_SetPropertyStr(ctx, this_val, "_destination", JS_DupValue(ctx, argv[0]));

    // TODO: data 이벤트 시 destination.write() 호출
    return argv[0];
}

// Readable 스트림 생성
static JSValue js_new_Readable(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    JSValue stream = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, stream, "_events", JS_NewObject(ctx));
    JS_SetPropertyStr(ctx, stream, "_buffer", JS_NULL);
    JS_SetPropertyStr(ctx, stream, "_flowing", JS_FALSE);
    JS_SetPropertyStr(ctx, stream, "readable", JS_TRUE);

    JS_SetPropertyStr(ctx, stream, "on",
        JS_NewCFunction(ctx, js_stream_on, "on", 2));
    JS_SetPropertyStr(ctx, stream, "emit",
        JS_NewCFunction(ctx, js_stream_emit, "emit", 1));
    JS_SetPropertyStr(ctx, stream, "read",
        JS_NewCFunction(ctx, js_readable_read, "read", 1));
    JS_SetPropertyStr(ctx, stream, "push",
        JS_NewCFunction(ctx, js_readable_push, "push", 1));
    JS_SetPropertyStr(ctx, stream, "pipe",
        JS_NewCFunction(ctx, js_readable_pipe, "pipe", 1));

    return stream;
}

// ============== Writable Stream ==============

// writable.write(chunk, encoding?, callback?)
static JSValue js_writable_write(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;

    // _write 함수 호출 (사용자 정의)
    JSValue writeFn = JS_GetPropertyStr(ctx, this_val, "_write");
    if (JS_IsFunction(ctx, writeFn)) {
        JSValue result = JS_Call(ctx, writeFn, this_val, argc, argv);
        JS_FreeValue(ctx, result);
    }
    JS_FreeValue(ctx, writeFn);

    return JS_TRUE;
}

// writable.end(chunk?, encoding?, callback?)
static JSValue js_writable_end(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    // 마지막 데이터 쓰기
    if (argc >= 1 && !JS_IsUndefined(argv[0])) {
        js_writable_write(ctx, this_val, 1, argv);
    }

    JS_SetPropertyStr(ctx, this_val, "writable", JS_FALSE);

    // finish 이벤트 발생
    JSValue emitArgs[1] = { JS_NewString(ctx, "finish") };
    js_stream_emit(ctx, this_val, 1, emitArgs);
    JS_FreeValue(ctx, emitArgs[0]);

    return JS_UNDEFINED;
}

// Writable 스트림 생성
static JSValue js_new_Writable(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    JSValue stream = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, stream, "_events", JS_NewObject(ctx));
    JS_SetPropertyStr(ctx, stream, "writable", JS_TRUE);

    JS_SetPropertyStr(ctx, stream, "on",
        JS_NewCFunction(ctx, js_stream_on, "on", 2));
    JS_SetPropertyStr(ctx, stream, "emit",
        JS_NewCFunction(ctx, js_stream_emit, "emit", 1));
    JS_SetPropertyStr(ctx, stream, "write",
        JS_NewCFunction(ctx, js_writable_write, "write", 3));
    JS_SetPropertyStr(ctx, stream, "end",
        JS_NewCFunction(ctx, js_writable_end, "end", 3));

    // 옵션에서 _write 함수 가져오기
    if (argc >= 1 && JS_IsObject(argv[0])) {
        JSValue writeFn = JS_GetPropertyStr(ctx, argv[0], "write");
        if (JS_IsFunction(ctx, writeFn)) {
            JS_SetPropertyStr(ctx, stream, "_write", writeFn);
        } else {
            JS_FreeValue(ctx, writeFn);
        }
    }

    return stream;
}

// ============== Duplex Stream ==============

static JSValue js_new_Duplex(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    JSValue stream = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, stream, "_events", JS_NewObject(ctx));
    JS_SetPropertyStr(ctx, stream, "_buffer", JS_NULL);
    JS_SetPropertyStr(ctx, stream, "readable", JS_TRUE);
    JS_SetPropertyStr(ctx, stream, "writable", JS_TRUE);

    // 모든 메서드 추가
    JS_SetPropertyStr(ctx, stream, "on",
        JS_NewCFunction(ctx, js_stream_on, "on", 2));
    JS_SetPropertyStr(ctx, stream, "emit",
        JS_NewCFunction(ctx, js_stream_emit, "emit", 1));
    JS_SetPropertyStr(ctx, stream, "read",
        JS_NewCFunction(ctx, js_readable_read, "read", 1));
    JS_SetPropertyStr(ctx, stream, "push",
        JS_NewCFunction(ctx, js_readable_push, "push", 1));
    JS_SetPropertyStr(ctx, stream, "pipe",
        JS_NewCFunction(ctx, js_readable_pipe, "pipe", 1));
    JS_SetPropertyStr(ctx, stream, "write",
        JS_NewCFunction(ctx, js_writable_write, "write", 3));
    JS_SetPropertyStr(ctx, stream, "end",
        JS_NewCFunction(ctx, js_writable_end, "end", 3));

    return stream;
}

// ============== Transform Stream ==============

static JSValue js_new_Transform(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    JSValue stream = js_new_Duplex(ctx, this_val, 0, nullptr);

    // transform 함수 설정
    if (argc >= 1 && JS_IsObject(argv[0])) {
        JSValue transformFn = JS_GetPropertyStr(ctx, argv[0], "transform");
        if (JS_IsFunction(ctx, transformFn)) {
            JS_SetPropertyStr(ctx, stream, "_transform", transformFn);
        } else {
            JS_FreeValue(ctx, transformFn);
        }
    }

    return stream;
}

// stream 모듈 생성
JSValue createStreamModule(JSContext* ctx) {
    JSValue stream = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, stream, "Readable",
        JS_NewCFunction(ctx, js_new_Readable, "Readable", 1));
    JS_SetPropertyStr(ctx, stream, "Writable",
        JS_NewCFunction(ctx, js_new_Writable, "Writable", 1));
    JS_SetPropertyStr(ctx, stream, "Duplex",
        JS_NewCFunction(ctx, js_new_Duplex, "Duplex", 1));
    JS_SetPropertyStr(ctx, stream, "Transform",
        JS_NewCFunction(ctx, js_new_Transform, "Transform", 1));

    return stream;
}

} // namespace KimNode
