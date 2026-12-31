/*
 * rn_spinlock.hpp - Spinlock minimo (std::atomic_flag) para cruces entre el
 * hilo de juego y el hilo de red.
 *
 * En Cemu/WUT los std::mutex (pthread/coreinit mutex) pueden perder el
 * despertar bajo contencion entre dos hilos de la app: en FBNeo el hilo
 * principal empuja ~8 mensajes por frame mientras el hilo de red saca la cola
 * cada 5 ms, y el watchdog llego a ver ambos hilos parados en el mutex. Las
 * secciones criticas que protegemos aqui son solo operaciones de contenedores
 * en memoria (sin I/O, sin HTTP, sin llamadas a sesiones), por lo que un
 * spinlock es seguro y predecible. En Wii U hay 3 cores y Cemu usa hilos del
 * host, asi que el que espera no bloquea al que tiene el lock.
 */

#ifndef RETROU_RETRONET_RN_SPINLOCK_HPP
#define RETROU_RETRONET_RN_SPINLOCK_HPP

#include <atomic>

namespace retrou {
namespace retronet {

class SpinLock {
public:
    SpinLock() = default;
    SpinLock(const SpinLock &) = delete;
    SpinLock &operator=(const SpinLock &) = delete;

    void lock() {
        while (flag_.test_and_set(std::memory_order_acquire)) {
            for (int i = 0; i < 32; ++i) {
                std::atomic_signal_fence(std::memory_order_seq_cst);
            }
        }
    }
    void unlock() { flag_.clear(std::memory_order_release); }

private:
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;
};

} /* namespace retronet */
} /* namespace retrou */

#endif /* RETROU_RETRONET_RN_SPINLOCK_HPP */
