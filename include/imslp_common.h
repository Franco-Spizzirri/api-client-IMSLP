#ifndef IMSLP_COMMON_H
#define IMSLP_COMMON_H

#include <stdbool.h>

typedef enum {
    EXIT_OK            = 0,
    EXIT_CLI_ERROR     = 1,
    EXIT_NET_ERROR     = 2,
    EXIT_SCHEMA_ERROR  = 3,
    EXIT_NOT_FOUND     = 4,
    EXIT_DB_ERROR      = 5
} ExitCode;

#define IMSLP_API_BASE     "https://imslp.org/api.php"
#define IMSLP_USER_AGENT   "api-client-IMSLP/1.0 (Redes2-Client)"
#define IMSLP_TIMEOUT_SEC  30L
#define DEFAULT_DB_PATH    "imslp_assets.db"
#define DEFAULT_SCHEMA_SQL "db/schema.sql"

typedef struct {
    char *asset_uri;
    char *title;
    char *entity;
    char *provider;
    char *meta_payload;
} AssetRecord;

typedef struct {
    const char *single_query;
    const char *ingest_file;
    const char *from_file;
    const char *db_path;
    bool        verbose;
    bool        show_help;
} CliOptions;

void asset_record_free(AssetRecord *rec);

#endif
