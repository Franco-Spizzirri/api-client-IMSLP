# api-client-IMSLP

Cliente worker de línea de comandos, escrito en **C**, que consume la **MediaWiki Action API** pública de **IMSLP (International Music Score Library Project / Petrucci Music Library)** y persiste los metadatos normalizados y versionados de obras musicales y compositores en una base de datos **SQLite**.

Proyecto educativo para la materia **Redes de las Computadoras II**. Actúa únicamente como consumidor de información pública y no modifica el contenido de IMSLP.

> El compromiso formal de lo que hace (y no hace) la aplicación está en `Contrato.md`. Los hitos y fechas están en `Workplan.md`.

---

## Objetivo

Construir un worker capaz de:

* Consumir una API pública externa por HTTPS (`imslp.org`).
* Resolver el identificador único (`pageid`) de una obra o compositor y obtener sus metadatos en un único `GET`.
* Parsear, validar y normalizar la respuesta JSON bajo un esquema propio y versionado (`schema_version: 1`).
* Almacenar metadatos limpios de forma persistente en una base SQL (`assets`).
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
* Instalación: `sudo apt install build-essential libcurl4-openssl-dev libcjson-dev libsqlite3-dev sqlite3`

---

## Compilación y uso

```bash
make          # compila y genera ./api-client-IMSLP
make test     # ejecuta los tests
make clean    # borra binarios y objetos
```

### Ejemplos de ejecución

La interfaz de línea de comandos (definida en el [ADR 04](Documentacion/adr/04-cli-interface.md)) se divide en dos subcomandos:

```bash
# 1. Resolver el pageid de una obra o compositor (no modifica SQLite)
./api-client-IMSLP title "Dialogus_a_due_voci_(Bart,_Guillaume)"
578933

# 2. Descargar, normalizar (schema_version: 1) y guardar en SQLite
./api-client-IMSLP pageid 578933
OK

# Opciones adicionales (ejemplo con base personalizada y salida detallada)
./api-client-IMSLP pageid --db mi_base.db --verbose 578933
./api-client-IMSLP pageid --from-file tests/fixtures/ok_work.json 578933
```

### Subcomandos y opciones

| Comando / Opción | Descripción |
| :--- | :--- |
| `title "<titulo>"` | Consulta el `pageid` numérico en IMSLP usando el texto exacto posterior a `/wiki/` (no escribe en SQLite). |
| `pageid <id>` | Descarga los metadatos por `pageid`, los filtra al esquema `schema_version: 1` y los guarda en SQLite. |
| `--db <ruta>` | Base SQLite (por defecto `db/imslp.db`). |
| `--from-file <ruta>` | Usa un JSON local en lugar de la red (tests offline). |
| `-v`, `--verbose` | Salida detallada paso a paso. |
| `-h`, `--help` | Muestra la ayuda de uso. |

### Códigos de salida

| Código | Significado |
| :--- | :--- |
| `0` | Éxito (`title` imprime el `pageid`; `pageid` imprime `OK`). |
| `1` | Uso incorrecto o entrada inválida (subcomando desconocido, argumento vacío o `pageid` no numérico). |
| `2` | Error de red, timeout o código HTTP distinto de `200`. |
| `3` | Respuesta inválida (JSON mal formado o schema obligatorio no cumplido). |
| `4` | Obra o compositor no encontrado en IMSLP (página `"-1"`). |
| `5` | Error de base de datos SQLite. |

En cualquier caso de error (código distinto de `0`), el worker informa por `stderr` y finaliza sin escribir datos inconsistentes en la base.

---

## Contrato de la API

IMSLP expone una API Custom para listados masivos (`type=1` compositores y `type=2` obras) que fue descartada para este proyecto por no servir para consultas puntuales por ID (ver [ADR 01](Documentacion/adr/01-imslp-identifiers.md)). En su lugar, se utiliza la **Action API de MediaWiki** pública de solo lectura en `https://imslp.org/api.php`.

* **Autenticación:** Pública y anónima (no requiere API Key ni OAuth 2.0).
* **Política de `User-Agent`:** MediaWiki exige enviar un header `User-Agent` identificable en cada request (`User-Agent: api-client-IMSLP/1.0 (Redes2-Client)`). Sin este encabezado, el servidor devuelve `403 Forbidden`.

### Subcomando `title` — Resolución de `pageid`

```http
GET [https://imslp.org/api.php?action=query&format=json&titles=](https://imslp.org/api.php?action=query&format=json&titles=)<titulo>
```

`<titulo>` es la cadena exacta después de `/wiki/` codificada con URL-encoding (`curl_easy_escape`). Devuelve el `pageid` numérico asociado.

### Subcomando `pageid` — Consulta directa de metadatos

```http
GET [https://imslp.org/api.php?action=query&pageids=](https://imslp.org/api.php?action=query&pageids=)<ID>&prop=info|revisions&inprop=url&format=json
```

**Payload normalizado que conserva el cliente (`schema_version: 1`):**

El worker descarta los campos irrelevantes de la respuesta cruda de MediaWiki y genera el siguiente JSON limpio antes de persistir (ver [ADR 03](Documentacion/adr/03-meta-schema.md)):

```json
{
  "schema_version": 1,
  "pageid": 578933,
  "title": "Dialogus a due voci (Bart, Guillaume)",
  "ns": 0,
  "fullurl": "[https://imslp.org/wiki/Dialogus_a_due_voci_(Bart,_Guillaume](https://imslp.org/wiki/Dialogus_a_due_voci_(Bart,_Guillaume))",
  "touched": "2026-12-22T19:40:00Z",
  "lastrevid": 4031952
}
```

---

## Modelo de persistencia

```sql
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
```

| Campo | Valor |
| :--- | :--- |
| `asset_uri` | `imslp:page:<pageid>` (ej. `imslp:page:578933`) |
| `title` | `query.pages.<id>.title` (título de la obra o categoría del compositor) |
| `entity` | `"composer"` si `ns == 14`, `"work"` si `ns == 0` |
| `provider` | `"imslp"` (constante) |
| `meta_payload` | JSON normalizado y versionado (`schema_version: 1`) |
| `history_payload` | `meta_payload` anterior a un cambio (snapshot) |

### Verificación en SQLite

Para comprobar los registros almacenados luego de ejecutar `pageid`:

```sql
SELECT * FROM assets;
SELECT * FROM assets_history;
```

> **Nota:** SQLite exige `PRAGMA foreign_keys = ON;` en cada conexión para respetar la clave foránea; el worker lo activa al abrir la base.

---

## Flujo de la aplicación

```text
CLI (title "<titulo>" | pageid <id>)
          |
          +-- [title] --> HTTPS GET (?titles=...) -> imprime pageid (exit 0)
          |
          +-- [pageid] -> HTTPS GET (?pageids=...) (error: código 2)
                                |
                                v
                          Parsear JSON, validar y normalizar a schema_version: 1
                                |                  (error: código 3 / 4)
                                v
                          ¿Existe imslp:page:<pageid> en assets?
                                |
                                +-- No -------------> INSERT en assets
                                +-- Sí, sin cambios -> no modifica historial
                                +-- Sí, con cambios -> snapshot en assets_history + UPDATE assets
                                |                      (una sola transacción) (error: código 5)
                                v
                          Imprimir OK y terminar (código 0)
```

---

## Documentación detallada

* [Análisis de Base de Datos](Documentacion/01-BDD.md)
* [Configuración de la API de IMSLP](Documentacion/02-API_SETUP.md)
* [Arquitectura e Implementación Final](Documentacion/03-ImplementacionFinal.md)
* [Evidencias de Ejecución y SQL](Documentacion/04-Evidencias.md)
* [ADR 01 - Estrategia de identificadores y consulta directa en la API de IMSLP](Documentacion/adr/01-imslp-identificadores.md)
* [ADR 02 - Resolución previa del `pageid` para el cliente CLI](Documentacion/adr/02-IMSLP-Resolviendo-PageID.md)
* [ADR 03 - Esquema de metadatos y versionado en SQLite (`meta_payload`)](Documentacion/adr/03-meta-schema.md)
* [ADR 04 - Interfaz de línea de comandos (CLI) del cliente `api-client-IMSLP`](Documentacion/adr/04-cli-interface.md)
