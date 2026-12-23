# Contrato del Proyecto — `api-client-IMSLP`

**Materia:** Redes de las Computadoras II  
**Alumno:** Franco Spizzirri  
**Proveedor asignado:** IMSLP (*International Music Score Library Project / Petrucci Music Library*)  
**Repositorio:** `https://github.com/Franco-Spizzirri/api-client-IMSLP`  

---

## 1. Propósito y naturaleza del sistema

`api-client-IMSLP` es un proceso *worker* de línea de comandos (CLI), escrito en **C** bajo entorno **Linux**, cuyo objetivo es consultar de forma automatizada metadatos públicos de obras musicales y compositores expuestos por la **MediaWiki Action API** de IMSLP, validar y normalizar su estructura bajo un esquema JSON versionado propio (`schema_version: 1`) y persistirlos en una base de datos **SQLite** siguiendo un modelo unificado tipo *"second brain"* (`assets` y `assets_history`).

---

## 2. Alcance (Qué hace y qué NO hace)

### 2.1. Dentro del alcance (Obligatorio)

* Ejecutar consultas de solo lectura (`HTTP/1.1 GET` sobre `HTTPS` en el puerto `443`) contra `https://imslp.org/api.php` utilizando `libcurl`:
  * **Resolución de `pageid` (subcomando `title`):** `GET https://imslp.org/api.php?action=query&format=json&titles=<titulo>`
  * **Consulta directa de metadatos (subcomando `pageid`):** `GET https://imslp.org/api.php?action=query&pageids=<ID>&prop=info|revisions&inprop=url&format=json`
* Enviar un encabezado `User-Agent` identificable (`api-client-IMSLP/1.0 (Redes2-Client)`) conforme a la política de acceso de MediaWiki.
* Exponer una interfaz CLI con dos subcomandos deterministas (ver `ADR 04`):
  1. `./api-client-IMSLP title "<titulo>"`: resuelve e imprime el `pageid` numérico en `stdout` sin modificar SQLite.
  2. `./api-client-IMSLP pageid <ID>`: descarga los metadatos por `pageid`, filtra al esquema versionado, persiste en SQLite e imprime `OK` en `stdout`.
* Parsear y validar la respuesta JSON mediante `cJSON`, descartando campos irrelevantes de MediaWiki y construyendo un payload limpio con `"schema_version": 1` (`pageid`, `title`, `ns`, `fullurl`, `touched`, `lastrevid`; ver `ADR 03`).
* Utilizar el formato `imslp:page:<pageid>` como clave lógica en `assets.asset_uri`.
* Persistir los registros en SQLite respetando estrictamente el esquema de tablas definido por la cátedra (`assets` y `assets_history`), activando integridad referencial (`PRAGMA foreign_keys = ON;`).
* Garantizar la preservación histórica: ante una actualización de metadatos de un `asset_uri` existente, almacenar previamente el snapshot en `assets_history` dentro de una misma transacción SQL antes de actualizar `assets`.

### 2.2. Fuera del alcance

* **No** utiliza la API Custom de IMSLP para listados masivos paginados (`type=1` compositores y `type=2` obras; descartada en `ADR 01`).
* **No** realiza búsquedas por texto libre (`list=search`).
* **No** almacena el JSON crudo completo devuelto por MediaWiki.
* **No** realiza operaciones de escritura, edición, autenticación de usuario ni creación de cuentas sobre IMSLP (no utiliza `POST` ni credenciales).
* **No** descarga archivos binarios de partituras (`.pdf`) ni grabaciones de audio (`.mp3`/`.ogg`); extrae únicamente los metadatos estructurados de la página.
* **No** incluye un subcomando CLI de lectura de la base de datos (la inspección se realiza directamente mediante SQL en `sqlite3`).
* **No** modifica ni agrega columnas al esquema SQL oficial de las tablas `assets` y `assets_history` provisto por la cátedra.
* **No** garantiza funcionamiento nativo en Windows fuera de entornos POSIX/WSL, siendo Linux el entorno objetivo establecido.

---

## 3. Contrato de interfaz y manejo de errores

### 3.1. Entradas aceptadas

* **Subcomando `title`:** cadena no vacía correspondiente al título exacto posterior a `/wiki/` en IMSLP (codificada con *URL-encoding* antes de enviarse por red), por ejemplo `"Dialogus_a_due_voci_(Bart,_Guillaume)"` o `"Category:Ben-Abraham,_Tayren_Nicole"`.
* **Subcomando `pageid`:** identificador numérico entero positivo correspondiente al `pageid` de MediaWiki (por ejemplo `578933`).

### 3.2. Política ante cambios de esquema del proveedor (Versionado)

* **Falta un campo obligatorio o tiene un tipo de dato distinto al esperado:** El worker abortará con código de salida `3`, informando el error por `stderr` y sin escribir ni modificar filas en SQLite.
* **Campos adicionales de MediaWiki no contemplados:** Se descartan durante la normalización al esquema propio `schema_version: 1`. Si en el futuro cambia la API del proveedor o se requieren nuevos campos, se definirá un `schema_version: 2` manteniendo compatibilidad e identificando la versión de cada registro almacenado.
* **Variación en metadatos del recurso:** Se detecta comparando el `meta_payload` normalizado contra el almacenado en `assets`; si difiere, se dispara el resguardo previo en `assets_history`.

### 3.3. Códigos de salida garantizados

| Código | Condición | Impacto en Base de Datos |
| :--- | :--- | :--- |
| `0` | Operación completada con éxito (`title` imprime `pageid`; `pageid` imprime `OK`). | Consistente (transacción confirmada o sin cambios). |
| `1` | Error de argumentos CLI, subcomando inválido, título vacío o `pageid` no numérico. | Ninguno (no abre conexión). |
| `2` | Error de red, DNS, timeout TLS o respuesta HTTP distinta de `200 OK`. | Ninguno. |
| `3` | Error de parseo JSON o incumplimiento del contrato de schema obligatorio. | Ninguno. |
| `4` | Recurso no encontrado en IMSLP (página `"-1"`). | Ninguno. |
| `5` | Error de apertura, integridad referencial o escritura en SQLite. | Ninguno (`ROLLBACK` automático). |

---

## 4. Criterios de aceptación

El proyecto se considerará finalizado y listo para evaluación cuando cumpla:

1. Compilación limpia mediante `make` en Linux sin errores ni advertencias críticas (`-Wall -Wextra`).
2. Ejecución exitosa de `./api-client-IMSLP title "<titulo>"` devolviendo el `pageid` correcto sin tocar la base de datos.
3. Ejecución exitosa de `./api-client-IMSLP pageid <ID>` contra la API real de IMSLP para al menos una obra musical y un compositor, devolviendo `OK`.
4. Verificación directa mediante `SELECT * FROM assets;` comprobando `asset_uri = imslp:page:<pageid>`, `json_valid(meta_payload) = 1` y presencia de `"schema_version": 1`.
5. Ejecución repetida del mismo `pageid` verificando idempotencia (sin duplicados en `assets` ni registros innecesarios en `assets_history`).
6. Simulación de cambio en metadatos verificando la creación automática del snapshot previo en `assets_history` y la actualización de `updated_at` en `assets`.
7. Ejecución exitosa de la suite de pruebas automatizadas (`make test`) cubriendo todos los códigos de error (`1` a `5`).
