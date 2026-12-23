# ADR 03: Esquema de metadatos y versionado en SQLite (`meta_payload`)

## Contexto

La Action API de MediaWiki devuelve una respuesta JSON extensa que incluye datos técnicos de transporte e información irrelevante para el dominio del trabajo (como `batchcomplete`, `normalized`, metadatos internos de revisión, etc.). Volcar esa respuesta cruda tal cual dentro de la columna `meta` de la tabla `assets` contamina la base de datos y dificulta futuras modificaciones si el proveedor cambia su interfaz.

## Decisión

El cliente `api-client-IMSLP` **no almacenará el JSON crudo completo** de MediaWiki. En su lugar, parseará la respuesta, descartará los campos irrelevantes y construirá un objeto JSON propio, mínimo y normalizado, incluyendo un campo obligatorio de versión (`schema_version`).

### Campos conservados (Versión `1`)

| Campo JSON | Tipo | Origen en MediaWiki | Descripción |
| :--- | :--- | :--- | :--- |
| `schema_version` | `integer` | Generado por el cliente | Versión del esquema del JSON (`1`). Permite migrar registros viejos si la estructura cambia en el futuro. |
| `pageid` | `integer` | `query.pages.<id>.pageid` | Identificador numérico único e inmutable de la página. |
| `title` | `string` | `query.pages.<id>.title` | Título normalizado de la obra o compositor. |
| `ns` | `integer` | `query.pages.<id>.ns` | *Namespace* de MediaWiki (`0` para obra, `14` para `Category:` / compositor). |
| `fullurl` | `string` | `query.pages.<id>.fullurl` | Enlace directo y permanente al recurso en `imslp.org`. |
| `touched` | `string` | `query.pages.<id>.touched` | Fecha y hora (ISO 8601) de la última modificación registrada en la página. |
| `lastrevid` | `integer` | `query.pages.<id>.lastrevid` | ID de la última revisión de la página (útil para detectar cambios en `assets_history`). |

### Campos descartados
Se descartan `batchcomplete`, `warnings`, `query.normalized`, `contentmodel`, `pagelanguage*`, `length` y cualquier bloque de wikitext extenso que no sea estrictamente necesario para identificar y versionar el recurso.

### Ejemplo de payload almacenado en `assets`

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

## Consecuencias

* **Positivas:** La base de datos SQLite almacena únicamente información útil, limpia y predecible. Si IMSLP o MediaWiki modifican su API en el futuro, los registros históricos pueden identificarse por `schema_version` y migrarse a una versión `2` sin ambigüedades ni pérdidas.
* **Negativas / Compensaciones:** El cliente debe implementar lógica de parseo y serialización JSON antes de ejecutar el `INSERT`/`UPDATE` en SQLite.

## Referencias

* **ADR 01 - Estrategia de identificadores de IMSLP:** [01-imslp-identifiers.md](01-imslp-identifiers.md)
* **MediaWiki Action API (`prop=info&inprop=url`):** https://www.mediawiki.org/wiki/API:Info
