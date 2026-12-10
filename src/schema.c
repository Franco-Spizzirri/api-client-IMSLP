#include "schema.h"
#include <cjson/cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *dup_str(const char *s) {
    if (!s) return NULL;
    size_t len = strlen(s);
    char *copy = malloc(len + 1);
    if (copy) memcpy(copy, s, len + 1);
    return copy;
}

/* Normaliza fullurl: si empieza con "//", antepone "https:" */
static char *normalize_imslp_uri(const char *raw_url) {
    if (!raw_url) return NULL;
    if (strncmp(raw_url, "//", 2) == 0) {
        size_t len = strlen(raw_url);
        char *full = malloc(6 + len + 1); /* "https:" (6) + raw_url + '\0' */
        if (!full) return NULL;
        memcpy(full, "https:", 6);
        memcpy(full + 6, raw_url, len + 1);
        return full;
    }
    return dup_str(raw_url);
}

void asset_record_free(AssetRecord *rec) {
    if (!rec) return;
    free(rec->asset_uri);
    free(rec->title);
    free(rec->entity);
    free(rec->provider);
    free(rec->meta_payload);
    memset(rec, 0, sizeof(*rec));
}

ExitCode schema_extract_search_title(const char *search_json, char **canonical_title_out) {
    if (!search_json || !canonical_title_out) return EXIT_SCHEMA_ERROR;
    *canonical_title_out = NULL;

    cJSON *root = cJSON_Parse(search_json);
    if (!root || !cJSON_IsObject(root)) {
        if (root) cJSON_Delete(root);
        fprintf(stderr, "[ERROR SCHEMA] Respuesta JSON de busqueda malformada.\n");
        return EXIT_SCHEMA_ERROR;
    }

    cJSON *query = cJSON_GetObjectItemCaseSensitive(root, "query");
    if (!cJSON_IsObject(query)) {
        cJSON_Delete(root);
        fprintf(stderr, "[ERROR SCHEMA] Falta objeto obligatorio 'query' en busqueda.\n");
        return EXIT_SCHEMA_ERROR;
    }

    cJSON *search_arr = cJSON_GetObjectItemCaseSensitive(query, "search");
    if (!cJSON_IsArray(search_arr)) {
        cJSON_Delete(root);
        fprintf(stderr, "[ERROR SCHEMA] Falta arreglo obligatorio 'query.search'.\n");
        return EXIT_SCHEMA_ERROR;
    }

    if (cJSON_GetArraySize(search_arr) == 0) {
        cJSON_Delete(root);
        fprintf(stderr, "[NO ENCONTRADO] Sin resultados en IMSLP para la consulta.\n");
        return EXIT_NOT_FOUND;
    }

    cJSON *first = cJSON_GetArrayItem(search_arr, 0);
    cJSON *title = cJSON_GetObjectItemCaseSensitive(first, "title");
    if (!cJSON_IsString(title) || !title->valuestring || title->valuestring[0] == '\0') {
        cJSON_Delete(root);
        fprintf(stderr, "[ERROR SCHEMA] El primer resultado carece de 'title' valido.\n");
        return EXIT_SCHEMA_ERROR;
    }

    *canonical_title_out = dup_str(title->valuestring);
    cJSON_Delete(root);

    return (*canonical_title_out != NULL) ? EXIT_OK : EXIT_SCHEMA_ERROR;
}

ExitCode schema_parse_page_json(const char *page_json, bool verbose, AssetRecord *out_record) {
    if (!page_json || !out_record) return EXIT_SCHEMA_ERROR;
    memset(out_record, 0, sizeof(*out_record));

    cJSON *root = cJSON_Parse(page_json);
    if (!root || !cJSON_IsObject(root)) {
        if (root) cJSON_Delete(root);
        fprintf(stderr, "[ERROR SCHEMA] El JSON recibido no es un objeto valido.\n");
        return EXIT_SCHEMA_ERROR;
    }

    cJSON *query = cJSON_GetObjectItemCaseSensitive(root, "query");
    if (!cJSON_IsObject(query)) {
        cJSON_Delete(root);
        fprintf(stderr, "[ERROR SCHEMA] Falta campo obligatorio 'query'.\n");
        return EXIT_SCHEMA_ERROR;
    }

    cJSON *pages = cJSON_GetObjectItemCaseSensitive(query, "pages");
    if (!cJSON_IsObject(pages) || !pages->child) {
        cJSON_Delete(root);
        fprintf(stderr, "[ERROR SCHEMA] Falta objeto obligatorio 'query.pages'.\n");
        return EXIT_SCHEMA_ERROR;
    }

    /* Tomamos la primera pagina dentro de query.pages */
    cJSON *page = pages->child;
    if (!cJSON_IsObject(page)) {
        cJSON_Delete(root);
        fprintf(stderr, "[ERROR SCHEMA] Entrada de pagina invalida en 'query.pages'.\n");
        return EXIT_SCHEMA_ERROR;
    }

    /* Si la clave es "-1" o tiene "missing", el recurso no existe */
    if ((page->string && strcmp(page->string, "-1") == 0) ||
        cJSON_HasObjectItem(page, "missing")) {
        cJSON_Delete(root);
        fprintf(stderr, "[NO ENCONTRADO] La pagina solicitada no existe en IMSLP (-1).\n");
        return EXIT_NOT_FOUND;
    }

    cJSON *pageid = cJSON_GetObjectItemCaseSensitive(page, "pageid");
    cJSON *title = cJSON_GetObjectItemCaseSensitive(page, "title");
    cJSON *fullurl = cJSON_GetObjectItemCaseSensitive(page, "fullurl");
    cJSON *ns = cJSON_GetObjectItemCaseSensitive(page, "ns");

    if (!cJSON_IsNumber(pageid) ||
        !cJSON_IsString(title) || !title->valuestring || title->valuestring[0] == '\0' ||
        !cJSON_IsString(fullurl) || !fullurl->valuestring || fullurl->valuestring[0] == '\0') {
        cJSON_Delete(root);
        fprintf(stderr, "[ERROR SCHEMA] Faltan campos obligatorios (pageid, title o fullurl).\n");
        return EXIT_SCHEMA_ERROR;
    }

    /* Reportar campos adicionales desconocidos en --verbose (polimorfismo) */
    if (verbose) {
        for (cJSON *f = page->child; f != NULL; f = f->next) {
            if (!f->string) continue;
            if (strcmp(f->string, "pageid") != 0 &&
                strcmp(f->string, "ns") != 0 &&
                strcmp(f->string, "title") != 0 &&
                strcmp(f->string, "fullurl") != 0 &&
                strcmp(f->string, "revisions") != 0) {
                printf("[POLIMORFISMO] Campo adicional conservado en meta_payload: '%s'\n", f->string);
            }
        }
    }

    /* Determinar entity: ns == 14 o prefijo "Category:" -> "composer", caso contrario "work" */
    bool is_composer = false;
    if (cJSON_IsNumber(ns) && ns->valueint == 14) {
        is_composer = true;
    } else if (strncmp(title->valuestring, "Category:", 9) == 0) {
        is_composer = true;
    }

    out_record->asset_uri = normalize_imslp_uri(fullurl->valuestring);
    out_record->title = dup_str(title->valuestring);
    out_record->entity = dup_str(is_composer ? "composer" : "work");
    out_record->provider = dup_str("imslp");
    out_record->meta_payload = cJSON_PrintUnformatted(page);

    cJSON_Delete(root);

    if (!out_record->asset_uri || !out_record->title ||
        !out_record->entity || !out_record->provider || !out_record->meta_payload) {
        asset_record_free(out_record);
        return EXIT_SCHEMA_ERROR;
    }

    return EXIT_OK;
}
