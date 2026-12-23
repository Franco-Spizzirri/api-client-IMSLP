# ADR 04: Interfaz de línea de comandos (CLI) del cliente `api-client-IMSLP`

* **Estado:** Propuesto / En revisión
* **Fecha:** 2026-12-23
* **Autor:** Franco Spizzirri

## Contexto

En el [ADR 02](02-resolving-pageid.md) se documentó cómo resolver manualmente el `pageid` desde el navegador. Sin embargo, para que el flujo sea cómodo, automatizable y no dependa de herramientas externas, la propia utilidad CLI debe ofrecer un modo para resolver el `pageid` a partir de un título y otro modo para obtener y persistir los metadatos del recurso en SQLite.

## Decisión

El ejecutable `api-client-imslp` expondrá **dos subcomandos** simples y deterministas:

### 1. Subcomando `title` (Resolución de ID)
Consulta la API de MediaWiki con el parámetro `titles`, **no modifica la base de datos SQLite** e imprime únicamente el `pageid` numérico por salida estándar (`stdout`).

```bash
$ ./api-client-imslp title "Dialogus_a_due_voci_(Bart,_Guillaume)"
578933
```

* **Entrada:** Cadena de texto correspondiente al título exacto (lo que figura después de `/wiki/` en IMSLP, incluyendo `Category:` para compositores).
* **Salida en éxito (`exit 0`):** El entero `pageid` en una sola línea.
* **Salida en error (`exit != 0`):** Mensaje descriptivo en `stderr` si la página no existe o falla la conexión.

### 2. Subcomando `pageid` (Descarga y persistencia)
Realiza un `GET` directo por `pageid`, filtra la respuesta según el esquema versionado definido en el [ADR 03](03-meta-schema.md), guarda el registro en SQLite (`assets` y `assets_history`) e imprime `OK`.

```bash
$ ./api-client-imslp pageid 578933
OK
```

* **Entrada:** Identificador numérico `pageid`.
* **Salida en éxito (`exit 0`):** La cadena `OK`.
* **Salida en error (`exit != 0`):** Mensaje descriptivo en `stderr` si el ID es inválido, no existe en IMSLP, falla la red o falla la escritura en SQLite.

### Verificación en base de datos
La lectura e inspección de los datos persistidos no se implementa como subcomando adicional de la CLI, sino que se verifica directamente sobre SQLite:

```sql
SELECT * FROM assets;
```

## Consecuencias

* **Positivas:** Interfaz mínima, fácil de encadenar en scripts (*piping*) y alineada con la filosofía Unix (salidas limpias en `stdout`, errores en `stderr`). Resuelve el problema de obtención del `pageid` sin obligar al usuario a abrir el navegador.
* **Negativas / Compensaciones:** Si el usuario desea consultar registros guardados sin usar el cliente `sqlite3`, deberá ejecutar una consulta SQL directa sobre el archivo `.db`.

## Referencias

* **ADR 01 - Estrategia de identificadores de IMSLP:** [01-imslp-identifiers.md](01-imslp-identifiers.md)
* **ADR 02 - Resolución previa del `pageid`:** [02-resolving-pageid.md](02-resolving-pageid.md)
* **ADR 03 - Esquema de metadatos y versionado:** [03-meta-schema.md](03-meta-schema.md)
