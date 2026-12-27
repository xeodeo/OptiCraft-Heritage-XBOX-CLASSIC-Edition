// Pila de llamadas al caerse (sin depurador en el PC): direcciones para pila.sh
#pragma once
#include <windows.h>
#include <cstdio>
static LONG WINAPI alCaer(EXCEPTION_POINTERS *e) { fflush(stdout); CONTEXT c = *e->ContextRecord; char *b = (char*)GetModuleHandleA(0); IMAGE_NT_HEADERS *h = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew); (void)h; fprintf(stderr, "CAIDA %lx\n", e->ExceptionRecord->ExceptionCode);
 for (int i = 0; i < 25 && c.Rip; i++) { fprintf(stderr, "@%llx\n", (unsigned long long)(c.Rip - (DWORD64)b)); DWORD64 ib; auto *f = RtlLookupFunctionEntry(c.Rip, &ib, 0); if (!f) { c.Rip = *(DWORD64*)c.Rsp; c.Rsp += 8; continue; } void *hd; DWORD64 ef; RtlVirtualUnwind(0, ib, c.Rip, f, &c, &hd, &ef, 0); } fflush(stderr); TerminateProcess(GetCurrentProcess(), 99); }
static struct AlCaer { AlCaer() { SetUnhandledExceptionFilter(alCaer); } } g_alCaer;
// Vigilante: si el hilo principal lleva 15 s en la misma vuelta, saca su pila y termina (98)
#include <atomic>
#include <thread>
static std::atomic<long> g_vuelta{0};
static struct Vigila { HANDLE h; Vigila() { DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS); std::thread([this] { long a = -1; for (;;) { Sleep(15000); long b = g_vuelta; if (a == b && b > 0) { SuspendThread(h); CONTEXT c{}; c.ContextFlags = CONTEXT_FULL; GetThreadContext(h, &c); EXCEPTION_RECORD r{}; r.ExceptionCode = 0xC01DC01D; EXCEPTION_POINTERS p{&r, &c}; fprintf(stderr, "vuelta %ld\n", b); LONG WINAPI alColgar(EXCEPTION_POINTERS *); alColgar(&p); } a = b; } }).detach(); } } g_vigila;
LONG WINAPI alColgar(EXCEPTION_POINTERS *e) { CONTEXT c = *e->ContextRecord; char *b = (char*)GetModuleHandleA(0); fprintf(stderr, "CAIDA colgado\n"); for (int i = 0; i < 25 && c.Rip; i++) { fprintf(stderr, "@%llx\n", (unsigned long long)(c.Rip - (DWORD64)b)); DWORD64 ib; auto *f = RtlLookupFunctionEntry(c.Rip, &ib, 0); if (!f) { c.Rip = *(DWORD64*)c.Rsp; c.Rsp += 8; continue; } void *hd; DWORD64 ef; RtlVirtualUnwind(0, ib, c.Rip, f, &c, &hd, &ef, 0); } fflush(stderr); TerminateProcess(GetCurrentProcess(), 98); return 0; }
