# Fuentes de streaming: vías de acceso y diseño de la capa de fuentes

> **30-12-2026: Spotify y SoundCloud se han quitado de VYNL.** Ninguna vía permitida da su audio a los decks, y
> solo para leer listas no compensaba. Esto queda como investigación. El código está en el commit «Cambio de tono,
> volumen automático, rejilla editable con TAP, historial y bucles cortos» y en los anteriores.

> Fase 0 de VYNL. Investigación del 2026-12-30; salvo que se diga otra cosa, todas las URL se consultaron ese día.
> No es asesoramiento legal. Las vías de acceso las decide Valentino (§7).

**Cómo leer la fiabilidad**

- Sin marca: leído directamente en la fuente primaria enlazada.
- **[2ª]**: fuente secundaria, o extracto de buscador de una página que no se dejó abrir.
- **[interpretación]**: lectura nuestra de unos términos; el servicio podría verlo de otra forma.
- **[sin verificar]**: no confirmado.

## 1. Resumen

| Servicio | ¿Cargar en un deck de VYNL con pitch, EQ y mezcla? | Motivo |
|---|---|---|
| **Biblioteca local** | Sí, completo | Es la base del producto |
| **Spotify** | **No por ninguna vía abierta.** Solo como socio, y a ser socio se entra por invitación | Ningún SDK público entrega PCM y la política prohíbe expresamente mezclar o solapar |
| **SoundCloud** (catálogo no Go) | **Técnicamente parece viable** con la API oficial; contractualmente es zona gris | La API da streams para un reproductor propio, pero prohíbe modificar contenido, cachearlo y combinarlo con otros servicios |
| **SoundCloud Go+** | No sin contrato aparte | Los términos de la API lo excluyen expresamente |
| **TIDAL, Beatport, Apple Music, Deezer, Qobuz** | No para un independiente, con lo encontrado | Acceso por acuerdo, solo previews, solo widget o prohibición de modificar |

La experiencia «como en rekordbox» no sale de una API pública: sale de acuerdos comerciales. Lo que VYNL sí puede hacer hoy es tener una capa de fuentes preparada, biblioteca local completa y, si Valentino acepta la zona gris, un piloto de SoundCloud.

## 2. Spotify

### 2.1 Cómo lo hacen rekordbox, Serato, djay y VirtualDJ

- Son integraciones anunciadas por Spotify: rekordbox, Serato y djay (24-09-2025, 51 mercados); rekordbox y djay en iOS/Android (11-12-2025); VirtualDJ, Cross DJ y edjing Mix (15-09-2026). [Spotify Newsroom](https://newsroom.spotify.com/2025-09-24/dj-software-integration-premium/). VirtualDJ lo recoge en «2026 Part 3»: [changelog](https://virtualdj.com/products/virtualdj/changelog.html). España figura entre los países: [página de integración](https://www.spotify.com/us/dj-integration/).
- **El SDK que usan no es público.** La documentación abierta no contiene ningún producto para DJ. Que exista un SDK privado con acceso a PCM bajo contrato es una deducción razonable **[interpretación]**; sus condiciones son desconocidas.
- El nivel Partner de Spotify es «*By invitation from Spotify*», para «*consumer apps with millions of monthly active users*», y «*partners do not apply but are invited*». [Partner](https://developer.spotify.com/partner)

Restricciones para el usuario final:

| Restricción | Fuente |
|---|---|
| Premium obligatorio, solo online, hasta 4 tracks a la vez | [Soporte de Spotify](https://support.spotify.com/us/article/dj-integration/) |
| **Solo uso personal y no comercial**: clubes, locales, eventos y directos no permitidos | [Soporte de Spotify](https://support.spotify.com/us/article/dj-integration/) |
| No hay álbumes, páginas de artista ni DJ mixes en el programa de DJ | [Soporte de Spotify](https://support.spotify.com/us/article/dj-integration/) |
| Sin grabación (común a todos los servicios de streaming), sin sampler, sin capture, sin exportar a USB | [FAQ de rekordbox 7](https://rekordbox.com/en/support/faq/streaming-7/) |
| Sin stems; en rekordbox tampoco con Apple Music | [FAQ de rekordbox 7](https://rekordbox.com/en/support/faq/streaming-7/) |
| Un solo dispositivo por cuenta: reproducir en el móvil detiene el programa de DJ | [FAQ de rekordbox 7](https://rekordbox.com/en/support/faq/streaming-7/) |
| Ogg 320 o 96 kbps; el track se analiza al cargarlo y admite cues | [FAQ de rekordbox 7](https://rekordbox.com/en/support/faq/streaming-7/) |

### 2.2 Qué hay para un desarrollador independiente

La plataforma cambió el **8 de diciembre de 2026**, así que casi todo lo escrito antes está desfasado. [Anuncio](https://developer.spotify.com/blog/2026-12-08-updates-to-spotify-for-developers)

| Nivel | Antes | Quién | Límites |
|---|---|---|---|
| **Personal** | Development Mode | Cualquiera, para uso propio no comercial | El dueño necesita Premium; dueño + hasta 5 usuarios; cuota por cuenta de desarrollador, con valores no publicados |
| **Business** | Extended Quota | Empresa registrada, verificación KYB y aprobación de la integración | Todos los usuarios. **Ya no se exigen 250 000 usuarios activos al mes** |
| **Partner** | - | Por invitación | Según acuerdo |

Fuentes: [niveles](https://developer.spotify.com/personal/documentation/web-api/concepts/access-tiers), [cuotas](https://developer.spotify.com/personal/documentation/web-api/concepts/rate-limits-personal), [changelog de diciembre](https://developer.spotify.com/personal/documentation/web-api/references/changes/december-2026), [changelog de julio: 25 apps por cuenta](https://developer.spotify.com/personal/documentation/web-api/references/changes/july-2026).

**Business no resuelve lo de DJ**: su Developer Policy contiene la misma prohibición de mezclar.

Endpoints: Audio Features, Audio Analysis, Recommendations, Related Artists y las previews de 30 s se cerraron a apps nuevas el [27-11-2024](https://developer.spotify.com/blog/2024-11-27-changes-to-the-web-api). Hoy no están en la [especificación OpenAPI Personal](https://developer.spotify.com/reference/web-api/open-api-schema-personal.yaml). En la [Business](https://developer.spotify.com/reference/web-api/open-api-schema-business.yaml) aparecen, pero no se ha comprobado si una app Business nueva los obtiene **[sin verificar]**. En la práctica, Spotify no dará BPM, tonalidad ni beatgrid a VYNL.

### 2.3 ¿Algo da PCM?

El motor necesita las muestras de audio para pitch, EQ, scratch, waveform y PFL.

| Vía oficial | Qué hace | PCM para la app |
|---|---|---|
| [Web API](https://developer.spotify.com/personal/documentation/web-api) | Catálogo, playlists y mando a distancia de un dispositivo | No |
| [Web Playback SDK](https://developer.spotify.com/personal/documentation/web-playback-sdk) | Reproductor en navegador, Premium, con medios cifrados (`encrypted-media`) | No expone audio crudo |
| [SDK de Android](https://developer.spotify.com/personal/documentation/android) (beta) y [iOS](https://developer.spotify.com/personal/documentation/ios) | Controlan la app de Spotify instalada, que es quien suena | No |
| [Spotify Soloist](https://developer.spotify.com/personal/documentation/soloist) (agosto 2026; Windows/macOS desde octubre) | Cliente Connect oficial sin interfaz, controlable por WebSocket local | No: entrega el audio **al sistema de sonido**, no a la app |
| [eSDK / Connect para hardware](https://developer.spotify.com/partner/documentation/commercial-hardware) | Altavoces y receptores | Solo organizaciones aprobadas, no particulares |

**Soloist merece una nota**, porque es lo más cercano y es nuevo. Funciona en Raspberry Pi, y permite play, pausa, seek y volumen. No sirve como deck:

- No documenta control de pitch, y es una sola sesión de reproducción. Una cuenta reproduce en un solo dispositivo a la vez, así que no da dos decks.
- Cada usuario debe generar su clave, no se puede redistribuir el binario y [cada versión caduca a los 90 días](https://developer.spotify.com/personal/documentation/soloist/reference/downloads-and-updates).
- Redirigir su salida al motor no estaría amparado: chocaría con las cláusulas de mezcla y captura de §2.4 **[interpretación]**.

### 2.4 Qué dicen los términos

[Developer Policy](https://developer.spotify.com/personal/documentation/policy) y [Developer Terms](https://developer.spotify.com/personal/documentation/terms), actualizados el 8-12-2026. Obligan desde el alta a los desarrolladores nuevos y desde el 7-1-2027 a los existentes. Se aplican también a una app privada: una «SDA» es *cualquier* aplicación que use la plataforma.

| Tema | Cláusula | Efecto en VYNL |
|---|---|---|
| **Mezclar y solapar** | Policy §III: «*Do not permit any device or system to segue, mix, re-mix, or overlap any Spotify Content with any other audio content (including other Spotify Content).*» | Prohíbe la función central de un programa de DJ |
| **Combinar servicios** | Policy §III: no crear productos «*integrated with streams or any other content from another service*» | Pone en duda incluso un buscador unificado Spotify + SoundCloud |
| **Modificar audio** | Terms §IV: prohíbe «*modifying, editing, altering, creating derivative works*» del Spotify Content | Pitch, EQ y FX |
| **Grabar** | Terms §IV: prohíbe facilitar «*"stream ripping" or other functionalities that make it easier for users to capture*» copias permanentes | Grabación |
| **Analizar** | Policy §III: «*Do not analyze the Spotify Content or the Spotify Service for any purpose*» | BPM, key y waveform |
| **IA** | Policy §III y Terms §IV: no introducir Spotify Content en un modelo de IA | Stems |
| **Almacenar** | Terms §IV: sin copias persistentes; solo caché temporal de metadatos y carátulas (o descargas con caducidad para Premium) | Nada de base de datos de tracks de Spotify |
| **Vender** | Policy §IV: no se puede vender una app con streaming de Spotify | Cierra la vía comercial normal |
| **Sincronizar con vídeo** | Policy §III | Visuales |

No hay excepción para apps de DJ. Las integraciones existentes solo se explican por acuerdos separados **[interpretación]**.

### 2.5 Lo que sí cabe

- **Playlists como lista de preparación**: leer con OAuth las playlists del usuario y buscar sus equivalentes en la biblioteca local. La política admite que el usuario transfiera «*the metadata of the user's own playlists*». Es la vía más defendible, con atribución, enlace a Spotify y sin guardar los datos de forma persistente **[interpretación]**.
- **Mando a distancia** (Connect o Soloist) para escuchar un tema *fuera* de la mezcla. Poco valor para un DJ.
- **Integración de socio**, si Spotify invitase a VYNL. Hoy no es una vía planificable.

### 2.6 Vías no oficiales (solo como hecho)

Existen clientes de ingeniería inversa como [librespot](https://github.com/librespot-org/librespot). Sus propios README avisan de que conectarse así «*is probably forbidden*» por Spotify **[2ª]**. Las [User Guidelines](https://www.spotify.com/us/legal/user-guidelines/) prohíben la ingeniería inversa, copiar o grabar el contenido y eludir sus protecciones, y prevén suspender la cuenta. En la UE y España, eludir medidas tecnológicas de protección puede tener además consecuencias legales propias; habría que consultarlo con un abogado. **Recomendación: descartarlas**, también en uso privado, porque ponen en riesgo la cuenta y cualquier acuerdo futuro.

[SpotAPI](https://github.com/Aran404/SpotAPI) (revisado el 30-12-2026; GPL-3.0, Python, activo): usa la API privada de la web
de Spotify. Busca, lee playlists y controla un reproductor ya abierto. Su README dice que «*does not stream, download or
decrypt tracks*»: no da audio, así que no sirve para un deck. Buscar y leer playlists ya lo hace VYNL con la API oficial.
Para las playlists privadas pide la sesión del usuario (cookie). **Descartado.**

## 3. SoundCloud

### 3.1 Cómo lo hacen los programas existentes

- Son acuerdos con cada fabricante (Serato, Native Instruments, VirtualDJ, DEX3, Mixvibes, Hercules, Pioneer DJ), anunciados en [2018-2019](https://press.soundcloud.com/169306-soundcloud-partners-with-native-instruments-serato-virtual-dj-dex3-mixvibes-and-hercules) **[2ª]**.
- El usuario necesita Go+ (online) o SoundCloud DJ (online y offline). El offline solo funciona en VirtualDJ y rekordbox, y Traktor DJ 2 dejó de tener soporte en septiembre de 2024 **[2ª]** ([ayuda de SoundCloud](https://help.soundcloud.com/hc/en-us/articles/360050964874-SoundCloud-DJ-FAQs), que devuelve 403 a la lectura directa). En rekordbox lo offline [caduca a los 30 días](https://rekordbox.com/en/support/faq/streaming-7/) si no se renueva la sesión.
- **Ninguno permite grabar** sets con tracks de SoundCloud, y el uso es privado, no para clubes ni locales **[2ª]** ([ayuda](https://help.soundcloud.com/hc/en-us/articles/48272877580443-Get-Started-With-SoundCloud-DJ)). Rekordbox confirma directamente que no se graba ningún servicio de streaming.
- Los stems no están vetados en rekordbox para SoundCloud (la FAQ solo excluye Apple Music y Spotify). En la API pública sí lo están (§3.3).

### 3.2 La API oficial

| Aspecto | Dato |
|---|---|
| Alta | Requiere suscripción **Artist Pro**. [Obtener clave](https://developers.soundcloud.com/docs/api/register-app). Unos 99 USD/año **[2ª]**; precio en España **[sin verificar]** |
| Login | OAuth 2.1 con PKCE obligatorio. Token de ~1 h y refresh token **de un solo uso**. [Guía](https://developers.soundcloud.com/docs/api/guide) |
| **Client secret** | «*All clients are currently treated as confidential rather than public*»: PKCE **no** elimina el secreto. No se puede incrustar en una app distribuida |
| Límites por app | ~100 peticiones/min, 1 500 streams/24 h, 3 000 búsquedas/h, 500 operaciones de likes/24 h. [Rate limits](https://developers.soundcloud.com/docs/api/rate-limits). Otra [página oficial](https://developers.soundcloud.com/docs/llm-context) dice 15 000 streams/día; conviene diseñar para 1 500 |
| Formato | HLS AAC 160 kbps. SoundCloud [anunció](https://developers.soundcloud.com/blog/api-streaming-urls) retirar MP3 y Opus el 31-12-2025, aunque la especificación aún lista `hls_mp3_128_url` |
| PCM | La guía contempla «*a custom audio player*» con URLs de stream, así que el motor podría decodificar AAC a PCM. Si todos los tracks llegan sin cifrar: **[sin verificar]** |
| Qué suena entero | Campo `access` por track: `playable` (entero), `preview` (fragmento), `blocked` (solo metadatos) |

**¿Y el catálogo Go+?** Hay dos textos oficiales que no dicen lo mismo:

- Un [post de 2021](https://developers.soundcloud.com/blog/high-tier-content-in-the-soundcloud-api) describe `preview` como «*Go+ content for free users*», lo que sugiere que un suscriptor podría recibir `playable`.
- Los [términos vigentes](https://developers.soundcloud.com/docs/api/terms-of-use) lo prohíben: «*You must not use the SoundCloud API to access or attempt to access any content that is available only to SoundCloud Go subscribers*», y exigen «*a separate written agreement*».

Mandan los términos: **sin contrato, el catálogo de suscripción queda fuera**, aunque la API lo devolviera. VYNL debe excluirlo aunque Valentino pague Go+.

### 3.3 Qué dicen los términos de la API

Todo en [API Terms of Use](https://developers.soundcloud.com/docs/api/terms-of-use):

| Tema | Texto | Efecto |
|---|---|---|
| **Mezclar** | No hay cláusula que nombre mezclar, solapar o DJ | Ni autorizado ni vetado por su nombre |
| **Modificar** | Prohíbe «*modify any User Content (including adaptation, editing, excerpting, or creating derivative works)*» sin permiso del autor | Pitch, EQ, loops y FX en vivo: **zona gris**. Creative Commons con derivadas sería lo más seguro |
| **Combinar servicios** | Prohíbe «*any playback experience which aggregates and streams User Content with content from other services*» | No mezclar SoundCloud con otro streaming. Con archivos locales: dudoso |
| **Caché** | Sin guardar a disco ni offline; solo caché de sesión | El audio se borra al cerrar |
| **Grabar** | Prohíbe «*rip, capture, or copy*» | Grabación bloqueada |
| **IA** | Prohíbe usarlo como entrada de IA; cita la «*audio source separation*» | Sin stems por IA |
| **Huellas** | Prohíbe crear «*fingerprints or any other identifying digital files*» | Waveform y beatgrid persistentes: a consultar; por prudencia, solo de sesión |
| **Atribución** | Autor, SoundCloud como fuente y enlace | Visible en deck y buscador |
| **Comercial** | Solo usos tasados o aprobados caso a caso | Vender VYNL con SoundCloud exige aprobación |

### 3.4 Acceso de socio DJ

No se encontró programa ni formulario público para programas de DJ. Las únicas pistas son la exigencia de contrato escrito para contenido Go y un enlace genérico de contacto para socios en su web corporativa **[2ª]**. Requisitos, precio y plazo: **[sin verificar]**.

### 3.5 Vías no oficiales (solo como hecho)

Hay herramientas que extraen streams o usan la API interna de la web. Los términos prohíben el ripping, el scraping y eludir la protección de copia, y permiten revocar la clave sin aviso. **Descartadas.**

## 4. Alternativas

| Servicio | Acceso real de un independiente | Conclusión |
|---|---|---|
| **TIDAL** | SDK abierto, pero en 2024 se anunció para «[*TIDAL preview tracks*](https://github.com/orgs/tidal-music/discussions/40)». Su [API de reproductor](https://tidal-music.github.io/tidal-sdk-web/modules/_tidal-music_player.html) no ofrece PCM. En rekordbox entra como socio (AAC/FLAC). Términos de desarrollador: el portal no se dejó leer **[sin verificar]** | No como deck. Preguntar |
| **Beatport / Beatsource** | API v4 reservada a socios aprobados, caso por caso **[2ª]** ([ficha](https://apis.io/providers/beatport/)); portales oficiales ilegibles. Beatsource [se integra en Beatport](https://www.digitaldjtips.com/its-official-beatsource-is-merging-into-beatport/) **[2ª]** | El catálogo más orientado a DJ y, por eso, el **mejor candidato para pedir acuerdo** |
| **Apple Music (MusicKit)** | API abierta con cuenta de desarrollador de Apple, pero el [contrato](https://developer.apple.com/support/terms/apple-developer-program-license-agreement/) (apartado MusicKit) prohíbe descargar o «*modify any MusicKit Content*», sincronizarlo con otro contenido y reproducirlo fuera de MusicKit | No como deck sin acuerdo |
| **Deezer** | Los [términos](https://developers.deezer.com/termsofuse) solo permiten escuchar «*through the Deezer Widget*», sin modificar y sin uso comercial | Inviable |
| **Qobuz** | Hace falta un ID emitido por Qobuz ([términos](https://static.qobuz.com/apps/api/QobuzAPI-TermsofUse.pdf)); al parecer no lo da a particulares **[2ª]** | Inviable sin empresa |

**Vía que suele olvidarse:** comprar o descargar los temas (Beatport, Bandcamp, SoundCloud cuando el autor lo habilita) y usarlos como archivos locales. Da todas las funciones técnicas, incluida la grabación. Los derechos para publicar la mezcla o tocar en público son un asunto aparte.

## 5. Tabla de vías

Sí / No / Gris = técnicamente posible, sin amparo claro en los términos.

| Vía | Buscar | Cargar en deck | Pitch/EQ | Waveform | Cues persistentes | Grabar | Requisitos y coste | Encaje con términos | Viabilidad |
|---|---|---|---|---|---|---|---|---|---|
| **Archivos locales** | Sí | Sí | Sí | Sí | Sí | Sí | Archivos propios | Bueno | **Alta** |
| **Spotify: playlists → local** | Sí | El archivo local | Sí | Sí | Sí | Sí | Premium; máx. 5 usuarios más | Razonable, con límites de datos | **Alta** |
| **Spotify: Web Playback / Soloist** | Sí | No | No | No | No | No | Premium | Escuchar sí; mezclar no | **Nula como deck** |
| **Spotify: Business** | Sí | No | No | No | No | No | Empresa + KYB | Misma prohibición de mezclar | **Nula como deck** |
| **Spotify: Partner** | Sí | Sí | Sí | Sí | Sí | No | Invitación; coste desconocido | Según contrato | **Muy baja hoy** |
| **SoundCloud: API, tracks `playable` no Go** | Sí | Sí | Gris | Gris (sesión) | Sí, solo datos propios + ID | No | Artist Pro (~99 USD/año) | **Zona gris** | **Media** en uso personal; **baja** para publicar |
| **SoundCloud: Go+ / DJ** | Sí | Sí | Sí | Sí | Sí | No | Contrato escrito + plan del usuario | Bueno con contrato | **Baja** |
| **Beatport / TIDAL como socio** | Sí | Sí | Sí | Sí | Sí | No | Acuerdo; coste desconocido | Según contrato | **Baja**, pero planteable |
| **Apple Music, Deezer, Qobuz** | Sí | No | No | No | No | No | Varía | Malo para DJ | **Nula** |
| **No oficiales** | - | - | - | - | - | - | Riesgo legal y de cuenta | Incumplimiento | **Descartadas** |

En las filas de socio, las funciones son las que se ven en los programas existentes, no una promesa contractual.

## 6. Diseño de la capa de fuentes

Nivel de interfaz. Los nombres son orientativos y no dependen del stack.

### 6.1 Principios

1. **El motor no sabe de servicios.** Recibe un flujo PCM y una política; nunca un token ni una URL.
2. **Las capacidades se declaran y el motor las hace cumplir.** Ocultar un botón no basta: una orden MIDI o un atajo debe chocar con la misma regla.
3. **Lo no declarado está prohibido.**
4. **Capacidad efectiva = fuente ∩ cuenta ∩ track ∩ estado de la sesión.** Por ejemplo, un track `preview` pierde «cargar» aunque la fuente lo tenga.
5. **Todo acceso a red va fuera del hilo de audio**; el deck lee de un búfer ya decodificado.

### 6.2 Contrato del plugin

| Grupo | Operaciones | Notas |
|---|---|---|
| Identidad | `id`, `nombre`, `versión`, `atribución` | La atribución es un dato obligatorio |
| Cuenta | `conectar`, `desconectar`, `estado` | Desconectar borra tokens y datos del usuario |
| Catálogo | `buscar(texto, filtros, cursor)`, `playlists`, `contenido(playlist, cursor)`, `track(id)` | Paginado, cancelable y opcional según capacidad |
| Audio | `abrir(track, calidad)` → flujo PCM con `leer`, `saltar`, `duración`, `nivel de búfer`, `cerrar` | Solo si `pcm = sí`. Nunca se llama desde el hilo de audio |
| Capacidades | `capacidades()`, `capacidades(track)` | Emite un evento si cambian |
| Eventos | sesión, disponibilidad, búfer, límite de peticiones | Los consume la UI |

Un track se identifica por `(fuente, id_externo)`, nunca por ruta o título.

### 6.3 Capacidades declaradas

| Capacidad | Valores | Local | SoundCloud API (piloto) | Spotify (solo playlists) | Socio tipo Spotify |
|---|---|---|---|---|---|
| `buscar` | sí/no | sí | sí | sí | sí |
| `playlists` | no/leer/editar | editar | leer | leer | leer |
| `pcm` | no/preview/completo | completo | completo si `playable` y no Go | **no** | completo |
| `pitch_eq_fx` | sí/no | sí | sí, **si Valentino acepta la zona gris** | no | sí |
| `stems` | sí/no | sí | **no** | no | no |
| `análisis` | no/sesión/persistente | persistente | sesión | no | según contrato |
| `grabar` | sí/no | sí | **no** | no | **no** |
| `offline` | no/caducidad/sí | sí | no | no | no |
| `caché_audio` | no/sesión/persistente | persistente | sesión | no | según contrato |
| `max_decks` | número | sin límite | por definir (prudente: 2) | 0 | 4 |
| `max_dispositivos` | número | sin límite | desconocido | - | 1 |
| `cues` | no/sesión/persistente | persistente | persistente | no | persistente |
| `mezclable_con` | lista de fuentes | todas | local (a consultar) | ninguna | según contrato |
| `uso` | personal/público/comercial | según derechos | personal | personal | personal |

`mezclable_con` no figuraba en el brief y hace falta: SoundCloud y Spotify limitan la combinación con otros servicios.

**Persistencia de cues.** Se guardan los datos creados por el usuario (posición, color, nombre, loops, BPM corregido a mano) asociados a `(fuente, id_externo)` y a la duración y calidad con que se crearon. No se guarda audio. El BPM, el beatgrid y la waveform derivados del audio siguen la capacidad `análisis`. Si cambian la duración o la calidad se avisa de posible desfase, un problema que [rekordbox documenta](https://rekordbox.com/en/support/faq/streaming-7/).

### 6.4 Login: OAuth con PKCE en escritorio

1. El usuario pulsa «Conectar». VYNL genera `code_verifier`, `code_challenge` (S256) y `state` aleatorios.
2. Se abre el **navegador del sistema**, nunca una vista incrustada que pueda ver la contraseña.
3. El servicio redirige a VYNL, que valida `state` y rechaza respuestas repetidas o tardías.
4. VYNL canjea el código por tokens y comprueba cuenta y plan.
5. Se piden los permisos mínimos. Cancelar deja la fuente en «desconectada», no en error.

| | Spotify | SoundCloud |
|---|---|---|
| Retorno | `http://127.0.0.1:<puerto>/callback`; con PKCE admite [puerto variable](https://developer.spotify.com/personal/documentation/web-api/concepts/redirect_uri). `localhost` no vale | La guía recomienda esquema propio (`vynl://…`) |
| Client secret | No se usa con PKCE | **Obligatorio** |
| Refresh token | [Caduca a los 180 días](https://developer.spotify.com/personal/documentation/web-api/concepts/refresh-tokens) y no se prolonga: hay que volver a pedir permiso | De un solo uso: guardar el nuevo de forma atómica y **serializar** las renovaciones |

**El secreto de SoundCloud** obliga a elegir: en uso personal, cada usuario introduce sus propias credenciales, guardadas en el almacén seguro; si se distribuye, hace falta un pequeño servidor propio que haga el canje. Nunca va en el repositorio ni en el binario.

### 6.5 Tokens

- Almacén del sistema: Credential Manager/DPAPI en Windows, Keystore en Android, Keychain en macOS, Secret Service en Linux. En un equipo sin escritorio, archivo cifrado con permisos restringidos y aviso de que protege menos.
- El token de acceso vive solo en memoria. Ni SQLite, ni logs, ni informes de fallo.
- Al desconectar: borrar tokens y datos personales. Spotify da un máximo de 5 días y SoundCloud de 7.
- Renovar con margen y nunca durante una carga crítica si se puede anticipar.

### 6.6 Estados de error

Regla general: **un fallo de red o de cuenta nunca detiene los otros decks ni el máster.**

| Estado | Detección | Deck | UI |
|---|---|---|---|
| Sin red | Fallo de conexión | Sigue hasta agotar el búfer; aviso antes de quedarse sin audio | Fuente en gris; la biblioteca local sigue |
| Búfer bajo | Nivel bajo umbral | Fundido corto en vez de corte | Indicador en el deck |
| Token caducado | 401 | Sin efecto en lo ya cargado | Renovación silenciosa y un solo reintento |
| Sesión perdida | `invalid_grant` | Lo cargado sigue mientras pueda | «Vuelve a conectar», sin ventana que tape los decks |
| Plan insuficiente | Comprobación de cuenta | No carga | Explica qué plan falta |
| Track no disponible | `blocked`, retirado, región | No carga; el deck conserva lo anterior | Marcado en la lista antes de intentarlo |
| Solo preview | `access = preview` | No carga por defecto | Etiqueta «Preview» |
| Límite de peticiones | 429 | Sin efecto | Espera indicada por `Retry-After`; sin reintentos en bucle |
| En uso en otro dispositivo | Aviso del servicio | Se detiene ese deck | Explica la causa |
| Combinación no permitida | `mezclable_con`, `max_decks` | No carga | Dice qué deck lo impide |

### 6.7 Cómo se adapta la UI

- El buscador muestra resultados por fuente según llegan; una fuente lenta no bloquea a las demás. Cada fila lleva origen y estado.
- Los controles no disponibles siguen en su sitio, atenuados y con el motivo al tocarlos. No se mueve nada a mitad de una sesión.
- El LED de la controladora refleja lo mismo que la pantalla.
- Si hay un track de streaming en un deck, su atribución está visible.

### 6.8 Grabación con una fuente que no la permite

La restricción se aplica al **bus de grabación**, no solo al botón.

| Situación | Comportamiento propuesto |
|---|---|
| Se pulsa REC con una fuente no grabable **cargada** | No arranca; indica qué deck lo impide |
| Se carga una fuente no grabable **mientras se graba** | Se pide elegir: cancelar la carga (opción por defecto) o cerrar la grabación guardando lo anterior y cargar |
| Llega por MIDI, sin confirmación en pantalla | La carga se rechaza y la grabación sigue |
| Automix | Salta los tracks no grabables mientras se graba |
| Al descargar el track no grabable | REC vuelve a estar disponible; no se reanuda sola |

Se bloquea por track **cargado**, no por fader abierto: así no se cuela por crossfader, colas de efectos o PFL. La alternativa de silenciar solo ese deck en la grabación es más compleja y produce archivos poco útiles; no se recomienda en el MVP.

### 6.9 Qué está hecho

- Login con PKCE, listas, «me gusta» y emparejado con archivos locales para los dos servicios;
  búsqueda en SoundCloud. Código en `ui/src/services/` y `core/`.
- Probado contra un servidor de imitación (`ui/tests/servidor_falso.py`). **Nunca con cuentas reales.**
- SoundCloud usa `http://127.0.0.1:8917/callback`. Su guía recomienda un esquema propio
  **[sin verificar que acepte esta dirección]**; si no, habrá que registrar `vynl://`.
- No hay audio de ningún servicio en los decks.
- En Linux no hay almacén seguro todavía: la sesión se pierde al cerrar.

## 7. Decisiones para Valentino

**D1. ¿Uso personal o publicar/vender VYNL?** Condiciona todo lo demás.
- A) Personal. B) Publicar gratis. C) Vender.
- *Recomendación:* A por ahora, sin decisiones que cierren B o C.

**D2. Spotify.**
- A) Playlists de Spotify como lista de preparación, emparejadas con archivos locales.
- B) No integrarlo hasta tener acuerdo.
- C) Vías no oficiales.
- *Recomendación:* **A**, dejando claro que **no cumple el requisito original de cargar Spotify en los decks**. Quien lo necesite ya tiene VirtualDJ, que lo ofrece oficialmente. C, descartada.

**D3. SoundCloud.**
- A) Preguntar por escrito a SoundCloud si un uso personal con pitch, EQ y mezcla es aceptable, y decidir con la respuesta.
- B) Piloto personal ya, asumiendo la zona gris: solo `playable` no Go, sin grabar, sin stems y sin guardar audio.
- C) Aplazar.
- *Recomendación:* **A, y después B** si la respuesta es favorable. El piloto cuesta la suscripción Artist Pro.

**D4. ¿Buscar un acuerdo de socio?**
- A) No por ahora. B) Beatport y SoundCloud cuando haya una demo sólida. C) Ya.
- *Recomendación:* **B**. Sin producto que enseñar hay poco que negociar.

**D5. ¿Mezclar streaming con archivos locales?**
- A) Permitirlo. B) Prohibirlo hasta tener confirmación.
- *Recomendación:* incluirlo en la pregunta de D3 y mantener B mientras tanto. Dos servicios de streaming a la vez: no.

**D6. Prioridad.**
- *Recomendación:* construir la interfaz de fuentes en las fases 1 y 2 con la biblioteca local como primer plugin, y dejar el streaming en la fase 3, como prevé el brief.

## 8. Correcciones al brief

| Brief | Corrección |
|---|---|
| §5: conectar Spotify y cargar tracks «como ya hacen otros programas» | Esa experiencia depende de acuerdos por invitación. Ninguna vía pública la reproduce |
| §5: restricciones de Spotify | Faltan dos: solo uso personal (ni clubes, ni eventos, ni directos) y un dispositivo por cuenta |
| §5: SoundCloud al mismo nivel que Spotify | La API sí da streams para un reproductor propio, pero **excluye el catálogo Go** y limita modificar, cachear y combinar |
| §5: plan Go+ | Pagar Go+ da acceso en los programas socios, no en VYNL |
| §5: API de SoundCloud, OAuth 2.1 | Correcto, pero exige client secret también en escritorio |
| §3 y §5: grabación | Tampoco se puede grabar SoundCloud, no solo Spotify |
| §3: stems | No aplicables a audio obtenido por la API de SoundCloud, además de Spotify |
| §4: capacidades | Añadir `mezclable_con`, `análisis`, `caché_audio`, `max_dispositivos` y `uso` |

Confirmados: fechas, 51 mercados, límite de 4 tracks, solo online, sin grabación, y requisito de Artist Pro. «Sin stems» está confirmado para rekordbox, no comprobado en cada programa.

## 9. Sin verificar

- Condiciones, coste y SDK de los acuerdos DJ de Spotify, SoundCloud, Beatport y TIDAL.
- Si SoundCloud considera «modificación» el pitch, el EQ o la mezcla en vivo, y si una waveform guardada es un «identifying digital file».
- Si los streams AAC de la API llegan siempre sin cifrar, y qué parte del catálogo es `playable` sin Go. Requiere credenciales; no se crearon.
- Qué valor de `access` recibe hoy un suscriptor Go+ en una app de terceros.
- Límite real de streams de SoundCloud: 1 500 o 15 000 al día.
- Precios en euros de Artist Pro, Go+ y SoundCloud DJ.
- Valores de la cuota Personal de Spotify (no se publican).
- Términos de desarrollador vigentes de TIDAL y Beatport.

**Páginas que no se dejaron leer:** centro de ayuda de SoundCloud y soporte de Serato (403), portal de desarrolladores de TIDAL (contenido vacío sin JavaScript), documentación de la API de Beatport (vacía) y su portal de socios (403). Lo que se cita de ellas procede de extractos de buscador y va marcado **[2ª]**.
