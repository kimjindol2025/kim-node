/**
 * kim-node assert Module
 * 테스트 어설션
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <string>

namespace KimNode {

// 에러 생성 헬퍼
static JSValue createAssertionError(JSContext* ctx, const char* message,
                                     JSValue actual, JSValue expected,
                                     const char* operator_str) {
    JSValue err = JS_NewError(ctx);
    JS_SetPropertyStr(ctx, err, "message", JS_NewString(ctx, message));
    JS_SetPropertyStr(ctx, err, "name", JS_NewString(ctx, "AssertionError"));
    JS_SetPropertyStr(ctx, err, "actual", JS_DupValue(ctx, actual));
    JS_SetPropertyStr(ctx, err, "expected", JS_DupValue(ctx, expected));
    JS_SetPropertyStr(ctx, err, "operator", JS_NewString(ctx, operator_str));
    return err;
}

// assert(value, message?) - assert.ok의 별칭
static JSValue js_assert(JSContext* ctx,
                          JSValueConst this_val,
                          int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_Throw(ctx, createAssertionError(ctx, "No value provided", JS_UNDEFINED, JS_TRUE, "=="));
    }

    if (!JS_ToBool(ctx, argv[0])) {
        const char* msg = "The expression evaluated to a falsy value";
        if (argc >= 2 && JS_IsString(argv[1])) {
            msg = JS_ToCString(ctx, argv[1]);
            JSValue err = createAssertionError(ctx, msg, argv[0], JS_TRUE, "==");
            JS_FreeCString(ctx, msg);
            return JS_Throw(ctx, err);
        }
        return JS_Throw(ctx, createAssertionError(ctx, msg, argv[0], JS_TRUE, "=="));
    }

    return JS_UNDEFINED;
}

// assert.ok(value, message?)
static JSValue js_assert_ok(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    return js_assert(ctx, this_val, argc, argv);
}

// 값 비교 헬퍼
static bool jsValuesEqual(JSContext* ctx, JSValue a, JSValue b, bool strict) {
    // 둘 다 undefined
    if (JS_IsUndefined(a) && JS_IsUndefined(b)) return true;
    // 둘 다 null
    if (JS_IsNull(a) && JS_IsNull(b)) return true;

    // 숫자
    if (JS_IsNumber(a) && JS_IsNumber(b)) {
        double da, db;
        JS_ToFloat64(ctx, &da, a);
        JS_ToFloat64(ctx, &db, b);
        return da == db;
    }

    // 문자열
    if (JS_IsString(a) && JS_IsString(b)) {
        const char* sa = JS_ToCString(ctx, a);
        const char* sb = JS_ToCString(ctx, b);
        bool eq = sa && sb && strcmp(sa, sb) == 0;
        if (sa) JS_FreeCString(ctx, sa);
        if (sb) JS_FreeCString(ctx, sb);
        return eq;
    }

    // 불리언
    if (JS_IsBool(a) && JS_IsBool(b)) {
        return JS_ToBool(ctx, a) == JS_ToBool(ctx, b);
    }

    // strict 모드가 아니면 타입 변환 후 비교
    if (!strict) {
        const char* sa = JS_ToCString(ctx, a);
        const char* sb = JS_ToCString(ctx, b);
        bool eq = sa && sb && strcmp(sa, sb) == 0;
        if (sa) JS_FreeCString(ctx, sa);
        if (sb) JS_FreeCString(ctx, sb);
        return eq;
    }

    return false;
}

// assert.equal(actual, expected, message?)
static JSValue js_assert_equal(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 2) {
        return JS_Throw(ctx, createAssertionError(ctx, "Missing arguments", JS_UNDEFINED, JS_UNDEFINED, "=="));
    }

    if (!jsValuesEqual(ctx, argv[0], argv[1], false)) {
        const char* msg = "Values are not equal";
        if (argc >= 3 && JS_IsString(argv[2])) {
            msg = JS_ToCString(ctx, argv[2]);
            JSValue err = createAssertionError(ctx, msg, argv[0], argv[1], "==");
            JS_FreeCString(ctx, msg);
            return JS_Throw(ctx, err);
        }
        return JS_Throw(ctx, createAssertionError(ctx, msg, argv[0], argv[1], "=="));
    }

    return JS_UNDEFINED;
}

// assert.notEqual(actual, expected, message?)
static JSValue js_assert_notEqual(JSContext* ctx,
                                   JSValueConst this_val,
                                   int argc, JSValueConst* argv) {
    if (argc < 2) {
        return JS_Throw(ctx, createAssertionError(ctx, "Missing arguments", JS_UNDEFINED, JS_UNDEFINED, "!="));
    }

    if (jsValuesEqual(ctx, argv[0], argv[1], false)) {
        const char* msg = "Values are equal";
        if (argc >= 3 && JS_IsString(argv[2])) {
            msg = JS_ToCString(ctx, argv[2]);
            JSValue err = createAssertionError(ctx, msg, argv[0], argv[1], "!=");
            JS_FreeCString(ctx, msg);
            return JS_Throw(ctx, err);
        }
        return JS_Throw(ctx, createAssertionError(ctx, msg, argv[0], argv[1], "!="));
    }

    return JS_UNDEFINED;
}

// assert.strictEqual(actual, expected, message?)
static JSValue js_assert_strictEqual(JSContext* ctx,
                                      JSValueConst this_val,
                                      int argc, JSValueConst* argv) {
    if (argc < 2) {
        return JS_Throw(ctx, createAssertionError(ctx, "Missing arguments", JS_UNDEFINED, JS_UNDEFINED, "==="));
    }

    if (!jsValuesEqual(ctx, argv[0], argv[1], true)) {
        const char* msg = "Values are not strictly equal";
        if (argc >= 3 && JS_IsString(argv[2])) {
            msg = JS_ToCString(ctx, argv[2]);
            JSValue err = createAssertionError(ctx, msg, argv[0], argv[1], "===");
            JS_FreeCString(ctx, msg);
            return JS_Throw(ctx, err);
        }
        return JS_Throw(ctx, createAssertionError(ctx, msg, argv[0], argv[1], "==="));
    }

    return JS_UNDEFINED;
}

// assert.notStrictEqual(actual, expected, message?)
static JSValue js_assert_notStrictEqual(JSContext* ctx,
                                         JSValueConst this_val,
                                         int argc, JSValueConst* argv) {
    if (argc < 2) {
        return JS_Throw(ctx, createAssertionError(ctx, "Missing arguments", JS_UNDEFINED, JS_UNDEFINED, "!=="));
    }

    if (jsValuesEqual(ctx, argv[0], argv[1], true)) {
        const char* msg = "Values are strictly equal";
        if (argc >= 3 && JS_IsString(argv[2])) {
            msg = JS_ToCString(ctx, argv[2]);
            JSValue err = createAssertionError(ctx, msg, argv[0], argv[1], "!==");
            JS_FreeCString(ctx, msg);
            return JS_Throw(ctx, err);
        }
        return JS_Throw(ctx, createAssertionError(ctx, msg, argv[0], argv[1], "!=="));
    }

    return JS_UNDEFINED;
}

// assert.throws(fn, error?, message?)
static JSValue js_assert_throws(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) {
        return JS_Throw(ctx, createAssertionError(ctx, "First argument must be a function", JS_UNDEFINED, JS_UNDEFINED, "throws"));
    }

    JSValue result = JS_Call(ctx, argv[0], JS_UNDEFINED, 0, nullptr);

    if (!JS_IsException(result)) {
        JS_FreeValue(ctx, result);
        return JS_Throw(ctx, createAssertionError(ctx, "Missing expected exception", JS_UNDEFINED, JS_UNDEFINED, "throws"));
    }

    // 예외 발생함 - 성공
    JSValue exception = JS_GetException(ctx);
    JS_FreeValue(ctx, exception);
    JS_FreeValue(ctx, result);

    return JS_UNDEFINED;
}

// assert.doesNotThrow(fn, error?, message?)
static JSValue js_assert_doesNotThrow(JSContext* ctx,
                                       JSValueConst this_val,
                                       int argc, JSValueConst* argv) {
    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) {
        return JS_Throw(ctx, createAssertionError(ctx, "First argument must be a function", JS_UNDEFINED, JS_UNDEFINED, "doesNotThrow"));
    }

    JSValue result = JS_Call(ctx, argv[0], JS_UNDEFINED, 0, nullptr);

    if (JS_IsException(result)) {
        JSValue exception = JS_GetException(ctx);
        const char* msg = JS_ToCString(ctx, exception);
        std::string errMsg = "Got unwanted exception: ";
        errMsg += msg ? msg : "unknown";
        if (msg) JS_FreeCString(ctx, msg);
        JS_FreeValue(ctx, exception);
        JS_FreeValue(ctx, result);
        return JS_Throw(ctx, createAssertionError(ctx, errMsg.c_str(), JS_UNDEFINED, JS_UNDEFINED, "doesNotThrow"));
    }

    JS_FreeValue(ctx, result);
    return JS_UNDEFINED;
}

// assert.fail(message?)
static JSValue js_assert_fail(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    const char* msg = "Failed";
    if (argc >= 1 && JS_IsString(argv[0])) {
        msg = JS_ToCString(ctx, argv[0]);
        JSValue err = createAssertionError(ctx, msg, JS_UNDEFINED, JS_UNDEFINED, "fail");
        JS_FreeCString(ctx, msg);
        return JS_Throw(ctx, err);
    }
    return JS_Throw(ctx, createAssertionError(ctx, msg, JS_UNDEFINED, JS_UNDEFINED, "fail"));
}

// assert 모듈 생성
JSValue createAssertModule(JSContext* ctx) {
    // assert 자체가 함수이면서 객체
    JSValue assert = JS_NewCFunction(ctx, js_assert, "assert", 2);

    JS_SetPropertyStr(ctx, assert, "ok",
        JS_NewCFunction(ctx, js_assert_ok, "ok", 2));
    JS_SetPropertyStr(ctx, assert, "equal",
        JS_NewCFunction(ctx, js_assert_equal, "equal", 3));
    JS_SetPropertyStr(ctx, assert, "notEqual",
        JS_NewCFunction(ctx, js_assert_notEqual, "notEqual", 3));
    JS_SetPropertyStr(ctx, assert, "strictEqual",
        JS_NewCFunction(ctx, js_assert_strictEqual, "strictEqual", 3));
    JS_SetPropertyStr(ctx, assert, "notStrictEqual",
        JS_NewCFunction(ctx, js_assert_notStrictEqual, "notStrictEqual", 3));
    JS_SetPropertyStr(ctx, assert, "throws",
        JS_NewCFunction(ctx, js_assert_throws, "throws", 3));
    JS_SetPropertyStr(ctx, assert, "doesNotThrow",
        JS_NewCFunction(ctx, js_assert_doesNotThrow, "doesNotThrow", 3));
    JS_SetPropertyStr(ctx, assert, "fail",
        JS_NewCFunction(ctx, js_assert_fail, "fail", 1));

    // AssertionError 클래스
    JS_SetPropertyStr(ctx, assert, "AssertionError",
        JS_NewCFunction(ctx, [](JSContext* c, JSValueConst, int argc, JSValueConst* argv) -> JSValue {
            JSValue err = JS_NewError(c);
            JS_SetPropertyStr(c, err, "name", JS_NewString(c, "AssertionError"));
            if (argc >= 1) {
                JSValue msg = JS_GetPropertyStr(c, argv[0], "message");
                if (!JS_IsUndefined(msg)) {
                    JS_SetPropertyStr(c, err, "message", msg);
                } else {
                    JS_FreeValue(c, msg);
                }
            }
            return err;
        }, "AssertionError", 1));

    return assert;
}

} // namespace KimNode
