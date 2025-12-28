/**
 * kim-node path Module
 * 경로 처리 API
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstring>
#include <string>
#include <libgen.h>  // dirname, basename
#include <unistd.h>  // getcwd

namespace KimNode {

// path.join(...paths)
static JSValue js_path_join(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    std::string result;

    for (int i = 0; i < argc; i++) {
        const char* part = JS_ToCString(ctx, argv[i]);
        if (!part) continue;

        if (result.empty()) {
            result = part;
        } else {
            // 슬래시 처리
            if (result.back() != '/' && part[0] != '/') {
                result += '/';
            } else if (result.back() == '/' && part[0] == '/') {
                result += (part + 1);
                JS_FreeCString(ctx, part);
                continue;
            }
            result += part;
        }
        JS_FreeCString(ctx, part);
    }

    // 중복 슬래시 정리
    std::string cleaned;
    bool lastWasSlash = false;
    for (char c : result) {
        if (c == '/') {
            if (!lastWasSlash) {
                cleaned += c;
                lastWasSlash = true;
            }
        } else {
            cleaned += c;
            lastWasSlash = false;
        }
    }

    return JS_NewString(ctx, cleaned.c_str());
}

// path.dirname(path)
static JSValue js_path_dirname(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_NewString(ctx, ".");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_NewString(ctx, ".");
    }

    // dirname 수정하므로 복사
    char* pathCopy = strdup(path);
    char* dir = dirname(pathCopy);

    JSValue result = JS_NewString(ctx, dir);

    free(pathCopy);
    JS_FreeCString(ctx, path);

    return result;
}

// path.basename(path, ext?)
static JSValue js_path_basename(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_NewString(ctx, "");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_NewString(ctx, "");
    }

    const char* ext = nullptr;
    if (argc >= 2) {
        ext = JS_ToCString(ctx, argv[1]);
    }

    // basename 수정하므로 복사
    char* pathCopy = strdup(path);
    char* base = basename(pathCopy);

    std::string result = base;

    // 확장자 제거
    if (ext && result.length() > strlen(ext)) {
        size_t pos = result.length() - strlen(ext);
        if (result.substr(pos) == ext) {
            result = result.substr(0, pos);
        }
    }

    free(pathCopy);
    JS_FreeCString(ctx, path);
    if (ext) JS_FreeCString(ctx, ext);

    return JS_NewString(ctx, result.c_str());
}

// path.extname(path)
static JSValue js_path_extname(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_NewString(ctx, "");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_NewString(ctx, "");
    }

    const char* lastDot = strrchr(path, '.');
    const char* lastSlash = strrchr(path, '/');

    JSValue result;
    if (lastDot && (!lastSlash || lastDot > lastSlash) && lastDot != path) {
        result = JS_NewString(ctx, lastDot);
    } else {
        result = JS_NewString(ctx, "");
    }

    JS_FreeCString(ctx, path);
    return result;
}

// path.resolve(...paths)
static JSValue js_path_resolve(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    std::string result;

    // 현재 디렉토리로 시작
    char cwd[4096];
    if (getcwd(cwd, sizeof(cwd))) {
        result = cwd;
    }

    for (int i = 0; i < argc; i++) {
        const char* part = JS_ToCString(ctx, argv[i]);
        if (!part) continue;

        if (part[0] == '/') {
            // 절대 경로면 리셋
            result = part;
        } else {
            if (!result.empty() && result.back() != '/') {
                result += '/';
            }
            result += part;
        }
        JS_FreeCString(ctx, part);
    }

    return JS_NewString(ctx, result.c_str());
}

// path.isAbsolute(path)
static JSValue js_path_isAbsolute(JSContext* ctx,
                                   JSValueConst this_val,
                                   int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_FALSE;
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_FALSE;
    }

    bool isAbs = (path[0] == '/');
    JS_FreeCString(ctx, path);

    return isAbs ? JS_TRUE : JS_FALSE;
}

// path.normalize(path)
static JSValue js_path_normalize(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_NewString(ctx, ".");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_NewString(ctx, ".");
    }

    // 간단한 정규화: 중복 슬래시 제거, . 제거
    std::string result;
    bool lastWasSlash = false;

    for (const char* p = path; *p; p++) {
        if (*p == '/') {
            if (!lastWasSlash) {
                result += '/';
                lastWasSlash = true;
            }
        } else {
            result += *p;
            lastWasSlash = false;
        }
    }

    // 끝 슬래시 제거 (루트 제외)
    if (result.length() > 1 && result.back() == '/') {
        result.pop_back();
    }

    JS_FreeCString(ctx, path);

    return JS_NewString(ctx, result.empty() ? "." : result.c_str());
}

// path 모듈 생성
JSValue createPathModule(JSContext* ctx) {
    JSValue path = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, path, "join",
        JS_NewCFunction(ctx, js_path_join, "join", 0));
    JS_SetPropertyStr(ctx, path, "dirname",
        JS_NewCFunction(ctx, js_path_dirname, "dirname", 1));
    JS_SetPropertyStr(ctx, path, "basename",
        JS_NewCFunction(ctx, js_path_basename, "basename", 2));
    JS_SetPropertyStr(ctx, path, "extname",
        JS_NewCFunction(ctx, js_path_extname, "extname", 1));
    JS_SetPropertyStr(ctx, path, "resolve",
        JS_NewCFunction(ctx, js_path_resolve, "resolve", 0));
    JS_SetPropertyStr(ctx, path, "isAbsolute",
        JS_NewCFunction(ctx, js_path_isAbsolute, "isAbsolute", 1));
    JS_SetPropertyStr(ctx, path, "normalize",
        JS_NewCFunction(ctx, js_path_normalize, "normalize", 1));

    // 상수
    JS_SetPropertyStr(ctx, path, "sep", JS_NewString(ctx, "/"));
    JS_SetPropertyStr(ctx, path, "delimiter", JS_NewString(ctx, ":"));

    return path;
}

} // namespace KimNode
