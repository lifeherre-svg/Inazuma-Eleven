"""Dibuja el Short fotograma a fotograma y lo monta con ffmpeg."""
import io
import math
import multiprocessing
import os
import subprocess
import zlib
from functools import lru_cache
from pathlib import Path

import numpy as np
import resvg_py
from PIL import Image, ImageDraw, ImageFont

from . import audio
from .guiones import FUENTE, cargar, iconos

ANCHO, ALTO, FPS = 1080, 1920, 30
MAX_SEGUNDOS = 59

# La interfaz de Shorts tapa la parte de abajo y el borde derecho, así que todo
# lo importante va entre estas alturas y algo separado de los lados.
Y_GRANDE, Y_ICONO, Y_SUBTITULOS = 330, 760, 1270
ANCHO_TEXTO = 860

# (arriba, abajo, manchas de luz, color de acento)
PALETAS = [
    ((38, 20, 92), (8, 10, 40), (140, 70, 255), (255, 214, 64)),
    ((4, 62, 92), (3, 16, 42), (0, 190, 220), (255, 206, 84)),
    ((92, 22, 58), (28, 6, 36), (255, 84, 120), (255, 224, 102)),
    ((8, 74, 62), (3, 24, 34), (40, 215, 150), (255, 226, 90)),
    ((98, 44, 12), (36, 10, 22), (255, 140, 50), (255, 232, 120)),
    ((22, 40, 110), (10, 8, 44), (70, 130, 255), (120, 240, 210)),
]


@lru_cache(maxsize=64)
def _icono(nombre: str, lado: int) -> Image.Image:
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 32 32">{iconos()[nombre]}</svg>'
    png = resvg_py.svg_to_bytes(svg_string=svg, width=lado, height=lado)
    return Image.open(io.BytesIO(bytes(png))).convert("RGBA")


@lru_cache
def _letra(tam: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FUENTE), tam)


def _que_quepa(texto: str, tam: int) -> ImageFont.FreeTypeFont:
    while _letra(tam).getlength(texto) > ANCHO_TEXTO:
        tam -= 4
    return _letra(tam)


def _rebote(x: float) -> float:
    """De 0 a 1 pasándose un poco, para que los elementos entren con energía."""
    x = min(max(x, 0), 1) - 1
    return 1 + 2.4 * x**3 + 1.4 * x**2


def _pegar(lienzo, imagen, cx, cy, escala=1.0, giro=0.0):
    if escala <= 0.02:
        return
    if escala != 1 or giro:
        tam = max(1, round(imagen.width * escala)), max(1, round(imagen.height * escala))
        imagen = imagen.resize(tam, Image.BILINEAR)
        if giro:
            imagen = imagen.rotate(giro, Image.BILINEAR, expand=True)
    lienzo.paste(imagen, (round(cx - imagen.width / 2), round(cy - imagen.height / 2)), imagen)


class Fondo:
    def __init__(self, paleta, semilla):
        arriba, abajo, self.luz, _ = [np.array(c, dtype=np.float32) for c in paleta]
        self.h, self.w = ALTO // 10, ANCHO // 10
        self.y, self.x = np.mgrid[0: self.h, 0: self.w].astype(np.float32)
        v = (self.y / self.h)[..., None]
        self.base = arriba * (1 - v) + abajo * v
        azar = np.random.default_rng(semilla)
        self.manchas = azar.random((4, 5))
        self.motas = azar.random((36, 4))
        # Un poco de grano evita que el degradado se vea a franjas.
        self.grano = azar.integers(-3, 4, (ALTO, ANCHO, 1), dtype=np.int16)

    def dibujar(self, t: float) -> Image.Image:
        luz = np.zeros((self.h, self.w), dtype=np.float32)
        for a, b, c, d, e in self.manchas:
            cx = self.w * (a + 0.25 * math.sin(t * (0.25 + 0.3 * c) + 6 * d))
            cy = self.h * (b + 0.12 * math.cos(t * (0.2 + 0.3 * d) + 6 * c))
            r2 = (self.w * (0.35 + 0.3 * e)) ** 2
            luz += 0.28 * np.exp(-((self.x - cx) ** 2 + (self.y - cy) ** 2) / r2)
        color = self.base + self.luz * luz[..., None]
        img = Image.fromarray(np.clip(color, 0, 255).astype(np.uint8)).resize((ANCHO, ALTO), Image.BICUBIC)
        img = Image.fromarray(np.clip(np.asarray(img, dtype=np.int16) + self.grano, 0, 255).astype(np.uint8))
        d = ImageDraw.Draw(img, "RGBA")
        for a, b, c, e in self.motas:
            x, y = a * ANCHO, ((b - t * (0.015 + 0.03 * c)) % 1) * ALTO
            r = 2 + 5 * c
            brillo = int(60 + 60 * math.sin(2 * t + 6 * e))
            d.ellipse((x - r, y - r, x + r, y + r), fill=(255, 255, 255, max(0, brillo)))
        return img


def agrupar(palabras: list[audio.Palabra]) -> list[list[audio.Palabra]]:
    """Junta las palabras en bloques cortos que se lean de un vistazo."""
    grupos, actual = [], []
    for p in palabras:
        if actual and (len(actual) == 4 or len(" ".join(q.texto for q in actual + [p])) > 22):
            # Las palabras cortas del final («de», «que») pasan al bloque siguiente.
            corte = len(actual)
            while corte > 1 and len(actual[corte - 1].texto) <= 3:
                corte -= 1
            grupos.append(actual[:corte])
            actual = actual[corte:]
        actual.append(p)
        if p.texto[-1] in ".,;:!?":
            grupos.append(actual)
            actual = []
    return grupos + ([actual] if actual else [])


def _en_lineas(textos: list[str], letra) -> list[list[tuple[int, str, float]]]:
    espacio, lineas, ancho = letra.getlength(" "), [[]], 0
    for i, t in enumerate(textos):
        w = letra.getlength(t)
        if lineas[-1] and ancho + w > ANCHO_TEXTO:
            lineas.append([])
            ancho = 0
        lineas[-1].append((i, t, w))
        ancho += w + espacio
    return lineas


def _dibujar_subtitulo(textos: list[str], activa: int, acento) -> Image.Image:
    letra = _que_quepa(max(textos, key=len), 104)
    while len(lineas := _en_lineas(textos, letra)) > 2:
        letra = _letra(letra.size - 4)
    espacio = letra.getlength(" ")
    alto = round(letra.size * 1.18)
    img = Image.new("RGBA", (ANCHO, alto * len(lineas) + 60))
    d = ImageDraw.Draw(img)
    for n, linea in enumerate(lineas):
        x = (ANCHO - sum(w for *_, w in linea) - espacio * (len(linea) - 1)) / 2
        for i, t, w in linea:
            color = tuple(acento) if i == activa else (255, 255, 255)
            d.text((x, 20 + n * alto), t, font=letra, fill=color, stroke_width=11, stroke_fill=(12, 10, 28))
            x += w + espacio
    return img


def _dibujar_grande(texto: str, acento) -> Image.Image:
    letra = _que_quepa(texto, 130)
    w, (sube, baja) = round(letra.getlength(texto)), letra.getmetrics()
    img = Image.new("RGBA", (w + 100, sube + baja + 40))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((0, 0, img.width - 1, img.height - 1), 44, fill=tuple(acento))
    d.text((50, 20), texto, font=letra, fill=(20, 16, 40))
    return img


# Dónde van los iconos secundarios alrededor del principal.
SITIOS = [(-345, 215), (345, -205), (345, 215), (-345, -205)]


class Pintor:
    def __init__(self, guion: dict, escenas: list[audio.Escena]):
        semilla = zlib.crc32(guion["id"].encode())
        # Por orden en el banco, para que dos vídeos seguidos no salgan del mismo color.
        orden = next((i for i, g in enumerate(cargar()) if g["id"] == guion["id"]), semilla)
        paleta = PALETAS[orden % len(PALETAS)]
        self.acento, self.escenas = paleta[3], escenas
        self.fondo = Fondo(paleta, semilla)
        self.duracion = escenas[-1].fin
        self.grupos = [agrupar(e.palabras) for e in escenas]
        self.grandes = [_dibujar_grande(str(e.datos["grande"]), self.acento) if e.datos.get("grande") else None for e in escenas]
        self._subtitulo = lru_cache(maxsize=16)(lambda ts, a: _dibujar_subtitulo(list(ts), a, self.acento))

    def fotograma(self, t: float) -> Image.Image:
        img = self.fondo.dibujar(t)
        n = max(i for i, e in enumerate(self.escenas) if t >= e.inicio)
        e = self.escenas[n]
        # La primera escena arranca ya colocada: es la imagen que ve quien pasa de largo.
        d = t - e.inicio + (0.6 if n == 0 else 0)
        salida = 1.0 if n == len(self.escenas) - 1 else min(1, max(0, (e.fin - t) / 0.12))

        principal, *resto = e.datos["iconos"]
        for i, nombre in enumerate(resto[:4]):
            dx, dy = SITIOS[i]
            flota = 16 * math.sin(2.1 * t + 1.7 * i)
            _pegar(img, _icono(nombre, 230), ANCHO / 2 + dx, Y_ICONO + dy + flota,
                   _rebote((d - 0.15 - 0.1 * i) / 0.35) * salida, 9 * math.sin(1.6 * t + i))
        lado = 0 if n == 0 else (1 - _rebote(d / 0.4)) * (500 if n % 2 else -500)
        crece = 1 + 0.07 * (t - e.inicio) / (e.fin - e.inicio)
        _pegar(img, _icono(principal, 600), ANCHO / 2 + lado, Y_ICONO + 12 * math.sin(1.8 * t),
               0.93 * crece * _rebote(d / 0.35) * salida, 4 * math.sin(1.3 * t))

        if self.grandes[n]:
            _pegar(img, self.grandes[n], ANCHO / 2, Y_GRANDE, _rebote((d - 0.25) / 0.3) * salida)

        for g in self.grupos[n]:
            if g[0].inicio <= t < g[-1].fin + 0.25 and not any(o[0].inicio <= t for o in self.grupos[n] if o[0].inicio > g[0].inicio):
                activa = max(i for i, p in enumerate(g) if p.inicio <= t)
                sub = self._subtitulo(tuple(p.texto for p in g), activa)
                _pegar(img, sub, ANCHO / 2, Y_SUBTITULOS, 0.9 + 0.1 * _rebote((t - g[0].inicio) / 0.15))

        ImageDraw.Draw(img).rectangle((0, 0, ANCHO * t / self.duracion, 12), fill=tuple(self.acento))
        return img


_pintor: Pintor  # cada proceso hijo hereda el suyo


def _bytes_fotograma(i: int) -> bytes:
    return _pintor.fotograma(i / FPS).tobytes()


def crear(guion: dict, carpeta: Path) -> Path:
    carpeta.mkdir(parents=True, exist_ok=True)
    pista, destino = carpeta / f"{guion['id']}.wav", carpeta / f"{guion['id']}.mp4"
    voz, escenas = audio.narrar(guion["escenas"])
    duracion = escenas[-1].fin
    if duracion > MAX_SEGUNDOS:
        raise SystemExit(f"«{guion['id']}» dura {duracion:.0f} s y el máximo es {MAX_SEGUNDOS}: acorta el texto.")
    audio.mezclar(voz, escenas, zlib.crc32(guion["id"].encode()), pista)

    global _pintor
    _pintor = Pintor(guion, escenas)
    ffmpeg = subprocess.Popen(
        ["ffmpeg", "-y", "-loglevel", "error",
         "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{ANCHO}x{ALTO}", "-r", str(FPS), "-i", "-",
         "-i", str(pista), "-af", "loudnorm=I=-14:TP=-1.5:LRA=11", "-ar", "48000",
         "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-pix_fmt", "yuv420p",
         "-c:a", "aac", "-b:a", "160k", "-movflags", "+faststart", "-shortest", str(destino)],
        stdin=subprocess.PIPE)
    try:
        with multiprocessing.get_context("fork").Pool(os.cpu_count()) as procesos:
            for datos in procesos.imap(_bytes_fotograma, range(int(duracion * FPS)), chunksize=4):
                ffmpeg.stdin.write(datos)
    finally:
        ffmpeg.stdin.close()
        if ffmpeg.wait():
            raise RuntimeError("ffmpeg no pudo montar el vídeo")
    pista.unlink()
    print(f"{destino} ({duracion:.0f} s)")
    return destino
