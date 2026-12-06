#include "crash_capture.hpp"
#include "dvar.h"
#include <Windows.h>
#include <dbghelp.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>

namespace CrashCapture {
namespace {
using WriteDump=BOOL(WINAPI*)(HANDLE,DWORD,HANDLE,MINIDUMP_TYPE,
    const PMINIDUMP_EXCEPTION_INFORMATION,const PMINIDUMP_USER_STREAM_INFORMATION,
    const PMINIDUMP_CALLBACK_INFORMATION);
std::atomic<ULONGLONG> armedUntil{};
std::atomic_flag recording=ATOMIC_FLAG_INIT;
wchar_t textPath[32768]{},dumpPath[32768]{};
WriteDump writeDump{};
PVOID handler{};
void line(HANDLE file,const char* text) {
    DWORD written{};
    WriteFile(file,text,static_cast<DWORD>(std::strlen(text)),&written,nullptr);
}
LONG CALLBACK capture(EXCEPTION_POINTERS* info) {
    if (!info || !info->ExceptionRecord || !info->ContextRecord ||
        GetTickCount64()>armedUntil.load())return EXCEPTION_CONTINUE_SEARCH;
    auto code=info->ExceptionRecord->ExceptionCode;
    if (code!=EXCEPTION_ACCESS_VIOLATION && code!=EXCEPTION_ILLEGAL_INSTRUCTION &&
        code!=EXCEPTION_IN_PAGE_ERROR && code!=EXCEPTION_INT_DIVIDE_BY_ZERO)
        return EXCEPTION_CONTINUE_SEARCH;
    if(recording.test_and_set())return EXCEPTION_CONTINUE_SEARCH;
    armedUntil=0;
    HANDLE file=CreateFileW(textPath,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,0,nullptr);
    if(file!=INVALID_HANDLE_VALUE) {
        char buffer[2048]{};
        auto& context=*info->ContextRecord;
        auto base=reinterpret_cast<unsigned long long>(GetModuleHandleW(nullptr));
        std::snprintf(buffer,sizeof(buffer),
            "T7MP-MOD MSMC first-chance fault after grant request\r\n"
            "A first-chance exception may still be handled by the game. Correlate with an actual crash.\r\n"
            "Code=%08lX Thread=%lu GameBase=%016llX\r\n"
            "RIP=%016llX GameRVA=%016llX RSP=%016llX RBP=%016llX\r\n"
            "RAX=%016llX RBX=%016llX RCX=%016llX RDX=%016llX\r\n"
            "RSI=%016llX RDI=%016llX R8=%016llX R9=%016llX\r\n"
            "R10=%016llX R11=%016llX R12=%016llX R13=%016llX R14=%016llX R15=%016llX\r\n",
            code,GetCurrentThreadId(),base,context.Rip,context.Rip-base,context.Rsp,context.Rbp,
            context.Rax,context.Rbx,context.Rcx,context.Rdx,context.Rsi,context.Rdi,
            context.R8,context.R9,context.R10,context.R11,context.R12,context.R13,context.R14,context.R15);
        line(file,buffer);
        if(info->ExceptionRecord->NumberParameters>=2) {
            std::snprintf(buffer,sizeof(buffer),"AccessType=%llu Target=%016llX\r\n",
                static_cast<unsigned long long>(info->ExceptionRecord->ExceptionInformation[0]),
                static_cast<unsigned long long>(info->ExceptionRecord->ExceptionInformation[1]));
            line(file,buffer);
        }
        MEMORY_BASIC_INFORMATION region{};
        if(VirtualQuery(reinterpret_cast<void*>(context.Rip),&region,sizeof(region))) {
            wchar_t module[1024]{};
            if(GetModuleFileNameW(static_cast<HMODULE>(region.AllocationBase),module,1024)) {
                char name[4096]{};
                WideCharToMultiByte(CP_UTF8,0,module,-1,name,sizeof(name),nullptr,nullptr);
                std::snprintf(buffer,sizeof(buffer),"FaultModuleRVA=%016llX\r\n",
                    context.Rip-reinterpret_cast<unsigned long long>(region.AllocationBase));
                line(file,buffer);line(file,name);line(file,"\r\n");
            }
        }
        unsigned long long stack[128]{};
        SIZE_T got{};
        if(ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(context.Rsp),
                             stack,sizeof(stack),&got)) {
            line(file,"Stack words from RSP\r\n");
            for(size_t n=0;n<got/8;++n) {
                std::snprintf(buffer,sizeof(buffer),"+%03llX %016llX\r\n",
                    static_cast<unsigned long long>(n*8),stack[n]);
                line(file,buffer);
            }
        }
        FlushFileBuffers(file);CloseHandle(file);
    }
    if(writeDump) {
        HANDLE dump=CreateFileW(dumpPath,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,0,nullptr);
        if(dump!=INVALID_HANDLE_VALUE) {
            MINIDUMP_EXCEPTION_INFORMATION exception{GetCurrentThreadId(),info,FALSE};
            writeDump(GetCurrentProcess(),GetCurrentProcessId(),dump,MiniDumpNormal,&exception,nullptr,nullptr);
            CloseHandle(dump);
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
}
void Install() {
    if(handler)return;
    auto folder=Mod::Root()/"assets/console";
    std::error_code error;
    std::filesystem::create_directories(folder,error);
    auto text=(folder/"msmc-crash.txt").wstring();
    auto dump=(folder/"msmc-crash.dmp").wstring();
    if(error || text.size()>=32768 || dump.size()>=32768)return;
    std::wmemcpy(textPath,text.c_str(),text.size()+1);
    std::wmemcpy(dumpPath,dump.c_str(),dump.size()+1);
    auto dbghelp=LoadLibraryExW(L"dbghelp.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(dbghelp)writeDump=reinterpret_cast<WriteDump>(GetProcAddress(dbghelp,"MiniDumpWriteDump"));
    handler=AddVectoredExceptionHandler(1,capture);
}
void Arm() {
    if(!handler) {Mod::QueueLine("[MSMC] Crash capture is unavailable.");return;}
    recording.clear();armedUntil=GetTickCount64()+30000;
    Mod::QueueLine("[MSMC] Fault capture armed for 30 seconds. Output: assets/console/msmc-crash.txt and .dmp");
}
}
