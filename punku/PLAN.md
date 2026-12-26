# Plan de Punku

Punku es Helium con la experiencia de Zen: espacios, sesiones que no se pierden, contenedores bien
integrados y una interfaz que cada quien deja a su medida. No tocamos el motor (Blink, V8, red):
solo la capa de interfaz y de gestión de pestañas.

Escrito el 2026-12-22 sobre Helium 0.23.4 (Chromium 159.0.8154.112).

## 1. Qué es Helium por dentro

Helium **no contiene el código de Chromium**. Es un conjunto de parches y archivos que se aplican
sobre una copia de Chromium descargada al compilar:

| Parte | Qué es |
|---|---|
| `patches/` | ~460 parches en orden (`series`), en formato quilt |
| `chromium/` | Archivos nuevos de Helium, que se enlazan dentro del árbol de Chromium |
| `chromium_version.txt` | La versión exacta de Chromium |
| `helium-windows` (otro repo) | Compilación, instalador y actualizador de Windows |

Por eso hay dos tipos de conflicto al actualizar, y se resuelven distinto:

1. **De git**, cuando Helium cambia un archivo que nosotros también cambiamos. Se evitan casi
   por completo si todo lo nuestro vive en rutas propias.
2. **De parche**, cuando Chromium cambia el código que un parche nuestro modifica. Son
   inevitables, y su número depende de cuánto código ajeno toquemos.

## 2. Cómo nos mantenemos al día

### El ritmo que hay que aguantar

- Helium para Windows publicó **40 versiones estables en 154 días**: una cada ~4 días.
- Desde septiembre hay un **Chromium mayor cada 2 o 3 semanas** (154 → 159 en 11 semanas).

Las versiones menores deberían ser casi automáticas. El trabajo real llega con cada Chromium mayor.

### La propuesta: una pila de commits rebasada sobre cada release

```
main   ── espejo exacto de Helium. Nunca se toca. El botón "Sync fork" de GitHub funciona.
punku  ── release de Helium + nuestros commits encima. Es la rama de trabajo.
```

- **Rebasamos sobre la release de Windows, no sobre `main` de Helium.** Cada release de
  `helium-windows` fija el commit exacto del core con el que se compiló. No todas las versiones
  del core llegan a Windows (la 0.23.2 no llegó), así que seguir el core a secas sería
  construir sobre algo que nadie publicó.
- **`punku/upstream.json` guarda esa pareja.** Cualquiera reproduce la misma compilación.
- **Un solo comando:** `.\punku\punku.ps1 sync`. Busca la última release estable, etiqueta el
  estado anterior (`punku-before-<versión>`), rebasa y actualiza los pines.
- **Cada versión de Punku que publiquemos lleva su tag**, porque `punku` se reescribe en cada
  rebase. Los tags son la historia permanente.

### Por qué no las alternativas

| Alternativa | Problema |
|---|---|
| `git merge` de Helium en cada versión | Nuestros cambios se mezclan con los suyos y deja de verse qué es Punku |
| Fork de `helium-windows` también | Dos repos que rebasar. No hace falta: lo usamos sin modificar, fijado a su tag |
| Repo aparte solo con nuestros parches | Limpio, pero deja de ser un fork y perdemos sus herramientas y su CI |
| Fork del código completo de Chromium | Decenas de GB de historia y perdemos el trabajo de parches de Helium |

### Reglas para que rebasar sea barato

1. **El código nuevo va en archivos nuevos:** `chromium/chrome/browser/ui/punku/` y similares.
2. **Un parche solo engancha.** Lo ideal es una llamada de una línea a nuestro código.
3. **Un parche por función**, en `patches/punku/`, siempre al final de `series`.
4. **Nunca editar un parche de Helium.** Si hay que cambiar lo que hace, otro parche encima. Sus
   archivos de `chromium/` no se pueden parchear, así que ahí sí editamos, y solo en cuatro sitios:
   las direcciones de `helium_services_helpers.*`, el nombre en `extstore_fixups/chrome-webstore.js`,
   los nombres de nuestros atajos en `browser_shortcuts/` y, para no dejar huecos por los pins de
   otro espacio, `helium_pinned_tab_container_view_vertical_layout.cc`.
5. **Evitar los archivos calientes.** Helium ya toca `browser_view.cc` en 13 parches,
   `browser_view_tabbed_layout_impl.cc` en 11 y `tab_strip_model.cc` en 10. Ahí chocaremos siempre.
6. **Todo detrás de una preferencia o flag**, para poder apagar algo que se rompa y publicar igual.

## 3. Qué tiene Zen, qué tiene Helium y qué falta

Revisado en el código de Helium 0.23.4 y en la documentación de Zen 1.27.

| Función de Zen | En Helium hoy | Qué haremos | Coste |
|---|---|---|---|
| **Espacios (workspaces)** | No existe. [#1351](https://github.com/imputnet/helium/issues/1351), 94 👍, sin respuesta | Construirlo. Es la función central | Alto |
| **Essentials** (pestañas fijas en todos los espacios) | Pins sincronizados entre ventanas | Añadir alcance: global o por espacio | Medio |
| **Contenedores** | Sí, traídos de Brave; se activan en Ajustes | Uno por defecto en cada espacio, y reglas por sitio | Medio |
| **Sesiones** | Restauración perezosa | Copias automáticas, sesiones con nombre, recuperar una anterior | Medio |
| **Temas por espacio** | Colores y medidas ya centralizados, pero fijos en código | Motor de temas editable en vivo | Medio |
| **Compact mode** | Sí: "zen mode", barra lateral flotante | Nada, o pulir | — |
| **Pestañas verticales** | Sí, y otros 3 diseños | Nada | — |
| **Atajos configurables** | Sí | Registrar los nuestros | Bajo |
| **Glance** (previsualizar un enlace encima) | No existe | Construirlo | Medio |
| **Carpetas** | Solo grupos de pestañas | Empezar con grupos; carpetas después | Medio |
| **Split de 4** | Máximo 2, fijado en Chromium | Al final, si aún se echa en falta | Alto |
| **Mods** (CSS de la comunidad) | No existe | Ver la sección 5 | — |
| **Boosts** (retocar una web) | No existe | CSS por sitio | Medio |
| **Importar desde Zen** | Sí | Ampliarlo a espacios cuando existan | Bajo |

## 4. Diseño de las piezas principales

### Espacios

Cada pestaña lleva el identificador de su espacio, y la barra muestra solo las del activo. Es el
modelo de Zen, y permite cambiar de espacio al instante sin mover pestañas entre ventanas.

- `SpacesService` (uno por perfil) guarda la lista en las preferencias: nombre, icono, orden y
  contenedor. Después irá también el tema. `WindowSpaces` (uno por ventana) sabe en qué espacio está
  cada pestaña y cuál se ve. Las ventanas de incógnito no tienen espacios.
- El espacio de cada pestaña se guarda en la sesión con `CreateAddTabExtraDataCommand`, el
  mecanismo de Chromium que Helium ya usa para sus pins. Sobrevive a reinicios sin formato propio, y
  una pestaña cerrada vuelve a su espacio al recuperarla.
- **Selector:** al pie de la barra vertical, un botón por espacio; en las horizontales, un botón
  delante de las pestañas que abre un menú. En la dinámica, la barra entera se oculta con una sola
  pestaña, y con ella el botón; los atajos siguen funcionando.
- **Ocultar pestañas:** Ctrl+1…9, «cerrar las demás» o «siguiente pestaña» trabajan por posición y
  deben ignorar las ocultas.
  - El modelo ya se salta las pestañas de los grupos plegados. `IsTabCollapsed` y sus parientes
    dicen lo mismo de las de otro espacio.
  - Las barras ya dejan sin hueco las vistas ocultas.
  - Al activarse una pestaña oculta, por lo que sea, la ventana pasa a su espacio. Así la pestaña
    activa siempre se ve.
- **Lo que no se parte:** un grupo o una vista dividida están siempre en un solo espacio. Mover una
  pestaña suelta de un grupo la saca de él; mover todas mueve el grupo.
- **Cerrar la última página** de un espacio deja en él una pestaña nueva, en vez de saltar a otro.
- **Pestañas fijadas:** «Fijar» las deja en todos los espacios, como los Essentials de Zen, y «Fijar
  solo en este espacio», en uno. Mover una a otro espacio la deja fijada solo en él. Helium copia los
  pins a todas las ventanas, así que el espacio de cada uno va aparte, en `punku.spaces.pins`, y
  vale para todas.
- **Arrastrar a un espacio:** se suelta la pestaña sobre el botón del espacio, o sobre «+» para crear
  uno. En las barras horizontales, soltarla sobre el botón abre la lista de espacios. Usa el mismo
  mecanismo con el que Chromium suelta una pestaña en la vista dividida (`TabDragTarget`).
- **Para apagarlo todo:** `--disable-features=PunkuSpaces`.
- **Lo que cuesta rebasarlo:** `patches/punku/spaces.patch` toca 33 archivos de Chromium, 10 de ellos
  listas de compilación o de textos. En casi la mitad añade solo 1 o 2 líneas. El que más,
  `tab_strip_model.cc`, con 32.
- Chromium tiene un modo parecido, el de enfocar un grupo (`EnterFocusMode`, apagado por defecto).
  No lo usamos: un espacio sería un grupo, los grupos no se anidan, y perderíamos los grupos dentro
  de cada espacio.

### Contenedores

Los de Brave, tal como los trae Helium. Se activan en Ajustes, y ahí se elige dónde se abren las
pestañas nuevas (`ContainersService::GetNewTabTarget()`). Cada espacio puede seguir ese ajuste, no
usar contenedor o tener el suyo; se elige al crearlo o editarlo. Si su contenedor se borra, vuelve a
seguir el ajuste. Después, reglas del tipo "github.com siempre en Trabajo".

### Sesiones

Hoy, si la sesión se corrompe, se pierde todo. `PunkuSessionStore` guardará instantáneas en JSON
dentro del perfil: automáticas con rotación, y manuales con nombre. Restaurar reutiliza la carga
perezosa de Helium, así que abrir 200 pestañas no carga 200 páginas. Las ventanas de incógnito
nunca se guardan.

### Personalización

Helium acaba de reunir los colores en `helium_chrome_color_mixer.cc` y las medidas en
`helium_metrics.cc`. Hoy devuelven constantes. Haremos que lean de un tema activo:

```json
{
  "name": "Noche",
  "colors": { "frame": "#101014", "accent": "#7c5cff" },
  "gradient": { "angle": 135, "stops": ["#1a1333", "#0d1b2a"] },
  "shape": { "buttonRadius": 7, "menuRadius": 8, "contentRadius": 10 },
  "density": "compact"
}
```

Un tema es un archivo que se comparte, se edita con vista previa en ajustes y puede variar por
espacio.

## 5. Lo que no se puede copiar de Zen

- **Su código.** Zen es Firefox: su interfaz es HTML y CSS. La de Chromium es C++ nativo.
  Copiamos ideas y comportamiento, y lo escribimos desde cero.
- **Los mods de Zen.** Por lo mismo, no hay un `userChrome.css`. El motor de temas cubre colores,
  formas, espacios y disposición, pero no "cualquier cosa con CSS".
- **La salida, si nos quedamos cortos:** hacer la barra lateral como página web interna (WebUI).
  Daría CSS total y mods de verdad, a cambio de reescribir y mantener la pieza más usada del
  navegador. Se decide al terminar la fase 4, con el motor de temas ya probado.

## 6. Fases

Cada fase termina con un navegador usable. No se pasa a la siguiente hasta cumplir su "hecho".

### Fase 0: cimientos
- [x] Fork en `nivek-sh/punku-browser` y rama `punku` sobre la última release
- [x] Entorno de Windows y comandos (`punku/punku.ps1`)
- [x] `sync` probado de 0.23.3 a 0.23.4, con y sin conflictos
- [x] Primera compilación completa de Helium sin cambios: abre y navega
- [x] Acción diaria en GitHub: con cada versión nueva de Helium prueba el rebase y los parches, y
      abre un issue con el resultado

**Hecho:** compila, abre, y una release nueva de Helium nos avisa sola.

### Fase 1: identidad
- [x] Nombre, iconos y carpeta de datos propios, con identificadores de instalación nuevos.
      Sin esto, Punku y Helium instalados a la vez se pisan
- [x] Sustitución de textos: «Chromium» y «Helium» pasan a «Punku», y `helium://` a `punku://`
- [x] Informes de fallos sin enviar a Helium
- [x] Ningún contacto con los servidores de Helium: servicios apagados, sus direcciones fuera del
      código, y ni la bienvenida ni Ajustes los ofrecen. La compilación se para si una versión nueva
      de Helium añade otra dirección
- [x] Extensiones de la tienda, pedidas directamente a Google y sin cookies: ve la IP, qué extensiones
      hay y sus versiones, pero no la cuenta
- [x] Cambio de nombre de Ink a Punku («puerta» en quechua), porque browser.ink ya es un navegador
      llamado Ink
- [x] Logo definitivo: una P que es a la vez una puerta que se abre
- [x] Los textos de `punku://flags`, que están en el código y no en los archivos de traducción

**Hecho:** Punku y Helium se usan a la vez sin compartir nada, y Punku no contacta con Helium.

### Fase 2: espacios
- [x] Prototipo desechable: ocultar pestañas y contar qué archivos hay que tocar (8)
- [x] Servicio, persistencia y selector, en las cuatro disposiciones de pestañas
- [x] Atajos, configurables en Ajustes, y mover pestañas entre espacios
- [x] Arrastrar pestañas al botón de un espacio
- [x] Pins por espacio, además de los que se ven en todos
- [x] Contenedor por defecto en cada espacio

**Hecho:** se usa a diario una semana sin perder pestañas, y sobrevive a un Chromium mayor.

### Fase 3: sesiones
- [ ] Instantáneas automáticas y recuperación
- [ ] Sesiones con nombre: guardar, abrir, exportar

**Hecho:** se borra la sesión a mano y se recupera desde la interfaz.

### Fase 4: personalización
- [ ] Motor de temas, editor con vista previa y tema por espacio
- [ ] Importar y exportar temas
- [ ] Decidir sobre la barra lateral web

**Hecho:** cambiar el aspecto por completo sin recompilar ni reiniciar.

### Fase 5: extras, por orden de valor
- [ ] Glance
- [ ] Reglas de contenedor por sitio
- [ ] Carpetas
- [ ] Boosts
- [ ] Split de 3 y 4

### Fase 6: servicios propios
Mientras no existan:
- uBlock bloquea menos. De las 22 listas activas, 14 se quedan en la copia que trae Punku y 8 están
  vacías (AdGuard, avisos de cookies y molestias), porque solo llegan por el servidor de Helium.
  Las de cada idioma no pasan por él: en español, uBlock descarga dos directamente de Adblock Plus y
  AdGuard.
- No hay `!bangs`, notificaciones push, lista de certificados revocados al día ni aviso de redes con
  página de acceso.

Tareas:
- [ ] Alojar los servicios de Helium (son libres, AGPL-3.0): extensiones, `!bangs`, listas de uBlock
      y diccionarios
- [ ] Servidores de componentes, de notificaciones y de detección de redes, con nuestra propia clave
      de firma
- [ ] Poner nuestras direcciones en `helium_services_helpers.*` y quitar
      `patches/punku/no-services.patch`, que devuelve la página de Ajustes y la de la bienvenida.
      Las extensiones pasan de Google a nuestro servidor, y sobra `patches/punku/webstore.patch`
- [ ] Condiciones de uso y política de privacidad propias, enlazadas en la bienvenida

**Hecho:** se instala una extensión de la tienda pasando solo por nuestros servidores.

### Fase 7: publicar
- [ ] Instalar Punku de verdad junto a Helium. Hasta entonces se usa sin instalar
- [ ] Firma de código, actualizaciones propias e instalador. El de helium-windows
      (`installer/helium.nsi`) lleva el nombre y el identificador de Helium: no sirve tal cual
- [ ] Compilación en la nube
- [ ] Linux y macOS, que reutilizan todo salvo el empaquetado

## 7. Decisiones pendientes

1. **Listas de uBlock hasta la fase 6.** Se podrían pedir a los servidores públicos de uBlock, como
   hace el uBlock normal. Bloquearía igual que él, pero esos servidores verían la IP de cada quien.
   Con las extensiones ya se decidió así: se piden directamente a Google.
2. **Vídeo con DRM** (Netflix, Spotify). Helium firma sus compilaciones para Widevine. Las nuestras
   no estarán firmadas, así que algunos servicios fallarán hasta tener firma propia.
3. **Firma de Windows.** Sin certificado, SmartScreen avisará al instalar. Solo importa al publicar.
4. **Marca y dominio.** Antes de publicar, comprobar que ni el nombre ni el logo se parecen demasiado
   a otros, y registrar un dominio: `punku.link` y `browser.link` estaban sin registrar el 2026-12-25.
5. **Dónde compilar las releases.** Los runners gratuitos cortan a las 6 horas; Helium usa unos
   patrocinados y divide la compilación en etapas. Al principio, en local.

## 8. Licencia

Helium es GPL-3.0, así que **Punku también lo es** y el código de lo que publiquemos debe ser
público. Los contenedores vienen de Brave (MPL-2.0) y conservan sus cabeceras. El nombre y los
logos de Helium no se usan en nada que publiquemos.

Si algún arreglo sirve a Helium, conviene enviarlo: es un parche menos que mantener. Su guía
prohíbe las descripciones de issues y PR escritas con IA, así que esas las escribe una persona.
