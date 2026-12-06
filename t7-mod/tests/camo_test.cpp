#include "../camo.cpp"
#include <MinHook.h>
#include <cassert>
#include <iostream>

namespace fixture
{
    fs::path root;
    std::array<unsigned char, 0x108> color{}, normal{};
    std::array<unsigned char, 0x2a0> weapon{}, wall{};

    struct TextureEntry
    {
        std::uintptr_t image;
        std::uint32_t semantic;
        unsigned char pad[20];
    };

    std::array<TextureEntry, 2> entries;

    void __fastcall enumerate(int type, void(__fastcall *callback)(void *, void *), void *user,
                              bool overridden)
    {
        assert(!overridden);
        if (type == 6)
        {
            callback(color.data(), user);
            callback(normal.data(), user);
        }
        else
        {
            assert(type == 3);
            callback(weapon.data(), user);
            callback(wall.data(), user);
        }
    }

    void *__fastcall registerImage(const char *, int, bool, int)
    {
        return color.data();
    }
} // namespace fixture

namespace Mod
{
    fs::path Root()
    {
        return fixture::root;
    }

    void QueueLine(const std::string &s)
    {
        std::cout << s << '\n';
    }
} // namespace Mod

namespace LuaRuntime
{
    void ExecuteSource(const std::string &, const std::string &)
    {
    }
} // namespace LuaRuntime

namespace BuildProfiles
{
    bool Verified() noexcept
    {
        return false;
    }

    std::uintptr_t Address(std::uintptr_t) noexcept
    {
        return 0;
    }
} // namespace BuildProfiles

namespace patches
{
    const std::uintptr_t DB_EnumXAssets = reinterpret_cast<std::uintptr_t>(fixture::enumerate);

    namespace signatures
    {
        const signature DB_EnumXAssets{};
    }

    bool verify(const signature &) noexcept
    {
        return true;
    }
} // namespace patches

template <class T, size_t N> void store(std::array<unsigned char, N> &bytes, size_t offset, T value)
{
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

int main(int argc, char **argv)
{
    std::cout.setf(std::ios::unitbuf);
    assert(argc == 2);
    fixture::root = fs::absolute(argv[1]);
    auto cfg = CamoConfig::Parser(R"({"name":"Ocean","scroll":{"x":1.3,"y":4}})").parse();
    assert(cfg.name == "Ocean" && cfg.x == 1.3f && cfg.y == 4 && cfg.animation == "scroll");
    assert(CamoConfig::Parser(R"({"name":"Default"})").parse().x == 1);
    for (auto invalid : {R"({"name":"X","scroll":{"x":4.1}})", R"({"name":"X","scroll":{"x":0}})",
                         R"({"name":"X","scroll":{"x":01}})", R"({"name":"X","scroll":{"x":1.}})",
                         R"({"name":"X","name":"Y"})", R"({"name":"X","animation":"bogus"})",
                         R"({"name":"X"}x)", R"({"name":"X","scroll":{"x":1e999}})",
                         R"({"name":"X","scroll":{"z":1}})", R"({"name":""})"})
    {
        bool rejected = false;
        try
        {
            CamoConfig::Parser(invalid).parse();
        }
        catch (...)
        {
            rejected = true;
        }
        assert(rejected);
    }
    assert(quote("x\";error('bad')") ==
           "\"\\120\\034\\059\\101\\114\\114\\111\\114\\040\\039\\098\\097\\100\\039\\041\"");

    assert(MH_Initialize() == MH_OK);
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    D3D_FEATURE_LEVEL level;
    wchar_t system[MAX_PATH]{};
    GetSystemDirectoryW(system, MAX_PATH);
    wcscat_s(system, L"\\d3d11.dll");
    auto systemD3D = LoadLibraryW(system);
    assert(systemD3D);
    auto create = reinterpret_cast<decltype(&D3D11CreateDevice)>(
        GetProcAddress(systemD3D, "D3D11CreateDevice"));
    assert(create && SUCCEEDED(create(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
                                      D3D11_SDK_VERSION, &dev, &level, &ctx)));
    engineReady = true;
    Camo::Initialize(dev.Get(), ctx.Get());
    assert(resourceHook.valid() && scrollShader);

    // Real WIC decode and format rejection, not a mocked texture loader.
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    assert(SUCCEEDED(hr));
    ComPtr<IWICImagingFactory> wic;
    assert(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&wic))));
    auto p = png(wic.Get(), fixture::root / "camos/customcamo1/base.png", false);
    assert(p.w > 1 && p.h > 1);
    auto thumb = png(wic.Get(), fixture::root / "camos/customcamo1/icon.png", true);
    assert(thumb.w == 256 && thumb.h == 256 && thumb.rgba.size() == 256 * 256 * 4);
    bool failed = false;
    try
    {
        png(wic.Get(), fixture::root / "missing.png", false);
    }
    catch (...)
    {
        failed = true;
    }
    assert(failed);

    ComPtr<ID3D11Texture2D> originalTex, normalTex;
    ComPtr<ID3D11ShaderResourceView> originalView, normalView;
    assert(texture(p, false, originalTex, originalView));
    assert(texture(p, false, normalTex, normalView));
    store(fixture::color, 0, originalView.Get());
    store(fixture::color, 8, originalTex.Get());
    store(fixture::color, 0xf8, "white");
    store(fixture::normal, 0, normalView.Get());
    store(fixture::weapon, 0, "mc/mtl_wpn_t7_test");
    store(fixture::wall, 0, "mc/mtl_wall_test");
    fixture::entries = {
        {{reinterpret_cast<std::uintptr_t>(fixture::color.data()), 0xa0ab1041, {}},
         {reinterpret_cast<std::uintptr_t>(fixture::normal.data()), 0x59d30d0f, {}}}};
    store(fixture::weapon, 0x280, fixture::entries.data());
    fixture::weapon[0x270] = 2;
    store(fixture::wall, 0x280, fixture::entries.data());
    fixture::wall[0x270] = 0;
    bindAssets();
    assert(boundImages == 1);
    fixture::wall[0x270] = 2;
    bindAssets();
    assert(boundImages == 0);
    fixture::wall[0x270] = 0;
    bindAssets();
    assert(boundImages == 1);
    assert(!weaponMaterial("mc/mtl_wpn_t7_scope_glass") && !weaponMaterial("mc/mtl_human_hands"));

    auto catalogValue = std::make_shared<Catalog>();
    catalogValue->entries.push_back({1, cfg, fixture::root / "camos/customcamo1", thumb});
    pendingCatalog = catalogValue;
    Camo::Frame();
    assert(icons[0].view);
    assert(imageHook.create(reinterpret_cast<std::uintptr_t>(fixture::registerImage),
                            reinterpret_cast<void *>(registerHook)));
    Register volatile callRegister = fixture::registerImage;
    auto registered = callRegister("t7mp_camo_icon_1", 3, true, -1);
    assert(registered == icons[0].image.data());
    assert(callRegister("t7mp_camo_icon_1", 3, true, -1) == registered);
    assert(iconCount == 1);

    auto decoded = std::make_shared<Decoded>();
    decoded->slot = 1;
    decoded->generation = ++generation;
    decoded->pixels = p;
    decoded->cfg = cfg;
    pendingBase = decoded;
    // Save non-default compute state and verify the animation restores it.
    auto cb = scrollConstants.Get();
    ctx->CSSetConstantBuffers(0, 1, &cb);
    auto sample = wrapSampler.Get();
    ctx->CSSetSamplers(0, 1, &sample);
    auto original = originalView.Get();
    ctx->CSSetShaderResources(0, 1, &original);
    Camo::Frame();
    assert(selected == 1 && animatedView);
    ComPtr<ID3D11ShaderResourceView> restored;
    ctx->CSGetShaderResources(0, 1, &restored);
    assert(restored.Get() == original);
    ID3D11ShaderResourceView *views[]{originalView.Get(), normalView.Get()};
    ctx->PSSetShaderResources(0, 2, views);
    ID3D11ShaderResourceView *actual[2]{};
    ctx->PSGetShaderResources(0, 2, actual);
    assert(actual[0] == animatedView.Get() && actual[1] == normalView.Get());
    for (auto *v : actual)
        v->Release();

    D3D11_TEXTURE2D_DESC d{};
    animatedTexture->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    assert(SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &staging)));
    auto pixel = [&]()
    {
        ctx->CopyResource(staging.Get(), animatedTexture.Get());
        D3D11_MAPPED_SUBRESOURCE map{};
        assert(SUCCEEDED(ctx->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map)));
        std::uint32_t rgba;
        std::memcpy(&rgba, map.pData, 4);
        ctx->Unmap(staging.Get(), 0);
        return rgba;
    };
    auto before = pixel();
    assert((before >> 24) == 255);
    animationStart -= std::chrono::seconds(7);
    Camo::Frame();
    auto after = pixel();
    assert(before != after);
    ctx->PSGetShaderResources(0, 2, actual);
    assert(actual[0] == animatedView.Get() && actual[1] == normalView.Get());
    for (auto *v : actual)
        v->Release();
    Camo::HandleCommand("camo_select 0");
    ctx->PSSetShaderResources(0, 2, views);
    ctx->PSGetShaderResources(0, 2, actual);
    assert(actual[0] == originalView.Get());
    for (auto *v : actual)
        v->Release();
    imageHook.clear();
    resourceHook.clear();
    MH_Uninitialize();
    wic.Reset();
    CoUninitialize();
    std::cout << "PASS camo JSON, real PNG decode, native icon clone, material filtering, real "
                 "D3D11 substitution/scroll/readback/state restoration/disable\n";
}
