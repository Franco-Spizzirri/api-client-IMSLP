# api-client-IMSLP

## Cliente en C para consumir la MediaWiki Action API de IMSLP (metadata pública)

### Autor: Franco Spizzirri

---

## Descripción

Este worker (proceso de línea de comandos) está escrito en **C** con el objetivo de consumir información pública del sitio **IMSLP (International Music Score Library Project / Petrucci Music Library)** para obtener metadatos asociados a obras musicales y compositores, procesar las respuestas obtenidas en formato **JSON** y almacenarlas en una base de datos **SQLite** utilizando las tablas `assets` y `assets_history`.

La comunicación con la **MediaWiki Action API** de IMSLP se implementa a bajo nivel mediante **sockets TCP (`glibc`)**, cifrado **TLS (`OpenSSL`)** sobre el puerto `443` y peticiones **HTTP/1.1 GET** propias, sin utilizar clientes de alto nivel como `libcurl`.

El recurso externo se almacena de forma polimórfica (`meta_payload` en formato JSON) bajo el esquema fijo de tablas definido por la cátedra, detectando cambios en el recurso mediante digests **SHA-256** calculados en memoria para mantener el historial en `assets_history`.

---

## Dependencias

Aparte de la `glibc`, el proyecto usa únicamente dos librerías externas:

| Librería | Para qué se usa |
| :--- | :--- |
| **OpenSSL** (`libssl`, `libcrypto`) | Canal seguro TLS 1.2/1.3 sobre el socket TCP (`imslp.org:443`) y cálculo SHA-256 en memoria para comparar payloads |
| **SQLite3** (`libsqlite3`) | Persistencia transaccional en un archivo `.db` |

No utiliza `libcurl` ni parsers externos. Quedan dentro de la `glibc` o son implementación propia:

* **Sockets TCP** (`socket`, `connect`, `setsockopt` para timeouts) y **resolución DNS** (`getaddrinfo`): `glibc`.
* **Armado y lectura de HTTP/1.1** (incluyendo manejo de `Transfer-Encoding: chunked`, redirecciones y header `User-Agent`): código propio (`src/http.c`), sobre el canal cifrado que abre `src/tls.c`.
* **Parser/serializador JSON, validación del schema fijo y poda**: código propio (`src/json.c`, `src/schema.c`).

---

## Requisitos previos

* Linux, o WSL en Windows.
* Compilador `gcc` y `make`.
* Paquetes de desarrollo (Debian/Ubuntu):

    sudo apt install build-essential libssl-dev libsqlite3-dev

* Salida a internet por el puerto `443` hacia `imslp.org`.
* Opcional: la CLI `sqlite3` para inspeccionar la base de datos.

---

## Compilación y uso

    make                                  # genera ./imslp_client
    ./imslp_client --init-db              # crea las tablas (una sola vez)
    ./imslp_client "Moonlight Sonata"

Otros objetivos del `Makefile`:

    make test        # tests locales de unidad e integración, sin internet
    make test-red    # pruebas con conexión real a imslp.org:443 (requiere internet)
    make clean       # borra build/ y ./imslp_client

### Comandos CLI

| Comando | Descripción |
| :--- | :--- |
| `./imslp_client "<obra o compositor>"` | Busca en IMSLP, obtiene la metadata de la página coincidente, la valida, la guarda y versiona si cambió el recurso. |
| `./imslp_client --init-db` | Crea las tablas `assets` y `assets_history` si no existen. |
| `./imslp_client --db <ruta> ...` | Usa otra base de datos. Por defecto, `db/redes2.db`. |
| `./imslp_client --help` | Muestra la ayuda de uso. |

### Ejemplos

    ./api-client-IMSLP "Ludwig van Beethoven"
    ./api-client-IMSLP "Moonlight Sonata"

---

## Funcionamiento

El worker recibirá como parámetro el nombre de una obra musical o compositor desde la línea de comandos y ejecutará el siguiente flujo:

    ./imslp_client "<consulta>"
            │
            ▼
    Validar argumento CLI (no vacío, URL-encode)
            │
            ▼
    Socket TCP a imslp.org:443  →  handshake TLS (OpenSSL)
            │
            ▼
    Paso 1: GET /api.php?action=query&list=search&srsearch=<consulta>&format=json
            │
            ├── sin resultados o error HTTP → mensaje claro y salida controlada
            └── toma query.search[0].title
                    │
                    ▼
    Paso 2: GET /api.php?action=query&prop=info|revisions&inprop=url&rvprop=content&rvslots=main&titles=<title>&format=json
            │
            ├── error HTTP (4xx/5xx) → mensaje claro y salida controlada
            └── 200 OK → parsear JSON
                    │
                    ▼
            Validar contra el schema fijo de MediaWiki
            ├── falta campo obligatorio o tipo incorrecto → error controlado (exit 5), no guarda nada
            └── campos desconocidos → se podan (se informa por consola)
                    │
                    ▼
            Calcular SHA-256 del payload validado en memoria
                    │
                    ▼
            ¿Existe asset_uri en la base?
            ├── No → INSERT en assets
            ├── Sí, mismo hash que el meta_payload guardado → UPDATE de updated_at en assets
            └── Sí, distinto hash → copiar meta_payload previo a assets_history y luego UPDATE en assets

---

## Mapeo a la base de datos

La respuesta validada y podada se proyecta sobre el esquema oficial de la tabla `assets`:

| Campo (`assets`) | Origen / Campo IMSLP |
| :--- | :--- |
| `asset_uri` | URL pública canónica de la obra o compositor (`query.pages.<id>.fullurl`) |
| `title` | Título de la obra o compositor en IMSLP (`query.pages.<id>.title`) |
| `entity` | Tipo de entidad (`"composer"` si `ns == 14` / `"Category:"`, o `"work"` si `ns == 0`) |
| `provider` | `"imslp"` (constante) |
| `created_at` | Gestionado por SQLite (`DEFAULT CURRENT_TIMESTAMP`) al insertar |
| `updated_at` | `DEFAULT CURRENT_TIMESTAMP` al insertar; actualizado explícitamente en cada `UPDATE` |
| `meta_payload` | JSON validado y podado devuelto por la API con los metadatos de la página |

### Versionado en `assets_history`

* `assets.meta_payload` conserva **siempre el JSON vigente** del recurso (ya validado y podado).
* Para mantener intactas las columnas del esquema oficial definido por la cátedra, la detección de cambios se realiza **en memoria**: al consultar un `asset_uri` ya existente, el cliente calcula el digest **SHA-256** (mediante `libcrypto` de OpenSSL) tanto del `meta_payload` almacenado actualmente en `assets` como del nuevo payload normalizado:
  * **Digest igual** → el recurso no sufrió modificaciones. Solo se actualiza `updated_at` en `assets` sin generar historial.
  * **Digest distinto** → hubo cambios en los metadatos o en la estructura del recurso. Dentro de una misma transacción (`BEGIN` / `COMMIT`), se inserta el `meta_payload` anterior en `assets_history.history_payload` y luego se actualiza `assets` (`title`, `meta_payload` y `updated_at`).

### Schema SQL (`db/schema.sql`)

    PRAGMA foreign_keys = ON;

    CREATE TABLE IF NOT EXISTS assets (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        asset_uri TEXT UNIQUE NOT NULL,
        title TEXT,
        entity TEXT NOT NULL,
        provider TEXT NOT NULL,
        created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
        updated_at DATETIME DEFAULT CURRENT_TIMESTAMP,
        meta_payload TEXT
    );

    CREATE TABLE IF NOT EXISTS assets_history (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        asset_id INTEGER NOT NULL,
        changed_at DATETIME DEFAULT CURRENT_TIMESTAMP,
        history_payload TEXT NOT NULL,
        FOREIGN KEY (asset_id) REFERENCES assets (id) ON DELETE CASCADE
    );

    CREATE INDEX IF NOT EXISTS idx_assets_history_asset_id
    ON assets_history(asset_id);

> **Nota de implementación SQLite:** Aunque el DDL mantiene intactas las tablas base de la cátedra, el cliente ejecuta `PRAGMA foreign_keys = ON;` al abrir cada conexión (ya que SQLite lo desactiva por defecto) y valida previamente en C que `meta_payload` sea JSON bien formado antes de ejecutar el `INSERT`/`UPDATE`.

---

## Documentación de la API externa (IMSLP / MediaWiki Action API)

IMSLP utiliza **MediaWiki**, por lo que expone la **MediaWiki Action API** (`/api.php`), una interfaz HTTP pública de solo lectura que permite acceder al contenido del sitio mediante solicitudes `GET`. Documentación oficial: [https://www.mediawiki.org/wiki/API:Query](https://www.mediawiki.org/wiki/API:Query).

* **Endpoint base:** `GET [https://imslp.org/api.php](https://imslp.org/api.php)`
* **Autenticación:** No requiere API Key ni OAuth 2.0.
* **Política de `User-Agent`:** MediaWiki exige enviar un header `User-Agent` identificable en cada request (ej. `User-Agent: api-client-IMSLP/1.0 (Redes2-Client)`). Las consultas sin este encabezado son rechazadas con HTTP `403 Forbidden`.

### 1. Búsqueda de una obra o compositor

    GET [https://imslp.org/api.php?action=query&list=search&srsearch=](https://imslp.org/api.php?action=query&list=search&srsearch=)<consulta>&format=json

#### Parámetros

| Parámetro | Obligatorio | Descripción |
| :--- | :--- | :--- |
| `action=query` | Sí | Ejecuta una consulta de lectura sobre el wiki. |
| `list=search` | Sí | Realiza una búsqueda de páginas por texto. |
| `srsearch` | Sí | Nombre de la obra o compositor a buscar (URL-encoded). |
| `format=json` | Sí | Devuelve la respuesta en formato JSON. |

#### Respuesta

La API devuelve un objeto JSON con el arreglo `query.search`. Cada elemento incluye:

* `pageid` (number): identificador interno de la página.
* `title` (string): título exacto de la página en IMSLP (utilizado en la segunda consulta).
* `snippet` (string): fragmento coincidente de texto.

### 2. Obtener información de una página

    GET [https://imslp.org/api.php?action=query&prop=info](https://imslp.org/api.php?action=query&prop=info)|revisions&inprop=url&rvprop=content&rvslots=main&titles=<titulo>&format=json

#### Parámetros

| Parámetro | Obligatorio | Descripción |
| :--- | :--- | :--- |
| `action=query` | Sí | Ejecuta una consulta sobre el wiki. |
| `prop=info\|revisions` | Sí | Obtiene información general y revisiones de la página. |
| `inprop=url` | Sí | Incluye `fullurl` y `canonicalurl` en la respuesta. |
| `rvprop=content` | Sí | Devuelve el contenido wikitexto de la ficha. |
| `rvslots=main` | Sí | Solicita el slot principal de contenido en MediaWiki. |
| `titles` | Sí | Título exacto de la obra o compositor (URL-encoded). |
| `format=json` | Sí | Devuelve la respuesta en formato JSON. |

#### Respuesta y contrato de schema

En MediaWiki, `query.pages` es un objeto diccionario cuya clave dinámica es el `pageid` numérico en formato string (ej. `"14825"`). El cliente valida el siguiente contrato antes de persistir:

| Campo | Tipo | Condición | Descripción |
| :--- | :--- | :--- | :--- |
| `query` | object | **Obligatorio** | Contenedor principal de la respuesta. |
| `query.pages` | object | **Obligatorio** | Mapa indexado por `<pageid>` (no debe contener clave `"-1"`). |
| `query.pages.<id>.pageid` | number | **Obligatorio** | Identificador numérico único de la página. |
| `query.pages.<id>.title` | string | **Obligatorio** | Título canónico de la obra o compositor. |
| `query.pages.<id>.fullurl` | string | **Obligatorio** | URL pública completa (mapeada a `asset_uri`). |
| `batchcomplete`, `ns`, `touched`, `lastrevid`, `canonicalurl`, `editurl`, `revisions` | varios | **Opcionales** | Metadatos complementarios y contenido wikitexto (`slots.main["*"]`). |

#### Schema mutable y política ante cambios

* **Polimorfismo:** La clave intermedia `<pageid>` cambia según el recurso consultado y los campos opcionales varían según si la página corresponde a una obra (`ns: 0`) o a una categoría de compositor (`ns: 14`).
* **Falta un campo obligatorio o cambia su tipo:** el worker aborta con error controlado (`exit 5`) y no guarda nada.
* **Aparecen campos desconocidos:** se podan antes de almacenar y se informa por consola.
* **Aparece o desaparece un campo opcional:** es válido; modifica el payload serializado, cambia el digest SHA-256 en memoria y genera un registro histórico en `assets_history`.

---

## Manejo de errores y códigos de salida

El worker contempla las siguientes situaciones de error, informando por `stderr` y finalizando con un código de salida específico sin alterar la base de datos:

| Código | Situación contemplada |
| :--- | :--- |
| `0` | Ejecución completada correctamente. |
| `2` | Uso incorrecto: no se recibe parámetro por línea de comandos, está vacío o los flags son inválidos. |
| `3` | Error de red o TLS: fallo de resolución DNS, error de conexión TCP, timeout o certificado TLS inválido. |
| `4` | La búsqueda no devuelve resultados para la obra o compositor indicado, o la API responde con código de error HTTP (`4xx` o `5xx`). |
| `5` | La respuesta recibida no posee formato JSON válido, contiene un error de MediaWiki o incumple el schema fijo esperado. |
| `6` | Error durante la apertura, validación (`PRAGMA foreign_keys = ON`) o escritura en SQLite (ej. tablas no inicializadas con `--init-db`). |

---

## Modelo de tests

Sin frameworks externos: mediante una macro propia `CHECK` (`tests/check.h`) que reporta `ok - ...` o `FALLA - ...` y retorna código de error ante cualquier fallo. `make test` compila y ejecuta todas las suites locales sin acceso a internet.

| Nivel | Programa | Qué cubre |
| :--- | :--- | :--- |
| **Red y TLS** | `test_net`, `test_tls` | Socket TCP (conexión, puerto cerrado, fallo DNS, timeout). TLS contra servidor local: handshake, certificado no confiable, hostname inválido. |
| **JSON y schema** | `test_json`, `test_schema` | Parser y serializador JSON (casos válidos, entradas malformadas, anidamiento). Validación del schema fijo de MediaWiki, poda de campos desconocidos y comparación SHA-256 en memoria. |
| **HTTP** | `test_http` | URL-encoding de consultas, armado de ambos `GET` con `User-Agent`, lectura de respuestas (`Content-Length`, `chunked`, respuestas truncadas, códigos `4xx`/`5xx`). |
| **Base de datos** | `test_db` | SQLite en memoria: foreign keys, `ON DELETE CASCADE`, `INSERT`, `UPDATE` sin historial, `UPDATE` con historial y `ROLLBACK`. |
| **Punta a punta (mock)** | `test_app` | Flujo completo de 2 pasos contra un servidor TLS local que emula la API de IMSLP (`tests/fake_imslp.h`): búsqueda, detalle, versionado, errores HTTP y códigos de salida. |
| **Con red real** | `test_net_real`, `test_tls_real` (`make test-red`) | Conexión TCP y handshake TLS real contra `imslp.org:443`. |

---

## Estructura del proyecto

    api-client-IMSLP/
    ├── Makefile
    ├── README.md
    ├── Contrato.md
    ├── Workplan.md
    ├── .gitignore              # excluye build/, imslp_client y *.db
    ├── db/
    │   └── schema.sql          # DDL oficial de assets y assets_history
    ├── src/
    │   ├── main.c              # CLI: parsing de argumentos y códigos de salida
    │   ├── app.c/.h            # Orquestación: búsqueda → detalle → validación → SHA-256 → SQLite
    │   ├── net.c/.h            # Sockets TCP (getaddrinfo, connect, timeouts)
    │   ├── tls.c/.h            # Canal cifrado TLS con OpenSSL
    │   ├── http.c/.h           # Armado de GET HTTP/1.1, URL-encoding y lectura de respuestas
    │   ├── json.c/.h           # Parser y serializador JSON propio
    │   ├── schema.c/.h         # Validación de schema fijo, poda y digest SHA-256
    │   └── db.c/.h             # Persistencia transaccional en SQLite
    ├── tests/
    │   ├── check.h             # Macro de aserciones
    │   ├── fake_imslp.h        # Servidor TLS local mock de MediaWiki/IMSLP
    │   ├── test_net.c  test_tls.c  test_json.c  test_schema.c
    │   ├── test_http.c  test_db.c  test_app.c      # make test
    │   ├── test_net_real.c  test_tls_real.c        # make test-red
    │   └── fixtures/           # Respuestas JSON reales de IMSLP y certificados de prueba
    ├── Documentacion/
    │   ├── 01-BDD.md
    │   ├── 02-API_SETUP.md
    │   ├── 03-Implementacion.md
    │   └── 04-Evidencias.md
    └── build/                  # Generado por make (ignorado en git)
