Markdown# api-client-IMSLP

## Cliente en C para consumir la MediaWiki Action API de IMSLP (metadata pública)

### Autor: Franco Spizzirri

---

## Descripción

Worker (proceso de línea de comandos) escrito en C que consulta la **MediaWiki Action API** de **IMSLP (International Music Score Library Project / Petrucci Music Library)**, obtiene los metadatos públicos asociados a obras musicales o compositores y los persiste en una base **SQLite** siguiendo un paradigma de *"second brain"*: el recurso externo se guarda de forma polimórfica (JSON en una columna `TEXT`) bajo el esquema oficial de tablas de la cátedra, permitiendo detectar y versionar cambios en el recurso a lo largo del tiempo mediante digests SHA-256 calculados en memoria.

Uso previsto:

```bash
./imslp_client "Moonlight Sonata"
./imslp_client "Ludwig van Beethoven"
DependenciasAparte de la glibc, el proyecto usa únicamente dos librerías externas:LibreríaPara qué se usaOpenSSL (libssl, libcrypto)Canal seguro TLS 1.2/1.3 sobre el socket TCP (imslp.org:443) y cálculo SHA-256 en memoria para comparar payloadsSQLite3 (libsqlite3)Persistencia transaccional en un archivo .dbNo utiliza libcurl ni parsers externos. Quedan dentro de la glibc o son implementación propia:Sockets TCP (socket, connect, setsockopt para timeouts) y resolución DNS (getaddrinfo): glibc.Armado y lectura de HTTP/1.1 (incluyendo manejo de Transfer-Encoding: chunked, redirecciones y header User-Agent): código propio (src/http.c), sobre el canal cifrado que abre src/tls.c.Parser/serializador JSON, validación del schema fijo y poda: código propio (src/json.c, src/schema.c).Requisitos previosLinux, o WSL en Windows.Compilador gcc y make.Paquetes de desarrollo (Debian/Ubuntu):Bashsudo apt install build-essential libssl-dev libsqlite3-dev
Salida a internet por el puerto 443 hacia imslp.org.Opcional: la CLI sqlite3 para inspeccionar la base de datos.Compilación y usoBashmake                                  # genera ./imslp_client
./imslp_client --init-db              # crea las tablas (una sola vez)
./imslp_client "Moonlight Sonata"
Otros objetivos del Makefile:Bashmake test        # tests locales de unidad e integración, sin internet
make test-red    # pruebas con conexión real a imslp.org:443 (requiere internet)
make clean       # borra build/ y ./imslp_client
Comandos CLIComandoDescripción./imslp_client "<obra o compositor>"Busca en IMSLP, obtiene la metadata de la página coincidente, la valida, la guarda y versiona si cambió el recurso../imslp_client --init-dbCrea las tablas assets y assets_history si no existen../imslp_client --db <ruta> ...Usa otra base de datos. Por defecto, db/redes2.db../imslp_client --helpMuestra la ayuda de uso.Códigos de salidaCódigoSignificado0Ejecución exitosa.2Uso incorrecto: argumentos faltantes, consulta vacía o flags inválidos.3Error de red o TLS: fallo DNS, conexión rechazada, timeout o certificado TLS inválido.4La API de IMSLP respondió con error HTTP (4xx o 5xx), o la búsqueda no arrojó resultados.5Datos inválidos: respuesta no es JSON válido, error de API MediaWiki o incumplimiento del schema fijo.6Error de base de datos (por ejemplo, tablas inexistentes: ejecutar --init-db).Ante cualquier código distinto de 0, el worker aborta de forma controlada sin modificar ni insertar registros en la base.Flujo de la aplicaciónPlaintext./imslp_client "<consulta>"
        │
        ▼
Validar argumento CLI (no vacío, URL-encode)
        │
        ▼
Socket TCP a imslp.org:443  →  handshake TLS (OpenSSL)
        │
        ▼
Paso 1: GET /api.php?action=query&list=search&srsearch=<consulta>&format=json
        │
        ├── sin resultados o error HTTP → mensaje claro y salida controlada
        └── toma query.search[0].title
                │
                ▼
Paso 2: GET /api.php?action=query&prop=info|revisions&inprop=url&rvprop=content&rvslots=main&titles=<title>&format=json
        │
        ├── error HTTP (4xx/5xx) → mensaje claro y salida controlada
        └── 200 OK → parsear JSON
                │
                ▼
        Validar contra el schema fijo de MediaWiki
        ├── falta campo obligatorio o tipo incorrecto → error controlado (exit 5), no guarda nada
        └── campos desconocidos → se podan (se informa por consola)
                │
                ▼
        Calcular SHA-256 del payload validado en memoria
                │
                ▼
        ¿Existe asset_uri en la base?
        ├── No → INSERT en assets
        ├── Sí, mismo hash que el meta_payload guardado → UPDATE de updated_at en assets
        └── Sí, distinto hash → copiar meta_payload previo a assets_history y luego UPDATE en assets
Contrato con el API externo (IMSLP / MediaWiki Action API)IMSLP corre sobre MediaWiki, por lo que expone su interfaz REST/RPC pública en /api.php. Documentación oficial: https://www.mediawiki.org/wiki/API:Query.Endpoint basePlaintextGET [https://imslp.org/api.php](https://imslp.org/api.php)
Autenticación y política de accesoSin credenciales: La consulta de metadatos y contenido público de IMSLP es abierta; no requiere API Key ni OAuth 2.0.Header User-Agent obligatorio: De acuerdo con la política de uso de MediaWiki, toda solicitud HTTP debe incluir una cabecera User-Agent identificable (ej. User-Agent: api-client-IMSLP/1.0 (Redes2-Client)). Las peticiones sin User-Agent o con agentes genéricos bloqueados reciben 403 Forbidden.Solo lectura: El alcance del cliente se limita exclusivamente a operaciones GET de lectura (action=query).Request 1: Búsqueda de obra o compositorPlaintextGET [https://imslp.org/api.php?action=query&list=search&srsearch=](https://imslp.org/api.php?action=query&list=search&srsearch=)<consulta>&format=json
ParámetroUbicaciónValorObligatorioactionqueryquerySílistquerysearchSísrsearchqueryTexto de búsqueda URL-encoded (obra o compositor)SíformatqueryjsonSíDe esta respuesta se extrae query.search[0].title (título canónico de la página más relevante en IMSLP) para alimentar la segunda consulta. Si query.search viene vacío ([]), el programa informa que no hubo coincidencias y finaliza con código 4.Request 2: Obtención de metadatos de la páginaPlaintextGET [https://imslp.org/api.php?action=query&prop=info](https://imslp.org/api.php?action=query&prop=info)|revisions&inprop=url&rvprop=content&rvslots=main&titles=<titulo>&format=json
ParámetroUbicaciónValorObligatorioactionqueryquerySípropqueryinfo|revisionsSíinpropqueryurl (solicita fullurl y canonicalurl de la página)Sírvpropquerycontent (solicita el wikitexto de la ficha de obra/compositor)Sírvslotsquerymain (slot principal de contenido en MediaWiki)SítitlesqueryTítulo exacto obtenido en el Paso 1, URL-encodedSíformatqueryjsonSíResponse esperada (schema)En MediaWiki, query.pages es un objeto diccionario cuya clave dinámica es el pageid numérico en formato string (ej. "14825"). Dentro de ese nodo se esperan los siguientes campos:CampoTipoDescripciónbatchcompletestringIndicador de lote completo de MediaWiki (opcional en raíz)queryobjectContenedor principal de la respuestaquery.pagesobjectMapa indexado por <pageid>query.pages.<id>.pageidnumberIdentificador numérico único de la páginaquery.pages.<id>.nsnumberNamespace de MediaWiki (0 para obras, 14 para categorías/compositores)query.pages.<id>.titlestringTítulo canónico de la página en IMSLPquery.pages.<id>.fullurlstringURL pública completa de la obra o compositorquery.pages.<id>.touchedstringTimestamp ISO-8601 de última modificaciónquery.pages.<id>.lastrevidnumberID de la última revisiónquery.pages.<id>.revisionsarrayLista con la revisión actual y su contenido wikitexto (slots.main["*"])Schema mutable / polimorfismoLa respuesta de IMSLP/MediaWiki presenta polimorfismo estructural por tres motivos:La clave intermedia dentro de query.pages es dinámica (cambia según el pageid de cada obra o compositor).Dependiendo de si el resultado es una obra (ns: 0) o la categoría de un compositor (ns: 14), ciertos atributos (como revisions o metadatos de protección/redirección) pueden estar presentes o ausentes.Actualizaciones en la versión de MediaWiki de IMSLP pueden incorporar nuevos campos en info o revisions sin previo aviso.Por este motivo se persiste el payload en formato JSON (meta_payload) en lugar de columnas rígidas por cada atributo musical.Schema fijo y política ante cambiosAunque meta_payload es polimórfico, el cliente valida que toda respuesta cumpla el siguiente schema fijo antes de persistir:CampoTipoCondiciónqueryobjectObligatorioquery.pagesobjectObligatorio (debe contener exactamente 1 página válida, sin clave "-1")query.pages.<id>.pageidnumberObligatorioquery.pages.<id>.titlestringObligatorioquery.pages.<id>.fullurlstringObligatoriobatchcomplete, ns, touched, lastrevid, canonicalurl, editurl, revisionssegún tabla anteriorOpcionalesPolítica del cliente ante variaciones del proveedor:Falta un campo obligatorio o llega con un tipo de dato distinto → finaliza con error controlado (exit 5) y no guarda nada en la base.Aparece un campo desconocido (ej. contentmodel, pagelanguage, length, metadatos internos de cache de MediaWiki) → se poda antes de serializar, se notifica por consola y no genera una versión nueva.Un campo opcional aparece o desaparece (por ejemplo, una página de categoría de compositor sin nodo revisions frente a una obra con revisions) → es válido: altera el payload serializado, cambia el digest SHA-256 en memoria y dispara el versionado en assets_history.Mapeo a la base de datosLa respuesta validada y podada se proyecta sobre el esquema oficial de la tabla assets:ColumnaOrigenasset_uriquery.pages.<id>.fullurl (UNIQUE, ej. https://imslp.org/wiki/Piano_Sonata_No.14,_Op.27_No.2_(Beethoven,_Ludwig_van))titlequery.pages.<id>.title (título de la obra o compositor en IMSLP)entityTipo de entidad inferido según el namespace ("composer" si title inicia con "Category:" / ns == 14, o "work" si ns == 0)provider"imslp" (constante)created_atGestionado por SQLite (DEFAULT CURRENT_TIMESTAMP) al insertarupdated_atDEFAULT CURRENT_TIMESTAMP al insertar; actualizado explícitamente (CURRENT_TIMESTAMP) por el programa en cada UPDATEmeta_payloadJSON validado y podado de la respuesta de IMSLP (query.pages con los campos permitidos)Versionado en assets_historyassets.meta_payload conserva siempre el JSON vigente del recurso (ya validado y podado).Para mantener intactas las columnas del esquema oficial definido por la cátedra, la detección de cambios se realiza en memoria: al consultar un asset_uri ya existente, el cliente calcula el digest SHA-256 (mediante libcrypto de OpenSSL) tanto del meta_payload almacenado actualmente en assets como del nuevo payload normalizado:Digest igual → el recurso no sufrió modificaciones. Solo se actualiza updated_at en assets sin generar historial.Digest distinto → hubo cambios en los metadatos o en la estructura del recurso. Dentro de una misma transacción (BEGIN / COMMIT), se inserta el meta_payload anterior en assets_history.history_payload y luego se actualiza assets (title, meta_payload y updated_at).Schema SQL (db/schema.sql)SQLPRAGMA foreign_keys = ON;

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

CREATE INDEX IF NOT EXISTS idx_assets_history_asset_id
ON assets_history(asset_id);
Nota de implementación SQLite: Aunque el DDL mantiene intactas las tablas base de la cátedra, el cliente ejecuta PRAGMA foreign_keys = ON; al abrir cada conexión (ya que SQLite lo desactiva por defecto) y valida previamente en C que meta_payload sea JSON bien formado antes de ejecutar el INSERT/UPDATE.Modelo de testsSin frameworks externos: mediante una macro propia CHECK (tests/check.h) que reporta ok - ... o FALLA - ... y retorna código de error ante cualquier fallo. make test compila y ejecuta todas las suites locales sin acceso a internet.NivelProgramaQué cubreRed y TLStest_net, test_tlsSocket TCP (conexión, puerto cerrado, fallo DNS, timeout). TLS contra servidor local: handshake, certificado no confiable, hostname inválido.JSON y schematest_json, test_schemaParser y serializador JSON (casos válidos, entradas malformadas, anidamiento). Validación del schema fijo de MediaWiki, poda de campos desconocidos y comparación SHA-256 en memoria.HTTPtest_httpURL-encoding de consultas, armado de ambos GET con User-Agent, lectura de respuestas (Content-Length, chunked, respuestas truncadas, códigos 4xx/5xx).Base de datostest_dbSQLite en memoria: foreign keys, ON DELETE CASCADE, INSERT, UPDATE sin historial, UPDATE con historial y ROLLBACK.Punta a punta (mock)test_appFlujo completo de 2 pasos contra un servidor TLS local que emula la API de IMSLP (tests/fake_imslp.h): búsqueda, detalle, versionado, errores HTTP y códigos de salida.Con red realtest_net_real, test_tls_real (make test-red)Conexión TCP y handshake TLS real contra imslp.org:443.Estructura del proyectoPlaintextapi-client-IMSLP/
├── Makefile
├── README.md
├── Contrato.md
├── Workplan.md
├── .gitignore              # excluye build/, imslp_client y *.db
├── db/
│   └── schema.sql          # DDL de assets y assets_history
├── src/
│   ├── main.c              # CLI: parsing de argumentos y códigos de salida
│   ├── app.c/.h            # Orquestación: búsqueda → detalle → validación → hash → SQLite
│   ├── net.c/.h            # Sockets TCP (getaddrinfo, connect, timeouts)
│   ├── tls.c/.h            # Canal TLS con OpenSSL
│   ├── http.c/.h           # Requests GET HTTP/1.1, URL-encoding y lectura de respuestas
│   ├── json.c/.h           # Parser y serializador JSON
│   ├── schema.c/.h         # Validación de schema fijo, poda y cálculo SHA-256
│   └── db.c/.h             # Persistencia SQLite (assets y assets_history)
├── tests/
│   ├── check.h             # Macro de aserciones
│   ├── fake_imslp.h        # Servidor TLS local mock de MediaWiki/IMSLP
│   ├── test_net.c  test_tls.c  test_json.c  test_schema.c
│   ├── test_http.c  test_db.c  test_app.c      # make test
│   ├── test_net_real.c  test_tls_real.c        # make test-red
│   └── fixtures/           # Respuestas JSON reales de IMSLP y certificados de prueba
├── Documentacion/
│   ├── 01-BDD.md
│   ├── 02-API_SETUP.md
│   ├── 03-Implementacion.md
│   └── 04-Evidencias.md
└── build/                  # Generado por make (ignorado en git)
