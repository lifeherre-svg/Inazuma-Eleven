"""Subida a YouTube con la API oficial."""
import os
from pathlib import Path

CLAVES = ("YT_CLIENT_ID", "YT_CLIENT_SECRET", "YT_REFRESH_TOKEN")
EDUCACION = "27"


def conectado() -> bool:
    return all(os.environ.get(c) for c in CLAVES)


def ficha(guion: dict) -> dict:
    etiquetas = guion["etiquetas"]
    hashtags = " ".join("#" + e.replace(" ", "") for e in ["curiosidades", *etiquetas[:2]])
    descripcion = (
        f"{guion['escenas'][0]['texto']}\n\n"
        f"Fuente: {guion['fuente']}\n\n"
        f"Narración con voz sintética.\n\n{hashtags} #shorts"
    )
    return {
        "snippet": {
            "title": guion["titulo"],
            "description": descripcion,
            "tags": ["curiosidades", "sabías que", *etiquetas],
            "categoryId": EDUCACION,
            "defaultLanguage": "es",
            "defaultAudioLanguage": "es",
        },
        "status": {"privacyStatus": "public", "selfDeclaredMadeForKids": False},
    }


def _servicio():
    from google.oauth2.credentials import Credentials
    from googleapiclient.discovery import build

    credenciales = Credentials(
        None,
        refresh_token=os.environ["YT_REFRESH_TOKEN"],
        client_id=os.environ["YT_CLIENT_ID"],
        client_secret=os.environ["YT_CLIENT_SECRET"],
        token_uri="https://oauth2.googleapis.com/token",
    )
    return build("youtube", "v3", credentials=credenciales, cache_discovery=False)


def subir(guion: dict, video: Path, servicio=None) -> dict:
    from googleapiclient.http import MediaFileUpload

    peticion = (servicio or _servicio()).videos().insert(
        part="snippet,status",
        body=ficha(guion),
        media_body=MediaFileUpload(str(video), mimetype="video/mp4", chunksize=8 * 1024 * 1024, resumable=True),
    )
    respuesta = None
    while respuesta is None:
        _, respuesta = peticion.next_chunk(num_retries=5)
    return {"video": respuesta["id"], "visibilidad": respuesta.get("status", {}).get("privacyStatus")}
