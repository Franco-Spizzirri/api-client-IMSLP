# api-client-IMSLP

## Descripción

Este worker está creado con el objetivo de consumir información pública del sitio **IMSLP (International Music Score Library Project)** para obtener metadatos asociados a obras musicales y compositores, procesar las respuestas obtenidas en formato **JSON** y almacenarlas utilizando las tablas **assets** y **assets_history**. 

La obtención de los datos se realizará mediante consultas **HTTP GET** a la **MediaWiki Action API** utilizada por IMSLP. La API devuelve información estructurada en formato JSON, la cual será procesada para extraer los metadatos correspondientes a cada obra o compositor.

Los datos obtenidos serán almacenados en la tabla **assets**, realizando el siguiente mapeo:

| Campo (assets) | Campo IMSLP                                                                    |
| -------------- | ------------------------------------------------------------------------------ |
| asset_uri      | URL pública de la obra o compositor                                            |
| title          | Título de la obra                                                              |
| entity         | Nombre del compositor                                                          |
| provider       | IMSLP                                                                          |
| meta_payload   | JSON completo devuelto por la API, incluyendo todos los metadatos disponibles. |

---

## Funcionamiento

El worker recibirá como parámetro el nombre de una obra musical o compositor desde la línea de comandos.

Con dicho parámetro realizará una consulta **GET** al endpoint de búsqueda de la MediaWiki Action API.

```
GET https://imslp.org/api.php?action=query&list=search&srsearch=<consulta>&format=json
```

La respuesta contendrá una lista de páginas que coincidan con el criterio de búsqueda. A partir del título obtenido se realizará una segunda consulta para recuperar la información correspondiente a la obra o compositor seleccionado.

```
GET https://imslp.org/api.php?action=query&prop=info|revisions&titles=<titulo>&format=json
```

Finalmente, el worker procesará la respuesta obtenida y almacenará los metadatos correspondientes en la tabla **assets**.

---

## Uso

El worker podrá ejecutarse desde línea de comandos utilizando el siguiente formato:

```bash
api-client-IMSLP "<obra o compositor>"
```

### Ejemplos

```bash
api-client-IMSLP "Ludwig van Beethoven"
```

```bash
api-client-IMSLP "Moonlight Sonata"
```

El parámetro recibido será utilizado para realizar la búsqueda sobre IMSLP y obtener los metadatos asociados.

---

## Documentación

IMSLP utiliza **MediaWiki**, por lo que expone la **MediaWiki Action API**, una interfaz HTTP que permite acceder al contenido del sitio mediante solicitudes GET o POST.

Para este proyecto se utilizará el módulo **query**, el cual permite realizar búsquedas de páginas y recuperar información de las mismas.

### Búsqueda de una obra o compositor

```
GET https://imslp.org/api.php?action=query&list=search&srsearch=<consulta>&format=json
```

#### Parámetros

| Parámetro    | Descripción                              |
| ------------ | ---------------------------------------- |
| action=query | Ejecuta una consulta sobre el wiki.      |
| list=search  | Realiza una búsqueda de páginas.         |
| srsearch     | Nombre de la obra o compositor a buscar. |
| format=json  | Devuelve la respuesta en formato JSON.   |

#### Respuesta

La API devuelve un objeto JSON que contiene la lista de resultados encontrados. Cada resultado incluye, entre otros, los siguientes campos:

* pageid
* title
* snippet

El campo **title** será utilizado posteriormente para obtener la información detallada de la página.

---

### Obtener información de una página

```
GET https://imslp.org/api.php?action=query&prop=info|revisions&titles=<titulo>&format=json
```

#### Parámetros

| Parámetro      | Descripción                                |
| -------------- | ------------------------------------------ |
| prop=info      | Obtiene información general de la página.  |
| prop=revisions | Obtiene el contenido asociado a la página. |
| titles         | Título de la obra o compositor.            |
| format=json    | Devuelve la respuesta en formato JSON.     |

#### Respuesta

La API devuelve un objeto JSON con la información correspondiente a la página consultada, incluyendo su título, identificador, URL y demás metadatos disponibles. El contenido completo de la respuesta será almacenado dentro del campo **meta_payload**.

---

## Manejo de errores

El worker contemplará las siguientes situaciones:

* No se recibe un parámetro por línea de comandos.
* La búsqueda no devuelve resultados para la obra o compositor indicado.
* La API responde con un código de error HTTP (4xx o 5xx).
* Se produce un error de conexión o timeout durante la consulta.
* La respuesta recibida no posee el formato JSON esperado.
* Ocurre un error durante el procesamiento o almacenamiento de los metadatos.

En cualquiera de estos casos el worker informará el error correspondiente y finalizará la ejecución sin almacenar información inconsistente.
