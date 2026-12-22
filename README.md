# api-client-IMSLP

Cliente worker de línea de comandos, escrito en **C**, que consume la **MediaWiki Action API** pública de **IMSLP (International Music Score Library Project / Petrucci Music Library)** y persiste los metadatos de obras musicales y compositores en una base de datos **SQLite**.

Proyecto educativo para la materia **Redes de las Computadoras II**. Actúa únicamente como consumidor de información pública y no modifica el contenido de IMSLP.

> El compromiso formal de lo que hace (y no hace) la aplicación está en `Contrato.md`. Los hitos y fechas están en `Workplan.md`.

---

## Objetivo

Construir un worker capaz de:

* Consumir una API pública externa por HTTPS (`imslp.org`).
* Procesar y validar respuestas en formato JSON.
* Almacenar metadatos de forma persistente en una base SQL (`assets`).
* Conservar el historial de cambios de cada recurso (`assets_history`).

El proveedor asignado es **IMSLP** (MediaWiki Action API). El proyecto emula un sistema liviano de persistencia tipo *"second brain"*, capaz de agregar fuentes externas y heterogéneas bajo un modelo de almacenamiento común (`assets`).

---

## Dependencias

Además de la biblioteca estándar de C (`glibc`), el proyecto usa:

| Librería | Uso | Paquete (Debian/Ubuntu) |
| :--- | :--- | :--- |
| `libcurl` | Cliente HTTPS (consultas GET, URL-encoding y header `User-Agent`) | `libcurl4-openssl-dev` |
| `cJSON` | Parseo, validación y serialización de JSON | `libcjson-dev` |
| `SQLite3` | Base de datos embebida | `libsqlite3-dev` |

### Requisitos previos

* Linux (desarrollado y probado en Ubuntu/Debian o WSL).
* Compilador `gcc` con soporte GNU11 y `make`.
* Las tres librerías de la tabla anterior.
* Conexión a internet para consultas reales (los tests offline no la necesitan).
* Opcional: `sqlite3` (cliente de consola) para inspeccionar la base.
* Dependencias: sudo apt install build-essential libcurl4-openssl-dev libcjson-dev libsqlite3-dev sqlite3

---

## Compilación y uso

    make          # compila y genera ./api-client-IMSLP
    make test     # ejecuta los tests
    make clean    # borra binarios y objetos

### Ejemplos de ejecución

```bash
# 1. Compilar el proyecto
make

# 2. Ejemplos de ejecución
# Se incluye --verbose para mostrar la traza HTTP, el polimorfismo JSON y las operaciones en DB (sin este flag, el programa opera en silencio y retorna 0).
./api-client-IMSLP "Moonlight Sonata"
./api-client-IMSLP "Ludwig van Beethoven"
./api-client-IMSLP --db mi_base.db --verbose "Moonlight Sonata"
./api-client-IMSLP --db mi_base.db --verbose "Ludwig van Beethoven"
./api-client-IMSLP --verbose --ingest batch.json
./api-client-IMSLP --verbose --from-file tests/fixtures/ok_work.json "Moonlight Sonata"
./api-client-IMSLP --verbose --from-file tests/fixtures/ok_composer.json "Ludwig van Beethoven"
```

### Comandos y opciones

| Opción | Descripción |
| :--- | :--- |
| `<consulta>` | Nombre de la obra musical o compositor a buscar en IMSLP. |
| `--ingest <archivo.json>` | Procesa en lote una lista JSON de obras/compositores a consultar. |
| `--db <ruta>` | Base SQLite (por defecto `db/imslp.db`). |
| `--from-file <ruta>` | Usa un JSON local en lugar de la red (tests offline). |
| `-v`, `--verbose` | Salida detallada paso a paso. |
| `-h`, `--help` | Muestra la ayuda de uso. |

### Códigos de salida

| Código | Significado |
| :--- | :--- |
| `0` | Éxito (recurso creado, actualizado con historial o sin cambios). |
| `1` | Uso incorrecto o entrada inválida (argumento vacío, archivo `--ingest` inválido o flags desconocidos). |
| `2` | Error de red, timeout o código HTTP distinto de `200`. |
| `3` | Respuesta inválida (JSON mal formado o schema obligatorio no cumplido). |
| `4` | Obra o compositor no encontrado en IMSLP (`query.search` vacío o página `"-1"`). |
| `5` | Error de base de datos SQLite. |

En cualquier caso de error (código distinto de `0`), el worker informa por `stderr` y finaliza sin escribir datos inconsistentes en la base.

---

## Contrato de la API

IMSLP utiliza **MediaWiki**, por lo que expone su interfaz pública de solo lectura en `https://imslp.org/api.php`. Documentación oficial: https://www.mediawiki.org/wiki/API:Query.

* **Autenticación:** Pública y anónima (no requiere API Key ni OAuth 2.0).
* **Política de `User-Agent`:** MediaWiki exige enviar un header `User-Agent` identificable en cada request (`User-Agent: api-client-IMSLP/1.0 (Redes2-Client)`). Sin este encabezado, el servidor devuelve `403 Forbidden`.

### Paso 1 — Endpoint de búsqueda

    GET https://imslp.org/api.php?action=query&list=search&srsearch=<consulta>&srnamespace=0|14&format=json

`<consulta>` es el nombre de la obra o compositor codificado con URL-encoding (`curl_easy_escape`). Se incluye `srnamespace=0|14` para abarcar tanto obras (`ns=0`) como páginas de categoría de compositores (`ns=14`). De la respuesta se extrae `query.search[0].title` para alimentar la segunda consulta. Si `query.search` viene vacío, el worker termina con código `4`.
`query.search[0].title` para alimentar la segunda consulta. Si `query.search` viene vacío, el worker termina con código `4`.

### Paso 2 — Endpoint de metadatos de la página

    GET https://imslp.org/api.php?action=query&prop=info|revisions&inprop=url&rvprop=content&rvslots=main&titles=<titulo>&format=json

**Respuesta esperada (resumida):**

    {
      "batchcomplete": "",
      "query": {
        "pages": {
          "14825": {
            "pageid": 14825,
            "ns": 0,
            "title": "Piano Sonata No.14, Op.27 No.2 (Beethoven, Ludwig van)",
            "fullurl": "https://imslp.org/wiki/Piano_Sonata_No.14,_Op.27_No.2_(Beethoven,_Ludwig_van)",
            "touched": "2026-09-12T18:40:11Z",
            "lastrevid": 4129850,
            "revisions": [
              {
                "slots": {
                  "main": {
                    "*": "{{#fte:imslppage ... |Composer=Beethoven, Ludwig van ...}}"
                  }
                }
              }
            ]
          }
        }
      }
    }

### Schema validado

En MediaWiki, `query.pages` es un objeto diccionario cuya clave dinámica es el `<pageid>` en formato string. El worker accede al primer nodo hijo de `query.pages` y valida:

* **Obligatorios:** `query` (objeto), `query.pages` (objeto no vacío y sin clave `"-1"`), `pageid` (entero), `title` (cadena) y `fullurl` (cadena).
* **Opcionales conocidos:** `ns`, `touched`, `lastrevid`, `canonicalurl`, `editurl`, `revisions`. Si están presentes, deben tener el tipo JSON correcto.
* **Campos desconocidos:** Se conservan en el objeto JSON (polimorfismo) y se avisa en modo `--verbose`.

Si el formato de la API cambia y el schema obligatorio no se cumple, el worker termina con código `3`, informa el error y **no escribe nada** en la base.

---

## Modelo de persistencia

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

| Campo | Valor |
| :--- | :--- |
| `asset_uri` | `query.pages.<id>.fullurl` normalizada con esquema `https:` (ej. `https://imslp.org/wiki/Moonlight_sonata`) |
| `title` | `query.pages.<id>.title` (título de la obra o categoría del compositor) |
| `entity` | `"composer"` si `ns == 14` (o `title` empieza con `"Category:"`), `"work"` si `ns == 0` |
| `provider` | `"imslp"` (constante) |
| `meta_payload` | Objeto de la página (`query.pages.<id>`) en JSON, tal como lo devolvió la API |
| `history_payload` | `meta_payload` anterior a un cambio (snapshot) |

> **Nota:** SQLite exige `PRAGMA foreign_keys = ON;` en cada conexión para que se respete la clave foránea; el worker lo activa al abrir la base. Para detectar cambios entre ejecuciones, compara el `meta_payload` serializado normalizado contra el almacenado en `assets`.

---

## Flujo de la aplicación

    CLI (<consulta> | --ingest <archivo.json> | --from-file <ruta>)
          |
          v
    Parsear entrada -> consulta(s)         (error: código 1)
          |
          v
    HTTPS GET Paso 1: búsqueda (libcurl)   (error: código 2 / 4)
          |
          v
    HTTPS GET Paso 2: detalle (libcurl)    (error: código 2)
          |
          v
    Parsear JSON y validar schema (cJSON)  (error: código 3 / 4)
          |
          v
    ¿Existe el asset_uri en la base?
          |
          +-- No -------------> INSERT en assets
          |
          +-- Sí, sin cambios -> no modifica historial
          |
          +-- Sí, con cambios -> snapshot en assets_history + UPDATE assets
          |                      (una sola transacción)    (error: código 5)
          v
    Informar resultado y terminar (código 0)

---

## Tests

* **Tests de integración con script de shell** (`tests/run_tests.sh`): ejecutan `./api-client-IMSLP --from-file` con respuestas JSON de ejemplo (`tests/fixtures/`) y verifican el código de salida y el contenido de la base.
* **Tests unitarios en C** (`tests/unit/`): validan el parseo de entrada (argumentos y `--ingest` JSON) y la validación del schema con `cJSON`.
* No requieren internet: la red se reemplaza por archivos locales.

Casos cubiertos: creación, actualización con historial, consulta sin cambios, ingesta por lote JSON, entrada vacía, búsqueda sin resultados, página inexistente (`"-1"`), campo obligatorio faltante, tipo incorrecto, JSON mal formado, campo desconocido y respuesta HTTP con error (simulada).

---

## Estructura del proyecto

    api-client-IMSLP/
    ├── README.md
    ├── Contrato.md
    ├── Workplan.md
    ├── Makefile
    ├── .gitignore              # excluye build/, api-client-IMSLP y *.db
    ├── src/
    │   ├── main.c              # CLI y flujo general
    │   ├── input.c             # parseo de argumentos y archivo --ingest JSON
    │   ├── http.c              # cliente HTTPS con libcurl y URL-encoding
    │   ├── schema.c            # validación del JSON y extracción de campos (cJSON)
    │   └── db.c                # SQLite: assets y assets_history
    ├── include/                # headers (.h)
    ├── db/
    │   └── schema.sql          # definición de tablas
    ├── tests/
    │   ├── run_tests.sh
    │   ├── unit/
    │   └── fixtures/           # respuestas JSON de ejemplo
    └── Documentacion/
        ├── 01-BDD.md
        ├── 02-API_SETUP.md
        ├── 03-ImplementacionFinal.md
        ├── 04-Evidencias.md
        └── adr/                # decisiones de arquitectura (opcional)

---

## Estado actual

* [x] Repositorio inicializado (`api-client-IMSLP`)
* [x] Contrato de la API y modelo de persistencia definidos
* [x] Contrato formal y Workplan
* [x] Implementación en C (`libcurl` + `cJSON` + `SQLite3`)
* [x] Tests unitarios y de integración
* [x] Documentación final y evidencias

## Documentación detallada

- [Análisis de Base de Datos](Documentacion/01-BDD.md)
- [Configuración de la API de IMSLP](Documentacion/02-API_SETUP.md)
- [Arquitectura e Implementación Final](Documentacion/03-ImplementacionFinal.md)
- [Evidencias de Ejecución y SQL](Documentacion/04-Evidencias.md)
- [ADR 01 - Estrategia de identificadores](docs/adr/01-imslp-identifiers.md)
- * [ADR 02 - Resolución previa del `pageid` para el cliente CLI](documentación/adr/02-resolving-pageid.md)

