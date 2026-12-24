# Ronda Cero

Shooter táctico en primera persona para Android, hecho en C++ con Unreal Engine 5. Partidas de 4 contra 4 con bots, sin conexión.

> **Estado:** el código todavía no se ha compilado con Unreal. El mapa y la navegación sí están probados (`Tests/grid_test.cpp`).

## Qué incluye

- **Táctico:** compra de armas, plantar o desactivar la carga en A o B, cambio de lado y victoria a 5 rondas.
- **Refriega:** reapariciones, vida que se regenera y victoria a 40 bajas.
- **5 armas** con retroceso, dispersión, mira y daño en la cabeza.
- **4 agentes** con dos habilidades cada uno: impulso, destello, humo, pulso, cura y muro.
- **Bots** con tres dificultades.
- **Controles táctiles**, disparo automático opcional y sensibilidad ajustable. En PC, teclado y ratón.

No hay archivos `.uasset`: mapa, personajes, armas e interfaz se generan desde C++ con las formas básicas del motor. Faltan sonido, animaciones con esqueleto y multijugador en línea.

## Abrirlo en Windows

1. Instala **Unreal Engine 5.9** desde Epic Games Launcher. En *Opciones* de esa versión, marca **Android**.
2. Instala **Visual Studio 2026** (18.0 o posterior) o **2022** (17.14 o posterior) con «Desarrollo de juegos con C++». El compilador MSVC 14.51 no es compatible: con Visual Studio 2026 18.10 o posterior, añade el componente `v14.50 LTSC`.
3. Haz doble clic en `RondaCero.uproject`.
4. Acepta compilar los módulos y pulsa **Play**.

El nivel aparece vacío en el editor. Es normal: el mapa se construye al pulsar Play.

## Crear el APK

1. Instala Android Studio Koala 2024.1.2 con **SDK 35**, **NDK r27c** y Build-Tools 35.0.1, además de OpenJDK 21. Son los [requisitos de Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/android-development-requirements-for-unreal-engine) para la 5.8; esa página aún no detalla la 5.9.
2. En el editor, abre *Project Settings > Platforms > Android* y pulsa **Configure Now** si aparece.
3. Elige *Platforms > Android > Package Project*.
4. Con el móvil conectado y la depuración USB activa, ejecuta el archivo `Install_...bat` que se genera.

## Controles en PC

| Acción | Tecla |
|---|---|
| Moverse / esprintar | WASD / Mayús |
| Disparar / mirar | Clic izquierdo / derecho |
| Saltar / agacharse o deslizarse | Espacio / Ctrl |
| Recargar / cambiar de arma | R / Q |
| Habilidades | C y E |
| Plantar o desactivar | Mantener F |
| Arsenal / pausa | B / P |

## Dónde tocar

| Archivo | Contenido |
|---|---|
| `RCTypes.cpp` | Armas, agentes y tiempos: aquí se ajusta el equilibrio |
| `RCGrid.h` | Plano del mapa y búsqueda de rutas |
| `RCArena` | Construcción del mapa y luces |
| `RCCharacter` | Movimiento, disparo y vida |
| `RCGameMode` | Rondas, economía, carga y efectos de habilidades |
| `RCBotController` | IA |
| `RCPlayerController` / `RCHUD` | Entrada e interfaz |
