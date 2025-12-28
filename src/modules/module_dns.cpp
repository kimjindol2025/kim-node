/**
 * kim-node dns Module
 * DNS 조회 - 서비스 발견
 *
 * Node.js 호환 API:
 * - lookup(hostname) - IP 주소 조회
 * - resolve(hostname, rrtype) - DNS 레코드 조회
 * - reverse(ip) - 역방향 조회
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>

namespace KimNode {

// ============================================================================
// dns.lookup(hostname, options)
// ============================================================================

static JSValue js_dns_lookup(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    (void)this_val;
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "lookup requires hostname");
    }

    const char* hostname = JS_ToCString(ctx, argv[0]);
    if (!hostname) {
        return JS_ThrowTypeError(ctx, "hostname must be a string");
    }

    // 옵션에서 family 가져오기
    int family = AF_UNSPEC;  // 기본: IPv4/IPv6 모두
    bool all = false;

    if (argc >= 2 && JS_IsObject(argv[1])) {
        JSValue familyVal = JS_GetPropertyStr(ctx, argv[1], "family");
        if (JS_IsNumber(familyVal)) {
            int32_t fam;
            JS_ToInt32(ctx, &fam, familyVal);
            if (fam == 4) family = AF_INET;
            else if (fam == 6) family = AF_INET6;
        }
        JS_FreeValue(ctx, familyVal);

        JSValue allVal = JS_GetPropertyStr(ctx, argv[1], "all");
        all = JS_ToBool(ctx, allVal);
        JS_FreeValue(ctx, allVal);
    } else if (argc >= 2 && JS_IsNumber(argv[1])) {
        int32_t fam;
        JS_ToInt32(ctx, &fam, argv[1]);
        if (fam == 4) family = AF_INET;
        else if (fam == 6) family = AF_INET6;
    }

    struct addrinfo hints = {};
    hints.ai_family = family;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo* result = nullptr;
    int ret = getaddrinfo(hostname, nullptr, &hints, &result);

    JS_FreeCString(ctx, hostname);

    if (ret != 0) {
        return JS_ThrowTypeError(ctx, "getaddrinfo failed: %s", gai_strerror(ret));
    }

    if (all) {
        // 모든 주소 반환
        JSValue arr = JS_NewArray(ctx);
        int idx = 0;

        for (struct addrinfo* rp = result; rp != nullptr; rp = rp->ai_next) {
            char addrStr[INET6_ADDRSTRLEN];

            if (rp->ai_family == AF_INET) {
                struct sockaddr_in* sin = (struct sockaddr_in*)rp->ai_addr;
                inet_ntop(AF_INET, &sin->sin_addr, addrStr, sizeof(addrStr));
            } else if (rp->ai_family == AF_INET6) {
                struct sockaddr_in6* sin6 = (struct sockaddr_in6*)rp->ai_addr;
                inet_ntop(AF_INET6, &sin6->sin6_addr, addrStr, sizeof(addrStr));
            } else {
                continue;
            }

            JSValue entry = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, entry, "address", JS_NewString(ctx, addrStr));
            JS_SetPropertyStr(ctx, entry, "family", JS_NewInt32(ctx, rp->ai_family == AF_INET ? 4 : 6));
            JS_SetPropertyUint32(ctx, arr, idx++, entry);
        }

        freeaddrinfo(result);
        return arr;
    } else {
        // 첫 번째 주소만 반환
        char addrStr[INET6_ADDRSTRLEN] = "";
        int resultFamily = 4;

        if (result) {
            if (result->ai_family == AF_INET) {
                struct sockaddr_in* sin = (struct sockaddr_in*)result->ai_addr;
                inet_ntop(AF_INET, &sin->sin_addr, addrStr, sizeof(addrStr));
                resultFamily = 4;
            } else if (result->ai_family == AF_INET6) {
                struct sockaddr_in6* sin6 = (struct sockaddr_in6*)result->ai_addr;
                inet_ntop(AF_INET6, &sin6->sin6_addr, addrStr, sizeof(addrStr));
                resultFamily = 6;
            }
        }

        freeaddrinfo(result);

        JSValue obj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, obj, "address", JS_NewString(ctx, addrStr));
        JS_SetPropertyStr(ctx, obj, "family", JS_NewInt32(ctx, resultFamily));
        return obj;
    }
}

// ============================================================================
// dns.resolve(hostname, rrtype)
// ============================================================================

static JSValue js_dns_resolve(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    (void)this_val;
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "resolve requires hostname");
    }

    const char* hostname = JS_ToCString(ctx, argv[0]);
    if (!hostname) {
        return JS_ThrowTypeError(ctx, "hostname must be a string");
    }

    // rrtype (기본: A)
    const char* rrtype = "A";
    if (argc >= 2) {
        rrtype = JS_ToCString(ctx, argv[1]);
        if (!rrtype) rrtype = "A";
    }

    int family = AF_INET;
    if (strcmp(rrtype, "AAAA") == 0) {
        family = AF_INET6;
    }

    struct addrinfo hints = {};
    hints.ai_family = family;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo* result = nullptr;
    int ret = getaddrinfo(hostname, nullptr, &hints, &result);

    JS_FreeCString(ctx, hostname);
    if (argc >= 2) JS_FreeCString(ctx, rrtype);

    if (ret != 0) {
        return JS_ThrowTypeError(ctx, "resolve failed: %s", gai_strerror(ret));
    }

    JSValue arr = JS_NewArray(ctx);
    int idx = 0;

    for (struct addrinfo* rp = result; rp != nullptr; rp = rp->ai_next) {
        char addrStr[INET6_ADDRSTRLEN];

        if (rp->ai_family == AF_INET) {
            struct sockaddr_in* sin = (struct sockaddr_in*)rp->ai_addr;
            inet_ntop(AF_INET, &sin->sin_addr, addrStr, sizeof(addrStr));
        } else if (rp->ai_family == AF_INET6) {
            struct sockaddr_in6* sin6 = (struct sockaddr_in6*)rp->ai_addr;
            inet_ntop(AF_INET6, &sin6->sin6_addr, addrStr, sizeof(addrStr));
        } else {
            continue;
        }

        JS_SetPropertyUint32(ctx, arr, idx++, JS_NewString(ctx, addrStr));
    }

    freeaddrinfo(result);
    return arr;
}

// ============================================================================
// dns.reverse(ip)
// ============================================================================

static JSValue js_dns_reverse(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    (void)this_val;
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "reverse requires ip address");
    }

    const char* ip = JS_ToCString(ctx, argv[0]);
    if (!ip) {
        return JS_ThrowTypeError(ctx, "ip must be a string");
    }

    struct sockaddr_storage ss = {};
    socklen_t sslen;

    // IPv4 또는 IPv6 파싱
    struct sockaddr_in* sin = (struct sockaddr_in*)&ss;
    struct sockaddr_in6* sin6 = (struct sockaddr_in6*)&ss;

    if (inet_pton(AF_INET, ip, &sin->sin_addr) == 1) {
        sin->sin_family = AF_INET;
        sslen = sizeof(struct sockaddr_in);
    } else if (inet_pton(AF_INET6, ip, &sin6->sin6_addr) == 1) {
        sin6->sin6_family = AF_INET6;
        sslen = sizeof(struct sockaddr_in6);
    } else {
        JS_FreeCString(ctx, ip);
        return JS_ThrowTypeError(ctx, "Invalid IP address");
    }

    JS_FreeCString(ctx, ip);

    char host[NI_MAXHOST];
    int ret = getnameinfo((struct sockaddr*)&ss, sslen, host, sizeof(host),
                          nullptr, 0, NI_NAMEREQD);

    if (ret != 0) {
        return JS_ThrowTypeError(ctx, "reverse lookup failed: %s", gai_strerror(ret));
    }

    JSValue arr = JS_NewArray(ctx);
    JS_SetPropertyUint32(ctx, arr, 0, JS_NewString(ctx, host));
    return arr;
}

// ============================================================================
// dns.resolve4/resolve6 편의 함수
// ============================================================================

static JSValue js_dns_resolve4(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    JSValue rrtype = JS_NewString(ctx, "A");
    JSValue args[2] = { argc > 0 ? argv[0] : JS_UNDEFINED, rrtype };
    JSValue result = js_dns_resolve(ctx, this_val, 2, args);
    JS_FreeValue(ctx, rrtype);
    return result;
}

static JSValue js_dns_resolve6(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    JSValue rrtype = JS_NewString(ctx, "AAAA");
    JSValue args[2] = { argc > 0 ? argv[0] : JS_UNDEFINED, rrtype };
    JSValue result = js_dns_resolve(ctx, this_val, 2, args);
    JS_FreeValue(ctx, rrtype);
    return result;
}

// ============================================================================
// dns.getServers / setServers
// ============================================================================

static std::vector<std::string> g_dnsServers = { "8.8.8.8", "8.8.4.4" };

static JSValue js_dns_getServers(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    (void)this_val; (void)argc; (void)argv;

    JSValue arr = JS_NewArray(ctx);
    for (size_t i = 0; i < g_dnsServers.size(); i++) {
        JS_SetPropertyUint32(ctx, arr, i, JS_NewString(ctx, g_dnsServers[i].c_str()));
    }
    return arr;
}

static JSValue js_dns_setServers(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    (void)this_val;
    JSValue isArr = JS_GetPropertyStr(ctx, argv[0], "length");
    bool hasLength = !JS_IsUndefined(isArr);
    JS_FreeValue(ctx, isArr);

    if (argc < 1 || !hasLength) {
        return JS_ThrowTypeError(ctx, "setServers requires an array");
    }

    g_dnsServers.clear();

    JSValue lenVal = JS_GetPropertyStr(ctx, argv[0], "length");
    int32_t len;
    JS_ToInt32(ctx, &len, lenVal);
    JS_FreeValue(ctx, lenVal);

    for (int32_t i = 0; i < len; i++) {
        JSValue item = JS_GetPropertyUint32(ctx, argv[0], i);
        const char* server = JS_ToCString(ctx, item);
        if (server) {
            g_dnsServers.push_back(server);
            JS_FreeCString(ctx, server);
        }
        JS_FreeValue(ctx, item);
    }

    return JS_UNDEFINED;
}

// ============================================================================
// 모듈 생성
// ============================================================================

JSValue createDnsModule(JSContext* ctx) {
    JSValue dns = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, dns, "lookup",
        JS_NewCFunction(ctx, js_dns_lookup, "lookup", 2));
    JS_SetPropertyStr(ctx, dns, "resolve",
        JS_NewCFunction(ctx, js_dns_resolve, "resolve", 2));
    JS_SetPropertyStr(ctx, dns, "resolve4",
        JS_NewCFunction(ctx, js_dns_resolve4, "resolve4", 1));
    JS_SetPropertyStr(ctx, dns, "resolve6",
        JS_NewCFunction(ctx, js_dns_resolve6, "resolve6", 1));
    JS_SetPropertyStr(ctx, dns, "reverse",
        JS_NewCFunction(ctx, js_dns_reverse, "reverse", 1));
    JS_SetPropertyStr(ctx, dns, "getServers",
        JS_NewCFunction(ctx, js_dns_getServers, "getServers", 0));
    JS_SetPropertyStr(ctx, dns, "setServers",
        JS_NewCFunction(ctx, js_dns_setServers, "setServers", 1));

    return dns;
}

} // namespace KimNode
