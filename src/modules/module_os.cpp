/**
 * kim-node os Module
 * 시스템 정보
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include <sys/utsname.h>
#include <sys/sysinfo.h>
#include <pwd.h>
#include <signal.h>

namespace KimNode {

// os.hostname()
static JSValue js_os_hostname(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    char hostname[256];
    if (gethostname(hostname, sizeof(hostname)) == 0) {
        return JS_NewString(ctx, hostname);
    }
    return JS_NewString(ctx, "unknown");
}

// os.type()
static JSValue js_os_type(JSContext* ctx,
                           JSValueConst this_val,
                           int argc, JSValueConst* argv) {
    struct utsname buf;
    if (uname(&buf) == 0) {
        return JS_NewString(ctx, buf.sysname);
    }
    return JS_NewString(ctx, "Linux");
}

// os.platform()
static JSValue js_os_platform(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    return JS_NewString(ctx, "linux");
}

// os.arch()
static JSValue js_os_arch(JSContext* ctx,
                           JSValueConst this_val,
                           int argc, JSValueConst* argv) {
    struct utsname buf;
    if (uname(&buf) == 0) {
        // x86_64 -> x64
        if (strcmp(buf.machine, "x86_64") == 0) {
            return JS_NewString(ctx, "x64");
        }
        return JS_NewString(ctx, buf.machine);
    }
    return JS_NewString(ctx, "x64");
}

// os.release()
static JSValue js_os_release(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    struct utsname buf;
    if (uname(&buf) == 0) {
        return JS_NewString(ctx, buf.release);
    }
    return JS_NewString(ctx, "unknown");
}

// os.homedir()
static JSValue js_os_homedir(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    const char* home = getenv("HOME");
    if (home) {
        return JS_NewString(ctx, home);
    }

    struct passwd* pw = getpwuid(getuid());
    if (pw) {
        return JS_NewString(ctx, pw->pw_dir);
    }

    return JS_NewString(ctx, "/");
}

// os.tmpdir()
static JSValue js_os_tmpdir(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    const char* tmp = getenv("TMPDIR");
    if (tmp) return JS_NewString(ctx, tmp);

    tmp = getenv("TMP");
    if (tmp) return JS_NewString(ctx, tmp);

    tmp = getenv("TEMP");
    if (tmp) return JS_NewString(ctx, tmp);

    return JS_NewString(ctx, "/tmp");
}

// os.cpus()
static JSValue js_os_cpus(JSContext* ctx,
                           JSValueConst this_val,
                           int argc, JSValueConst* argv) {
    long numCpus = sysconf(_SC_NPROCESSORS_ONLN);
    if (numCpus < 1) numCpus = 1;

    JSValue arr = JS_NewArray(ctx);

    for (long i = 0; i < numCpus; i++) {
        JSValue cpu = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, cpu, "model", JS_NewString(ctx, "CPU"));
        JS_SetPropertyStr(ctx, cpu, "speed", JS_NewInt32(ctx, 0));

        JSValue times = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, times, "user", JS_NewInt32(ctx, 0));
        JS_SetPropertyStr(ctx, times, "nice", JS_NewInt32(ctx, 0));
        JS_SetPropertyStr(ctx, times, "sys", JS_NewInt32(ctx, 0));
        JS_SetPropertyStr(ctx, times, "idle", JS_NewInt32(ctx, 0));
        JS_SetPropertyStr(ctx, times, "irq", JS_NewInt32(ctx, 0));
        JS_SetPropertyStr(ctx, cpu, "times", times);

        JS_SetPropertyUint32(ctx, arr, i, cpu);
    }

    return arr;
}

// os.totalmem()
static JSValue js_os_totalmem(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    struct sysinfo info;
    if (sysinfo(&info) == 0) {
        return JS_NewInt64(ctx, (int64_t)info.totalram * info.mem_unit);
    }
    return JS_NewInt64(ctx, 0);
}

// os.freemem()
static JSValue js_os_freemem(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    struct sysinfo info;
    if (sysinfo(&info) == 0) {
        return JS_NewInt64(ctx, (int64_t)info.freeram * info.mem_unit);
    }
    return JS_NewInt64(ctx, 0);
}

// os.uptime()
static JSValue js_os_uptime(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    struct sysinfo info;
    if (sysinfo(&info) == 0) {
        return JS_NewInt64(ctx, info.uptime);
    }
    return JS_NewInt64(ctx, 0);
}

// os.loadavg()
static JSValue js_os_loadavg(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    double loadavg[3];
    if (getloadavg(loadavg, 3) != -1) {
        JSValue arr = JS_NewArray(ctx);
        JS_SetPropertyUint32(ctx, arr, 0, JS_NewFloat64(ctx, loadavg[0]));
        JS_SetPropertyUint32(ctx, arr, 1, JS_NewFloat64(ctx, loadavg[1]));
        JS_SetPropertyUint32(ctx, arr, 2, JS_NewFloat64(ctx, loadavg[2]));
        return arr;
    }

    JSValue arr = JS_NewArray(ctx);
    JS_SetPropertyUint32(ctx, arr, 0, JS_NewFloat64(ctx, 0));
    JS_SetPropertyUint32(ctx, arr, 1, JS_NewFloat64(ctx, 0));
    JS_SetPropertyUint32(ctx, arr, 2, JS_NewFloat64(ctx, 0));
    return arr;
}

// os.userInfo()
static JSValue js_os_userInfo(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    struct passwd* pw = getpwuid(getuid());

    JSValue info = JS_NewObject(ctx);
    if (pw) {
        JS_SetPropertyStr(ctx, info, "uid", JS_NewInt32(ctx, pw->pw_uid));
        JS_SetPropertyStr(ctx, info, "gid", JS_NewInt32(ctx, pw->pw_gid));
        JS_SetPropertyStr(ctx, info, "username", JS_NewString(ctx, pw->pw_name));
        JS_SetPropertyStr(ctx, info, "homedir", JS_NewString(ctx, pw->pw_dir));
        JS_SetPropertyStr(ctx, info, "shell", JS_NewString(ctx, pw->pw_shell));
    }

    return info;
}

// os.networkInterfaces()
static JSValue js_os_networkInterfaces(JSContext* ctx,
                                        JSValueConst this_val,
                                        int argc, JSValueConst* argv) {
    // 간단한 구현
    return JS_NewObject(ctx);
}

// os.EOL
// os.constants - 상수 객체

// os 모듈 생성
JSValue createOsModule(JSContext* ctx) {
    JSValue os = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, os, "hostname",
        JS_NewCFunction(ctx, js_os_hostname, "hostname", 0));
    JS_SetPropertyStr(ctx, os, "type",
        JS_NewCFunction(ctx, js_os_type, "type", 0));
    JS_SetPropertyStr(ctx, os, "platform",
        JS_NewCFunction(ctx, js_os_platform, "platform", 0));
    JS_SetPropertyStr(ctx, os, "arch",
        JS_NewCFunction(ctx, js_os_arch, "arch", 0));
    JS_SetPropertyStr(ctx, os, "release",
        JS_NewCFunction(ctx, js_os_release, "release", 0));
    JS_SetPropertyStr(ctx, os, "homedir",
        JS_NewCFunction(ctx, js_os_homedir, "homedir", 0));
    JS_SetPropertyStr(ctx, os, "tmpdir",
        JS_NewCFunction(ctx, js_os_tmpdir, "tmpdir", 0));
    JS_SetPropertyStr(ctx, os, "cpus",
        JS_NewCFunction(ctx, js_os_cpus, "cpus", 0));
    JS_SetPropertyStr(ctx, os, "totalmem",
        JS_NewCFunction(ctx, js_os_totalmem, "totalmem", 0));
    JS_SetPropertyStr(ctx, os, "freemem",
        JS_NewCFunction(ctx, js_os_freemem, "freemem", 0));
    JS_SetPropertyStr(ctx, os, "uptime",
        JS_NewCFunction(ctx, js_os_uptime, "uptime", 0));
    JS_SetPropertyStr(ctx, os, "loadavg",
        JS_NewCFunction(ctx, js_os_loadavg, "loadavg", 0));
    JS_SetPropertyStr(ctx, os, "userInfo",
        JS_NewCFunction(ctx, js_os_userInfo, "userInfo", 0));
    JS_SetPropertyStr(ctx, os, "networkInterfaces",
        JS_NewCFunction(ctx, js_os_networkInterfaces, "networkInterfaces", 0));

    // 상수
    JS_SetPropertyStr(ctx, os, "EOL", JS_NewString(ctx, "\n"));

    // constants 객체
    JSValue constants = JS_NewObject(ctx);
    JSValue signals = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, signals, "SIGTERM", JS_NewInt32(ctx, SIGTERM));
    JS_SetPropertyStr(ctx, signals, "SIGKILL", JS_NewInt32(ctx, SIGKILL));
    JS_SetPropertyStr(ctx, signals, "SIGINT", JS_NewInt32(ctx, SIGINT));
    JS_SetPropertyStr(ctx, signals, "SIGHUP", JS_NewInt32(ctx, SIGHUP));
    JS_SetPropertyStr(ctx, constants, "signals", signals);
    JS_SetPropertyStr(ctx, os, "constants", constants);

    return os;
}

} // namespace KimNode
