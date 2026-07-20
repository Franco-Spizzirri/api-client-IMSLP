# api-client-IMSLP

## Descripción

Este worker está creado con el objetivo de consumir información pública del sitio **IMSLP (International Music Score Library Project)** para obtener metadatos asociados a obras musicales y compositores, procesar las respuestas obtenidas y almacenarlas en una base de datos utilizando las tablas **assets** y **assets_history** provistas.

La obtención de los datos se realizará mediante consultas **HTTP GET** a la **MediaWiki Action API** utilizada por IMSLP. La API devuelve la información en formato **JSON**, la cual será procesada para extraer los metadatos relevantes de cada obra o compositor. La API de MediaWiki permite realizar consultas públicas de solo lectura sin necesidad de autenticación para este tipo de información.

Los datos obtenidos serán almacenados en la tabla **assets**, realizando el siguiente mapeo:

| Campo assets | Campo IMSLP                                                                    |
| ------------ | ------------------------------------------------------------------------------ |
| asset_uri    | URL pública de la página de la obra o compositor                               |
| title        | Título de la obra                                                              |
| entity       | Nombre del compositor                                                          |
| provider     | IMSLP                                                                          |
| meta_payload | JSON completo devuelto por la API, incluyendo todos los metadatos disponibles. |

## Funcionamiento

El worker recibirá como parámetro el nombre de una obra o compositor.

Con dicho valor realizará una consulta **GET** al endpoint de búsqueda de MediaWiki:

```text
https://imslp.org/api.php?action=query&list=search&srsearch=<consulta>&format=json
```

La respuesta contiene la lista de páginas que coinciden con el criterio de búsqueda. Para cada resultado obtenido se realizará una segunda consulta para recuperar la información completa de la página utilizando su identificador o título.

Posteriormente se obtendrá el contenido y los metadatos mediante una consulta similar a:

```text
https://imslp.org/api.php?action=query&prop=info|revisions&titles=<titulo>&format=json
```

La información devuelta por la API será procesada y almacenada en la base de datos.

## Documentación

IMSLP utiliza **MediaWiki**, por lo que expone la **MediaWiki Action API**, una interfaz HTTP que permite consultar el contenido del sitio mediante solicitudes GET o POST. Las operaciones de lectura utilizan principalmente el parámetro `action=query`, el cual permite obtener información sobre páginas, búsquedas, categorías y metadatos. Las respuestas pueden solicitarse en distintos formatos, siendo **JSON** el recomendado para el desarrollo de aplicaciones.

Para este proyecto se utilizarán principalmente los siguientes módulos:

### Buscar una obra o compositor

```text
GET https://imslp.org/api.php?action=query&list=search&srsearch=<consulta>&format=json
```

**Parámetros**

* `action=query`: ejecuta una consulta sobre el wiki.
* `list=search`: realiza una búsqueda de páginas.
* `srsearch`: texto a buscar.
* `format=json`: devuelve la respuesta en formato JSON.

**Respuesta**

Devuelve una lista de resultados que incluye, entre otros, el identificador de la página (`pageid`), el título (`title`) y un fragmento descriptivo (`snippet`).

---

### Obtener información de una página

```text
GET https://imslp.org/api.php?action=query&prop=info|revisions&titles=<titulo>&format=json
```

**Parámetros**

* `prop=info`: obtiene información general de la página.
* `prop=revisions`: obtiene el contenido o las revisiones de la página.
* `titles`: título de la obra o compositor.
* `format=json`: respuesta en formato JSON.

**Respuesta**

La API devuelve la información estructurada de la página consultada, incluyendo el título, identificadores, URL canónica y demás propiedades disponibles para ser procesadas por el worker.

## Referencias

* IMSLP: https://imslp.org/
* MediaWiki Action API: https://www.mediawiki.org/wiki/API:Main_page
* API de IMSLP: https://imslp.org/api.php?action=help