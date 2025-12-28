/**
 * kim-node Buffer Module
 * 바이너리 데이터 처리
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>

namespace KimNode {

// Buffer 데이터 저장용 클래스 ID
static JSClassID js_buffer_class_id = 0;

// Buffer 데이터 구조
struct BufferData {
    uint8_t* data;
    size_t length;
};

// Buffer finalizer
static void js_buffer_finalizer(JSRuntime* rt, JSValue val) {
    BufferData* buf = (BufferData*)JS_GetOpaque(val, js_buffer_class_id);
    if (buf) {
        if (buf->data) free(buf->data);
        js_free_rt(rt, buf);
    }
}

// Buffer 클래스 정의
static JSClassDef js_buffer_class = {
    "Buffer",
    .finalizer = js_buffer_finalizer,
};

// Buffer.length getter
static JSValue js_buffer_get_length(JSContext* ctx,
                                     JSValueConst this_val) {
    BufferData* buf = (BufferData*)JS_GetOpaque(this_val, js_buffer_class_id);
    if (!buf) return JS_EXCEPTION;
    return JS_NewInt32(ctx, buf->length);
}

// Buffer.toString(encoding)
static JSValue js_buffer_toString(JSContext* ctx,
                                   JSValueConst this_val,
                                   int argc, JSValueConst* argv) {
    BufferData* buf = (BufferData*)JS_GetOpaque(this_val, js_buffer_class_id);
    if (!buf) return JS_EXCEPTION;

    const char* encoding = "utf8";
    if (argc >= 1) {
        encoding = JS_ToCString(ctx, argv[0]);
    }

    // hex 인코딩
    if (strcmp(encoding, "hex") == 0) {
        std::string hex;
        hex.reserve(buf->length * 2);
        for (size_t i = 0; i < buf->length; i++) {
            char tmp[3];
            snprintf(tmp, 3, "%02x", buf->data[i]);
            hex += tmp;
        }
        if (argc >= 1) JS_FreeCString(ctx, encoding);
        return JS_NewString(ctx, hex.c_str());
    }

    // base64 인코딩
    if (strcmp(encoding, "base64") == 0) {
        static const char* b64chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string b64;
        for (size_t i = 0; i < buf->length; i += 3) {
            int n = buf->data[i] << 16;
            if (i + 1 < buf->length) n |= buf->data[i + 1] << 8;
            if (i + 2 < buf->length) n |= buf->data[i + 2];

            b64 += b64chars[(n >> 18) & 0x3F];
            b64 += b64chars[(n >> 12) & 0x3F];
            b64 += (i + 1 < buf->length) ? b64chars[(n >> 6) & 0x3F] : '=';
            b64 += (i + 2 < buf->length) ? b64chars[n & 0x3F] : '=';
        }
        if (argc >= 1) JS_FreeCString(ctx, encoding);
        return JS_NewString(ctx, b64.c_str());
    }

    // UTF-8 기본
    if (argc >= 1) JS_FreeCString(ctx, encoding);
    return JS_NewStringLen(ctx, (const char*)buf->data, buf->length);
}

// Buffer.write(string, offset?, length?, encoding?)
static JSValue js_buffer_write(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1) return JS_NewInt32(ctx, 0);

    BufferData* buf = (BufferData*)JS_GetOpaque(this_val, js_buffer_class_id);
    if (!buf) return JS_EXCEPTION;

    size_t strLen;
    const char* str = JS_ToCStringLen(ctx, &strLen, argv[0]);
    if (!str) return JS_NewInt32(ctx, 0);

    int32_t offset = 0;
    if (argc >= 2) JS_ToInt32(ctx, &offset, argv[1]);

    size_t maxLen = buf->length - offset;
    size_t writeLen = strLen < maxLen ? strLen : maxLen;

    if (offset >= 0 && (size_t)offset < buf->length) {
        memcpy(buf->data + offset, str, writeLen);
    }

    JS_FreeCString(ctx, str);
    return JS_NewInt32(ctx, writeLen);
}

// Buffer.slice(start, end)
static JSValue js_buffer_slice(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    BufferData* buf = (BufferData*)JS_GetOpaque(this_val, js_buffer_class_id);
    if (!buf) return JS_EXCEPTION;

    int32_t start = 0, end = buf->length;
    if (argc >= 1) JS_ToInt32(ctx, &start, argv[0]);
    if (argc >= 2) JS_ToInt32(ctx, &end, argv[1]);

    if (start < 0) start = 0;
    if (end > (int32_t)buf->length) end = buf->length;
    if (start > end) start = end;

    size_t newLen = end - start;

    // 새 Buffer 생성
    JSValue newBuf = JS_NewObjectClass(ctx, js_buffer_class_id);
    BufferData* newData = (BufferData*)js_mallocz(ctx, sizeof(BufferData));
    newData->length = newLen;
    newData->data = (uint8_t*)malloc(newLen);
    memcpy(newData->data, buf->data + start, newLen);
    JS_SetOpaque(newBuf, newData);

    // 메서드 추가
    JS_SetPropertyStr(ctx, newBuf, "toString",
        JS_NewCFunction(ctx, js_buffer_toString, "toString", 1));
    JS_SetPropertyStr(ctx, newBuf, "write",
        JS_NewCFunction(ctx, js_buffer_write, "write", 4));
    JS_SetPropertyStr(ctx, newBuf, "slice",
        JS_NewCFunction(ctx, js_buffer_slice, "slice", 2));

    JSValue lengthGetter = JS_NewCFunction(ctx, (JSCFunction*)js_buffer_get_length, "length", 0);
    JSAtom lengthAtom = JS_NewAtom(ctx, "length");
    JS_DefinePropertyGetSet(ctx, newBuf, lengthAtom, lengthGetter, JS_UNDEFINED, JS_PROP_HAS_GET);
    JS_FreeAtom(ctx, lengthAtom);

    return newBuf;
}

// Buffer.copy(target, targetStart, sourceStart, sourceEnd)
static JSValue js_buffer_copy(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1) return JS_NewInt32(ctx, 0);

    BufferData* src = (BufferData*)JS_GetOpaque(this_val, js_buffer_class_id);
    BufferData* dst = (BufferData*)JS_GetOpaque(argv[0], js_buffer_class_id);
    if (!src || !dst) return JS_EXCEPTION;

    int32_t targetStart = 0, sourceStart = 0, sourceEnd = src->length;
    if (argc >= 2) JS_ToInt32(ctx, &targetStart, argv[1]);
    if (argc >= 3) JS_ToInt32(ctx, &sourceStart, argv[2]);
    if (argc >= 4) JS_ToInt32(ctx, &sourceEnd, argv[3]);

    size_t copyLen = sourceEnd - sourceStart;
    if (targetStart + copyLen > dst->length) {
        copyLen = dst->length - targetStart;
    }

    memcpy(dst->data + targetStart, src->data + sourceStart, copyLen);
    return JS_NewInt32(ctx, copyLen);
}

// Buffer 객체 생성 헬퍼
static JSValue createBufferObject(JSContext* ctx, uint8_t* data, size_t length) {
    if (js_buffer_class_id == 0) {
        JS_NewClassID(JS_GetRuntime(ctx), &js_buffer_class_id);
        JS_NewClass(JS_GetRuntime(ctx), js_buffer_class_id, &js_buffer_class);
    }

    JSValue buf = JS_NewObjectClass(ctx, js_buffer_class_id);
    BufferData* bufData = (BufferData*)js_mallocz(ctx, sizeof(BufferData));
    bufData->length = length;
    bufData->data = data;
    JS_SetOpaque(buf, bufData);

    // 메서드 추가
    JS_SetPropertyStr(ctx, buf, "toString",
        JS_NewCFunction(ctx, js_buffer_toString, "toString", 1));
    JS_SetPropertyStr(ctx, buf, "write",
        JS_NewCFunction(ctx, js_buffer_write, "write", 4));
    JS_SetPropertyStr(ctx, buf, "slice",
        JS_NewCFunction(ctx, js_buffer_slice, "slice", 2));
    JS_SetPropertyStr(ctx, buf, "copy",
        JS_NewCFunction(ctx, js_buffer_copy, "copy", 4));

    // length 프로퍼티
    JSValue lengthGetter = JS_NewCFunction(ctx, (JSCFunction*)js_buffer_get_length, "length", 0);
    JSAtom lengthAtom = JS_NewAtom(ctx, "length");
    JS_DefinePropertyGetSet(ctx, buf, lengthAtom, lengthGetter, JS_UNDEFINED, JS_PROP_HAS_GET);
    JS_FreeAtom(ctx, lengthAtom);

    return buf;
}

// Buffer.alloc(size, fill?, encoding?)
static JSValue js_buffer_alloc(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    if (argc < 1) return JS_EXCEPTION;

    int32_t size;
    JS_ToInt32(ctx, &size, argv[0]);
    if (size < 0) size = 0;

    uint8_t* data = (uint8_t*)calloc(size, 1);

    // fill 처리
    if (argc >= 2) {
        if (JS_IsNumber(argv[1])) {
            int32_t fill;
            JS_ToInt32(ctx, &fill, argv[1]);
            memset(data, fill & 0xFF, size);
        } else if (JS_IsString(argv[1])) {
            const char* fill = JS_ToCString(ctx, argv[1]);
            if (fill && strlen(fill) > 0) {
                for (int i = 0; i < size; i++) {
                    data[i] = fill[i % strlen(fill)];
                }
            }
            if (fill) JS_FreeCString(ctx, fill);
        }
    }

    return createBufferObject(ctx, data, size);
}

// Buffer.from(data, encoding?)
static JSValue js_buffer_from(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1) return JS_EXCEPTION;

    // 문자열
    if (JS_IsString(argv[0])) {
        size_t len;
        const char* str = JS_ToCStringLen(ctx, &len, argv[0]);
        if (!str) return JS_EXCEPTION;

        const char* encoding = "utf8";
        if (argc >= 2) encoding = JS_ToCString(ctx, argv[1]);

        uint8_t* data;
        size_t dataLen;

        if (strcmp(encoding, "hex") == 0) {
            dataLen = len / 2;
            data = (uint8_t*)malloc(dataLen);
            for (size_t i = 0; i < dataLen; i++) {
                unsigned int val;
                sscanf(str + i * 2, "%2x", &val);
                data[i] = val;
            }
        } else {
            // UTF-8
            dataLen = len;
            data = (uint8_t*)malloc(dataLen);
            memcpy(data, str, dataLen);
        }

        JS_FreeCString(ctx, str);
        if (argc >= 2) JS_FreeCString(ctx, encoding);

        return createBufferObject(ctx, data, dataLen);
    }

    // 배열
    if (JS_IsArray(argv[0])) {
        uint32_t len;
        JSValue lenVal = JS_GetPropertyStr(ctx, argv[0], "length");
        JS_ToUint32(ctx, &len, lenVal);
        JS_FreeValue(ctx, lenVal);

        uint8_t* data = (uint8_t*)malloc(len);
        for (uint32_t i = 0; i < len; i++) {
            JSValue elem = JS_GetPropertyUint32(ctx, argv[0], i);
            int32_t val;
            JS_ToInt32(ctx, &val, elem);
            data[i] = val & 0xFF;
            JS_FreeValue(ctx, elem);
        }

        return createBufferObject(ctx, data, len);
    }

    return JS_EXCEPTION;
}

// Buffer.concat(list, totalLength?)
static JSValue js_buffer_concat(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    if (argc < 1 || !JS_IsArray(argv[0])) return JS_EXCEPTION;

    uint32_t listLen;
    JSValue lenVal = JS_GetPropertyStr(ctx, argv[0], "length");
    JS_ToUint32(ctx, &listLen, lenVal);
    JS_FreeValue(ctx, lenVal);

    // 전체 길이 계산
    size_t totalLen = 0;
    for (uint32_t i = 0; i < listLen; i++) {
        JSValue buf = JS_GetPropertyUint32(ctx, argv[0], i);
        BufferData* data = (BufferData*)JS_GetOpaque(buf, js_buffer_class_id);
        if (data) totalLen += data->length;
        JS_FreeValue(ctx, buf);
    }

    // 데이터 복사
    uint8_t* data = (uint8_t*)malloc(totalLen);
    size_t offset = 0;
    for (uint32_t i = 0; i < listLen; i++) {
        JSValue buf = JS_GetPropertyUint32(ctx, argv[0], i);
        BufferData* bufData = (BufferData*)JS_GetOpaque(buf, js_buffer_class_id);
        if (bufData) {
            memcpy(data + offset, bufData->data, bufData->length);
            offset += bufData->length;
        }
        JS_FreeValue(ctx, buf);
    }

    return createBufferObject(ctx, data, totalLen);
}

// Buffer.isBuffer(obj)
static JSValue js_buffer_isBuffer(JSContext* ctx,
                                   JSValueConst this_val,
                                   int argc, JSValueConst* argv) {
    if (argc < 1) return JS_FALSE;
    BufferData* data = (BufferData*)JS_GetOpaque(argv[0], js_buffer_class_id);
    return data ? JS_TRUE : JS_FALSE;
}

// buffer 모듈 생성
JSValue createBufferModule(JSContext* ctx) {
    // 클래스 등록
    if (js_buffer_class_id == 0) {
        JS_NewClassID(JS_GetRuntime(ctx), &js_buffer_class_id);
        JS_NewClass(JS_GetRuntime(ctx), js_buffer_class_id, &js_buffer_class);
    }

    JSValue buffer = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, buffer, "alloc",
        JS_NewCFunction(ctx, js_buffer_alloc, "alloc", 3));
    JS_SetPropertyStr(ctx, buffer, "from",
        JS_NewCFunction(ctx, js_buffer_from, "from", 2));
    JS_SetPropertyStr(ctx, buffer, "concat",
        JS_NewCFunction(ctx, js_buffer_concat, "concat", 2));
    JS_SetPropertyStr(ctx, buffer, "isBuffer",
        JS_NewCFunction(ctx, js_buffer_isBuffer, "isBuffer", 1));

    // Buffer 클래스도 노출
    JS_SetPropertyStr(ctx, buffer, "Buffer", JS_DupValue(ctx, buffer));

    return buffer;
}

} // namespace KimNode
