/**
 * kim-node Event Loop Implementation
 * epoll 기반 이벤트 루프
 */
#include "loop.h"
#include <cstdio>
#include <thread>
#include <algorithm>

namespace KimNode {

// 네트워크 폴링 함수 (module_net.cpp, module_http.cpp에서 정의)
void pollNetServers();
void pollNetSockets();
void pollHttpServers();
bool hasActiveHttpServers();


EventLoop::EventLoop(JSContext* ctx)
    : ctx_(ctx), nextTimerId_(1), running_(false) {
}

EventLoop::~EventLoop() {
    // 남은 타이머 정리
    while (!timers_.empty()) {
        Timer t = timers_.top();
        timers_.pop();
        JS_FreeValue(ctx_, t.callback);
    }

    // 마이크로태스크 정리
    while (!microtasks_.empty()) {
        Microtask& mt = microtasks_.front();
        JS_FreeValue(ctx_, mt.callback);
        JS_FreeValue(ctx_, mt.thisVal);
        for (auto& arg : mt.args) {
            JS_FreeValue(ctx_, arg);
        }
        microtasks_.pop();
    }

    // nextTick 정리
    while (!nextTickQueue_.empty()) {
        JS_FreeValue(ctx_, nextTickQueue_.front());
        nextTickQueue_.pop();
    }

    cancelledTimers_.clear();
}

int EventLoop::setTimeout(JSValue callback, int64_t delay) {
    Timer t;
    t.id = nextTimerId_++;
    t.deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(delay);
    t.callback = JS_DupValue(ctx_, callback);
    t.interval = 0;

    timers_.push(t);
    return t.id;
}

int EventLoop::setInterval(JSValue callback, int64_t interval) {
    Timer t;
    t.id = nextTimerId_++;
    t.deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(interval);
    t.callback = JS_DupValue(ctx_, callback);
    t.interval = interval;

    timers_.push(t);
    return t.id;
}

void EventLoop::clearTimer(int id) {
    // 취소된 타이머 ID 저장
    cancelledTimers_.insert(id);
}

void EventLoop::queueMicrotask(JSValue callback) {
    Microtask mt;
    mt.callback = JS_DupValue(ctx_, callback);
    mt.thisVal = JS_UNDEFINED;
    microtasks_.push(mt);
}

void EventLoop::nextTick(JSValue callback) {
    nextTickQueue_.push(JS_DupValue(ctx_, callback));
}

bool EventLoop::hasWork() const {
    return !timers_.empty() || !microtasks_.empty() || !nextTickQueue_.empty() || hasActiveHttpServers();
}

void EventLoop::stop() {
    running_ = false;
}

void EventLoop::processNextTick() {
    while (!nextTickQueue_.empty()) {
        JSValue callback = nextTickQueue_.front();
        nextTickQueue_.pop();

        JSValue result = JS_Call(ctx_, callback, JS_UNDEFINED, 0, nullptr);
        if (JS_IsException(result)) {
            JSValue exception = JS_GetException(ctx_);
            const char* str = JS_ToCString(ctx_, exception);
            if (str) {
                fprintf(stderr, "nextTick error: %s\n", str);
                JS_FreeCString(ctx_, str);
            }
            JS_FreeValue(ctx_, exception);
        }
        JS_FreeValue(ctx_, result);
        JS_FreeValue(ctx_, callback);
    }
}

void EventLoop::processMicrotasks() {
    while (!microtasks_.empty()) {
        Microtask mt = microtasks_.front();
        microtasks_.pop();

        int argc = mt.args.size();
        JSValue* argv = argc > 0 ? mt.args.data() : nullptr;

        JSValue result = JS_Call(ctx_, mt.callback, mt.thisVal, argc, argv);
        if (JS_IsException(result)) {
            JSValue exception = JS_GetException(ctx_);
            const char* str = JS_ToCString(ctx_, exception);
            if (str) {
                fprintf(stderr, "Microtask error: %s\n", str);
                JS_FreeCString(ctx_, str);
            }
            JS_FreeValue(ctx_, exception);
        }
        JS_FreeValue(ctx_, result);
        JS_FreeValue(ctx_, mt.callback);
        JS_FreeValue(ctx_, mt.thisVal);
        for (auto& arg : mt.args) {
            JS_FreeValue(ctx_, arg);
        }
    }
}

void EventLoop::processJobs() {
    // QuickJS Promise job 처리
    JSContext* ctx;
    while (JS_ExecutePendingJob(JS_GetRuntime(ctx_), &ctx) > 0) {
        // Promise 콜백 실행됨
    }
}

void EventLoop::processTimers() {
    auto now = std::chrono::steady_clock::now();

    while (!timers_.empty()) {
        Timer t = timers_.top();

        if (t.deadline > now) {
            break;  // 아직 시간 안 됨
        }

        timers_.pop();

        // 취소된 타이머인지 확인
        if (cancelledTimers_.find(t.id) != cancelledTimers_.end()) {
            JS_FreeValue(ctx_, t.callback);
            // 취소된 ID는 유지 (같은 ID로 재등록 방지)
            continue;
        }

        // 콜백 실행
        JSValue result = JS_Call(ctx_, t.callback, JS_UNDEFINED, 0, nullptr);
        if (JS_IsException(result)) {
            JSValue exception = JS_GetException(ctx_);
            const char* str = JS_ToCString(ctx_, exception);
            if (str) {
                fprintf(stderr, "Timer error: %s\n", str);
                JS_FreeCString(ctx_, str);
            }
            JS_FreeValue(ctx_, exception);
        }
        JS_FreeValue(ctx_, result);

        // setInterval이면 다시 큐에 추가 (취소되지 않은 경우만)
        if (t.interval > 0 && cancelledTimers_.find(t.id) == cancelledTimers_.end()) {
            Timer newTimer;
            newTimer.id = t.id;  // 같은 ID 유지
            newTimer.deadline = now + std::chrono::milliseconds(t.interval);
            newTimer.callback = t.callback;  // 콜백 재사용 (FreeValue 하지 않음)
            newTimer.interval = t.interval;
            timers_.push(newTimer);
        } else {
            JS_FreeValue(ctx_, t.callback);
        }
    }
}

void EventLoop::run() {
    running_ = true;

    while (running_ && hasWork()) {
        // 1. nextTick 처리 (최우선)
        processNextTick();

        // 2. 마이크로태스크 처리
        processMicrotasks();

        // 3. Promise job 처리
        processJobs();

        // 4. 타이머 처리
        processTimers();

        // 5. 네트워크 I/O 폴링
        pollNetServers();
        pollNetSockets();
        pollHttpServers();

        // 6. 다음 타이머까지 대기
        if (!timers_.empty()) {
            auto now = std::chrono::steady_clock::now();
            auto nextDeadline = timers_.top().deadline;

            if (nextDeadline > now) {
                auto waitTime = std::chrono::duration_cast<std::chrono::milliseconds>(
                    nextDeadline - now
                );

                // 최대 10ms 대기 (네트워크 반응성 향상)
                auto sleepTime = std::min(waitTime.count(), (int64_t)10);
                if (sleepTime > 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(sleepTime));
                }
            }
        } else {
            // 타이머 없어도 네트워크를 위해 짧게 대기
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

} // namespace KimNode
