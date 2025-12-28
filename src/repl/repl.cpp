/**
 * kim-node REPL Implementation
 * 대화형 JavaScript 쉘
 */
#include "repl.h"
#include "runtime/runtime.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace KimNode {

Repl::Repl(Runtime* runtime)
    : runtime_(runtime), ctx_(nullptr), running_(false) {
    if (runtime_) {
        ctx_ = runtime_->getContext();
    }
}

Repl::~Repl() {
}

void Repl::printPrompt(bool continuation) {
    if (continuation) {
        printf("... ");
    } else {
        printf("> ");
    }
    fflush(stdout);
}

char* Repl::readLine() {
    static char buffer[4096];

    if (fgets(buffer, sizeof(buffer), stdin) == nullptr) {
        return nullptr;
    }

    // 개행 제거
    size_t len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[len - 1] = '\0';
    }

    return buffer;
}

bool Repl::isCompleteStatement(const char* code) {
    if (!code || !*code) return true;

    // 간단한 휴리스틱: 괄호/중괄호/대괄호 균형 확인
    int braces = 0;    // {}
    int brackets = 0;  // []
    int parens = 0;    // ()
    bool inString = false;
    char stringChar = 0;
    bool escaped = false;

    for (const char* p = code; *p; p++) {
        if (escaped) {
            escaped = false;
            continue;
        }

        if (*p == '\\') {
            escaped = true;
            continue;
        }

        if (inString) {
            if (*p == stringChar) {
                inString = false;
            }
            continue;
        }

        switch (*p) {
            case '"':
            case '\'':
            case '`':
                inString = true;
                stringChar = *p;
                break;
            case '{': braces++; break;
            case '}': braces--; break;
            case '[': brackets++; break;
            case ']': brackets--; break;
            case '(': parens++; break;
            case ')': parens--; break;
        }
    }

    // 문자열이 닫히지 않았거나, 괄호가 균형이 맞지 않으면 불완전
    if (inString || braces > 0 || brackets > 0 || parens > 0) {
        return false;
    }

    return true;
}

void Repl::evalAndPrint(const char* code) {
    if (!ctx_ || !code || !*code) return;

    // 실행
    JSValue result = JS_Eval(ctx_, code, strlen(code), "<repl>", JS_EVAL_TYPE_GLOBAL);

    if (JS_IsException(result)) {
        // 예외 출력
        JSValue exception = JS_GetException(ctx_);

        const char* str = JS_ToCString(ctx_, exception);
        if (str) {
            fprintf(stderr, "\033[31mError: %s\033[0m\n", str);
            JS_FreeCString(ctx_, str);
        }

        // 스택 트레이스
        JSValue stack = JS_GetPropertyStr(ctx_, exception, "stack");
        if (!JS_IsUndefined(stack)) {
            const char* stack_str = JS_ToCString(ctx_, stack);
            if (stack_str && strlen(stack_str) > 0) {
                fprintf(stderr, "\033[90m%s\033[0m\n", stack_str);
                JS_FreeCString(ctx_, stack_str);
            }
        }
        JS_FreeValue(ctx_, stack);
        JS_FreeValue(ctx_, exception);
    } else if (!JS_IsUndefined(result)) {
        // 결과 출력 (undefined가 아닌 경우만)
        if (JS_IsNull(result)) {
            printf("\033[90mnull\033[0m\n");
        } else if (JS_IsBool(result)) {
            printf("\033[33m%s\033[0m\n", JS_ToBool(ctx_, result) ? "true" : "false");
        } else if (JS_IsNumber(result)) {
            const char* str = JS_ToCString(ctx_, result);
            if (str) {
                printf("\033[33m%s\033[0m\n", str);
                JS_FreeCString(ctx_, str);
            }
        } else if (JS_IsString(result)) {
            const char* str = JS_ToCString(ctx_, result);
            if (str) {
                printf("\033[32m'%s'\033[0m\n", str);
                JS_FreeCString(ctx_, str);
            }
        } else if (JS_IsFunction(ctx_, result)) {
            printf("\033[36m[Function]\033[0m\n");
        } else if (JS_IsArray(result)) {
            JSValue json = JS_JSONStringify(ctx_, result, JS_UNDEFINED, JS_NewInt32(ctx_, 2));
            const char* str = JS_ToCString(ctx_, json);
            if (str) {
                printf("%s\n", str);
                JS_FreeCString(ctx_, str);
            }
            JS_FreeValue(ctx_, json);
        } else if (JS_IsObject(result)) {
            JSValue json = JS_JSONStringify(ctx_, result, JS_UNDEFINED, JS_NewInt32(ctx_, 2));
            const char* str = JS_ToCString(ctx_, json);
            if (str) {
                printf("%s\n", str);
                JS_FreeCString(ctx_, str);
            } else {
                printf("\033[36m[Object]\033[0m\n");
            }
            JS_FreeValue(ctx_, json);
        } else {
            const char* str = JS_ToCString(ctx_, result);
            if (str) {
                printf("%s\n", str);
                JS_FreeCString(ctx_, str);
            }
        }
    }

    JS_FreeValue(ctx_, result);
}

bool Repl::handleCommand(const char* line) {
    if (!line) return false;

    // 공백 제거
    while (*line == ' ' || *line == '\t') line++;

    if (strcmp(line, ".exit") == 0 || strcmp(line, ".quit") == 0) {
        running_ = false;
        return true;
    }

    if (strcmp(line, ".help") == 0) {
        printHelp();
        return true;
    }

    if (strcmp(line, ".clear") == 0) {
        // 화면 지우기
        printf("\033[2J\033[H");
        return true;
    }

    return false;
}

void Repl::printHelp() {
    printf("\n");
    printf("\033[1mkim-node REPL Commands:\033[0m\n");
    printf("  .help     Show this help message\n");
    printf("  .exit     Exit the REPL\n");
    printf("  .quit     Same as .exit\n");
    printf("  .clear    Clear the screen\n");
    printf("\n");
    printf("\033[1mBuilt-in Modules:\033[0m\n");
    printf("  fs, path, process, net, http, events, buffer, stream\n");
    printf("  child_process, os, crypto, url, querystring, util, assert\n");
    printf("\n");
    printf("Press Ctrl+C or Ctrl+D to exit\n");
    printf("\n");
}

void Repl::run() {
    if (!runtime_ || !ctx_) {
        fprintf(stderr, "REPL: Runtime not initialized\n");
        return;
    }

    running_ = true;

    // 환영 메시지
    printf("\033[1mkim-node\033[0m v0.2.0 (QuickJS)\n");
    printf("Type \".help\" for more information.\n");

    std::string buffer;

    while (running_) {
        printPrompt(!buffer.empty());

        char* line = readLine();

        // EOF (Ctrl+D)
        if (line == nullptr) {
            printf("\n");
            break;
        }

        // 빈 줄
        if (strlen(line) == 0 && buffer.empty()) {
            continue;
        }

        // 특수 명령
        if (buffer.empty() && line[0] == '.') {
            if (handleCommand(line)) {
                continue;
            }
        }

        // 버퍼에 추가
        if (!buffer.empty()) {
            buffer += "\n";
        }
        buffer += line;

        // 완전한 문장인지 확인
        if (isCompleteStatement(buffer.c_str())) {
            evalAndPrint(buffer.c_str());
            buffer.clear();
        }
    }

    printf("Goodbye!\n");
}

} // namespace KimNode
