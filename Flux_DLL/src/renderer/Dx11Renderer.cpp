#include "Dx11Renderer.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <cmath>

namespace flux {
using Microsoft::WRL::ComPtr;
namespace {
constexpr UINT kAtlasWidth = 320, kAtlasHeight = 240;
constexpr UINT kCellWidth = 20, kCellHeight = 40;
constexpr UINT kMaxVertices = 16384;
using Vertex = MenuVertex;
constexpr char kShader[] = R"(
struct VIn { float2 pos : POSITION; float2 uv : TEXCOORD0; float4 color : COLOR0; };
struct VOut { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; float4 color : COLOR0; };
VOut vs_main(VIn v) { VOut o; o.pos=float4(v.pos,0,1); o.uv=v.uv; o.color=v.color; return o; }
Texture2D atlas : register(t0);
SamplerState sampler0 : register(s0);
float4 ps_main(VOut v) : SV_TARGET { return atlas.Sample(sampler0,v.uv)*v.color; }
)";
template<class Shader> struct SavedShader {
    Shader* shader = nullptr;
    std::array<ID3D11ClassInstance*, 256> instances{};
    UINT count = static_cast<UINT>(instances.size());
    ~SavedShader() { if (shader) shader->Release(); for (UINT i = 0; i < count; ++i) if (instances[i]) instances[i]->Release(); }
};
// Capture every explicitly changed binding, including dynamic-linkage class
// instances. OM render targets are deliberately never changed by this DLL.
class StateGuard {
public:
    explicit StateGuard(ID3D11DeviceContext* c) : c_(c) {
        c_->IAGetInputLayout(&layout_);
        c_->IAGetPrimitiveTopology(&topology_);
        c_->IAGetVertexBuffers(0, 1, &buffer_, &stride_, &offset_);
        c_->VSGetShader(&vs_.shader, vs_.instances.data(), &vs_.count);
        c_->PSGetShader(&ps_.shader, ps_.instances.data(), &ps_.count);
        c_->GSGetShader(&gs_.shader, gs_.instances.data(), &gs_.count);
        c_->HSGetShader(&hs_.shader, hs_.instances.data(), &hs_.count);
        c_->DSGetShader(&ds_.shader, ds_.instances.data(), &ds_.count);
        c_->PSGetShaderResources(0, 1, &resource_);
        c_->PSGetSamplers(0, 1, &sampler_);
        c_->OMGetBlendState(&blend_, factor_.data(), &mask_);
        c_->OMGetDepthStencilState(&depth_, &stencil_);
        c_->RSGetState(&rasterizer_);
        c_->RSGetViewports(&viewportCount_, viewports_.data());
        c_->RSGetScissorRects(&scissorCount_, scissors_.data());
    }
    ~StateGuard() {
        c_->IASetInputLayout(layout_.Get());
        c_->IASetPrimitiveTopology(topology_);
        ID3D11Buffer* buffer = buffer_.Get(); c_->IASetVertexBuffers(0, 1, &buffer, &stride_, &offset_);
        c_->VSSetShader(vs_.shader, vs_.instances.data(), vs_.count);
        c_->PSSetShader(ps_.shader, ps_.instances.data(), ps_.count);
        c_->GSSetShader(gs_.shader, gs_.instances.data(), gs_.count);
        c_->HSSetShader(hs_.shader, hs_.instances.data(), hs_.count);
        c_->DSSetShader(ds_.shader, ds_.instances.data(), ds_.count);
        ID3D11ShaderResourceView* resource = resource_.Get(); c_->PSSetShaderResources(0, 1, &resource);
        ID3D11SamplerState* sampler = sampler_.Get(); c_->PSSetSamplers(0, 1, &sampler);
        c_->OMSetBlendState(blend_.Get(), factor_.data(), mask_);
        c_->OMSetDepthStencilState(depth_.Get(), stencil_);
        c_->RSSetState(rasterizer_.Get());
        c_->RSSetViewports(viewportCount_, viewports_.data());
        c_->RSSetScissorRects(scissorCount_, scissors_.data());
    }
    StateGuard(const StateGuard&) = delete;
    StateGuard& operator=(const StateGuard&) = delete;
private:
    ID3D11DeviceContext* c_;
    ComPtr<ID3D11InputLayout> layout_;
    D3D11_PRIMITIVE_TOPOLOGY topology_{};
    ComPtr<ID3D11Buffer> buffer_;
    UINT stride_ = 0, offset_ = 0;
    SavedShader<ID3D11VertexShader> vs_;
    SavedShader<ID3D11PixelShader> ps_;
    SavedShader<ID3D11GeometryShader> gs_;
    SavedShader<ID3D11HullShader> hs_;
    SavedShader<ID3D11DomainShader> ds_;
    ComPtr<ID3D11ShaderResourceView> resource_;
    ComPtr<ID3D11SamplerState> sampler_;
    ComPtr<ID3D11BlendState> blend_;
    std::array<FLOAT, 4> factor_{};
    UINT mask_ = 0, stencil_ = 0;
    ComPtr<ID3D11DepthStencilState> depth_;
    ComPtr<ID3D11RasterizerState> rasterizer_;
    UINT viewportCount_ = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    UINT scissorCount_ = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    std::array<D3D11_VIEWPORT, D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE> viewports_{};
    std::array<D3D11_RECT, D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE> scissors_{};
};
ComPtr<ID3DBlob> compile(const char* entry, const char* target) {
    ComPtr<ID3DBlob> bytecode, messages;
    const HRESULT result = D3DCompile(kShader, sizeof(kShader) - 1, "FluxMenu", nullptr, nullptr, entry, target,
        D3DCOMPILE_ENABLE_STRICTNESS, 0, &bytecode, &messages);
    if (FAILED(result)) {
        std::string error = win::hrError("D3DCompile", result);
        if (messages) error += ": " + std::string(static_cast<const char*>(messages->GetBufferPointer()), messages->GetBufferSize());
        throw std::runtime_error(error);
    }
    return bytecode;
}
struct AtlasGdi {
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HFONT font = nullptr;
    HGDIOBJ oldBitmap = nullptr, oldFont = nullptr;
    ~AtlasGdi() {
        if (oldFont) SelectObject(dc, oldFont);
        if (oldBitmap) SelectObject(dc, oldBitmap);
        if (font) DeleteObject(font);
        if (bitmap) DeleteObject(bitmap);
        if (dc) DeleteDC(dc);
    }
};
}

Dx11Renderer::Dx11Renderer(ID3D11Device* device, ID3D11DeviceContext* context) : device_(device), context_(context) {
    if (!device || !context || context->GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE) throw std::runtime_error("renderer requires an immediate context");
    ComPtr<ID3D11Device> owner; context->GetDevice(&owner);
    if (owner.Get() != device) throw std::runtime_error("graphics context belongs to another device");
    const auto vertex = compile("vs_main", "vs_4_0");
    const auto pixel = compile("ps_main", "ps_4_0");
    win::checkHr(device_->CreateVertexShader(vertex->GetBufferPointer(), vertex->GetBufferSize(), nullptr, &vertexShader_), "CreateVertexShader");
    win::checkHr(device_->CreatePixelShader(pixel->GetBufferPointer(), pixel->GetBufferSize(), nullptr, &pixelShader_), "CreatePixelShader");
    constexpr D3D11_INPUT_ELEMENT_DESC elements[]{
        {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0}
    };
    win::checkHr(device_->CreateInputLayout(elements, 3, vertex->GetBufferPointer(), vertex->GetBufferSize(), &inputLayout_), "CreateInputLayout");
    D3D11_BUFFER_DESC buffer{};
    buffer.ByteWidth = kMaxVertices * sizeof(Vertex);
    buffer.Usage = D3D11_USAGE_DYNAMIC; buffer.BindFlags = D3D11_BIND_VERTEX_BUFFER; buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    win::checkHr(device_->CreateBuffer(&buffer, nullptr, &vertices_), "CreateBuffer");
    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.ComparisonFunc = D3D11_COMPARISON_NEVER; sampler.MaxAnisotropy = 1;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;
    win::checkHr(device_->CreateSamplerState(&sampler, &sampler_), "CreateSamplerState");
    D3D11_BLEND_DESC blend{};
    auto& target = blend.RenderTarget[0];
    target.BlendEnable = TRUE; target.SrcBlend = D3D11_BLEND_SRC_ALPHA; target.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    target.BlendOp = D3D11_BLEND_OP_ADD; target.SrcBlendAlpha = D3D11_BLEND_ONE; target.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    target.BlendOpAlpha = D3D11_BLEND_OP_ADD; target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    win::checkHr(device_->CreateBlendState(&blend, &blend_), "CreateBlendState");
    D3D11_RASTERIZER_DESC rasterizer{};
    rasterizer.FillMode = D3D11_FILL_SOLID; rasterizer.CullMode = D3D11_CULL_NONE;
    rasterizer.DepthClipEnable = TRUE; rasterizer.ScissorEnable = TRUE;
    win::checkHr(device_->CreateRasterizerState(&rasterizer, &rasterizer_), "CreateRasterizerState");
    D3D11_DEPTH_STENCIL_DESC depth{};
    depth.DepthEnable = FALSE; depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; depth.DepthFunc = D3D11_COMPARISON_ALWAYS;
    depth.StencilEnable = FALSE;
    depth.FrontFace.StencilFailOp = depth.FrontFace.StencilDepthFailOp = depth.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
    depth.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS; depth.BackFace = depth.FrontFace;
    win::checkHr(device_->CreateDepthStencilState(&depth, &depth_), "CreateDepthStencilState");
    createAtlas();
    scratchVertices_.reserve(4096);
}

void Dx11Renderer::createAtlas() {
    AtlasGdi gdi;
    gdi.dc = CreateCompatibleDC(nullptr);
    if (!gdi.dc) throw std::runtime_error(win::win32Error("CreateCompatibleDC", GetLastError()));
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = static_cast<LONG>(kAtlasWidth);
    info.bmiHeader.biHeight = -static_cast<LONG>(kAtlasHeight);
    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
    void* raw = nullptr;
    gdi.bitmap = CreateDIBSection(gdi.dc, &info, DIB_RGB_COLORS, &raw, nullptr, 0);
    if (!gdi.bitmap || !raw) throw std::runtime_error(win::win32Error("CreateDIBSection", GetLastError()));
    gdi.oldBitmap = SelectObject(gdi.dc, gdi.bitmap);
    if (!gdi.oldBitmap || gdi.oldBitmap == HGDI_ERROR) { gdi.oldBitmap = nullptr; throw std::runtime_error("select atlas bitmap failed"); }
    gdi.font = CreateFontW(-32, 20, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    if (!gdi.font) throw std::runtime_error(win::win32Error("CreateFontW", GetLastError()));
    gdi.oldFont = SelectObject(gdi.dc, gdi.font);
    if (!gdi.oldFont || gdi.oldFont == HGDI_ERROR) { gdi.oldFont = nullptr; throw std::runtime_error("select atlas font failed"); }
    std::memset(raw, 0, kAtlasWidth * kAtlasHeight * 4);
    if (SetTextColor(gdi.dc, RGB(255,255,255)) == CLR_INVALID || !SetBkMode(gdi.dc, TRANSPARENT)) throw std::runtime_error("configure atlas text failed");
    for (unsigned code = 32; code <= 126; ++code) {
        const unsigned cell = code - 32;
        const LONG x = static_cast<LONG>((cell % 16) * kCellWidth), y = static_cast<LONG>((cell / 16) * kCellHeight);
        const RECT clip{x, y, x + static_cast<LONG>(kCellWidth), y + static_cast<LONG>(kCellHeight)};
        const wchar_t character = static_cast<wchar_t>(code);
        if (!ExtTextOutW(gdi.dc, x, y + 4, ETO_CLIPPED, &clip, &character, 1, nullptr)) throw std::runtime_error("rasterize font glyph failed");
    }
    if (!GdiFlush()) throw std::runtime_error("GdiFlush failed");
    auto* pixels = static_cast<unsigned char*>(raw);
    for (UINT i = 0; i < kAtlasWidth * kAtlasHeight; ++i) {
        const unsigned char alpha = (std::max)({pixels[i*4], pixels[i*4+1], pixels[i*4+2]});
        pixels[i*4] = pixels[i*4+1] = pixels[i*4+2] = 255; pixels[i*4+3] = alpha;
    }
    // An opaque texel in the blank space cell supplies all rectangle geometry.
    pixels[0] = pixels[1] = pixels[2] = pixels[3] = 255;
    D3D11_TEXTURE2D_DESC texture{};
    texture.Width = kAtlasWidth; texture.Height = kAtlasHeight; texture.MipLevels = texture.ArraySize = 1;
    texture.Format = DXGI_FORMAT_R8G8B8A8_UNORM; texture.SampleDesc.Count = 1;
    texture.Usage = D3D11_USAGE_IMMUTABLE; texture.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const D3D11_SUBRESOURCE_DATA data{raw, kAtlasWidth * 4, 0};
    ComPtr<ID3D11Texture2D> atlas;
    win::checkHr(device_->CreateTexture2D(&texture, &data, &atlas), "CreateTexture2D(font atlas)");
    win::checkHr(device_->CreateShaderResourceView(atlas.Get(), nullptr, &atlas_), "CreateShaderResourceView(font atlas)");
}

void Dx11Renderer::draw(const std::vector<DrawCommand>& commands, std::uint32_t width, std::uint32_t height) {
    if (!width || !height || commands.empty()) return;
    if (width > 32768 || height > 32768) throw std::runtime_error("render dimensions exceed supported limit");
    auto& vertices = scratchVertices_;
    vertices.clear();
    auto quad = [&](float x, float y, float w, float h, float u0, float v0, float u1, float v1, Color c, float slant = 0.0f) {
        if (vertices.size() + 6 > kMaxVertices) throw std::runtime_error("menu vertex capacity exceeded");
        const float left = 2*x/static_cast<float>(width)-1, right = 2*(x+w)/static_cast<float>(width)-1;
        const float leftTop = 2*(x+slant)/static_cast<float>(width)-1, rightTop = 2*(x+w+slant)/static_cast<float>(width)-1;
        const float top = 1-2*y/static_cast<float>(height), bottom = 1-2*(y+h)/static_cast<float>(height);
        const float r=c.r/255.0f, g=c.g/255.0f, b=c.b/255.0f, a=c.a/255.0f;
        const Vertex tl{leftTop,top,u0,v0,r,g,b,a}, tr{rightTop,top,u1,v0,r,g,b,a};
        const Vertex bl{left,bottom,u0,v1,r,g,b,a}, br{right,bottom,u1,v1,r,g,b,a};
        vertices.insert(vertices.end(), {tl,tr,bl,tr,br,bl});
    };
    const float solidU = 0.5f / kAtlasWidth, solidV = 0.5f / kAtlasHeight;
    auto solid = [&](float x, float y, float w, float h, Color color) {
        if (w > 0.0f && h > 0.0f) quad(x,y,w,h,solidU,solidV,solidU,solidV,color);
    };
    // Coverage at each pixel center is computed against the circular corners.
    // The outline is generated as a ring and never overlays an opaque white fill,
    // preserving the actual transparency of the black background.
    auto inset = [](float radius, float edgeDistance) -> float {
        if (radius <= 0.0f || edgeDistance >= radius) return 0.0f;
        const float offset = radius - edgeDistance;
        return radius - std::sqrt((std::max)(0.0f, radius*radius - offset*offset));
    };
    for (const auto& command : commands) {
        if (command.kind == DrawCommand::Kind::Rectangle) {
            solid(command.x,command.y,command.width,command.height,command.color);
        } else if (command.kind == DrawCommand::Kind::RoundedFill || command.kind == DrawCommand::Kind::RoundedOutline) {
            const float r = (std::clamp)(command.radius,0.0f,(std::min)(command.width,command.height)*0.5f);
            const float border = (std::clamp)(command.strokeWidth,0.0f,r);
            // Only the corner bands need tessellation. Middle rows become a
            // single fill quad or a pair of vertical border strips.
            auto band = [&](float rowY, float rowH, float outerInset, float innerInset, bool hasInner) {
                const float lx = command.x + outerInset, rx = command.x + command.width - outerInset;
                if (!hasInner) { solid(lx,rowY,rx-lx,rowH,command.color); return; }
                const float innerLeft = command.x + border + innerInset;
                const float innerRight = command.x + command.width - border - innerInset;
                solid(lx,rowY,innerLeft-lx,rowH,command.color);
                solid(innerRight,rowY,rx-innerRight,rowH,command.color);
            };
            const auto outer = [&](float localY) {
                return inset(r,(std::min)(localY,command.height-localY));
            };
            const auto inner = [&](float localY) {
                return inset((std::max)(0.0f,r-border),
                    (std::min)(localY-border,command.height-border-localY));
            };
            const float cornerBand = (std::max)(r,border);
            const int topRows = static_cast<int>(std::ceil(cornerBand));
            for (int row=0;row<topRows;++row) {
                const float y0 = static_cast<float>(row), h = (std::min)(1.0f,cornerBand-y0);
                const float center=y0+h*0.5f;
                const bool hasInner = command.kind == DrawCommand::Kind::RoundedOutline && center>=border;
                band(command.y+y0,h,outer(center),hasInner?inner(center):0.0f,hasInner);
            }
            const float middleHeight = command.height-2*cornerBand;
            if (middleHeight>0) {
                if(command.kind==DrawCommand::Kind::RoundedFill) solid(command.x,command.y+cornerBand,command.width,middleHeight,command.color);
                else {
                    solid(command.x,command.y+cornerBand,border,middleHeight,command.color);
                    solid(command.x+command.width-border,command.y+cornerBand,border,middleHeight,command.color);
                }
            }
            for(int row=topRows-1;row>=0;--row) {
                const float y0 = static_cast<float>(row), h = (std::min)(1.0f,cornerBand-y0);
                const float center=y0+h*0.5f;
                const bool hasInner = command.kind == DrawCommand::Kind::RoundedOutline && center>=border;
                band(command.y+command.height-y0-h,h,outer(center),hasInner?inner(center):0.0f,hasInner);
            }
        } else {
            float x = command.x;
            for (const char character : command.text) {
                const auto code = static_cast<unsigned char>(character);
                if (code >= 33 && code <= 126) {
                    const unsigned cell = code - 32;
                    const float u = static_cast<float>((cell % 16) * kCellWidth), v = static_cast<float>((cell / 16) * kCellHeight);
                    quad(x,command.y,kGlyphWidth*command.textScale,kGlyphHeight*command.textScale,
                        u/kAtlasWidth,v/kAtlasHeight,(u+kCellWidth)/kAtlasWidth,(v+kCellHeight)/kAtlasHeight,
                        command.color,command.textSlant);
                }
                x += kGlyphWidth*command.textScale;
            }
        }
    }
    if (vertices.empty()) return;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    win::checkHr(context_->Map(vertices_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped), "Map(menu vertices)");
    std::memcpy(mapped.pData, vertices.data(), vertices.size()*sizeof(Vertex)); context_->Unmap(vertices_.Get(), 0);
    const StateGuard guard(context_.Get());
    const UINT stride = sizeof(Vertex), offset = 0;
    ID3D11Buffer* buffer = vertices_.Get();
    context_->IASetInputLayout(inputLayout_.Get()); context_->IASetVertexBuffers(0, 1, &buffer, &stride, &offset);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetShader(vertexShader_.Get(), nullptr, 0); context_->PSSetShader(pixelShader_.Get(), nullptr, 0);
    context_->GSSetShader(nullptr, nullptr, 0); context_->HSSetShader(nullptr, nullptr, 0); context_->DSSetShader(nullptr, nullptr, 0);
    ID3D11ShaderResourceView* atlas = atlas_.Get(); ID3D11SamplerState* sampler = sampler_.Get();
    context_->PSSetShaderResources(0, 1, &atlas); context_->PSSetSamplers(0, 1, &sampler);
    const FLOAT factor[4]{}; context_->OMSetBlendState(blend_.Get(), factor, 0xffffffff);
    context_->OMSetDepthStencilState(depth_.Get(), 0); context_->RSSetState(rasterizer_.Get());
    const D3D11_VIEWPORT viewport{0,0,static_cast<FLOAT>(width),static_cast<FLOAT>(height),0,1};
    const D3D11_RECT scissor{0,0,static_cast<LONG>(width),static_cast<LONG>(height)};
    context_->RSSetViewports(1, &viewport); context_->RSSetScissorRects(1, &scissor);
    context_->Draw(static_cast<UINT>(vertices.size()), 0);
}
}
