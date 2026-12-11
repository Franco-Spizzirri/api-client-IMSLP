# Arquitectura e Implementación Final (api-client-IMSLP)

## 1. Arquitectura modular

```text
main.c (CLI y orquestación de lote)
  ├── input.c   ──► Parseo de flags (--db, --ingest, --from-file, --verbose) [exit 1]
  ├── http.c    ──► Cliente HTTPS GET en 2 pasos con libcurl                  [exit 2]
  ├── schema.c  ──► Validación cJSON, normalización https: y clasificación    [exit 3 / 4]
  └── db.c      ──► Persistencia transaccional e historial en SQLite3         [exit 5]
```

## 2. Diagrama de secuencia (consulta en vivo)

```mermaid
sequenceDiagram
    actor U as Usuario
    participant CLI as main.c / input.c
    participant HTTP as http.c (libcurl)
    participant API as IMSLP MediaWiki API
    participant JSON as schema.c (cJSON)
    participant DB as db.c (SQLite3)

    U->>CLI: ./api-client-IMSLP "Moonlight Sonata"
    CLI->>HTTP: Buscar título canónico (list=search)
    HTTP->>API: HTTPS GET /api.php?list=search...
    API-->>HTTP: 200 OK (title: "Moonlight sonata")
    CLI->>HTTP: Consultar metadatos (prop=info|revisions)
    HTTP->>API: HTTPS GET /api.php?prop=info|revisions...
    API-->>HTTP: 200 OK (JSON página)
    CLI->>JSON: Validar contrato y clasificar entidad
    JSON-->>CLI: ImslpAsset (entity="work", https://...)
    CLI->>DB: Transacción upsert (assets / assets_history)
    DB-->>CLI: OK (insertado / actualizado / sin cambios)
    CLI-->>U: Resultado por consola (exit 0)
```

## 3. Decisiones de diseño y seguridad

| Decisión | Justificación técnica |
| :--- | :--- |
| **Búsqueda en 2 pasos (```search``` + ```info```)** | Permite ingresar nombres naturales sin exigir el título exacto de MediaWiki ni prefijos ```Category:```. |
| **Normalización de protocolo a ```https://```** | IMSLP suele devolver ```fullurl``` con ```http://``` o sin esquema (```//imslp.org/...```); ```schema.c``` unifica la URI antes de persistir para evitar duplicados. |
| **Clasificación por namespace (```ns```)** | ```ns == 14``` identifica inequívocamente páginas de compositores (```composer```) y ```ns == 0``` obras (```work```). |
| **Sentencias preparadas (```sqlite3_bind_*```)** | Todos los campos externos (```title```, ```asset_uri```, ```meta_payload```) se enlazan mediante parámetros SQLite, eliminando riesgos de inyección SQL. |
| **Modo ```--from-file``` integrado en el binario** | Permite ejecutar pruebas de integración end-to-end offline (```make test```) sobre el binario real de producción sin código de test compilado adentro. |
