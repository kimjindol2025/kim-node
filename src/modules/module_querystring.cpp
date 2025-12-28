/**
 * kim-node querystring Module
 * 쿼리스트링 파싱 및 직렬화
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>

namespace KimNode {

// URL 디코딩
static std::string urlDecode(const std::string& str) {
    std::string result;
    for (size_t i = 0; i < str.length(); i++) {
        if (str[i] == '%' && i + 2 < str.length()) {
            int val;
            std::istringstream iss(str.substr(i + 1, 2));
            if (iss >> std::hex >> val) {
                result += static_cast<char>(val);
                i += 2;
            } else {
                result += str[i];
            }
        } else if (str[i] == '+') {
            result += ' ';
        } else {
            result += str[i];
        }
    }
    return result;
}

// URL 인코딩
static std::string urlEncode(const std::string& str) {
    std::ostringstream result;
    result << std::hex << std::uppercase;

    for (unsigned char c : str) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            result << c;
        } else if (c == ' ') {
            result << '+';
        } else {
            result << '%' << std::setw(2) << std::setfill('0') << (int)c;
        }
    }

    return result.str();
}

// querystring.parse(str, sep?, eq?, options?)
static JSValue js_qs_parse(JSContext* ctx,
                            JSValueConst this_val,
                            int argc, JSValueConst* argv) {
    if (argc < 1) return JS_NewObject(ctx);

    const char* str = JS_ToCString(ctx, argv[0]);
    if (!str) return JS_NewObject(ctx);

    std::string sep = "&";
    std::string eq = "=";

    if (argc >= 2 && JS_IsString(argv[1])) {
        const char* s = JS_ToCString(ctx, argv[1]);
        if (s) { sep = s; JS_FreeCString(ctx, s); }
    }
    if (argc >= 3 && JS_IsString(argv[2])) {
        const char* e = JS_ToCString(ctx, argv[2]);
        if (e) { eq = e; JS_FreeCString(ctx, e); }
    }

    JSValue result = JS_NewObject(ctx);
    std::string query(str);
    JS_FreeCString(ctx, str);

    // ? 제거
    if (!query.empty() && query[0] == '?') {
        query = query.substr(1);
    }

    size_t pos = 0;
    while (pos < query.length()) {
        size_t sepPos = query.find(sep, pos);
        if (sepPos == std::string::npos) sepPos = query.length();

        std::string pair = query.substr(pos, sepPos - pos);

        size_t eqPos = pair.find(eq);
        std::string key, value;

        if (eqPos != std::string::npos) {
            key = urlDecode(pair.substr(0, eqPos));
            value = urlDecode(pair.substr(eqPos + eq.length()));
        } else {
            key = urlDecode(pair);
            value = "";
        }

        if (!key.empty()) {
            // 기존 값 확인 (배열 처리)
            JSValue existing = JS_GetPropertyStr(ctx, result, key.c_str());
            if (JS_IsUndefined(existing)) {
                JS_SetPropertyStr(ctx, result, key.c_str(), JS_NewString(ctx, value.c_str()));
            } else if (JS_IsArray(existing)) {
                // 배열에 추가
                uint32_t len;
                JSValue lenVal = JS_GetPropertyStr(ctx, existing, "length");
                JS_ToUint32(ctx, &len, lenVal);
                JS_FreeValue(ctx, lenVal);
                JS_SetPropertyUint32(ctx, existing, len, JS_NewString(ctx, value.c_str()));
            } else {
                // 배열로 변환
                JSValue arr = JS_NewArray(ctx);
                JS_SetPropertyUint32(ctx, arr, 0, existing);
                JS_SetPropertyUint32(ctx, arr, 1, JS_NewString(ctx, value.c_str()));
                JS_SetPropertyStr(ctx, result, key.c_str(), arr);
            }
            if (!JS_IsUndefined(existing) && !JS_IsArray(existing)) {
                // existing은 이미 배열에 들어갔으므로 free하지 않음
            } else {
                JS_FreeValue(ctx, existing);
            }
        }

        pos = sepPos + sep.length();
    }

    return result;
}

// querystring.stringify(obj, sep?, eq?, options?)
static JSValue js_qs_stringify(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1 || !JS_IsObject(argv[0])) return JS_NewString(ctx, "");

    std::string sep = "&";
    std::string eq = "=";

    if (argc >= 2 && JS_IsString(argv[1])) {
        const char* s = JS_ToCString(ctx, argv[1]);
        if (s) { sep = s; JS_FreeCString(ctx, s); }
    }
    if (argc >= 3 && JS_IsString(argv[2])) {
        const char* e = JS_ToCString(ctx, argv[2]);
        if (e) { eq = e; JS_FreeCString(ctx, e); }
    }

    std::string result;
    bool first = true;

    JSPropertyEnum* props;
    uint32_t len;
    if (JS_GetOwnPropertyNames(ctx, &props, &len, argv[0], JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) == 0) {
        for (uint32_t i = 0; i < len; i++) {
            JSValue key = JS_AtomToString(ctx, props[i].atom);
            JSValue val = JS_GetProperty(ctx, argv[0], props[i].atom);

            const char* keyStr = JS_ToCString(ctx, key);

            if (JS_IsArray(val)) {
                // 배열 처리
                uint32_t arrLen;
                JSValue arrLenVal = JS_GetPropertyStr(ctx, val, "length");
                JS_ToUint32(ctx, &arrLen, arrLenVal);
                JS_FreeValue(ctx, arrLenVal);

                for (uint32_t j = 0; j < arrLen; j++) {
                    JSValue elem = JS_GetPropertyUint32(ctx, val, j);
                    const char* elemStr = JS_ToCString(ctx, elem);

                    if (!first) result += sep;
                    first = false;

                    if (keyStr) result += urlEncode(keyStr);
                    result += eq;
                    if (elemStr) result += urlEncode(elemStr);

                    if (elemStr) JS_FreeCString(ctx, elemStr);
                    JS_FreeValue(ctx, elem);
                }
            } else {
                const char* valStr = JS_ToCString(ctx, val);

                if (!first) result += sep;
                first = false;

                if (keyStr) result += urlEncode(keyStr);
                result += eq;
                if (valStr) result += urlEncode(valStr);

                if (valStr) JS_FreeCString(ctx, valStr);
            }

            if (keyStr) JS_FreeCString(ctx, keyStr);
            JS_FreeValue(ctx, key);
            JS_FreeValue(ctx, val);
            JS_FreeAtom(ctx, props[i].atom);
        }
        js_free(ctx, props);
    }

    return JS_NewString(ctx, result.c_str());
}

// querystring.escape(str)
static JSValue js_qs_escape(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    if (argc < 1) return JS_NewString(ctx, "");

    const char* str = JS_ToCString(ctx, argv[0]);
    if (!str) return JS_NewString(ctx, "");

    std::string result = urlEncode(str);
    JS_FreeCString(ctx, str);

    return JS_NewString(ctx, result.c_str());
}

// querystring.unescape(str)
static JSValue js_qs_unescape(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1) return JS_NewString(ctx, "");

    const char* str = JS_ToCString(ctx, argv[0]);
    if (!str) return JS_NewString(ctx, "");

    std::string result = urlDecode(str);
    JS_FreeCString(ctx, str);

    return JS_NewString(ctx, result.c_str());
}

// querystring.decode (parse alias)
// querystring.encode (stringify alias)

// querystring 모듈 생성
JSValue createQuerystringModule(JSContext* ctx) {
    JSValue qs = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, qs, "parse",
        JS_NewCFunction(ctx, js_qs_parse, "parse", 4));
    JS_SetPropertyStr(ctx, qs, "stringify",
        JS_NewCFunction(ctx, js_qs_stringify, "stringify", 4));
    JS_SetPropertyStr(ctx, qs, "escape",
        JS_NewCFunction(ctx, js_qs_escape, "escape", 1));
    JS_SetPropertyStr(ctx, qs, "unescape",
        JS_NewCFunction(ctx, js_qs_unescape, "unescape", 1));

    // 별칭
    JS_SetPropertyStr(ctx, qs, "decode",
        JS_NewCFunction(ctx, js_qs_parse, "decode", 4));
    JS_SetPropertyStr(ctx, qs, "encode",
        JS_NewCFunction(ctx, js_qs_stringify, "encode", 4));

    return qs;
}

} // namespace KimNode
