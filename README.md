# Luxkor Hub

Centro para instalar, actualizar y desinstalar mis aplicaciones sin ir al repositorio.
App nativa de Windows (C + Win32 + GDI+), ~200 KB. Se actualiza sola desde sus Releases.

## Descargar
Ultima version en **Releases** (`LuxkorHub.exe`).

## Funciones
- Instalar, actualizar (una o todas) y desinstalar apps desde sus Releases de GitHub.
- Buscador, orden (A-Z, recientes, estado) y categorias por topic.
- Lista en cache: abre al instante y funciona sin conexion.
- Iconos de cada app y novedades de cada version (notas del Release).
- Buscar en el PC una app ya instalada y vincularla; abrir ubicacion; accesos directos.
- Ajustes: token de GitHub, comprobacion automatica, actualizar apps solo, carpeta de instalacion.
- Autoactualizacion del propio hub: detecta versiones nuevas (al abrir y cada hora), muestra las novedades y se reemplaza solo al aceptar.
- Detecta si una app esta abierta ("Abierta") y ofrece **Cerrar** o **Cerrar y actualizar**.
- Bandeja del sistema opcional (seguir en segundo plano, iniciar con Windows, avisos de actualizaciones).
- Reinstalar una app (reemplazar la version descargada) desde su menu.
- Rendimiento: efectos visuales en modo Automatico (reduce solos los efectos si el equipo va lento), Completos o Reducidos.
- Pagina de Ajustes ampliada: cierre de ventana, efectos visuales, que hacer si la app esta abierta, etc.

## Como aparece una app en el hub
1. El repo debe ser publico y estar en la cuenta `Luxkor`.
2. Anadir el topic `luxkor-app` al repo.
3. Publicar un Release (tag `v1.0.0`) con un unico `.exe` adjunto.
4. En el hub, pulsar **Actualizar**.

Opcional:
- **Categoria:** anadir otro topic `luxkor-<nombre>` (por ejemplo `luxkor-roblox`).
- **Icono:** subir un `icon.png` a la raiz del repo de la app.
- **Novedades:** se leen de la descripcion del Release.

## Compilar
`build.sh` (mingw-w64) o el workflow de GitHub Actions: se ejecuta solo al cambiar el codigo en `main`
y publica un Release `v1.0.N` con el `.exe` (el numero N sube solo y se usa para la autoactualizacion).
