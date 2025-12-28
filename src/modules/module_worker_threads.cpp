/**
 * kim-node worker_threads Module
 * 멀티스레드 병렬 처리
 *
 * 1억 규모 처리를 위한 핵심 모듈
 * - Worker: 별도 스레드에서 JS 실행
 * - parentPort: 메인-워커 통신
 * - workerData: 초기 데이터 전달
 */
extern "C" {
    #include "quickjs.h"
}

#include <pthread.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <vector>
#include <functional>

namespace KimNode {

// ============================================================================
// 메시지 큐 (스레드 간 통신)
// ============================================================================

struct Message {
    std::string data;       // JSON 직렬화된 데이터
    bool isTerminate;       // 종료 신호
};

class MessageQueue {
public:
    void push(const Message& msg) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(msg);
        cv_.notify_one();
    }

    Message pop() {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return !queue_.empty(); });
        Message msg = queue_.front();
        queue_.pop();
        return msg;
    }

    bool tryPop(Message& msg, int timeoutMs = 0) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (timeoutMs > 0) {
            if (!cv_.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                              [this] { return !queue_.empty(); })) {
                return false;
            }
        } else if (queue_.empty()) {
            return false;
        }
        msg = queue_.front();
        queue_.pop();
        return true;
    }

    bool empty() {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.empty();
    }

private:
    std::queue<Message> queue_;
    std::mutex mutex_;
    std::condition_variable cv_;
};

// ============================================================================
// Worker 컨텍스트
// ============================================================================

struct WorkerContext {
    std::string scriptPath;         // 실행할 스크립트 경로
    std::string workerData;         // 초기 데이터 (JSON)
    MessageQueue* toWorker;         // 메인 → 워커
    MessageQueue* fromWorker;       // 워커 → 메인
    std::atomic<bool> running;      // 실행 중 여부
    pthread_t thread;               // 스레드 핸들
    int workerId;                   // 워커 ID
};

static std::vector<WorkerContext*> g_workers;
static std::mutex g_workersMutex;
static int g_nextWorkerId = 1;

// 현재 스레드가 워커인지 확인
static thread_local WorkerContext* t_currentWorker = nullptr;
static thread_local bool t_isMainThread = true;

// ============================================================================
// 워커 스레드 메인 함수
// ============================================================================

static void* workerThreadMain(void* arg) {
    WorkerContext* ctx = (WorkerContext*)arg;
    t_currentWorker = ctx;
    t_isMainThread = false;

    // 새 JS 런타임/컨텍스트 생성
    JSRuntime* rt = JS_NewRuntime();
    if (!rt) {
        fprintf(stderr, "[Worker %d] Failed to create runtime\n", ctx->workerId);
        ctx->running = false;
        return nullptr;
    }

    JS_SetMemoryLimit(rt, 128 * 1024 * 1024); // 128MB per worker

    JSContext* jsCtx = JS_NewContext(rt);
    if (!jsCtx) {
        fprintf(stderr, "[Worker %d] Failed to create context\n", ctx->workerId);
        JS_FreeRuntime(rt);
        ctx->running = false;
        return nullptr;
    }

    // parentPort 객체 생성
    JSValue global = JS_GetGlobalObject(jsCtx);
    JSValue parentPort = JS_NewObject(jsCtx);

    // parentPort.postMessage(data)
    JS_SetPropertyStr(jsCtx, parentPort, "postMessage",
        JS_NewCFunction(jsCtx, [](JSContext* c, JSValueConst, int argc, JSValueConst* argv) -> JSValue {
            if (argc < 1 || !t_currentWorker) return JS_UNDEFINED;

            // JSON 직렬화
            JSValue json = JS_JSONStringify(c, argv[0], JS_UNDEFINED, JS_UNDEFINED);
            const char* str = JS_ToCString(c, json);
            if (str) {
                Message msg;
                msg.data = str;
                msg.isTerminate = false;
                t_currentWorker->fromWorker->push(msg);
                JS_FreeCString(c, str);
            }
            JS_FreeValue(c, json);

            return JS_UNDEFINED;
        }, "postMessage", 1));

    // parentPort.on('message', callback) - 간소화 버전
    JS_SetPropertyStr(jsCtx, parentPort, "_messageCallbacks", JS_NewArray(jsCtx));
    JS_SetPropertyStr(jsCtx, parentPort, "on",
        JS_NewCFunction(jsCtx, [](JSContext* c, JSValueConst this_val, int argc, JSValueConst* argv) -> JSValue {
            if (argc < 2) return JS_UNDEFINED;

            const char* event = JS_ToCString(c, argv[0]);
            if (event && strcmp(event, "message") == 0) {
                JSValue callbacks = JS_GetPropertyStr(c, this_val, "_messageCallbacks");
                int len = 0;
                JSValue lenVal = JS_GetPropertyStr(c, callbacks, "length");
                JS_ToInt32(c, &len, lenVal);
                JS_FreeValue(c, lenVal);

                JS_SetPropertyUint32(c, callbacks, len, JS_DupValue(c, argv[1]));
                JS_FreeValue(c, callbacks);
            }
            if (event) JS_FreeCString(c, event);

            return JS_DupValue(c, this_val); // chaining
        }, "on", 2));

    JS_SetPropertyStr(jsCtx, global, "parentPort", parentPort);

    // workerData 설정
    if (!ctx->workerData.empty()) {
        JSValue workerDataVal = JS_ParseJSON(jsCtx, ctx->workerData.c_str(),
                                              ctx->workerData.length(), "<workerData>");
        JS_SetPropertyStr(jsCtx, global, "workerData", workerDataVal);
    } else {
        JS_SetPropertyStr(jsCtx, global, "workerData", JS_UNDEFINED);
    }

    // console.log 등록
    JSValue console = JS_NewObject(jsCtx);
    JS_SetPropertyStr(jsCtx, console, "log",
        JS_NewCFunction(jsCtx, [](JSContext* c, JSValueConst, int argc, JSValueConst* argv) -> JSValue {
            printf("[Worker %d] ", t_currentWorker ? t_currentWorker->workerId : 0);
            for (int i = 0; i < argc; i++) {
                const char* str = JS_ToCString(c, argv[i]);
                if (str) {
                    printf("%s ", str);
                    JS_FreeCString(c, str);
                }
            }
            printf("\n");
            return JS_UNDEFINED;
        }, "log", 1));
    JS_SetPropertyStr(jsCtx, global, "console", console);

    JS_FreeValue(jsCtx, global);

    // 스크립트 파일 읽기 및 실행
    FILE* f = fopen(ctx->scriptPath.c_str(), "rb");
    if (!f) {
        fprintf(stderr, "[Worker %d] Cannot open script: %s\n",
                ctx->workerId, ctx->scriptPath.c_str());
        JS_FreeContext(jsCtx);
        JS_FreeRuntime(rt);
        ctx->running = false;
        return nullptr;
    }

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* code = (char*)malloc(len + 1);
    fread(code, 1, len, f);
    code[len] = '\0';
    fclose(f);

    // 스크립트 실행
    JSValue result = JS_Eval(jsCtx, code, len, ctx->scriptPath.c_str(), JS_EVAL_TYPE_GLOBAL);
    free(code);

    if (JS_IsException(result)) {
        JSValue exception = JS_GetException(jsCtx);
        const char* str = JS_ToCString(jsCtx, exception);
        fprintf(stderr, "[Worker %d] Error: %s\n", ctx->workerId, str ? str : "unknown");
        if (str) JS_FreeCString(jsCtx, str);
        JS_FreeValue(jsCtx, exception);
    }
    JS_FreeValue(jsCtx, result);

    // 메시지 루프
    while (ctx->running) {
        Message msg;
        if (ctx->toWorker->tryPop(msg, 100)) {
            if (msg.isTerminate) {
                break;
            }

            // 메시지 콜백 호출
            JSValue global2 = JS_GetGlobalObject(jsCtx);
            JSValue parentPort2 = JS_GetPropertyStr(jsCtx, global2, "parentPort");
            JSValue callbacks = JS_GetPropertyStr(jsCtx, parentPort2, "_messageCallbacks");

            JSValue lenVal = JS_GetPropertyStr(jsCtx, callbacks, "length");
            int len = 0;
            JS_ToInt32(jsCtx, &len, lenVal);
            JS_FreeValue(jsCtx, lenVal);

            JSValue msgData = JS_ParseJSON(jsCtx, msg.data.c_str(), msg.data.length(), "<msg>");

            for (int i = 0; i < len; i++) {
                JSValue cb = JS_GetPropertyUint32(jsCtx, callbacks, i);
                if (JS_IsFunction(jsCtx, cb)) {
                    JSValue ret = JS_Call(jsCtx, cb, JS_UNDEFINED, 1, &msgData);
                    JS_FreeValue(jsCtx, ret);
                }
                JS_FreeValue(jsCtx, cb);
            }

            JS_FreeValue(jsCtx, msgData);
            JS_FreeValue(jsCtx, callbacks);
            JS_FreeValue(jsCtx, parentPort2);
            JS_FreeValue(jsCtx, global2);
        }

        // Pending jobs 처리
        JSContext* pctx;
        while (JS_ExecutePendingJob(rt, &pctx) > 0) {}
    }

    // 정리
    JS_FreeContext(jsCtx);
    JS_FreeRuntime(rt);
    ctx->running = false;

    return nullptr;
}

// ============================================================================
// Worker 클래스 (메인 스레드용)
// ============================================================================

static JSClassID js_worker_class_id = 0;

static void js_worker_finalizer(JSRuntime* rt, JSValue val) {
    WorkerContext* ctx = (WorkerContext*)JS_GetOpaque(val, js_worker_class_id);
    if (ctx) {
        // 워커 종료
        if (ctx->running) {
            Message msg;
            msg.isTerminate = true;
            ctx->toWorker->push(msg);
            pthread_join(ctx->thread, nullptr);
        }

        delete ctx->toWorker;
        delete ctx->fromWorker;
        delete ctx;
    }
}

static JSClassDef js_worker_class = {
    "Worker",
    .finalizer = js_worker_finalizer,
};

// new Worker(filename, options?)
static JSValue js_worker_constructor(JSContext* ctx,
                                      JSValueConst new_target,
                                      int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "Worker requires a filename");
    }

    const char* filename = JS_ToCString(ctx, argv[0]);
    if (!filename) {
        return JS_EXCEPTION;
    }

    // 옵션에서 workerData 추출
    std::string workerDataStr;
    if (argc >= 2 && JS_IsObject(argv[1])) {
        JSValue workerData = JS_GetPropertyStr(ctx, argv[1], "workerData");
        if (!JS_IsUndefined(workerData)) {
            JSValue json = JS_JSONStringify(ctx, workerData, JS_UNDEFINED, JS_UNDEFINED);
            const char* str = JS_ToCString(ctx, json);
            if (str) {
                workerDataStr = str;
                JS_FreeCString(ctx, str);
            }
            JS_FreeValue(ctx, json);
        }
        JS_FreeValue(ctx, workerData);
    }

    // Worker 컨텍스트 생성
    WorkerContext* workerCtx = new WorkerContext();
    workerCtx->scriptPath = filename;
    workerCtx->workerData = workerDataStr;
    workerCtx->toWorker = new MessageQueue();
    workerCtx->fromWorker = new MessageQueue();
    workerCtx->running = true;

    {
        std::lock_guard<std::mutex> lock(g_workersMutex);
        workerCtx->workerId = g_nextWorkerId++;
        g_workers.push_back(workerCtx);
    }

    JS_FreeCString(ctx, filename);

    // 스레드 생성
    if (pthread_create(&workerCtx->thread, nullptr, workerThreadMain, workerCtx) != 0) {
        delete workerCtx->toWorker;
        delete workerCtx->fromWorker;
        delete workerCtx;
        return JS_ThrowTypeError(ctx, "Failed to create worker thread");
    }

    // Worker 객체 생성
    JSValue obj = JS_NewObjectClass(ctx, js_worker_class_id);
    JS_SetOpaque(obj, workerCtx);

    // 메시지 콜백 저장용
    JS_SetPropertyStr(ctx, obj, "_messageCallbacks", JS_NewArray(ctx));

    return obj;
}

// worker.postMessage(data)
static JSValue js_worker_postMessage(JSContext* ctx,
                                      JSValueConst this_val,
                                      int argc, JSValueConst* argv) {
    WorkerContext* workerCtx = (WorkerContext*)JS_GetOpaque(this_val, js_worker_class_id);
    if (!workerCtx || !workerCtx->running) {
        return JS_ThrowTypeError(ctx, "Worker is not running");
    }

    if (argc < 1) return JS_UNDEFINED;

    // JSON 직렬화
    JSValue json = JS_JSONStringify(ctx, argv[0], JS_UNDEFINED, JS_UNDEFINED);
    const char* str = JS_ToCString(ctx, json);
    if (str) {
        Message msg;
        msg.data = str;
        msg.isTerminate = false;
        workerCtx->toWorker->push(msg);
        JS_FreeCString(ctx, str);
    }
    JS_FreeValue(ctx, json);

    return JS_UNDEFINED;
}

// worker.on('message', callback)
static JSValue js_worker_on(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    if (argc < 2) return JS_UNDEFINED;

    const char* event = JS_ToCString(ctx, argv[0]);
    if (event && strcmp(event, "message") == 0) {
        JSValue callbacks = JS_GetPropertyStr(ctx, this_val, "_messageCallbacks");
        int len = 0;
        JSValue lenVal = JS_GetPropertyStr(ctx, callbacks, "length");
        JS_ToInt32(ctx, &len, lenVal);
        JS_FreeValue(ctx, lenVal);

        JS_SetPropertyUint32(ctx, callbacks, len, JS_DupValue(ctx, argv[1]));
        JS_FreeValue(ctx, callbacks);
    }
    if (event) JS_FreeCString(ctx, event);

    return JS_DupValue(ctx, this_val);
}

// worker.terminate()
static JSValue js_worker_terminate(JSContext* ctx,
                                    JSValueConst this_val,
                                    int argc, JSValueConst* argv) {
    WorkerContext* workerCtx = (WorkerContext*)JS_GetOpaque(this_val, js_worker_class_id);
    if (!workerCtx) return JS_UNDEFINED;

    if (workerCtx->running) {
        Message msg;
        msg.isTerminate = true;
        workerCtx->toWorker->push(msg);
        pthread_join(workerCtx->thread, nullptr);
        workerCtx->running = false;
    }

    return JS_UNDEFINED;
}

// 워커 메시지 폴링 (이벤트 루프에서 호출)
void pollWorkerMessages(JSContext* ctx) {
    std::lock_guard<std::mutex> lock(g_workersMutex);

    for (WorkerContext* workerCtx : g_workers) {
        if (!workerCtx->running) continue;

        Message msg;
        while (workerCtx->fromWorker->tryPop(msg)) {
            if (msg.isTerminate) continue;

            // TODO: 해당 Worker 객체 찾아서 콜백 호출
            // 현재는 간소화된 구현
        }
    }
}

// isMainThread 확인
static JSValue js_isMainThread(JSContext* ctx) {
    return JS_NewBool(ctx, t_isMainThread);
}

// ============================================================================
// 모듈 생성
// ============================================================================

JSValue createWorkerThreadsModule(JSContext* ctx) {
    // Worker 클래스 등록
    JS_NewClassID(JS_GetRuntime(ctx), &js_worker_class_id);
    JS_NewClass(JS_GetRuntime(ctx), js_worker_class_id, &js_worker_class);

    JSValue proto = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, proto, "postMessage",
        JS_NewCFunction(ctx, js_worker_postMessage, "postMessage", 1));
    JS_SetPropertyStr(ctx, proto, "on",
        JS_NewCFunction(ctx, js_worker_on, "on", 2));
    JS_SetPropertyStr(ctx, proto, "terminate",
        JS_NewCFunction(ctx, js_worker_terminate, "terminate", 0));
    JS_SetClassProto(ctx, js_worker_class_id, proto);

    // 모듈 객체
    JSValue mod = JS_NewObject(ctx);

    // Worker 생성자
    JSValue workerCtor = JS_NewCFunction2(ctx, js_worker_constructor, "Worker", 2,
                                           JS_CFUNC_constructor, 0);
    JS_SetPropertyStr(ctx, mod, "Worker", workerCtor);

    // isMainThread
    JS_SetPropertyStr(ctx, mod, "isMainThread", js_isMainThread(ctx));

    // threadId (메인 = 0)
    JS_SetPropertyStr(ctx, mod, "threadId", JS_NewInt32(ctx, 0));

    return mod;
}

} // namespace KimNode
