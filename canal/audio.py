"""Voz sintética, música de fondo y efectos. Todo se genera aquí, sin servicios externos."""
import hashlib
import re
import tarfile
import urllib.request
import wave
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path

import numpy as np

from .guiones import RAIZ

VOZ = "vits-piper-es_ES-davefx-medium"
URL = f"https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models/{VOZ}.tar.bz2"
SHA256 = "a3f6beb54a9cb893279f72978a22f807a4d9fc9c7848157b524d5cc7b7f58b22"
MODELOS = RAIZ / "modelos"

HZ = 22050
VELOCIDAD = 1.05
PAUSA_FRASE = 0.18
PAUSA_ESCENA = 0.30


@dataclass
class Palabra:
    texto: str
    inicio: float
    fin: float


@dataclass
class Escena:
    datos: dict
    inicio: float
    fin: float
    palabras: list[Palabra]


def _descargar_voz() -> Path:
    destino = MODELOS / VOZ
    if destino.exists():
        return destino
    MODELOS.mkdir(exist_ok=True)
    paquete = MODELOS / "voz.tar.bz2"
    print("Descargando la voz (64 MB, solo la primera vez)...")
    urllib.request.urlretrieve(URL, paquete)
    if hashlib.sha256(paquete.read_bytes()).hexdigest() != SHA256:
        paquete.unlink()
        raise SystemExit("La voz descargada no coincide con la esperada; vuelve a intentarlo.")
    with tarfile.open(paquete) as t:
        t.extractall(MODELOS, filter="data")
    paquete.unlink()
    return destino


@lru_cache
def _motor():
    import sherpa_onnx as so

    d = _descargar_voz()
    vits = so.OfflineTtsVitsModelConfig(
        model=str(d / "es_ES-davefx-medium.onnx"),
        tokens=str(d / "tokens.txt"),
        data_dir=str(d / "espeak-ng-data"),
    )
    return so.OfflineTts(so.OfflineTtsConfig(model=so.OfflineTtsModelConfig(vits=vits, num_threads=2)))


def _decir(frase: str) -> np.ndarray:
    a = _motor().generate(frase, sid=0, speed=VELOCIDAD)
    if a.sample_rate != HZ or not len(a.samples):
        raise RuntimeError(f"La voz no pudo leer: {frase}")
    onda = np.array(a.samples, dtype=np.float32)
    # Quita el silencio de los extremos para que los subtítulos no se adelanten.
    activas = np.flatnonzero(np.abs(onda) > 0.01)
    return onda[max(0, activas[0] - 200): activas[-1] + 600]


def _repartir(frase: str, inicio: float, duracion: float) -> list[Palabra]:
    """Reparte el tiempo de la frase entre sus palabras según lo largas que son."""
    trozos = frase.split()
    pesos = [len(re.sub(r"\W", "", p)) + 1.5 + (3 if p[-1] in ",:;" else 0) for p in trozos]
    cortes = inicio + duracion * np.concatenate([[0], np.cumsum(pesos)]) / sum(pesos)
    return [Palabra(t, float(a), float(b)) for t, a, b in zip(trozos, cortes, cortes[1:])]


def narrar(escenas: list[dict]) -> tuple[np.ndarray, list[Escena]]:
    trozos, salida, t = [], [], 0.0

    def silencio(s):
        nonlocal t
        trozos.append(np.zeros(int(s * HZ), dtype=np.float32))
        t += int(s * HZ) / HZ

    silencio(0.15)
    for datos in escenas:
        inicio, palabras = t, []
        for frase in re.split(r"(?<=[.!?])\s+", datos["texto"].strip()):
            onda = _decir(frase)
            palabras += _repartir(frase, t, len(onda) / HZ)
            trozos.append(onda)
            t += len(onda) / HZ
            silencio(PAUSA_FRASE)
        silencio(PAUSA_ESCENA)
        salida.append(Escena(datos, inicio, t, palabras))
    salida[0].inicio = 0.0
    silencio(0.5)
    salida[-1].fin = t
    return np.concatenate(trozos), salida


def _musica(n: int, semilla: int) -> np.ndarray:
    """Un colchón de acordes suave. Es original, así que no tiene derechos de autor."""
    t = np.arange(n) / HZ
    tono = 110 * 2 ** ((semilla % 5) / 12)
    acordes = [(0, 7, 12, 16), (-3, 4, 9, 12), (-7, 0, 5, 9), (-5, 2, 7, 11)]
    compas, total = 4.0, np.zeros(n)
    for i in range(int(t[-1] / compas) + 1):
        d = t - i * compas
        env = np.clip((d + 0.6) / 1.2, 0, 1) * np.clip((compas + 0.6 - d) / 1.2, 0, 1)
        zona = np.flatnonzero(env)
        for semitono in acordes[i % 4]:
            f = tono * 2 ** (semitono / 12)
            onda = np.sin(2 * np.pi * f * t[zona]) + 0.4 * np.sin(2 * np.pi * f * 2.003 * t[zona])
            total[zona] += onda * env[zona]
    # Pulso ligero que marca el ritmo.
    golpe = (t % 0.5) / 0.5
    total *= 0.75 + 0.25 * np.exp(-4 * golpe)
    return total / np.abs(total).max()


def _transicion(semilla: int) -> np.ndarray:
    n = int(0.35 * HZ)
    ruido = np.random.default_rng(semilla).standard_normal(n)
    ruido = np.convolve(ruido, np.ones(12) / 12, "same")
    return ruido * np.sin(np.linspace(0, np.pi, n)) ** 2


def mezclar(voz: np.ndarray, escenas: list[Escena], semilla: int, destino: Path) -> None:
    fondo = 0.055 * _musica(len(voz), semilla)
    borde = np.minimum(1, np.minimum(np.arange(len(voz)), np.arange(len(voz))[::-1]) / HZ)
    mezcla = voz / np.abs(voz).max() * 0.85 + fondo * borde
    for i, e in enumerate(escenas[1:]):
        golpe = 0.25 * _transicion(i)
        a = max(0, int((e.inicio - 0.2) * HZ))
        mezcla[a: a + len(golpe)] += golpe[: len(mezcla) - a]
    with wave.open(str(destino), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(HZ)
        w.writeframes((np.clip(mezcla, -1, 1) * 32767).astype("<i2").tobytes())
