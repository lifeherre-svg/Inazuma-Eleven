"""Subida a YouTube con la API oficial."""
import os
import unicodedata
from pathlib import Path

CLAVES = ("YT_CLIENT_ID", "YT_CLIENT_SECRET", "YT_REFRESH_TOKEN")
EDUCACION = "27"


def conectado() -> bool:
    return all(os.environ.get(c) for c in CLAVES)


def _hashtag(texto: str) -> str:
    """«sabías que» -> «#sabiasque»: sin espacios ni tildes, como se suelen buscar."""
    letras = unicodedata.normalize("NFD", texto.lower().replace("ñ", "\0"))
    return "#" + "".join(c for c in letras if c.isalnum() or c == "\0").replace("\0", "ñ")


def hashtags(guion: dict) -> list[str]:
    """Pocos y relacionados con el vídeo: YouTube penaliza abusar de ellos.

    Los tres primeros son los más visibles, así que van el tema, el canal y la categoría.
    """
    tema, *resto = guion["etiquetas"]
    todos = [tema, "curiosidades", *resto[:3], "sabías que", "datos curiosos", "shorts"]
    return list(dict.fromkeys(_hashtag(h) for h in todos))


def titulo(guion: dict) -> str:
    """En el feed de Shorts solo se ve el título, así que lleva los dos hashtags principales."""
    completo = " ".join([guion["titulo"], *hashtags(guion)[:2]])
    return completo if len(completo) <= 100 else guion["titulo"]


def ficha(guion: dict) -> dict:
    etiquetas = guion["etiquetas"]
    descripcion = (
        f"{guion['escenas'][0]['texto']}\n\n"
        f"Fuente: {guion['fuente']}\n\n"
        f"Narración con voz sintética.\n\n{' '.join(hashtags(guion))}"
    )
    return {
        "snippet": {
            "title": titulo(guion),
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
