# Política de privacidad

Última actualización: 25 de diciembre de 2026

Esta aplicación crea vídeos cortos y los sube al canal de YouTube de su propietario. Es de uso
personal: no está pensada para que otras personas inicien sesión en ella.

## Qué datos usa

- **Permiso de subida a YouTube** (`youtube.upload`): se usa únicamente para subir los vídeos que crea la
  aplicación al canal que la autorizó. No lee comentarios, suscriptores, estadísticas ni otros datos de la cuenta.
- **Clave de acceso**: se guarda cifrada en los secretos de GitHub Actions de este repositorio.
- **Registro de vídeos**: el identificador, la fecha y la visibilidad de cada vídeo subido se guardan en
  `publicados.json`, que es público.

La aplicación no recoge datos de quienes ven los vídeos, no usa cookies y no vende ni comparte datos
con terceros. Los vídeos se envían a YouTube, y el programa se ejecuta en los servidores de GitHub.

## Servicios de YouTube

La aplicación usa los servicios de la API de YouTube. Se aplican las
[Condiciones del Servicio de YouTube](https://www.youtube.com/t/terms) y la
[Política de Privacidad de Google](https://policies.google.com/privacy).

## Cómo retirar el permiso y borrar los datos

El acceso se puede retirar en cualquier momento desde los
[permisos de la cuenta de Google](https://myaccount.google.com/permissions). La clave se borra
eliminando el secreto `YT_REFRESH_TOKEN` del repositorio.

## Contacto

Abre un aviso en la sección [Issues](https://github.com/lifeherre-svg/Inazuma-Eleven/issues) de este repositorio.
