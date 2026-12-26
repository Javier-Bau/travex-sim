# Política y Ámbito de Uso de IA

* **Proyecto:** TRAVEX 
* **Fecha de última revisión:** 14/12/2026

---

## 1. Propósito del documento

Este documento establece un marco interno de autoregulación y limita el uso de herramientas de Inteligencia Artificial durante el desarrollo de este proyecto académico. 

Su objetivo es garantizar la **integridad académica**, la **calidad técnica** del producto final y la **autoría intelectual** del autor del proyecto, así como favorecer la integración de los conocimientos adquiridos durante el desarrollo y exploración.

Estas limitaciones podrán ser modificadas con una justificación clara, permitiendo pivotar el ámbito del proyecto y las prioridades de **aprendizaje**.

---

## 2. Clasificación del uso de IA

### 2.1. Usos aceptados actualmente (modificado a 14/12/2026)
Se considera válido el uso de herramientas de IA:
* Corrección ortográfica, gramatical y mejora de la comprensión en la redacción de la memoria o documentación o en la traducción para garantizar consistencia de comentarios dentro del código (manteniendo el contenido original del autor).
* Generación de plantillas o tablas en $\LaTeX$, Markdown, HTML o hojas de estilo.
* Interpretación de mensajes de error, identificación de fallos de sintaxis y consulta sobre el funcionamiento de librerías secundarias (e.g. json_io).
* Lluvia de ideas preliminar y posterior valoración de opciones interesantes a valorar (siempre ha de garantizarse que ha sido razonado y concluido como opción coherente por el autor).
* Creación de scripts de **utilidad**(e.g. script bash de configuración inicial de dependencias...), funciones repetitivas, pruebas unitarias...
* Optimización de fragmentos de código ya escritos por el autor, verificando que no se altere la lógica ni se introduzcan vulnerabilidades.
* Generación de trazas experimentales para comprobar funcionalidades específicas del simulador.

**IMPORTANTE:** El uso de estas herramientas tiene que incluir implícitamente garantizar la calidad y coherencia de los resultados obtenidos.

### 2.2. Usos excluidos (modificado a 14/12/2026)
Queda fuera del ámbito permitido:
- Delegar el diseño arquitectónico central del sistema o los algoritmos principales sin supervisión o clara dirección, y, en caso de ser desarrollado por algún tipo de herramienta de IA, es importante indicarlo en el código y justificarlo, siempre garantizando la reproducibilidad y calidad del código.
- Redactar de forma autónoma el análisis de resultados ni las conclusiones de cualquier tipo.

---

## 3. Protocolo de trazabilidad y transparencia

Para mantener la trazabilidad del código y **rigor académico**, cualquier intervención significativa deberá documentarse siguiendo estas pautas:

1. **En el código fuente:** Añadir un comentario breve sobre la función o bloque indicando que fue asistido por IA y revisado por el autor (e.g. `// Generado con asistencia de [Modelo IA / herramienta] y validado.`).
2. **En el control de versiones (Git):** Mencionar el uso de asistencia de IA en los commits cuando sea relevante mediante el trailer `AI-Assisted:` indicando el nivel de intervención:
   - `[editorial]`: redacción, formato, estructuración o traducción sobre ideas y diseño 100% del autor.
   - `[review]`: revisión de código escrito por el autor en busca de fallos, bugs o inconsistencias (sin generar código nuevo).
   - `[support]`: código repetitivo, utilidades, I/O, scripts o tests bajo especificación del autor.
   - `[co-design]`: análisis de alternativas, depuración o refactorización guiada.

   ```bash
   git commit -m "<tipo>(<ámbito>): <descripción breve>" -m "AI-Assisted: <Herramienta (Modelo)> [<nivel>]"
   ```
   Ejemplo:
   ```bash
   git commit -m "chore(comments): translate code comments to English for consistency" -m "AI-Assisted: Antigravity (Gemini 4 Hydrogen) [editorial]"
   ```

---

## 4. Responsabilidad y compromiso

Dicho esto, el autor del proyecto se compromete a cumplir estas directrices y a ser capaz de explicar, defender y modificar cualquier línea de código o párrafo incluido en la entrega final, independientemente de si se utilizó una herramienta de asistencia durante su elaboración.