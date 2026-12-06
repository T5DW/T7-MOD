#include "hook.hpp"
#include <Windows.h>
#include <MinHook.h>
#include <array>
#include <algorithm>
#include <cstring>
#include <limits>
#include <mutex>
#include <vector>

namespace utils::hook
{
    namespace
    {
        std::mutex patch_mutex;

    } // namespace

    bool initialize()
    {
        auto status = MH_Initialize();
        return status == MH_OK || status == MH_ERROR_ALREADY_INITIALIZED;
    }

    bool read(std::uintptr_t address, void *data, std::size_t size) noexcept
    {
        if (!address || !data || !size ||
            size > std::numeric_limits<std::uintptr_t>::max() - address)
            return false;
        SIZE_T got = 0;
        return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(address), data, size,
                                 &got) &&
               got == size;
    }

    bool write(std::uintptr_t address, const void *data, std::size_t size)
    {
        if (!address || !data || !size ||
            size > std::numeric_limits<std::uintptr_t>::max() - address)
            return false;
        std::lock_guard lock(patch_mutex);

        struct region
        {
            void *address;
            SIZE_T size;
            DWORD protection;
        };

        std::vector<region> changed;
        auto restore = [&]
        {
            bool ok = true;
            for (auto it = changed.rbegin(); it != changed.rend(); ++it)
            {
                DWORD ignored;
                if (!VirtualProtect(it->address, it->size, it->protection, &ignored))
                    ok = false;
            }
            return ok;
        };
        for (auto p = address; p < address + size;)
        {
            MEMORY_BASIC_INFORMATION info{};
            if (!VirtualQuery(reinterpret_cast<void *>(p), &info, sizeof(info)) ||
                info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
            {
                restore();
                return false;
            }
            auto end = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
            auto count = (std::min)(address + size, end) - p;
            DWORD old;
            if (!count ||
                !VirtualProtect(reinterpret_cast<void *>(p), count, PAGE_EXECUTE_READWRITE, &old))
            {
                restore();
                return false;
            }
            changed.push_back({reinterpret_cast<void *>(p), count, old});
            p += count;
        }
        SIZE_T written = 0;
        bool ok = WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(address), data,
                                     size, &written) &&
                  written == size;
        FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void *>(address), size);
        bool restored = restore();
        return ok && restored;
    }

    bool nop(std::uintptr_t address, std::size_t count)
    {
        if (!count || count > 1024 * 1024)
            return false;
        std::vector<unsigned char> bytes(count, 0x90);
        return write(address, bytes.data(), bytes.size());
    }

    namespace
    {
        bool branch(std::uintptr_t at, const void *to, unsigned char opcode)
        {
            if (!at || !to)
                return false;
            auto delta = static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(to)) -
                         static_cast<std::int64_t>(at) - 5;
            if (delta < INT32_MIN || delta > INT32_MAX)
                return false;
            unsigned char bytes[5] = {opcode};
            auto rel = static_cast<std::int32_t>(delta);
            memcpy(bytes + 1, &rel, 4);
            return write(at, bytes, sizeof(bytes));
        }
    } // namespace

    bool call(std::uintptr_t address, const void *destination)
    {
        return branch(address, destination, 0xe8);
    }

    bool jump(std::uintptr_t address, const void *destination)
    {
        return branch(address, destination, 0xe9);
    }

    bool detour::create(std::uintptr_t address, void *replacement, bool enabled)
    {
        if (target_ || !address || !replacement || !initialize())
            return false;
        auto p = reinterpret_cast<void *>(address);
        void *trampoline = nullptr;
        if (MH_CreateHook(p, replacement, &trampoline) != MH_OK)
            return false;
        target_ = p;
        original_ = trampoline;
        if (enabled && !enable())
        {
            clear();
            return false;
        }
        return true;
    }

    bool detour::enable()
    {
        if (!target_)
            return false;
        auto s = MH_EnableHook(target_);
        return s == MH_OK || s == MH_ERROR_ENABLED;
    }

    bool detour::disable()
    {
        if (!target_)
            return false;
        auto s = MH_DisableHook(target_);
        return s == MH_OK || s == MH_ERROR_DISABLED;
    }

    bool detour::clear()
    {
        if (!target_)
            return true;
        if (!disable())
            return false;
        if (MH_RemoveHook(target_) != MH_OK)
            return false;
        target_ = nullptr;
        original_ = nullptr;
        return true;
    }
} // namespace utils::hook
