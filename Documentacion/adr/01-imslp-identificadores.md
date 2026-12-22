## Estrategia de identificadores y consulta directa en la API de IMSLP

## Contexto

El cliente `api-client-IMSLP` debe obtener metadatos de un recurso puntual de IMSLP mediante una consulta HTTP `GET` directa y persistir el payload JSON completo en una base de datos SQLite local (`assets` y `assets_history`).

A diferencia de otras plataformas que desarrollan y mantienen una API REST propia (como Spotify con `/v1/tracks/{id}`), **IMSLP no cuenta con una API propia de consultas generales**, sino que delega ese servicio en el motor **MediaWiki** (`https://imslp.org/api.php`) y se ajusta a sus contratos, parámetros y políticas. Como consecuencia, los identificadores y el esquema de respuesta no se centralizan en un único estándar propio de IMSLP, sino que surgen de combinar las reglas de MediaWiki con las convenciones editoriales internas del sitio.

## Investigación: Identificadores disponibles en IMSLP

Se identificaron tres mecanismos para referenciar recursos en IMSLP según el nivel de granularidad:

### 1. `pageid` (ID numérico de MediaWiki)
* **Qué es:** Identificador entero único e inmutable que la base de datos interna de MediaWiki asigna a cada página (obra o compositor).
* **Uso en la API:** Se consulta en un único `GET` mediante el parámetro `pageids` definido por MediaWiki:
  `https://imslp.org/api.php?action=query&pageids=<ID>&prop=info|revisions&inprop=url&format=json`
* **Ventaja:** Solo contiene dígitos; no requiere *URL-encoding* complejo ni se rompe si se corrige o renombra el título de la página.

### 2. `slug` / Título exacto de página (`titles` en MediaWiki)
* **Qué es:** El identificador legible que aparece después de `/wiki/` en la URL del navegador. En IMSLP no se documenta con la palabra *"slug"*, sino mediante las reglas de nombrado de páginas:
  * **Obras:** Siguen la convención `Título,_Op./Catálogo_(Apellido,_Nombre)` (ejemplo: `Piano_Sonata_No.14,_Op.27_No.2_(Beethoven,_Ludwig_van)`).
  * **Compositores:** Utilizan el espacio de nombres de categoría de MediaWiki: `Category:Apellido,_Nombre` (ejemplo: `Category:Ben-Abraham,_Tayren_Nicole`).
* **Uso en la API:** Se consulta en un único `GET` mediante el parámetro `titles`:
  `https://imslp.org/api.php?action=query&titles=Category:Ben-Abraham,_Tayren_Nicole&prop=info|revisions&inprop=url&format=json`
* **Desventaja:** Contiene comas, paréntesis, espacios/guiones bajos y caracteres especiales que exigen *URL-encoding* en la línea de comandos.

### 3. `fileindex` / ID de archivo (`IMSLP#####`)
* **Qué es:** Identificador numérico secuencial propio de IMSLP que apunta a un archivo individual (una partitura en PDF o una grabación de audio específica) *dentro* de la página de una obra, y no a la página de la obra en general.

## Decisión

Se propone modificar el cliente `api-client-IMSLP` para:
1. Eliminar el paso intermedio de búsqueda por texto libre (`list=search`).
2. Recibir como entrada directa el **`pageid` numérico** (el equivalente más limpio a un ID único e inmutable para CLI).
3. Realizar un **único `GET`** directo a `https://imslp.org/api.php?action=query&pageids=<ID>&prop=info|revisions&inprop=url&format=json`.
4. Almacenar el **JSON crudo completo** devuelto por el servidor en la columna `meta_payload` de SQLite, utilizando `imslp:page:<pageid>` como `asset_uri`.

## Consecuencias

* **Positivas:** Flujo de red determinista y en un solo paso; alineación total con el contrato real de MediaWiki en el que se apoya IMSLP; preservación íntegra de los metadatos devueltos por la API.
* **Negativas / Compensaciones:** El usuario debe conocer previamente el `pageid` del recurso (obtenible desde la URL/API de IMSLP) en lugar de ingresar una frase de búsqueda. El cliente también queda sujeto a la estructura de respuesta y políticas de uso propias de la Action API de MediaWiki.


## Referencias

* **MediaWiki Action API (`pageids` y `titles`):** https://www.mediawiki.org/wiki/API:Query (en la parte de Examples -> Example 1: Specifying pages). 
* **Manual de estilo de IMSLP (convención de títulos de obras y categorías):** https://imslp.org/wiki/IMSLP:Manual_of_Style
* **Documentación de la API propia de IMSLP (archivos `IMSLP#####` / `fileindex`):** https://imslp.org/wiki/IMSLP:API
* **Endpoint y ayuda autogenerada del servidor:** https://imslp.org/api.php (buscando con ctrl + f, dentro de la sección "action=query" se encuentran los párametros pageids y titles). 
