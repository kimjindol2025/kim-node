/**
 * kim-node Event Loop Header
 * epoll 기반 이벤트 루프
 */
#ifndef KIMNODE_EVENT_LOOP_H
#define KIMNODE_EVENT_LOOP_H

extern "C" {
    #include "quickjs.h"
}

#include <vector>
#include <queue>
#include <set>
#include <functional>
#include <chrono>
#include <atomic>

namespace KimNode {

// 타이머 구조체
struct Timer {
    int id;
    std::chrono::steady_clock::time_point deadline;
    JSValue callback;
    int64_t interval;  // 0이면 setTimeout, >0이면 setInterval

    bool operator>(const Timer& other) const {
        return deadline > other.deadline;
    }
};

// 마이크로태스크 (nextTick, Promise)
struct Microtask {
    JSValue callback;
    JSValue thisVal;
    std::vector<JSValue> args;
};

class EventLoop {
public:
    EventLoop(JSContext* ctx);
    ~EventLoop();

    // 이벤트 루프 실행
    void run();

    // 타이머 API
    int setTimeout(JSValue callback, int64_t delay);
    int setInterval(JSValue callback, int64_t interval);
    void clearTimer(int id);

    // 마이크로태스크
    void queueMicrotask(JSValue callback);
    void nextTick(JSValue callback);

    // 상태
    bool hasWork() const;
    void stop();

private:
    JSContext* ctx_;
    int nextTimerId_;
    std::atomic<bool> running_;

    // 타이머 우선순위 큐 (가장 빠른 deadline이 top)
    std::priority_queue<Timer, std::vector<Timer>, std::greater<Timer>> timers_;

    // 취소된 타이머 ID들
    std::set<int> cancelledTimers_;

    // 마이크로태스크 큐
    std::queue<Microtask> microtasks_;

    // nextTick 큐
    std::queue<JSValue> nextTickQueue_;

    // 타이머 처리
    void processTimers();

    // 마이크로태스크 처리
    void processMicrotasks();

    // nextTick 처리
    void processNextTick();

    // QuickJS job 처리 (Promise)
    void processJobs();
};

} // namespace KimNode

#endif // KIMNODE_EVENT_LOOP_H
