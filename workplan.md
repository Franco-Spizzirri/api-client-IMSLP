# Workplan — `api-client-IMSLP`

**Alumno:** Franco Spizzirri  
**Materia:** Redes de las Computadoras II  
**Fecha de actualización:** Miércoles 23 de diciembre de 2026  

---

## 1. Hitos y cronograma de trabajo

| Fase | Tarea | Entregable / Artefacto | Fecha | Estado |
| :--- | :--- | :--- | :--- | :--- |
| **1. Definición inicial** | Creación del repositorio, primera definición del contrato técnico, esquema de BD y planificación. | `README.md`, `contrato-proyecto-IMSLP.md`, `workplan.md` | 10/12/2026 | Completado |
| **2. Prototipado y Base de Datos** | Prueba de endpoints reales de MediaWiki, captura de fixtures JSON y creación del DDL oficial. | `db/schema.sql`, `tests/fixtures/*.json` | 10/12/2026 | Completado |
| **3. Núcleo CLI y Red (`libcurl`)** | Estructura del proyecto en C, `Makefile`, parseo de argumentos y cliente HTTPS GET con `User-Agent`. | `Makefile`, `include/*.h`, `src/main.c`, `src/input.c`, `src/http.c` | 11/12/2026 | Completado |
| **4. Validación JSON (`cJSON`)** | Implementación inicial del parser/validador JSON y detección de entidad (`work` / `composer`). | `src/schema.c` | 11/12/2026 | Completado |
| **5. Persistencia e Historial (`SQLite3`)** | Implementación de acceso a SQLite con `PRAGMA foreign_keys = ON`, `INSERT`, comparación y transacción de `assets_history`. | `src/db.c` | 12/12/2026 | Completado |
| **6. Testing inicial** | Desarrollo de script de integración offline con fixtures (`make test`). | `tests/run_tests.sh`, `tests/fixtures/*.json` | 13/12/2026 | Completado |
| **7. ADRs y revisión de arquitectura** | Redacción de los 4 ADRs (descarte de API Custom `type=1`/`2`, resolución de `pageid`, esquema `schema_version: 1` e interfaz CLI `title`/`pageid`) y alineación de `README.md`, contrato y workplan. | `Documentacion/adr/01..04.md`, `README.md`, `contrato-proyecto-IMSLP.md`, `workplan.md` | 23/12/2026 | Completado |
| **8. Refactorización según ADRs 01–04** | Adaptar el código en C (`src/input.c`, `src/http.c`, `src/schema.c`, `src/db.c`) a los subcomandos `title` y `pageid`, `asset_uri = imslp:page:<pageid>` y serialización `schema_version: 1`, más pruebas finales con `SELECT * FROM assets;`. | Código C actualizado, `tests/run_tests.sh` actualizado, evidencias SQL | Pendiente | En curso |

---

## 2. Dependencias entre tareas (Ruta crítica)

```text
[1. Contrato y README inicial]
              │
              ▼
[2. DDL SQLite + Fixtures IMSLP]
              │
              ├──────────────────────────┐
              ▼                          ▼
[3. CLI + Cliente libcurl]      [4. Validador cJSON]
              │                          │
              └────────────┬─────────────┘
                           ▼
             [5. Persistencia SQLite + Historial]
                           │
                           ▼
             [6. Suite de Tests inicial (make test)]
                           │
                           ▼
             [7. ADRs 01–04 + Revisión Documental]
                           │
                           ▼
             [8. Refactorización C + Evidencias SQL]
```

---

## 3. Política de control de versiones (Git)

* Cada fase completada se registrará mediante commits atómicos y descriptivos seguidos de `git push` al repositorio remoto `origin/main` para mantener trazabilidad incremental del desarrollo.
* Las pruebas experimentales o refactorizaciones mayores se desarrollarán en ramas auxiliares (`feature/*`) antes de integrarse a `main`.
