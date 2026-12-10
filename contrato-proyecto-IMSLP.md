# Contrato del Proyecto — `api-client-IMSLP`

**Materia:** Redes de las Computadoras II  
**Alumno:** Franco Spizzirri  
**Proveedor asignado:** IMSLP (*International Music Score Library Project / Petrucci Music Library*)  
**Repositorio:** `https://github.com/Franco-Spizzirri/api-client-IMSLP`  

---

## 1. Propósito y naturaleza del sistema

`api-client-IMSLP` es un proceso *worker* de línea de comandos (CLI), escrito en **C** bajo entorno **Linux**, cuyo objetivo es consultar de forma automatizada metadatos públicos de obras musicales y compositores expuestos por la **MediaWiki Action API** de IMSLP, validar su estructura JSON y persistirlos en una base de datos **SQLite** siguiendo un modelo unificado tipo *"second brain"* (`assets` y `assets_history`).

---

## 2. Alcance (Qué hace y qué NO hace)

### 2.1. Dentro del alcance (Obligatorio)

- Ejecutar consultas de solo lectura (`HTTP/1.1 GET` sobre `HTTPS` en el puerto `443`) contra `https://imslp.org/api.php` utilizando `libcurl`:
  - **Búsqueda (`ns=0` obras y `ns=14` compositores):** `GET https://imslp.org/api.php?action=query&list=search&srsearch=<consulta>&srnamespace=0|14&format=json`
  - **Metadatos de página:** `GET https://imslp.org/api.php?action=query&prop=info|revisions&inprop=url&rvprop=content&rvslots=main&titles=<titulo>&format=json`
- Enviar un encabezado `User-Agent` identificable (`api-client-IMSLP/1.0 (Redes2-Client)`) conforme a la política de acceso de MediaWiki.
- Soportar tres modos de entrada por línea de comandos:
  1. Consulta individual por nombre de obra musical o compositor (`./api-client-IMSLP "Moonlight Sonata"`).
  2. Ingesta por lote desde archivo JSON (`./api-client-IMSLP --ingest batch.json`).
  3. Modo offline desde archivo fixture local para pruebas sin red (`./api-client-IMSLP --from-file <ruta.json> "<consulta>"`).
- Parsear y validar la respuesta JSON mediante `cJSON`, exigiendo el cumplimiento de los campos obligatorios del contrato (`query`, `query.pages`, `pageid`, `title`, `fullurl`).
- Normalizar el campo `fullurl` anteponiendo el esquema `https:` cuando la API devuelva una URL protocol-relative (`//imslp.org/...`) antes de guardarlo en `assets.asset_uri`.
- Persistir los registros en SQLite respetando estrictamente el esquema de tablas definido por la cátedra (`assets` y `assets_history`), activando integridad referencial (`PRAGMA foreign_keys = ON;`).
- Garantizar la preservación histórica: ante una actualización de metadatos de un `asset_uri` existente, almacenar previamente el snapshot en `assets_history` dentro de una misma transacción SQL antes de actualizar `assets`.


### 2.2. Fuera del alcance

* **No** realiza operaciones de escritura, edición, autenticación de usuario ni creación de cuentas sobre IMSLP (no utiliza `POST` ni credenciales).
* **No** descarga archivos binarios de partituras (`.pdf`) ni grabaciones de audio (`.mp3`/`.ogg`); extrae únicamente los metadatos estructurados de la página.
* **No** modifica ni agrega columnas al esquema SQL oficial de las tablas `assets` y `assets_history` provisto por la cátedra.
* **No** garantiza funcionamiento nativo en Windows fuera de entornos POSIX/WSL, siendo Linux el entorno objetivo establecido.

---

## 3. Contrato de interfaz y manejo de errores

### 3.1. Entradas aceptadas

* Cadena de texto no vacía representando el nombre de una obra o compositor (codificada con *URL-encoding* antes de enviarse por red).
* Archivo JSON válido en `--ingest` con formato de arreglo de cadenas (ej. `["Moonlight Sonata", "Ludwig van Beethoven"]`).

### 3.2. Política ante cambios de esquema del proveedor (Polimorfismo)

* **Falta un campo obligatorio o tiene un tipo de dato distinto al esperado:** El worker aborterá con código de salida `3`, informando el error por `stderr` y sin escribir ni modificar filas en SQLite.
* **Aparición de campos adicionales desconocidos:** Se conservan íntegros dentro de `meta_payload` (almacenamiento polimórfico) y se reportan en modo `--verbose`.
* **Variación en campos opcionales o valores:** Se detecta comparando el `meta_payload` normalizado contra el almacenado; si difiere, se dispara el resguardo en `assets_history`.

### 3.3. Códigos de salida garantizados

| Código | Condición | Impacto en Base de Datos |
| :--- | :--- | :--- |
| `0` | Operación completada con éxito (alta, actualización con historial o sin cambios). | Consistente (transacción confirmada o sin cambios). |
| `1` | Error de argumentos CLI, consulta vacía o archivo `--ingest` inválido. | Ninguno (no abre conexión). |
| `2` | Error de red, DNS, timeout TLS o respuesta HTTP distinta de `200 OK`. | Ninguno. |
| `3` | Error de parseo JSON o incumplimiento del contrato de schema obligatorio. | Ninguno. |
| `4` | Recurso no encontrado en IMSLP (`query.search` vacío o página `"-1"`). | Ninguno. |
| `5` | Error de apertura, integridad referencial o escritura en SQLite. | Ninguno (`ROLLBACK` automático). |

---

## 4. Criterios de aceptación

El proyecto se considerará finalizado y listo para evaluación cuando cumpla:

1. Compilación limpia mediante `make` en Linux sin errores ni advertencias críticas (`-Wall -Wextra`).
2. Ejecución exitosa contra la API real de IMSLP para al menos una obra musical y un compositor, verificando la inserción en `assets` con `json_valid(meta_payload) = 1`.
3. Ejecución repetida del mismo recurso verificando idempotencia (sin duplicados en `assets` ni registros innecesarios en `assets_history`).
4. Simulación de cambio en metadatos verificando la creación automática del snapshot previo en `assets_history` y la actualización de `updated_at` en `assets`.
5. Ejecución exitosa de la suite de pruebas automatizadas (`make test`) cubriendo todos los códigos de error (`1` a `5`).
