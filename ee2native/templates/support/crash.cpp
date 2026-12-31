// EE2Native support code. Written by the tool on every recompile: do not edit.
// Says where a crash happened. On its own file, because the Windows headers and raylib share names.
#include "crash.h"

#include <cstdio>
#include <cstdlib>

namespace
{
    uint32_t (*g_gamePc)() = nullptr;

    void header(const char *what)
    {
        std::fprintf(stderr, "\n[ee2n:crash] %s, game code at 0x%08x\n", what, g_gamePc ? g_gamePc() : 0u);
    }
}

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

namespace
{
    LONG WINAPI onCrash(EXCEPTION_POINTERS *info)
    {
        char text[96];
        std::snprintf(text, sizeof(text), "error 0x%08lx", info->ExceptionRecord->ExceptionCode);
        if (info->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && info->ExceptionRecord->NumberParameters >= 2)
            std::snprintf(text, sizeof(text), "%s of address 0x%llx",
                          info->ExceptionRecord->ExceptionInformation[0] ? "bad write" : "bad read",
                          static_cast<unsigned long long>(info->ExceptionRecord->ExceptionInformation[1]));
        header(text);

        const HANDLE process = GetCurrentProcess(), thread = GetCurrentThread();
        SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
        SymInitialize(process, nullptr, TRUE);
        CONTEXT context = *info->ContextRecord;
        STACKFRAME64 frame{};
        frame.AddrPC.Offset = context.Rip;
        frame.AddrFrame.Offset = context.Rbp;
        frame.AddrStack.Offset = context.Rsp;
        frame.AddrPC.Mode = frame.AddrFrame.Mode = frame.AddrStack.Mode = AddrModeFlat;
        for (int i = 0; i < 24 && StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &context, nullptr,
                                              SymFunctionTableAccess64, SymGetModuleBase64, nullptr) &&
                        frame.AddrPC.Offset != 0;
             ++i)
        {
            const DWORD64 address = frame.AddrPC.Offset, base = SymGetModuleBase64(process, address);
            char module[MAX_PATH] = "?";
            if (base)
                GetModuleFileNameA(reinterpret_cast<HMODULE>(base), module, sizeof(module));
            const char *name = module;
            for (const char *p = module; *p; ++p)
                if (*p == '\\')
                    name = p + 1;
            alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 256] = {};
            SYMBOL_INFO *symbol = reinterpret_cast<SYMBOL_INFO *>(buffer);
            symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol->MaxNameLen = 255;
            DWORD64 offset = 0;
            const bool named = SymFromAddr(process, address, &offset, symbol);
            std::fprintf(stderr, "[ee2n:crash]   %s+0x%llx %s\n", name, static_cast<unsigned long long>(address - base),
                         named ? symbol->Name : "");
        }
        std::fflush(stderr);
        return EXCEPTION_CONTINUE_SEARCH;
    }
}

void ee2n::reportCrashes(uint32_t (*gamePc)())
{
    g_gamePc = gamePc;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    SetUnhandledExceptionFilter(onCrash);
}

#elif defined(__linux__) || defined(__APPLE__)
#include <csignal>
#include <initializer_list>
#include <execinfo.h>
#include <unistd.h>

namespace
{
    void onCrash(int signal, siginfo_t *info, void *)
    {
        char text[96];
        std::snprintf(text, sizeof(text), "%s at address %p",
                      signal == SIGSEGV ? "bad memory access" : signal == SIGFPE  ? "arithmetic error"
                                                            : signal == SIGILL ? "unknown instruction"
                                                            : signal == SIGABRT ? "abort"
                                                                                : "bus error",
                      info->si_addr);
        header(text);
        void *frames[24];
        const int count = backtrace(frames, 24);
        std::fflush(stderr);
        backtrace_symbols_fd(frames, count, STDERR_FILENO);
        std::signal(signal, SIG_DFL);
        raise(signal);
    }
}

void ee2n::reportCrashes(uint32_t (*gamePc)())
{
    g_gamePc = gamePc;
    static char stack[65536]; // also works when the crash is a full stack
    stack_t alternative{};
    alternative.ss_sp = stack;
    alternative.ss_size = sizeof(stack);
    sigaltstack(&alternative, nullptr);
    struct sigaction action{};
    action.sa_sigaction = onCrash;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    for (const int signal : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT})
        sigaction(signal, &action, nullptr);
}
#else
void ee2n::reportCrashes(uint32_t (*gamePc)()) { g_gamePc = gamePc; }
#endif
