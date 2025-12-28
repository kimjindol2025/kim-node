/**
 * kim-node events Module
 * EventEmitter 구현
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <algorithm>

namespace KimNode {

// EventEmitter.on(event, listener)
static JSValue js_emitter_on(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    if (argc < 2) return JS_DupValue(ctx, this_val);

    const char* event = JS_ToCString(ctx, argv[0]);
    if (!event) return JS_DupValue(ctx, this_val);

    // _events 객체 가져오기/생성
    JSValue events = JS_GetPropertyStr(ctx, this_val, "_events");
    bool createdEvents = false;
    if (JS_IsUndefined(events)) {
        events = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, this_val, "_events", JS_DupValue(ctx, events));
        createdEvents = true;
    }

    // 이벤트 리스너 배열 가져오기/생성
    JSValue listeners = JS_GetPropertyStr(ctx, events, event);
    bool createdListeners = false;
    if (JS_IsUndefined(listeners)) {
        listeners = JS_NewArray(ctx);
        JS_SetPropertyStr(ctx, events, event, JS_DupValue(ctx, listeners));
        createdListeners = true;
    }

    // 리스너 추가
    uint32_t len;
    JSValue lenVal = JS_GetPropertyStr(ctx, listeners, "length");
    JS_ToUint32(ctx, &len, lenVal);
    JS_FreeValue(ctx, lenVal);

    JS_SetPropertyUint32(ctx, listeners, len, JS_DupValue(ctx, argv[1]));

    JS_FreeValue(ctx, listeners);
    JS_FreeValue(ctx, events);
    JS_FreeCString(ctx, event);

    return JS_DupValue(ctx, this_val);
}

// EventEmitter.once(event, listener)
static JSValue js_emitter_once(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 2) return this_val;

    // once 플래그 설정
    JS_SetPropertyStr(ctx, argv[1], "_once", JS_TRUE);

    return js_emitter_on(ctx, this_val, argc, argv);
}

// EventEmitter.off(event, listener) / removeListener
static JSValue js_emitter_off(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 2) return this_val;

    const char* event = JS_ToCString(ctx, argv[0]);
    if (!event) return this_val;

    JSValue events = JS_GetPropertyStr(ctx, this_val, "_events");
    if (JS_IsUndefined(events)) {
        JS_FreeCString(ctx, event);
        return this_val;
    }

    JSValue listeners = JS_GetPropertyStr(ctx, events, event);
    if (JS_IsUndefined(listeners)) {
        JS_FreeValue(ctx, events);
        JS_FreeCString(ctx, event);
        return this_val;
    }

    // 리스너 찾아서 제거
    uint32_t len;
    JSValue lenVal = JS_GetPropertyStr(ctx, listeners, "length");
    JS_ToUint32(ctx, &len, lenVal);
    JS_FreeValue(ctx, lenVal);

    JSValue newListeners = JS_NewArray(ctx);
    uint32_t newIdx = 0;

    for (uint32_t i = 0; i < len; i++) {
        JSValue listener = JS_GetPropertyUint32(ctx, listeners, i);
        // 동일한 함수인지 비교 (간단한 참조 비교)
        if (JS_VALUE_GET_PTR(listener) != JS_VALUE_GET_PTR(argv[1])) {
            JS_SetPropertyUint32(ctx, newListeners, newIdx++, listener);
        } else {
            JS_FreeValue(ctx, listener);
        }
    }

    JS_SetPropertyStr(ctx, events, event, newListeners);
    JS_FreeValue(ctx, listeners);
    JS_FreeValue(ctx, events);
    JS_FreeCString(ctx, event);

    return this_val;
}

// EventEmitter.emit(event, ...args)
static JSValue js_emitter_emit(JSContext* ctx,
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

    if (len == 0) {
        JS_FreeValue(ctx, listeners);
        JS_FreeValue(ctx, events);
        JS_FreeCString(ctx, event);
        return JS_FALSE;
    }

    // once 리스너 추적
    std::vector<uint32_t> onceIndices;

    // 모든 리스너 호출
    for (uint32_t i = 0; i < len; i++) {
        JSValue listener = JS_GetPropertyUint32(ctx, listeners, i);

        if (!JS_IsFunction(ctx, listener)) {
            JS_FreeValue(ctx, listener);
            continue;
        }

        // 인자 전달 (첫 번째 인자는 이벤트 이름이므로 제외)
        int argCount = argc - 1;

        JSValue result;
        if (argCount > 0) {
            result = JS_Call(ctx, listener, this_val, argCount, (JSValueConst*)(argv + 1));
        } else {
            result = JS_Call(ctx, listener, this_val, 0, nullptr);
        }
        if (JS_IsException(result)) {
            JSValue exception = JS_GetException(ctx);
            const char* str = JS_ToCString(ctx, exception);
            if (str) {
                fprintf(stderr, "EventEmitter error: %s\n", str);
                JS_FreeCString(ctx, str);
            }
            JS_FreeValue(ctx, exception);
        }
        JS_FreeValue(ctx, result);

        // once 체크
        JSValue onceVal = JS_GetPropertyStr(ctx, listener, "_once");
        if (JS_ToBool(ctx, onceVal)) {
            onceIndices.push_back(i);
        }
        JS_FreeValue(ctx, onceVal);
        JS_FreeValue(ctx, listener);
    }

    // once 리스너 제거 (역순으로)
    for (auto it = onceIndices.rbegin(); it != onceIndices.rend(); ++it) {
        // splice 대신 간단한 방법: 새 배열 생성
        JSValue newListeners = JS_NewArray(ctx);
        uint32_t newIdx = 0;
        for (uint32_t i = 0; i < len; i++) {
            if (std::find(onceIndices.begin(), onceIndices.end(), i) == onceIndices.end()) {
                JSValue l = JS_GetPropertyUint32(ctx, listeners, i);
                JS_SetPropertyUint32(ctx, newListeners, newIdx++, l);
            }
        }
        JS_SetPropertyStr(ctx, events, event, newListeners);
        break; // 한 번만 실행
    }

    JS_FreeValue(ctx, listeners);
    JS_FreeValue(ctx, events);
    JS_FreeCString(ctx, event);

    return JS_TRUE;
}

// EventEmitter.removeAllListeners(event?)
static JSValue js_emitter_removeAllListeners(JSContext* ctx,
                                              JSValueConst this_val,
                                              int argc, JSValueConst* argv) {
    JSValue events = JS_GetPropertyStr(ctx, this_val, "_events");
    if (JS_IsUndefined(events)) {
        return this_val;
    }

    if (argc >= 1 && !JS_IsUndefined(argv[0])) {
        const char* event = JS_ToCString(ctx, argv[0]);
        if (event) {
            JS_SetPropertyStr(ctx, events, event, JS_NewArray(ctx));
            JS_FreeCString(ctx, event);
        }
    } else {
        JS_SetPropertyStr(ctx, this_val, "_events", JS_NewObject(ctx));
    }

    JS_FreeValue(ctx, events);
    return this_val;
}

// EventEmitter.listenerCount(event)
static JSValue js_emitter_listenerCount(JSContext* ctx,
                                         JSValueConst this_val,
                                         int argc, JSValueConst* argv) {
    if (argc < 1) return JS_NewInt32(ctx, 0);

    const char* event = JS_ToCString(ctx, argv[0]);
    if (!event) return JS_NewInt32(ctx, 0);

    JSValue events = JS_GetPropertyStr(ctx, this_val, "_events");
    if (JS_IsUndefined(events)) {
        JS_FreeCString(ctx, event);
        return JS_NewInt32(ctx, 0);
    }

    JSValue listeners = JS_GetPropertyStr(ctx, events, event);
    if (JS_IsUndefined(listeners)) {
        JS_FreeValue(ctx, events);
        JS_FreeCString(ctx, event);
        return JS_NewInt32(ctx, 0);
    }

    uint32_t len;
    JSValue lenVal = JS_GetPropertyStr(ctx, listeners, "length");
    JS_ToUint32(ctx, &len, lenVal);
    JS_FreeValue(ctx, lenVal);

    JS_FreeValue(ctx, listeners);
    JS_FreeValue(ctx, events);
    JS_FreeCString(ctx, event);

    return JS_NewInt32(ctx, len);
}

// EventEmitter 생성자
static JSValue js_EventEmitter_constructor(JSContext* ctx,
                                            JSValueConst new_target,
                                            int argc, JSValueConst* argv) {
    JSValue obj = JS_NewObjectClass(ctx, 0);
    if (JS_IsException(obj)) return obj;

    JS_SetPropertyStr(ctx, obj, "_events", JS_NewObject(ctx));

    return obj;
}

// EventEmitter 프로토타입 설정
static JSValue createEventEmitterPrototype(JSContext* ctx) {
    JSValue proto = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, proto, "on",
        JS_NewCFunction(ctx, js_emitter_on, "on", 2));
    JS_SetPropertyStr(ctx, proto, "addListener",
        JS_NewCFunction(ctx, js_emitter_on, "addListener", 2));
    JS_SetPropertyStr(ctx, proto, "once",
        JS_NewCFunction(ctx, js_emitter_once, "once", 2));
    JS_SetPropertyStr(ctx, proto, "off",
        JS_NewCFunction(ctx, js_emitter_off, "off", 2));
    JS_SetPropertyStr(ctx, proto, "removeListener",
        JS_NewCFunction(ctx, js_emitter_off, "removeListener", 2));
    JS_SetPropertyStr(ctx, proto, "emit",
        JS_NewCFunction(ctx, js_emitter_emit, "emit", 1));
    JS_SetPropertyStr(ctx, proto, "removeAllListeners",
        JS_NewCFunction(ctx, js_emitter_removeAllListeners, "removeAllListeners", 1));
    JS_SetPropertyStr(ctx, proto, "listenerCount",
        JS_NewCFunction(ctx, js_emitter_listenerCount, "listenerCount", 1));

    return proto;
}

// 새 EventEmitter 인스턴스 생성 (JS에서 호출)
static JSValue js_new_EventEmitter(JSContext* ctx,
                                    JSValueConst this_val,
                                    int argc, JSValueConst* argv) {
    JSValue emitter = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, emitter, "_events", JS_NewObject(ctx));

    // 프로토타입 메서드 추가
    JS_SetPropertyStr(ctx, emitter, "on",
        JS_NewCFunction(ctx, js_emitter_on, "on", 2));
    JS_SetPropertyStr(ctx, emitter, "addListener",
        JS_NewCFunction(ctx, js_emitter_on, "addListener", 2));
    JS_SetPropertyStr(ctx, emitter, "once",
        JS_NewCFunction(ctx, js_emitter_once, "once", 2));
    JS_SetPropertyStr(ctx, emitter, "off",
        JS_NewCFunction(ctx, js_emitter_off, "off", 2));
    JS_SetPropertyStr(ctx, emitter, "removeListener",
        JS_NewCFunction(ctx, js_emitter_off, "removeListener", 2));
    JS_SetPropertyStr(ctx, emitter, "emit",
        JS_NewCFunction(ctx, js_emitter_emit, "emit", 1));
    JS_SetPropertyStr(ctx, emitter, "removeAllListeners",
        JS_NewCFunction(ctx, js_emitter_removeAllListeners, "removeAllListeners", 1));
    JS_SetPropertyStr(ctx, emitter, "listenerCount",
        JS_NewCFunction(ctx, js_emitter_listenerCount, "listenerCount", 1));

    return emitter;
}

// events 모듈 생성
JSValue createEventsModule(JSContext* ctx) {
    JSValue events = JS_NewObject(ctx);

    // EventEmitter 클래스/생성자
    JS_SetPropertyStr(ctx, events, "EventEmitter",
        JS_NewCFunction(ctx, js_new_EventEmitter, "EventEmitter", 0));

    return events;
}

} // namespace KimNode
