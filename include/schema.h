#ifndef SCHEMA_H
#define SCHEMA_H

#include "imslp_common.h"

ExitCode schema_extract_search_title(const char *search_json, char **canonical_title_out);
ExitCode schema_parse_page_json(const char *page_json, bool verbose, AssetRecord *out_record);

#endif
