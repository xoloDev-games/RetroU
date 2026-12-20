# Procedencia de fuentes N64

La importación del 6 de diciembre de 2026 parte del ZIP de fuentes verificado de RetroU v0.5.2. [Distribución de referencia](https://github.com/xoloDev-games/RetroU/releases/tag/v0.5.2).

| Árbol | Revisión y selección |
|---|---|
| Frontend y adaptaciones | RetroU `445183b054584d3ad6e50873d0dd7518773f388d`. Las fuentes de RC64-009 se conservan salvo las adaptaciones de rutas de inclusión y build necesarias para el árbol independiente. |
| Servicios Wii U, RSP LLE y compresión | Instantánea adaptada `d3c56db253cd1b20987eb33ecd5797c60e527b64`. Los servicios Wii U seleccionados se ubican en `platform/wiiu`. Los subárboles cxd4 y MiniLZO conservan sus avisos. |
| Not64 | Base `d35a7a1c454eca973995939dbca3f06725cf4a6e`. La copia de la instantánea incluye cambios Wii U. [Publicación upstream](https://github.com/extremscorner/not64/releases/tag/20260410). |
| GLideN64 | Base `a04081ad6a966a9413bea63a55f502e0dc98bb18` con el backend GX2 de la instantánea. [Revisión upstream](https://github.com/gonetz/GLideN64/commit/a04081ad6a966a9413bea63a55f502e0dc98bb18). |
| CafeGLSL | SDK Wii U `v1.0.0-rc1`, archivo estático SHA-256 `254aa21a33e6129a98279cb13de24e910409936e07afa7c22bf1690fa4efb193`. Se incluye el SDK fijado de la referencia. |

Los tres generadores `tools/patch-n64-*.py` son los del ZIP de referencia. CMake genera las variantes de audio, vídeo y GLideN64 en el directorio de compilación. La selección de fuentes se trasladó de los Makefiles de referencia a CMake. No se requiere el árbol ni el Makefile de Our64 para resolver esas rutas.

Los textos de licencia se conservan junto a los componentes y en el [inventario de licencias de RetroU](../../../LICENSES.md).
