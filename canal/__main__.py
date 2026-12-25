import argparse
import datetime
import sys

from . import guiones, youtube

SALIDA = guiones.RAIZ / "salida"


def comprobar(_):
    todos = guiones.cargar()
    fallos = guiones.errores(todos)
    if fallos:
        raise SystemExit("\n".join(fallos))
    print(f"{len(todos)} guiones correctos, {len(guiones.pendientes())} sin publicar")


def generar(args):
    from . import video

    pendientes = guiones.pendientes()
    if not args.id and not pendientes:
        raise SystemExit("No quedan guiones por publicar: añade más en guiones.yaml")
    video.crear(guiones.buscar(args.id) if args.id else pendientes[0], SALIDA)


def publicar(_):
    from . import video

    comprobar(_)
    if not youtube.conectado():
        raise SystemExit(f"Faltan las claves de YouTube: {', '.join(youtube.CLAVES)} (ver README)")
    pendientes = guiones.pendientes()
    if not pendientes:
        raise SystemExit("No quedan guiones por publicar: añade más en guiones.yaml")
    guion = pendientes[0]
    resultado = youtube.subir(guion, video.crear(guion, SALIDA))
    # Se registra justo después de subir para no repetir nunca un vídeo.
    ahora = datetime.datetime.now(datetime.UTC).isoformat(timespec="seconds")
    guiones.registrar({"id": guion["id"], "fecha": ahora, **resultado})
    print(f"Subido: https://youtube.com/shorts/{resultado['video']}")
    if resultado["visibilidad"] != "public":
        print(f"AVISO: YouTube lo ha dejado como «{resultado['visibilidad']}». "
              "Suele faltar la auditoría de la API (ver README).", file=sys.stderr)


def iconos(args):
    print("\n".join(sorted(n for n in guiones.iconos() if args.palabra in n)))


def main():
    p = argparse.ArgumentParser(prog="python -m canal", description="Crea y publica Shorts de curiosidades")
    sub = p.add_subparsers(required=True)
    sub.add_parser("comprobar", help="revisa guiones.yaml").set_defaults(f=comprobar)
    g = sub.add_parser("generar", help="crea un vídeo en salida/ sin subirlo")
    g.add_argument("id", nargs="?", help="id del guion; si no se indica, el siguiente pendiente")
    g.set_defaults(f=generar)
    sub.add_parser("publicar", help="crea el siguiente vídeo y lo sube a YouTube").set_defaults(f=publicar)
    i = sub.add_parser("iconos", help="busca iconos por nombre (en inglés)")
    i.add_argument("palabra")
    i.set_defaults(f=iconos)
    args = p.parse_args()
    args.f(args)


if __name__ == "__main__":
    main()
