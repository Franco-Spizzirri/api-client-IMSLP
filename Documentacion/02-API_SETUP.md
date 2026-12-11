# Configuración e Integración con la API de IMSLP

Detalle técnico de la comunicación HTTP contra el proveedor externo (```[https://imslp.org/api.php](https://imslp.org/api.php)```).

## Resumen de parámetros

| Parámetro | Valor |
| :--- | :--- |
| **Proveedor** | IMSLP / Petrucci Music Library (MediaWiki Action API) |
| **Endpoint base** | ```[https://imslp.org/api.php](https://imslp.org/api.php)``` |
| **Autenticación** | Acceso público de solo lectura (sin API Key ni OAuth) |
| **Formato de respuesta** | ```format=json``` con compresión HTTP negociada (```CURLOPT_ACCEPT_ENCODING```) |
| **Identificación cliente** | Cabecera ```User-Agent: api-client-IMSLP/1.0 (Redes de Computadoras II)``` |

## Flujo de consulta en 2 pasos

Dado que los usuarios buscan obras o compositores por nombre libre (por ejemplo ```"Moonlight Sonata"``` o ```"Ludwig van Beethoven"```), el cliente resuelve la consulta en dos peticiones HTTPS GET secuenciales:

1. **Búsqueda del título canónico (```list=search```):**
   ```text
   GET /api.php?action=query&list=search&srsearch=<query>&srnamespace=0|14&srlimit=1&format=json
   ```
   * ```srnamespace=0|14``` restringe los resultados a **Obras** (```ns = 0```, espacio principal) y **Compositores** (```ns = 14```, espacio ```Category:```).
   * Si ```query.search``` llega vacío, el cliente finaliza de forma controlada con código ```4``` (```EXIT_NOT_FOUND```).

2. **Obtención de metadatos y revisión (```prop=info|revisions```):**
   ```text
   GET /api.php?action=query&prop=info|revisions&inprop=url&rvprop=ids|timestamp&titles=<title>&format=json
   ```
   * Devuelve la URL canónica (```fullurl```), identificador de página (```pageid```), última modificación (```touched```, ```lastrevid```) e historial de revisión.

## Manejo de códigos HTTP y errores de red (```src/http.c```)

* Cualquier fallo de resolución DNS, conexión TCP/TLS (```CURLE_OK``` distinto de 0) o código HTTP distinto de ```200``` interrumpe el flujo antes de tocar la base de datos y devuelve código ```2``` (```EXIT_NET_ERROR```).
