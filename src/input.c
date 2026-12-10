#include "input.h"
#include <cjson/cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void cli_print_usage(const char *prog_name) {
    printf("Uso:\n");
    printf("  %s [opciones] \"<consulta>\"\n", prog_name);
    printf("  %s [opciones] --ingest <batch.json>\n", prog_name);
    printf("  %s [opciones] --from-file <fixture.json> [\"<consulta>\"]\n\n", prog_name);
    printf("Opciones:\n");
    printf("  --db <ruta.db>         Ruta de base SQLite (por defecto: %s)\n", DEFAULT_DB_PATH);
    printf("  --ingest <archivo>     Archivo JSON con arreglo de consultas\n");
    printf("  --from-file <archivo>  Ejecuta en modo offline leyendo un JSON local\n");
    printf("  --verbose              Muestra informacion detallada de red y polimorfismo\n");
    printf("  -h, --help             Muestra esta ayuda\n");
}

ExitCode cli_parse_args(int argc, char **argv, CliOptions *opts) {
    if (!opts) return EXIT_CLI_ERROR;

    memset(opts, 0, sizeof(*opts));
    opts->db_path = DEFAULT_DB_PATH;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            opts->show_help = true;
            return EXIT_OK;
        } else if (strcmp(argv[i], "--verbose") == 0) {
            opts->verbose = true;
        } else if (strcmp(argv[i], "--db") == 0) {
            if (i + 1 >= argc || argv[i + 1][0] == '\0') {
                fprintf(stderr, "[ERROR CLI] --db requiere una ruta valida.\n");
                return EXIT_CLI_ERROR;
            }
            opts->db_path = argv[++i];
        } else if (strcmp(argv[i], "--ingest") == 0) {
            if (i + 1 >= argc || argv[i + 1][0] == '\0') {
                fprintf(stderr, "[ERROR CLI] --ingest requiere un archivo JSON.\n");
                return EXIT_CLI_ERROR;
            }
            opts->ingest_file = argv[++i];
        } else if (strcmp(argv[i], "--from-file") == 0) {
            if (i + 1 >= argc || argv[i + 1][0] == '\0') {
                fprintf(stderr, "[ERROR CLI] --from-file requiere un archivo JSON.\n");
                return EXIT_CLI_ERROR;
            }
            opts->from_file = argv[++i];
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "[ERROR CLI] Opcion desconocida: %s\n", argv[i]);
            return EXIT_CLI_ERROR;
        } else {
            if (opts->single_query != NULL) {
                fprintf(stderr, "[ERROR CLI] Solo se admite una consulta posicional.\n");
                return EXIT_CLI_ERROR;
            }
            opts->single_query = argv[i];
        }
    }

    if (opts->ingest_file && (opts->single_query || opts->from_file)) {
        fprintf(stderr, "[ERROR CLI] --ingest no puede combinarse con consulta posicional ni --from-file.\n");
        return EXIT_CLI_ERROR;
    }

    if (!opts->ingest_file && !opts->from_file) {
        if (!opts->single_query || opts->single_query[0] == '\0') {
            fprintf(stderr, "[ERROR CLI] Debe indicar una consulta, --ingest o --from-file.\n");
            return EXIT_CLI_ERROR;
        }
    }

    return EXIT_OK;
}

ExitCode input_read_file(const char *filepath, char **content_out) {
    if (!filepath || !content_out) return EXIT_CLI_ERROR;
    *content_out = NULL;

    FILE *fp = fopen(filepath, "rb");
    if (!fp) {
        fprintf(stderr, "[ERROR CLI] No se pudo abrir el archivo: %s\n", filepath);
        return EXIT_CLI_ERROR;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return EXIT_CLI_ERROR;
    }

    long size = ftell(fp);
    if (size < 0) {
        fclose(fp);
        return EXIT_CLI_ERROR;
    }
    rewind(fp);

    char *buf = malloc((size_t)size + 1);
    if (!buf) {
        fclose(fp);
        return EXIT_CLI_ERROR;
    }

    size_t read_bytes = fread(buf, 1, (size_t)size, fp);
    fclose(fp);

    if (read_bytes != (size_t)size) {
        free(buf);
        fprintf(stderr, "[ERROR CLI] Lectura incompleta de: %s\n", filepath);
        return EXIT_CLI_ERROR;
    }

    buf[size] = '\0';
    *content_out = buf;
    return EXIT_OK;
}

ExitCode input_load_batch(const char *filepath, char ***queries_out, size_t *count_out) {
    if (!filepath || !queries_out || !count_out) return EXIT_CLI_ERROR;
    *queries_out = NULL;
    *count_out = 0;

    char *raw = NULL;
    ExitCode rc = input_read_file(filepath, &raw);
    if (rc != EXIT_OK) return rc;

    cJSON *root = cJSON_Parse(raw);
    free(raw);

    if (!root || !cJSON_IsArray(root)) {
        if (root) cJSON_Delete(root);
        fprintf(stderr, "[ERROR CLI] El archivo --ingest debe contener un arreglo JSON de cadenas.\n");
        return EXIT_CLI_ERROR;
    }

    int arr_size = cJSON_GetArraySize(root);
    if (arr_size <= 0) {
        cJSON_Delete(root);
        fprintf(stderr, "[ERROR CLI] El arreglo JSON en --ingest esta vacio.\n");
        return EXIT_CLI_ERROR;
    }

    char **list = calloc((size_t)arr_size, sizeof(char *));
    if (!list) {
        cJSON_Delete(root);
        return EXIT_CLI_ERROR;
    }

    for (int i = 0; i < arr_size; i++) {
        cJSON *item = cJSON_GetArrayItem(root, i);
        if (!cJSON_IsString(item) || !item->valuestring || item->valuestring[0] == '\0') {
            fprintf(stderr, "[ERROR CLI] Elemento %d invalido en --ingest (se esperaba cadena no vacia).\n", i);
            input_free_batch(list, (size_t)i);
            cJSON_Delete(root);
            return EXIT_CLI_ERROR;
        }
        size_t len = strlen(item->valuestring);
        list[i] = malloc(len + 1);
        if (!list[i]) {
            input_free_batch(list, (size_t)i);
            cJSON_Delete(root);
            return EXIT_CLI_ERROR;
        }
        memcpy(list[i], item->valuestring, len + 1);
    }

    cJSON_Delete(root);
    *queries_out = list;
    *count_out = (size_t)arr_size;
    return EXIT_OK;
}

void input_free_batch(char **queries, size_t count) {
    if (!queries) return;
    for (size_t i = 0; i < count; i++) {
        free(queries[i]);
    }
    free(queries);
}
