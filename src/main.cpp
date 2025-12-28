/**
 * kim-node - JavaScript Runtime
 *
 * Node.js 대체, QuickJS 기반
 * https://gogs.ai-empire.kr/kim/kim-node
 */
#include "runtime/runtime.h"
#include "repl/repl.h"
#include <cstdio>
#include <cstring>

// 전역 argv (process.argv에서 사용)
namespace KimNode {
    extern int g_argc;
    extern char** g_argv;
}

static void printVersion() {
    printf("kim-node v0.2.0 (QuickJS)\n");
    printf("https://gogs.ai-empire.kr/kim/kim-node\n");
}

static void printUsage(const char* prog) {
    printf("Usage: %s [options] [script.js] [args...]\n\n", prog);
    printf("Options:\n");
    printf("  -v, --version    Print version\n");
    printf("  -h, --help       Print this help\n");
    printf("  -e <code>        Evaluate code\n");
    printf("  -i, --interactive  Force REPL mode\n");
    printf("\n");
    printf("Examples:\n");
    printf("  %s                   Start REPL (interactive mode)\n", prog);
    printf("  %s hello.js          Run JavaScript file\n", prog);
    printf("  %s -e \"console.log('hi')\"  Evaluate code\n", prog);
}

int main(int argc, char* argv[]) {
    // 전역 argv 설정
    KimNode::g_argc = argc;
    KimNode::g_argv = argv;

    // 옵션 파싱
    const char* script = nullptr;
    const char* eval_code = nullptr;
    bool interactive = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--version") == 0) {
            printVersion();
            return 0;
        }
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printUsage(argv[0]);
            return 0;
        }
        if (strcmp(argv[i], "-i") == 0 || strcmp(argv[i], "--interactive") == 0) {
            interactive = true;
        } else if (strcmp(argv[i], "-e") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: -e requires code argument\n");
                return 1;
            }
            eval_code = argv[++i];
        } else if (argv[i][0] != '-') {
            script = argv[i];
            break;
        }
    }

    // 런타임 초기화
    KimNode::Runtime runtime;
    if (!runtime.init()) {
        fprintf(stderr, "Failed to initialize kim-node runtime\n");
        return 1;
    }

    int result = 0;

    // 실행
    if (eval_code) {
        result = runtime.executeCode(eval_code, "<cmdline>");
        // 이벤트 루프 실행
        runtime.runEventLoop();
    } else if (script && !interactive) {
        result = runtime.executeFile(script);
        // 이벤트 루프 실행
        runtime.runEventLoop();
    } else {
        // REPL 모드 (인자가 없거나 -i 옵션)
        KimNode::Repl repl(&runtime);
        repl.run();
    }

    // 정리
    runtime.cleanup();

    return result;
}
