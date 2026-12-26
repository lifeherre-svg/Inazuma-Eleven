import json

import pytest

from canal import __main__ as cli
from canal import audio, guiones, video, youtube


@pytest.fixture
def registro(tmp_path, monkeypatch):
    ruta = tmp_path / "publicados.json"
    monkeypatch.setattr(guiones, "PUBLICADOS", ruta)
    return ruta


def test_el_banco_de_guiones_es_valido():
    assert guiones.errores(guiones.cargar()) == []


def test_detecta_guiones_mal_escritos():
    bueno = guiones.cargar()[0]
    malo = {**bueno, "titulo": "x" * 101, "escenas": [{"texto": "hola ≈", "iconos": ["no-existe"]}]}
    fallos = "\n".join(guiones.errores([bueno, malo, {"id": "vacio"}]))
    for esperado in ("id repetido", "100 caracteres", "no-existe", "≈", "vacio: falta titulo"):
        assert esperado in fallos


def test_los_subtitulos_no_pierden_palabras():
    for g in guiones.cargar():
        for e in g["escenas"]:
            palabras = audio._repartir(e["texto"], 1.0, 4.0)
            grupos = video.agrupar(palabras)
            assert " ".join(p.texto for gr in grupos for p in gr) == " ".join(e["texto"].split())
            assert palabras[0].inicio == 1.0 and palabras[-1].fin == pytest.approx(5.0)


class YouTubeFalso:
    """Imita la API: un trozo intermedio y después la respuesta final."""

    def __init__(self, visibilidad="public"):
        self.visibilidad, self.cuerpos, self.pasos = visibilidad, [], 0

    def videos(self):
        return self

    def insert(self, part, body, media_body):
        self.cuerpos.append(body)
        self.pasos = 0
        return self

    def next_chunk(self, num_retries):
        self.pasos += 1
        if self.pasos == 1:
            return object(), None
        return None, {"id": "abc123", "status": {"privacyStatus": self.visibilidad}}


@pytest.fixture
def publicador(registro, tmp_path, monkeypatch):
    archivo = tmp_path / "v.mp4"
    archivo.write_bytes(b"0" * 100)
    for c in youtube.CLAVES:
        monkeypatch.setenv(c, "x")
    monkeypatch.setattr(video, "crear", lambda g, carpeta: archivo)
    falso = YouTubeFalso()
    monkeypatch.setattr(youtube, "_servicio", lambda: falso)
    return falso


def test_publica_en_orden_y_sin_repetir(publicador, registro):
    cli.publicar(None)
    cli.publicar(None)
    ids = [g["id"] for g in guiones.cargar()]
    assert [p["id"] for p in json.loads(registro.read_text())] == ids[:2]
    assert guiones.pendientes()[0]["id"] == ids[2]
    assert publicador.cuerpos[0]["status"]["privacyStatus"] == "public"


def test_avisa_si_youtube_lo_deja_privado(publicador, registro, capsys):
    publicador.visibilidad = "private"
    cli.publicar(None)
    assert "auditoría" in capsys.readouterr().err
    assert json.loads(registro.read_text())[0]["visibilidad"] == "private"


def test_si_falla_la_subida_no_se_registra(publicador, registro, monkeypatch):
    monkeypatch.setattr(publicador, "next_chunk", lambda num_retries: 1 / 0)
    with pytest.raises(ZeroDivisionError):
        cli.publicar(None)
    assert not registro.exists()


def test_sin_claves_no_hace_nada(registro, monkeypatch):
    for c in youtube.CLAVES:
        monkeypatch.delenv(c, raising=False)
    with pytest.raises(SystemExit, match="Faltan las claves"):
        cli.publicar(None)


def test_hashtags():
    g = {"titulo": "Título", "etiquetas": ["ballena azul", "océano", "España", "curiosidades"]}
    assert youtube.hashtags(g) == ["#ballenaazul", "#curiosidades", "#oceano", "#españa",
                                   "#sabiasque", "#datoscuriosos", "#shorts"]
    assert youtube.titulo(g) == "Título #ballenaazul #curiosidades"
    assert youtube.titulo({**g, "titulo": "x" * 90}) == "x" * 90


def test_la_ficha_cumple_los_limites_de_youtube():
    for g in guiones.cargar():
        s = youtube.ficha(g)["snippet"]
        assert len(s["title"]) <= 100 and len(s["description"]) <= 5000
        assert sum(len(t) + 3 for t in s["tags"]) <= 500
        assert not set("<>") & set(s["title"] + s["description"])
