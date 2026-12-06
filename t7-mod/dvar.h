#pragma once
#include <cstdint>
#include <string>
#include <filesystem>
struct dvar_t;

namespace Dvar
{
    struct SigStatus
    {
        const char *label;
        bool resolved;
        uintptr_t address;
    };

    bool Verified();
    bool TableReady();
    int Count();
    const char *NameAt(int);
    int Diagnostics(SigStatus *, int);
    bool Execute(const char *);
    void Set(const char *, const char *);
    dvar_t *FindVar(const char *);
    const char *ValueToString(const char *);
    float GetFloat(const char *);
    const char *Description(const char *);
    const char *DefaultValue(const char *);
} // namespace Dvar

namespace Mod
{
    int InstanceNumber();
    std::filesystem::path Root();
    void Setup();
    void ExportDvars();
    void QueueLine(const std::string &);
    void DrainLines();
} // namespace Mod
