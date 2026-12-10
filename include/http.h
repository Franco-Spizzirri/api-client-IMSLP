#ifndef HTTP_H
#define HTTP_H

#include "imslp_common.h"

ExitCode http_global_init(void);
void     http_global_cleanup(void);
ExitCode http_fetch_imslp_page(const char *query, bool verbose, char **json_out);

#endif
