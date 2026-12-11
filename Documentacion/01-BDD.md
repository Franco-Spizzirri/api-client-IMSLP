# Base de Datos y Modelo de Persistencia (SQLite3)

Análisis del modelo de persistencia del cliente de IMSLP (```db/schema.sql```).

## Modelo de datos

La base de datos (```imslp_assets.db``` por defecto, configurable con ```--db```) consta de dos tablas con integridad referencial estricta (```PRAGMA foreign_keys = ON;``` activado en cada conexión por ```src/db.c```):

| Tabla | Rol |
| :--- | :--- |
| ```assets``` | Estado **vigente** de cada obra o compositor consultado (una fila única por ```asset_uri```). |
| ```assets_history``` | Versiones **anteriores** (```history_payload```) guardadas automáticamente cada vez que cambia el contenido de un recurso existente. |

```mermaid
erDiagram
    assets ||--o{ assets_history : "snapshots previos"

    assets {
        INTEGER id PK
        TEXT asset_uri UK
        TEXT title
        TEXT entity
        TEXT provider
        TEXT meta_payload
        DATETIME created_at
        DATETIME updated_at
    }

    assets_history {
        INTEGER id PK
        INTEGER asset_id FK
        TEXT history_payload
        DATETIME changed_at
    }
```

## Reglas de integridad y transaccionalidad

* **Identificador único (```asset_uri```):** URL canónica normalizada con esquema ```https://``` (```[https://imslp.org/wiki/](https://imslp.org/wiki/)...```).
* **Polimorfismo (```meta_payload```):** Almacena el objeto JSON completo devuelto por MediaWiki (```pageid```, ```ns```, ```title```, ```fullurl```, ```touched```, ```lastrevid```, ```revisions```) sin perder metadatos específicos según sea obra (```work```) o compositor (```composer```).
* **Atomicidad (```BEGIN``` / ```COMMIT``` / ```ROLLBACK```):** Cuando un recurso ya existe y su ```meta_payload``` cambió, ```db_upsert_asset``` inserta primero la copia anterior en ```assets_history``` y luego actualiza ```assets``` dentro de una única transacción. Si falla cualquier paso, se ejecuta ```ROLLBACK```.
* **Idempotencia:** Si el ```meta_payload``` entrante es idéntico al vigente, no se modifican tablas ni se generan registros duplicados en ```assets_history```.

## Consultas SQL de verificación

```sql
-- 1. Recursos vigentes almacenados
SELECT id, entity, title, asset_uri, updated_at FROM assets;

-- 2. Historial de cambios por recurso
SELECT a.title, h.changed_at, length(h.history_payload) AS bytes_snapshot
FROM assets a
JOIN assets_history h ON h.asset_id = a.id
ORDER BY h.changed_at;
```
