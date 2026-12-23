/*
 * netplay_socket_lib.hpp - Referencia compartida de socket_lib en __WUT__.
 *
 * En Cemu, socket_lib_finish() desactiva los sockets globalmente. Varias
 * partes de netplay necesitan sockets (transporte TCP, deteccion de IP local
 * y Fase 5 UPnP/NAT-PMP); contarlas evita un finish prematuro. En anfitrion
 * las funciones son no-op.
 */

#ifndef RETROU_NETPLAY_SOCKET_LIB_HPP
#define RETROU_NETPLAY_SOCKET_LIB_HPP

namespace retrou {
namespace netplay_socket_lib {

#ifdef __WUT__
void acquire();
void release();
#else
inline void acquire() {}
inline void release() {}
#endif

} /* namespace netplay_socket_lib */
} /* namespace retrou */

#endif /* RETROU_NETPLAY_SOCKET_LIB_HPP */
