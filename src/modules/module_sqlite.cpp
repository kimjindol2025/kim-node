/**
 * kim-node sqlite Module
 * 네이티브 SQLite3 바인딩
 *
 * better-sqlite3 대체 - 외부 의존 없음
 * 1억 규모 샤딩 시스템용
 */
extern "C" {
    #include "quickjs.h"
    #include <sqlite3.h>
}

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace KimNode {

// ============================================================================
// Database 클래스
// ============================================================================

static JSClassID js_sqlite_db_class_id = 0;
static JSClassID js_sqlite_stmt_class_id = 0;

struct SqliteDB {
    sqlite3* db;
    std::string filename;
    bool open;
};

struct SqliteStmt {
    sqlite3_stmt* stmt;
    SqliteDB* db;
    bool finalized;
};

// ============================================================================
// Statement 메서드
// ============================================================================

static void js_sqlite_stmt_finalizer(JSRuntime* rt, JSValue val) {
    SqliteStmt* stmt = (SqliteStmt*)JS_GetOpaque(val, js_sqlite_stmt_class_id);
    if (stmt) {
        if (!stmt->finalized && stmt->stmt) {
            sqlite3_finalize(stmt->stmt);
        }
        delete stmt;
    }
}

static JSClassDef js_sqlite_stmt_class = {
    "Statement",
    .finalizer = js_sqlite_stmt_finalizer,
};

// stmt.run(...params) - INSERT/UPDATE/DELETE
static JSValue js_stmt_run(JSContext* ctx,
                            JSValueConst this_val,
                            int argc, JSValueConst* argv) {
    SqliteStmt* stmt = (SqliteStmt*)JS_GetOpaque(this_val, js_sqlite_stmt_class_id);
    if (!stmt || !stmt->stmt || stmt->finalized) {
        return JS_ThrowTypeError(ctx, "Statement is not valid");
    }

    // 파라미터 바인딩
    sqlite3_reset(stmt->stmt);
    sqlite3_clear_bindings(stmt->stmt);

    for (int i = 0; i < argc; i++) {
        int idx = i + 1;

        if (JS_IsNull(argv[i]) || JS_IsUndefined(argv[i])) {
            sqlite3_bind_null(stmt->stmt, idx);
        } else if (JS_IsBool(argv[i])) {
            sqlite3_bind_int(stmt->stmt, idx, JS_ToBool(ctx, argv[i]) ? 1 : 0);
        } else if (JS_IsNumber(argv[i])) {
            double d;
            JS_ToFloat64(ctx, &d, argv[i]);
            // 정수 체크
            if (d == (int64_t)d) {
                sqlite3_bind_int64(stmt->stmt, idx, (int64_t)d);
            } else {
                sqlite3_bind_double(stmt->stmt, idx, d);
            }
        } else if (JS_IsString(argv[i])) {
            const char* str = JS_ToCString(ctx, argv[i]);
            sqlite3_bind_text(stmt->stmt, idx, str, -1, SQLITE_TRANSIENT);
            JS_FreeCString(ctx, str);
        } else {
            // 객체는 JSON으로 변환
            JSValue json = JS_JSONStringify(ctx, argv[i], JS_UNDEFINED, JS_UNDEFINED);
            const char* str = JS_ToCString(ctx, json);
            sqlite3_bind_text(stmt->stmt, idx, str, -1, SQLITE_TRANSIENT);
            JS_FreeCString(ctx, str);
            JS_FreeValue(ctx, json);
        }
    }

    // 실행
    int rc = sqlite3_step(stmt->stmt);
    if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
        return JS_ThrowTypeError(ctx, "SQLite error: %s", sqlite3_errmsg(stmt->db->db));
    }

    // 결과 객체
    JSValue result = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, result, "changes",
        JS_NewInt64(ctx, sqlite3_changes(stmt->db->db)));
    JS_SetPropertyStr(ctx, result, "lastInsertRowid",
        JS_NewInt64(ctx, sqlite3_last_insert_rowid(stmt->db->db)));

    return result;
}

// stmt.get(...params) - SELECT 단일 행
static JSValue js_stmt_get(JSContext* ctx,
                            JSValueConst this_val,
                            int argc, JSValueConst* argv) {
    SqliteStmt* stmt = (SqliteStmt*)JS_GetOpaque(this_val, js_sqlite_stmt_class_id);
    if (!stmt || !stmt->stmt || stmt->finalized) {
        return JS_ThrowTypeError(ctx, "Statement is not valid");
    }

    // 파라미터 바인딩
    sqlite3_reset(stmt->stmt);
    sqlite3_clear_bindings(stmt->stmt);

    for (int i = 0; i < argc; i++) {
        int idx = i + 1;
        if (JS_IsNull(argv[i]) || JS_IsUndefined(argv[i])) {
            sqlite3_bind_null(stmt->stmt, idx);
        } else if (JS_IsNumber(argv[i])) {
            double d;
            JS_ToFloat64(ctx, &d, argv[i]);
            if (d == (int64_t)d) {
                sqlite3_bind_int64(stmt->stmt, idx, (int64_t)d);
            } else {
                sqlite3_bind_double(stmt->stmt, idx, d);
            }
        } else {
            const char* str = JS_ToCString(ctx, argv[i]);
            sqlite3_bind_text(stmt->stmt, idx, str, -1, SQLITE_TRANSIENT);
            JS_FreeCString(ctx, str);
        }
    }

    // 실행
    int rc = sqlite3_step(stmt->stmt);
    if (rc == SQLITE_DONE) {
        return JS_UNDEFINED;  // 결과 없음
    }
    if (rc != SQLITE_ROW) {
        return JS_ThrowTypeError(ctx, "SQLite error: %s", sqlite3_errmsg(stmt->db->db));
    }

    // 결과 객체 생성
    JSValue row = JS_NewObject(ctx);
    int colCount = sqlite3_column_count(stmt->stmt);

    for (int i = 0; i < colCount; i++) {
        const char* colName = sqlite3_column_name(stmt->stmt, i);
        int colType = sqlite3_column_type(stmt->stmt, i);

        JSValue val;
        switch (colType) {
            case SQLITE_INTEGER:
                val = JS_NewInt64(ctx, sqlite3_column_int64(stmt->stmt, i));
                break;
            case SQLITE_FLOAT:
                val = JS_NewFloat64(ctx, sqlite3_column_double(stmt->stmt, i));
                break;
            case SQLITE_TEXT:
                val = JS_NewString(ctx, (const char*)sqlite3_column_text(stmt->stmt, i));
                break;
            case SQLITE_BLOB: {
                int len = sqlite3_column_bytes(stmt->stmt, i);
                const void* data = sqlite3_column_blob(stmt->stmt, i);
                // Blob은 문자열로 반환 (간소화)
                val = JS_NewStringLen(ctx, (const char*)data, len);
                break;
            }
            case SQLITE_NULL:
            default:
                val = JS_NULL;
                break;
        }

        JS_SetPropertyStr(ctx, row, colName, val);
    }

    return row;
}

// stmt.all(...params) - SELECT 모든 행
static JSValue js_stmt_all(JSContext* ctx,
                            JSValueConst this_val,
                            int argc, JSValueConst* argv) {
    SqliteStmt* stmt = (SqliteStmt*)JS_GetOpaque(this_val, js_sqlite_stmt_class_id);
    if (!stmt || !stmt->stmt || stmt->finalized) {
        return JS_ThrowTypeError(ctx, "Statement is not valid");
    }

    // 파라미터 바인딩
    sqlite3_reset(stmt->stmt);
    sqlite3_clear_bindings(stmt->stmt);

    for (int i = 0; i < argc; i++) {
        int idx = i + 1;
        if (JS_IsNull(argv[i]) || JS_IsUndefined(argv[i])) {
            sqlite3_bind_null(stmt->stmt, idx);
        } else if (JS_IsNumber(argv[i])) {
            double d;
            JS_ToFloat64(ctx, &d, argv[i]);
            if (d == (int64_t)d) {
                sqlite3_bind_int64(stmt->stmt, idx, (int64_t)d);
            } else {
                sqlite3_bind_double(stmt->stmt, idx, d);
            }
        } else {
            const char* str = JS_ToCString(ctx, argv[i]);
            sqlite3_bind_text(stmt->stmt, idx, str, -1, SQLITE_TRANSIENT);
            JS_FreeCString(ctx, str);
        }
    }

    // 결과 배열
    JSValue rows = JS_NewArray(ctx);
    int rowIdx = 0;
    int colCount = sqlite3_column_count(stmt->stmt);

    while (sqlite3_step(stmt->stmt) == SQLITE_ROW) {
        JSValue row = JS_NewObject(ctx);

        for (int i = 0; i < colCount; i++) {
            const char* colName = sqlite3_column_name(stmt->stmt, i);
            int colType = sqlite3_column_type(stmt->stmt, i);

            JSValue val;
            switch (colType) {
                case SQLITE_INTEGER:
                    val = JS_NewInt64(ctx, sqlite3_column_int64(stmt->stmt, i));
                    break;
                case SQLITE_FLOAT:
                    val = JS_NewFloat64(ctx, sqlite3_column_double(stmt->stmt, i));
                    break;
                case SQLITE_TEXT:
                    val = JS_NewString(ctx, (const char*)sqlite3_column_text(stmt->stmt, i));
                    break;
                case SQLITE_NULL:
                default:
                    val = JS_NULL;
                    break;
            }

            JS_SetPropertyStr(ctx, row, colName, val);
        }

        JS_SetPropertyUint32(ctx, rows, rowIdx++, row);
    }

    return rows;
}

// stmt.finalize()
static JSValue js_stmt_finalize(JSContext* ctx,
                                 JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
    SqliteStmt* stmt = (SqliteStmt*)JS_GetOpaque(this_val, js_sqlite_stmt_class_id);
    if (stmt && stmt->stmt && !stmt->finalized) {
        sqlite3_finalize(stmt->stmt);
        stmt->finalized = true;
    }
    return JS_UNDEFINED;
}

// ============================================================================
// Database 메서드
// ============================================================================

static void js_sqlite_db_finalizer(JSRuntime* rt, JSValue val) {
    SqliteDB* db = (SqliteDB*)JS_GetOpaque(val, js_sqlite_db_class_id);
    if (db) {
        if (db->open && db->db) {
            sqlite3_close(db->db);
        }
        delete db;
    }
}

static JSClassDef js_sqlite_db_class = {
    "Database",
    .finalizer = js_sqlite_db_finalizer,
};

// new Database(filename, options?)
static JSValue js_sqlite_db_constructor(JSContext* ctx,
                                         JSValueConst new_target,
                                         int argc, JSValueConst* argv) {
    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "Database requires a filename");
    }

    const char* filename = JS_ToCString(ctx, argv[0]);
    if (!filename) {
        return JS_EXCEPTION;
    }

    // 옵션 파싱
    bool readonly = false;
    bool create = true;

    if (argc >= 2 && JS_IsObject(argv[1])) {
        JSValue readonlyVal = JS_GetPropertyStr(ctx, argv[1], "readonly");
        if (JS_IsBool(readonlyVal)) {
            readonly = JS_ToBool(ctx, readonlyVal);
        }
        JS_FreeValue(ctx, readonlyVal);

        JSValue createVal = JS_GetPropertyStr(ctx, argv[1], "fileMustExist");
        if (JS_IsBool(createVal) && JS_ToBool(ctx, createVal)) {
            create = false;
        }
        JS_FreeValue(ctx, createVal);
    }

    // SQLite 열기
    int flags = readonly ? SQLITE_OPEN_READONLY :
                          (SQLITE_OPEN_READWRITE | (create ? SQLITE_OPEN_CREATE : 0));

    SqliteDB* db = new SqliteDB();
    db->filename = filename;
    db->open = false;

    int rc = sqlite3_open_v2(filename, &db->db, flags, nullptr);
    JS_FreeCString(ctx, filename);

    if (rc != SQLITE_OK) {
        const char* err = sqlite3_errmsg(db->db);
        std::string errMsg = "Failed to open database: ";
        errMsg += err;
        sqlite3_close(db->db);
        delete db;
        return JS_ThrowTypeError(ctx, "%s", errMsg.c_str());
    }

    db->open = true;

    // WAL 모드 기본 설정
    sqlite3_exec(db->db, "PRAGMA journal_mode = WAL", nullptr, nullptr, nullptr);
    sqlite3_exec(db->db, "PRAGMA synchronous = NORMAL", nullptr, nullptr, nullptr);

    // Database 객체 생성
    JSValue obj = JS_NewObjectClass(ctx, js_sqlite_db_class_id);
    JS_SetOpaque(obj, db);

    return obj;
}

// db.prepare(sql)
static JSValue js_db_prepare(JSContext* ctx,
                              JSValueConst this_val,
                              int argc, JSValueConst* argv) {
    SqliteDB* db = (SqliteDB*)JS_GetOpaque(this_val, js_sqlite_db_class_id);
    if (!db || !db->open) {
        return JS_ThrowTypeError(ctx, "Database is not open");
    }

    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "prepare requires SQL string");
    }

    const char* sql = JS_ToCString(ctx, argv[0]);
    if (!sql) {
        return JS_EXCEPTION;
    }

    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db->db, sql, -1, &stmt, nullptr);
    JS_FreeCString(ctx, sql);

    if (rc != SQLITE_OK) {
        return JS_ThrowTypeError(ctx, "SQLite prepare error: %s", sqlite3_errmsg(db->db));
    }

    // Statement 객체 생성
    SqliteStmt* stmtObj = new SqliteStmt();
    stmtObj->stmt = stmt;
    stmtObj->db = db;
    stmtObj->finalized = false;

    JSValue obj = JS_NewObjectClass(ctx, js_sqlite_stmt_class_id);
    JS_SetOpaque(obj, stmtObj);

    return obj;
}

// db.exec(sql)
static JSValue js_db_exec(JSContext* ctx,
                           JSValueConst this_val,
                           int argc, JSValueConst* argv) {
    SqliteDB* db = (SqliteDB*)JS_GetOpaque(this_val, js_sqlite_db_class_id);
    if (!db || !db->open) {
        return JS_ThrowTypeError(ctx, "Database is not open");
    }

    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "exec requires SQL string");
    }

    const char* sql = JS_ToCString(ctx, argv[0]);
    if (!sql) {
        return JS_EXCEPTION;
    }

    char* errMsg = nullptr;
    int rc = sqlite3_exec(db->db, sql, nullptr, nullptr, &errMsg);
    JS_FreeCString(ctx, sql);

    if (rc != SQLITE_OK) {
        std::string err = errMsg ? errMsg : "unknown error";
        if (errMsg) sqlite3_free(errMsg);
        return JS_ThrowTypeError(ctx, "SQLite exec error: %s", err.c_str());
    }

    return JS_DupValue(ctx, this_val);  // chaining
}

// db.pragma(pragma, simple?)
static JSValue js_db_pragma(JSContext* ctx,
                             JSValueConst this_val,
                             int argc, JSValueConst* argv) {
    SqliteDB* db = (SqliteDB*)JS_GetOpaque(this_val, js_sqlite_db_class_id);
    if (!db || !db->open) {
        return JS_ThrowTypeError(ctx, "Database is not open");
    }

    if (argc < 1) {
        return JS_ThrowTypeError(ctx, "pragma requires string");
    }

    const char* pragma = JS_ToCString(ctx, argv[0]);
    if (!pragma) {
        return JS_EXCEPTION;
    }

    std::string sql = "PRAGMA ";
    sql += pragma;

    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db->db, sql.c_str(), -1, &stmt, nullptr);
    JS_FreeCString(ctx, pragma);

    if (rc != SQLITE_OK) {
        return JS_ThrowTypeError(ctx, "SQLite pragma error: %s", sqlite3_errmsg(db->db));
    }

    // 결과 가져오기
    JSValue result = JS_UNDEFINED;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        int colType = sqlite3_column_type(stmt, 0);
        switch (colType) {
            case SQLITE_INTEGER:
                result = JS_NewInt64(ctx, sqlite3_column_int64(stmt, 0));
                break;
            case SQLITE_TEXT:
                result = JS_NewString(ctx, (const char*)sqlite3_column_text(stmt, 0));
                break;
            default:
                result = JS_NULL;
        }
    }

    sqlite3_finalize(stmt);
    return result;
}

// db.transaction(fn)
static JSValue js_db_transaction(JSContext* ctx,
                                  JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
    SqliteDB* db = (SqliteDB*)JS_GetOpaque(this_val, js_sqlite_db_class_id);
    if (!db || !db->open) {
        return JS_ThrowTypeError(ctx, "Database is not open");
    }

    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) {
        return JS_ThrowTypeError(ctx, "transaction requires a function");
    }

    // 트랜잭션 래퍼 함수 반환
    JSValue fn = JS_DupValue(ctx, argv[0]);
    JSValue dbVal = JS_DupValue(ctx, this_val);

    JSValue wrapper = JS_NewCFunction(ctx, [](JSContext* c, JSValueConst, int argc2, JSValueConst* argv2) -> JSValue {
        // 실제 구현은 클로저가 필요하므로 간소화
        return JS_UNDEFINED;
    }, "transactionWrapper", 0);

    // 간소화된 구현: 즉시 실행
    sqlite3_exec(db->db, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr);

    JSValue result = JS_Call(ctx, fn, JS_UNDEFINED, 0, nullptr);

    if (JS_IsException(result)) {
        sqlite3_exec(db->db, "ROLLBACK", nullptr, nullptr, nullptr);
        JS_FreeValue(ctx, fn);
        JS_FreeValue(ctx, dbVal);
        return result;
    }

    sqlite3_exec(db->db, "COMMIT", nullptr, nullptr, nullptr);

    JS_FreeValue(ctx, fn);
    JS_FreeValue(ctx, dbVal);
    JS_FreeValue(ctx, result);

    return wrapper;
}

// db.close()
static JSValue js_db_close(JSContext* ctx,
                            JSValueConst this_val,
                            int argc, JSValueConst* argv) {
    SqliteDB* db = (SqliteDB*)JS_GetOpaque(this_val, js_sqlite_db_class_id);
    if (db && db->open && db->db) {
        sqlite3_close(db->db);
        db->db = nullptr;
        db->open = false;
    }
    return JS_UNDEFINED;
}

// ============================================================================
// 모듈 생성
// ============================================================================

JSValue createSqliteModule(JSContext* ctx) {
    JSRuntime* rt = JS_GetRuntime(ctx);

    // Statement 클래스 등록
    JS_NewClassID(rt, &js_sqlite_stmt_class_id);
    JS_NewClass(rt, js_sqlite_stmt_class_id, &js_sqlite_stmt_class);

    JSValue stmtProto = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, stmtProto, "run",
        JS_NewCFunction(ctx, js_stmt_run, "run", 0));
    JS_SetPropertyStr(ctx, stmtProto, "get",
        JS_NewCFunction(ctx, js_stmt_get, "get", 0));
    JS_SetPropertyStr(ctx, stmtProto, "all",
        JS_NewCFunction(ctx, js_stmt_all, "all", 0));
    JS_SetPropertyStr(ctx, stmtProto, "finalize",
        JS_NewCFunction(ctx, js_stmt_finalize, "finalize", 0));
    JS_SetClassProto(ctx, js_sqlite_stmt_class_id, stmtProto);

    // Database 클래스 등록
    JS_NewClassID(rt, &js_sqlite_db_class_id);
    JS_NewClass(rt, js_sqlite_db_class_id, &js_sqlite_db_class);

    JSValue dbProto = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, dbProto, "prepare",
        JS_NewCFunction(ctx, js_db_prepare, "prepare", 1));
    JS_SetPropertyStr(ctx, dbProto, "exec",
        JS_NewCFunction(ctx, js_db_exec, "exec", 1));
    JS_SetPropertyStr(ctx, dbProto, "pragma",
        JS_NewCFunction(ctx, js_db_pragma, "pragma", 1));
    JS_SetPropertyStr(ctx, dbProto, "transaction",
        JS_NewCFunction(ctx, js_db_transaction, "transaction", 1));
    JS_SetPropertyStr(ctx, dbProto, "close",
        JS_NewCFunction(ctx, js_db_close, "close", 0));
    JS_SetClassProto(ctx, js_sqlite_db_class_id, dbProto);

    // 모듈 객체 = Database 생성자
    JSValue mod = JS_NewCFunction2(ctx, js_sqlite_db_constructor, "Database", 2,
                                    JS_CFUNC_constructor, 0);

    // 버전 정보
    JS_SetPropertyStr(ctx, mod, "version", JS_NewString(ctx, sqlite3_libversion()));

    return mod;
}

} // namespace KimNode
