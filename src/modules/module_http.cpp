/**
 * kim-node http Module
 * HTTP 서버 및 클라이언트
 */
extern "C" {
    #include "quickjs.h"
}

#include "event/loop.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <sstream>
#include <map>
#include <vector>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <fcntl.h>
#include <errno.h>

namespace KimNode {

extern EventLoop* g_eventLoop;

// HTTP 서버 정보
struct HttpServerInfo {
    int fd;
    JSValue requestCallback;
    JSContext* ctx;
};

// HTTP 클라이언트 정보
struct HttpClientInfo {
    int fd;
    JSValue responseCallback;
    JSContext* ctx;
    std::string responseBuffer;
    bool headersParsed;
};

static std::map<int, HttpServerInfo> g_httpServers;
static std::map<int, HttpClientInfo> g_httpClients;

// 소켓을 논블로킹으로 설정
static void setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

// HTTP 요청 파싱
static bool parseHttpRequest(const std::string& raw,
                              std::string& method,
                              std::string& url,
                              std::map<std::string, std::string>& headers,
                              std::string& body) {
    std::istringstream stream(raw);
    std::string line;

    // 요청 라인
    if (!std::getline(stream, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();

    std::istringstream reqLine(line);
    std::string version;
    reqLine >> method >> url >> version;

    // 헤더
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) break;

        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string key = line.substr(0, colon);
            std::string value = line.substr(colon + 1);
            // 앞뒤 공백 제거
            while (!value.empty() && value[0] == ' ') value.erase(0, 1);
            headers[key] = value;
        }
    }

    // 바디
    std::ostringstream bodyStream;
    bodyStream << stream.rdbuf();
    body = bodyStream.str();

    return true;
}

// Response.writeHead(statusCode, headers)
static JSValue js_response_writeHead(JSContext* ctx,
                                      JSValueConst this_val,
                                      int argc, JSValueConst* argv) {
    if (argc < 1) return JS_UNDEFINED;

    int32_t statusCode;
    JS_ToInt32(ctx, &statusCode, argv[0]);

    // 상태 메시지
    const char* statusMsg = "OK";
    if (statusCode == 201) statusMsg = "Created";
    else if (statusCode == 204) statusMsg = "No Content";
    else if (statusCode == 301) statusMsg = "Moved Permanently";
    else if (statusCode == 302) statusMsg = "Found";
    else if (statusCode == 304) statusMsg = "Not Modified";
    else if (statusCode == 400) statusMsg = "Bad Request";
    else if (statusCode == 401) statusMsg = "Unauthorized";
    else if (statusCode == 403) statusMsg = "Forbidden";
    else if (statusCode == 404) statusMsg = "Not Found";
    else if (statusCode == 500) statusMsg = "Internal Server Error";

    std::string response = "HTTP/1.1 " + std::to_string(statusCode) + " " + statusMsg + "\r\n";

    // 헤더 추가
    if (argc >= 2 && JS_IsObject(argv[1])) {
        JSPropertyEnum* props;
        uint32_t len;
        if (JS_GetOwnPropertyNames(ctx, &props, &len, argv[1], JS_GPN_STRING_MASK) == 0) {
            for (uint32_t i = 0; i < len; i++) {
                JSValue key = JS_AtomToString(ctx, props[i].atom);
                JSValue val = JS_GetProperty(ctx, argv[1], props[i].atom);

                const char* keyStr = JS_ToCString(ctx, key);
                const char* valStr = JS_ToCString(ctx, val);

                if (keyStr && valStr) {
                    response += std::string(keyStr) + ": " + valStr + "\r\n";
                }

                if (keyStr) JS_FreeCString(ctx, keyStr);
                if (valStr) JS_FreeCString(ctx, valStr);
                JS_FreeValue(ctx, key);
                JS_FreeValue(ctx, val);
                JS_FreeAtom(ctx, props[i].atom);
            }
            js_free(ctx, props);
        }
    }

    // _headers에 저장
    JS_SetPropertyStr(ctx, this_val, "_headers", JS_NewString(ctx, response.c_str()));
    JS_SetPropertyStr(ctx, this_val, "_statusCode", JS_NewInt32(ctx, statusCode));

    return JS_UNDEFINED;
}

// Response.write(data)
static JSValue js_response_write(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;

    // 기존 body 가져오기
    JSValue bodyVal = JS_GetPropertyStr(ctx, this_val, "_body");
    const char* existingBody = "";
    if (JS_IsString(bodyVal)) {
        existingBody = JS_ToCString(ctx, bodyVal);
    }

    const char* newData = JS_ToCString(ctx, argv[0]);
    std::string combined = std::string(existingBody ? existingBody : "") + (newData ? newData : "");

    if (existingBody && JS_IsString(bodyVal)) JS_FreeCString(ctx, existingBody);
    if (newData) JS_FreeCString(ctx, newData);
    JS_FreeValue(ctx, bodyVal);

    JS_SetPropertyStr(ctx, this_val, "_body", JS_NewString(ctx, combined.c_str()));

    return JS_TRUE;
}

// Response.end(data)
static JSValue js_response_end(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    JSValue fdVal = JS_GetPropertyStr(ctx, this_val, "_fd");
    int32_t fd;
    JS_ToInt32(ctx, &fd, fdVal);
    JS_FreeValue(ctx, fdVal);

    // 추가 데이터
    if (argc >= 1) {
        js_response_write(ctx, this_val, argc, argv);
    }

    // 헤더 가져오기
    JSValue headersVal = JS_GetPropertyStr(ctx, this_val, "_headers");
    std::string headers;
    if (JS_IsString(headersVal)) {
        const char* h = JS_ToCString(ctx, headersVal);
        if (h) {
            headers = h;
            JS_FreeCString(ctx, h);
        }
    } else {
        headers = "HTTP/1.1 200 OK\r\n";
    }
    JS_FreeValue(ctx, headersVal);

    // 바디 가져오기
    JSValue bodyVal = JS_GetPropertyStr(ctx, this_val, "_body");
    std::string body;
    if (JS_IsString(bodyVal)) {
        const char* b = JS_ToCString(ctx, bodyVal);
        if (b) {
            body = b;
            JS_FreeCString(ctx, b);
        }
    }
    JS_FreeValue(ctx, bodyVal);

    // Content-Length 추가
    headers += "Content-Length: " + std::to_string(body.length()) + "\r\n";
    headers += "Connection: close\r\n";
    headers += "\r\n";

    std::string response = headers + body;
    write(fd, response.c_str(), response.length());
    close(fd);

    return JS_UNDEFINED;
}

// Response.setHeader(name, value)
static JSValue js_response_setHeader(JSContext* ctx,
                                      JSValueConst this_val,
                                      int argc, JSValueConst* argv) {
    // 간단한 구현 - writeHead에서 처리
    return JS_UNDEFINED;
}

// Request 객체 생성
static JSValue createRequestObject(JSContext* ctx,
                                    const std::string& method,
                                    const std::string& url,
                                    const std::map<std::string, std::string>& headers,
                                    const std::string& body) {
    JSValue req = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, req, "method", JS_NewString(ctx, method.c_str()));
    JS_SetPropertyStr(ctx, req, "url", JS_NewString(ctx, url.c_str()));

    // headers 객체
    JSValue headersObj = JS_NewObject(ctx);
    for (const auto& pair : headers) {
        JS_SetPropertyStr(ctx, headersObj, pair.first.c_str(),
            JS_NewString(ctx, pair.second.c_str()));
    }
    JS_SetPropertyStr(ctx, req, "headers", headersObj);

    // body
    JS_SetPropertyStr(ctx, req, "body", JS_NewString(ctx, body.c_str()));

    return req;
}

// Response 객체 생성
static JSValue createResponseObject(JSContext* ctx, int fd) {
    JSValue res = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, res, "_fd", JS_NewInt32(ctx, fd));
    JS_SetPropertyStr(ctx, res, "_headers", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, res, "_body", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, res, "_statusCode", JS_NewInt32(ctx, 200));

    JS_SetPropertyStr(ctx, res, "writeHead",
        JS_NewCFunction(ctx, js_response_writeHead, "writeHead", 2));
    JS_SetPropertyStr(ctx, res, "write",
        JS_NewCFunction(ctx, js_response_write, "write", 1));
    JS_SetPropertyStr(ctx, res, "end",
        JS_NewCFunction(ctx, js_response_end, "end", 1));
    JS_SetPropertyStr(ctx, res, "setHeader",
        JS_NewCFunction(ctx, js_response_setHeader, "setHeader", 2));

    return res;
}

// Server.listen(port, callback)
static JSValue js_http_server_listen(JSContext* ctx,
                                      JSValueConst this_val,
                                      int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "port is required");
    }

    int32_t port;
    JS_ToInt32(ctx, &port, argv[0]);

    JSValue fdVal = JS_GetPropertyStr(ctx, this_val, "_fd");
    int32_t fd;
    JS_ToInt32(ctx, &fd, fdVal);
    JS_FreeValue(ctx, fdVal);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = INADDR_ANY;

    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        return JS_ThrowTypeError(ctx, "bind failed: %s", strerror(errno));
    }

    if (listen(fd, 128) < 0) {
        return JS_ThrowTypeError(ctx, "listen failed: %s", strerror(errno));
    }

    // 콜백 호출
    if (argc >= 2 && JS_IsFunction(ctx, argv[1])) {
        JSValue result = JS_Call(ctx, argv[1], JS_UNDEFINED, 0, nullptr);
        JS_FreeValue(ctx, result);
    }

    return this_val;
}

// Server.close()
static JSValue js_http_server_close(JSContext* ctx,
                                     JSValueConst this_val,
                                     int argc, JSValueConst* argv) {
    JSValue fdVal = JS_GetPropertyStr(ctx, this_val, "_fd");
    int32_t fd;
    JS_ToInt32(ctx, &fd, fdVal);
    JS_FreeValue(ctx, fdVal);

    // 콜백 정리
    auto it = g_httpServers.find(fd);
    if (it != g_httpServers.end()) {
        if (!JS_IsUndefined(it->second.requestCallback)) {
            JS_FreeValue(it->second.ctx, it->second.requestCallback);
        }
        g_httpServers.erase(it);
    }

    close(fd);

    return JS_UNDEFINED;
}

// HTTP 서버 정리 (종료 시 호출)
// HTTP 서버 활성화 여부 확인 (event loop에서 사용)
bool hasActiveHttpServers() {
    return !g_httpServers.empty();
}

void cleanupHttpServers() {
    for (auto& pair : g_httpServers) {
        if (!JS_IsUndefined(pair.second.requestCallback)) {
            JS_FreeValue(pair.second.ctx, pair.second.requestCallback);
        }
        close(pair.second.fd);
    }
    g_httpServers.clear();
}

// http.createServer(requestListener)
static JSValue js_http_createServer(JSContext* ctx,
                                     JSValueConst this_val,
                                     int argc, JSValueConst* argv) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return JS_ThrowTypeError(ctx, "socket creation failed");
    }

    setNonBlocking(fd);

    // 서버 객체 생성
    JSValue server = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, server, "_fd", JS_NewInt32(ctx, fd));
    JS_SetPropertyStr(ctx, server, "listen",
        JS_NewCFunction(ctx, js_http_server_listen, "listen", 2));
    JS_SetPropertyStr(ctx, server, "close",
        JS_NewCFunction(ctx, js_http_server_close, "close", 0));

    // 서버 정보 저장
    HttpServerInfo info;
    info.fd = fd;
    info.ctx = ctx;
    info.requestCallback = JS_UNDEFINED;

    if (argc >= 1 && JS_IsFunction(ctx, argv[0])) {
        info.requestCallback = JS_DupValue(ctx, argv[0]);
    }

    g_httpServers[fd] = info;

    return server;
}

// HTTP 서버 폴링
void pollHttpServers() {
    for (auto& pair : g_httpServers) {
        HttpServerInfo& info = pair.second;

        struct sockaddr_in clientAddr;
        socklen_t addrLen = sizeof(clientAddr);

        int clientFd = accept(info.fd, (struct sockaddr*)&clientAddr, &addrLen);
        if (clientFd >= 0) {
            // 요청 읽기 (간단한 블로킹 읽기)
            char buf[8192];
            ssize_t n = read(clientFd, buf, sizeof(buf) - 1);

            if (n > 0) {
                buf[n] = '\0';

                std::string method, url, body;
                std::map<std::string, std::string> headers;

                if (parseHttpRequest(buf, method, url, headers, body)) {
                    JSValue req = createRequestObject(info.ctx, method, url, headers, body);
                    JSValue res = createResponseObject(info.ctx, clientFd);

                    if (!JS_IsUndefined(info.requestCallback)) {
                        JSValue args[2] = { req, res };
                        JSValue result = JS_Call(info.ctx, info.requestCallback, JS_UNDEFINED, 2, args);
                        JS_FreeValue(info.ctx, result);
                    }

                    JS_FreeValue(info.ctx, req);
                    JS_FreeValue(info.ctx, res);
                }
            } else {
                close(clientFd);
            }
        }
    }
}

// 클라이언트 응답 객체 생성
static JSValue createClientResponse(JSContext* ctx, int statusCode,
                                     const std::map<std::string, std::string>& headers,
                                     const std::string& body) {
    JSValue res = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, res, "statusCode", JS_NewInt32(ctx, statusCode));

    JSValue headersObj = JS_NewObject(ctx);
    for (const auto& pair : headers) {
        JS_SetPropertyStr(ctx, headersObj, pair.first.c_str(),
            JS_NewString(ctx, pair.second.c_str()));
    }
    JS_SetPropertyStr(ctx, res, "headers", headersObj);

    // on('data'), on('end') 시뮬레이션을 위한 콜백 저장
    JS_SetPropertyStr(ctx, res, "_body", JS_NewString(ctx, body.c_str()));
    JS_SetPropertyStr(ctx, res, "_dataCallbacks", JS_NewArray(ctx));
    JS_SetPropertyStr(ctx, res, "_endCallbacks", JS_NewArray(ctx));

    return res;
}

// 클라이언트 응답 on 메서드
static JSValue js_client_response_on(JSContext* ctx,
                                      JSValueConst this_val,
                                      int argc, JSValueConst* argv) {
    if (argc < 2) return JS_UNDEFINED;

    const char* event = JS_ToCString(ctx, argv[0]);
    if (!event) return JS_UNDEFINED;

    if (strcmp(event, "data") == 0) {
        JSValue callbacks = JS_GetPropertyStr(ctx, this_val, "_dataCallbacks");
        uint32_t len;
        JSValue lenVal = JS_GetPropertyStr(ctx, callbacks, "length");
        JS_ToUint32(ctx, &len, lenVal);
        JS_FreeValue(ctx, lenVal);
        JS_SetPropertyUint32(ctx, callbacks, len, JS_DupValue(ctx, argv[1]));
        JS_FreeValue(ctx, callbacks);
    } else if (strcmp(event, "end") == 0) {
        JSValue callbacks = JS_GetPropertyStr(ctx, this_val, "_endCallbacks");
        uint32_t len;
        JSValue lenVal = JS_GetPropertyStr(ctx, callbacks, "length");
        JS_ToUint32(ctx, &len, lenVal);
        JS_FreeValue(ctx, lenVal);
        JS_SetPropertyUint32(ctx, callbacks, len, JS_DupValue(ctx, argv[1]));
        JS_FreeValue(ctx, callbacks);
    }

    JS_FreeCString(ctx, event);
    return this_val;
}

// HTTP 응답 파싱
static bool parseHttpResponse(const std::string& raw, int& statusCode,
                               std::map<std::string, std::string>& headers,
                               std::string& body) {
    size_t headerEnd = raw.find("\r\n\r\n");
    if (headerEnd == std::string::npos) return false;

    std::string headerPart = raw.substr(0, headerEnd);
    body = raw.substr(headerEnd + 4);

    std::istringstream stream(headerPart);
    std::string line;

    // 상태 라인
    if (!std::getline(stream, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();

    // HTTP/1.1 200 OK
    size_t space1 = line.find(' ');
    if (space1 == std::string::npos) return false;
    size_t space2 = line.find(' ', space1 + 1);

    std::string statusStr = line.substr(space1 + 1,
        space2 != std::string::npos ? space2 - space1 - 1 : std::string::npos);
    statusCode = std::stoi(statusStr);

    // 헤더
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) break;

        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string key = line.substr(0, colon);
            std::string value = line.substr(colon + 1);
            while (!value.empty() && value[0] == ' ') value.erase(0, 1);
            headers[key] = value;
        }
    }

    return true;
}

// http.request(options, callback)
static JSValue js_http_request(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "options required");
    }

    // 옵션 파싱
    std::string hostname = "localhost";
    int port = 80;
    std::string path = "/";
    std::string method = "GET";

    if (JS_IsObject(argv[0])) {
        JSValue hostnameVal = JS_GetPropertyStr(ctx, argv[0], "hostname");
        if (JS_IsString(hostnameVal)) {
            const char* h = JS_ToCString(ctx, hostnameVal);
            if (h) { hostname = h; JS_FreeCString(ctx, h); }
        }
        JS_FreeValue(ctx, hostnameVal);

        // host도 체크 (hostname 대안)
        JSValue hostVal = JS_GetPropertyStr(ctx, argv[0], "host");
        if (JS_IsString(hostVal)) {
            const char* h = JS_ToCString(ctx, hostVal);
            if (h) { hostname = h; JS_FreeCString(ctx, h); }
        }
        JS_FreeValue(ctx, hostVal);

        JSValue portVal = JS_GetPropertyStr(ctx, argv[0], "port");
        if (JS_IsNumber(portVal)) {
            int32_t p;
            JS_ToInt32(ctx, &p, portVal);
            port = p;
        }
        JS_FreeValue(ctx, portVal);

        JSValue pathVal = JS_GetPropertyStr(ctx, argv[0], "path");
        if (JS_IsString(pathVal)) {
            const char* p = JS_ToCString(ctx, pathVal);
            if (p) { path = p; JS_FreeCString(ctx, p); }
        }
        JS_FreeValue(ctx, pathVal);

        JSValue methodVal = JS_GetPropertyStr(ctx, argv[0], "method");
        if (JS_IsString(methodVal)) {
            const char* m = JS_ToCString(ctx, methodVal);
            if (m) { method = m; JS_FreeCString(ctx, m); }
        }
        JS_FreeValue(ctx, methodVal);
    }

    // 소켓 생성
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return JS_ThrowTypeError(ctx, "socket creation failed");
    }

    // DNS 조회
    struct hostent* host = gethostbyname(hostname.c_str());
    if (!host) {
        close(fd);
        return JS_ThrowTypeError(ctx, "DNS lookup failed");
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    memcpy(&addr.sin_addr, host->h_addr, host->h_length);

    // 연결 (동기)
    if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        close(fd);
        return JS_ThrowTypeError(ctx, "connect failed: %s", strerror(errno));
    }

    // HTTP 요청 전송
    std::string request = method + " " + path + " HTTP/1.1\r\n";
    request += "Host: " + hostname + "\r\n";
    request += "Connection: close\r\n";
    request += "\r\n";

    ssize_t sent = write(fd, request.c_str(), request.length());
    if (sent < 0) {
        close(fd);
        return JS_ThrowTypeError(ctx, "write failed");
    }

    // 응답 읽기 (동기)
    std::string responseData;
    char buf[4096];
    ssize_t n;
    while ((n = read(fd, buf, sizeof(buf))) > 0) {
        responseData.append(buf, n);
    }
    close(fd);

    // 응답 파싱
    int statusCode = 200;
    std::map<std::string, std::string> headers;
    std::string body;
    parseHttpResponse(responseData, statusCode, headers, body);

    // 응답 객체 생성
    JSValue res = createClientResponse(ctx, statusCode, headers, body);
    JS_SetPropertyStr(ctx, res, "on",
        JS_NewCFunction(ctx, js_client_response_on, "on", 2));

    // 콜백 호출
    if (argc >= 2 && JS_IsFunction(ctx, argv[1])) {
        JSValue result = JS_Call(ctx, argv[1], JS_UNDEFINED, 1, &res);
        JS_FreeValue(ctx, result);

        // data 이벤트 발생
        JSValue dataCallbacks = JS_GetPropertyStr(ctx, res, "_dataCallbacks");
        uint32_t len;
        JSValue lenVal = JS_GetPropertyStr(ctx, dataCallbacks, "length");
        JS_ToUint32(ctx, &len, lenVal);
        JS_FreeValue(ctx, lenVal);

        JSValue bodyStr = JS_NewString(ctx, body.c_str());
        for (uint32_t i = 0; i < len; i++) {
            JSValue cb = JS_GetPropertyUint32(ctx, dataCallbacks, i);
            JSValue r = JS_Call(ctx, cb, JS_UNDEFINED, 1, &bodyStr);
            JS_FreeValue(ctx, r);
            JS_FreeValue(ctx, cb);
        }
        JS_FreeValue(ctx, bodyStr);
        JS_FreeValue(ctx, dataCallbacks);

        // end 이벤트 발생
        JSValue endCallbacks = JS_GetPropertyStr(ctx, res, "_endCallbacks");
        lenVal = JS_GetPropertyStr(ctx, endCallbacks, "length");
        JS_ToUint32(ctx, &len, lenVal);
        JS_FreeValue(ctx, lenVal);

        for (uint32_t i = 0; i < len; i++) {
            JSValue cb = JS_GetPropertyUint32(ctx, endCallbacks, i);
            JSValue r = JS_Call(ctx, cb, JS_UNDEFINED, 0, nullptr);
            JS_FreeValue(ctx, r);
            JS_FreeValue(ctx, cb);
        }
        JS_FreeValue(ctx, endCallbacks);
    }

    JS_FreeValue(ctx, res);

    // 요청 객체 반환 (end 메서드 필요)
    JSValue req = JS_NewObject(ctx);
    return req;
}

// http.get(url, callback) 또는 http.get(options, callback)
static JSValue js_http_get(JSContext* ctx,
                            JSValueConst this_val,
                            int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "url or options required");
    }

    // URL 문자열을 옵션으로 변환
    JSValue options = argv[0];
    bool freeOptions = false;

    if (JS_IsString(argv[0])) {
        const char* url = JS_ToCString(ctx, argv[0]);
        if (!url) return JS_ThrowTypeError(ctx, "invalid url");

        std::string urlStr(url);
        JS_FreeCString(ctx, url);

        options = JS_NewObject(ctx);
        freeOptions = true;

        // 간단한 URL 파싱 (http://host:port/path)
        std::string hostname = "localhost";
        int port = 80;
        std::string path = "/";

        size_t protoEnd = urlStr.find("://");
        if (protoEnd != std::string::npos) {
            urlStr = urlStr.substr(protoEnd + 3);
        }

        size_t pathStart = urlStr.find('/');
        if (pathStart != std::string::npos) {
            path = urlStr.substr(pathStart);
            urlStr = urlStr.substr(0, pathStart);
        }

        size_t portStart = urlStr.find(':');
        if (portStart != std::string::npos) {
            port = std::stoi(urlStr.substr(portStart + 1));
            hostname = urlStr.substr(0, portStart);
        } else {
            hostname = urlStr;
        }

        JS_SetPropertyStr(ctx, options, "hostname", JS_NewString(ctx, hostname.c_str()));
        JS_SetPropertyStr(ctx, options, "port", JS_NewInt32(ctx, port));
        JS_SetPropertyStr(ctx, options, "path", JS_NewString(ctx, path.c_str()));
        JS_SetPropertyStr(ctx, options, "method", JS_NewString(ctx, "GET"));
    }

    JSValue newArgv[2] = { options, argc >= 2 ? argv[1] : JS_UNDEFINED };
    JSValue result = js_http_request(ctx, this_val, 2, newArgv);

    if (freeOptions) {
        JS_FreeValue(ctx, options);
    }

    return result;
}

// http 모듈 생성
JSValue createHttpModule(JSContext* ctx) {
    JSValue http = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, http, "createServer",
        JS_NewCFunction(ctx, js_http_createServer, "createServer", 1));
    JS_SetPropertyStr(ctx, http, "request",
        JS_NewCFunction(ctx, js_http_request, "request", 2));
    JS_SetPropertyStr(ctx, http, "get",
        JS_NewCFunction(ctx, js_http_get, "get", 2));

    return http;
}

} // namespace KimNode

