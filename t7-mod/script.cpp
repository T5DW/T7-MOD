#include "script_runtime.hpp"
#include "console.h"
#include "offsets/gsc.hpp"
#include "dvar.h"
#include "patches.hpp"
#include <Windows.h>
#include <MinHook.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <mutex>
#include <map>
#include <sstream>
#include <thread>
#include <vector>

namespace
{
    constexpr uint64_t magic = 0x1a000a0d43534780ull;
    using Link = int(__fastcall *)(int, void *);
    Link original_link{};
    std::atomic<bool> installed = false, busy = false;
    std::mutex retained_mutex;
    std::vector<void *> retained;
    size_t retained_size = 0;

    uint32_t u32(const std::vector<unsigned char> &b, size_t o)
    {
        uint32_t v = 0;
        memcpy(&v, b.data() + o, 4);
        return v;
    }

    std::string normalize(std::string s)
    {
        for (auto &c : s)
        {
            if (c == '\\')
                c = '/';
            else if (c >= 'A' && c <= 'Z')
                c += 32;
        }
        return s;
    }

    bool valid_target(const std::string &s)
    {
        return s.size() > 4 && s.size() < 240 &&
               s.find_first_not_of(
                   "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./") ==
                   std::string::npos &&
               s[0] != '/' && s.find("..") == std::string::npos &&
               (s.substr(s.size() - 4) == ".gsc" || s.substr(s.size() - 4) == ".csc");
    }

    std::vector<unsigned char> read_file(const std::filesystem::path &p)
    {
        std::ifstream f(p, std::ios::binary | std::ios::ate);
        if (!f)
            return {};
        auto n = f.tellg();
        if (n < 72 || n > 8 * 1024 * 1024)
            return {};
        std::vector<unsigned char> b(static_cast<size_t>(n));
        f.seekg(0);
        if (!f.read(reinterpret_cast<char *>(b.data()), b.size()))
            return {};
        return b;
    }

    bool validate(const std::vector<unsigned char> &b, std::string &name)
    {
        if (b.size() < 72)
            return false;
        uint64_t m;
        memcpy(&m, b.data(), 8);
        if (m != magic)
            return false;
        auto no = u32(b, 52), code = u32(b, 20), size = u32(b, 48);
        if (no < 72 || no >= b.size() || code < 72 || code > b.size() || size > b.size() - code)
            return false;
        auto end = std::find(b.begin() + no, b.end(), 0);
        if (end == b.end())
            return false;
        name = std::string(b.begin() + no, end);
        if (!valid_target(name))
            return false;
        const size_t offsets[] = {24, 32, 36, 40, 44, 28, 12, 16};
        const size_t counts[] = {56, 58, 60, 62, 64, 66, 68, 69};
        const size_t strides[] = {8, 20, 12, 4, 4, 8, 4, 8};
        for (int i = 0; i < 8; ++i)
        {
            uint32_t n = b[counts[i]];
            if (i < 6)
            {
                uint16_t t;
                memcpy(&t, b.data() + counts[i], 2);
                n = t;
            }
            auto o = u32(b, offsets[i]);
            if (n && (o < 72 || o > b.size() || n > (b.size() - o) / strides[i]))
                return false;
        }
        return true;
    }

    bool safe_header(void *data, uint64_t &m, uint32_t &crc, uint32_t &name)
    {
        SIZE_T n;
        unsigned char h[72];
        if (!ReadProcessMemory(GetCurrentProcess(), data, h, sizeof(h), &n) || n != sizeof(h))
            return false;
        memcpy(&m, h, 8);
        memcpy(&crc, h + 8, 4);
        memcpy(&name, h + 52, 4);
        return m == magic && name >= 72 && name < 8 * 1024 * 1024;
    }

    std::string original_name(void *data, uint32_t off)
    {
        std::string s;
        for (size_t i = 0; i < 240; ++i)
        {
            char c;
            SIZE_T n;
            if (!ReadProcessMemory(GetCurrentProcess(),
                                   static_cast<unsigned char *>(data) + off + i, &c, 1, &n) ||
                n != 1)
                return {};
            if (!c)
                return s;
            s += c;
        }
        return {};
    }

    int __fastcall link_hook(int instance, void *object)
    {
        uint64_t m;
        uint32_t crc, off;
        if ((instance == 0 || instance == 1) && safe_header(object, m, crc, off))
        {
            auto name = normalize(original_name(object, off));
            if (valid_target(name))
            {
                auto file = Mod::Root() / L"compiled" / std::filesystem::path(name + "c");
                auto bytes = read_file(file);
                std::string compiledName;
                if (!bytes.empty() && validate(bytes, compiledName) &&
                    normalize(compiledName) == name)
                {
                    memcpy(bytes.data() + 8, &crc, 4);
                    void *replacement = nullptr;
                    {
                        std::lock_guard lock(retained_mutex);
                        if (retained_size + bytes.size() <= 64 * 1024 * 1024)
                        {
                            replacement = VirtualAlloc(nullptr, bytes.size(),
                                                       MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
                            if (replacement)
                            {
                                memcpy(replacement, bytes.data(), bytes.size());
                                retained.push_back(replacement);
                                retained_size += bytes.size();
                            }
                        }
                    }
                    if (replacement)
                    {
                        int result = original_link(instance, replacement);
                        Mod::QueueLine("^5GSC replacement linked: ^7" + name + " ^8(result " +
                                       std::to_string(result) + ")");
                        return result;
                    }
                }
            }
        }
        return original_link(instance, object);
    }

    std::filesystem::path local_path(const std::string &input, const wchar_t *folder)
    {
        std::filesystem::path p = std::filesystem::u8path(input);
        if (p.empty() || p.has_root_path() || input.find(':') != std::string::npos)
            return {};
        for (auto &part : p)
            if (part == L"..")
                return {};
        return Mod::Root() / folder / p;
    }

    std::wstring quote(const std::wstring &a)
    {
        std::wstring o = L"\"";
        size_t slashes = 0;
        for (wchar_t c : a)
        {
            if (c == L'\\')
            {
                ++slashes;
                continue;
            }
            if (c == L'\"')
            {
                o.append(slashes * 2 + 1, L'\\');
                o += c;
            }
            else
            {
                o.append(slashes, L'\\');
                o += c;
            }
            slashes = 0;
        }
        o.append(slashes * 2, L'\\');
        o += L'\"';
        return o;
    }

    using Bytes = std::vector<unsigned char>;
    std::mutex statusMutex;
    std::map<std::string, std::string> statuses;
    void status(const std::filesystem::path &source, const std::string &message)
    {
        std::lock_guard lock(statusMutex);
        statuses[source.filename().u8string()] = message;
    }

    Bytes compile_file(const std::filesystem::path &source, const std::string &target,
                       const std::filesystem::path &compiler, const std::filesystem::path &folder,
                       bool standalone = false)
    {
        auto output = folder / std::filesystem::path(target);
        output.replace_extension();
        auto finalOutput = output;
        finalOutput +=
            (target.substr(target.size() - 4) == ".csc" ? L".cscc" : L".gscc");
        output += L"." + std::to_wstring(GetCurrentProcessId()) + L".building";
        std::error_code ec;
        std::filesystem::create_directories(output.parent_path(), ec);
        auto log = folder == Mod::Root() / L"compiled" ? Mod::Root() / L"assets/console/gsc-compile.log"
                                                   : finalOutput.parent_path() / (finalOutput.filename().wstring() + L".log");
        auto result = output;
        result += target.substr(target.size() - 4) == ".csc" ? L".cscc" : L".gscc";
        auto report = [&](std::string message)
        {
            if (standalone) status(source, message);
            Mod::QueueLine("^1GSC " + source.filename().u8string() + ": " + message);
        };
        if (ec) { report("cannot create output folder: " + ec.message()); return {}; }
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE file = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            report("cannot open " + log.u8string() + " (Windows " + std::to_string(GetLastError()) + ")");
            return {};
        }
        auto line = [&](const std::string &message)
        {
            auto text = "[T7MP] " + message + "\r\n";
            DWORD written;
            WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
            FlushFileBuffers(file);
        };
        auto fail = [&](const std::string &message) -> Bytes
        {
            line(message);
            CloseHandle(file);
            report(message);
            return {};
        };
        line("Source: " + source.u8string());
        line("Target: " + target);
        auto sourceBytes = std::filesystem::file_size(source, ec);
        if (ec || !sourceBytes) return fail("source is empty or unreadable");
        std::filesystem::remove(result, ec);
        if (ec) return fail("cannot clear previous output: " + ec.message());
        STARTUPINFOW si{sizeof(si)};
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = file;
        si.hStdError = file;
        HANDLE inputHandle =
            CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        si.hStdInput = inputHandle;
        PROCESS_INFORMATION pi{};
        std::wstring cmd = quote(compiler.wstring()) + L" gscc -g bo3_1a -p pc " +
                           std::wstring(target.substr(target.size() - 4) == ".csc"
                                            ? L"--csc --name-client "
                                            : L"--name ") +
                           quote(std::filesystem::path(target).wstring()) +
                           (standalone ? L" --namespace " + quote(std::filesystem::path(target).stem().wstring()) : L"") + L" -o " +
                           quote(output.wstring()) + L" " + quote(source.wstring());
        if (inputHandle == INVALID_HANDLE_VALUE)
            return fail("cannot open NUL input: Windows " + std::to_string(GetLastError()));
        BOOL launched = CreateProcessW(compiler.c_str(), cmd.data(), nullptr, nullptr, TRUE,
                                       CREATE_NO_WINDOW, nullptr, compiler.parent_path().c_str(), &si, &pi);
        DWORD launchError = launched ? 0 : GetLastError();
        CloseHandle(inputHandle);
        if (!launched) return fail("cannot start acts.exe: Windows " + std::to_string(launchError));
        DWORD waited = WaitForSingleObject(pi.hProcess, 30000);
        if (waited != WAIT_OBJECT_0)
        {
            TerminateProcess(pi.hProcess, 1);
            WaitForSingleObject(pi.hProcess, 5000);
        }
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        if (waited != WAIT_OBJECT_0) return fail(waited == WAIT_TIMEOUT ? "compiler timed out" : "compiler wait failed");
        if (code != 0)
        {
            std::ostringstream error;
            error << "acts.exe exit 0x" << std::hex << std::uppercase << code;
            if (code == 0xc0000135u) error << " (a required DLL is missing)";
            return fail(error.str());
        }
        auto size = std::filesystem::file_size(result, ec);
        if (ec) return fail("compiler exited 0 without creating " + result.filename().u8string());
        auto bytes = read_file(result);
        std::string name;
        if (!validate(bytes, name)) return fail("invalid VM 1A output (" + std::to_string(size) + " bytes)");
        if (normalize(name) != target) return fail("compiled name mismatch: " + name);
        if (!MoveFileExW(result.c_str(), finalOutput.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return fail("cannot publish output: Windows " + std::to_string(GetLastError()));
        line("Compiled " + std::to_string(size) + " bytes.");
        CloseHandle(file);
        return bytes;
    }

    std::string internal_name(const std::filesystem::path &file)
    {
        // Keep the VM name short and ASCII even for long or Unicode Windows filenames.
        uint64_t hash = 14695981039346656037ull;
        for (unsigned char c : normalize(file.filename().u8string()))
            hash = (hash ^ c) * 1099511628211ull;
        std::ostringstream name;
        name << "scripts/t7mp/autorun_" << std::hex << hash << ".gsc";
        return name.str();
    }

    struct LiveScript
    {
        std::string name;
        Bytes bytes;
    };
    struct LinkedObject { void *object; void *active; };
    static_assert(sizeof(LinkedObject) == 16);
    std::vector<LiveScript> live_scripts;
    using RunAutoexec = void(__fastcall *)(int);
    RunAutoexec original_autoexec{};
    std::atomic<bool> autorun_installed{false};

    void prepare_autorun()
    {
        using namespace offsets::aug21;
        const auto base = patches::image_base();
        const auto &count = *reinterpret_cast<const unsigned *>(base + ServerLinkedCount);
        const auto *objects = reinterpret_cast<const LinkedObject *>(base + ServerLinkedObjects);
        if (count > LinkedCapacity)
            return;
        auto linked = [&](const LiveScript &script)
        {
            return std::any_of(objects, objects + count, [&](const LinkedObject &entry)
            {
                return entry.object == script.bytes.data() || entry.active == script.bytes.data();
            });
        };
        live_scripts.erase(std::remove_if(live_scripts.begin(), live_scripts.end(),
            [&](const LiveScript &script) { return !linked(script); }), live_scripts.end());

        const auto root = Mod::Root();
        std::vector<std::filesystem::path> files;
        for (const auto &entry : std::filesystem::directory_iterator(root / L"gsc"))
            if (entry.is_regular_file() && normalize(entry.path().extension().u8string()) == ".gsc")
                files.push_back(entry.path());
        std::sort(files.begin(), files.end());
        for (const auto &file : files)
        {
            auto name = internal_name(file);
            if (std::any_of(live_scripts.begin(), live_scripts.end(),
                [&](const LiveScript &script) { return script.name == name; }))
                continue;
            auto bytes = compile_file(file, name, root / L"tools/acts/acts.exe", root / L"gsc-cache", true);
            if (bytes.empty())
                continue;

            const auto exports = u32(bytes, 32);
            uint16_t numExports;
            memcpy(&numExports, bytes.data() + 58, sizeof(numExports));
            bool hasEntry = false, validExports = true;
            const auto codeStart = u32(bytes, 20), codeSize = u32(bytes, 48);
            for (unsigned i = 0; i < numExports; ++i)
            {
                const auto offset = exports + 20 * i;
                const auto entry = u32(bytes, offset + 4);
                if (entry < codeStart || entry - codeStart >= codeSize)
                    validExports = false;
                if ((bytes[offset + 17] & 2) != 0)
                {
                    hasEntry = true;
                    if (bytes[offset + 16] != 0)
                        validExports = false;
                }
            }
            if (!validExports)
            {
                status(file, "invalid export");
                Mod::QueueLine("^1Skipped " + file.filename().u8string() + ": invalid export or autoexec with parameters.");
                continue;
            }
            if (!hasEntry)
            {
                status(file, "missing autoexec");
                Mod::QueueLine("^3Skipped " + file.filename().u8string() + ": missing autoexec function.");
                continue;
            }
            // Only use stock dependencies already present at server startup. This keeps
            // recursive engine linking within the per-instance 500-entry table.
            bool ready = count < LinkedCapacity;
            for (unsigned i = 0; ready && i < bytes[68]; ++i)
            {
                auto off = u32(bytes, u32(bytes, 12) + 4 * i);
                if (off >= bytes.size()) { ready = false; break; }
                auto end = std::find(bytes.begin() + off, bytes.end(), 0);
                if (end == bytes.end()) { ready = false; break; }
                auto dependency = normalize(std::string(bytes.begin() + off, end));
                if (dependency.size() < 4 || dependency.substr(dependency.size()-4) != ".gsc")
                    dependency += ".gsc";
                ready = std::any_of(objects, objects + count, [&](const LinkedObject &entry)
                {
                    uint64_t m;
                    uint32_t crc, nameOff;
                    return safe_header(entry.object, m, crc, nameOff) &&
                           normalize(original_name(entry.object, nameOff)) == dependency;
                });
            }
            if (!ready)
            {
                status(file, "missing dependency or full table");
                Mod::QueueLine("^1Skipped " + file.filename().u8string() +
                               ": missing linked dependency or full server script table.");
                continue;
            }
            live_scripts.push_back({name, std::move(bytes)});
            auto &image = live_scripts.back().bytes;
            const int result = original_link(0, image.data());
            if (result < 0)
            {
                // The linker can retain an object even on error. Keep its bytes alive
                // and exclude its exports from the imminent engine autoexec walk.
                for (unsigned i = 0; i < numExports; ++i)
                    image[exports + 20 * i + 17] &= ~2u;
                status(file, "link failed (" + std::to_string(result) + ")");
                Mod::QueueLine("^1Standalone link failed: " + file.filename().u8string() +
                               " (" + std::to_string(result) + ")");
            }
            else
            {
                status(file, "linked for server autoexec");
                Mod::QueueLine("^2Linked for server autoexec: ^7" + file.filename().u8string());
            }
        }
    }

    void __fastcall autoexec_hook(int instance)
    {
        if (instance == 0)
        {
            try { prepare_autorun(); }
            catch (const std::exception &e) { Mod::QueueLine(std::string("^1GSC autorun: ") + e.what()); }
        }
        original_autoexec(instance);
    }
} // namespace

namespace ScriptRuntime
{
    void Install()
    {
        if (installed || !Dvar::Verified() || !patches::verify(patches::signatures::Scr_LinkObject))
            return;
        auto address = reinterpret_cast<void *>(patches::Scr_LinkObject);
        if (MH_CreateHook(address, reinterpret_cast<void *>(link_hook),
                          reinterpret_cast<void **>(&original_link)) == MH_OK &&
            MH_EnableHook(address) == MH_OK)
            installed = true;
        using namespace offsets::aug21;
        auto run = patches::image_base() + Scr_RunAutoexec;
        if (installed && patches::verify({run, AutoexecEntry, sizeof(AutoexecEntry)}) &&
            MH_CreateHook(reinterpret_cast<void *>(run), reinterpret_cast<void *>(autoexec_hook),
                          reinterpret_cast<void **>(&original_autoexec)) == MH_OK &&
            MH_EnableHook(reinterpret_cast<void *>(run)) == MH_OK)
            autorun_installed = true;
    }

    bool Installed()
    {
        return installed.load();
    }

    void List()
    {
        Console::Printf("^7VM 1A script-link hook: %s",
                        Installed() ? "^2installed at RVA 0x160430"
                                    : "^1not installed / signature mismatch");
        Console::Print("^8Compiled replacements are used when the engine next links the matching "
                       "script. They do not replace an already-running thread.");
        Console::Printf("^7Standalone gsc/ autorun: %s", autorun_installed ? "^2installed" : "^1unavailable");
        std::error_code scanError;
        size_t sources = 0;
        for (const auto &entry : std::filesystem::directory_iterator(Mod::Root() / L"gsc", scanError))
        {
            if (!entry.is_regular_file(scanError) || normalize(entry.path().extension().u8string()) != ".gsc") continue;
            auto filename = entry.path().filename().u8string();
            std::lock_guard lock(statusMutex);
            auto found = statuses.find(filename);
            Console::Print("^5" + filename + "^7: " + (found == statuses.end() ? "waiting for server map startup" : found->second));
            ++sources;
        }
        Console::Printf("^7%zu standalone GSC source file(s).", sources);
        size_t count = 0;
        std::error_code ec;
        for (auto &e : std::filesystem::recursive_directory_iterator(Mod::Root() / L"compiled", ec))
        {
            if (e.is_regular_file() &&
                (e.path().extension() == L".gscc" || e.path().extension() == L".cscc"))
            {
                Console::Print("^5" + std::filesystem::relative(e.path(), Mod::Root() / L"compiled")
                                          .generic_string());
                ++count;
            }
        }
        Console::Printf("^7%zu compiled replacement file(s).", count);
    }

    void Load(const std::string &args)
    {
        std::istringstream s(args);
        std::string input, target;
        s >> std::quoted(input) >> std::quoted(target);
        auto file = local_path(input, L"compiled");
        if (input.empty() || file.empty())
        {
            Console::Print(
                "^1Usage: gsc_load <file.gscc relative to compiled/> [existing/script.gsc]");
            return;
        }
        auto b = read_file(file);
        std::string embedded;
        if (!validate(b, embedded))
        {
            Console::Print("^1Not a valid VM 1A compiled script; expected magic 80 47 53 43 0D 0A "
                           "00 1A and valid header tables.");
            return;
        }
        if (target.empty())
            target = embedded;
        target = normalize(target);
        if (!valid_target(target))
        {
            Console::Print("^1Invalid target script name.");
            return;
        }
        if (normalize(embedded) != target)
        {
            uint32_t off = static_cast<uint32_t>(b.size());
            b.insert(b.end(), target.begin(), target.end());
            b.push_back(0);
            memcpy(b.data() + 52, &off, 4);
        }
        auto dest = Mod::Root() / L"compiled" / std::filesystem::path(target + "c");
        std::error_code ec;
        std::filesystem::create_directories(dest.parent_path(), ec);
        std::ofstream out(dest, std::ios::binary);
        out.write(reinterpret_cast<const char *>(b.data()), b.size());
        Console::Print(out ? "^2Staged ^7" + target +
                                 "^8. Load/restart the map so the engine links it."
                           : "^1Could not write staged script.");
        if (!Installed())
            Console::Print("^1The linker hook is not installed; run diag and gsc_list.");
    }

    void Compile(const std::string &args)
    {
        std::istringstream s(args);
        std::string input, target;
        s >> std::quoted(input) >> std::quoted(target);
        auto source = local_path(input, L"gsc");
        std::error_code ec;
        if (!source.empty() && !std::filesystem::exists(source, ec) && !ec)
            source = local_path(input, L"source");
        target = normalize(target);
        if (input.empty() || source.empty() || !valid_target(target) ||
            !std::filesystem::is_regular_file(source, ec))
        {
            Console::Print(
                "^1Usage: gsc_compile <source.gsc relative to gsc/> <existing/script.gsc>");
            return;
        }
        auto compiler = Mod::Root() / L"tools/acts/acts.exe";
        if (!std::filesystem::exists(compiler))
        {
            Console::Print("^1Missing tools/acts/acts.exe. Copy the included .t7mp-mod folder "
                           "beside the game executable.");
            return;
        }
        if (busy.exchange(true))
        {
            Console::Print("^1A compilation is already running.");
            return;
        }
        Console::Print("^8Compiling for bo3_1a / PC in the background...");
        std::thread(
            [source, target, compiler]
            {
                try
                {
                    if (!compile_file(source, target, compiler, Mod::Root() / L"compiled").empty())
                        Mod::QueueLine("^2Compiled replacement: ^7" + target + " (reload the map).");
                }
                catch (const std::exception &e)
                {
                    Mod::QueueLine(std::string("^1Compilation error: ") + e.what());
                }
                busy = false;
            })
            .detach();
    }
} // namespace ScriptRuntime
