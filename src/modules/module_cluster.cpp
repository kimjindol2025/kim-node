/**
 * kim-node cluster Module
 * 멀티코어 활용 - 프로세스 포크
 *
 * 1억 규모 처리를 위한 수평 확장
 * - fork(): 워커 프로세스 생성
 * - isMaster/isWorker: 역할 구분
 * - 메시지 패싱: IPC 통신
 */
extern "C" {
    #include "quickjs.h"
}

#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <signal.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <map>

namespace KimNode {

// ============================================================================
// 클러스터 상태
// ============================================================================

static bool g_isMaster = true;
static int g_workerId = 0;
static pid_t g_masterPid = 0;
static std::vector<pid_t> g_workerPids;
static std::map<pid_t, int> g_pidToWorkerId;
static int g_nextWorkerId = 1;

// 워커 정보 (전방 선언 필요)
struct WorkerInfo {
    pid_t pid;
    int id;
    bool connected;
};
static std::vector<WorkerInfo> g_workers;

// 상태 확인 완료 플래그 (getenv 반복 호출 방지)
static bool g_stateChecked = false;

// 현재 프로세스 상태 확인 (캐싱됨)
static void checkClusterState() {
    if (g_stateChecked) return;  // 이미 확인됨 - 즉시 반환

    const char* workerIdEnv = getenv("KIM_NODE_WORKER_ID");
    if (workerIdEnv) {
        g_isMaster = false;
        g_workerId = atoi(workerIdEnv);
    } else {
        g_isMaster = true;
    }
    g_stateChecked = true;
}

// 초기화 (프로세스 시작 시 한 번)
static void initClusterState() {
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    // 마스터 PID를 초기화 시점에 고정
    g_masterPid = getpid();
    checkClusterState();
}

// 자식 프로세스에서 상태 리셋 (fork 직후)
static void resetClusterStateForChild(int newWorkerId) {
    // 상태 직접 설정 (getenv 불필요)
    g_isMaster = false;
    g_workerId = newWorkerId;
    g_stateChecked = true;  // 상태 확인 완료로 표시

    // 마스터 전용 자원 정리
    g_workers.clear();
    g_workerPids.clear();
    g_pidToWorkerId.clear();
    g_nextWorkerId = 1;
}

// ============================================================================
// cluster.fork()
// ============================================================================

static JSValue js_cluster_fork(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    initClusterState();

    if (!g_isMaster) {
        return JS_ThrowTypeError(ctx, "cluster.fork() can only be called from master");
    }

    // 환경변수 설정
    int newWorkerId = g_nextWorkerId++;
    char workerIdStr[16];
    snprintf(workerIdStr, sizeof(workerIdStr), "%d", newWorkerId);

    pid_t pid = fork();

    if (pid < 0) {
        return JS_ThrowTypeError(ctx, "fork() failed");
    }

    if (pid == 0) {
        // 자식 프로세스 (워커)
        setenv("KIM_NODE_WORKER_ID", workerIdStr, 1);

        // 상태 리셋 (getenv 없이 직접 설정)
        resetClusterStateForChild(newWorkerId);

        return JS_UNDEFINED;
    }

    // 부모 프로세스 (마스터)
    WorkerInfo info;
    info.pid = pid;
    info.id = newWorkerId;
    info.connected = true;
    g_workers.push_back(info);
    g_workerPids.push_back(pid);
    g_pidToWorkerId[pid] = newWorkerId;

    // Worker 객체 반환
    JSValue worker = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, worker, "id", JS_NewInt32(ctx, newWorkerId));
    JS_SetPropertyStr(ctx, worker, "pid", JS_NewInt32(ctx, pid));
    JS_SetPropertyStr(ctx, worker, "connected", JS_TRUE);

    // worker.kill()
    JS_SetPropertyStr(ctx, worker, "kill",
        JS_NewCFunction(ctx, [](JSContext* c, JSValueConst this_val, int, JSValueConst*) -> JSValue {
            JSValue pidVal = JS_GetPropertyStr(c, this_val, "pid");
            int32_t pid;
            JS_ToInt32(c, &pid, pidVal);
            JS_FreeValue(c, pidVal);
            kill(pid, SIGTERM);
            return JS_UNDEFINED;
        }, "kill", 0));

    return worker;
}

// ============================================================================
// cluster.isMaster / cluster.isWorker (getter 함수)
// ============================================================================

// getter로 호출될 때 현재 상태 반환
static JSValue js_cluster_get_isMaster(JSContext* ctx,
                                        JSValueConst this_val,
                                        int argc, JSValueConst* argv) {
    (void)this_val; (void)argc; (void)argv;
    checkClusterState();  // 매번 상태 확인
    return JS_NewBool(ctx, g_isMaster);
}

static JSValue js_cluster_get_isWorker(JSContext* ctx,
                                        JSValueConst this_val,
                                        int argc, JSValueConst* argv) {
    (void)this_val; (void)argc; (void)argv;
    checkClusterState();  // 매번 상태 확인
    return JS_NewBool(ctx, !g_isMaster);
}

static JSValue js_cluster_get_isPrimary(JSContext* ctx,
                                         JSValueConst this_val,
                                         int argc, JSValueConst* argv) {
    return js_cluster_get_isMaster(ctx, this_val, argc, argv);
}

// ============================================================================
// cluster.worker (워커에서만) - getter
// ============================================================================

static JSValue js_cluster_get_worker(JSContext* ctx,
                                      JSValueConst this_val,
                                      int argc, JSValueConst* argv) {
    (void)this_val; (void)argc; (void)argv;
    checkClusterState();

    if (g_isMaster) {
        return JS_UNDEFINED;
    }

    JSValue worker = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, worker, "id", JS_NewInt32(ctx, g_workerId));
    JS_SetPropertyStr(ctx, worker, "pid", JS_NewInt32(ctx, getpid()));

    return worker;
}

// ============================================================================
// cluster.workers (마스터에서만) - getter
// ============================================================================

static JSValue js_cluster_get_workers(JSContext* ctx,
                                       JSValueConst this_val,
                                       int argc, JSValueConst* argv) {
    (void)this_val; (void)argc; (void)argv;
    checkClusterState();

    if (!g_isMaster) {
        return JS_NewObject(ctx);
    }

    JSValue workers = JS_NewObject(ctx);

    for (const auto& info : g_workers) {
        JSValue worker = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, worker, "id", JS_NewInt32(ctx, info.id));
        JS_SetPropertyStr(ctx, worker, "pid", JS_NewInt32(ctx, info.pid));
        JS_SetPropertyStr(ctx, worker, "connected", JS_NewBool(ctx, info.connected));

        char idStr[16];
        snprintf(idStr, sizeof(idStr), "%d", info.id);
        JS_SetPropertyStr(ctx, workers, idStr, worker);
    }

    return workers;
}

// ============================================================================
// cluster.setupMaster(settings)
// ============================================================================

static std::string g_execPath;
static std::vector<std::string> g_execArgv;

static JSValue js_cluster_setupMaster(JSContext* ctx,
                                       JSValueConst this_val,
                                       int argc, JSValueConst* argv) {
    if (argc >= 1 && JS_IsObject(argv[0])) {
        JSValue execVal = JS_GetPropertyStr(ctx, argv[0], "exec");
        if (JS_IsString(execVal)) {
            const char* str = JS_ToCString(ctx, execVal);
            if (str) {
                g_execPath = str;
                JS_FreeCString(ctx, str);
            }
        }
        JS_FreeValue(ctx, execVal);
    }

    return JS_UNDEFINED;
}

// ============================================================================
// os.cpus().length 대체
// ============================================================================

static JSValue js_cluster_getCpuCount(JSContext* ctx,
                                       JSValueConst this_val,
                                       int argc, JSValueConst* argv) {
    long cpus = sysconf(_SC_NPROCESSORS_ONLN);
    return JS_NewInt32(ctx, cpus > 0 ? cpus : 1);
}

// ============================================================================
// 시그널 핸들링
// ============================================================================

static void sigchldHandler(int sig) {
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        // 워커 종료 처리
        for (auto& info : g_workers) {
            if (info.pid == pid) {
                info.connected = false;
                break;
            }
        }
    }
}

static JSValue js_cluster_setupSignals(JSContext* ctx,
                                        JSValueConst this_val,
                                        int argc, JSValueConst* argv) {
    struct sigaction sa;
    sa.sa_handler = sigchldHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa, nullptr);

    return JS_UNDEFINED;
}

// ============================================================================
// 모듈 생성
// ============================================================================

// getter를 정의하기 위한 헬퍼
static void defineGetter(JSContext* ctx, JSValue obj, const char* name,
                          JSCFunction* getter) {
    JSAtom atom = JS_NewAtom(ctx, name);
    JSValue getterFunc = JS_NewCFunction2(ctx, getter, name, 0,
                                           JS_CFUNC_getter, 0);
    JS_DefinePropertyGetSet(ctx, obj, atom, getterFunc, JS_UNDEFINED,
                            JS_PROP_HAS_GET | JS_PROP_ENUMERABLE);
    JS_FreeAtom(ctx, atom);
}

JSValue createClusterModule(JSContext* ctx) {
    initClusterState();

    JSValue cluster = JS_NewObject(ctx);

    // getter 속성 (매번 현재 상태 반환)
    defineGetter(ctx, cluster, "isMaster", js_cluster_get_isMaster);
    defineGetter(ctx, cluster, "isWorker", js_cluster_get_isWorker);
    defineGetter(ctx, cluster, "isPrimary", js_cluster_get_isPrimary);
    defineGetter(ctx, cluster, "worker", js_cluster_get_worker);
    defineGetter(ctx, cluster, "workers", js_cluster_get_workers);

    // 메서드
    JS_SetPropertyStr(ctx, cluster, "fork",
        JS_NewCFunction(ctx, js_cluster_fork, "fork", 0));
    JS_SetPropertyStr(ctx, cluster, "setupMaster",
        JS_NewCFunction(ctx, js_cluster_setupMaster, "setupMaster", 1));
    JS_SetPropertyStr(ctx, cluster, "setupPrimary",
        JS_NewCFunction(ctx, js_cluster_setupMaster, "setupPrimary", 1));
    JS_SetPropertyStr(ctx, cluster, "getCpuCount",
        JS_NewCFunction(ctx, js_cluster_getCpuCount, "getCpuCount", 0));
    JS_SetPropertyStr(ctx, cluster, "_setupSignals",
        JS_NewCFunction(ctx, js_cluster_setupSignals, "_setupSignals", 0));

    // 상수
    JS_SetPropertyStr(ctx, cluster, "SCHED_NONE", JS_NewInt32(ctx, 1));
    JS_SetPropertyStr(ctx, cluster, "SCHED_RR", JS_NewInt32(ctx, 2));

    return cluster;
}

} // namespace KimNode
