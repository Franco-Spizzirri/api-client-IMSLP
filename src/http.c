#include "http.h"
#include "schema.h"
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char  *data;
    size_t size;
} MemoryBuffer;

static size_t write_callback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t total = size * nmemb;
    MemoryBuffer *mem = (MemoryBuffer *)userp;

    char *ptr = realloc(mem->data, mem->size + total + 1);
    if (!ptr) {
        return 0;
    }

    mem->data = ptr;
    memcpy(&(mem->data[mem->size]), contents, total);
    mem->size += total;
    mem->data[mem->size] = '\0';
    return total;
}

ExitCode http_global_init(void) {
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        fprintf(stderr, "[ERROR RED] No se pudo inicializar libcurl.\n");
        return EXIT_NET_ERROR;
    }
    return EXIT_OK;
}

void http_global_cleanup(void) {
    curl_global_cleanup();
}

static ExitCode http_get_url(CURL *curl, const char *url, bool verbose, char **body_out) {
    *body_out = NULL;
    MemoryBuffer chunk = { .data = malloc(1), .size = 0 };
    if (!chunk.data) return EXIT_NET_ERROR;
    chunk.data[0] = '\0';

    if (verbose) {
        printf("[HTTP GET] %s\n", url);
    }

    curl_easy_reset(curl);
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, IMSLP_USER_AGENT);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, IMSLP_TIMEOUT_SEC);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);

    CURLcode res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        fprintf(stderr, "[ERROR RED] Fallo libcurl: %s\n", curl_easy_strerror(res));
        free(chunk.data);
        return EXIT_NET_ERROR;
    }

    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    if (http_code != 200) {
        fprintf(stderr, "[ERROR RED] Respuesta HTTP inesperada: %ld\n", http_code);
        free(chunk.data);
        return EXIT_NET_ERROR;
    }

    *body_out = chunk.data;
    return EXIT_OK;
}

ExitCode http_fetch_imslp_page(const char *query, bool verbose, char **json_out) {
    if (!query || !json_out) return EXIT_CLI_ERROR;
    *json_out = NULL;

    CURL *curl = curl_easy_init();
    if (!curl) {
        fprintf(stderr, "[ERROR RED] No se pudo crear handle CURL.\n");
        return EXIT_NET_ERROR;
    }

    /* Paso 1: Busqueda en namespaces 0 (obras) y 14 (compositores) */
    char *encoded_q = curl_easy_escape(curl, query, 0);
    if (!encoded_q) {
        curl_easy_cleanup(curl);
        return EXIT_NET_ERROR;
    }

    char search_url[2048];
    int n1 = snprintf(
        search_url, sizeof(search_url),
        "%s?action=query&list=search&srsearch=%s&srnamespace=0|14&format=json",
        IMSLP_API_BASE, encoded_q
    );
    curl_free(encoded_q);

    if (n1 < 0 || (size_t)n1 >= sizeof(search_url)) {
        curl_easy_cleanup(curl);
        fprintf(stderr, "[ERROR CLI] Consulta demasiado larga para URL.\n");
        return EXIT_CLI_ERROR;
    }

    char *search_json = NULL;
    ExitCode rc = http_get_url(curl, search_url, verbose, &search_json);
    if (rc != EXIT_OK) {
        curl_easy_cleanup(curl);
        return rc;
    }

    char *canonical_title = NULL;
    rc = schema_extract_search_title(search_json, &canonical_title);
    free(search_json);

    if (rc != EXIT_OK) {
        curl_easy_cleanup(curl);
        return rc;
    }

    if (verbose) {
        printf("[IMSLP] Titulo canonico encontrado: '%s'\n", canonical_title);
    }

    /* Paso 2: Obtener info + url + revision de la pagina */
    char *encoded_title = curl_easy_escape(curl, canonical_title, 0);
    free(canonical_title);

    if (!encoded_title) {
        curl_easy_cleanup(curl);
        return EXIT_NET_ERROR;
    }

    char page_url[2048];
    int n2 = snprintf(
        page_url, sizeof(page_url),
        "%s?action=query&prop=info|revisions&inprop=url&rvprop=content&rvslots=main&titles=%s&format=json",
        IMSLP_API_BASE, encoded_title
    );
    curl_free(encoded_title);

    if (n2 < 0 || (size_t)n2 >= sizeof(page_url)) {
        curl_easy_cleanup(curl);
        return EXIT_CLI_ERROR;
    }

    char *page_json = NULL;
    rc = http_get_url(curl, page_url, verbose, &page_json);
    curl_easy_cleanup(curl);

    if (rc != EXIT_OK) {
        return rc;
    }

    *json_out = page_json;
    return EXIT_OK;
}
