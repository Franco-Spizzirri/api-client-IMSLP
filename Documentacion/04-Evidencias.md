# Evidencias de Ejecución y Verificación

Registro de pruebas ejecutadas sobre el binario compilado (```./api-client-IMSLP```) en Ubuntu Linux.

## 1. Suite de Integración Automatizada (```make test```)

**Comando:**
```bash
make test
```

**Salida literal:**
```text
=== Iniciando suite de pruebas automatizadas ===
[OK] CLI sin argumentos devuelve EXIT_CLI_ERROR (1) (exit=1)
[OK] CLI con --ingest + consulta posicional devuelve EXIT_CLI_ERROR (1) (exit=1)
[OK] JSON sin fullurl devuelve EXIT_SCHEMA_ERROR (3) (exit=3)
[OK] Pagina missing (-1) devuelve EXIT_NOT_FOUND (4) (exit=4)
[OK] Insercion inicial de obra (ok_work.json) devuelve EXIT_OK (0) (exit=0)
[OK] Segunda ejecucion identica es idempotente (exit 0) (exit=0)
[OK] Idempotencia verificada (assets_history=0)
[OK] Insercion de compositor (ok_composer.json) devuelve EXIT_OK (0) (exit=0)
[OK] Actualizacion con cambio de revision devuelve EXIT_OK (0) (exit=0)
[OK] Persistencia verificada: 2 assets (work + composer), URIs con https:// y 1 snapshot en assets_history
=== Todas las pruebas pasaron correctamente ===
```

## 2. Ingesta Real por Lote contra IMSLP (```--ingest batch.json```)

**Comando:**
```bash
./api-client-IMSLP --verbose --ingest batch.json
```

**Salida literal:**
```text
--- [1/4] Procesando: 'Ludwig van Beethoven' ---
[IMSLP] Titulo canonico encontrado: 'Category:Beethoven, Ludwig van'
[DB] Insertado nuevo recurso (composer): '[https://imslp.org/wiki/Category:Beethoven,_Ludwig_van](https://imslp.org/wiki/Category:Beethoven,_Ludwig_van)'

--- [2/4] Procesando: 'Moonlight Sonata' ---
[IMSLP] Titulo canonico encontrado: 'Moonlight sonata'
[DB] Insertado nuevo recurso (work): '[https://imslp.org/wiki/Moonlight_sonata](https://imslp.org/wiki/Moonlight_sonata)'

--- [3/4] Procesando: 'Frederic Chopin' ---
[IMSLP] Titulo canonico encontrado: 'Category:Chopin, Frederic'
[DB] Insertado nuevo recurso (composer): '[https://imslp.org/wiki/Category:Chopin,_Frederic](https://imslp.org/wiki/Category:Chopin,_Frederic)'

--- [4/4] Procesando: 'Clair de lune' ---
[IMSLP] Titulo canonico encontrado: 'Clair de lune (Indy, Vincent d')'
[DB] Insertado nuevo recurso (work): '[https://imslp.org/wiki/Clair_de_lune_(Indy,_Vincent_d%27](https://imslp.org/wiki/Clair_de_lune_(Indy,_Vincent_d%27))'
```

## 3. Verificación en Base de Datos (```sqlite3 imslp_assets.db```)

**Consulta:**
```bash
sqlite3 imslp_assets.db "SELECT id, entity, title, asset_uri FROM assets;"
```

**Salida literal:**
```text
1|composer|Category:Beethoven, Ludwig van|[https://imslp.org/wiki/Category:Beethoven,_Ludwig_van](https://imslp.org/wiki/Category:Beethoven,_Ludwig_van)
2|work|Moonlight sonata|[https://imslp.org/wiki/Moonlight_sonata](https://imslp.org/wiki/Moonlight_sonata)
3|composer|Category:Chopin, Frederic|[https://imslp.org/wiki/Category:Chopin,_Frederic](https://imslp.org/wiki/Category:Chopin,_Frederic)
4|work|Clair de lune (Indy, Vincent d')|[https://imslp.org/wiki/Clair_de_lune_(Indy,_Vincent_d%27](https://imslp.org/wiki/Clair_de_lune_(Indy,_Vincent_d%27))
```

## 4. Prueba Negativa en Red Real (```EXIT_NOT_FOUND = 4```)

**Comando y salida:**
```text
$ ./api-client-IMSLP "obra_inexistente_xyz_987654"; echo "Codigo de salida: $?"
[NO ENCONTRADO] Sin resultados en IMSLP para la consulta.
Codigo de salida: 4
```
