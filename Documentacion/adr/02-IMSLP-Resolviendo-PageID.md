# ADR 02: Resolución previa del `pageid` para el cliente CLI

* **Estado:** Propuesto / En revisión
* **Fecha:** 2026-12-22
* **Autor:** Franco Spizzirri

## Contexto

En el [ADR 01](01-imslp-identifiers.md) se determinó que el cliente `api-client-IMSLP` debe recibir un `pageid` numérico para realizar un único `GET` directo y evitar ambigüedades por búsquedas de texto libre.

Sin embargo, el `pageid` no aparece visible en la barra de direcciones al navegar por IMSLP, y el tema visual personalizado del sitio oculta la opción estándar de MediaWiki *"Información de la página"* cuando no se inicia sesión. Esto genera un problema práctico: ¿cómo obtiene el usuario el `pageid` de una obra o compositor antes de ejecutar el cliente?

## Decisión

Se documentan dos mecanismos deterministas y universales para obtener el `pageid` sin depender de una cuenta iniciada en IMSLP: se adopta la **consulta directa al endpoint `titles`** como procedimiento principal (por ser más simple y accesible desde cualquier dispositivo) y la **inspección de red con DevTools (`F12`)** como alternativa para usuarios técnicos o tareas de depuración.

### Opción 1 (Recomendada): Consulta directa a la API mediante `titles`

1. Abrir la obra o compositor en `https://imslp.org` y copiar todo lo que aparece **después de `/wiki/`** en la URL del navegador:
   * Ejemplo de obra: `Dialogus_a_due_voci_(Bart,_Guillaume)`
   * Ejemplo de compositor: `Category:Ben-Abraham,_Tayren_Nicole`
2. Pegar ese texto al final de la siguiente URL en el navegador (se deja `&titles=` al final para facilitar el pegado):
   `https://imslp.org/api.php?action=query&format=json&titles=AQUI_EL_TEXTO`
3. Del JSON devuelto por el servidor, copiar el valor numérico del campo `"pageid"`:
   `{"query":{"normalized":[{"from":"Dialogus_a_due_voci_(Bart,_Guillaume)","to":"Dialogus a due voci (Bart, Guillaume)"}],"pages":{"578933":{"pageid":578933,"ns":0,"title":"Dialogus a due voci (Bart, Guillaume)"}}}}`
4. Pasar ese número (`578933`) como argumento al cliente CLI.

<img width="1600" height="743" alt="WhatsApp Image 2026-12-22 at 4 40 30 PM" src="https://github.com/user-attachments/assets/200b85e5-9a27-4d52-8fb6-be841ae59e1d" />

### Opción 2 (Alternativa técnica): Inspección en DevTools (`F12`)

MediaWiki inyecta un objeto de configuración (`mw.config.set({...})`) dentro del HTML de cada página, donde el campo `wgArticleId` contiene exactamente el mismo identificador numérico que devuelve la API como `pageid`.

1. Abrir la página de la obra o compositor en el navegador y presionar **F12** (Herramientas de desarrollador).
2. Ir a la pestaña **Red** (*Network*) y recargar la página (`F5`).
3. Seleccionar el documento principal (el primer elemento, que lleva el nombre de la página) y abrir la pestaña **Respuesta** (*Response*).
4. Buscar (`Ctrl + F`) la propiedad `"wgArticleId"`.
   * Ejemplo: en `Cockroach_Rag_(Simpson,_Cameron_Lee)`, aparece `"wgArticleId": 1295401`.
5. Usar ese número (`1295401`) como argumento al cliente CLI.

<img width="1409" height="563" alt="WhatsApp Image 2026-12-22 at 4 40 55 PM" src="https://github.com/user-attachments/assets/20ac9beb-be85-4878-b1b0-e7a52f87674a" />

## Consecuencias

* **Positivas:** Ambos métodos funcionan sin autenticación y no dependen del menú lateral oculto por el diseño visual de IMSLP; la Opción 1 funciona incluso en navegadores móviles, mientras que la Opción 2 permite verificar el ID en línea sin abrir pestañas adicionales. El código del cliente en C se mantiene enfocado exclusivamente en el `GET` directo por ID numérico.
* **Negativas / Compensaciones:** Requiere un paso manual previo por parte del usuario si todavía no conoce el `pageid` de la obra.

## Referencias

* **ADR 01 - Estrategia de identificadores de IMSLP:** [01-imslp-identifiers.md](01-imslp-identifiers.md)
* **MediaWiki Action API (parámetro `titles`):** https://www.mediawiki.org/wiki/API:Query
* **Endpoint de consulta de IMSLP:** https://imslp.org/api.php
