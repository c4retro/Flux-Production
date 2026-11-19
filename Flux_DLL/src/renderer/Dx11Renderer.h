#pragma once
#include "Flux_DLL/src/menu/MenuLayout.h"
#include "Shared/Windows/Support.h"
#include <d3d11.h>
#include <wrl/client.h>

namespace flux {
struct MenuVertex { float x, y, u, v, r, g, b, a; };
class Dx11Renderer {
public:
    Dx11Renderer(ID3D11Device* device, ID3D11DeviceContext* context);
    void draw(const std::vector<DrawCommand>& commands, std::uint32_t width, std::uint32_t height);
private:
    void createAtlas();
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShader_;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> inputLayout_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> vertices_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> atlas_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler_;
    Microsoft::WRL::ComPtr<ID3D11BlendState> blend_;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> rasterizer_;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depth_;
    std::vector<MenuVertex> scratchVertices_;
};
}
