#ifndef INPUT_H
#define INPUT_H

#include "imslp_common.h"
#include <stddef.h>

ExitCode cli_parse_args(int argc, char **argv, CliOptions *opts);
void     cli_print_usage(const char *prog_name);
ExitCode input_load_batch(const char *filepath, char ***queries_out, size_t *count_out);
void     input_free_batch(char **queries, size_t count);
ExitCode input_read_file(const char *filepath, char **content_out);

#endif
