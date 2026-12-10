#!/usr/bin/env bash
set -u

BIN="./api-client-IMSLP"
TEST_DB="test_suite.db"

rm -f "$TEST_DB"

assert_exit() {
    local expected="$1"
    local actual="$2"
    local desc="$3"
    if [ "$expected" -ne "$actual" ]; then
        echo "[FALLO] $desc: se esperaba codigo $expected, se obtuvo $actual"
        rm -f "$TEST_DB"
        exit 1
    fi
    echo "[OK] $desc (exit=$actual)"
}

echo "=== Iniciando suite de pruebas automatizadas ==="

$BIN > /dev/null 2>&1
assert_exit 1 $? "CLI sin argumentos devuelve EXIT_CLI_ERROR (1)"

$BIN --ingest batch.json "Moonlight Sonata" > /dev/null 2>&1
assert_exit 1 $? "CLI con --ingest + consulta posicional devuelve EXIT_CLI_ERROR (1)"

$BIN --db "$TEST_DB" --from-file tests/fixtures/bad_schema.json > /dev/null 2>&1
assert_exit 3 $? "JSON sin fullurl devuelve EXIT_SCHEMA_ERROR (3)"

$BIN --db "$TEST_DB" --from-file tests/fixtures/not_found.json > /dev/null 2>&1
assert_exit 4 $? "Pagina missing (-1) devuelve EXIT_NOT_FOUND (4)"

$BIN --db "$TEST_DB" --from-file tests/fixtures/ok_work.json > /dev/null 2>&1
assert_exit 0 $? "Insercion inicial de obra (ok_work.json) devuelve EXIT_OK (0)"

$BIN --db "$TEST_DB" --from-file tests/fixtures/ok_work.json > /dev/null 2>&1
assert_exit 0 $? "Segunda ejecucion identica es idempotente (exit 0)"

HIST_COUNT=$(sqlite3 "$TEST_DB" "SELECT COUNT(*) FROM assets_history;")
if [ "$HIST_COUNT" -ne 0 ]; then
    echo "[FALLO] Se esperaba 0 filas en assets_history tras ejecucion idempotente, hay $HIST_COUNT"
    rm -f "$TEST_DB"
    exit 1
fi
echo "[OK] Idempotencia verificada (assets_history=0)"

$BIN --db "$TEST_DB" --from-file tests/fixtures/ok_composer.json > /dev/null 2>&1
assert_exit 0 $? "Insercion de compositor (ok_composer.json) devuelve EXIT_OK (0)"

$BIN --db "$TEST_DB" --from-file tests/fixtures/ok_work_updated.json > /dev/null 2>&1
assert_exit 0 $? "Actualizacion con cambio de revision devuelve EXIT_OK (0)"

HIST_COUNT_AFTER=$(sqlite3 "$TEST_DB" "SELECT COUNT(*) FROM assets_history;")
ASSETS_COUNT=$(sqlite3 "$TEST_DB" "SELECT COUNT(*) FROM assets;")
HTTPS_CHECK=$(sqlite3 "$TEST_DB" "SELECT COUNT(*) FROM assets WHERE asset_uri LIKE 'https://imslp.org/%';")

if [ "$ASSETS_COUNT" -ne 2 ] || [ "$HIST_COUNT_AFTER" -ne 1 ] || [ "$HTTPS_CHECK" -ne 2 ]; then
    echo "[FALLO] Estado final de SQLite incorrecto: assets=$ASSETS_COUNT, history=$HIST_COUNT_AFTER, https=$HTTPS_CHECK"
    rm -f "$TEST_DB"
    exit 1
fi
echo "[OK] Persistencia verificada: 2 assets (work + composer), URIs con https:// y 1 snapshot en assets_history"

rm -f "$TEST_DB"
echo "=== Todas las pruebas pasaron correctamente ==="
exit 0
