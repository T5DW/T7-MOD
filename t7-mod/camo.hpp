#pragma once
#include <string>
#include <filesystem>
#include <cstdint>
struct ID3D11Device;
struct ID3D11DeviceContext;

namespace Camo
{
    ID3D11Device* ModelDevice();
    void* ModelImage(std::uintptr_t, const std::filesystem::path&);
    void Install();
    void Initialize(ID3D11Device *, ID3D11DeviceContext *);
    void Frame();
    bool HandleCommand(const std::string &);
} // namespace Camo
