#pragma once
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace utils::hook
{
    bool initialize();
    bool read(std::uintptr_t address, void *data, std::size_t size) noexcept;
    bool write(std::uintptr_t address, const void *data, std::size_t size);
    bool nop(std::uintptr_t address, std::size_t count);
    bool call(std::uintptr_t address, const void *destination);
    bool jump(std::uintptr_t address, const void *destination);

    template <class T> bool set(std::uintptr_t address, const T &value)
    {
        static_assert(std::is_trivially_copyable_v<T>);
        return write(address, &value, sizeof(value));
    }

    class detour
    {
      public:
        detour() = default;
        detour(const detour &) = delete;
        detour &operator=(const detour &) = delete;
        bool create(std::uintptr_t address, void *replacement, bool enable = true);
        bool enable();
        bool disable();
        bool clear();

        bool valid() const noexcept
        {
            return target_ != nullptr;
        }

        template <class T> T original() const noexcept
        {
            return reinterpret_cast<T>(original_);
        }

      private:
        void *target_{};
        void *original_{};
    };
} // namespace utils::hook
