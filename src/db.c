#include "db.h"
#include "input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ExitCode db_open_and_init(const char *db_path, const char *schema_path, sqlite3 **db_out) {
    if (!db_path || !schema_path || !db_out) return EXIT_DB_ERROR;
    *db_out = NULL;

    sqlite3 *db = NULL;
    if (sqlite3_open(db_path, &db) != SQLITE_OK) {
        fprintf(stderr, "[ERROR DB] No se pudo abrir SQLite (%s): %s\n",
                db_path, db ? sqlite3_errmsg(db) : "sin memoria");
        if (db) sqlite3_close(db);
        return EXIT_DB_ERROR;
    }

    char *err_msg = NULL;
    if (sqlite3_exec(db, "PRAGMA foreign_keys = ON;", NULL, NULL, &err_msg) != SQLITE_OK) {
        fprintf(stderr, "[ERROR DB] Fallo PRAGMA foreign_keys: %s\n", err_msg);
        sqlite3_free(err_msg);
        sqlite3_close(db);
        return EXIT_DB_ERROR;
    }

    char *schema_sql = NULL;
    if (input_read_file(schema_path, &schema_sql) != EXIT_OK) {
        fprintf(stderr, "[ERROR DB] No se pudo leer esquema SQL: %s\n", schema_path);
        sqlite3_close(db);
        return EXIT_DB_ERROR;
    }

    if (sqlite3_exec(db, schema_sql, NULL, NULL, &err_msg) != SQLITE_OK) {
        fprintf(stderr, "[ERROR DB] Error aplicando schema.sql: %s\n", err_msg);
        sqlite3_free(err_msg);
        free(schema_sql);
        sqlite3_close(db);
        return EXIT_DB_ERROR;
    }

    free(schema_sql);
    *db_out = db;
    return EXIT_OK;
}

ExitCode db_upsert_asset(sqlite3 *db, const AssetRecord *rec, bool verbose) {
    if (!db || !rec) return EXIT_DB_ERROR;

    /* 1. Verificar si el asset_uri ya existe */
    const char *sql_select = "SELECT id, meta_payload FROM assets WHERE asset_uri = ?;";
    sqlite3_stmt *stmt_sel = NULL;

    if (sqlite3_prepare_v2(db, sql_select, -1, &stmt_sel, NULL) != SQLITE_OK) {
        fprintf(stderr, "[ERROR DB] Error preparando SELECT: %s\n", sqlite3_errmsg(db));
        return EXIT_DB_ERROR;
    }

    sqlite3_bind_text(stmt_sel, 1, rec->asset_uri, -1, SQLITE_STATIC);
    int step_rc = sqlite3_step(stmt_sel);

    if (step_rc == SQLITE_ROW) {
        sqlite3_int64 existing_id = sqlite3_column_int64(stmt_sel, 0);
        const unsigned char *old_payload_raw = sqlite3_column_text(stmt_sel, 1);
        char *old_payload = NULL;

        if (old_payload_raw) {
            size_t len = strlen((const char *)old_payload_raw);
            old_payload = malloc(len + 1);
            if (old_payload) memcpy(old_payload, old_payload_raw, len + 1);
        }
        sqlite3_finalize(stmt_sel);

        if (!old_payload) return EXIT_DB_ERROR;

        /* Caso A: Sin cambios -> Idempotencia */
        if (strcmp(old_payload, rec->meta_payload) == 0) {
            if (verbose) {
                printf("[DB] Sin cambios para '%s' (id=%lld).\n", rec->asset_uri, existing_id);
            }
            free(old_payload);
            return EXIT_OK;
        }

        /* Caso B: Hubo cambios -> Transaccion: guardar snapshot en assets_history y actualizar assets */
        char *err_msg = NULL;
        if (sqlite3_exec(db, "BEGIN TRANSACTION;", NULL, NULL, &err_msg) != SQLITE_OK) {
            fprintf(stderr, "[ERROR DB] Error iniciando transaccion: %s\n", err_msg);
            sqlite3_free(err_msg);
            free(old_payload);
            return EXIT_DB_ERROR;
        }

        const char *sql_hist =
            "INSERT INTO assets_history (asset_id, history_payload, changed_at) "
            "VALUES (?, ?, datetime('now'));";
        sqlite3_stmt *stmt_hist = NULL;

        if (sqlite3_prepare_v2(db, sql_hist, -1, &stmt_hist, NULL) != SQLITE_OK) {
            sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
            free(old_payload);
            return EXIT_DB_ERROR;
        }

        sqlite3_bind_int64(stmt_hist, 1, existing_id);
        sqlite3_bind_text(stmt_hist, 2, old_payload, -1, SQLITE_STATIC);

        if (sqlite3_step(stmt_hist) != SQLITE_DONE) {
            fprintf(stderr, "[ERROR DB] Error insertando en assets_history: %s\n", sqlite3_errmsg(db));
            sqlite3_finalize(stmt_hist);
            sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
            free(old_payload);
            return EXIT_DB_ERROR;
        }
        sqlite3_finalize(stmt_hist);
        free(old_payload);

        const char *sql_upd =
            "UPDATE assets SET title = ?, entity = ?, meta_payload = ?, updated_at = datetime('now') "
            "WHERE id = ?;";
        sqlite3_stmt *stmt_upd = NULL;

        if (sqlite3_prepare_v2(db, sql_upd, -1, &stmt_upd, NULL) != SQLITE_OK) {
            sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
            return EXIT_DB_ERROR;
        }

        sqlite3_bind_text(stmt_upd, 1, rec->title, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt_upd, 2, rec->entity, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt_upd, 3, rec->meta_payload, -1, SQLITE_STATIC);
        sqlite3_bind_int64(stmt_upd, 4, existing_id);

        if (sqlite3_step(stmt_upd) != SQLITE_DONE) {
            fprintf(stderr, "[ERROR DB] Error actualizando assets: %s\n", sqlite3_errmsg(db));
            sqlite3_finalize(stmt_upd);
            sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
            return EXIT_DB_ERROR;
        }
        sqlite3_finalize(stmt_upd);

        if (sqlite3_exec(db, "COMMIT;", NULL, NULL, &err_msg) != SQLITE_OK) {
            fprintf(stderr, "[ERROR DB] Error en COMMIT: %s\n", err_msg);
            sqlite3_free(err_msg);
            sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
            return EXIT_DB_ERROR;
        }

        if (verbose) {
            printf("[DB] Actualizado '%s' y resguardado snapshot en assets_history.\n", rec->asset_uri);
        }
        return EXIT_OK;

    } else if (step_rc == SQLITE_DONE) {
        sqlite3_finalize(stmt_sel);

        /* Caso C: Nuevo registro -> INSERT en assets */
        const char *sql_ins =
            "INSERT INTO assets (asset_uri, title, entity, provider, meta_payload) "
            "VALUES (?, ?, ?, ?, ?);";
        sqlite3_stmt *stmt_ins = NULL;

        if (sqlite3_prepare_v2(db, sql_ins, -1, &stmt_ins, NULL) != SQLITE_OK) {
            fprintf(stderr, "[ERROR DB] Error preparando INSERT: %s\n", sqlite3_errmsg(db));
            return EXIT_DB_ERROR;
        }

        sqlite3_bind_text(stmt_ins, 1, rec->asset_uri, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt_ins, 2, rec->title, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt_ins, 3, rec->entity, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt_ins, 4, rec->provider, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt_ins, 5, rec->meta_payload, -1, SQLITE_STATIC);

        if (sqlite3_step(stmt_ins) != SQLITE_DONE) {
            fprintf(stderr, "[ERROR DB] Error insertando nuevo asset: %s\n", sqlite3_errmsg(db));
            sqlite3_finalize(stmt_ins);
            return EXIT_DB_ERROR;
        }
        sqlite3_finalize(stmt_ins);

        if (verbose) {
            printf("[DB] Insertado nuevo recurso (%s): '%s'\n", rec->entity, rec->asset_uri);
        }
        return EXIT_OK;
    }

    fprintf(stderr, "[ERROR DB] Error ejecutando SELECT: %s\n", sqlite3_errmsg(db));
    sqlite3_finalize(stmt_sel);
    return EXIT_DB_ERROR;
}

void db_close(sqlite3 *db) {
    if (db) sqlite3_close(db);
}
