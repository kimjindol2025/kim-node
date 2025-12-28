/**
 * kim-node fs Module
 * 파일시스템 동기 API
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <errno.h>

namespace KimNode {

// fs.readFileSync(path, encoding?)
static JSValue js_fs_readFileSync(JSContext* ctx,
                                   JSValueConst this_val,
                                   int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "path is required");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }

    // encoding 확인 (utf8 또는 없음)
    const char* encoding = nullptr;
    if (argc >= 2 && JS_IsString(argv[1])) {
        encoding = JS_ToCString(ctx, argv[1]);
    }

    FILE* f = fopen(path, "rb");
    if (!f) {
        JS_FreeCString(ctx, path);
        if (encoding) JS_FreeCString(ctx, encoding);
        return JS_ThrowTypeError(ctx, "ENOENT: no such file or directory");
    }

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* buf = (char*)malloc(len + 1);
    if (!buf) {
        fclose(f);
        JS_FreeCString(ctx, path);
        if (encoding) JS_FreeCString(ctx, encoding);
        return JS_ThrowOutOfMemory(ctx);
    }

    size_t read_len = fread(buf, 1, len, f);
    fclose(f);
    buf[read_len] = '\0';

    JS_FreeCString(ctx, path);

    JSValue result;
    if (encoding && (strcmp(encoding, "utf8") == 0 || strcmp(encoding, "utf-8") == 0)) {
        result = JS_NewStringLen(ctx, buf, read_len);
    } else if (encoding) {
        // 다른 인코딩은 문자열로 반환
        result = JS_NewStringLen(ctx, buf, read_len);
    } else {
        // encoding 없으면 Buffer 대신 문자열 반환 (간소화)
        result = JS_NewStringLen(ctx, buf, read_len);
    }

    free(buf);
    if (encoding) JS_FreeCString(ctx, encoding);

    return result;
}

// fs.writeFileSync(path, data, encoding?)
static JSValue js_fs_writeFileSync(JSContext* ctx,
                                    JSValueConst this_val,
                                    int argc, JSValueConst* argv) {
    if (argc < 2) {
        return JS_ThrowTypeError(ctx, "path and data are required");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }

    size_t len;
    const char* data = JS_ToCStringLen(ctx, &len, argv[1]);
    if (!data) {
        JS_FreeCString(ctx, path);
        return JS_EXCEPTION;
    }

    FILE* f = fopen(path, "wb");
    if (!f) {
        JS_FreeCString(ctx, path);
        JS_FreeCString(ctx, data);
        return JS_ThrowTypeError(ctx, "EACCES: permission denied");
    }

    size_t written = fwrite(data, 1, len, f);
    fclose(f);

    JS_FreeCString(ctx, path);
    JS_FreeCString(ctx, data);

    if (written != len) {
        return JS_ThrowTypeError(ctx, "Write error");
    }

    return JS_UNDEFINED;
}

// fs.existsSync(path)
static JSValue js_fs_existsSync(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_FALSE;
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_FALSE;
    }

    struct stat st;
    int exists = (stat(path, &st) == 0);

    JS_FreeCString(ctx, path);

    return exists ? JS_TRUE : JS_FALSE;
}

// fs.readdirSync(path)
static JSValue js_fs_readdirSync(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "path is required");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }

    DIR* dir = opendir(path);
    if (!dir) {
        JS_FreeCString(ctx, path);
        return JS_ThrowTypeError(ctx, "ENOENT: no such file or directory");
    }

    JSValue arr = JS_NewArray(ctx);
    int i = 0;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        // . 과 .. 제외
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        JS_SetPropertyUint32(ctx, arr, i++, JS_NewString(ctx, entry->d_name));
    }

    closedir(dir);
    JS_FreeCString(ctx, path);

    return arr;
}

// fs.statSync(path)
static JSValue js_fs_statSync(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "path is required");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }

    struct stat st;
    if (stat(path, &st) != 0) {
        JS_FreeCString(ctx, path);
        return JS_ThrowTypeError(ctx, "ENOENT: no such file or directory");
    }

    JS_FreeCString(ctx, path);

    JSValue obj = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, obj, "size", JS_NewInt64(ctx, st.st_size));
    JS_SetPropertyStr(ctx, obj, "mode", JS_NewInt32(ctx, st.st_mode));
    JS_SetPropertyStr(ctx, obj, "uid", JS_NewInt32(ctx, st.st_uid));
    JS_SetPropertyStr(ctx, obj, "gid", JS_NewInt32(ctx, st.st_gid));
    JS_SetPropertyStr(ctx, obj, "mtime", JS_NewInt64(ctx, st.st_mtime * 1000));
    JS_SetPropertyStr(ctx, obj, "atime", JS_NewInt64(ctx, st.st_atime * 1000));
    JS_SetPropertyStr(ctx, obj, "ctime", JS_NewInt64(ctx, st.st_ctime * 1000));

    // isFile(), isDirectory() 메서드
    JS_SetPropertyStr(ctx, obj, "isFile",
        JS_NewBool(ctx, S_ISREG(st.st_mode)));
    JS_SetPropertyStr(ctx, obj, "isDirectory",
        JS_NewBool(ctx, S_ISDIR(st.st_mode)));
    JS_SetPropertyStr(ctx, obj, "isSymbolicLink",
        JS_NewBool(ctx, S_ISLNK(st.st_mode)));

    return obj;
}

// fs.unlinkSync(path)
static JSValue js_fs_unlinkSync(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "path is required");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }

    int result = unlink(path);
    JS_FreeCString(ctx, path);

    if (result != 0) {
        return JS_ThrowTypeError(ctx, "ENOENT: no such file or directory");
    }

    return JS_UNDEFINED;
}

// fs.mkdirSync(path)
static JSValue js_fs_mkdirSync(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "path is required");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }

    int result = mkdir(path, 0755);
    JS_FreeCString(ctx, path);

    if (result != 0 && errno != EEXIST) {
        return JS_ThrowTypeError(ctx, "EACCES: permission denied");
    }

    return JS_UNDEFINED;
}

// fs.rmdirSync(path)
static JSValue js_fs_rmdirSync(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "path is required");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }

    int result = rmdir(path);
    JS_FreeCString(ctx, path);

    if (result != 0) {
        return JS_ThrowTypeError(ctx, "ENOENT: directory not empty or not found");
    }

    return JS_UNDEFINED;
}

// fs.appendFileSync(path, data)
static JSValue js_fs_appendFileSync(JSContext* ctx,
                                     JSValueConst this_val,
                                     int argc, JSValueConst* argv) {
    if (argc < 2) {
        return JS_ThrowTypeError(ctx, "path and data are required");
    }

    const char* path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }

    size_t len;
    const char* data = JS_ToCStringLen(ctx, &len, argv[1]);
    if (!data) {
        JS_FreeCString(ctx, path);
        return JS_EXCEPTION;
    }

    FILE* f = fopen(path, "ab");
    if (!f) {
        JS_FreeCString(ctx, path);
        JS_FreeCString(ctx, data);
        return JS_ThrowTypeError(ctx, "EACCES: permission denied");
    }

    fwrite(data, 1, len, f);
    fclose(f);

    JS_FreeCString(ctx, path);
    JS_FreeCString(ctx, data);

    return JS_UNDEFINED;
}

// fs 모듈 생성
JSValue createFsModule(JSContext* ctx) {
    JSValue fs = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, fs, "readFileSync",
        JS_NewCFunction(ctx, js_fs_readFileSync, "readFileSync", 2));
    JS_SetPropertyStr(ctx, fs, "writeFileSync",
        JS_NewCFunction(ctx, js_fs_writeFileSync, "writeFileSync", 3));
    JS_SetPropertyStr(ctx, fs, "existsSync",
        JS_NewCFunction(ctx, js_fs_existsSync, "existsSync", 1));
    JS_SetPropertyStr(ctx, fs, "readdirSync",
        JS_NewCFunction(ctx, js_fs_readdirSync, "readdirSync", 1));
    JS_SetPropertyStr(ctx, fs, "statSync",
        JS_NewCFunction(ctx, js_fs_statSync, "statSync", 1));
    JS_SetPropertyStr(ctx, fs, "unlinkSync",
        JS_NewCFunction(ctx, js_fs_unlinkSync, "unlinkSync", 1));
    JS_SetPropertyStr(ctx, fs, "mkdirSync",
        JS_NewCFunction(ctx, js_fs_mkdirSync, "mkdirSync", 1));
    JS_SetPropertyStr(ctx, fs, "rmdirSync",
        JS_NewCFunction(ctx, js_fs_rmdirSync, "rmdirSync", 1));
    JS_SetPropertyStr(ctx, fs, "appendFileSync",
        JS_NewCFunction(ctx, js_fs_appendFileSync, "appendFileSync", 2));

    return fs;
}

} // namespace KimNode
