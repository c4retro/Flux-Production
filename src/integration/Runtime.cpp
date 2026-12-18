#include "Shared/Interfaces/IntegrationApi.h"
#include "Shared/Interfaces/FluxApi.h"
#include "Shared/Windows/Support.h"
#include "Flux_DLL/src/input/KeyGate.h"
#include "Flux_DLL/src/menu/MenuModel.h"
#include "SessionRelease.h"
#include "DxgiMethods.h"
#include "Flux_DLL/src/features/movement/BunnyHop.h"
#include "Flux_DLL/src/features/aiming/diagnostics/AimBoneSemanticProbe.h"
#include "Flux_DLL/src/features/aiming/Aimbot.h"
#include "Flux_DLL/src/features/aiming/NoSpreadCvar.h"
#include "Flux_DLL/src/features/aiming/diagnostics/AimVisibilityProbe.h"
#include "Flux_DLL/src/features/aiming/diagnostics/AimGameModeProbe.h"
#include "src/game/WindowsGameContext.h"
#include "src/game/OffsetManager.h"
#include "src/integration/ShutdownShortcut.h"
#include "third_party/minhook/include/MinHook.h"
#include <d3d11_1.h>
#include <dxgi1_4.h>
#include <shellapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <array>
#include <cstring>
#include <mutex>
#include <set>

extern "C" FluxResult FLUX_CALL FluxGetApi(std::uint32_t,FluxApiV1*) noexcept;
namespace {
using Microsoft::WRL::ComPtr;
using Present=HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT);
using Present1=HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain1*,UINT,UINT,const DXGI_PRESENT_PARAMETERS*);
using Resize=HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT,UINT,DXGI_FORMAT,UINT);
using Resize1=HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain3*,UINT,UINT,UINT,DXGI_FORMAT,UINT,const UINT*,IUnknown* const*);
struct Runtime;
std::atomic<Runtime*> current{nullptr};
std::atomic<bool> starting{false};
thread_local bool inPresent=false;
Present originalPresent=nullptr;Present1 originalPresent1=nullptr;Resize originalResize=nullptr;Resize1 originalResize1=nullptr;
HRESULT STDMETHODCALLTYPE presentHook(IDXGISwapChain*,UINT,UINT);
HRESULT STDMETHODCALLTYPE present1Hook(IDXGISwapChain1*,UINT,UINT,const DXGI_PRESENT_PARAMETERS*);
HRESULT STDMETHODCALLTYPE resizeHook(IDXGISwapChain*,UINT,UINT,UINT,DXGI_FORMAT,UINT);
HRESULT STDMETHODCALLTYPE resize1Hook(IDXGISwapChain3*,UINT,UINT,UINT,DXGI_FORMAT,UINT,const UINT*,IUnknown* const*);
LRESULT CALLBACK inputWindowProc(HWND,UINT,WPARAM,LPARAM);

void checkHook(MH_STATUS result,const char* operation){if(result!=MH_OK)throw std::runtime_error(std::string(operation)+": "+MH_StatusToString(result));}
template<class Function> void createHook(void* address,Function hook,Function& original){
    void* detour=nullptr;static_assert(sizeof(detour)==sizeof(hook));std::memcpy(&detour,&hook,sizeof(detour));
    void* trampoline=nullptr;checkHook(MH_CreateHook(address,detour,&trampoline),"MH_CreateHook");std::memcpy(&original,&trampoline,sizeof(original));
    if(!trampoline)throw std::runtime_error("hook library returned an empty trampoline");
}
bool executableDxgi(void* address){
    MEMORY_BASIC_INFORMATION info{};if(!address||!VirtualQuery(address,&info,sizeof(info))||info.State!=MEM_COMMIT||info.Protect&(PAGE_GUARD|PAGE_NOACCESS))return false;
    const auto p=info.Protect&0xff;if(p!=PAGE_EXECUTE&&p!=PAGE_EXECUTE_READ&&p!=PAGE_EXECUTE_READWRITE&&p!=PAGE_EXECUTE_WRITECOPY)return false;
    HMODULE owner=nullptr;if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(address),&owner))return false;
    wchar_t path[32768]{};if(!GetModuleFileNameW(owner,path,32768))return false;
    const auto name=std::filesystem::path(path).filename().wstring();return _wcsicmp(name.c_str(),L"dxgi.dll")==0;
}
struct Probe {
    HWND window=nullptr;ATOM klass=0;ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;ComPtr<IDXGISwapChain> chain;
    ~Probe(){chain.Reset();if(context){context->ClearState();context->Flush();}context.Reset();device.Reset();if(window)DestroyWindow(window);if(klass)UnregisterClassW(MAKEINTATOM(klass),GetModuleHandleW(nullptr));}
    FluxDxgiMethods methods(){
        WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.lpfnWndProc=DefWindowProcW;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"Flux.Private.DxgiProbe.v2";
        klass=RegisterClassExW(&wc);if(!klass)throw std::runtime_error(flux::win::win32Error("register DXGI probe",GetLastError()));
        window=CreateWindowExW(0,MAKEINTATOM(klass),L"",WS_OVERLAPPEDWINDOW,0,0,64,64,nullptr,nullptr,wc.hInstance,nullptr);
        if(!window)throw std::runtime_error(flux::win::win32Error("create hidden DXGI probe",GetLastError()));
        DXGI_SWAP_CHAIN_DESC desc{};desc.BufferCount=2;desc.BufferDesc.Width=64;desc.BufferDesc.Height=64;desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.OutputWindow=window;desc.SampleDesc.Count=1;desc.Windowed=TRUE;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        D3D_FEATURE_LEVEL level{},wanted=D3D_FEATURE_LEVEL_11_0;
        flux::win::checkHr(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,&wanted,1,D3D11_SDK_VERSION,&desc,&chain,&device,&level,&context),"DXGI probe device");
        ComPtr<IDXGISwapChain1> one;ComPtr<IDXGISwapChain3> three;
        flux::win::checkHr(chain.As(&one),"probe IDXGISwapChain1");flux::win::checkHr(chain.As(&three),"probe IDXGISwapChain3");
        FluxDxgiMethods result{};if(!FluxGetDxgiMethods(chain.Get(),one.Get(),three.Get(),&result))throw std::runtime_error("DXGI SDK method discovery failed");
        const std::set<void*> methods{result.present,result.present1,result.resize,result.resize1};
        if(methods.size()!=4)throw std::runtime_error("DXGI method aliases unsupported");
        for(auto method:methods)if(!executableDxgi(method))throw std::runtime_error("DXGI callback is not executable code in dxgi.dll");
        return result;
    }
};
struct Runtime {
    FluxBootstrapV2 request;
    flux::win::Logger log;
    flux::win::UniqueHandle stop,worker,rendererEvent,frameEvent,stoppedEvent,failedEvent;
    std::atomic<unsigned> calls{0};std::atomic<bool> stopping{false},firstFrame{false},rendererEverReady{false};
    std::mutex renderMutex;
    FluxApiV1 api{};FluxHandle session=nullptr;DWORD renderThread=0;
    IDXGISwapChain* chainIdentity=nullptr;
    ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11Device1> device1;ComPtr<ID3D11DeviceContext1> context1;
    ComPtr<ID3DDeviceContextState> cleanState;ComPtr<ID3D11RenderTargetView> target;
    std::uint32_t targetWidth=0,targetHeight=0;
    flux::KeyGate keys;flux::BunnyHop bunnyHop;
    flux::features::aim::Aimbot aimbot;
    flux::features::aim::NoSpreadCvar noSpread;
    bool hadFocus=false;bool aimProbeHotkeyHeld=false;bool visibilityProbeHotkeyHeld=false;
    bool modeProbeHotkeyHeld=false;bool shotTimelineHotkeyHeld=false;
    bool shotTimelineEnabled=false;bool hooksInitialized=false;FluxDxgiMethods methods{};
    std::atomic<bool> captureGameInput{false};
    std::atomic<bool> noSpreadRequested{false};
    HWND inputWindow=nullptr;WNDPROC originalWindowProc=nullptr;bool inputCaptureInstalled=false;
    unsigned deviceLosses=0;
    static flux::win::UniqueHandle event(const wchar_t* name){if(!*name)return {};flux::win::UniqueHandle e(OpenEventW(EVENT_MODIFY_STATE,FALSE,name));if(!e)throw std::runtime_error(flux::win::win32Error("open integration event",GetLastError()));return e;}
    explicit Runtime(const FluxBootstrapV2& r):
        request(r),
        bunnyHop(std::filesystem::path(r.settings_path).parent_path()/L"offsets.json"),
        aimbot(std::filesystem::path(r.settings_path).parent_path()/L"offsets.json"),
        noSpread(std::filesystem::path(r.settings_path).parent_path()/L"offsets.json"){
        log.open(flux::win::appDirectory()/L"logs","integration");stop.reset(CreateEventW(nullptr,TRUE,FALSE,nullptr));if(!stop)throw std::runtime_error("create stop event failed");
        rendererEvent=event(r.renderer_event);frameEvent=event(r.frame_event);stoppedEvent=event(r.stopped_event);failedEvent=event(r.failed_event);
        api.struct_size=sizeof(api);if(FluxGetApi(FLUX_API_VERSION,&api)!=FluxResult::Ok)throw std::runtime_error("integration API v1 unavailable");
    }
    void signal(HANDLE e){if(e&&!SetEvent(e))throw std::runtime_error(flux::win::win32Error("SetEvent(integration status)",GetLastError()));}
    void check(FluxResult result,const char* operation){if(result==FluxResult::Ok)return;char error[512]{};api.last_error(error,sizeof(error));throw std::runtime_error(std::string(operation)+": "+error);}
    void requestStop() noexcept{if(!stopping.exchange(true))SetEvent(stop.get());}
    void releaseTarget() noexcept{target.Reset();cleanState.Reset();targetWidth=targetHeight=0;}
    void releaseGraphics(){releaseTarget();if(session)check(api.detach_graphics(session),"detach integration graphics");context1.Reset();device1.Reset();context.Reset();device.Reset();chainIdentity=nullptr;}
    LRESULT windowMessage(HWND window,UINT message,WPARAM wParam,LPARAM lParam) noexcept {
        const bool keyMessage=message==WM_KEYDOWN||message==WM_KEYUP||message==WM_SYSKEYDOWN||message==WM_SYSKEYUP;
        // Insert belongs to FLUX even while the menu is closed. Do not let the
        // game bind react to the same key that opens/closes the menu.
        if(keyMessage && (wParam==VK_INSERT || wParam==VK_F6 || wParam==VK_F7 ||
                          wParam==VK_F8 || wParam==VK_F10))return 0;

        if(captureGameInput.load(std::memory_order_acquire)) {
            switch(message) {
            case WM_INPUT:
                // WM_INPUT with RIM_INPUT requires DefWindowProc cleanup. Calling
                // the original game WndProc here would also deliver the raw event.
                return DefWindowProcW(window,message,wParam,lParam);
            case WM_KEYDOWN:case WM_KEYUP:case WM_SYSKEYDOWN:case WM_SYSKEYUP:
            case WM_CHAR:case WM_SYSCHAR:case WM_UNICHAR:
            case WM_MOUSEMOVE:
            case WM_LBUTTONDOWN:case WM_LBUTTONUP:case WM_LBUTTONDBLCLK:
            case WM_RBUTTONDOWN:case WM_RBUTTONUP:case WM_RBUTTONDBLCLK:
            case WM_MBUTTONDOWN:case WM_MBUTTONUP:case WM_MBUTTONDBLCLK:
            case WM_XBUTTONDOWN:case WM_XBUTTONUP:case WM_XBUTTONDBLCLK:
            case WM_MOUSEWHEEL:case WM_MOUSEHWHEEL:
                return 0;
            default:
                break;
            }
        }
        return originalWindowProc
            ? CallWindowProcW(originalWindowProc,window,message,wParam,lParam)
            : DefWindowProcW(window,message,wParam,lParam);
    }
    void installInputCapture(){
        if(inputCaptureInstalled)return;
        inputWindow=reinterpret_cast<HWND>(request.window);
        if(!IsWindow(inputWindow))throw std::runtime_error("menu input capture window is invalid");

        SetLastError(ERROR_SUCCESS);
        const auto previous=GetWindowLongPtrW(inputWindow,GWLP_WNDPROC);
        if(!previous && GetLastError()!=ERROR_SUCCESS)
            throw std::runtime_error(flux::win::win32Error("read game window procedure",GetLastError()));
        originalWindowProc=reinterpret_cast<WNDPROC>(previous);

        SetLastError(ERROR_SUCCESS);
        const auto replaced=SetWindowLongPtrW(inputWindow,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(&inputWindowProc));
        if(!replaced && GetLastError()!=ERROR_SUCCESS) {
            originalWindowProc=nullptr;inputWindow=nullptr;
            throw std::runtime_error(flux::win::win32Error("install menu input capture",GetLastError()));
        }
        inputCaptureInstalled=true;
        log.write("menu input capture installed; gameplay input is consumed only while menu is visible");
    }
    void restoreInputCapture() noexcept {
        captureGameInput.store(false,std::memory_order_release);
        if(!inputCaptureInstalled||!inputWindow||!originalWindowProc)return;
        const auto ours=reinterpret_cast<LONG_PTR>(&inputWindowProc);
        SetLastError(ERROR_SUCCESS);
        const auto currentProc=GetWindowLongPtrW(inputWindow,GWLP_WNDPROC);
        if(currentProc==ours)
            SetWindowLongPtrW(inputWindow,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(originalWindowProc));
        inputCaptureInstalled=false;inputWindow=nullptr;originalWindowProc=nullptr;
    }
    void input(){
        const HWND window=reinterpret_cast<HWND>(request.window);const bool focused=GetForegroundWindow()==window;
        // Do not poll VK_END: NumPad 1 sends VK_END when Num Lock is off.
        // Only Ctrl+Shift+F12 may request an intentional integration shutdown.
        constexpr std::array<int,6> codes{VK_INSERT,VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_RETURN};
        // NumPad 8/2/4/6 navigate with Num Lock on; with it off, Windows
        // already reports their navigation equivalents as VK_UP/DOWN/LEFT/RIGHT.
        constexpr std::array<int,6> numpad{0,VK_NUMPAD8,VK_NUMPAD2,VK_NUMPAD4,VK_NUMPAD6,0};
        // Modal keys include the Delete key for immediately removing the selected
        // Load Profile entry. Delete stays edge-only, preventing held-key mass deletion.
        // Modal keys are tracked even when no popup is open, so focus transitions
        // cannot turn a previously held Backspace into accidental deletion.
        constexpr std::array<int,40> modalCodes{VK_ESCAPE,VK_BACK,VK_SPACE,
            'A','B','C','D','E','F','G','H','I','J','K','L','M','N','O','P','Q','R','S','T','U','V','W','X','Y','Z',
            '0','1','2','3','4','5','6','7','8','9',VK_DELETE};
        const auto down=[](int vk){return (GetAsyncKeyState(vk)&0x8000)!=0;};
        const auto navigationDown=[&](std::size_t i){return down(codes[i])||(numpad[i]!=0&&down(numpad[i]));};
        const auto quitChord=[&]{return flux::shutdownShortcutActive(down(VK_CONTROL),down(VK_SHIFT),down(VK_F12));};
        if(!focused){captureGameInput.store(false,std::memory_order_release);bunnyHop.reset();keys.reset();
            aimProbeHotkeyHeld=false;visibilityProbeHotkeyHeld=false;modeProbeHotkeyHeld=false;
            shotTimelineHotkeyHeld=false;hadFocus=false;return;}
        if(!hadFocus){
            keys.reset();
            for(std::size_t i=0;i<codes.size();++i)if(navigationDown(i))keys.prime(static_cast<flux::Key>(i));
            // Focus gain cannot turn an already-held chord into a fresh press.
            if(quitChord())keys.prime(flux::Key::End);
            for(std::size_t i=0;i<modalCodes.size();++i)
                if(down(modalCodes[i]))keys.prime(static_cast<flux::Key>(static_cast<std::size_t>(flux::Key::Escape)+i));
            FluxStateV1 focusState{};focusState.struct_size=sizeof(focusState);check(api.get_state(session,&focusState),"focus input state");
            captureGameInput.store(focusState.visible!=0,std::memory_order_release);
            aimProbeHotkeyHeld=down(VK_F6);
            visibilityProbeHotkeyHeld=down(VK_F7);
            modeProbeHotkeyHeld=down(VK_F8);
            shotTimelineHotkeyHeld=down(VK_F10);
            bunnyHop.reset();hadFocus=true;return;
        }
        const bool probeKeyDown=down(VK_F6);
        if(!probeKeyDown) {
            aimProbeHotkeyHeld=false;
        } else if(!aimProbeHotkeyHeld) {
            aimProbeHotkeyHeld=true;
            const bool next=!flux::features::aim::aimBoneSemanticProbeEnabled();
            flux::features::aim::setAimBoneSemanticProbeEnabled(next);
            log.write(next ? "Aim bone semantic probe enabled by F6"
                           : "Aim bone semantic probe disabled by F6");
        }
        const bool visibilityKeyDown=down(VK_F7);
        if(!visibilityKeyDown) {
            visibilityProbeHotkeyHeld=false;
        } else if(!visibilityProbeHotkeyHeld) {
            visibilityProbeHotkeyHeld=true;
            const bool next=!flux::features::aim::aimVisibilityProbeEnabled();
            flux::features::aim::setAimVisibilityProbeEnabled(next);
            log.write(next ? "Aim visibility probe enabled by F7"
                           : "Aim visibility probe disabled by F7");
        }
        const bool modeKeyDown=down(VK_F8);
        if(!modeKeyDown) {
            modeProbeHotkeyHeld=false;
        } else if(!modeProbeHotkeyHeld) {
            modeProbeHotkeyHeld=true;
            const bool next=!flux::features::aim::aimGameModeProbeEnabled();
            flux::features::aim::setAimGameModeProbeEnabled(next);
            log.write(next ? "Aim game-mode probe enabled by F8"
                           : "Aim game-mode probe disabled by F8");
        }
        const bool shotTimelineKeyDown=down(VK_F10);
        if(!shotTimelineKeyDown) {
            shotTimelineHotkeyHeld=false;
        } else if(!shotTimelineHotkeyHeld) {
            shotTimelineHotkeyHeld=true;
            shotTimelineEnabled=!shotTimelineEnabled;
            aimbot.setShotTimelineEnabled(shotTimelineEnabled);
            log.write(
                shotTimelineEnabled
                    ? "Aim shot timeline enabled by F10"
                    : "Aim shot timeline disabled by F10");
        }
        for(std::size_t i=0;i<codes.size();++i){
            const auto key=static_cast<flux::Key>(i);
            if(!navigationDown(i)){keys.release(key);continue;}
            FluxStateV1 state{};state.struct_size=sizeof(state);check(api.get_state(session,&state),"input state");
            const bool edge=keys.press(key);bool repeat=false;
            // Numeric values should all support held Left/Right in UI test mode.
            // Boolean toggles and modal buttons remain edge-triggered.
            const auto& rows=flux::menuRows();
            const bool numericRow=state.selected_row<rows.size() && rows[state.selected_row].integer!=nullptr;
            if(state.visible&&(key==flux::Key::Up||key==flux::Key::Down||((key==flux::Key::Left||key==flux::Key::Right)&&numericRow)))
                repeat=keys.repeat(key);
            if(edge||repeat){const auto result=api.key_down(session,static_cast<FluxKey>(i));if(result!=FluxResult::IoError)check(result,"integration key");}
        }
        // The internal End action remains supported, but cannot come from VK_END
        // or NumPad 1. Require a deliberate, edge-triggered three-key chord.
        if(!quitChord())keys.release(flux::Key::End);
        else if(keys.press(flux::Key::End)){
            log.write("Intentional shutdown chord Ctrl+Shift+F12");
            requestStop(); // Also works while Save/Load dialog is open.
        }
        // Profile text stays edge-triggered except Backspace, which repeats
        // after a short hold with a bounded interval (one deletion per frame).
        // No OS hooks or global text capture.
        for(std::size_t i=0;i<modalCodes.size();++i){
            const auto key=static_cast<flux::Key>(static_cast<std::size_t>(flux::Key::Escape)+i);
            if(!down(modalCodes[i])){keys.release(key);continue;}
            const bool edge=keys.press(key);
            const bool repeat=key==flux::Key::Backspace && keys.repeat(key);
            if(edge||repeat) {const auto result=api.key_down(session,static_cast<FluxKey>(key));
                if(result!=FluxResult::IoError)check(result,"profile input");}
        }
        FluxStateV1 state{};state.struct_size=sizeof(state);check(api.get_state(session,&state),"shutdown state");
        captureGameInput.store(state.visible!=0,std::memory_order_release);
        // Do not call into ICvar from the Present/input callback. The worker
        // thread applies this request outside the render path.
        noSpreadRequested.store(false,std::memory_order_release);
        if(state.shutdown_requested) {captureGameInput.store(false,std::memory_order_release);bunnyHop.reset();requestStop();return;}
        // Aim activation is a persisted production choice. The menu still
        // fail-closes Aimbot while visible, so selecting LMB cannot make
        // menu interaction move the view. Plain CTRL is valid; the existing
        // Ctrl+Shift+F12 shutdown chord returns above before this tick.
        const bool aimKeyDown =
            state.aim_key==0 ? down(VK_LBUTTON) :
            state.aim_key==1 ? down(VK_MBUTTON) :
            state.aim_key==2 ? down(VK_CONTROL) :
            false;
        aimbot.tick(
            state.aim_enabled!=0,
            focused,
            state.visible!=0,
            aimKeyDown,
            state.settings.no_recoil!=0,
            state.settings.fov,
            state.aim_players,
            log);
        bunnyHop.tick(state.bunny_hop!=0,focused,state.visible!=0,down(VK_SPACE),GetTickCount64(),log);
    }
    bool draw(IDXGISwapChain* chain){
        if(stopping.load())return false;
        std::lock_guard lock(renderMutex);if(stopping.load())return false;
        if(renderThread&&renderThread!=GetCurrentThreadId())
            throw std::runtime_error("presentation thread changed; stopping adapter without moving live context work");
        // Cache DXGI identity and device on first confirmed attachment.
        // GetDesc/GetDevice are not needed on every Present callback.
        if(chainIdentity!=chain){
            DXGI_SWAP_CHAIN_DESC desc{};
            flux::win::checkHr(chain->GetDesc(&desc),"game swap-chain description");
            if(desc.OutputWindow!=reinterpret_cast<HWND>(request.window))return false;
            ComPtr<ID3D11Device> actual;
            flux::win::checkHr(chain->GetDevice(IID_PPV_ARGS(&actual)),"confirm game DX11 device");
            if(actual->GetCreationFlags()&D3D11_CREATE_DEVICE_SINGLETHREADED)
                throw std::runtime_error("single-threaded D3D11 device is unsupported by this teardown model");
            releaseGraphics();device=actual;device->GetImmediateContext(&context);
            flux::win::checkHr(device.As(&device1),"D3D11.1 device state isolation");
            flux::win::checkHr(context.As(&context1),"D3D11.1 context state isolation");
            if(!session){
                const FluxInitV1 init{sizeof(init),request.settings_path,nullptr};
                check(api.initialize(&init,&session),"initialize game menu");
                renderThread=GetCurrentThreadId();
                installInputCapture();
            }
            check(api.attach_graphics(session,device.Get(),context.Get()),"attach game renderer");
            chainIdentity=chain;
            log.write("renderer initialized; cached DXGI device/RTV and isolated D3D11.1 state");
            signal(rendererEvent.get());
            rendererEverReady.store(true, std::memory_order_release); // Rendering may be intentionally hidden.
        }
        input();if(stopping.load())return false;
        FluxStateV1 menu{};menu.struct_size=sizeof(menu);check(api.get_state(session,&menu),"menu visibility");
        if(!menu.visible && !menu.settings.box && !menu.skittles &&
           !flux::features::aim::aimBoneSemanticProbeEnabled() &&
           !flux::features::aim::aimVisibilityProbeEnabled() &&
           !flux::features::aim::aimGameModeProbeEnabled()) {
            if(!menu.no_flash && !menu.no_smoke) return false;
            // Visual suppressions need no backbuffer target. Tick the DLL with
            // nonzero dimensions and avoid the overlay/context-state path.
            check(api.render(session,1,1),"visual suppression tick");
            return false;
        }
        // Backbuffer and dimensions remain valid until ResizeBuffers or device
        // recreation. Resize hooks explicitly release target + cached dimensions.
        if(!target){
            ComPtr<ID3D11Texture2D> buffer;
            flux::win::checkHr(chain->GetBuffer(0,IID_PPV_ARGS(&buffer)),"game backbuffer");
            D3D11_TEXTURE2D_DESC dimensions{};buffer->GetDesc(&dimensions);
            flux::win::checkHr(device->CreateRenderTargetView(buffer.Get(),nullptr,&target),"game backbuffer RTV");
            targetWidth=dimensions.Width;targetHeight=dimensions.Height;
        }
        if(!cleanState){const auto level=device->GetFeatureLevel();flux::win::checkHr(device1->CreateDeviceContextState(0,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&cleanState),"CreateDeviceContextState");}
        struct StateScope{
            ID3D11DeviceContext1* context;ComPtr<ID3DDeviceContextState> original;
            StateScope(ID3D11DeviceContext1* c,ID3DDeviceContextState* clean):context(c){c->SwapDeviceContextState(clean,&original);if(!original)throw std::runtime_error("missing original D3D context state");}
            ~StateScope(){if(original)context->SwapDeviceContextState(original.Get(),nullptr);}
        } state(context1.Get(),cleanState.Get());
        ID3D11RenderTargetView* view=target.Get();context->OMSetRenderTargets(1,&view,nullptr);
        check(api.render(session,targetWidth,targetHeight),"game menu frame");
        // Confirm submission separately from DLL loading and renderer creation.
        return true;
    }
    void profileFrame(std::chrono::steady_clock::duration work,
                      std::chrono::steady_clock::duration present,bool rendered) noexcept {
        struct Window {
            std::uint64_t since=0,frames=0,drawn=0,totalWorkUs=0,totalPresentUs=0;
            std::uint64_t maxWorkUs=0,maxPresentUs=0;
        };
        // Each Present thread has its own counters; no cross-thread contention.
        thread_local Window stats;
        const auto micros=[](std::chrono::steady_clock::duration duration)->std::uint64_t {
            const auto us=std::chrono::duration_cast<std::chrono::microseconds>(duration).count();
            return us>0?static_cast<std::uint64_t>(us):0U;
        };
        const auto now=GetTickCount64();
        if(!stats.since)stats.since=now;
        ++stats.frames;
        if(rendered)++stats.drawn;
        const auto drawUs=micros(work),presentUs=micros(present);
        stats.totalWorkUs+=drawUs;stats.totalPresentUs+=presentUs;
        stats.maxWorkUs=(std::max)(stats.maxWorkUs,drawUs);
        stats.maxPresentUs=(std::max)(stats.maxPresentUs,presentUs);
        if(now>=stats.since&&now-stats.since>=5000&&stats.frames>=30){
            // Present time includes game VSync/waiting; not automatically a
            // FLUX GPU cost. Work time covers FLUX's callback before Present.
            try {
                log.write("PERF DX11 frames="+std::to_string(stats.frames)+
                          " overlay="+std::to_string(stats.drawn)+
                          " flux_avg_us="+std::to_string(stats.totalWorkUs/stats.frames)+
                          " flux_max_us="+std::to_string(stats.maxWorkUs)+
                          " present_avg_us="+std::to_string(stats.totalPresentUs/stats.frames)+
                          " present_max_us="+std::to_string(stats.maxPresentUs));
            } catch (...) {
                // Profiling must never terminate the game presentation callback.
            }
            stats={};stats.since=now;
        }
    }
    void presented(IDXGISwapChain* chain,HRESULT result,bool submitted){
        if(stopping.load()||result==DXGI_STATUS_OCCLUDED||result==DXGI_ERROR_WAS_STILL_DRAWING)return;
        std::lock_guard lock(renderMutex);
        if(chain!=chainIdentity)return;
        if(result==DXGI_ERROR_DEVICE_REMOVED||result==DXGI_ERROR_DEVICE_RESET){
            if(device)log.write(flux::win::hrError("target device lost",device->GetDeviceRemovedReason()));
            releaseGraphics();if(++deviceLosses>3)throw std::runtime_error("target device-loss recovery limit exceeded");
            log.write("private graphics released; waiting for replacement game swap chain/device");return;
        }
        flux::win::checkHr(result,"target Present");
        if(submitted&&session&&!firstFrame.exchange(true)){log.write("first successful menu frame presented in target window");signal(frameEvent.get());}
    }
    void resize(IDXGISwapChain* chain){std::lock_guard lock(renderMutex);if(chain==chainIdentity){releaseTarget();log.write("swap-chain resize: private backbuffer references released");}}
    void fail(const char* message) noexcept{log.write(message);if(failedEvent)SetEvent(failedEvent.get());requestStop();}
    DWORD run() noexcept{
        try{
                flux::game::OffsetProfile profile;std::string why;
                const auto offsetPath=std::filesystem::path(request.settings_path).parent_path()/L"offsets.json";
                if(flux::game::loadOffsets(offsetPath,profile,why)){
                    const auto installed=flux::game::inspectInstalledGame(GetCurrentProcessId());
                    flux::game::WindowsReadOnlyMemory memory(GetCurrentProcessId());
                    flux::game::GameContext gameContext{installed.version,&memory};flux::game::OffsetManager manager(std::move(profile));
                    log.write("offset configuration loaded; Steam build="+installed.version.steamBuildId+" backend="+installed.backend);
                    for(const auto& entry:manager.profile().offsets){const auto result=manager.inspect(entry.name,gameContext);log.write("offset "+entry.name+": "+flux::game::statusName(result.status)+"; "+result.reason);}
                    log.write("signature definitions loaded; process scanning not enabled by module bootstrap");
                }else log.write("offset configuration unavailable/rejected: "+why+"; menu remains independent");
            Probe probe;methods=probe.methods();
            checkHook(MH_Initialize(),"MH_Initialize");hooksInitialized=true;
            createHook(methods.present,presentHook,originalPresent);createHook(methods.present1,present1Hook,originalPresent1);
            createHook(methods.resize,resizeHook,originalResize);createHook(methods.resize1,resize1Hook,originalResize1);
            checkHook(MH_EnableHook(MH_ALL_HOOKS),"enable DXGI callbacks");
            log.write("DXGI callbacks installed; waiting for matching window/device; no VTable changed");
            const auto start=GetTickCount64();
            while(WaitForSingleObject(stop.get(),16)==WAIT_TIMEOUT){
                // Engine CVar mutations are kept off the Present/render callback.
                // This worker is the only thread allowed to apply No Spread.
                noSpread.tick(false,log);

                // Renderer setup must complete, but an invisible menu and disabled Box
                // legitimately submit no overlay frames. Do not kill a healthy DLL.
                if(!rendererEverReady.load(std::memory_order_acquire) &&
                   GetTickCount64()-start>30000)
                    throw std::runtime_error("no confirmed DX11 renderer within 30 seconds");
            }
        }catch(const std::exception& e){fail(e.what());}catch(...){fail("unknown integration setup failure");}
        stopping=true;
        if(hooksInitialized){
            bool disabled=true;for(void* method:{methods.present,methods.present1,methods.resize,methods.resize1})if(method){const auto result=MH_DisableHook(method);if(result!=MH_OK&&result!=MH_ERROR_DISABLED&&result!=MH_ERROR_NOT_CREATED){disabled=false;log.write("hook disable failed; resources retained");}}
            const auto start=GetTickCount64();while(calls.load()!=0&&GetTickCount64()-start<5000)Sleep(1);
            if(!disabled||calls.load()!=0){fail("callbacks did not quiesce; module and resources retained until process exit");return 1;}
            // Leave trampoline code allocated: a thread suspended in a detour
            // prologue may not have incremented calls yet. Pinning the DLL and
            // retaining trampolines also protects that late return path.
        }
        noSpreadRequested.store(false,std::memory_order_release);
        restoreInputCapture();
        noSpread.reset(&log);
        {std::lock_guard lock(renderMutex);releaseTarget();if(session){FluxReleaseQuiescentSession(session);session=nullptr;}context1.Reset();device1.Reset();context.Reset();device.Reset();}
        log.write("integration stopped: hooks disabled and menu/GPU resources released; DLL/trampolines remain pinned until process exit");
        if(stoppedEvent)SetEvent(stoppedEvent.get());
        rendererEvent.reset();frameEvent.reset();stoppedEvent.reset();failedEvent.reset();stop.reset();worker.reset();log.close();return 0;
    }
};
LRESULT CALLBACK inputWindowProc(HWND window,UINT message,WPARAM wParam,LPARAM lParam){
    if(auto* r=current.load(std::memory_order_acquire))
        return r->windowMessage(window,message,wParam,lParam);
    return DefWindowProcW(window,message,wParam,lParam);
}
struct CallScope{Runtime* r;explicit CallScope(Runtime* value):r(value){if(r)++r->calls;}~CallScope(){if(r)--r->calls;}};
struct PresentScope{bool outer;PresentScope():outer(!inPresent){if(outer)inPresent=true;}~PresentScope(){if(outer)inPresent=false;}};
template<class Chain> bool before(Runtime* r,Chain* chain,UINT flags,bool outer){if(r&&outer&&!(flags&DXGI_PRESENT_TEST))try{return r->draw(chain);}catch(const std::exception& e){r->fail(e.what());}catch(...){r->fail("unknown menu callback error");}return false;}
HRESULT STDMETHODCALLTYPE presentHook(IDXGISwapChain* c,UINT sync,UINT flags){
    auto* r=current.load();CallScope active(r);PresentScope scope;
    const auto start=std::chrono::steady_clock::now();
    const bool submitted=before(r,c,flags,scope.outer);
    const auto beforePresent=std::chrono::steady_clock::now();
    const auto result=originalPresent(c,sync,flags);
    const auto afterPresent=std::chrono::steady_clock::now();
    if(r&&scope.outer&&!(flags&DXGI_PRESENT_TEST))try{
        r->presented(c,result,submitted);
        r->profileFrame(beforePresent-start,afterPresent-beforePresent,submitted);
    }catch(const std::exception& e){r->fail(e.what());}catch(...){r->fail("present confirmation failed");}
    return result;
}
HRESULT STDMETHODCALLTYPE present1Hook(IDXGISwapChain1* c,UINT sync,UINT flags,const DXGI_PRESENT_PARAMETERS* p){
    auto* r=current.load();CallScope active(r);PresentScope scope;
    const auto start=std::chrono::steady_clock::now();
    const bool submitted=before(r,c,flags,scope.outer);
    const auto beforePresent=std::chrono::steady_clock::now();
    const auto result=originalPresent1(c,sync,flags,p);
    const auto afterPresent=std::chrono::steady_clock::now();
    if(r&&scope.outer&&!(flags&DXGI_PRESENT_TEST))try{
        r->presented(c,result,submitted);
        r->profileFrame(beforePresent-start,afterPresent-beforePresent,submitted);
    }catch(const std::exception& e){r->fail(e.what());}catch(...){r->fail("present confirmation failed");}
    return result;
}
HRESULT STDMETHODCALLTYPE resizeHook(IDXGISwapChain* c,UINT n,UINT w,UINT h,DXGI_FORMAT f,UINT flags){auto* r=current.load();CallScope active(r);if(r)try{r->resize(c);}catch(...){r->fail("resize preparation failed");}return originalResize(c,n,w,h,f,flags);}
HRESULT STDMETHODCALLTYPE resize1Hook(IDXGISwapChain3* c,UINT n,UINT w,UINT h,DXGI_FORMAT f,UINT flags,const UINT* masks,IUnknown* const* queues){auto* r=current.load();CallScope active(r);if(r)try{r->resize(c);}catch(...){r->fail("ResizeBuffers1 preparation failed");}return originalResize1(c,n,w,h,f,flags,masks,queues);}
DWORD WINAPI worker(void* arg){return static_cast<Runtime*>(arg)->run();}
bool insecure(){int count=0;auto** arguments=CommandLineToArgvW(GetCommandLineW(),&count);if(!arguments)return false;bool found=false;for(int i=1;i<count;++i)if(_wcsicmp(arguments[i],L"-insecure")==0)found=true;LocalFree(arguments);return found;}
}
extern "C" __declspec(dllexport) DWORD WINAPI FluxStartV2(void* parameter) noexcept{
    FluxBootstrapV2 request{};SIZE_T read=0;
    if(!ReadProcessMemory(GetCurrentProcess(),parameter,&request,sizeof(request),&read)||read!=sizeof(request)||request.struct_size!=sizeof(request)||request.version!=2||request.reserved||request.reserved_mode!=0)return ERROR_INVALID_PARAMETER;
    if(request.settings_path[1023]||request.renderer_event[127]||request.frame_event[127]||request.stopped_event[127]||request.failed_event[127]||!request.settings_path[0])return ERROR_INVALID_PARAMETER;
    DWORD pid=0;const auto window=reinterpret_cast<HWND>(request.window);GetWindowThreadProcessId(window,&pid);if(!IsWindow(window)||pid!=GetCurrentProcessId())return ERROR_INVALID_WINDOW_HANDLE;
    try{
        wchar_t executable[32768]{};if(!GetModuleFileNameW(nullptr,executable,32768))return GetLastError();
        const auto filename=std::filesystem::path(executable).filename().wstring();
        if(_wcsicmp(filename.c_str(),L"cs2.exe")||!insecure()||GetModuleHandleW(L"rendersystemvulkan.dll")||!GetModuleHandleW(L"rendersystemdx11.dll"))return ERROR_NOT_SUPPORTED;
        if(!std::filesystem::path(request.settings_path).is_absolute())return ERROR_INVALID_PARAMETER;
        bool expected=false;if(!starting.compare_exchange_strong(expected,true))return ERROR_ALREADY_INITIALIZED;
        auto* runtime=new Runtime(request);current=runtime;
        HMODULE pinned=nullptr;if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN|GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&FluxStartV2),&pinned)){current=nullptr;delete runtime;starting=false;return GetLastError();}
        runtime->worker.reset(CreateThread(nullptr,0,worker,runtime,CREATE_SUSPENDED,nullptr));
        if(!runtime->worker){runtime->fail("CreateThread(integration worker) failed");return GetLastError();}
        if(ResumeThread(runtime->worker.get())==static_cast<DWORD>(-1)){runtime->fail("ResumeThread failed; worker retained");return GetLastError();}
        runtime->log.write("explicit module bootstrap accepted; no game offsets or feature behavior enabled");return ERROR_SUCCESS;
    }catch(...){if(!current.load())starting=false;return ERROR_DLL_INIT_FAILED;}
}
extern "C" __declspec(dllexport) DWORD WINAPI FluxStopV2(void*) noexcept{if(auto* r=current.load()){r->requestStop();return ERROR_SUCCESS;}return ERROR_NOT_READY;}
