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

1. Instala **Unreal Engine 5.4 o posterior** desde Epic Games Launcher. En las opciones de instalación, marca **Android**.
2. Instala **Visual Studio 2022** con «Desarrollo de juegos con C++».
3. Haz doble clic en `RondaCero.uproject`. Si tu versión no es la 5.4, haz clic derecho y elige *Switch Unreal Engine version*.
4. Acepta compilar los módulos y pulsa **Play**.

El nivel aparece vacío en el editor. Es normal: el mapa se construye al pulsar Play.

## Crear el APK

1. Instala Android Studio con el SDK y el NDK de tu versión de Unreal ([requisitos de Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/android-development-requirements-for-unreal-engine)):

   | Unreal | SDK recomendado | NDK |
   |---|---|---|
   | 5.4 | 33 | r25b |
   | 5.5 | 34 | r25b |
   | 5.6 | 34 | r27c |
   | 5.7 | 35 | r27c |

   El proyecto apunta a Android 14, así que instala también el SDK 34.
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
