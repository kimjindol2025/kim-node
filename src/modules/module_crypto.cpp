/**
 * kim-node crypto Module
 * 해시 및 암호화 함수
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <string>

namespace KimNode {

// ============== MD5 구현 ==============

static void md5_transform(uint32_t state[4], const uint8_t block[64]) {
    static const uint32_t K[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee,
        0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
        0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa,
        0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed,
        0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
        0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05,
        0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039,
        0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
        0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391
    };
    static const int S[64] = {
        7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
        5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
        4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
        6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21
    };

    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t M[16];

    for (int i = 0; i < 16; i++) {
        M[i] = block[i * 4] | (block[i * 4 + 1] << 8) |
               (block[i * 4 + 2] << 16) | (block[i * 4 + 3] << 24);
    }

    for (int i = 0; i < 64; i++) {
        uint32_t f, g;
        if (i < 16) {
            f = (b & c) | ((~b) & d);
            g = i;
        } else if (i < 32) {
            f = (d & b) | ((~d) & c);
            g = (5 * i + 1) % 16;
        } else if (i < 48) {
            f = b ^ c ^ d;
            g = (3 * i + 5) % 16;
        } else {
            f = c ^ (b | (~d));
            g = (7 * i) % 16;
        }
        uint32_t temp = d;
        d = c;
        c = b;
        uint32_t x = a + f + K[i] + M[g];
        b = b + ((x << S[i]) | (x >> (32 - S[i])));
        a = temp;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
}

static std::string md5(const std::string& input) {
    uint32_t state[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
    uint64_t bitLen = input.length() * 8;

    std::string msg = input;
    msg += (char)0x80;
    while ((msg.length() % 64) != 56) {
        msg += (char)0x00;
    }

    for (int i = 0; i < 8; i++) {
        msg += (char)((bitLen >> (i * 8)) & 0xff);
    }

    for (size_t i = 0; i < msg.length(); i += 64) {
        md5_transform(state, (const uint8_t*)&msg[i]);
    }

    char hex[33];
    for (int i = 0; i < 4; i++) {
        snprintf(hex + i * 8, 9, "%02x%02x%02x%02x",
                 state[i] & 0xff, (state[i] >> 8) & 0xff,
                 (state[i] >> 16) & 0xff, (state[i] >> 24) & 0xff);
    }
    hex[32] = 0;
    return hex;
}

// ============== SHA256 구현 ==============

static uint32_t sha256_rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
static uint32_t sha256_ch(uint32_t x, uint32_t y, uint32_t z) { return (x & y) ^ (~x & z); }
static uint32_t sha256_maj(uint32_t x, uint32_t y, uint32_t z) { return (x & y) ^ (x & z) ^ (y & z); }
static uint32_t sha256_ep0(uint32_t x) { return sha256_rotr(x, 2) ^ sha256_rotr(x, 13) ^ sha256_rotr(x, 22); }
static uint32_t sha256_ep1(uint32_t x) { return sha256_rotr(x, 6) ^ sha256_rotr(x, 11) ^ sha256_rotr(x, 25); }
static uint32_t sha256_sig0(uint32_t x) { return sha256_rotr(x, 7) ^ sha256_rotr(x, 18) ^ (x >> 3); }
static uint32_t sha256_sig1(uint32_t x) { return sha256_rotr(x, 17) ^ sha256_rotr(x, 19) ^ (x >> 10); }

static std::string sha256(const std::string& input) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    };

    uint32_t state[8] = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };

    uint64_t bitLen = input.length() * 8;
    std::string msg = input;
    msg += (char)0x80;
    while ((msg.length() % 64) != 56) {
        msg += (char)0x00;
    }
    for (int i = 7; i >= 0; i--) {
        msg += (char)((bitLen >> (i * 8)) & 0xff);
    }

    for (size_t chunk = 0; chunk < msg.length(); chunk += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; i++) {
            w[i] = ((uint8_t)msg[chunk + i * 4] << 24) |
                   ((uint8_t)msg[chunk + i * 4 + 1] << 16) |
                   ((uint8_t)msg[chunk + i * 4 + 2] << 8) |
                   ((uint8_t)msg[chunk + i * 4 + 3]);
        }
        for (int i = 16; i < 64; i++) {
            w[i] = sha256_sig1(w[i-2]) + w[i-7] + sha256_sig0(w[i-15]) + w[i-16];
        }

        uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
        uint32_t e = state[4], f = state[5], g = state[6], h = state[7];

        for (int i = 0; i < 64; i++) {
            uint32_t t1 = h + sha256_ep1(e) + sha256_ch(e, f, g) + K[i] + w[i];
            uint32_t t2 = sha256_ep0(a) + sha256_maj(a, b, c);
            h = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }

        state[0] += a; state[1] += b; state[2] += c; state[3] += d;
        state[4] += e; state[5] += f; state[6] += g; state[7] += h;
    }

    char hex[65];
    for (int i = 0; i < 8; i++) {
        snprintf(hex + i * 8, 9, "%08x", state[i]);
    }
    hex[64] = 0;
    return hex;
}

// ============== Hash 객체 ==============

struct HashContext {
    std::string algorithm;
    std::string data;
};

static JSClassID js_hash_class_id = 0;

static void js_hash_finalizer(JSRuntime* rt, JSValue val) {
    HashContext* ctx = (HashContext*)JS_GetOpaque(val, js_hash_class_id);
    if (ctx) {
        delete ctx;
    }
}

static JSClassDef js_hash_class = {
    "Hash",
    .finalizer = js_hash_finalizer,
};

// hash.update(data)
static JSValue js_hash_update(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1) return this_val;

    HashContext* hashCtx = (HashContext*)JS_GetOpaque(this_val, js_hash_class_id);
    if (!hashCtx) return JS_EXCEPTION;

    size_t len;
    const char* data = JS_ToCStringLen(ctx, &len, argv[0]);
    if (data) {
        hashCtx->data.append(data, len);
        JS_FreeCString(ctx, data);
    }

    return this_val;
}

// hash.digest(encoding?)
static JSValue js_hash_digest(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    HashContext* hashCtx = (HashContext*)JS_GetOpaque(this_val, js_hash_class_id);
    if (!hashCtx) return JS_EXCEPTION;

    std::string result;
    if (hashCtx->algorithm == "md5") {
        result = md5(hashCtx->data);
    } else if (hashCtx->algorithm == "sha256") {
        result = sha256(hashCtx->data);
    } else {
        return JS_ThrowTypeError(ctx, "Unsupported algorithm: %s", hashCtx->algorithm.c_str());
    }

    const char* encoding = "hex";
    if (argc >= 1) {
        encoding = JS_ToCString(ctx, argv[0]);
    }

    // hex는 이미 반환됨
    if (argc >= 1) JS_FreeCString(ctx, encoding);

    return JS_NewString(ctx, result.c_str());
}

// crypto.createHash(algorithm)
static JSValue js_createHash(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "algorithm required");
    }

    const char* algorithm = JS_ToCString(ctx, argv[0]);
    if (!algorithm) return JS_EXCEPTION;

    // 클래스 등록
    if (js_hash_class_id == 0) {
        JS_NewClassID(JS_GetRuntime(ctx), &js_hash_class_id);
        JS_NewClass(JS_GetRuntime(ctx), js_hash_class_id, &js_hash_class);
    }

    JSValue hash = JS_NewObjectClass(ctx, js_hash_class_id);
    HashContext* hashCtx = new HashContext();
    hashCtx->algorithm = algorithm;
    JS_SetOpaque(hash, hashCtx);

    JS_FreeCString(ctx, algorithm);

    JS_SetPropertyStr(ctx, hash, "update",
        JS_NewCFunction(ctx, js_hash_update, "update", 1));
    JS_SetPropertyStr(ctx, hash, "digest",
        JS_NewCFunction(ctx, js_hash_digest, "digest", 1));

    return hash;
}

// crypto.randomBytes(size)
static JSValue js_randomBytes(JSContext* ctx,
                               JSValueConst this_val,
                               int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "size required");
    }

    int32_t size;
    JS_ToInt32(ctx, &size, argv[0]);
    if (size <= 0) return JS_EXCEPTION;

    // /dev/urandom에서 읽기
    FILE* f = fopen("/dev/urandom", "rb");
    if (!f) {
        return JS_ThrowTypeError(ctx, "Cannot open /dev/urandom");
    }

    uint8_t* buf = (uint8_t*)malloc(size);
    size_t read = fread(buf, 1, size, f);
    fclose(f);

    if (read != (size_t)size) {
        free(buf);
        return JS_ThrowTypeError(ctx, "Failed to read random bytes");
    }

    // hex 문자열로 반환 (간단한 구현)
    std::string hex;
    hex.reserve(size * 2);
    for (int i = 0; i < size; i++) {
        char tmp[3];
        snprintf(tmp, 3, "%02x", buf[i]);
        hex += tmp;
    }
    free(buf);

    // Buffer 대신 문자열 반환 (간단한 구현)
    JSValue result = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, result, "toString",
        JS_NewCFunction(ctx, [](JSContext* c, JSValueConst t, int, JSValueConst*) -> JSValue {
            JSValue hex = JS_GetPropertyStr(c, t, "_hex");
            return hex;
        }, "toString", 0));
    JS_SetPropertyStr(ctx, result, "_hex", JS_NewString(ctx, hex.c_str()));

    return result;
}

// crypto.randomUUID()
static JSValue js_randomUUID(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    uint8_t buf[16];

    FILE* f = fopen("/dev/urandom", "rb");
    if (!f || fread(buf, 1, 16, f) != 16) {
        if (f) fclose(f);
        return JS_ThrowTypeError(ctx, "Failed to generate UUID");
    }
    fclose(f);

    // UUID v4 형식
    buf[6] = (buf[6] & 0x0f) | 0x40;  // Version 4
    buf[8] = (buf[8] & 0x3f) | 0x80;  // Variant

    char uuid[37];
    snprintf(uuid, 37, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
             buf[0], buf[1], buf[2], buf[3],
             buf[4], buf[5],
             buf[6], buf[7],
             buf[8], buf[9],
             buf[10], buf[11], buf[12], buf[13], buf[14], buf[15]);

    return JS_NewString(ctx, uuid);
}

// crypto 모듈 생성
JSValue createCryptoModule(JSContext* ctx) {
    JSValue crypto = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, crypto, "createHash",
        JS_NewCFunction(ctx, js_createHash, "createHash", 1));
    JS_SetPropertyStr(ctx, crypto, "randomBytes",
        JS_NewCFunction(ctx, js_randomBytes, "randomBytes", 1));
    JS_SetPropertyStr(ctx, crypto, "randomUUID",
        JS_NewCFunction(ctx, js_randomUUID, "randomUUID", 0));

    return crypto;
}

} // namespace KimNode
