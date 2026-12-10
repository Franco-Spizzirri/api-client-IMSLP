#define _POSIX_C_SOURCE 200809L
#include "db.h"
#include "http.h"
#include "imslp_common.h"
#include "input.h"
#include "schema.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static ExitCode process_single_query(sqlite3 *db, const char *query, bool verbose) {
    char *raw_json = NULL;
    ExitCode rc = http_fetch_imslp_page(query, verbose, &raw_json);
    if (rc != EXIT_OK) return rc;

    AssetRecord rec;
    rc = schema_parse_page_json(raw_json, verbose, &rec);
    free(raw_json);
    if (rc != EXIT_OK) return rc;

    rc = db_upsert_asset(db, &rec, verbose);
    asset_record_free(&rec);
    return rc;
}

int main(int argc, char **argv) {
    CliOptions opts;
    ExitCode rc = cli_parse_args(argc, argv, &opts);
    if (rc != EXIT_OK) {
        cli_print_usage(argv[0]);
        return rc;
    }

    if (opts.show_help) {
        cli_print_usage(argv[0]);
        return EXIT_OK;
    }

    sqlite3 *db = NULL;
    rc = db_open_and_init(opts.db_path, DEFAULT_SCHEMA_SQL, &db);
    if (rc != EXIT_OK) {
        return rc;
    }

    /* Modo 1: Offline desde fixture local (--from-file) */
    if (opts.from_file) {
        char *file_json = NULL;
        rc = input_read_file(opts.from_file, &file_json);
        if (rc != EXIT_OK) {
            db_close(db);
            return rc;
        }

        AssetRecord rec;
        rc = schema_parse_page_json(file_json, opts.verbose, &rec);
        free(file_json);

        if (rc == EXIT_OK) {
            rc = db_upsert_asset(db, &rec, opts.verbose);
            asset_record_free(&rec);
        }

        db_close(db);
        return rc;
    }

    /* Modos de red: inicializar libcurl */
    rc = http_global_init();
    if (rc != EXIT_OK) {
        db_close(db);
        return rc;
    }

    /* Modo 2: Ingesta por lote (--ingest batch.json) */
    if (opts.ingest_file) {
        char **queries = NULL;
        size_t count = 0;
        rc = input_load_batch(opts.ingest_file, &queries, &count);
        if (rc != EXIT_OK) {
            http_global_cleanup();
            db_close(db);
            return rc;
        }

        ExitCode final_rc = EXIT_OK;
        for (size_t i = 0; i < count; i++) {
            if (opts.verbose) {
                printf("\n--- [%zu/%zu] Procesando: '%s' ---\n", i + 1, count, queries[i]);
            }
            ExitCode item_rc = process_single_query(db, queries[i], opts.verbose);
            if (item_rc != EXIT_OK && final_rc == EXIT_OK) {
                final_rc = item_rc;
            }
            /* Pausa de 1 segundo entre consultas para evitar rate-limiting en IMSLP */
            if (i + 1 < count) {
                sleep(1);
            }
        }

        input_free_batch(queries, count);
        http_global_cleanup();
        db_close(db);
        return final_rc;
    }

    /* Modo 3: Consulta individual */
    rc = process_single_query(db, opts.single_query, opts.verbose);
    http_global_cleanup();
    db_close(db);
    return rc;
}
