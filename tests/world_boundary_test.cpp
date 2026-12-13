#include "../src/native_host.cpp"
#include <gdiplus.h>
#include <cassert>
#include <iostream>
#include <vector>

HRESULT __cdecl FTools_Initialize(const FToolsInit*){return E_FAIL;}
HRESULT __cdecl FTools_ConnectSource(const FToolsSourceOptions*){return E_FAIL;}
void __cdecl FTools_Shutdown(){}
void __cdecl FTools_Render(){}
void __cdecl FTools_BeforeReset(){}
void __cdecl FTools_AfterReset(){}
uint32_t __cdecl FTools_GetState(){return 0;}

namespace {
ftools::LeashProjection camera;
ftools::BoundaryMesh mesh;
float margin=120;
unsigned callbacks=0,draws=0;
bool armed=true;
bool visitedShop=false;
}
namespace ftools {
bool gameSkinWanted() noexcept{return false;}
void applyNativeGameSkin(IDirect3DDevice9*,GameSkinDrawState&,const void*,unsigned,unsigned) noexcept{}
bool worldBoundaryWanted() noexcept{return armed;}
bool visitedShopTintWanted() noexcept{return visitedShop;}
bool isVisitedShopDraw(const source::ShopDrawOrigin& origin) noexcept {
    return visitedShop && origin.primitiveCount==1 && origin.stackLimit<origin.stackBase;
}
bool renderNativeWorldBoundary(IDirect3DDevice9* device,const D3DMATRIX& projection) noexcept {
    ++callbacks;auto current=camera;if(!boundaryWorldContext(device,current,projection))return false;
    if(!drawWorldBoundary(device,mesh,current,boundaryStyle(margin,25,1,.85f,false,0)))return false;
    ++draws;return true;
}
}
struct Vertex {float x,y,z;DWORD color;};
struct ScreenVertex {float x,y,z,w;DWORD color;};
struct FontVertex {float x,y,z,w;DWORD color;float u,v;};
void sceneState(IDirect3DDevice9* device) {
    device->SetVertexShader(nullptr);device->SetPixelShader(nullptr);device->SetTexture(0,nullptr);
    device->SetRenderState(D3DRS_LIGHTING,FALSE);device->SetRenderState(D3DRS_FOGENABLE,FALSE);device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    device->SetRenderState(D3DRS_ZENABLE,TRUE);device->SetRenderState(D3DRS_ZWRITEENABLE,TRUE);device->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);device->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);device->SetRenderState(D3DRS_DEPTHBIAS,0);device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS,0);
    device->SetRenderState(D3DRS_COLORWRITEENABLE,15);device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
    device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);device->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    D3DMATRIX identity{};for(unsigned i=0;i<4;++i)identity.m[i][i]=1;D3DMATRIX view{},projection{};
    std::memcpy(&view,camera.view.data(),sizeof view);std::memcpy(&projection,camera.projection.data(),sizeof projection);
    device->SetTransform(D3DTS_WORLD,&identity);device->SetTransform(D3DTS_VIEW,&view);device->SetTransform(D3DTS_PROJECTION,&projection);
    const D3DVIEWPORT9 viewport{0,0,640,480,0,1};device->SetViewport(&viewport);device->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE);
}
std::vector<DWORD> pixels(IDirect3DDevice9* device) {
    IDirect3DSurface9 *source=nullptr,*copy=nullptr;assert(SUCCEEDED(device->GetRenderTarget(0,&source)));D3DSURFACE_DESC desc{};assert(SUCCEEDED(source->GetDesc(&desc)));
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)));
    assert(SUCCEEDED(device->GetRenderTargetData(source,copy)));D3DLOCKED_RECT lock{};assert(SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
    std::vector<DWORD> out(desc.Width*desc.Height);for(unsigned y=0;y<desc.Height;++y)std::memcpy(out.data()+y*desc.Width,static_cast<const char*>(lock.pBits)+y*lock.Pitch,desc.Width*4);
    copy->UnlockRect();copy->Release();source->Release();return out;
}
void save(const std::filesystem::path& path,const std::vector<DWORD>& values) {
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    Gdiplus::Bitmap image(640,480,640*4,PixelFormat32bppRGB,reinterpret_cast<BYTE*>(const_cast<DWORD*>(values.data())));assert(image.Save(path.c_str(),&png,nullptr)==Gdiplus::Ok);
}
void shopTint(IDirect3DDevice9* device) {
    worldWanted=false;
    sceneState(device);
    assert(SUCCEEDED(device->SetRenderState(D3DRS_ZENABLE,FALSE)));
    assert(SUCCEEDED(device->SetRenderState(D3DRS_TEXTUREFACTOR,0xff317429)));
    assert(SUCCEEDED(device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1)));
    constexpr DWORD red=0xffe02020;
    const FontVertex vertices[]{{16,16,0,1,red,0,0},{16,80,0,1,red,0,1},{80,16,0,1,red,1,0}};
    IDirect3DVertexBuffer9* buffer=nullptr;
    assert(SUCCEEDED(device->CreateVertexBuffer(sizeof vertices,0,0,D3DPOOL_MANAGED,&buffer,nullptr)));
    void* surface=nullptr;
    assert(SUCCEEDED(buffer->Lock(0,0,&surface,0)));
    std::memcpy(surface,vertices,sizeof vertices);
    assert(SUCCEEDED(buffer->Unlock()));
    assert(SUCCEEDED(device->SetStreamSource(0,buffer,0,sizeof(FontVertex))));
    shopTintWanted=true;
    for(const bool viewed:{false,true,false}) {
        visitedShop=viewed;
        assert(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xffeeeeee,1,0)));
        assert(SUCCEEDED(device->BeginScene()));
        assert(SUCCEEDED(device->DrawPrimitive(D3DPT_TRIANGLELIST,0,1)));
        assert(SUCCEEDED(device->EndScene()));
        const auto color=pixels(device)[22*640+22]&0xffffff;
        assert(color==(viewed ? 0x008000u : red&0xffffff));
        DWORD factor=0,argument=0;
        assert(SUCCEEDED(device->GetRenderState(D3DRS_TEXTUREFACTOR,&factor)) && factor==0xff317429);
        assert(SUCCEEDED(device->GetTextureStageState(0,D3DTSS_COLORARG1,&argument)) && argument==D3DTA_DIFFUSE);
    }
    shopTintWanted=false;
    device->SetStreamSource(0,nullptr,0,0);
    buffer->Release();
}
int main(int argc,char** argv) {
    assert(argc==2);const auto output=std::filesystem::path(argv[1]);std::filesystem::create_directories(output);
    ftools::WorldPass gate;gate.begin();gate.perspective=gate.depth=gate.writes=true;assert(!gate.candidate());gate.drawn();assert(gate.candidate());gate.handled=true;assert(!gate.candidate());gate.frame();assert(!gate.candidate());
    gate.begin();gate.drawn();assert(gate.candidate());gate.clear(false,true);assert(!gate.candidate());gate.depth=false;gate.drawn();assert(!gate.candidate());gate.depth=true;gate.drawn();gate.end();assert(!gate.candidate());
    ftools::LeashFrame frame;frame.available=true;frame.count=1;frame.mobs[0]={1,1,{0,0},{0,0},0,true};
    auto flat=[](ftools::LeashPoint,float& y){y=0;return true;};const auto contour=ftools::groundContour(frame,6,flat);mesh.update(contour,.7f,flat);assert(!mesh.vertices.empty());
    float minimum=1e6f,maximum=-1e6f;for(const auto& vertex:mesh.vertices){assert(std::isfinite(vertex.x)&&std::isfinite(vertex.y)&&std::isfinite(vertex.z));minimum=std::min(minimum,vertex.y);maximum=std::max(maximum,vertex.y);}assert(std::abs(minimum-.035f)<.0001f && minimum==maximum);
    assert(mesh.vertices.size()<=ftools::BoundaryMesh::MaxVertices);
    mesh.update(contour,1.2f,flat);assert(!mesh.vertices.empty() && mesh.vertices.size()<=ftools::BoundaryMesh::MaxVertices);mesh.update(contour,.7f,flat);
    ftools::BoundaryMesh sloped;auto hill=[](ftools::LeashPoint p,float& y){y=p.x*p.x*.05f+p.z*.03f;return true;};sloped.update(ftools::groundContour(frame,6,hill),.7f,hill);
    for(const auto& v:sloped.vertices)assert(std::abs(v.y-(v.x*v.x*.05f+v.z*.03f+.035f))<.0001f);
    ftools::BoundaryMesh gaps;gaps.update(contour,.7f,[](ftools::LeashPoint p,float& y){y=0;return p.x>0;});assert(gaps.incomplete && !gaps.vertices.empty() && gaps.vertices.size()<mesh.vertices.size());
    ftools::GroundContour separated;separated.available=true;separated.incomplete=true;separated.count=2;separated.segments[0]={{0,0},{10,0},0,0};separated.segments[1]={{100,0},{110,0},0,0};
    ftools::BoundaryMesh broken;broken.update(separated,.7f,flat);assert(broken.incomplete);
    for(std::size_t i=0;i<broken.vertices.size();i+=3){const auto a=broken.vertices[i].x,b=broken.vertices[i+1].x,c=broken.vertices[i+2].x;assert(std::max({a,b,c})-std::min({a,b,c})<20);}
    for(const auto& vertex:broken.vertices)assert(vertex.z>=-.21f && vertex.z<=.60f);
    ftools::GroundContour dense;dense.available=true;dense.count=dense.segments.size();
    for(unsigned i=0;i<dense.count;++i){const float a=float(i)*6.2831853f/dense.count,b=float(i+1)*6.2831853f/dense.count;dense.segments[i]={{120*std::cos(a),120*std::sin(a)},{120*std::cos(b),120*std::sin(b)},0,0};}
    ftools::BoundaryMesh bounded;bounded.update(dense,.15f,flat);assert(bounded.vertices.size()==ftools::BoundaryMesh::MaxVertices);
    const auto green=ftools::boundaryStyle(120,25,1,.7f,false,0),red=ftools::boundaryStyle(0,25,1,.7f,false,0);assert(green.green>green.red && red.red>red.green);
    mesh.tint(green);const auto original=mesh.vertices;mesh.tint(ftools::boundaryStyle(120,25,1,.7f,false,100));for(unsigned i=0;i<original.size();++i)assert(original[i].color==mesh.vertices[i].color);
    mesh.tint(ftools::boundaryStyle(120,25,1,.7f,true,3));bool changed=false;for(unsigned i=0;i<original.size();++i)changed|=original[i].color!=mesh.vertices[i].color;assert(changed);
    const auto window=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,640,480,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);assert(window);
    auto* api=Direct3DCreate9(D3D_SDK_VERSION);assert(api);D3DPRESENT_PARAMETERS pp{};pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;pp.BackBufferWidth=640;pp.BackBufferHeight=480;pp.BackBufferFormat=D3DFMT_A8R8G8B8;pp.EnableAutoDepthStencil=TRUE;pp.AutoDepthStencilFormat=D3DFMT_D24S8;
    IDirect3DDevice9* device=nullptr;assert(SUCCEEDED(api->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&device)));
    ULONG_PTR token;Gdiplus::GdiplusStartupInput gdiplus;assert(Gdiplus::GdiplusStartup(&token,&gdiplus,nullptr)==Gdiplus::Ok);
    const float c=20/std::hypot(12.f,20.f),s=12/std::hypot(12.f,20.f),depth=std::hypot(12.f,20.f),q=100/99.5f;
    camera.view={1,0,0,0,0,c,-s,0,0,s,c,0,0,0,depth,1};camera.projection={1.6f/(640.f/480),0,0,0,0,1.6f,0,0,0,0,q,1,0,0,-.5f*q,0};camera.width=camera.outputWidth=640;camera.height=camera.outputHeight=480;camera.available=true;
    assert(installDevicePresentation(device));worldWanted=true;worldThread=GetCurrentThreadId();
    auto drawScene=[&] {
        sceneState(device);assert(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff17252a,1,0)));assert(SUCCEEDED(device->BeginScene()));
        const DWORD floor=0xff354b36,box=0xff735032;
        const Vertex ground[]{{-20,0,-12,floor},{-20,0,25,floor},{20,0,25,floor},{-20,0,-12,floor},{20,0,25,floor},{20,0,-12,floor}};
        assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,2,ground,sizeof(Vertex))));
        const Vertex wall[]{{-1.8f,0,-1,box},{-1.8f,5,-1,box},{1.8f,5,-1,box},{-1.8f,0,-1,box},{1.8f,5,-1,box},{1.8f,0,-1,box}};
        assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,2,wall,sizeof(Vertex))));
    };
    drawScene();insideWorld=true;const auto baseline=pixels(device);insideWorld=false;assert(draws==0 && worldPass.candidate());
    IDirect3DVertexBuffer9* sentinel=nullptr;assert(SUCCEEDED(device->CreateVertexBuffer(128,0,D3DFVF_XYZ|D3DFVF_DIFFUSE,D3DPOOL_MANAGED,&sentinel,nullptr)));device->SetStreamSource(0,sentinel,0,sizeof(Vertex));
    D3DMATRIX before{};device->GetTransform(D3DTS_WORLD,&before);before.m[3][0]=.25f;device->SetTransform(D3DTS_WORLD,&before);
    assert(SUCCEEDED(device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE)));assert(draws==1 && callbacks==1);
    D3DMATRIX after{};device->GetTransform(D3DTS_WORLD,&after);assert(std::memcmp(&before,&after,sizeof before)==0);
    IDirect3DVertexBuffer9* restored=nullptr;UINT offset=0,stride=0;device->GetStreamSource(0,&restored,&offset,&stride);assert(restored==sentinel && stride==sizeof(Vertex));restored->Release();
    DWORD state=0;device->GetRenderState(D3DRS_ZWRITEENABLE,&state);assert(state==TRUE);device->GetRenderState(D3DRS_ALPHABLENDENABLE,&state);assert(state==FALSE);device->GetRenderState(D3DRS_DEPTHBIAS,&state);assert(state==0);
    assert(SUCCEEDED(device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE)));assert(draws==1);
    device->SetRenderState(D3DRS_ZENABLE,FALSE);const ScreenVertex hud[]{{0,0,0,1,0xff2040c0},{0,28,0,1,0xff2040c0},{28,28,0,1,0xff2040c0},{0,0,0,1,0xff2040c0},{28,28,0,1,0xff2040c0},{28,0,0,1,0xff2040c0}};
    device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,2,hud,sizeof(ScreenVertex));device->EndScene();const auto result=pixels(device);
    unsigned floorChanged=0,boxChanged=0;for(unsigned i=0;i<result.size();++i){if((baseline[i]&0xffffff)==0x354b36 && result[i]!=baseline[i])++floorChanged;if((baseline[i]&0xffffff)==0x735032 && result[i]!=baseline[i])++boxChanged;}
    assert(floorChanged>300 && boxChanged==0 && (result[10*640+10]&0xffffff)==0x2040c0);save(output/L"world-green.png",result);
    std::cout<<"Native world ribbon: "<<floorChanged<<" ground pixels, zero occluder leaks, HUD above effect\n";
    for(auto item:std::array{std::pair{25.f,L"world-amber.png"},std::pair{0.f,L"world-red.png"}}){worldPass.frame();margin=item.first;drawScene();device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);device->EndScene();save(output/item.second,pixels(device));}
    worldPass.frame();insidePresent=true;drawScene();device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);device->EndScene();insidePresent=false;assert(draws==3);
    worldPass.frame();drawScene();D3DVIEWPORT9 small{0,0,320,240,0,1};device->SetViewport(&small);device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);assert(draws==3);
    D3DVIEWPORT9 full{0,0,640,480,0,1};device->SetViewport(&full);device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);assert(draws==4);device->EndScene();
    worldPass.frame();drawScene();IDirect3DSurface9* savedDepth=nullptr;device->GetDepthStencilSurface(&savedDepth);insideWorld=true;device->SetDepthStencilSurface(nullptr);insideWorld=false;device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);assert(draws==4);device->SetDepthStencilSurface(savedDepth);savedDepth->Release();device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);assert(draws==5);device->EndScene();
    device->SetStreamSource(0,nullptr,0,0);sentinel->Release();worldPass.frame();assert(SUCCEEDED(device->Reset(&pp)));drawScene();device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);assert(draws==6);device->EndScene();
    worldPass.frame();drawScene();device->EndScene();assert(draws==7);
    worldPass.frame();drawScene();device->SetRenderState(D3DRS_ZENABLE,FALSE);assert(draws==8);device->EndScene();
    worldPass.frame();drawScene();device->GetDepthStencilSurface(&savedDepth);device->SetDepthStencilSurface(nullptr);assert(draws==9);device->SetDepthStencilSurface(savedDepth);savedDepth->Release();device->EndScene();
    worldPass.frame();drawScene();IDirect3DSurface9 *oldTarget=nullptr,*otherTarget=nullptr;device->GetRenderTarget(0,&oldTarget);assert(SUCCEEDED(device->CreateRenderTarget(640,480,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&otherTarget,nullptr)));device->SetRenderTarget(0,otherTarget);assert(draws==10);device->SetRenderTarget(0,oldTarget);otherTarget->Release();oldTarget->Release();device->EndScene();

    // Some angles show more world effects and the scene ends with Z writes disabled.
    const auto originalView=camera.view;
    for(float yaw:{-.6f,0.f,.6f}) {
        const float x=std::cos(yaw),z=std::sin(yaw);
        camera.view={x,-s*z,c*z,0,0,c,-s,0,-z,-s*x,c*x,0,0,0,depth,1};
        worldPass.frame();
        drawScene();
        assert(SUCCEEDED(device->SetRenderState(D3DRS_ZWRITEENABLE,FALSE)));
        const auto beforeEffect=pixels(device);
        const auto previousDraws=draws;
        assert(SUCCEEDED(device->EndScene()));
        assert(draws==previousDraws+1);
        const auto afterEffect=pixels(device);
        unsigned changedFloor=0;
        for(std::size_t i=0;i<beforeEffect.size();++i) {
            const auto rgb=beforeEffect[i]&0xffffff;
            if(rgb==0x354b36 && beforeEffect[i]!=afterEffect[i])++changedFloor;
            if(rgb==0x735032)assert(beforeEffect[i]==afterEffect[i]);
        }
        assert(changedFloor>300);
    }
    camera.view=originalView;
    shopTint(device);

    deviceTable.restore();chainTable.restore();if(mainChain){mainChain->Release();mainChain=nullptr;}worldWanted=false;device->Release();api->Release();DestroyWindow(window);Gdiplus::GdiplusShutdown(token);
    std::cout<<"World phase gating, one draw, offscreen rejection, additive colors, pulse, depth, state and stream restoration passed\n";
}
