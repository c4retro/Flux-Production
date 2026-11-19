#define CINTERFACE
#include <dxgi1_4.h>
#include "DxgiMethods.h"
extern "C" bool FluxGetDxgiMethods(void* chain,void* chain1,void* chain3,FluxDxgiMethods* out){
    if(!chain||!chain1||!chain3||!out)return false;
    out->present=reinterpret_cast<void*>(static_cast<IDXGISwapChain*>(chain)->lpVtbl->Present);
    out->present1=reinterpret_cast<void*>(static_cast<IDXGISwapChain1*>(chain1)->lpVtbl->Present1);
    out->resize=reinterpret_cast<void*>(static_cast<IDXGISwapChain*>(chain)->lpVtbl->ResizeBuffers);
    out->resize1=reinterpret_cast<void*>(static_cast<IDXGISwapChain3*>(chain3)->lpVtbl->ResizeBuffers1);
    return out->present&&out->present1&&out->resize&&out->resize1;
}
