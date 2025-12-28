/**
 * kim-node zlib Module
 * 데이터 압축/해제 - 로그 폭주 방지
 *
 * Node.js 호환 API:
 * - gzipSync(buffer) / gunzipSync(buffer)
 * - deflateSync(buffer) / inflateSync(buffer)
 * - createGzip() / createGunzip() (스트림)
 */
extern "C" {
    #include "quickjs.h"
}

#include <zlib.h>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace KimNode {

// ============================================================================
// 동기 압축/해제
// ============================================================================

// gzipSync - gzip 압축
static JSValue js_zlib_gzipSync(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    (void)this_val;
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "gzipSync requires data argument");
    }

    size_t len;
    uint8_t* data = JS_GetArrayBuffer(ctx, &len, argv[0]);

    // 문자열도 지원
    const char* str = nullptr;
    if (!data) {
        str = JS_ToCStringLen(ctx, &len, argv[0]);
        if (!str) {
            return JS_ThrowTypeError(ctx, "gzipSync requires Buffer or string");
        }
        data = (uint8_t*)str;
    }

    // 압축 버퍼 (최대 크기 추정)
    uLongf compLen = compressBound(len) + 32;  // gzip 헤더/푸터 여유
    std::vector<uint8_t> compressed(compLen);

    // gzip 압축
    z_stream strm = {};
    strm.next_in = data;
    strm.avail_in = len;
    strm.next_out = compressed.data();
    strm.avail_out = compLen;

    // windowBits 15 + 16 = gzip format
    if (deflateInit2(&strm, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        if (str) JS_FreeCString(ctx, str);
        return JS_ThrowTypeError(ctx, "gzip init failed");
    }

    int ret = deflate(&strm, Z_FINISH);
    deflateEnd(&strm);

    if (str) JS_FreeCString(ctx, str);

    if (ret != Z_STREAM_END) {
        return JS_ThrowTypeError(ctx, "gzip compression failed");
    }

    // 결과 ArrayBuffer 생성
    size_t resultLen = strm.total_out;
    JSValue result = JS_NewArrayBufferCopy(ctx, compressed.data(), resultLen);
    return result;
}

// gunzipSync - gzip 해제
static JSValue js_zlib_gunzipSync(JSContext* ctx,
                                   JSValueConst this_val,
                                   int argc, JSValueConst* argv) {
    (void)this_val;
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "gunzipSync requires data argument");
    }

    size_t len;
    uint8_t* data = JS_GetArrayBuffer(ctx, &len, argv[0]);
    if (!data) {
        return JS_ThrowTypeError(ctx, "gunzipSync requires Buffer");
    }

    // 해제 버퍼 (동적 확장)
    std::vector<uint8_t> decompressed;
    decompressed.resize(len * 4);  // 초기 추정

    z_stream strm = {};
    strm.next_in = data;
    strm.avail_in = len;
    strm.next_out = decompressed.data();
    strm.avail_out = decompressed.size();

    // windowBits 15 + 16 = gzip format
    if (inflateInit2(&strm, 15 + 16) != Z_OK) {
        return JS_ThrowTypeError(ctx, "gunzip init failed");
    }

    int ret;
    size_t totalOut = 0;

    while (true) {
        ret = inflate(&strm, Z_NO_FLUSH);

        if (ret == Z_STREAM_END) {
            totalOut = strm.total_out;
            break;
        }

        if (ret != Z_OK && ret != Z_BUF_ERROR) {
            inflateEnd(&strm);
            return JS_ThrowTypeError(ctx, "gunzip decompression failed");
        }

        // 버퍼 확장 필요
        if (strm.avail_out == 0) {
            size_t oldSize = decompressed.size();
            decompressed.resize(oldSize * 2);
            strm.next_out = decompressed.data() + oldSize;
            strm.avail_out = oldSize;
        }
    }

    inflateEnd(&strm);

    JSValue result = JS_NewArrayBufferCopy(ctx, decompressed.data(), totalOut);
    return result;
}

// deflateSync - raw deflate 압축
static JSValue js_zlib_deflateSync(JSContext* ctx,
                                    JSValueConst this_val,
                                    int argc, JSValueConst* argv) {
    (void)this_val;
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "deflateSync requires data argument");
    }

    size_t len;
    uint8_t* data = JS_GetArrayBuffer(ctx, &len, argv[0]);

    const char* str = nullptr;
    if (!data) {
        str = JS_ToCStringLen(ctx, &len, argv[0]);
        if (!str) {
            return JS_ThrowTypeError(ctx, "deflateSync requires Buffer or string");
        }
        data = (uint8_t*)str;
    }

    uLongf compLen = compressBound(len);
    std::vector<uint8_t> compressed(compLen);

    int ret = compress2(compressed.data(), &compLen, data, len, Z_DEFAULT_COMPRESSION);

    if (str) JS_FreeCString(ctx, str);

    if (ret != Z_OK) {
        return JS_ThrowTypeError(ctx, "deflate compression failed");
    }

    JSValue result = JS_NewArrayBufferCopy(ctx, compressed.data(), compLen);
    return result;
}

// inflateSync - raw deflate 해제
static JSValue js_zlib_inflateSync(JSContext* ctx,
                                    JSValueConst this_val,
                                    int argc, JSValueConst* argv) {
    (void)this_val;
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "inflateSync requires data argument");
    }

    size_t len;
    uint8_t* data = JS_GetArrayBuffer(ctx, &len, argv[0]);
    if (!data) {
        return JS_ThrowTypeError(ctx, "inflateSync requires Buffer");
    }

    // 해제 버퍼
    std::vector<uint8_t> decompressed;
    uLongf destLen = len * 4;

    int ret;
    do {
        decompressed.resize(destLen);
        uLongf actualLen = destLen;
        ret = uncompress(decompressed.data(), &actualLen, data, len);

        if (ret == Z_OK) {
            destLen = actualLen;
            break;
        } else if (ret == Z_BUF_ERROR) {
            destLen *= 2;  // 버퍼 확장
        } else {
            return JS_ThrowTypeError(ctx, "inflate decompression failed");
        }
    } while (ret == Z_BUF_ERROR && destLen < 1024 * 1024 * 100);  // 최대 100MB

    JSValue result = JS_NewArrayBufferCopy(ctx, decompressed.data(), destLen);
    return result;
}

// ============================================================================
// 유틸리티
// ============================================================================

// crc32
static JSValue js_zlib_crc32(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    (void)this_val;
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "crc32 requires data argument");
    }

    size_t len;
    uint8_t* data = JS_GetArrayBuffer(ctx, &len, argv[0]);

    const char* str = nullptr;
    if (!data) {
        str = JS_ToCStringLen(ctx, &len, argv[0]);
        if (!str) {
            return JS_ThrowTypeError(ctx, "crc32 requires Buffer or string");
        }
        data = (uint8_t*)str;
    }

    uLong crc = crc32(0L, Z_NULL, 0);
    crc = ::crc32(crc, data, len);

    if (str) JS_FreeCString(ctx, str);

    return JS_NewUint32(ctx, crc);
}

// ============================================================================
// 모듈 생성
// ============================================================================

JSValue createZlibModule(JSContext* ctx) {
    JSValue zlib = JS_NewObject(ctx);

    // 동기 압축/해제
    JS_SetPropertyStr(ctx, zlib, "gzipSync",
        JS_NewCFunction(ctx, js_zlib_gzipSync, "gzipSync", 1));
    JS_SetPropertyStr(ctx, zlib, "gunzipSync",
        JS_NewCFunction(ctx, js_zlib_gunzipSync, "gunzipSync", 1));
    JS_SetPropertyStr(ctx, zlib, "deflateSync",
        JS_NewCFunction(ctx, js_zlib_deflateSync, "deflateSync", 1));
    JS_SetPropertyStr(ctx, zlib, "inflateSync",
        JS_NewCFunction(ctx, js_zlib_inflateSync, "inflateSync", 1));

    // 유틸
    JS_SetPropertyStr(ctx, zlib, "crc32",
        JS_NewCFunction(ctx, js_zlib_crc32, "crc32", 1));

    // 상수
    JS_SetPropertyStr(ctx, zlib, "Z_NO_COMPRESSION", JS_NewInt32(ctx, Z_NO_COMPRESSION));
    JS_SetPropertyStr(ctx, zlib, "Z_BEST_SPEED", JS_NewInt32(ctx, Z_BEST_SPEED));
    JS_SetPropertyStr(ctx, zlib, "Z_BEST_COMPRESSION", JS_NewInt32(ctx, Z_BEST_COMPRESSION));
    JS_SetPropertyStr(ctx, zlib, "Z_DEFAULT_COMPRESSION", JS_NewInt32(ctx, Z_DEFAULT_COMPRESSION));

    return zlib;
}

} // namespace KimNode
