# OptiJack (Jak and Daxter Collection, PS Vita)

Plugin taiHEN que mejora el rendimiento de **Jak 1** (US 1.00, `PCSA00080`, modulo `Jak1_retail_psp2`, NID `0x109D6AD5`)
en una Vita con HENkaku. Se usa con **tu propia copia original** del juego. Este repositorio no contiene datos del juego,
solo desplazamientos y codigo.

## Que logra (medido en una Vita Slim, firmware 3.65)
- El port limita el juego a **20 fps**. Con OptiJack queda en **30 fps** la mayor parte del tiempo (~85-90% de los cuadros).
- Sube el reloj a 444/222/222/166 MHz al abrir el juego (no hace falta PSVshell).
- En escenas muy cargadas (3000+ dibujos por cuadro) sigue bajando a ~19-25 fps. Ver "Limites".

## Instalar
1. Copia `optijack.suprx` a `ur0:tai/`.
2. En `ur0:tai/config.txt`, bajo `*PCSA00080`, agrega `ur0:tai/optijack.suprx`.
3. Reinicia. La primera vez crea `ux0:data/optijack/config.txt`.
4. Desactiva el parche de Jak 1 en VitaGrafix para que no choquen.

## Configuracion recomendada (`ux0:data/optijack/config.txt`)
```
fps=30
fb=640x368
vsync=1
clock=1
diag=0
lod=0.5
```
El archivo se lee al abrir el juego: para cambiar un valor basta cerrar y volver a abrir Jak 1.

## Opciones
| Clave | Valores | Notas |
|---|---|---|
| `fps` | 20 / 30 / 60 | 30 recomendado. 60 se siente irregular: en zonas pesadas salta entre 60/30/20. |
| `fb` | `640x368` (def.), `WxH` o `off` | `480x272` causa errores de textura. No mejora los fps. |
| `vsync` | 1 | **No poner 0**: pantalla negra (con sonido). |
| `clock` | 1 / 0 | Pide 444/222/222/166 MHz. |
| `lod` | 0.1 - 4.0 | Escala la variable de LOD del juego (`get-lod-dist-mul`). 0.5 da una mejora minima; valores menores no aportan. |
| `diag` | 0 / 1 | Mide cuadros, dibujos y llamadas GXM y escribe `ux0:data/optijack/log.txt`. Con 1 el juego va algo mas lento. |

Opciones experimentales **sin beneficio medido** (dejar apagadas): `cull=N`, `ring=1|2`, `ocean=off` (requiere `sym=1`),
`sym=1`, `prof=1`, `thr=1` (esta ultima llego a cerrar el juego).

## Que se probo y no ayudo en zonas pesadas
Resolucion menor, reloj, LOD, omitir dibujos pequenos, apagar el oceano, agrandar los buferes de la GPU.
Con PSVshell se ve que en esas escenas **tres nucleos de CPU (~85%) y la GPU (~92%)** estan casi al maximo a la vez: el
trabajo por cuadro del port (miles de dibujos pequenos, cada uno con cambios de textura/uniformes/vertices) excede lo que
la Vita puede hacer a 30 fps. Arreglarlo de fondo requiere rehacer el renderizador (como OpenGOAL en PC), no un parche.

## Notas tecnicas
- Parches: `0x1B4B8` / `0x1BA2E` (tope de vblank), `0x1B250` / `0x1B260` (resolucion), seg0 del modulo. Se verifican los bytes
  originales antes de parchear. Coinciden con el patchlist de VitaGrafix.
- El codigo del juego es una traduccion estatica MIPS->ARM con los registros de la PS2 en memoria (`r7`) y la tabla de
  simbolos de GOAL en `r6` (`#f = s7`, `#t = s7 + 8`). ~33 funciones de dibujo estan reescritas en ARM nativo y registradas por nombre.
- `get-lod-dist-mul` devuelve `1.0 / *(float*)0x81d0c614`.
- Solo Jak 1 US 1.00. Jak 2 / Jak 3 (NID `0x15059015` / `0x790EBAD9`) no estan implementados.
- Compilar: GitHub Actions (instala VitaSDK con vdpm). Requiere `libc_min.c` (memcpy/memset) por `-nostdlib`.

Licencia: GPLv3. Las ubicaciones de parche FPS/FB coinciden con el patchlist de VitaGrafix (Electry).
