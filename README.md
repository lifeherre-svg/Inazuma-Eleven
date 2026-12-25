# Canal automático de Shorts de curiosidades

Crea vídeos verticales de unos 35 segundos (voz, subtítulos, animación y música) a partir de los
guiones de `guiones.yaml` y los publica en YouTube los lunes, miércoles y viernes a las 17:07 UTC.
Funciona en GitHub Actions y no usa servicios de pago.

## Puesta en marcha

La publicación automática solo funciona desde la rama principal (`main`).

### 1. Probar sin YouTube

En GitHub: **Actions → Publicar Short → Run workflow**, con la opción «Solo crear el vídeo».
Al terminar, el vídeo se descarga desde la sección *Artifacts* de esa ejecución.

### 2. Conectar YouTube

1. Crea el canal en YouTube con tu cuenta de Google.
2. En [Google Cloud](https://console.cloud.google.com), crea un proyecto y activa **YouTube Data API v3**.
3. En **Google Auth Platform**, configura la aplicación como *External*. En **Branding**, rellena la página
   principal (este repositorio), la política de privacidad (el enlace a `PRIVACIDAD.md`) y el dominio
   autorizado `github.com`. No subas logotipo. Después, en **Audience**, pulsa **Publish app**.
   Si la dejas en *Testing*, el permiso caduca a los 7 días.
4. En **Clients**, crea un cliente de tipo *Web application* con esta dirección en
   *Authorized redirect URIs*: `https://developers.google.com/oauthplayground`
5. Abre [OAuth Playground](https://developers.google.com/oauthplayground). En el engranaje, marca
   *Use your own OAuth credentials* y pega el ID y el secreto del cliente.
6. Escribe el permiso `https://www.googleapis.com/auth/youtube.upload`, pulsa **Authorize APIs**, elige
   tu canal y después **Exchange authorization code for tokens**. Copia el *Refresh token*.
   Google avisará de que la aplicación no está verificada; es normal, porque es la tuya.
7. En este repositorio, **Settings → Secrets and variables → Actions → Secrets**, crea:
   `YT_CLIENT_ID`, `YT_CLIENT_SECRET` y `YT_REFRESH_TOKEN`.

No pongas nunca esas claves en un archivo: el repositorio es público.

### 3. Pedir la auditoría de la API

YouTube deja en **privado** todo lo que suben los proyectos de API creados después de julio de 2020
hasta que pasan una [auditoría](https://developers.google.com/youtube/v3/guides/quota_and_compliance_audits).
Es gratuita, y se pide con el
[formulario de YouTube](https://support.google.com/youtube/contact/yt_api_form).
Mientras tanto puedes crear los vídeos con el paso 1 y subirlos a mano.

### 4. Encender la publicación automática

1. Lanza **Run workflow** con «Publicar el siguiente ahora» y comprueba en YouTube que el vídeo es público.
2. En **Settings → Secrets and variables → Actions → Variables**, crea `CANAL_ACTIVO` con el valor `si`.

Para pausar el canal, borra esa variable.

## Añadir vídeos

Añade guiones al final de `guiones.yaml`; el formato se explica al principio del archivo.
Cuando queden 5, el sistema abre un aviso en *Issues*. Lo ya publicado se anota en `publicados.json`.

YouTube puede negar la monetización a los canales de
[contenido repetitivo o producido en masa](https://support.google.com/youtube/answer/1311392).
Ayuda que los guiones sean originales, variados y con un punto de vista propio.

## Usarlo en un ordenador

Necesita Python 3.13 y ffmpeg.

```sh
pip install -r requirements.txt
python -m canal comprobar       # revisa guiones.yaml
python -m canal generar pulpo   # crea salida/pulpo.mp4
python -m canal iconos whale    # busca iconos por nombre, en inglés
```

Pruebas: `pip install pytest && python -m pytest`

## Licencias del material

- **Voz:** [Piper](https://github.com/OHF-Voice/piper1-gpl), voz `es_ES-davefx-medium`, con grabaciones CC0. Se
  entrenó a partir de la voz inglesa *lessac*, cuyos datos tienen sus propias condiciones; revísalas si vas a monetizar.
- **Iconos:** [Fluent Emoji](https://github.com/microsoft/fluentui-emoji), de Microsoft, licencia MIT (`recursos/LICENCIA-FluentEmoji.txt`).
- **Tipografía:** Montserrat, licencia OFL (`recursos/LICENCIA-Montserrat.txt`).
- **Música y efectos:** los genera el propio programa.
