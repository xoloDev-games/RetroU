# N64: estados y ajustes sin reinicio redundante — 2026-12-03

N64-18 y NAV-14 confirmados por el usuario en Wii U con WUHB/Aroma el 2026-12-03. Instalar la WUHB nueva desde `dist/wiiu/apps/RetroN64U/RetroN64U.wuhb`; el ZIP histórico v0.3.0-atari.1 no contiene estos cambios. ATARI-1..8 y REG-ATARI ya fueron confirmados por el usuario; esta ronda verifica los cambios posteriores de N64. No se solicitan pruebas RPX/Tiramisu.

| ID | Pasos | Resultado esperado |
|---|---|---|
| NAV-14 | Durante una ROM N64, HOME → Ajustes. Recorrer todas las filas arriba/abajo y dar la vuelta a la lista. | Seis filas: cuatro de vibración, Controles y Restablecer ajustes del juego. No hay reinicio ni fila vacía seleccionable. |
| NAV-14 | Cambiar vibración y mandos, volver al juego; salir a biblioteca, HOME, reabrir la misma ROM y otra y Cerrar aplicación. | Ajustes aplicados sin reiniciar; HOME y salida estables, progreso conservado al volver de Ajustes. |
| N64-18 | Durante una ROM, HOME → Guardar estado. Guardar en las cuatro ranuras. Desde la raíz, volver a Cargar estado y cargar dos ranuras distintas; repetir sin reanudar entre operaciones. | Al terminar vuelve a la raíz del menú rápido, con «Estado guardado/cargado · Ranura N» unos 3 segundos. Partida pausada hasta Continuar; miniaturas actualizadas y ningún botón pendiente activa otra acción. |
| N64-18 | Cargar una ranura vacía, si la hay, y después una válida. | Mensaje de error sin falsa confirmación; vuelve a la raíz, permite reintentar. No retirar la SD para forzar errores. |

Logs: `sd:/retrou/retrou_n64.log` y `sd:/retrou/n64/retrou_n64.log`. `n64_home_menu_disabled_for_launch` registra la reserva de HOME. Indicar la acción exacta si falla y conservar los logs antes de otra sesión.

Diagnóstico previo: primer cierre a los 4373 VI; segunda sesión ejecuta 850 VI y termina al ceder primer plano. No hay excepción registrada que demuestre por sí sola la causa completa del bloqueo. Se corrige la omisión comprobada de deshabilitar HOME al reiniciar, sin alterar el motor ni su pausa gráfica. La opción de reinicio se retiró después por petición del usuario, al ser redundante en N64; N64-19 queda sustituido por NAV-14 y no se declara aprobado.

Verificación local: compilación/staging N64 y prueba host de resultados/avisos de estados correctos; cabeceras y SHA-256 de staging comprobadas en native/build/n64-menu-verification.json. No acredita la navegación ni HOME reales en Wii U.
