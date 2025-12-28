/**
 * kim-node util Module
 * 유틸리티 함수
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <string>
#include <cstdarg>

namespace KimNode {

// util.format(format, ...args)
static JSValue js_util_format(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1) return JS_NewString(ctx, "");

    const char* fmt = JS_ToCString(ctx, argv[0]);
    if (!fmt) return JS_NewString(ctx, "");

    std::string result;
    int argIdx = 1;

    for (const char* p = fmt; *p; p++) {
        if (*p == '%' && *(p + 1)) {
            p++;
            switch (*p) {
                case 's': {
                    if (argIdx < argc) {
                        const char* s = JS_ToCString(ctx, argv[argIdx++]);
                        if (s) { result += s; JS_FreeCString(ctx, s); }
                    } else {
                        result += "%s";
                    }
                    break;
                }
                case 'd':
                case 'i': {
                    if (argIdx < argc) {
                        int64_t n;
                        JS_ToInt64(ctx, &n, argv[argIdx++]);
                        result += std::to_string(n);
                    } else {
                        result += "%d";
                    }
                    break;
                }
                case 'f': {
                    if (argIdx < argc) {
                        double d;
                        JS_ToFloat64(ctx, &d, argv[argIdx++]);
                        char buf[64];
                        snprintf(buf, sizeof(buf), "%g", d);
                        result += buf;
                    } else {
                        result += "%f";
                    }
                    break;
                }
                case 'j': {
                    if (argIdx < argc) {
                        JSValue json = JS_JSONStringify(ctx, argv[argIdx++], JS_UNDEFINED, JS_UNDEFINED);
                        const char* s = JS_ToCString(ctx, json);
                        if (s) { result += s; JS_FreeCString(ctx, s); }
                        JS_FreeValue(ctx, json);
                    } else {
                        result += "%j";
                    }
                    break;
                }
                case 'o':
                case 'O': {
                    if (argIdx < argc) {
                        JSValue json = JS_JSONStringify(ctx, argv[argIdx++], JS_UNDEFINED, JS_UNDEFINED);
                        const char* s = JS_ToCString(ctx, json);
                        if (s) { result += s; JS_FreeCString(ctx, s); }
                        JS_FreeValue(ctx, json);
                    } else {
                        result += "%o";
                    }
                    break;
                }
                case '%':
                    result += '%';
                    break;
                default:
                    result += '%';
                    result += *p;
            }
        } else {
            result += *p;
        }
    }

    // 남은 인자 추가
    while (argIdx < argc) {
        result += ' ';
        const char* s = JS_ToCString(ctx, argv[argIdx++]);
        if (s) { result += s; JS_FreeCString(ctx, s); }
    }

    JS_FreeCString(ctx, fmt);
    return JS_NewString(ctx, result.c_str());
}

// util.inspect(obj, options?)
static JSValue js_util_inspect(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1) return JS_NewString(ctx, "undefined");

    // 간단한 구현: JSON.stringify 사용
    if (JS_IsUndefined(argv[0])) return JS_NewString(ctx, "undefined");
    if (JS_IsNull(argv[0])) return JS_NewString(ctx, "null");

    if (JS_IsString(argv[0])) {
        const char* s = JS_ToCString(ctx, argv[0]);
        std::string result = "'";
        result += s ? s : "";
        result += "'";
        if (s) JS_FreeCString(ctx, s);
        return JS_NewString(ctx, result.c_str());
    }

    if (JS_IsNumber(argv[0]) || JS_IsBool(argv[0])) {
        const char* s = JS_ToCString(ctx, argv[0]);
        JSValue result = JS_NewString(ctx, s ? s : "");
        if (s) JS_FreeCString(ctx, s);
        return result;
    }

    if (JS_IsFunction(ctx, argv[0])) {
        return JS_NewString(ctx, "[Function]");
    }

    if (JS_IsArray(argv[0])) {
        JSValue json = JS_JSONStringify(ctx, argv[0], JS_UNDEFINED, JS_NewString(ctx, "  "));
        const char* s = JS_ToCString(ctx, json);
        JSValue result = JS_NewString(ctx, s ? s : "[]");
        if (s) JS_FreeCString(ctx, s);
        JS_FreeValue(ctx, json);
        return result;
    }

    if (JS_IsObject(argv[0])) {
        JSValue json = JS_JSONStringify(ctx, argv[0], JS_UNDEFINED, JS_NewString(ctx, "  "));
        const char* s = JS_ToCString(ctx, json);
        JSValue result = JS_NewString(ctx, s ? s : "{}");
        if (s) JS_FreeCString(ctx, s);
        JS_FreeValue(ctx, json);
        return result;
    }

    return JS_NewString(ctx, "[Object]");
}

// util.isArray(obj) - deprecated but useful
static JSValue js_util_isArray(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;
    return JS_NewBool(ctx, JS_IsArray(argv[0]));
}

// util.isFunction(obj)
static JSValue js_util_isFunction(JSContext* ctx,
                                   JSValueConst this_val,
                                   int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;
    return JS_NewBool(ctx, JS_IsFunction(ctx, argv[0]));
}

// util.isString(obj)
static JSValue js_util_isString(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;
    return JS_NewBool(ctx, JS_IsString(argv[0]));
}

// util.isNumber(obj)
static JSValue js_util_isNumber(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;
    return JS_NewBool(ctx, JS_IsNumber(argv[0]));
}

// util.isObject(obj)
static JSValue js_util_isObject(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;
    return JS_NewBool(ctx, JS_IsObject(argv[0]) && !JS_IsNull(argv[0]));
}

// util.isNull(obj)
static JSValue js_util_isNull(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;
    return JS_NewBool(ctx, JS_IsNull(argv[0]));
}

// util.isUndefined(obj)
static JSValue js_util_isUndefined(JSContext* ctx,
                                    JSValueConst this_val,
                                    int argc, JSValueConst* argv) {
    if (argc < 1) return JS_TRUE;
    return JS_NewBool(ctx, JS_IsUndefined(argv[0]));
}

// util.inherits(constructor, superConstructor)
static JSValue js_util_inherits(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 2) return JS_UNDEFINED;

    // ctor.prototype = Object.create(superCtor.prototype)
    JSValue superProto = JS_GetPropertyStr(ctx, argv[1], "prototype");
    JSValue newProto = JS_NewObject(ctx);

    // __proto__ 설정 (간단한 구현)
    JS_SetPrototype(ctx, newProto, superProto);

    JS_SetPropertyStr(ctx, argv[0], "prototype", newProto);
    JS_SetPropertyStr(ctx, argv[0], "super_", JS_DupValue(ctx, argv[1]));

    JS_FreeValue(ctx, superProto);

    return JS_UNDEFINED;
}

// util.deprecate(fn, msg)
static JSValue js_util_deprecate(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    if (argc < 1) return JS_UNDEFINED;
    // 간단히 원본 함수 반환 (경고는 생략)
    return JS_DupValue(ctx, argv[0]);
}

// util.types 객체
static JSValue createTypesObject(JSContext* ctx) {
    JSValue types = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, types, "isArray",
        JS_NewCFunction(ctx, js_util_isArray, "isArray", 1));

    // isPromise
    JS_SetPropertyStr(ctx, types, "isPromise",
        JS_NewCFunction(ctx, [](JSContext* c, JSValueConst, int argc, JSValueConst* argv) -> JSValue {
            if (argc < 1) return JS_FALSE;
            // 간단한 체크: then 메서드가 있는지
            JSValue then = JS_GetPropertyStr(c, argv[0], "then");
            int isPromise = JS_IsFunction(c, then);
            JS_FreeValue(c, then);
            return JS_NewBool(c, isPromise);
        }, "isPromise", 1));

    // isDate
    JS_SetPropertyStr(ctx, types, "isDate",
        JS_NewCFunction(ctx, [](JSContext* c, JSValueConst, int argc, JSValueConst* argv) -> JSValue {
            if (argc < 1) return JS_FALSE;
            JSValue getTime = JS_GetPropertyStr(c, argv[0], "getTime");
            int isDate = JS_IsFunction(c, getTime);
            JS_FreeValue(c, getTime);
            return JS_NewBool(c, isDate);
        }, "isDate", 1));

    return types;
}

// util 모듈 생성
JSValue createUtilModule(JSContext* ctx) {
    JSValue util = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, util, "format",
        JS_NewCFunction(ctx, js_util_format, "format", 1));
    JS_SetPropertyStr(ctx, util, "inspect",
        JS_NewCFunction(ctx, js_util_inspect, "inspect", 2));
    JS_SetPropertyStr(ctx, util, "inherits",
        JS_NewCFunction(ctx, js_util_inherits, "inherits", 2));
    JS_SetPropertyStr(ctx, util, "deprecate",
        JS_NewCFunction(ctx, js_util_deprecate, "deprecate", 2));

    // 타입 체크 함수 (deprecated but useful)
    JS_SetPropertyStr(ctx, util, "isArray",
        JS_NewCFunction(ctx, js_util_isArray, "isArray", 1));
    JS_SetPropertyStr(ctx, util, "isFunction",
        JS_NewCFunction(ctx, js_util_isFunction, "isFunction", 1));
    JS_SetPropertyStr(ctx, util, "isString",
        JS_NewCFunction(ctx, js_util_isString, "isString", 1));
    JS_SetPropertyStr(ctx, util, "isNumber",
        JS_NewCFunction(ctx, js_util_isNumber, "isNumber", 1));
    JS_SetPropertyStr(ctx, util, "isObject",
        JS_NewCFunction(ctx, js_util_isObject, "isObject", 1));
    JS_SetPropertyStr(ctx, util, "isNull",
        JS_NewCFunction(ctx, js_util_isNull, "isNull", 1));
    JS_SetPropertyStr(ctx, util, "isUndefined",
        JS_NewCFunction(ctx, js_util_isUndefined, "isUndefined", 1));

    // util.types
    JS_SetPropertyStr(ctx, util, "types", createTypesObject(ctx));

    return util;
}

} // namespace KimNode
