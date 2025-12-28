/**
 * kim-node REPL Header
 * 대화형 JavaScript 쉘
 */
#ifndef KIMNODE_REPL_H
#define KIMNODE_REPL_H

extern "C" {
    #include "quickjs.h"
}

namespace KimNode {

class Runtime;

class Repl {
public:
    Repl(Runtime* runtime);
    ~Repl();

    // REPL 시작
    void run();

private:
    Runtime* runtime_;
    JSContext* ctx_;
    bool running_;

    // 프롬프트 출력
    void printPrompt(bool continuation = false);

    // 한 줄 읽기
    char* readLine();

    // 입력이 완전한 문장인지 확인
    bool isCompleteStatement(const char* code);

    // 코드 실행 및 결과 출력
    void evalAndPrint(const char* code);

    // 특수 명령 처리
    bool handleCommand(const char* line);

    // 도움말 출력
    void printHelp();
};

} // namespace KimNode

#endif // KIMNODE_REPL_H
