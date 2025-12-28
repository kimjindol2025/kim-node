/**
 * kim-node net Module
 * TCP 서버 및 소켓
 */
extern "C" {
    #include "quickjs.h"
}

#include "event/loop.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>
#include <vector>
#include <map>

namespace KimNode {

extern EventLoop* g_eventLoop;

// 소켓을 논블로킹으로 설정
static void setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

// 서버 정보 저장
struct ServerInfo {
    int fd;
    JSValue connectionCallback;
    JSContext* ctx;
};

// 클라이언트 소켓 정보
struct SocketInfo {
    int fd;
    JSValue dataCallback;
    JSValue endCallback;
    JSValue errorCallback;
    JSContext* ctx;
    std::string writeBuffer;
    bool writable;
};

static std::map<int, ServerInfo> g_servers;
static std::map<int, SocketInfo> g_sockets;
static int g_nextSocketId = 1;

// Socket.write(data)
static JSValue js_socket_write(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    JSValue fdVal = JS_GetPropertyStr(ctx, this_val, "_fd");
    int32_t fd;
    JS_ToInt32(ctx, &fd, fdVal);
    JS_FreeValue(ctx, fdVal);

    if (argc < 1) return JS_FALSE;

    size_t len;
    const char* data = JS_ToCStringLen(ctx, &len, argv[0]);
    if (!data) return JS_FALSE;

    ssize_t written = write(fd, data, len);
    JS_FreeCString(ctx, data);

    return JS_NewBool(ctx, written > 0);
}

// Socket.end()
static JSValue js_socket_end(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    JSValue fdVal = JS_GetPropertyStr(ctx, this_val, "_fd");
    int32_t fd;
    JS_ToInt32(ctx, &fd, fdVal);
    JS_FreeValue(ctx, fdVal);

    // 선택적 데이터 전송
    if (argc >= 1) {
        size_t len;
        const char* data = JS_ToCStringLen(ctx, &len, argv[0]);
        if (data) {
            write(fd, data, len);
            JS_FreeCString(ctx, data);
        }
    }

    shutdown(fd, SHUT_WR);
    return JS_UNDEFINED;
}

// Socket.destroy()
static JSValue js_socket_destroy(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    JSValue fdVal = JS_GetPropertyStr(ctx, this_val, "_fd");
    int32_t fd;
    JS_ToInt32(ctx, &fd, fdVal);
    JS_FreeValue(ctx, fdVal);

    close(fd);
    g_sockets.erase(fd);

    return JS_UNDEFINED;
}

// Socket.on(event, callback)
static JSValue js_socket_on(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    if (argc < 2) return JS_UNDEFINED;

    JSValue fdVal = JS_GetPropertyStr(ctx, this_val, "_fd");
    int32_t fd;
    JS_ToInt32(ctx, &fd, fdVal);
    JS_FreeValue(ctx, fdVal);

    const char* event = JS_ToCString(ctx, argv[0]);
    if (!event) return JS_UNDEFINED;

    auto it = g_sockets.find(fd);
    if (it != g_sockets.end()) {
        if (strcmp(event, "data") == 0) {
            if (!JS_IsUndefined(it->second.dataCallback)) {
                JS_FreeValue(ctx, it->second.dataCallback);
            }
            it->second.dataCallback = JS_DupValue(ctx, argv[1]);
        } else if (strcmp(event, "end") == 0) {
            if (!JS_IsUndefined(it->second.endCallback)) {
                JS_FreeValue(ctx, it->second.endCallback);
            }
            it->second.endCallback = JS_DupValue(ctx, argv[1]);
        } else if (strcmp(event, "error") == 0) {
            if (!JS_IsUndefined(it->second.errorCallback)) {
                JS_FreeValue(ctx, it->second.errorCallback);
            }
            it->second.errorCallback = JS_DupValue(ctx, argv[1]);
        }
    }

    JS_FreeCString(ctx, event);
    return this_val;
}

// 소켓 객체 생성
static JSValue createSocketObject(JSContext* ctx, int fd) {
    JSValue socket = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, socket, "_fd", JS_NewInt32(ctx, fd));
    JS_SetPropertyStr(ctx, socket, "write",
        JS_NewCFunction(ctx, js_socket_write, "write", 1));
    JS_SetPropertyStr(ctx, socket, "end",
        JS_NewCFunction(ctx, js_socket_end, "end", 1));
    JS_SetPropertyStr(ctx, socket, "destroy",
        JS_NewCFunction(ctx, js_socket_destroy, "destroy", 0));
    JS_SetPropertyStr(ctx, socket, "on",
        JS_NewCFunction(ctx, js_socket_on, "on", 2));

    // 소켓 정보 저장
    SocketInfo info;
    info.fd = fd;
    info.dataCallback = JS_UNDEFINED;
    info.endCallback = JS_UNDEFINED;
    info.errorCallback = JS_UNDEFINED;
    info.ctx = ctx;
    info.writable = true;
    g_sockets[fd] = info;

    return socket;
}

// Server.listen(port, callback)
static JSValue js_server_listen(JSContext* ctx,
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
static JSValue js_server_close(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    JSValue fdVal = JS_GetPropertyStr(ctx, this_val, "_fd");
    int32_t fd;
    JS_ToInt32(ctx, &fd, fdVal);
    JS_FreeValue(ctx, fdVal);

    close(fd);
    g_servers.erase(fd);

    return JS_UNDEFINED;
}

// net.createServer(connectionListener)
static JSValue js_net_createServer(JSContext* ctx,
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
        JS_NewCFunction(ctx, js_server_listen, "listen", 2));
    JS_SetPropertyStr(ctx, server, "close",
        JS_NewCFunction(ctx, js_server_close, "close", 0));

    // 서버 정보 저장
    ServerInfo info;
    info.fd = fd;
    info.ctx = ctx;
    info.connectionCallback = JS_UNDEFINED;

    if (argc >= 1 && JS_IsFunction(ctx, argv[0])) {
        info.connectionCallback = JS_DupValue(ctx, argv[0]);
    }

    g_servers[fd] = info;

    return server;
}

// 서버 폴링 (이벤트 루프에서 호출)
void pollNetServers() {
    for (auto& pair : g_servers) {
        ServerInfo& info = pair.second;

        struct sockaddr_in clientAddr;
        socklen_t addrLen = sizeof(clientAddr);

        int clientFd = accept(info.fd, (struct sockaddr*)&clientAddr, &addrLen);
        if (clientFd >= 0) {
            setNonBlocking(clientFd);

            // 소켓 객체 생성
            JSValue socket = createSocketObject(info.ctx, clientFd);

            // connection 콜백 호출
            if (!JS_IsUndefined(info.connectionCallback)) {
                JSValue args[1] = { socket };
                JSValue result = JS_Call(info.ctx, info.connectionCallback, JS_UNDEFINED, 1, args);
                JS_FreeValue(info.ctx, result);
            }

            JS_FreeValue(info.ctx, socket);
        }
    }
}

// 소켓 폴링 (이벤트 루프에서 호출)
void pollNetSockets() {
    std::vector<int> toRemove;

    for (auto& pair : g_sockets) {
        SocketInfo& info = pair.second;
        char buf[4096];

        ssize_t n = read(info.fd, buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';

            // data 콜백 호출
            if (!JS_IsUndefined(info.dataCallback)) {
                JSValue data = JS_NewStringLen(info.ctx, buf, n);
                JSValue args[1] = { data };
                JSValue result = JS_Call(info.ctx, info.dataCallback, JS_UNDEFINED, 1, args);
                JS_FreeValue(info.ctx, result);
                JS_FreeValue(info.ctx, data);
            }
        } else if (n == 0) {
            // 연결 종료
            if (!JS_IsUndefined(info.endCallback)) {
                JSValue result = JS_Call(info.ctx, info.endCallback, JS_UNDEFINED, 0, nullptr);
                JS_FreeValue(info.ctx, result);
            }
            close(info.fd);
            toRemove.push_back(info.fd);
        }
        // n < 0 && errno == EAGAIN은 정상 (데이터 없음)
    }

    for (int fd : toRemove) {
        auto it = g_sockets.find(fd);
        if (it != g_sockets.end()) {
            if (!JS_IsUndefined(it->second.dataCallback))
                JS_FreeValue(it->second.ctx, it->second.dataCallback);
            if (!JS_IsUndefined(it->second.endCallback))
                JS_FreeValue(it->second.ctx, it->second.endCallback);
            if (!JS_IsUndefined(it->second.errorCallback))
                JS_FreeValue(it->second.ctx, it->second.errorCallback);
            g_sockets.erase(it);
        }
    }
}

// net 모듈 생성
JSValue createNetModule(JSContext* ctx) {
    JSValue net = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, net, "createServer",
        JS_NewCFunction(ctx, js_net_createServer, "createServer", 1));

    return net;
}

} // namespace KimNode
