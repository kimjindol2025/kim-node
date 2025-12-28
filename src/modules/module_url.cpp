/**
 * kim-node url Module
 * URL 파싱 및 조작
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <string>
#include <map>

namespace KimNode {

// URL 파싱 헬퍼
struct ParsedURL {
    std::string protocol;
    std::string auth;
    std::string hostname;
    std::string port;
    std::string pathname;
    std::string search;
    std::string hash;
};

static ParsedURL parseURL(const std::string& url) {
    ParsedURL result;
    std::string remaining = url;
    size_t pos;

    // 프로토콜 (http:, https:, etc)
    pos = remaining.find("://");
    if (pos != std::string::npos) {
        result.protocol = remaining.substr(0, pos + 1);  // "http:"
        remaining = remaining.substr(pos + 3);
    }

    // hash (#)
    pos = remaining.find('#');
    if (pos != std::string::npos) {
        result.hash = remaining.substr(pos);
        remaining = remaining.substr(0, pos);
    }

    // search (?)
    pos = remaining.find('?');
    if (pos != std::string::npos) {
        result.search = remaining.substr(pos);
        remaining = remaining.substr(0, pos);
    }

    // pathname (/)
    pos = remaining.find('/');
    if (pos != std::string::npos) {
        result.pathname = remaining.substr(pos);
        remaining = remaining.substr(0, pos);
    } else {
        result.pathname = "/";
    }

    // auth (@)
    pos = remaining.find('@');
    if (pos != std::string::npos) {
        result.auth = remaining.substr(0, pos);
        remaining = remaining.substr(pos + 1);
    }

    // port (:)
    pos = remaining.find(':');
    if (pos != std::string::npos) {
        result.port = remaining.substr(pos + 1);
        result.hostname = remaining.substr(0, pos);
    } else {
        result.hostname = remaining;
    }

    return result;
}

// url.parse(urlString, parseQueryString?, slashesDenoteHost?)
static JSValue js_url_parse(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    if (argc < 1) return JS_EXCEPTION;

    const char* urlStr = JS_ToCString(ctx, argv[0]);
    if (!urlStr) return JS_EXCEPTION;

    ParsedURL parsed = parseURL(urlStr);
    JS_FreeCString(ctx, urlStr);

    JSValue obj = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, obj, "protocol",
        JS_NewString(ctx, parsed.protocol.c_str()));
    JS_SetPropertyStr(ctx, obj, "slashes",
        JS_NewBool(ctx, !parsed.protocol.empty()));
    JS_SetPropertyStr(ctx, obj, "auth",
        parsed.auth.empty() ? JS_NULL : JS_NewString(ctx, parsed.auth.c_str()));
    JS_SetPropertyStr(ctx, obj, "host",
        JS_NewString(ctx, (parsed.hostname + (parsed.port.empty() ? "" : ":" + parsed.port)).c_str()));
    JS_SetPropertyStr(ctx, obj, "hostname",
        JS_NewString(ctx, parsed.hostname.c_str()));
    JS_SetPropertyStr(ctx, obj, "port",
        parsed.port.empty() ? JS_NULL : JS_NewString(ctx, parsed.port.c_str()));
    JS_SetPropertyStr(ctx, obj, "pathname",
        JS_NewString(ctx, parsed.pathname.c_str()));
    JS_SetPropertyStr(ctx, obj, "search",
        parsed.search.empty() ? JS_NULL : JS_NewString(ctx, parsed.search.c_str()));
    JS_SetPropertyStr(ctx, obj, "query",
        parsed.search.empty() ? JS_NULL : JS_NewString(ctx, parsed.search.substr(1).c_str()));
    JS_SetPropertyStr(ctx, obj, "hash",
        parsed.hash.empty() ? JS_NULL : JS_NewString(ctx, parsed.hash.c_str()));

    // href
    std::string href = parsed.protocol + "//" +
                       (parsed.auth.empty() ? "" : parsed.auth + "@") +
                       parsed.hostname +
                       (parsed.port.empty() ? "" : ":" + parsed.port) +
                       parsed.pathname + parsed.search + parsed.hash;
    JS_SetPropertyStr(ctx, obj, "href", JS_NewString(ctx, href.c_str()));

    // path = pathname + search
    JS_SetPropertyStr(ctx, obj, "path",
        JS_NewString(ctx, (parsed.pathname + parsed.search).c_str()));

    return obj;
}

// url.format(urlObject)
static JSValue js_url_format(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    if (argc < 1 || !JS_IsObject(argv[0])) return JS_EXCEPTION;

    std::string result;

    // protocol
    JSValue protocol = JS_GetPropertyStr(ctx, argv[0], "protocol");
    if (JS_IsString(protocol)) {
        const char* p = JS_ToCString(ctx, protocol);
        if (p) { result += p; result += "//"; JS_FreeCString(ctx, p); }
    }
    JS_FreeValue(ctx, protocol);

    // auth
    JSValue auth = JS_GetPropertyStr(ctx, argv[0], "auth");
    if (JS_IsString(auth)) {
        const char* a = JS_ToCString(ctx, auth);
        if (a) { result += a; result += "@"; JS_FreeCString(ctx, a); }
    }
    JS_FreeValue(ctx, auth);

    // host or hostname+port
    JSValue host = JS_GetPropertyStr(ctx, argv[0], "host");
    if (JS_IsString(host)) {
        const char* h = JS_ToCString(ctx, host);
        if (h) { result += h; JS_FreeCString(ctx, h); }
    } else {
        JSValue hostname = JS_GetPropertyStr(ctx, argv[0], "hostname");
        if (JS_IsString(hostname)) {
            const char* h = JS_ToCString(ctx, hostname);
            if (h) { result += h; JS_FreeCString(ctx, h); }
        }
        JS_FreeValue(ctx, hostname);

        JSValue port = JS_GetPropertyStr(ctx, argv[0], "port");
        if (JS_IsString(port)) {
            const char* p = JS_ToCString(ctx, port);
            if (p) { result += ":"; result += p; JS_FreeCString(ctx, p); }
        } else if (JS_IsNumber(port)) {
            int32_t p;
            JS_ToInt32(ctx, &p, port);
            result += ":" + std::to_string(p);
        }
        JS_FreeValue(ctx, port);
    }
    JS_FreeValue(ctx, host);

    // pathname
    JSValue pathname = JS_GetPropertyStr(ctx, argv[0], "pathname");
    if (JS_IsString(pathname)) {
        const char* p = JS_ToCString(ctx, pathname);
        if (p) { result += p; JS_FreeCString(ctx, p); }
    }
    JS_FreeValue(ctx, pathname);

    // search
    JSValue search = JS_GetPropertyStr(ctx, argv[0], "search");
    if (JS_IsString(search)) {
        const char* s = JS_ToCString(ctx, search);
        if (s) { result += s; JS_FreeCString(ctx, s); }
    }
    JS_FreeValue(ctx, search);

    // hash
    JSValue hash = JS_GetPropertyStr(ctx, argv[0], "hash");
    if (JS_IsString(hash)) {
        const char* h = JS_ToCString(ctx, hash);
        if (h) { result += h; JS_FreeCString(ctx, h); }
    }
    JS_FreeValue(ctx, hash);

    return JS_NewString(ctx, result.c_str());
}

// url.resolve(from, to)
static JSValue js_url_resolve(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 2) return JS_EXCEPTION;

    const char* from = JS_ToCString(ctx, argv[0]);
    const char* to = JS_ToCString(ctx, argv[1]);
    if (!from || !to) {
        if (from) JS_FreeCString(ctx, from);
        if (to) JS_FreeCString(ctx, to);
        return JS_EXCEPTION;
    }

    std::string toStr(to);
    std::string result;

    // 절대 URL인 경우
    if (toStr.find("://") != std::string::npos) {
        result = toStr;
    } else if (toStr[0] == '/') {
        // 루트 상대 경로
        ParsedURL parsed = parseURL(from);
        result = parsed.protocol + "//" + parsed.hostname;
        if (!parsed.port.empty()) result += ":" + parsed.port;
        result += toStr;
    } else {
        // 상대 경로
        ParsedURL parsed = parseURL(from);
        result = parsed.protocol + "//" + parsed.hostname;
        if (!parsed.port.empty()) result += ":" + parsed.port;

        // 기존 경로에서 마지막 / 이후 제거
        std::string basePath = parsed.pathname;
        size_t lastSlash = basePath.rfind('/');
        if (lastSlash != std::string::npos) {
            basePath = basePath.substr(0, lastSlash + 1);
        }
        result += basePath + toStr;
    }

    JS_FreeCString(ctx, from);
    JS_FreeCString(ctx, to);

    return JS_NewString(ctx, result.c_str());
}

// ============== URL 클래스 (WHATWG) ==============

// URL 생성자
static JSValue js_URL_constructor(JSContext* ctx,
                                   JSValueConst this_val,
                                   int argc, JSValueConst* argv) {
    if (argc < 1) return JS_ThrowTypeError(ctx, "URL requires at least 1 argument");

    const char* urlStr = JS_ToCString(ctx, argv[0]);
    if (!urlStr) return JS_EXCEPTION;

    std::string fullUrl(urlStr);
    JS_FreeCString(ctx, urlStr);

    // base URL 처리
    if (argc >= 2 && JS_IsString(argv[1])) {
        const char* baseStr = JS_ToCString(ctx, argv[1]);
        if (baseStr) {
            // 간단한 resolve
            if (fullUrl.find("://") == std::string::npos) {
                ParsedURL base = parseURL(baseStr);
                if (fullUrl[0] == '/') {
                    fullUrl = base.protocol + "//" + base.hostname +
                              (base.port.empty() ? "" : ":" + base.port) + fullUrl;
                } else {
                    std::string basePath = base.pathname;
                    size_t lastSlash = basePath.rfind('/');
                    if (lastSlash != std::string::npos) {
                        basePath = basePath.substr(0, lastSlash + 1);
                    }
                    fullUrl = base.protocol + "//" + base.hostname +
                              (base.port.empty() ? "" : ":" + base.port) +
                              basePath + fullUrl;
                }
            }
            JS_FreeCString(ctx, baseStr);
        }
    }

    ParsedURL parsed = parseURL(fullUrl);

    JSValue url = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, url, "href", JS_NewString(ctx, fullUrl.c_str()));
    JS_SetPropertyStr(ctx, url, "origin",
        JS_NewString(ctx, (parsed.protocol + "//" + parsed.hostname +
                          (parsed.port.empty() ? "" : ":" + parsed.port)).c_str()));
    JS_SetPropertyStr(ctx, url, "protocol", JS_NewString(ctx, parsed.protocol.c_str()));
    JS_SetPropertyStr(ctx, url, "username",
        parsed.auth.empty() ? JS_NewString(ctx, "") :
        JS_NewString(ctx, parsed.auth.substr(0, parsed.auth.find(':')).c_str()));
    JS_SetPropertyStr(ctx, url, "password", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, url, "host",
        JS_NewString(ctx, (parsed.hostname + (parsed.port.empty() ? "" : ":" + parsed.port)).c_str()));
    JS_SetPropertyStr(ctx, url, "hostname", JS_NewString(ctx, parsed.hostname.c_str()));
    JS_SetPropertyStr(ctx, url, "port", JS_NewString(ctx, parsed.port.c_str()));
    JS_SetPropertyStr(ctx, url, "pathname", JS_NewString(ctx, parsed.pathname.c_str()));
    JS_SetPropertyStr(ctx, url, "search", JS_NewString(ctx, parsed.search.c_str()));
    JS_SetPropertyStr(ctx, url, "hash", JS_NewString(ctx, parsed.hash.c_str()));

    // searchParams (간단한 구현)
    JSValue searchParams = JS_NewObject(ctx);
    if (!parsed.search.empty()) {
        std::string query = parsed.search.substr(1);  // ? 제거
        size_t pos = 0;
        while (pos < query.length()) {
            size_t ampPos = query.find('&', pos);
            if (ampPos == std::string::npos) ampPos = query.length();

            std::string pair = query.substr(pos, ampPos - pos);
            size_t eqPos = pair.find('=');
            if (eqPos != std::string::npos) {
                std::string key = pair.substr(0, eqPos);
                std::string val = pair.substr(eqPos + 1);
                JS_SetPropertyStr(ctx, searchParams, key.c_str(), JS_NewString(ctx, val.c_str()));
            }
            pos = ampPos + 1;
        }
    }
    JS_SetPropertyStr(ctx, url, "searchParams", searchParams);

    // toString 메서드
    JS_SetPropertyStr(ctx, url, "toString",
        JS_NewCFunction(ctx, [](JSContext* c, JSValueConst t, int, JSValueConst*) -> JSValue {
            return JS_GetPropertyStr(c, t, "href");
        }, "toString", 0));

    return url;
}

// URLSearchParams 생성자
static JSValue js_URLSearchParams_constructor(JSContext* ctx,
                                               JSValueConst this_val,
                                               int argc, JSValueConst* argv) {
    JSValue params = JS_NewObject(ctx);
    JSValue entries = JS_NewArray(ctx);
    uint32_t idx = 0;

    if (argc >= 1) {
        if (JS_IsString(argv[0])) {
            const char* str = JS_ToCString(ctx, argv[0]);
            if (str) {
                std::string query(str);
                if (!query.empty() && query[0] == '?') query = query.substr(1);

                size_t pos = 0;
                while (pos < query.length()) {
                    size_t ampPos = query.find('&', pos);
                    if (ampPos == std::string::npos) ampPos = query.length();

                    std::string pair = query.substr(pos, ampPos - pos);
                    size_t eqPos = pair.find('=');
                    if (eqPos != std::string::npos) {
                        std::string key = pair.substr(0, eqPos);
                        std::string val = pair.substr(eqPos + 1);

                        JSValue entry = JS_NewArray(ctx);
                        JS_SetPropertyUint32(ctx, entry, 0, JS_NewString(ctx, key.c_str()));
                        JS_SetPropertyUint32(ctx, entry, 1, JS_NewString(ctx, val.c_str()));
                        JS_SetPropertyUint32(ctx, entries, idx++, entry);
                    }
                    pos = ampPos + 1;
                }
                JS_FreeCString(ctx, str);
            }
        }
    }

    JS_SetPropertyStr(ctx, params, "_entries", entries);

    // get(name)
    JS_SetPropertyStr(ctx, params, "get",
        JS_NewCFunction(ctx, [](JSContext* c, JSValueConst t, int argc, JSValueConst* argv) -> JSValue {
            if (argc < 1) return JS_NULL;
            const char* name = JS_ToCString(c, argv[0]);
            if (!name) return JS_NULL;

            JSValue entries = JS_GetPropertyStr(c, t, "_entries");
            uint32_t len;
            JSValue lenVal = JS_GetPropertyStr(c, entries, "length");
            JS_ToUint32(c, &len, lenVal);
            JS_FreeValue(c, lenVal);

            for (uint32_t i = 0; i < len; i++) {
                JSValue entry = JS_GetPropertyUint32(c, entries, i);
                JSValue key = JS_GetPropertyUint32(c, entry, 0);
                const char* keyStr = JS_ToCString(c, key);
                if (keyStr && strcmp(keyStr, name) == 0) {
                    JSValue val = JS_GetPropertyUint32(c, entry, 1);
                    JS_FreeCString(c, keyStr);
                    JS_FreeValue(c, key);
                    JS_FreeValue(c, entry);
                    JS_FreeValue(c, entries);
                    JS_FreeCString(c, name);
                    return val;
                }
                if (keyStr) JS_FreeCString(c, keyStr);
                JS_FreeValue(c, key);
                JS_FreeValue(c, entry);
            }

            JS_FreeValue(c, entries);
            JS_FreeCString(c, name);
            return JS_NULL;
        }, "get", 1));

    // toString()
    JS_SetPropertyStr(ctx, params, "toString",
        JS_NewCFunction(ctx, [](JSContext* c, JSValueConst t, int, JSValueConst*) -> JSValue {
            JSValue entries = JS_GetPropertyStr(c, t, "_entries");
            uint32_t len;
            JSValue lenVal = JS_GetPropertyStr(c, entries, "length");
            JS_ToUint32(c, &len, lenVal);
            JS_FreeValue(c, lenVal);

            std::string result;
            for (uint32_t i = 0; i < len; i++) {
                if (i > 0) result += "&";
                JSValue entry = JS_GetPropertyUint32(c, entries, i);
                JSValue key = JS_GetPropertyUint32(c, entry, 0);
                JSValue val = JS_GetPropertyUint32(c, entry, 1);

                const char* k = JS_ToCString(c, key);
                const char* v = JS_ToCString(c, val);
                if (k && v) {
                    result += k;
                    result += "=";
                    result += v;
                }
                if (k) JS_FreeCString(c, k);
                if (v) JS_FreeCString(c, v);
                JS_FreeValue(c, key);
                JS_FreeValue(c, val);
                JS_FreeValue(c, entry);
            }

            JS_FreeValue(c, entries);
            return JS_NewString(c, result.c_str());
        }, "toString", 0));

    return params;
}

// url 모듈 생성
JSValue createUrlModule(JSContext* ctx) {
    JSValue url = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, url, "parse",
        JS_NewCFunction(ctx, js_url_parse, "parse", 3));
    JS_SetPropertyStr(ctx, url, "format",
        JS_NewCFunction(ctx, js_url_format, "format", 1));
    JS_SetPropertyStr(ctx, url, "resolve",
        JS_NewCFunction(ctx, js_url_resolve, "resolve", 2));

    // URL 클래스
    JS_SetPropertyStr(ctx, url, "URL",
        JS_NewCFunction(ctx, js_URL_constructor, "URL", 2));

    // URLSearchParams 클래스
    JS_SetPropertyStr(ctx, url, "URLSearchParams",
        JS_NewCFunction(ctx, js_URLSearchParams_constructor, "URLSearchParams", 1));

    return url;
}

} // namespace KimNode
