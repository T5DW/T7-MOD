#pragma once
struct IDXGISwapChain;
struct DXGI_SWAP_CHAIN_DESC;

namespace WindowMode
{
    void Apply(IDXGISwapChain *);
    bool Forced();
    void Prepare(DXGI_SWAP_CHAIN_DESC &);
} // namespace WindowMode
