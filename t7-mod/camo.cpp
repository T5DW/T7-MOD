#include "camo.hpp"
#include "camo_config.hpp"
#include "build_profiles.hpp"
#include "dvar.h"
#include "lua_runtime.hpp"
#include "patches.hpp"
#include "utils/hook.hpp"
#include <Windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <array>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace
{
    namespace fs = std::filesystem;

    struct Pixels
    {
        UINT w = 0, h = 0;
        std::vector<unsigned char> rgba;
    };

    struct Entry
    {
        int slot = 0;
        CamoConfig::Config cfg;
        fs::path directory;
        Pixels icon;
    };

    struct Catalog
    {
        std::vector<Entry> entries;
    };

    struct Decoded
    {
        int slot = 0;
        std::uint64_t generation = 0;
        Pixels pixels;
        CamoConfig::Config cfg;
    };

    std::mutex stateMutex;
    std::shared_ptr<Catalog> catalog;
    std::shared_ptr<Catalog> pendingCatalog;
    std::shared_ptr<Decoded> pendingBase;

    struct DecodeRequest
    {
        Entry entry;
        std::uint64_t version;
    };

    std::unique_ptr<DecodeRequest> decodeRequest;
    bool decoding = false;
    std::atomic<bool> scanning{false}, requestedCatalog{true};
    std::atomic<int> selected{0};
    std::atomic<int> desiredSlot{0};
    std::atomic<std::uint64_t> generation{0}, replacements{0};
    std::atomic<size_t> boundImages{0};
    std::atomic<bool> engineReady{false};
    std::atomic<bool> gpuReady{false};
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11ShaderResourceView> baseView, animatedView;
    ComPtr<ID3D11Texture2D> animatedTexture;
    ComPtr<ID3D11UnorderedAccessView> animatedUav;
    ComPtr<ID3D11ComputeShader> scrollShader;
    ComPtr<ID3D11Buffer> scrollConstants;
    ComPtr<ID3D11SamplerState> wrapSampler;
    UINT width = 0, height = 0;
    int renderedSlot = 0;
    CamoConfig::Config activeConfig;
    std::chrono::steady_clock::time_point animationStart;
    std::atomic<std::uintptr_t> srvVtable{0}, textureVtable{0};

    struct Output
    {
        ComPtr<ID3D11ShaderResourceView> view;
        int slot = 0;
        std::uint64_t generation = 0;
    };

    std::shared_ptr<Output> publishedOutput;
    std::mutex iconMutex;
    utils::hook::detour resourceHook, imageHook;
    using Bind = void(STDMETHODCALLTYPE *)(ID3D11DeviceContext *, UINT, UINT,
                                           ID3D11ShaderResourceView *const *);
    using Register = void *(__fastcall *)(const char *, int, bool, int);

    struct Targets
    {
        std::unordered_set<ID3D11ShaderResourceView *> views;
        std::vector<ComPtr<ID3D11ShaderResourceView>> keep;
    };

    std::shared_ptr<Targets> targets = std::make_shared<Targets>();

    struct ImagePath
    {
        size_t outer = 0, inner = 0;
        bool indirect = false;
    };

    struct Icon
    {
        // Addresses handed to LUI remain stable for the process lifetime.
        alignas(16) std::array<unsigned char, 0x108> image{};
        alignas(16) std::array<unsigned char, 0x80> texture{};
        std::string name;
        ComPtr<ID3D11Texture2D> gpu;
        ComPtr<ID3D11ShaderResourceView> view;
        bool registered = false;
    };

    std::array<Icon, 100> icons;
    std::atomic<size_t> iconCount{0};

    void log(const std::string &s)
    {
        Mod::QueueLine("[CAMO] " + s);
    }

    template <class T> bool read(std::uintptr_t at, T &out)
    {
        return utils::hook::read(at, &out, sizeof(out));
    }

    std::string assetName(std::uintptr_t pointer)
    {
        std::array<char, 192> bytes{};
        if (pointer && utils::hook::read(pointer, bytes.data(), bytes.size()))
        {
            std::string result;
            for (unsigned char ch : bytes)
            {
                if (!ch)
                    return result;
                if (ch < 32 || ch > 126)
                    return {};
                result += static_cast<char>(ch);
            }
            return {};
        }
        std::string result;
        for (size_t offset = 0; offset < 192; ++offset)
        {
            char ch = 0;
            if (!read(pointer + offset, ch))
                return {};
            if (!ch)
                return result;
            if (ch < 32 || static_cast<unsigned char>(ch) > 126)
                return {};
            result += ch;
        }
        return {};
    }

    std::string quote(const std::string &value)
    {
        std::string out = "\"";
        for (unsigned char ch : value)
        {
            // Decimal escapes prevent Lua/code injection, including newlines and quotes.
            char escaped[5];
            sprintf_s(escaped, "\\%03u", unsigned(ch));
            out += escaped;
        }
        return out + "\"";
    }

    Pixels png(IWICImagingFactory *factory, const fs::path &path, bool thumbnail)
    {
        std::error_code ec;
        auto size = fs::file_size(path, ec);
        if (ec || !size || size > 64 * 1024 * 1024)
            throw std::runtime_error("missing/oversized PNG: " + path.filename().string());
        ComPtr<IWICBitmapDecoder> decoder;
        if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                      WICDecodeMetadataCacheOnDemand, &decoder)))
            throw std::runtime_error("cannot decode " + path.filename().string());
        GUID format{};
        if (FAILED(decoder->GetContainerFormat(&format)) || format != GUID_ContainerFormatPng)
            throw std::runtime_error("file must actually contain PNG data");
        ComPtr<IWICBitmapFrameDecode> frame;
        Pixels p;
        if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&p.w, &p.h)) || !p.w ||
            !p.h || p.w > 4096 || p.h > 4096)
            throw std::runtime_error("PNG dimensions must be 1 through 4096");
        ComPtr<IWICBitmapSource> source = frame;
        ComPtr<IWICBitmapScaler> scaler;
        if (thumbnail)
        {
            p.w = p.h = 256;
            if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
                FAILED(scaler->Initialize(frame.Get(), p.w, p.h, WICBitmapInterpolationModeFant)))
                throw std::runtime_error("cannot resize icon.png");
            source = scaler;
        }
        ComPtr<IWICFormatConverter> converter;
        p.rgba.resize(size_t(p.w) * p.h * 4);
        if (FAILED(factory->CreateFormatConverter(&converter)) ||
            FAILED(converter->Initialize(source.Get(), GUID_WICPixelFormat32bppRGBA,
                                         WICBitmapDitherTypeNone, nullptr, 0,
                                         WICBitmapPaletteTypeCustom)) ||
            FAILED(converter->CopyPixels(nullptr, p.w * 4, static_cast<UINT>(p.rgba.size()),
                                         p.rgba.data())))
            throw std::runtime_error("cannot convert PNG to RGBA");
        return p;
    }

    template <class Work> void wicWork(Work work)
    {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (FAILED(hr))
        {
            log("WIC thread initialization failed");
            return;
        }
        try
        {
            ComPtr<IWICImagingFactory> factory;
            if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                        IID_PPV_ARGS(&factory))))
                throw std::runtime_error("WIC factory unavailable");
            work(factory.Get());
        }
        catch (const std::exception &e)
        {
            log(e.what());
        }
        CoUninitialize();
    }

    void scan()
    {
        if (scanning.exchange(true))
            return;
        std::thread(
            []
            {
                wicWork(
                    [](IWICImagingFactory *factory)
                    {
                        auto result = std::make_shared<Catalog>();
                        const auto root = Mod::Root() / L"camos";
                        fs::create_directories(root);
                        for (int slot = 1; slot <= 100; ++slot)
                        {
                            auto folder = root / ("customcamo" + std::to_string(slot));
                            if (!fs::is_directory(folder))
                                continue;
                            try
                            {
                                auto path = folder / "camo.json";
                                if (fs::file_size(path) > 8192)
                                    throw std::runtime_error("camo.json exceeds 8KB");
                                std::ifstream in(path, std::ios::binary);
                                std::string text((std::istreambuf_iterator<char>(in)), {});
                                auto cfg = CamoConfig::Parser(text).parse();
                                if (!MultiByteToWideChar(
                                        CP_UTF8, MB_ERR_INVALID_CHARS, cfg.name.data(),
                                        static_cast<int>(cfg.name.size()), nullptr, 0))
                                    throw std::runtime_error("name is not valid UTF-8");
                                // Validate both inputs before advertising a selectable slot.
                                png(factory, folder / "base.png", false);
                                auto icon = png(factory, folder / "icon.png", true);
                                result->entries.push_back({slot, cfg, folder, std::move(icon)});
                            }
                            catch (const std::exception &e)
                            {
                                log("customcamo" + std::to_string(slot) + " skipped: " + e.what());
                            }
                        }
                        {
                            std::lock_guard lock(stateMutex);
                            pendingCatalog = result;
                        }
                        log("Found " + std::to_string(result->entries.size()) +
                            " valid custom camo folders.");
                    });
                scanning = false;
            })
            .detach();
    }

    void choose(int slot)
    {
        std::uint64_t version;
        {
            std::lock_guard lock(stateMutex);
            version = ++generation;
            selected = 0; // Stop drawing the old camo while the new file is decoded.
        }
        if (!slot)
        {
            desiredSlot = 0;
            std::error_code ec;
            fs::remove(Mod::Root() / L"assets/player/camo.txt", ec);
            log("Custom camo disabled.");
            return;
        }
        Entry entry;
        {
            std::lock_guard lock(stateMutex);
            if (!catalog)
            {
                log("Catalog not ready; use camo_reload first.");
                return;
            }
            auto it = std::find_if(catalog->entries.begin(), catalog->entries.end(),
                                   [slot](const Entry &e) { return e.slot == slot; });
            if (it == catalog->entries.end())
            {
                log("No valid folder for slot " + std::to_string(slot));
                return;
            }
            entry = *it;
        }
        desiredSlot = slot;
        {
            std::lock_guard lock(stateMutex);
            decodeRequest =
                std::make_unique<DecodeRequest>(DecodeRequest{std::move(entry), version});
            if (decoding)
                return;
            decoding = true;
        }
        std::thread(
            []
            {
                for (;;)
                {
                    std::unique_ptr<DecodeRequest> request;
                    {
                        std::lock_guard lock(stateMutex);
                        request.swap(decodeRequest);
                        if (!request)
                        {
                            decoding = false;
                            return;
                        }
                    }
                    if (request->version != generation)
                        continue;
                    wicWork(
                        [&](IWICImagingFactory *factory)
                        {
                            auto value = std::make_shared<Decoded>();
                            value->slot = request->entry.slot;
                            value->generation = request->version;
                            value->cfg = request->entry.cfg;
                            value->pixels =
                                png(factory, request->entry.directory / "base.png", false);
                            std::lock_guard lock(stateMutex);
                            if (generation == request->version)
                                pendingBase = std::move(value);
                        });
                }
            })
            .detach();
    }

    bool texture(const Pixels &p, bool writable, ComPtr<ID3D11Texture2D> &tex,
                 ComPtr<ID3D11ShaderResourceView> &view)
    {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = p.w;
        d.Height = p.h;
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | (writable ? D3D11_BIND_UNORDERED_ACCESS : 0);
        D3D11_SUBRESOURCE_DATA init{p.rgba.data(), p.w * 4, 0};
        return SUCCEEDED(device->CreateTexture2D(&d, p.rgba.empty() ? nullptr : &init, &tex)) &&
               SUCCEEDED(device->CreateShaderResourceView(tex.Get(), nullptr, &view));
    }

    bool scrollProgram()
    {
        static const char source[] = R"(
Texture2D<float4> source : register(t0);
SamplerState repeatSampler : register(s0);
RWTexture2D<float4> destination : register(u0);
cbuffer Scroll : register(b0) { float2 offset; uint2 size; };
[numthreads(8,8,1)] void main(uint3 id : SV_DispatchThreadID) {
 if (id.x >= size.x || id.y >= size.y) return;
 float2 uv = (float2(id.xy) + 0.5) / float2(size) + offset;
 float4 color = source.SampleLevel(repeatSampler, uv, 0);
 destination[id.xy] = float4(color.rgb, 1.0);
})";
        ComPtr<ID3DBlob> code, error;
        if (FAILED(D3DCompile(source, sizeof(source) - 1, "T7MP scroll", nullptr, nullptr, "main",
                              "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &error)) ||
            FAILED(device->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(),
                                               nullptr, &scrollShader)))
            return false;
        D3D11_BUFFER_DESC b{};
        b.ByteWidth = 16;
        b.Usage = D3D11_USAGE_DEFAULT;
        b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        D3D11_SAMPLER_DESC s{};
        s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
        s.MaxLOD = D3D11_FLOAT32_MAX;
        return SUCCEEDED(device->CreateBuffer(&b, nullptr, &scrollConstants)) &&
               SUCCEEDED(device->CreateSamplerState(&s, &wrapSampler));
    }

    void animate(bool force = false)
    {
        if (!animatedUav || !scrollShader || (!selected && !force))
            return;
        // Save every CS binding touched, including class instances and UAV counter state.
        ComPtr<ID3D11ComputeShader> oldShader;
        ID3D11ClassInstance *instances[256]{};
        UINT count = 256;
        ComPtr<ID3D11ShaderResourceView> oldSource;
        ComPtr<ID3D11SamplerState> oldSampler;
        ComPtr<ID3D11Buffer> oldBuffer;
        ComPtr<ID3D11UnorderedAccessView> oldOutput;
        context->CSGetShader(&oldShader, instances, &count);
        context->CSGetShaderResources(0, 1, &oldSource);
        context->CSGetSamplers(0, 1, &oldSampler);
        context->CSGetConstantBuffers(0, 1, &oldBuffer);
        context->CSGetUnorderedAccessViews(0, 1, &oldOutput);
        ID3D11ShaderResourceView *ps[128]{};
        context->PSGetShaderResources(0, 128, ps);
        auto bind = resourceHook.original<Bind>();
        ID3D11ShaderResourceView *nilView = nullptr;
        for (UINT i = 0; i < 128; ++i)
            if (ps[i] == animatedView.Get())
                bind(context.Get(), i, 1, &nilView);
        double seconds =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - animationStart)
                .count();

        struct
        {
            float x, y;
            UINT w, h;
        } data{float(std::fmod(seconds * .05 * activeConfig.x, 1.0)),
               float(std::fmod(seconds * .05 * activeConfig.y, 1.0)), width, height};

        context->UpdateSubresource(scrollConstants.Get(), 0, nullptr, &data, 0, 0);
        context->CSSetShader(scrollShader.Get(), nullptr, 0);
        auto srv = baseView.Get();
        context->CSSetShaderResources(0, 1, &srv);
        auto sampler = wrapSampler.Get();
        context->CSSetSamplers(0, 1, &sampler);
        auto cb = scrollConstants.Get();
        context->CSSetConstantBuffers(0, 1, &cb);
        auto uav = animatedUav.Get();
        context->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
        context->Dispatch((width + 7) / 8, (height + 7) / 8, 1);
        ID3D11UnorderedAccessView *nilUav = nullptr;
        context->CSSetUnorderedAccessViews(0, 1, &nilUav, nullptr);
        uav = oldOutput.Get();
        UINT preserve = UINT(-1);
        context->CSSetUnorderedAccessViews(0, 1, &uav, &preserve);
        srv = oldSource.Get();
        context->CSSetShaderResources(0, 1, &srv);
        sampler = oldSampler.Get();
        context->CSSetSamplers(0, 1, &sampler);
        cb = oldBuffer.Get();
        context->CSSetConstantBuffers(0, 1, &cb);
        context->CSSetShader(oldShader.Get(), instances, count);
        for (UINT i = 0; i < count; ++i)
            if (instances[i])
                instances[i]->Release();
        bind(context.Get(), 0, 128, ps);
        for (auto *view : ps)
            if (view)
                view->Release();
    }

    void STDMETHODCALLTYPE bindHook(ID3D11DeviceContext *ctx, UINT start, UINT count,
                                    ID3D11ShaderResourceView *const *views)
    {
        auto original = resourceHook.original<Bind>();
        auto output = std::atomic_load(&publishedOutput);
        if (!selected || !views || count > 128 || !output || output->generation != generation ||
            output->slot != selected)
        {
            original(ctx, start, count, views);
            return;
        }
        auto snapshot = std::atomic_load(&targets);
        std::array<ID3D11ShaderResourceView *, 128> substituted{};
        bool changed = false;
        for (UINT i = 0; i < count; ++i)
        {
            substituted[i] = views[i];
            if (views[i] && snapshot->views.count(views[i]))
            {
                substituted[i] = output->view.Get();
                changed = true;
                ++replacements;
            }
        }
        original(ctx, start, count, changed ? substituted.data() : views);
    }

    // Inspect pointers with ReadProcessMemory first; never call a guessed COM object.
    // Compare the actual D3D11 SRV vtable from this device before retaining an SRV.
    using ViewPaths = std::vector<std::pair<ImagePath, ID3D11ShaderResourceView *>>;

    bool findView(std::uintptr_t image, ImagePath &path, ID3D11ShaderResourceView *&view,
                  ViewPaths *all = nullptr)
    {
        std::array<std::uintptr_t, 0xf8 / 8> head{};
        if (!utils::hook::read(image, head.data(), sizeof(head)))
            return false;
        for (size_t i = 0; i < head.size(); ++i)
        {
            auto pointer = head[i];
            std::uintptr_t vt = 0;
            if (!pointer || !read(pointer, vt))
                continue;
            if (vt == srvVtable)
            {
                path = {i * 8, 0, false};
                view = reinterpret_cast<ID3D11ShaderResourceView *>(pointer);
                if (!all)
                    return true;
                all->emplace_back(path, view);
                continue;
            }
            if (vt == textureVtable)
                continue;
            std::array<std::uintptr_t, 8> nested{};
            if (!utils::hook::read(pointer, nested.data(), sizeof(nested)))
                continue;
            for (size_t j = 0; j < nested.size(); ++j)
                if (nested[j] && read(nested[j], vt) && vt == srvVtable)
                {
                    path = {i * 8, j * 8, true};
                    view = reinterpret_cast<ID3D11ShaderResourceView *>(nested[j]);
                    if (!all)
                        return true;
                    all->emplace_back(path, view);
                }
        }
        return all && !all->empty();
    }

    void *__fastcall registerHook(const char *name, int category, bool required, int track)
    {
        auto original = imageHook.original<Register>();
        auto text = assetName(reinterpret_cast<std::uintptr_t>(name));
        if (text=="t7mp_preview_msmc" || text=="t7mp_preview_famas") {
            auto white=original("white",category,required,track);
            if (white) {
                auto model=text=="t7mp_preview_msmc"?"msmc":"famas";
                if (auto image=Camo::ModelImage(reinterpret_cast<std::uintptr_t>(white),
                        Mod::Root()/"assets/models"/model/"preview.rgba")) return image;
            }
            return original("menu_cac_none",category,required,track);
        }
        if (text.rfind("t7mp_camo_icon_", 0) != 0)
            return original(name, category, required, track);
        int slot = 0;
        char trailing = 0;
        if (sscanf_s(text.c_str(), "t7mp_camo_icon_%d%c", &slot, &trailing, 1) != 1 || slot < 1 ||
            slot > 100)
            return original("menu_cac_none", category, required, track);
        auto &icon = icons[slot - 1];
        std::lock_guard iconLock(iconMutex);
        if (icon.registered)
            return icon.image.data();
        // Registration occurs on the native UI thread after GPU icon upload.
        auto white = reinterpret_cast<std::uintptr_t>(original("white", category, required, track));
        std::uintptr_t whiteName = 0;
        ImagePath path;
        ID3D11ShaderResourceView *whiteView = nullptr;
        if (!icon.view || !white || !read(white + 0xf8, whiteName) ||
            assetName(whiteName) != "white" || !findView(white, path, whiteView) ||
            !utils::hook::read(white, icon.image.data(), icon.image.size()))
            return original("menu_cac_none", category, required, track);
        std::uintptr_t container = white;
        unsigned char *destination = icon.image.data();
        size_t offset = path.outer;
        if (path.indirect)
        {
            if (!read(white + path.outer, container) ||
                !utils::hook::read(container, icon.texture.data(), icon.texture.size()))
                return original("menu_cac_none", category, required, track);
            auto owned = reinterpret_cast<std::uintptr_t>(icon.texture.data());
            std::memcpy(icon.image.data() + path.outer, &owned, 8);
            destination = icon.texture.data();
            offset = path.inner;
        }
        auto replacement = icon.view.Get();
        std::memcpy(destination + offset, &replacement, 8);
        // Replace a texture object only when its COM vtable also matches the device.
        const size_t bytes = path.indirect ? icon.texture.size() : size_t(0xf8);
        for (size_t i = 0; i < bytes; i += 8)
        {
            std::uintptr_t pointer = 0, vt = 0;
            std::memcpy(&pointer, destination + i, 8);
            if (pointer && read(pointer, vt) && vt == textureVtable)
            {
                auto gpu = icon.gpu.Get();
                std::memcpy(destination + i, &gpu, 8);
            }
        }
        icon.name = text;
        const char *ownedName = icon.name.c_str();
        std::memcpy(icon.image.data() + 0xf8, &ownedName, 8);
        icon.registered = true;
        ++iconCount;
        return icon.image.data();
    }

    struct AssetScan
    {
        std::unordered_set<std::uintptr_t> images;
        std::unordered_set<std::uintptr_t> candidateImages, protectedImages;
        std::vector<ImagePath> paths;
        std::shared_ptr<Targets> result = std::make_shared<Targets>();
        std::vector<std::string> names;
    };

    void __fastcall collectImage(void *asset, void *user)
    {
        auto &scan = *static_cast<AssetScan *>(user);
        scan.images.insert(reinterpret_cast<std::uintptr_t>(asset));
    }

    bool weaponMaterial(const std::string &name)
    {
        if (name.find("mtl_wpn_") == std::string::npos &&
            name.find("mtl_weapon_") == std::string::npos)
            return false;
        for (auto excluded : {"reticle", "glass", "lens", "scope_overlay", "paint_left",
                              "paint_right", "paint_top", "hud", "fx_"})
            if (name.find(excluded) != std::string::npos)
                return false;
        return true;
    }

    void __fastcall collectMaterial(void *asset, void *user)
    {
        auto &scan = *static_cast<AssetScan *>(user);
        auto at = reinterpret_cast<std::uintptr_t>(asset);
        std::uintptr_t namePtr = 0;
        if (!read(at, namePtr))
            return;
        auto name = assetName(namePtr);
        const bool weapon = weaponMaterial(name);
        // Verified in Aug21 material helpers 0x3A4060/0x3A4080 (Aug26 -0x10):
        // imageTable +0x280, textureCount byte +0x270, entries stride 0x20.
        // Never walk past the material's declared table or substitute normal maps.
        std::uintptr_t table = 0;
        unsigned char count = 0;
        if (!read(at + 0x280, table) || !read(at + 0x270, count) || !table || count > 64)
            return;
        for (size_t i = 0; i < count; ++i)
        {
            struct
            {
                std::uintptr_t image;
                std::uint32_t semantic;
            } entry{};

            if (!utils::hook::read(table + i * 0x20, &entry, sizeof(entry)) ||
                !scan.images.count(entry.image))
                continue;
            if (!weapon || (entry.semantic != 0xa0ab1041 && entry.semantic != 0x264f0732))
            {
                scan.protectedImages.insert(entry.image);
                continue;
            }
            scan.candidateImages.insert(entry.image);
            ImagePath path;
            ID3D11ShaderResourceView *view = nullptr;
            ViewPaths found;
            findView(entry.image, path, view, &found);
            for (const auto &binding : found)
            {
                if (scan.result->views.insert(binding.second).second)
                {
                    scan.result->keep.emplace_back(binding.second);
                    auto p = binding.first;
                    if (std::none_of(scan.paths.begin(), scan.paths.end(),
                                     [p](const ImagePath &q)
                                     {
                                         return p.outer == q.outer && p.inner == q.inner &&
                                                p.indirect == q.indirect;
                                     }))
                        scan.paths.push_back(p);
                    scan.names.push_back(name);
                }
            }
        }
    }

    void bindAssets()
    {
        if (!gpuReady || !srvVtable || !patches::verify(patches::signatures::DB_EnumXAssets))
            return;
        AssetScan scan;
        using Enum = void(__fastcall *)(int, void(__fastcall *)(void *, void *), void *, bool);
        auto enumerate = patches::as<Enum>(patches::DB_EnumXAssets);
        // Both beta dumps: DB type table is xanim=0, xmodel=1, xmodelmesh=2,
        // material=3, computeshaderset=4, techset=5, image=6.
        enumerate(6, collectImage, &scan, false);
        enumerate(3, collectMaterial, &scan, false);
        // A streamed fallback (often white/gray) can be shared by unrelated assets.
        // Exclude every candidate SRV also reachable through a non-weapon image or
        // material. This prevents a weapon fallback from recoloring the world/UI.
        for (auto image : scan.images)
        {
            if (scan.candidateImages.count(image) && !scan.protectedImages.count(image))
                continue;
            for (const auto &path : scan.paths)
            {
                std::uintptr_t pointer = 0;
                if (!read(image + path.outer, pointer))
                    continue;
                if (path.indirect && !read(pointer + path.inner, pointer))
                    continue;
                scan.result->views.erase(reinterpret_cast<ID3D11ShaderResourceView *>(pointer));
            }
        }
        boundImages = scan.result->views.size();
        std::atomic_store(&targets, scan.result);
        static size_t previous = size_t(-1);
        if (previous != boundImages)
        {
            previous = boundImages;
            log("Weapon diffuse SRVs bound: " + std::to_string(previous) +
                (previous ? "" : " (waiting for weapon assets / supported texture layout)"));
        }
    }

    void publish()
    {
        std::shared_ptr<Catalog> snapshot;
        {
            std::lock_guard lock(stateMutex);
            snapshot = catalog;
        }
        if (!snapshot)
            return;
        std::ostringstream lua;
        lua << "if CoD and CoD.T7MPMod then local m=CoD.T7MPMod; m.customCamos={";
        for (const auto &e : snapshot->entries)
            lua << "{slot=" << e.slot << ",name=" << quote(e.cfg.name) << ",icon=\"t7mp_camo_icon_"
                << e.slot << "\"},";
        lua << "}; m.customCamoRevision=(m.customCamoRevision or 0)+1; if m.refreshCamos then "
               "m.refreshCamos() end end";
        LuaRuntime::ExecuteSource(lua.str(), "camo_catalog");
    }
} // namespace

namespace Camo
{
    void Install()
    {
        if (!BuildProfiles::Verified())
            return;
        static const unsigned char signature[] = {
            0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83,
            0xec, 0x20, 0x41, 0x8b, 0xf9, 0x41, 0x0f, 0xb6, 0xf0, 0x48, 0x8b, 0xd9};
        static const unsigned char tableCode[] = {0x48, 0x8b, 0x81, 0x80, 0x02, 0,    0,
                                                  0x4c, 0x63, 0xc2, 0x49, 0xc1, 0xe0, 0x05,
                                                  0x49, 0x8b, 0x04, 0,    0xc3};
        static const unsigned char countCode[] = {0x0f, 0xb6, 0x81, 0x70, 0x02, 0, 0, 0xc3};
        auto address = BuildProfiles::Address(0x3a4230);
        if (address && patches::verify({address, signature, sizeof(signature)}) &&
            patches::verify({BuildProfiles::Address(0x3a4060), tableCode, sizeof(tableCode)}) &&
            patches::verify({BuildProfiles::Address(0x3a4080), countCode, sizeof(countCode)}))
            engineReady = imageHook.create(address, reinterpret_cast<void *>(registerHook));
        log(engineReady ? "Native image registration hook ready."
                        : "Image registration signature mismatch; custom camos disabled.");
        scan();
    }


    ID3D11Device* ModelDevice() { return gpuReady.load() ? device.Get() : nullptr; }

    void* ModelImage(std::uintptr_t original, const fs::path& file)
    {
        if (!gpuReady) return nullptr;
        // Lifetime follows the imported model. Reusing one cloned image per source
        // image keeps the address stable when a weapon is registered again.
        static std::unordered_map<std::string,std::unique_ptr<Icon>> modelImages;
        std::lock_guard lock(iconMutex);
        auto key=std::to_string(original)+file.u8string();
        auto found=modelImages.find(key);
        if(found!=modelImages.end())return found->second->image.data();
        std::ifstream input(file,std::ios::binary);
        Pixels pixels;
        if(!input.read(reinterpret_cast<char*>(&pixels.w),4) ||
           !input.read(reinterpret_cast<char*>(&pixels.h),4) || !pixels.w || !pixels.h ||
           pixels.w>4096 || pixels.h>4096) return nullptr;
        pixels.rgba.resize(size_t(pixels.w)*pixels.h*4);
        if(!input.read(reinterpret_cast<char*>(pixels.rgba.data()),pixels.rgba.size()))return nullptr;
        auto owned=std::make_unique<Icon>();
        if(!texture(pixels,false,owned->gpu,owned->view))return nullptr;
        ImagePath path;
        ID3D11ShaderResourceView* prior=nullptr;
        if(!findView(original,path,prior) ||
           !utils::hook::read(original,owned->image.data(),owned->image.size()))return nullptr;
        unsigned char* destination=owned->image.data();
        size_t length=owned->image.size();
        if(path.indirect) {
            std::uintptr_t container{};
            if(!read(original+path.outer,container) ||
               !utils::hook::read(container,owned->texture.data(),owned->texture.size()))return nullptr;
            auto pointer=owned->texture.data();
            std::memcpy(destination+path.outer,&pointer,8);
            destination=owned->texture.data(); length=owned->texture.size();
        }
        auto srv=owned->view.Get();
        std::memcpy(destination+(path.indirect?path.inner:path.outer),&srv,8);
        for(size_t n=0;n<length;n+=8) {
            std::uintptr_t value{},vtable{};
            std::memcpy(&value,destination+n,8);
            if(value && read(value,vtable) && vtable==textureVtable) {
                auto gpu=owned->gpu.Get();std::memcpy(destination+n,&gpu,8);
            }
        }
        // This image owns a resident D3D texture. It is not an engine image-
        // pool slot. The streamer at RVA 0x3d9094 tests this byte before
        // deriving an image index; inheriting it causes the 0x3d9131 fault.
        owned->image[0xd2]=0;
        owned->name="t5dw_"+file.parent_path().filename().u8string()+"_"+file.stem().u8string();
        auto text=owned->name.c_str();std::memcpy(owned->image.data()+0xf8,&text,8);
        auto image=owned->image.data();
        modelImages.emplace(key,std::move(owned));
        return image;
    }

    void Initialize(ID3D11Device *dev, ID3D11DeviceContext *ctx)
    {
        if (device || !engineReady)
            return;
        device = dev;
        context = ctx;
        Pixels probe{1, 1, {255, 255, 255, 255}};
        ComPtr<ID3D11Texture2D> tex;
        ComPtr<ID3D11ShaderResourceView> view;
        if (!texture(probe, false, tex, view) || !scrollProgram())
        {
            log("GPU scroll setup failed.");
            return;
        }
        srvVtable = *reinterpret_cast<std::uintptr_t *>(view.Get());
        textureVtable = *reinterpret_cast<std::uintptr_t *>(tex.Get());
        auto table = *reinterpret_cast<void ***>(ctx);
        if (!resourceHook.create(reinterpret_cast<std::uintptr_t>(table[8]),
                                 reinterpret_cast<void *>(bindHook)))
        {
            log("PSSetShaderResources hook failed.");
            return;
        }
        gpuReady = true;
        log("PNG renderer ready; animation=scroll, 1.0 speed = one UV tile per 20 seconds.");
    }

    void Frame()
    {
        if (!device || !resourceHook.valid())
            return;
        std::shared_ptr<Catalog> next;
        std::shared_ptr<Decoded> base;
        {
            std::lock_guard lock(stateMutex);
            next.swap(pendingCatalog);
            base.swap(pendingBase);
            if (next)
                catalog = next;
        }
        if (next)
        {
            for (auto &e : next->entries)
            {
                std::lock_guard iconLock(iconMutex);
                auto &icon = icons[e.slot - 1];
                if (!icon.view)
                {
                    if (!texture(e.icon, false, icon.gpu, icon.view))
                        log("Icon upload failed for slot " + std::to_string(e.slot));
                }
                else
                    context->UpdateSubresource(icon.gpu.Get(), 0, nullptr, e.icon.rgba.data(),
                                               256 * 4, 0);
            }
            requestedCatalog = true;
            static bool restored = false;
            int saved = desiredSlot;
            if (!restored)
            {
                std::ifstream file(Mod::Root() / L"assets/player/camo.txt");
                file >> saved;
                restored = true;
            }
            if (saved > 0 && saved <= 100)
                choose(saved);
        }
        if (base && base->generation == generation)
        {
            ComPtr<ID3D11Texture2D> source, output;
            ComPtr<ID3D11ShaderResourceView> sourceView, outputView;
            ComPtr<ID3D11UnorderedAccessView> uav;
            Pixels empty{base->pixels.w, base->pixels.h, {}};
            if (texture(base->pixels, false, source, sourceView) &&
                texture(empty, true, output, outputView) &&
                SUCCEEDED(device->CreateUnorderedAccessView(output.Get(), nullptr, &uav)))
            {
                std::lock_guard lock(stateMutex);
                if (base->generation != generation)
                    return;
                baseView = sourceView;
                animatedTexture = output;
                animatedView = outputView;
                animatedUav = uav;
                width = empty.w;
                height = empty.h;
                activeConfig = base->cfg;
                renderedSlot = base->slot;
                animationStart = std::chrono::steady_clock::now();
                animate(true);
                auto outputState = std::make_shared<Output>();
                outputState->view = animatedView;
                outputState->slot = renderedSlot;
                outputState->generation = base->generation;
                std::atomic_store(&publishedOutput, outputState);
                selected = base->slot;
                std::error_code ec;
                fs::create_directories(Mod::Root() / L"assets/player", ec);
                std::ofstream file(Mod::Root() / L"assets/player/camo.txt");
                file << renderedSlot;
                log("Selected " + base->cfg.name + " (customcamo" + std::to_string(renderedSlot) +
                    ").");
            }
            else
                log("GPU upload failed; custom camo remains disabled.");
        }
        animate();
    }

    bool HandleCommand(const std::string &command)
    {
        if (command == "camo_reload")
        {
            scan();
            return true;
        }
        if (command == "t7mp_camo_catalog")
        {
            requestedCatalog = true;
            return true;
        }
        if (command == "camo_status")
        {
            log(std::string("Native images: ") + (engineReady ? "ready" : "disabled") +
                "; selected=" + std::to_string(selected.load()) +
                "; weapon SRVs=" + std::to_string(boundImages.load()) +
                "; replacement binds=" + std::to_string(replacements.load()) +
                "; native icons=" + std::to_string(iconCount.load()));
            log("Folder: " + (Mod::Root() / L"camos").u8string());
            return true;
        }
        if (command.rfind("camo_select ", 0) == 0)
        {
            int slot = -1;
            std::istringstream in(command.substr(12));
            std::string extra;
            if (!(in >> slot) || (in >> extra) || slot < 0 || slot > 100)
                log("Usage: camo_select 0..100 (0 disables)");
            else
                choose(slot);
            return true;
        }
        if (command == "t7mp_camotick")
        {
            // Native command hook executes on the game/UI thread, not a detached scanner.
            static ULONGLONG next = 0;
            auto now = GetTickCount64();
            if (now >= next)
            {
                next = now + 3000;
                bindAssets();
            }
            if (requestedCatalog.exchange(false))
                publish();
            return true;
        }
        return false;
    }
} // namespace Camo
