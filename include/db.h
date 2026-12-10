#ifndef DB_H
#define DB_H

#include "imslp_common.h"
#include <sqlite3.h>

ExitCode db_open_and_init(const char *db_path, const char *schema_path, sqlite3 **db_out);
ExitCode db_upsert_asset(sqlite3 *db, const AssetRecord *rec, bool verbose);
void     db_close(sqlite3 *db);

#endif
