# Workplan — `api-client-IMSLP`

**Alumno:** Franco Spizzirri  
**Materia:** Redes de las Computadoras II  
**Fecha objetivo de entrega:** Martes 15 de diciembre de 2026  

---

## 1. Hitos y cronograma de trabajo

| Fase | Tarea | Entregable / Artefacto | Fecha | Estado |
| :--- | :--- | :--- | :--- | :--- |
| **1. Definición** | Creación del repositorio, definición del contrato técnico de la API de IMSLP, esquema de BD y planificación. | `README.md`, `contrato-proyecto-IMSLP.md`, `workplan.md` | 10/12/2026 | Completado |
| **2. Prototipado y Base de Datos** | Prueba de endpoints reales de MediaWiki (`list=search` y `prop=info\|revisions`), captura de fixtures JSON y creación del DDL oficial. | `db/schema.sql`, `tests/fixtures/*.json` | 10/12/2026 | Completado|
| **3. Núcleo CLI y Red (`libcurl`)** | Estructura del proyecto en C, `Makefile`, parseo de argumentos (`--db`, `--ingest`, `--from-file`, `--verbose`) y cliente HTTPS GET con `User-Agent`. | `Makefile`, `include/*.h`, `src/main.c`, `src/input.c`, `src/http.c` | 11/12/2026 | Completado |
| **4. Validación JSON (`cJSON`)** | Implementación del parser/validador de schema obligatorio, normalización `https:`, detección de entidad (`work` / `composer`) y serialización de `meta_payload`. | `src/schema.c` | 11/12/2026 | Completado |
| **5. Persistencia e Historial (`SQLite3`)** | Implementación de acceso a SQLite con `PRAGMA foreign_keys = ON`, búsqueda por `asset_uri`, `INSERT`, comparación y transacción de `assets_history`. | `src/db.c` | 12/12/2026 | Completado |
| **6. Testing y Verificación** | Desarrollo de script de integración offline con fixtures (`make test`), validando todos los códigos de salida (`0` a `4`), idempotencia e historial. | `tests/run_tests.sh`, `tests/fixtures/*.json` | 13/12/2026 | Completado |
| **7. Documentación y Evidencias** | Ejecución por lote contra la API real de IMSLP, (`--ingest batch.json`), verificación SQL (`assets` y `assets_history`) y documentación final del proyecto. | `README.md`, `contrato-proyecto-IMSLP,md`, `workplan.md`, `batch.json` | 14/12/2026 | Completado |

---

## 2. Dependencias entre tareas (Ruta crítica)

    [1. Contrato y README]
              │
              ▼
    [2. DDL SQLite + Fixtures IMSLP]
              │
              ├──────────────────────────┐
              ▼                          ▼
    [3. CLI + Cliente libcurl]   [4. Validador cJSON]
              │                          │
              └────────────┬─────────────┘
                           ▼
              [5. Persistencia SQLite + Historial]
                           │
                           ▼
              [6. Suite de Tests (make test)]
                           │
                           ▼
              [7. Documentación y Evidencias Finales]

---

## 3. Política de control de versiones (Git)

* Cada fase completada se registrará mediante commits atómicos y descriptivos seguidos de `git push` al repositorio remoto `origin/main` para mantener trazabilidad incremental del desarrollo.
* Las pruebas experimentales o refactorizaciones mayores se desarrollarán en ramas auxiliares (`feature/*`) antes de integrarse a `main`.
