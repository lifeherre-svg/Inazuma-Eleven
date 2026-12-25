"""Banco de guiones y registro de lo ya publicado."""
import gzip
import json
from functools import lru_cache
from pathlib import Path

import yaml
from PIL import ImageFont

RAIZ = Path(__file__).resolve().parent.parent
GUIONES = RAIZ / "guiones.yaml"
PUBLICADOS = RAIZ / "publicados.json"
FUENTE = RAIZ / "recursos" / "Montserrat-Black.ttf"
ICONOS = RAIZ / "recursos" / "iconos.json.gz"


@lru_cache
def iconos() -> dict[str, str]:
    return json.loads(gzip.decompress(ICONOS.read_bytes()))


def cargar() -> list[dict]:
    return yaml.safe_load(GUIONES.read_text(encoding="utf-8")) or []


def publicados() -> list[dict]:
    return json.loads(PUBLICADOS.read_text(encoding="utf-8")) if PUBLICADOS.exists() else []


def pendientes() -> list[dict]:
    hechos = {p["id"] for p in publicados()}
    return [g for g in cargar() if g["id"] not in hechos]


def buscar(id_guion: str) -> dict:
    for g in cargar():
        if g["id"] == id_guion:
            return g
    raise SystemExit(f"No existe ningún guion con id «{id_guion}» en {GUIONES.name}")


def registrar(entrada: dict) -> None:
    datos = publicados() + [entrada]
    PUBLICADOS.write_text(json.dumps(datos, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def _sin_glifo(texto: str) -> set[str]:
    """Letras que la tipografía no sabe dibujar (saldrían como un cuadrado)."""
    fuente = ImageFont.truetype(str(FUENTE), 40)
    vacio = bytes(fuente.getmask("\uffff"))
    return {c for c in set(texto) if not c.isspace() and bytes(fuente.getmask(c)) == vacio}


def errores(guiones: list[dict]) -> list[str]:
    fallos, vistos = [], set()
    for n, g in enumerate(guiones, 1):
        quien = g.get("id") or f"guion nº {n}"
        faltan = [c for c in ("id", "titulo", "etiquetas", "fuente", "escenas") if not g.get(c)]
        if faltan:
            fallos.append(f"{quien}: falta {', '.join(faltan)}")
            continue
        if g["id"] in vistos:
            fallos.append(f"{quien}: id repetido")
        vistos.add(g["id"])
        if len(g["titulo"]) > 100:
            fallos.append(f"{quien}: el título pasa de 100 caracteres")
        for c in "<>":  # YouTube rechaza estos caracteres
            if c in g["titulo"] + g["fuente"]:
                fallos.append(f"{quien}: YouTube no admite «{c}» en el título ni en la fuente")
        for i, e in enumerate(g["escenas"], 1):
            if not e.get("texto") or not e.get("iconos"):
                fallos.append(f"{quien}, escena {i}: necesita texto e iconos")
                continue
            for ic in e["iconos"]:
                if ic not in iconos():
                    fallos.append(f"{quien}, escena {i}: no existe el icono «{ic}»")
            malos = _sin_glifo(e["texto"] + str(e.get("grande", "")))
            if malos:
                fallos.append(f"{quien}, escena {i}: la tipografía no tiene {' '.join(sorted(malos))}")
    return fallos
