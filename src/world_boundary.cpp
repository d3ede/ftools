#include "world_boundary.hpp"
#include <algorithm>
#include <bit>
#include <cstring>

namespace ftools {
namespace {
bool close(float a,float b){return std::isfinite(a) && std::isfinite(b) && std::abs(a-b)<=.0001f*std::max({1.f,std::abs(a),std::abs(b)});}
struct State {
    IDirect3DDevice9* device;
    IDirect3DStateBlock9* block=nullptr;
    IDirect3DVertexBuffer9* stream=nullptr;
    UINT offset=0,stride=0,frequency=0;
    D3DMATRIX world{},view{},projection{};
    bool valid=false;
    explicit State(IDirect3DDevice9* input):device(input) {
        if(FAILED(device->GetTransform(D3DTS_WORLD,&world)) || FAILED(device->GetTransform(D3DTS_VIEW,&view)) || FAILED(device->GetTransform(D3DTS_PROJECTION,&projection)) ||
           FAILED(device->GetStreamSource(0,&stream,&offset,&stride)) || FAILED(device->GetStreamSourceFreq(0,&frequency)) ||
           FAILED(device->CreateStateBlock(D3DSBT_ALL,&block)) || FAILED(block->Capture()))return;
        valid=true;
    }
    ~State(){if(valid){block->Apply();device->SetTransform(D3DTS_WORLD,&world);device->SetTransform(D3DTS_VIEW,&view);device->SetTransform(D3DTS_PROJECTION,&projection);device->SetStreamSource(0,stream,offset,stride);device->SetStreamSourceFreq(0,frequency);}if(stream)stream->Release();if(block)block->Release();}
};
}
bool boundaryWorldContext(IDirect3DDevice9* device,LeashProjection& camera,const D3DMATRIX& projection) {
    if(!device || !camera.available)return false;
    const auto* values=&projection.m[0][0];for(unsigned i=0;i<16;++i)if(!close(values[i],camera.projection[i]))return false;
    D3DVIEWPORT9 viewport{};if(FAILED(device->GetViewport(&viewport)) || camera.x!=viewport.X || camera.y!=viewport.Y || camera.width!=viewport.Width || camera.height!=viewport.Height || !close(camera.nearDepth,viewport.MinZ) || !close(camera.farDepth,viewport.MaxZ))return false;
    IDirect3DSurface9 *color=nullptr,*depth=nullptr;D3DSURFACE_DESC target{},z{};
    bool valid=SUCCEEDED(device->GetRenderTarget(0,&color)) && SUCCEEDED(device->GetDepthStencilSurface(&depth));
    if(valid)valid=SUCCEEDED(color->GetDesc(&target)) && SUCCEEDED(depth->GetDesc(&z)) &&
        std::uint64_t(viewport.X)+viewport.Width<=target.Width && std::uint64_t(viewport.Y)+viewport.Height<=target.Height &&
        z.Width>=target.Width && z.Height>=target.Height && z.MultiSampleType==target.MultiSampleType && z.MultiSampleQuality==target.MultiSampleQuality;
    if(color)color->Release();if(depth)depth->Release();
    if(valid){camera.outputWidth=float(target.Width);camera.outputHeight=float(target.Height);}return valid;
}
bool drawWorldBoundary(IDirect3DDevice9* device,BoundaryMesh& mesh,const LeashProjection& camera,const BoundaryStyle& style,bool requireDepth) {
    if(!device || !camera.available || mesh.vertices.empty() || mesh.vertices.size()%3 || camera.width<=0 || camera.height<=0)return false;
    for(float value:camera.view)if(!std::isfinite(value))return false;
    for(float value:camera.projection)if(!std::isfinite(value))return false;
    IDirect3DSurface9* depth=nullptr;const bool hasDepth=SUCCEEDED(device->GetDepthStencilSurface(&depth));if(depth)depth->Release();if(requireDepth && !hasDepth)return false;
    D3DCAPS9 caps{};if(FAILED(device->GetDeviceCaps(&caps)) || mesh.vertices.size()/3>caps.MaxPrimitiveCount)return false;
    State state(device);if(!state.valid)return false;
    D3DMATRIX identity{};for(unsigned i=0;i<4;++i)identity.m[i][i]=1;
    D3DMATRIX view{},projection{};std::memcpy(&view,camera.view.data(),sizeof view);std::memcpy(&projection,camera.projection.data(),sizeof projection);
    if(FAILED(device->SetVertexShader(nullptr)) || FAILED(device->SetPixelShader(nullptr)) || FAILED(device->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE)) || FAILED(device->SetStreamSourceFreq(0,1)) ||
       FAILED(device->SetTransform(D3DTS_WORLD,&identity)) || FAILED(device->SetTransform(D3DTS_VIEW,&view)) || FAILED(device->SetTransform(D3DTS_PROJECTION,&projection)) || FAILED(device->SetTexture(0,nullptr)))return false;
    const std::array states{
        std::pair{D3DRS_ZENABLE,DWORD(hasDepth?D3DZB_TRUE:D3DZB_FALSE)},std::pair{D3DRS_ZWRITEENABLE,DWORD(FALSE)},std::pair{D3DRS_ZFUNC,DWORD(D3DCMP_LESSEQUAL)},
        std::pair{D3DRS_LIGHTING,DWORD(FALSE)},std::pair{D3DRS_CULLMODE,DWORD(D3DCULL_NONE)},std::pair{D3DRS_FILLMODE,DWORD(D3DFILL_SOLID)},std::pair{D3DRS_SHADEMODE,DWORD(D3DSHADE_GOURAUD)},
        // Additive light fades to no contribution in the host's fog.
        std::pair{D3DRS_FOGCOLOR,DWORD(0)},
        std::pair{D3DRS_ALPHABLENDENABLE,DWORD(TRUE)},std::pair{D3DRS_ALPHATESTENABLE,DWORD(FALSE)},std::pair{D3DRS_SRCBLEND,DWORD(D3DBLEND_SRCALPHA)},std::pair{D3DRS_DESTBLEND,DWORD(D3DBLEND_ONE)},std::pair{D3DRS_BLENDOP,DWORD(D3DBLENDOP_ADD)},
        std::pair{D3DRS_SEPARATEALPHABLENDENABLE,DWORD(FALSE)},std::pair{D3DRS_STENCILENABLE,DWORD(FALSE)},std::pair{D3DRS_SCISSORTESTENABLE,DWORD(FALSE)},std::pair{D3DRS_CLIPPLANEENABLE,DWORD(0)},
        std::pair{D3DRS_VERTEXBLEND,DWORD(D3DVBF_DISABLE)},std::pair{D3DRS_INDEXEDVERTEXBLENDENABLE,DWORD(FALSE)},std::pair{D3DRS_COLORWRITEENABLE,DWORD(D3DCOLORWRITEENABLE_RED|D3DCOLORWRITEENABLE_GREEN|D3DCOLORWRITEENABLE_BLUE)},
        std::pair{D3DRS_DEPTHBIAS,std::bit_cast<DWORD>(-.000001f)},std::pair{D3DRS_SLOPESCALEDEPTHBIAS,std::bit_cast<DWORD>(-1.f)}};
    for(const auto& [key,value]:states)if(FAILED(device->SetRenderState(key,value)))return false;
    for(unsigned i=1;i<std::min<DWORD>(4,caps.NumSimultaneousRTs);++i)if(FAILED(device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(D3DRS_COLORWRITEENABLE1+i-1),0)))return false;
    for(const auto& [key,value]:std::array{std::pair{D3DTSS_COLOROP,DWORD(D3DTOP_SELECTARG1)},std::pair{D3DTSS_COLORARG1,DWORD(D3DTA_DIFFUSE)},std::pair{D3DTSS_ALPHAOP,DWORD(D3DTOP_SELECTARG1)},std::pair{D3DTSS_ALPHAARG1,DWORD(D3DTA_DIFFUSE)}})
        if(FAILED(device->SetTextureStageState(0,key,value)))return false;
    if(FAILED(device->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE)))return false;
    mesh.tint(style);
    return SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,static_cast<UINT>(mesh.vertices.size()/3),mesh.vertices.data(),sizeof(BoundaryVertex)));
}
}
