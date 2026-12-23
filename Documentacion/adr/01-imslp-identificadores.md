# ADR 01: Estrategia de identificadores y consulta directa en la API de IMSLP

* **Estado:** Aceptado / En implementación
* **Fecha:** 2026-12-23
* **Autor:** Franco Spizzirri

## Contexto

El cliente `api-client-IMSLP` debe obtener metadatos de un recurso puntual de IMSLP mediante una consulta HTTP `GET` directa y persistir un payload JSON estructurado en una base de datos SQLite local (`assets` y `assets_history`).

En IMSLP coexisten dos interfaces de consulta documentadas:
1. **API Custom de IMSLP (`IMSLP:API`):** Es una interfaz propia que no es REST ni MediaWiki. Permite obtener listados masivos paginados de compositores (`type=1`) y obras (`type=2`), pero **no resulta útil para este trabajo** porque está orientada a barridos completos del catálogo y no a la consulta directa de un recurso puntual por identificador.
2. **Action API de MediaWiki (`https://imslp.org/api.php`):** Al estar IMSLP construido sobre MediaWiki, delega las consultas puntuales de páginas y metadatos en esta interfaz estándar.

Como consecuencia, los identificadores disponibles surgen de combinar las reglas de MediaWiki con las convenciones editoriales internas de IMSLP.

## Investigación: Identificadores disponibles en IMSLP

Se identificaron tres mecanismos para referenciar recursos en IMSLP según el nivel de granularidad:

### 1. `pageid` (ID numérico de MediaWiki)
* **Qué es:** Identificador entero único e inmutable que la base de datos interna de MediaWiki asigna a cada página (obra o compositor).
* **Uso en la API:** Se consulta en un único `GET` mediante el parámetro `pageids` definido por MediaWiki:
  `https://imslp.org/api.php?action=query&pageids=<ID>&prop=info|revisions&inprop=url&format=json`
* **Ventaja:** Solo contiene dígitos; no requiere *URL-encoding* complejo ni se rompe si se corrige o renombra el título de la página.

### 2. `slug` / Título exacto de página (`titles` en MediaWiki)
* **Qué es:** El identificador legible que aparece después de `/wiki/` en la URL del navegador.
  * **Obras:** `Título,_Op./Catálogo_(Apellido,_Nombre)` (ejemplo: `Dialogus_a_due_voci_(Bart,_Guillaume)`).
  * **Compositores:** `Category:Apellido,_Nombre` (ejemplo: `Category:Ben-Abraham,_Tayren_Nicole`).
* **Uso en la API:** Se consulta mediante el parámetro `titles`:
  `https://imslp.org/api.php?action=query&format=json&titles=Dialogus_a_due_voci_(Bart,_Guillaume)`
* **Desventaja:** Contiene comas, paréntesis, espacios/guiones bajos y caracteres especiales que exigen *URL-encoding* en la línea de comandos.

### 3. `fileindex` / ID de archivo (`IMSLP#####`)
* **Qué es:** Identificador numérico secuencial propio de IMSLP que apunta a un archivo individual (una partitura en PDF o grabación específica) *dentro* de la página de una obra, y no a la obra o compositor en general.

## Decisión

Se decide modificar el cliente `api-client-IMSLP` para:
1. Descartar la API Custom de listados masivos (`type=1` y `type=2`) y eliminar el paso intermedio de búsqueda por texto libre (`list=search`).
2. Recibir como entrada directa el **`pageid` numérico** (el equivalente más limpio a un ID único e inmutable para CLI).
3. Realizar un **único `GET`** directo a `https://imslp.org/api.php?action=query&pageids=<ID>&prop=info|revisions&inprop=url&format=json`.
4. **Transformar y filtrar** la respuesta de la API según un esquema propio y versionado (ver [ADR 03](03-meta-schema.md)) antes de guardarla en la columna `meta` / `meta_payload` de SQLite, utilizando `imslp:page:<pageid>` como `asset_uri`.

## Consecuencias

* **Positivas:** Flujo de red determinista y en un solo paso; alineación con el contrato real de MediaWiki; almacenamiento limpio en SQLite sin datos irrelevantes ni basura de la respuesta cruda.
* **Negativas / Compensaciones:** El usuario debe conocer previamente el `pageid` del recurso en lugar de ingresar una frase de búsqueda libre (resuelto mediante el [ADR 02](02-resolving-pageid.md) y el comando `title` del [ADR 04](04-cli-interface.md)).
* **Restricción de contexto:** Como ocurre al consumir cualquier web service externo, el cliente queda sujeto a la estructura de respuesta y políticas de uso impuestas por la interfaz del proveedor (en este caso, MediaWiki).

## Referencias

* **MediaWiki Action API (`pageids` y `titles`):** https://www.mediawiki.org/wiki/API:Query
* **Documentación de la API propia de IMSLP (`type=1`, `type=2` y `fileindex`):** https://imslp.org/wiki/IMSLP:API
* **Manual de estilo de IMSLP:** https://imslp.org/wiki/IMSLP:Manual_of_Style
* **Endpoint y ayuda autogenerada del servidor:** https://imslp.org/api.php
