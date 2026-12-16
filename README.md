# OptiJack (Jak and Daxter Collection, PS Vita)

Plugin taiHEN que mejora el rendimiento de Jak 1 (US 1.00, `PCSA00080`) en una Vita con HENkaku.
Se usa con **tu propia copia original** del juego. Este repositorio no contiene datos del juego, solo desplazamientos y codigo.

## Que hace
- Quita el limite de 20 fps del port y lo deja en 30 (`fps=30`), o 60 en zonas ligeras (`fps=60`, no recomendado: se siente irregular).
- Resolucion interna configurable (`fb=640x368` recomendado; 480x272 causa errores de textura).
- Sube el reloj a 444/222/222/166 MHz al abrir el juego (`clock=1`).
- Modo de medicion (`diag=1`) que escribe `ux0:data/optijack/log.txt`.

## Instalar
1. Copia `optijack.suprx` a `ur0:tai/`.
2. En `ur0:tai/config.txt`, bajo `*PCSA00080`, agrega la linea `ur0:tai/optijack.suprx`.
3. Reinicia. La primera vez crea `ux0:data/optijack/config.txt`.
4. Desactiva el parche de FPS/resolucion de Jak 1 en VitaGrafix para que no choquen.

## Limites conocidos
- Zonas con 3000+ dibujos por cuadro siguen bajando a 19-25 fps: el costo esta en el codigo del port (armado de dibujos por objeto), no en la GPU ni el reloj.
- Opciones experimentales sin beneficio medido: `cull=N` (omite dibujos chicos, pierde texturas), `prof=1`, `thr=1` (diagnostico, puede cerrar el juego), `vsync=0` (pantalla negra).

Licencia: GPLv3. Las ubicaciones de parche FPS/FB coinciden con el patchlist de VitaGrafix (Electry).
