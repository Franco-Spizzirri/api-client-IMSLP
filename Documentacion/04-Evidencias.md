# Evidencias de Ejecución y Verificación

Registro de pruebas ejecutadas sobre el binario compilado (`./api-client-IMSLP`) en Ubuntu Linux.

## 1. Suite de Integración Automatizada (`make test`)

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

---

## 2. Ingesta Real por Lote contra IMSLP (`--ingest batch.json`)

**Comando:**
```bash
./api-client-IMSLP --verbose --ingest batch.json
```

**Salida literal:**
```text
--- [1/4] Procesando: 'Ludwig van Beethoven' ---
[HTTP GET] https://imslp.org/api.php?action=query&list=search&srsearch=Ludwig%20van%20Beethoven&srnamespace=0|14&format=json
[IMSLP] Titulo canonico encontrado: 'Category:Beethoven, Ludwig van'
[HTTP GET] https://imslp.org/api.php?action=query&prop=info|revisions&inprop=url&rvprop=content&rvslots=main&titles=Category%3ABeethoven%2C%20Ludwig%20van&format=json
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'touched'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'lastrevid'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'counter'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'length'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'editurl'
[DB] Sin cambios para 'https://imslp.org/wiki/Category:Beethoven,_Ludwig_van' (id=2).

--- [2/4] Procesando: 'Moonlight Sonata' ---
[HTTP GET] https://imslp.org/api.php?action=query&list=search&srsearch=Moonlight%20Sonata&srnamespace=0|14&format=json
[IMSLP] Titulo canonico encontrado: 'Moonlight sonata'
[HTTP GET] https://imslp.org/api.php?action=query&prop=info|revisions&inprop=url&rvprop=content&rvslots=main&titles=Moonlight%20sonata&format=json
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'touched'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'lastrevid'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'counter'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'length'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'redirect'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'editurl'
[DB] Sin cambios para 'https://imslp.org/wiki/Moonlight_sonata' (id=1).

--- [3/4] Procesando: 'Frederic Chopin' ---
[HTTP GET] https://imslp.org/api.php?action=query&list=search&srsearch=Frederic%20Chopin&srnamespace=0|14&format=json
[IMSLP] Titulo canonico encontrado: 'Category:Chopin, Frederic'
[HTTP GET] https://imslp.org/api.php?action=query&prop=info|revisions&inprop=url&rvprop=content&rvslots=main&titles=Category%3AChopin%2C%20Frederic&format=json
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'touched'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'lastrevid'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'counter'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'length'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'redirect'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'editurl'
[DB] Insertado nuevo recurso (composer): 'https://imslp.org/wiki/Category:Chopin,_Frederic'

--- [4/4] Procesando: 'Clair de lune' ---
[HTTP GET] https://imslp.org/api.php?action=query&list=search&srsearch=Clair%20de%20lune&srnamespace=0|14&format=json
[IMSLP] Titulo canonico encontrado: 'Clair de lune (Indy, Vincent d')'
[HTTP GET] https://imslp.org/api.php?action=query&prop=info|revisions&inprop=url&rvprop=content&rvslots=main&titles=Clair%20de%20lune%20%28Indy%2C%20Vincent%20d%27%29&format=json
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'touched'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'lastrevid'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'counter'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'length'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'redirect'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'new'
[POLIMORFISMO] Campo adicional conservado en meta_payload: 'editurl'
[DB] Insertado nuevo recurso (work): 'https://imslp.org/wiki/Clair_de_lune_(Indy,_Vincent_d%27)'
```

---

## 3. Verificación en Base de Datos (`sqlite3 imslp_assets.db`)

**Consultas:**
```bash
sqlite3 -header -column imslp_assets.db "SELECT id, entity, title, asset_uri FROM assets;"
sqlite3 -header -column imslp_assets.db "SELECT id, asset_id, changed_at FROM assets_history;"
```

**Salida literal:**
```text
id  entity    title                             asset_uri                                                
--  --------  --------------------------------  ---------------------------------------------------------
1   work      Moonlight sonata                  https://imslp.org/wiki/Moonlight_sonata                  
2   composer  Category:Beethoven, Ludwig van    https://imslp.org/wiki/Category:Beethoven,_Ludwig_van    
3   composer  Category:Chopin, Frederic         https://imslp.org/wiki/Category:Chopin,_Frederic         
4   work      Clair de lune (Indy, Vincent d')  https://imslp.org/wiki/Clair_de_lune_(Indy,_Vincent_d%27)

id  asset_id  changed_at         
--  --------  -------------------
1   1         2026-12-14 22:37:26
```

---

## 4. Prueba Negativa en Red Real (`EXIT_NOT_FOUND = 4`)

**Comando y salida:**
```bash
$ ./api-client-IMSLP "obra_inexistente_xyz_987654"; echo "Codigo de salida: $?"
[NO ENCONTRADO] Sin resultados en IMSLP para la consulta.
Codigo de salida: 4
```
