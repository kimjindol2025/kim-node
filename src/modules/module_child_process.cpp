/**
 * kim-node child_process Module
 * 외부 프로세스 실행
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>

namespace KimNode {

// ChildProcess 정보
struct ChildProcessInfo {
    pid_t pid;
    int stdinFd;
    int stdoutFd;
    int stderrFd;
    JSContext* ctx;
    JSValue dataCallback;
    JSValue closeCallback;
    JSValue errorCallback;
};

static std::vector<ChildProcessInfo> g_childProcesses;

// 파이프를 논블로킹으로 설정
static void setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

// on 메서드 (간단 버전)
static JSValue js_child_on(JSContext* ctx,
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

    JS_SetPropertyStr(ctx, events, event, JS_DupValue(ctx, argv[1]));

    JS_FreeValue(ctx, events);
    JS_FreeCString(ctx, event);

    return this_val;
}

// child.kill(signal?)
static JSValue js_child_kill(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    JSValue pidVal = JS_GetPropertyStr(ctx, this_val, "pid");
    int32_t pid;
    JS_ToInt32(ctx, &pid, pidVal);
    JS_FreeValue(ctx, pidVal);

    int sig = SIGTERM;
    if (argc >= 1) {
        if (JS_IsNumber(argv[0])) {
            int32_t s;
            JS_ToInt32(ctx, &s, argv[0]);
            sig = s;
        } else if (JS_IsString(argv[0])) {
            const char* sigName = JS_ToCString(ctx, argv[0]);
            if (sigName) {
                if (strcmp(sigName, "SIGKILL") == 0) sig = SIGKILL;
                else if (strcmp(sigName, "SIGINT") == 0) sig = SIGINT;
                else if (strcmp(sigName, "SIGHUP") == 0) sig = SIGHUP;
                JS_FreeCString(ctx, sigName);
            }
        }
    }

    return JS_NewBool(ctx, kill(pid, sig) == 0);
}

// stdin.write(data)
static JSValue js_stdin_write(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;

    JSValue fdVal = JS_GetPropertyStr(ctx, this_val, "_fd");
    int32_t fd;
    JS_ToInt32(ctx, &fd, fdVal);
    JS_FreeValue(ctx, fdVal);

    size_t len;
    const char* data = JS_ToCStringLen(ctx, &len, argv[0]);
    if (!data) return JS_FALSE;

    ssize_t written = write(fd, data, len);
    JS_FreeCString(ctx, data);

    return JS_NewBool(ctx, written > 0);
}

// stdin.end()
static JSValue js_stdin_end(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    JSValue fdVal = JS_GetPropertyStr(ctx, this_val, "_fd");
    int32_t fd;
    JS_ToInt32(ctx, &fd, fdVal);
    JS_FreeValue(ctx, fdVal);

    close(fd);
    return JS_UNDEFINED;
}

// ChildProcess 객체 생성
static JSValue createChildProcess(JSContext* ctx, pid_t pid,
                                   int stdinFd, int stdoutFd, int stderrFd) {
    JSValue child = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, child, "pid", JS_NewInt32(ctx, pid));
    JS_SetPropertyStr(ctx, child, "_events", JS_NewObject(ctx));
    JS_SetPropertyStr(ctx, child, "killed", JS_FALSE);

    // stdin 객체
    JSValue stdinObj = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, stdinObj, "_fd", JS_NewInt32(ctx, stdinFd));
    JS_SetPropertyStr(ctx, stdinObj, "write",
        JS_NewCFunction(ctx, js_stdin_write, "write", 1));
    JS_SetPropertyStr(ctx, stdinObj, "end",
        JS_NewCFunction(ctx, js_stdin_end, "end", 0));
    JS_SetPropertyStr(ctx, child, "stdin", stdinObj);

    // stdout 객체 (간단)
    JSValue stdoutObj = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, stdoutObj, "_fd", JS_NewInt32(ctx, stdoutFd));
    JS_SetPropertyStr(ctx, stdoutObj, "_events", JS_NewObject(ctx));
    JS_SetPropertyStr(ctx, stdoutObj, "on",
        JS_NewCFunction(ctx, js_child_on, "on", 2));
    JS_SetPropertyStr(ctx, child, "stdout", stdoutObj);

    // stderr 객체 (간단)
    JSValue stderrObj = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, stderrObj, "_fd", JS_NewInt32(ctx, stderrFd));
    JS_SetPropertyStr(ctx, stderrObj, "_events", JS_NewObject(ctx));
    JS_SetPropertyStr(ctx, stderrObj, "on",
        JS_NewCFunction(ctx, js_child_on, "on", 2));
    JS_SetPropertyStr(ctx, child, "stderr", stderrObj);

    // 메서드
    JS_SetPropertyStr(ctx, child, "on",
        JS_NewCFunction(ctx, js_child_on, "on", 2));
    JS_SetPropertyStr(ctx, child, "kill",
        JS_NewCFunction(ctx, js_child_kill, "kill", 1));

    return child;
}

// spawn(command, args?, options?)
static JSValue js_spawn(JSContext* ctx,
                         JSValueConst this_val,
                         int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "command required");
    }

    const char* command = JS_ToCString(ctx, argv[0]);
    if (!command) return JS_EXCEPTION;

    // 인자 파싱
    std::vector<char*> args;
    args.push_back(strdup(command));

    if (argc >= 2 && JS_IsArray(argv[1])) {
        uint32_t len;
        JSValue lenVal = JS_GetPropertyStr(ctx, argv[1], "length");
        JS_ToUint32(ctx, &len, lenVal);
        JS_FreeValue(ctx, lenVal);

        for (uint32_t i = 0; i < len; i++) {
            JSValue arg = JS_GetPropertyUint32(ctx, argv[1], i);
            const char* argStr = JS_ToCString(ctx, arg);
            if (argStr) {
                args.push_back(strdup(argStr));
                JS_FreeCString(ctx, argStr);
            }
            JS_FreeValue(ctx, arg);
        }
    }
    args.push_back(nullptr);

    // 파이프 생성
    int stdinPipe[2], stdoutPipe[2], stderrPipe[2];
    if (pipe(stdinPipe) < 0 || pipe(stdoutPipe) < 0 || pipe(stderrPipe) < 0) {
        JS_FreeCString(ctx, command);
        for (auto& a : args) if (a) free(a);
        return JS_ThrowTypeError(ctx, "pipe failed");
    }

    pid_t pid = fork();
    if (pid < 0) {
        JS_FreeCString(ctx, command);
        for (auto& a : args) if (a) free(a);
        return JS_ThrowTypeError(ctx, "fork failed");
    }

    if (pid == 0) {
        // 자식 프로세스
        close(stdinPipe[1]);
        close(stdoutPipe[0]);
        close(stderrPipe[0]);

        dup2(stdinPipe[0], STDIN_FILENO);
        dup2(stdoutPipe[1], STDOUT_FILENO);
        dup2(stderrPipe[1], STDERR_FILENO);

        close(stdinPipe[0]);
        close(stdoutPipe[1]);
        close(stderrPipe[1]);

        execvp(command, args.data());
        _exit(127);
    }

    // 부모 프로세스
    close(stdinPipe[0]);
    close(stdoutPipe[1]);
    close(stderrPipe[1]);

    setNonBlocking(stdoutPipe[0]);
    setNonBlocking(stderrPipe[0]);

    JS_FreeCString(ctx, command);
    for (auto& a : args) if (a) free(a);

    return createChildProcess(ctx, pid, stdinPipe[1], stdoutPipe[0], stderrPipe[0]);
}

// exec(command, options?, callback?)
static JSValue js_exec(JSContext* ctx,
                        JSValueConst this_val,
                        int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "command required");
    }

    const char* command = JS_ToCString(ctx, argv[0]);
    if (!command) return JS_EXCEPTION;

    // 콜백 찾기
    JSValue callback = JS_UNDEFINED;
    if (argc >= 2 && JS_IsFunction(ctx, argv[1])) {
        callback = argv[1];
    } else if (argc >= 3 && JS_IsFunction(ctx, argv[2])) {
        callback = argv[2];
    }

    // popen으로 실행 (동기)
    FILE* fp = popen(command, "r");
    JS_FreeCString(ctx, command);

    if (!fp) {
        if (JS_IsFunction(ctx, callback)) {
            JSValue errArgs[3] = {
                JS_NewString(ctx, "popen failed"),
                JS_NewString(ctx, ""),
                JS_NewString(ctx, "")
            };
            JS_Call(ctx, callback, JS_UNDEFINED, 3, errArgs);
            for (int i = 0; i < 3; i++) JS_FreeValue(ctx, errArgs[i]);
        }
        return JS_UNDEFINED;
    }

    // 출력 읽기
    std::string output;
    char buf[4096];
    while (fgets(buf, sizeof(buf), fp)) {
        output += buf;
    }

    int status = pclose(fp);

    if (JS_IsFunction(ctx, callback)) {
        JSValue args[3];
        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            args[0] = JS_NULL;
        } else {
            args[0] = JS_NewString(ctx, "Command failed");
        }
        args[1] = JS_NewString(ctx, output.c_str());
        args[2] = JS_NewString(ctx, "");  // stderr

        JS_Call(ctx, callback, JS_UNDEFINED, 3, args);
        for (int i = 0; i < 3; i++) JS_FreeValue(ctx, args[i]);
    }

    // ChildProcess 비슷한 객체 반환
    JSValue child = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, child, "pid", JS_NewInt32(ctx, 0));
    return child;
}

// execSync(command, options?)
static JSValue js_execSync(JSContext* ctx,
                            JSValueConst this_val,
                            int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "command required");
    }

    const char* command = JS_ToCString(ctx, argv[0]);
    if (!command) return JS_EXCEPTION;

    FILE* fp = popen(command, "r");
    JS_FreeCString(ctx, command);

    if (!fp) {
        return JS_ThrowTypeError(ctx, "popen failed");
    }

    std::string output;
    char buf[4096];
    while (fgets(buf, sizeof(buf), fp)) {
        output += buf;
    }

    int status = pclose(fp);
    if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
        return JS_ThrowTypeError(ctx, "Command failed with code %d", WEXITSTATUS(status));
    }

    return JS_NewString(ctx, output.c_str());
}

// spawnSync(command, args?, options?)
static JSValue js_spawnSync(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "command required");
    }

    const char* command = JS_ToCString(ctx, argv[0]);
    if (!command) return JS_EXCEPTION;

    // 명령어 조립
    std::string cmd = command;
    JS_FreeCString(ctx, command);

    if (argc >= 2 && JS_IsArray(argv[1])) {
        uint32_t len;
        JSValue lenVal = JS_GetPropertyStr(ctx, argv[1], "length");
        JS_ToUint32(ctx, &len, lenVal);
        JS_FreeValue(ctx, lenVal);

        for (uint32_t i = 0; i < len; i++) {
            JSValue arg = JS_GetPropertyUint32(ctx, argv[1], i);
            const char* argStr = JS_ToCString(ctx, arg);
            if (argStr) {
                cmd += " ";
                cmd += argStr;
                JS_FreeCString(ctx, argStr);
            }
            JS_FreeValue(ctx, arg);
        }
    }

    FILE* fp = popen(cmd.c_str(), "r");
    if (!fp) {
        JSValue result = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, result, "status", JS_NewInt32(ctx, -1));
        JS_SetPropertyStr(ctx, result, "error", JS_NewString(ctx, "popen failed"));
        return result;
    }

    std::string output;
    char buf[4096];
    while (fgets(buf, sizeof(buf), fp)) {
        output += buf;
    }

    int status = pclose(fp);
    int exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : -1;

    JSValue result = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, result, "status", JS_NewInt32(ctx, exitCode));
    JS_SetPropertyStr(ctx, result, "stdout", JS_NewString(ctx, output.c_str()));
    JS_SetPropertyStr(ctx, result, "stderr", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, result, "signal", JS_NULL);

    return result;
}

// child_process 모듈 생성
JSValue createChildProcessModule(JSContext* ctx) {
    JSValue cp = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, cp, "spawn",
        JS_NewCFunction(ctx, js_spawn, "spawn", 3));
    JS_SetPropertyStr(ctx, cp, "exec",
        JS_NewCFunction(ctx, js_exec, "exec", 3));
    JS_SetPropertyStr(ctx, cp, "execSync",
        JS_NewCFunction(ctx, js_execSync, "execSync", 2));
    JS_SetPropertyStr(ctx, cp, "spawnSync",
        JS_NewCFunction(ctx, js_spawnSync, "spawnSync", 3));

    return cp;
}

} // namespace KimNode
