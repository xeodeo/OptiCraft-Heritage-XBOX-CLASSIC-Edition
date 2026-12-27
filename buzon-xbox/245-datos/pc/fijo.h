// Reloj y azar fijos para que dos pasadas salgan iguales (hora del chat firmado, golpes repetidos en 100 ms, claves RSA). Va con -Wl,--wrap.
#pragma once
#include <atomic>
#include <chrono>
static std::atomic<long long> g_ms{1000000000000LL}; // avanza con cada paquete leido, no con cada consulta: hay otro hilo que mira la hora sin parar
extern "C" {
std::chrono::steady_clock::time_point __wrap__ZNSt6chrono3_V212steady_clock3nowEv() { return std::chrono::steady_clock::time_point(std::chrono::milliseconds(g_ms)); }
std::chrono::system_clock::time_point __wrap__ZNSt6chrono3_V212system_clock3nowEv() { return std::chrono::system_clock::time_point(std::chrono::duration_cast<std::chrono::system_clock::duration>(std::chrono::milliseconds(g_ms))); }
long long __wrap__time64(long long *t) { long long s = 1700000000; if (t) *t = s; return s; }
int __wrap_mbedtls_ctr_drbg_random(void *, unsigned char *o, size_t n) { static unsigned char k; while (n--) *o++ = (unsigned char)(1 + (k++ % 250)); return 0; }
}
