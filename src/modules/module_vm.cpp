/**
 * kim-node vm Module
 * 스크립트 격리 - 클론별 독립 실행 환경
 *
 * Node.js 호환 API:
 * - createContext(sandbox) - 격리된 컨텍스트 생성
 * - runInContext(code, context) - 컨텍스트에서 코드 실행
 * - runInNewContext(code, sandbox) - 새 컨텍스트에서 실행
 * - Script 클래스
 */
extern "C" {
    #include "quickjs.h"
}

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <memory>

namespace KimNode {

// ============================================================================
// Context 관리
// ============================================================================

struct VMContext {
    JSContext* ctx;
    JSRuntime* rt;  // 격리된 런타임 (메모리 제한용)
    bool ownsRuntime;
};

static std::vector<VMContext*> g_contexts;

// 컨텍스트 정리
static void freeVMContext(VMContext* vmctx) {
    if (vmctx) {
        if (vmctx->ctx) {
            JS_FreeContext(vmctx->ctx);
        }
        if (vmctx->ownsRuntime && vmctx->rt) {
            JS_FreeRuntime(vmctx->rt);
        }
        delete vmctx;
    }
}

// ============================================================================
// vm.createContext(sandbox)
// ============================================================================

static JSValue js_vm_createContext(JSContext* ctx,
                                    JSValueConst this_val,
                                    int argc, JSValueConst* argv) {
    (void)this_val;

    // 새 런타임 생성 (완전 격리)
    JSRuntime* rt = JS_NewRuntime();
    if (!rt) {
        return JS_ThrowTypeError(ctx, "Failed to create isolated runtime");
    }

    // 메모리 제한 (기본 64MB, 클론당)
    JS_SetMemoryLimit(rt, 64 * 1024 * 1024);

    // 새 컨텍스트 생성
    JSContext* newCtx = JS_NewContext(rt);
    if (!newCtx) {
        JS_FreeRuntime(rt);
        return JS_ThrowTypeError(ctx, "Failed to create context");
    }

    // sandbox 객체가 있으면 글로벌에 복사
    if (argc >= 1 && JS_IsObject(argv[0])) {
        JSValue global = JS_GetGlobalObject(newCtx);

        // sandbox의 속성들을 새 글로벌에 복사
        JSPropertyEnum* props;
        uint32_t propCount;
        if (JS_GetOwnPropertyNames(ctx, &props, &propCount, argv[0],
                                    JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) == 0) {
            for (uint32_t i = 0; i < propCount; i++) {
                const char* name = JS_AtomToCString(ctx, props[i].atom);
                if (name) {
                    JSValue val = JS_GetProperty(ctx, argv[0], props[i].atom);

                    // 값 직렬화 후 새 컨텍스트에서 역직렬화
                    // (간단한 값만 지원)
                    if (JS_IsNumber(val)) {
                        double num;
                        JS_ToFloat64(ctx, &num, val);
                        JS_SetPropertyStr(newCtx, global, name, JS_NewFloat64(newCtx, num));
                    } else if (JS_IsString(val)) {
                        const char* str = JS_ToCString(ctx, val);
                        if (str) {
                            JS_SetPropertyStr(newCtx, global, name, JS_NewString(newCtx, str));
                            JS_FreeCString(ctx, str);
                        }
                    } else if (JS_IsBool(val)) {
                        JS_SetPropertyStr(newCtx, global, name,
                            JS_NewBool(newCtx, JS_ToBool(ctx, val)));
                    } else if (JS_IsNull(val)) {
                        JS_SetPropertyStr(newCtx, global, name, JS_NULL);
                    } else if (JS_IsUndefined(val)) {
                        JS_SetPropertyStr(newCtx, global, name, JS_UNDEFINED);
                    }
                    // 복잡한 객체/함수는 현재 미지원

                    JS_FreeValue(ctx, val);
                    JS_FreeCString(ctx, name);
                }
                JS_FreeAtom(ctx, props[i].atom);
            }
            js_free(ctx, props);
        }

        JS_FreeValue(newCtx, global);
    }

    // VMContext 저장
    VMContext* vmctx = new VMContext();
    vmctx->ctx = newCtx;
    vmctx->rt = rt;
    vmctx->ownsRuntime = true;
    g_contexts.push_back(vmctx);

    // 컨텍스트 핸들 반환 (인덱스)
    JSValue handle = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, handle, "_vmContextId", JS_NewInt32(ctx, g_contexts.size() - 1));
    JS_SetPropertyStr(ctx, handle, "_isVMContext", JS_TRUE);

    return handle;
}

// ============================================================================
// vm.runInContext(code, context, options)
// ============================================================================

static JSValue js_vm_runInContext(JSContext* ctx,
                                   JSValueConst this_val,
                                   int argc, JSValueConst* argv) {
    (void)this_val;
    if (argc < 2) {
        return JS_ThrowTypeError(ctx, "runInContext requires code and context");
    }

    // 코드 가져오기
    const char* code = JS_ToCString(ctx, argv[0]);
    if (!code) {
        return JS_ThrowTypeError(ctx, "code must be a string");
    }

    // 컨텍스트 ID 가져오기
    JSValue idVal = JS_GetPropertyStr(ctx, argv[1], "_vmContextId");
    if (JS_IsUndefined(idVal)) {
        JS_FreeCString(ctx, code);
        return JS_ThrowTypeError(ctx, "Invalid context object");
    }

    int32_t ctxId;
    JS_ToInt32(ctx, &ctxId, idVal);
    JS_FreeValue(ctx, idVal);

    if (ctxId < 0 || (size_t)ctxId >= g_contexts.size() || !g_contexts[ctxId]) {
        JS_FreeCString(ctx, code);
        return JS_ThrowTypeError(ctx, "Context has been destroyed");
    }

    VMContext* vmctx = g_contexts[ctxId];

    // 파일명 옵션
    const char* filename = "<vm>";
    if (argc >= 3 && JS_IsObject(argv[2])) {
        JSValue fnVal = JS_GetPropertyStr(ctx, argv[2], "filename");
        if (JS_IsString(fnVal)) {
            filename = JS_ToCString(ctx, fnVal);
        }
        JS_FreeValue(ctx, fnVal);
    }

    // 격리된 컨텍스트에서 실행
    JSValue result = JS_Eval(vmctx->ctx, code, strlen(code), filename, JS_EVAL_TYPE_GLOBAL);
    JS_FreeCString(ctx, code);

    if (JS_IsException(result)) {
        // 에러를 호출 컨텍스트로 전파
        JSValue exc = JS_GetException(vmctx->ctx);
        const char* errStr = JS_ToCString(vmctx->ctx, exc);
        JS_FreeValue(vmctx->ctx, exc);

        JSValue err = JS_ThrowTypeError(ctx, "VM Error: %s", errStr ? errStr : "unknown");
        if (errStr) JS_FreeCString(vmctx->ctx, errStr);
        return err;
    }

    // 결과를 호출 컨텍스트로 변환 (간단한 값만)
    JSValue converted;
    if (JS_IsNumber(result)) {
        double num;
        JS_ToFloat64(vmctx->ctx, &num, result);
        converted = JS_NewFloat64(ctx, num);
    } else if (JS_IsString(result)) {
        const char* str = JS_ToCString(vmctx->ctx, result);
        converted = str ? JS_NewString(ctx, str) : JS_UNDEFINED;
        if (str) JS_FreeCString(vmctx->ctx, str);
    } else if (JS_IsBool(result)) {
        converted = JS_NewBool(ctx, JS_ToBool(vmctx->ctx, result));
    } else if (JS_IsNull(result)) {
        converted = JS_NULL;
    } else if (JS_IsUndefined(result)) {
        converted = JS_UNDEFINED;
    } else {
        // 복잡한 값은 문자열로 변환
        const char* str = JS_ToCString(vmctx->ctx, result);
        converted = str ? JS_NewString(ctx, str) : JS_NewString(ctx, "[object]");
        if (str) JS_FreeCString(vmctx->ctx, str);
    }

    JS_FreeValue(vmctx->ctx, result);
    return converted;
}

// ============================================================================
// vm.runInNewContext(code, sandbox, options)
// ============================================================================

static JSValue js_vm_runInNewContext(JSContext* ctx,
                                      JSValueConst this_val,
                                      int argc, JSValueConst* argv) {
    // 새 컨텍스트 생성
    JSValue contextArgs[1];
    if (argc >= 2) {
        contextArgs[0] = argv[1];
    } else {
        contextArgs[0] = JS_UNDEFINED;
    }

    JSValue vmContext = js_vm_createContext(ctx, this_val, 1, contextArgs);
    if (JS_IsException(vmContext)) {
        return vmContext;
    }

    // 코드 실행
    JSValue runArgs[3] = { argv[0], vmContext, argc >= 3 ? argv[2] : JS_UNDEFINED };
    JSValue result = js_vm_runInContext(ctx, this_val, 3, runArgs);

    // 컨텍스트 정리 (일회용)
    JSValue idVal = JS_GetPropertyStr(ctx, vmContext, "_vmContextId");
    int32_t ctxId;
    JS_ToInt32(ctx, &ctxId, idVal);
    JS_FreeValue(ctx, idVal);

    if (ctxId >= 0 && (size_t)ctxId < g_contexts.size() && g_contexts[ctxId]) {
        freeVMContext(g_contexts[ctxId]);
        g_contexts[ctxId] = nullptr;
    }

    JS_FreeValue(ctx, vmContext);
    return result;
}

// ============================================================================
// vm.isContext(obj)
// ============================================================================

static JSValue js_vm_isContext(JSContext* ctx,
                                JSValueConst this_val,
                                int argc, JSValueConst* argv) {
    (void)this_val;
    if (argc < 1) {
        return JS_FALSE;
    }

    JSValue isVm = JS_GetPropertyStr(ctx, argv[0], "_isVMContext");
    bool result = JS_ToBool(ctx, isVm);
    JS_FreeValue(ctx, isVm);

    return JS_NewBool(ctx, result);
}

// ============================================================================
// 모듈 생성
// ============================================================================

JSValue createVmModule(JSContext* ctx) {
    JSValue vm = JS_NewObject(ctx);

    JS_SetPropertyStr(ctx, vm, "createContext",
        JS_NewCFunction(ctx, js_vm_createContext, "createContext", 1));
    JS_SetPropertyStr(ctx, vm, "runInContext",
        JS_NewCFunction(ctx, js_vm_runInContext, "runInContext", 3));
    JS_SetPropertyStr(ctx, vm, "runInNewContext",
        JS_NewCFunction(ctx, js_vm_runInNewContext, "runInNewContext", 3));
    JS_SetPropertyStr(ctx, vm, "isContext",
        JS_NewCFunction(ctx, js_vm_isContext, "isContext", 1));

    return vm;
}

} // namespace KimNode
