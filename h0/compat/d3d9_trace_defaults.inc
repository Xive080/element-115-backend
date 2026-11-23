__attribute__((weak)) HRESULT IDirect3D9::RegisterSoftwareDevice(void* pInitializeFunction) { d3dtrace_default("IDirect3D9::RegisterSoftwareDevice"); return 0; }
__attribute__((weak)) UINT IDirect3D9::GetAdapterCount() { d3dtrace_default("IDirect3D9::GetAdapterCount"); return (UINT)0; }
__attribute__((weak)) HRESULT IDirect3D9::GetAdapterIdentifier(UINT Adapter, DWORD Flags, D3DADAPTER_IDENTIFIER9* pIdentifier) { d3dtrace_default("IDirect3D9::GetAdapterIdentifier"); return 0; }
__attribute__((weak)) UINT IDirect3D9::GetAdapterModeCount(UINT Adapter, D3DFORMAT Format) { d3dtrace_default("IDirect3D9::GetAdapterModeCount"); return (UINT)0; }
__attribute__((weak)) HRESULT IDirect3D9::EnumAdapterModes(UINT Adapter, D3DFORMAT Format, UINT Mode, D3DDISPLAYMODE* pMode) { d3dtrace_default("IDirect3D9::EnumAdapterModes"); return 0; }
__attribute__((weak)) HRESULT IDirect3D9::GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE* pMode) { d3dtrace_default("IDirect3D9::GetAdapterDisplayMode"); return 0; }
__attribute__((weak)) HRESULT IDirect3D9::CheckDeviceType(UINT iAdapter, D3DDEVTYPE DevType, D3DFORMAT DisplayFormat, D3DFORMAT BackBufferFormat, WINBOOL bWindowed) { d3dtrace_default("IDirect3D9::CheckDeviceType"); return 0; }
__attribute__((weak)) HRESULT IDirect3D9::CheckDeviceFormat(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, DWORD Usage, D3DRESOURCETYPE RType, D3DFORMAT CheckFormat) { d3dtrace_default("IDirect3D9::CheckDeviceFormat"); return 0; }
__attribute__((weak)) HRESULT IDirect3D9::CheckDeviceMultiSampleType(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT SurfaceFormat, WINBOOL Windowed, D3DMULTISAMPLE_TYPE MultiSampleType, DWORD* pQualityLevels) { d3dtrace_default("IDirect3D9::CheckDeviceMultiSampleType"); return 0; }
__attribute__((weak)) HRESULT IDirect3D9::CheckDepthStencilMatch(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, D3DFORMAT RenderTargetFormat, D3DFORMAT DepthStencilFormat) { d3dtrace_default("IDirect3D9::CheckDepthStencilMatch"); return 0; }
__attribute__((weak)) HRESULT IDirect3D9::CheckDeviceFormatConversion(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT SourceFormat, D3DFORMAT TargetFormat) { d3dtrace_default("IDirect3D9::CheckDeviceFormatConversion"); return 0; }
__attribute__((weak)) HRESULT IDirect3D9::GetDeviceCaps(UINT Adapter, D3DDEVTYPE DeviceType, D3DCAPS9* pCaps) { d3dtrace_default("IDirect3D9::GetDeviceCaps"); return 0; }
__attribute__((weak)) HMONITOR IDirect3D9::GetAdapterMonitor(UINT Adapter) { d3dtrace_default("IDirect3D9::GetAdapterMonitor"); return HMONITOR(); }
__attribute__((weak)) HRESULT IDirect3D9::CreateDevice(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow, DWORD BehaviorFlags, D3DPRESENT_PARAMETERS* pPresentationParameters, struct IDirect3DDevice9** ppReturnedDeviceInterface) { d3dtrace_default("IDirect3D9::CreateDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolume9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DVolume9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolume9::SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { d3dtrace_default("IDirect3DVolume9::SetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolume9::GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { d3dtrace_default("IDirect3DVolume9::GetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolume9::FreePrivateData(REFGUID refguid) { d3dtrace_default("IDirect3DVolume9::FreePrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolume9::GetContainer(REFIID riid, void** ppContainer) { d3dtrace_default("IDirect3DVolume9::GetContainer"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolume9::GetDesc(D3DVOLUME_DESC* pDesc) { d3dtrace_default("IDirect3DVolume9::GetDesc"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolume9::LockBox(D3DLOCKED_BOX *locked_box, const D3DBOX *box, DWORD flags) { d3dtrace_default("IDirect3DVolume9::LockBox"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolume9::UnlockBox() { d3dtrace_default("IDirect3DVolume9::UnlockBox"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSwapChain9::Present(const RECT *src_rect, const RECT *dst_rect, HWND dst_window_override, const RGNDATA *dirty_region, DWORD flags) { d3dtrace_default("IDirect3DSwapChain9::Present"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSwapChain9::GetFrontBufferData(struct IDirect3DSurface9 *pDestSurface) { d3dtrace_default("IDirect3DSwapChain9::GetFrontBufferData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSwapChain9::GetBackBuffer(UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, struct IDirect3DSurface9 **ppBackBuffer) { d3dtrace_default("IDirect3DSwapChain9::GetBackBuffer"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSwapChain9::GetRasterStatus(D3DRASTER_STATUS *pRasterStatus) { d3dtrace_default("IDirect3DSwapChain9::GetRasterStatus"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSwapChain9::GetDisplayMode(D3DDISPLAYMODE *pMode) { d3dtrace_default("IDirect3DSwapChain9::GetDisplayMode"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSwapChain9::GetDevice(struct IDirect3DDevice9 **ppDevice) { d3dtrace_default("IDirect3DSwapChain9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSwapChain9::GetPresentParameters(D3DPRESENT_PARAMETERS *pPresentationParameters) { d3dtrace_default("IDirect3DSwapChain9::GetPresentParameters"); return 0; }
__attribute__((weak)) HRESULT IDirect3DResource9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DResource9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DResource9::SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { d3dtrace_default("IDirect3DResource9::SetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DResource9::GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { d3dtrace_default("IDirect3DResource9::GetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DResource9::FreePrivateData(REFGUID refguid) { d3dtrace_default("IDirect3DResource9::FreePrivateData"); return 0; }
__attribute__((weak)) DWORD IDirect3DResource9::SetPriority(DWORD PriorityNew) { d3dtrace_default("IDirect3DResource9::SetPriority"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DResource9::GetPriority() { d3dtrace_default("IDirect3DResource9::GetPriority"); return (DWORD)0; }
__attribute__((weak)) void IDirect3DResource9::PreLoad() { d3dtrace_default("IDirect3DResource9::PreLoad");  }
__attribute__((weak)) D3DRESOURCETYPE IDirect3DResource9::GetType() { d3dtrace_default("IDirect3DResource9::GetType"); return D3DRESOURCETYPE(); }
__attribute__((weak)) HRESULT IDirect3DSurface9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DSurface9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSurface9::SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { d3dtrace_default("IDirect3DSurface9::SetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSurface9::GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { d3dtrace_default("IDirect3DSurface9::GetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSurface9::FreePrivateData(REFGUID refguid) { d3dtrace_default("IDirect3DSurface9::FreePrivateData"); return 0; }
__attribute__((weak)) DWORD IDirect3DSurface9::SetPriority(DWORD PriorityNew) { d3dtrace_default("IDirect3DSurface9::SetPriority"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DSurface9::GetPriority() { d3dtrace_default("IDirect3DSurface9::GetPriority"); return (DWORD)0; }
__attribute__((weak)) void IDirect3DSurface9::PreLoad() { d3dtrace_default("IDirect3DSurface9::PreLoad");  }
__attribute__((weak)) D3DRESOURCETYPE IDirect3DSurface9::GetType() { d3dtrace_default("IDirect3DSurface9::GetType"); return D3DRESOURCETYPE(); }
__attribute__((weak)) HRESULT IDirect3DSurface9::GetContainer(REFIID riid, void** ppContainer) { d3dtrace_default("IDirect3DSurface9::GetContainer"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSurface9::GetDesc(D3DSURFACE_DESC* pDesc) { d3dtrace_default("IDirect3DSurface9::GetDesc"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSurface9::LockRect(D3DLOCKED_RECT *locked_rect, const RECT *rect, DWORD flags) { d3dtrace_default("IDirect3DSurface9::LockRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSurface9::UnlockRect() { d3dtrace_default("IDirect3DSurface9::UnlockRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSurface9::GetDC(HDC* phdc) { d3dtrace_default("IDirect3DSurface9::GetDC"); return 0; }
__attribute__((weak)) HRESULT IDirect3DSurface9::ReleaseDC(HDC hdc) { d3dtrace_default("IDirect3DSurface9::ReleaseDC"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVertexBuffer9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DVertexBuffer9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVertexBuffer9::SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { d3dtrace_default("IDirect3DVertexBuffer9::SetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVertexBuffer9::GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { d3dtrace_default("IDirect3DVertexBuffer9::GetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVertexBuffer9::FreePrivateData(REFGUID refguid) { d3dtrace_default("IDirect3DVertexBuffer9::FreePrivateData"); return 0; }
__attribute__((weak)) DWORD IDirect3DVertexBuffer9::SetPriority(DWORD PriorityNew) { d3dtrace_default("IDirect3DVertexBuffer9::SetPriority"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DVertexBuffer9::GetPriority() { d3dtrace_default("IDirect3DVertexBuffer9::GetPriority"); return (DWORD)0; }
__attribute__((weak)) void IDirect3DVertexBuffer9::PreLoad() { d3dtrace_default("IDirect3DVertexBuffer9::PreLoad");  }
__attribute__((weak)) D3DRESOURCETYPE IDirect3DVertexBuffer9::GetType() { d3dtrace_default("IDirect3DVertexBuffer9::GetType"); return D3DRESOURCETYPE(); }
__attribute__((weak)) HRESULT IDirect3DVertexBuffer9::Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags) { d3dtrace_default("IDirect3DVertexBuffer9::Lock"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVertexBuffer9::Unlock() { d3dtrace_default("IDirect3DVertexBuffer9::Unlock"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVertexBuffer9::GetDesc(D3DVERTEXBUFFER_DESC* pDesc) { d3dtrace_default("IDirect3DVertexBuffer9::GetDesc"); return 0; }
__attribute__((weak)) HRESULT IDirect3DIndexBuffer9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DIndexBuffer9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DIndexBuffer9::SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { d3dtrace_default("IDirect3DIndexBuffer9::SetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DIndexBuffer9::GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { d3dtrace_default("IDirect3DIndexBuffer9::GetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DIndexBuffer9::FreePrivateData(REFGUID refguid) { d3dtrace_default("IDirect3DIndexBuffer9::FreePrivateData"); return 0; }
__attribute__((weak)) DWORD IDirect3DIndexBuffer9::SetPriority(DWORD PriorityNew) { d3dtrace_default("IDirect3DIndexBuffer9::SetPriority"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DIndexBuffer9::GetPriority() { d3dtrace_default("IDirect3DIndexBuffer9::GetPriority"); return (DWORD)0; }
__attribute__((weak)) void IDirect3DIndexBuffer9::PreLoad() { d3dtrace_default("IDirect3DIndexBuffer9::PreLoad");  }
__attribute__((weak)) D3DRESOURCETYPE IDirect3DIndexBuffer9::GetType() { d3dtrace_default("IDirect3DIndexBuffer9::GetType"); return D3DRESOURCETYPE(); }
__attribute__((weak)) HRESULT IDirect3DIndexBuffer9::Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags) { d3dtrace_default("IDirect3DIndexBuffer9::Lock"); return 0; }
__attribute__((weak)) HRESULT IDirect3DIndexBuffer9::Unlock() { d3dtrace_default("IDirect3DIndexBuffer9::Unlock"); return 0; }
__attribute__((weak)) HRESULT IDirect3DIndexBuffer9::GetDesc(D3DINDEXBUFFER_DESC* pDesc) { d3dtrace_default("IDirect3DIndexBuffer9::GetDesc"); return 0; }
__attribute__((weak)) HRESULT IDirect3DBaseTexture9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DBaseTexture9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DBaseTexture9::SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { d3dtrace_default("IDirect3DBaseTexture9::SetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DBaseTexture9::GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { d3dtrace_default("IDirect3DBaseTexture9::GetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DBaseTexture9::FreePrivateData(REFGUID refguid) { d3dtrace_default("IDirect3DBaseTexture9::FreePrivateData"); return 0; }
__attribute__((weak)) DWORD IDirect3DBaseTexture9::SetPriority(DWORD PriorityNew) { d3dtrace_default("IDirect3DBaseTexture9::SetPriority"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DBaseTexture9::GetPriority() { d3dtrace_default("IDirect3DBaseTexture9::GetPriority"); return (DWORD)0; }
__attribute__((weak)) void IDirect3DBaseTexture9::PreLoad() { d3dtrace_default("IDirect3DBaseTexture9::PreLoad");  }
__attribute__((weak)) D3DRESOURCETYPE IDirect3DBaseTexture9::GetType() { d3dtrace_default("IDirect3DBaseTexture9::GetType"); return D3DRESOURCETYPE(); }
__attribute__((weak)) DWORD IDirect3DBaseTexture9::SetLOD(DWORD LODNew) { d3dtrace_default("IDirect3DBaseTexture9::SetLOD"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DBaseTexture9::GetLOD() { d3dtrace_default("IDirect3DBaseTexture9::GetLOD"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DBaseTexture9::GetLevelCount() { d3dtrace_default("IDirect3DBaseTexture9::GetLevelCount"); return (DWORD)0; }
__attribute__((weak)) HRESULT IDirect3DBaseTexture9::SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType) { d3dtrace_default("IDirect3DBaseTexture9::SetAutoGenFilterType"); return 0; }
__attribute__((weak)) D3DTEXTUREFILTERTYPE IDirect3DBaseTexture9::GetAutoGenFilterType() { d3dtrace_default("IDirect3DBaseTexture9::GetAutoGenFilterType"); return D3DTEXTUREFILTERTYPE(); }
__attribute__((weak)) void IDirect3DBaseTexture9::GenerateMipSubLevels() { d3dtrace_default("IDirect3DBaseTexture9::GenerateMipSubLevels");  }
__attribute__((weak)) HRESULT IDirect3DCubeTexture9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DCubeTexture9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DCubeTexture9::SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { d3dtrace_default("IDirect3DCubeTexture9::SetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DCubeTexture9::GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { d3dtrace_default("IDirect3DCubeTexture9::GetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DCubeTexture9::FreePrivateData(REFGUID refguid) { d3dtrace_default("IDirect3DCubeTexture9::FreePrivateData"); return 0; }
__attribute__((weak)) DWORD IDirect3DCubeTexture9::SetPriority(DWORD PriorityNew) { d3dtrace_default("IDirect3DCubeTexture9::SetPriority"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DCubeTexture9::GetPriority() { d3dtrace_default("IDirect3DCubeTexture9::GetPriority"); return (DWORD)0; }
__attribute__((weak)) void IDirect3DCubeTexture9::PreLoad() { d3dtrace_default("IDirect3DCubeTexture9::PreLoad");  }
__attribute__((weak)) D3DRESOURCETYPE IDirect3DCubeTexture9::GetType() { d3dtrace_default("IDirect3DCubeTexture9::GetType"); return D3DRESOURCETYPE(); }
__attribute__((weak)) DWORD IDirect3DCubeTexture9::SetLOD(DWORD LODNew) { d3dtrace_default("IDirect3DCubeTexture9::SetLOD"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DCubeTexture9::GetLOD() { d3dtrace_default("IDirect3DCubeTexture9::GetLOD"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DCubeTexture9::GetLevelCount() { d3dtrace_default("IDirect3DCubeTexture9::GetLevelCount"); return (DWORD)0; }
__attribute__((weak)) HRESULT IDirect3DCubeTexture9::SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType) { d3dtrace_default("IDirect3DCubeTexture9::SetAutoGenFilterType"); return 0; }
__attribute__((weak)) D3DTEXTUREFILTERTYPE IDirect3DCubeTexture9::GetAutoGenFilterType() { d3dtrace_default("IDirect3DCubeTexture9::GetAutoGenFilterType"); return D3DTEXTUREFILTERTYPE(); }
__attribute__((weak)) void IDirect3DCubeTexture9::GenerateMipSubLevels() { d3dtrace_default("IDirect3DCubeTexture9::GenerateMipSubLevels");  }
__attribute__((weak)) HRESULT IDirect3DCubeTexture9::GetLevelDesc(UINT Level,D3DSURFACE_DESC* pDesc) { d3dtrace_default("IDirect3DCubeTexture9::GetLevelDesc"); return 0; }
__attribute__((weak)) HRESULT IDirect3DCubeTexture9::GetCubeMapSurface(D3DCUBEMAP_FACES FaceType, UINT Level, IDirect3DSurface9** ppCubeMapSurface) { d3dtrace_default("IDirect3DCubeTexture9::GetCubeMapSurface"); return 0; }
__attribute__((weak)) HRESULT IDirect3DCubeTexture9::LockRect(D3DCUBEMAP_FACES face, UINT level, D3DLOCKED_RECT *locked_rect, const RECT *rect, DWORD flags) { d3dtrace_default("IDirect3DCubeTexture9::LockRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DCubeTexture9::UnlockRect(D3DCUBEMAP_FACES FaceType, UINT Level) { d3dtrace_default("IDirect3DCubeTexture9::UnlockRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DCubeTexture9::AddDirtyRect(D3DCUBEMAP_FACES face, const RECT *dirty_rect) { d3dtrace_default("IDirect3DCubeTexture9::AddDirtyRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DTexture9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DTexture9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DTexture9::SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { d3dtrace_default("IDirect3DTexture9::SetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DTexture9::GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { d3dtrace_default("IDirect3DTexture9::GetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DTexture9::FreePrivateData(REFGUID refguid) { d3dtrace_default("IDirect3DTexture9::FreePrivateData"); return 0; }
__attribute__((weak)) DWORD IDirect3DTexture9::SetPriority(DWORD PriorityNew) { d3dtrace_default("IDirect3DTexture9::SetPriority"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DTexture9::GetPriority() { d3dtrace_default("IDirect3DTexture9::GetPriority"); return (DWORD)0; }
__attribute__((weak)) void IDirect3DTexture9::PreLoad() { d3dtrace_default("IDirect3DTexture9::PreLoad");  }
__attribute__((weak)) D3DRESOURCETYPE IDirect3DTexture9::GetType() { d3dtrace_default("IDirect3DTexture9::GetType"); return D3DRESOURCETYPE(); }
__attribute__((weak)) DWORD IDirect3DTexture9::SetLOD(DWORD LODNew) { d3dtrace_default("IDirect3DTexture9::SetLOD"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DTexture9::GetLOD() { d3dtrace_default("IDirect3DTexture9::GetLOD"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DTexture9::GetLevelCount() { d3dtrace_default("IDirect3DTexture9::GetLevelCount"); return (DWORD)0; }
__attribute__((weak)) HRESULT IDirect3DTexture9::SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType) { d3dtrace_default("IDirect3DTexture9::SetAutoGenFilterType"); return 0; }
__attribute__((weak)) D3DTEXTUREFILTERTYPE IDirect3DTexture9::GetAutoGenFilterType() { d3dtrace_default("IDirect3DTexture9::GetAutoGenFilterType"); return D3DTEXTUREFILTERTYPE(); }
__attribute__((weak)) void IDirect3DTexture9::GenerateMipSubLevels() { d3dtrace_default("IDirect3DTexture9::GenerateMipSubLevels");  }
__attribute__((weak)) HRESULT IDirect3DTexture9::GetLevelDesc(UINT Level, D3DSURFACE_DESC* pDesc) { d3dtrace_default("IDirect3DTexture9::GetLevelDesc"); return 0; }
__attribute__((weak)) HRESULT IDirect3DTexture9::GetSurfaceLevel(UINT Level, IDirect3DSurface9** ppSurfaceLevel) { d3dtrace_default("IDirect3DTexture9::GetSurfaceLevel"); return 0; }
__attribute__((weak)) HRESULT IDirect3DTexture9::LockRect(UINT level, D3DLOCKED_RECT *locked_rect, const RECT *rect, DWORD flags) { d3dtrace_default("IDirect3DTexture9::LockRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DTexture9::UnlockRect(UINT Level) { d3dtrace_default("IDirect3DTexture9::UnlockRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DTexture9::AddDirtyRect(const RECT *dirty_rect) { d3dtrace_default("IDirect3DTexture9::AddDirtyRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolumeTexture9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DVolumeTexture9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolumeTexture9::SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { d3dtrace_default("IDirect3DVolumeTexture9::SetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolumeTexture9::GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { d3dtrace_default("IDirect3DVolumeTexture9::GetPrivateData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolumeTexture9::FreePrivateData(REFGUID refguid) { d3dtrace_default("IDirect3DVolumeTexture9::FreePrivateData"); return 0; }
__attribute__((weak)) DWORD IDirect3DVolumeTexture9::SetPriority(DWORD PriorityNew) { d3dtrace_default("IDirect3DVolumeTexture9::SetPriority"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DVolumeTexture9::GetPriority() { d3dtrace_default("IDirect3DVolumeTexture9::GetPriority"); return (DWORD)0; }
__attribute__((weak)) void IDirect3DVolumeTexture9::PreLoad() { d3dtrace_default("IDirect3DVolumeTexture9::PreLoad");  }
__attribute__((weak)) D3DRESOURCETYPE IDirect3DVolumeTexture9::GetType() { d3dtrace_default("IDirect3DVolumeTexture9::GetType"); return D3DRESOURCETYPE(); }
__attribute__((weak)) DWORD IDirect3DVolumeTexture9::SetLOD(DWORD LODNew) { d3dtrace_default("IDirect3DVolumeTexture9::SetLOD"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DVolumeTexture9::GetLOD() { d3dtrace_default("IDirect3DVolumeTexture9::GetLOD"); return (DWORD)0; }
__attribute__((weak)) DWORD IDirect3DVolumeTexture9::GetLevelCount() { d3dtrace_default("IDirect3DVolumeTexture9::GetLevelCount"); return (DWORD)0; }
__attribute__((weak)) HRESULT IDirect3DVolumeTexture9::SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType) { d3dtrace_default("IDirect3DVolumeTexture9::SetAutoGenFilterType"); return 0; }
__attribute__((weak)) D3DTEXTUREFILTERTYPE IDirect3DVolumeTexture9::GetAutoGenFilterType() { d3dtrace_default("IDirect3DVolumeTexture9::GetAutoGenFilterType"); return D3DTEXTUREFILTERTYPE(); }
__attribute__((weak)) void IDirect3DVolumeTexture9::GenerateMipSubLevels() { d3dtrace_default("IDirect3DVolumeTexture9::GenerateMipSubLevels");  }
__attribute__((weak)) HRESULT IDirect3DVolumeTexture9::GetLevelDesc(UINT Level, D3DVOLUME_DESC *pDesc) { d3dtrace_default("IDirect3DVolumeTexture9::GetLevelDesc"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolumeTexture9::GetVolumeLevel(UINT Level, IDirect3DVolume9** ppVolumeLevel) { d3dtrace_default("IDirect3DVolumeTexture9::GetVolumeLevel"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolumeTexture9::LockBox(UINT level, D3DLOCKED_BOX *locked_box, const D3DBOX *box, DWORD flags) { d3dtrace_default("IDirect3DVolumeTexture9::LockBox"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolumeTexture9::UnlockBox(UINT Level) { d3dtrace_default("IDirect3DVolumeTexture9::UnlockBox"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVolumeTexture9::AddDirtyBox(const D3DBOX *dirty_box) { d3dtrace_default("IDirect3DVolumeTexture9::AddDirtyBox"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVertexDeclaration9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DVertexDeclaration9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVertexDeclaration9::GetDeclaration(D3DVERTEXELEMENT9*, UINT* pNumElements) { d3dtrace_default("IDirect3DVertexDeclaration9::GetDeclaration"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVertexShader9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DVertexShader9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DVertexShader9::GetFunction(void*, UINT* pSizeOfData) { d3dtrace_default("IDirect3DVertexShader9::GetFunction"); return 0; }
__attribute__((weak)) HRESULT IDirect3DPixelShader9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DPixelShader9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DPixelShader9::GetFunction(void*, UINT* pSizeOfData) { d3dtrace_default("IDirect3DPixelShader9::GetFunction"); return 0; }
__attribute__((weak)) HRESULT IDirect3DStateBlock9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DStateBlock9::GetDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DStateBlock9::Capture() { d3dtrace_default("IDirect3DStateBlock9::Capture"); return 0; }
__attribute__((weak)) HRESULT IDirect3DStateBlock9::Apply() { d3dtrace_default("IDirect3DStateBlock9::Apply"); return 0; }
__attribute__((weak)) HRESULT IDirect3DQuery9::GetDevice(struct IDirect3DDevice9** ppDevice) { d3dtrace_default("IDirect3DQuery9::GetDevice"); return 0; }
__attribute__((weak)) D3DQUERYTYPE IDirect3DQuery9::GetType() { d3dtrace_default("IDirect3DQuery9::GetType"); return D3DQUERYTYPE(); }
__attribute__((weak)) DWORD IDirect3DQuery9::GetDataSize() { d3dtrace_default("IDirect3DQuery9::GetDataSize"); return (DWORD)0; }
__attribute__((weak)) HRESULT IDirect3DQuery9::Issue(DWORD dwIssueFlags) { d3dtrace_default("IDirect3DQuery9::Issue"); return 0; }
__attribute__((weak)) HRESULT IDirect3DQuery9::GetData(void* pData, DWORD dwSize, DWORD dwGetDataFlags) { d3dtrace_default("IDirect3DQuery9::GetData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::TestCooperativeLevel() { d3dtrace_default("IDirect3DDevice9::TestCooperativeLevel"); return 0; }
__attribute__((weak)) UINT IDirect3DDevice9::GetAvailableTextureMem() { d3dtrace_default("IDirect3DDevice9::GetAvailableTextureMem"); return (UINT)0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::EvictManagedResources() { d3dtrace_default("IDirect3DDevice9::EvictManagedResources"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetDirect3D(IDirect3D9** ppD3D9) { d3dtrace_default("IDirect3DDevice9::GetDirect3D"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetDeviceCaps(D3DCAPS9* pCaps) { d3dtrace_default("IDirect3DDevice9::GetDeviceCaps"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetDisplayMode(UINT iSwapChain, D3DDISPLAYMODE* pMode) { d3dtrace_default("IDirect3DDevice9::GetDisplayMode"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS *pParameters) { d3dtrace_default("IDirect3DDevice9::GetCreationParameters"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetCursorProperties(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface9* pCursorBitmap) { d3dtrace_default("IDirect3DDevice9::SetCursorProperties"); return 0; }
__attribute__((weak)) void IDirect3DDevice9::SetCursorPosition(int X,int Y, DWORD Flags) { d3dtrace_default("IDirect3DDevice9::SetCursorPosition");  }
__attribute__((weak)) WINBOOL IDirect3DDevice9::ShowCursor(WINBOOL bShow) { d3dtrace_default("IDirect3DDevice9::ShowCursor"); return WINBOOL(); }
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* pPresentationParameters, IDirect3DSwapChain9** pSwapChain) { d3dtrace_default("IDirect3DDevice9::CreateAdditionalSwapChain"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetSwapChain(UINT iSwapChain, IDirect3DSwapChain9** pSwapChain) { d3dtrace_default("IDirect3DDevice9::GetSwapChain"); return 0; }
__attribute__((weak)) UINT IDirect3DDevice9::GetNumberOfSwapChains() { d3dtrace_default("IDirect3DDevice9::GetNumberOfSwapChains"); return (UINT)0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::Reset(D3DPRESENT_PARAMETERS* pPresentationParameters) { d3dtrace_default("IDirect3DDevice9::Reset"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::Present(const RECT *src_rect, const RECT *dst_rect, HWND dst_window_override, const RGNDATA *dirty_region) { d3dtrace_default("IDirect3DDevice9::Present"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetBackBuffer(UINT iSwapChain, UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface9** ppBackBuffer) { d3dtrace_default("IDirect3DDevice9::GetBackBuffer"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetRasterStatus(UINT iSwapChain, D3DRASTER_STATUS* pRasterStatus) { d3dtrace_default("IDirect3DDevice9::GetRasterStatus"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetDialogBoxMode(WINBOOL bEnableDialogs) { d3dtrace_default("IDirect3DDevice9::SetDialogBoxMode"); return 0; }
__attribute__((weak)) void IDirect3DDevice9::SetGammaRamp(UINT swapchain_idx, DWORD flags, const D3DGAMMARAMP *ramp) { d3dtrace_default("IDirect3DDevice9::SetGammaRamp");  }
__attribute__((weak)) void IDirect3DDevice9::GetGammaRamp(UINT iSwapChain, D3DGAMMARAMP* pRamp) { d3dtrace_default("IDirect3DDevice9::GetGammaRamp");  }
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture9** ppTexture, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateTexture"); return 0; }
#if defined(__LP64__)
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DTexture9>* ppTexture, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateTexture"); return 0; }
#endif
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DVolumeTexture9** ppVolumeTexture, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateVolumeTexture"); return 0; }
#if defined(__LP64__)
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DVolumeTexture9>* ppVolumeTexture, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateVolumeTexture"); return 0; }
#endif
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DCubeTexture9** ppCubeTexture, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateCubeTexture"); return 0; }
#if defined(__LP64__)
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DCubeTexture9>* ppCubeTexture, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateCubeTexture"); return 0; }
#endif
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateVertexBuffer"); return 0; }
#if defined(__LP64__)
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, PtrRt32<IDirect3DVertexBuffer9>* ppVertexBuffer, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateVertexBuffer"); return 0; }
#endif
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** ppIndexBuffer, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateIndexBuffer"); return 0; }
#if defined(__LP64__)
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DIndexBuffer9>* ppIndexBuffer, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateIndexBuffer"); return 0; }
#endif
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, WINBOOL Lockable, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateRenderTarget"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, WINBOOL Discard, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateDepthStencilSurface"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::UpdateSurface(IDirect3DSurface9 *src_surface, const RECT *src_rect, IDirect3DSurface9 *dst_surface, const POINT *dst_point) { d3dtrace_default("IDirect3DDevice9::UpdateSurface"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::UpdateTexture(IDirect3DBaseTexture9* pSourceTexture, IDirect3DBaseTexture9* pDestinationTexture) { d3dtrace_default("IDirect3DDevice9::UpdateTexture"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetRenderTargetData(IDirect3DSurface9* pRenderTarget, IDirect3DSurface9* pDestSurface) { d3dtrace_default("IDirect3DDevice9::GetRenderTargetData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetFrontBufferData(UINT iSwapChain, IDirect3DSurface9* pDestSurface) { d3dtrace_default("IDirect3DDevice9::GetFrontBufferData"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::StretchRect(IDirect3DSurface9 *src_surface, const RECT *src_rect, IDirect3DSurface9 *dst_surface, const RECT *dst_rect, D3DTEXTUREFILTERTYPE filter) { d3dtrace_default("IDirect3DDevice9::StretchRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::ColorFill(IDirect3DSurface9 *surface, const RECT *rect, D3DCOLOR color) { d3dtrace_default("IDirect3DDevice9::ColorFill"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) { d3dtrace_default("IDirect3DDevice9::CreateOffscreenPlainSurface"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9* pRenderTarget) { d3dtrace_default("IDirect3DDevice9::SetRenderTarget"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9** ppRenderTarget) { d3dtrace_default("IDirect3DDevice9::GetRenderTarget"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetDepthStencilSurface(IDirect3DSurface9* pNewZStencil) { d3dtrace_default("IDirect3DDevice9::SetDepthStencilSurface"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetDepthStencilSurface(IDirect3DSurface9** ppZStencilSurface) { d3dtrace_default("IDirect3DDevice9::GetDepthStencilSurface"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::BeginScene() { d3dtrace_default("IDirect3DDevice9::BeginScene"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::EndScene() { d3dtrace_default("IDirect3DDevice9::EndScene"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::Clear(DWORD rect_count, const D3DRECT *rects, DWORD flags, D3DCOLOR color, float z, DWORD stencil) { d3dtrace_default("IDirect3DDevice9::Clear"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix) { d3dtrace_default("IDirect3DDevice9::SetTransform"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix) { d3dtrace_default("IDirect3DDevice9::GetTransform"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::MultiplyTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix) { d3dtrace_default("IDirect3DDevice9::MultiplyTransform"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetViewport(const D3DVIEWPORT9 *viewport) { d3dtrace_default("IDirect3DDevice9::SetViewport"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetViewport(D3DVIEWPORT9* pViewport) { d3dtrace_default("IDirect3DDevice9::GetViewport"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetMaterial(const D3DMATERIAL9 *material) { d3dtrace_default("IDirect3DDevice9::SetMaterial"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetMaterial(D3DMATERIAL9* pMaterial) { d3dtrace_default("IDirect3DDevice9::GetMaterial"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetLight(DWORD index, const D3DLIGHT9 *light) { d3dtrace_default("IDirect3DDevice9::SetLight"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetLight(DWORD Index, D3DLIGHT9*) { d3dtrace_default("IDirect3DDevice9::GetLight"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::LightEnable(DWORD Index, WINBOOL Enable) { d3dtrace_default("IDirect3DDevice9::LightEnable"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetLightEnable(DWORD Index, WINBOOL* pEnable) { d3dtrace_default("IDirect3DDevice9::GetLightEnable"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetClipPlane(DWORD index, const float *plane) { d3dtrace_default("IDirect3DDevice9::SetClipPlane"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetClipPlane(DWORD Index, float* pPlane) { d3dtrace_default("IDirect3DDevice9::GetClipPlane"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetRenderState(D3DRENDERSTATETYPE State, DWORD Value) { d3dtrace_default("IDirect3DDevice9::SetRenderState"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetRenderState(D3DRENDERSTATETYPE State, DWORD* pValue) { d3dtrace_default("IDirect3DDevice9::GetRenderState"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateStateBlock(D3DSTATEBLOCKTYPE Type, IDirect3DStateBlock9** ppSB) { d3dtrace_default("IDirect3DDevice9::CreateStateBlock"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::BeginStateBlock() { d3dtrace_default("IDirect3DDevice9::BeginStateBlock"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::EndStateBlock(IDirect3DStateBlock9** ppSB) { d3dtrace_default("IDirect3DDevice9::EndStateBlock"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetClipStatus(const D3DCLIPSTATUS9 *clip_status) { d3dtrace_default("IDirect3DDevice9::SetClipStatus"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetClipStatus(D3DCLIPSTATUS9* pClipStatus) { d3dtrace_default("IDirect3DDevice9::GetClipStatus"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetTexture(DWORD Stage, IDirect3DBaseTexture9** ppTexture) { d3dtrace_default("IDirect3DDevice9::GetTexture"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetTexture(DWORD Stage, IDirect3DBaseTexture9* pTexture) { d3dtrace_default("IDirect3DDevice9::SetTexture"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue) { d3dtrace_default("IDirect3DDevice9::GetTextureStageState"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value) { d3dtrace_default("IDirect3DDevice9::SetTextureStageState"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue) { d3dtrace_default("IDirect3DDevice9::GetSamplerState"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value) { d3dtrace_default("IDirect3DDevice9::SetSamplerState"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::ValidateDevice(DWORD* pNumPasses) { d3dtrace_default("IDirect3DDevice9::ValidateDevice"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetPaletteEntries(UINT palette_idx, const PALETTEENTRY *entries) { d3dtrace_default("IDirect3DDevice9::SetPaletteEntries"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetPaletteEntries(UINT PaletteNumber,PALETTEENTRY* pEntries) { d3dtrace_default("IDirect3DDevice9::GetPaletteEntries"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetCurrentTexturePalette(UINT PaletteNumber) { d3dtrace_default("IDirect3DDevice9::SetCurrentTexturePalette"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetCurrentTexturePalette(UINT *PaletteNumber) { d3dtrace_default("IDirect3DDevice9::GetCurrentTexturePalette"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetScissorRect(const RECT *rect) { d3dtrace_default("IDirect3DDevice9::SetScissorRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetScissorRect(RECT* pRect) { d3dtrace_default("IDirect3DDevice9::GetScissorRect"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetSoftwareVertexProcessing(WINBOOL bSoftware) { d3dtrace_default("IDirect3DDevice9::SetSoftwareVertexProcessing"); return 0; }
__attribute__((weak)) WINBOOL IDirect3DDevice9::GetSoftwareVertexProcessing() { d3dtrace_default("IDirect3DDevice9::GetSoftwareVertexProcessing"); return WINBOOL(); }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetNPatchMode(float nSegments) { d3dtrace_default("IDirect3DDevice9::SetNPatchMode"); return 0; }
__attribute__((weak)) float IDirect3DDevice9::GetNPatchMode() { d3dtrace_default("IDirect3DDevice9::GetNPatchMode"); return (float)0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount) { d3dtrace_default("IDirect3DDevice9::DrawPrimitive"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::DrawIndexedPrimitive(D3DPRIMITIVETYPE, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount) { d3dtrace_default("IDirect3DDevice9::DrawIndexedPrimitive"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::DrawPrimitiveUP(D3DPRIMITIVETYPE primitive_type, UINT primitive_count, const void *data, UINT stride) { d3dtrace_default("IDirect3DDevice9::DrawPrimitiveUP"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE primitive_type, UINT min_vertex_idx, UINT vertex_count, UINT primitive_count, const void *index_data, D3DFORMAT index_format, const void *data, UINT stride) { d3dtrace_default("IDirect3DDevice9::DrawIndexedPrimitiveUP"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::ProcessVertices(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, IDirect3DVertexBuffer9* pDestBuffer, IDirect3DVertexDeclaration9* pVertexDecl, DWORD Flags) { d3dtrace_default("IDirect3DDevice9::ProcessVertices"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateVertexDeclaration(const D3DVERTEXELEMENT9 *elements, IDirect3DVertexDeclaration9 **declaration) { d3dtrace_default("IDirect3DDevice9::CreateVertexDeclaration"); return 0; }
#if defined(__LP64__)
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateVertexDeclaration(const D3DVERTEXELEMENT9 *elements, PtrRt32<IDirect3DVertexDeclaration9>*declaration) { d3dtrace_default("IDirect3DDevice9::CreateVertexDeclaration"); return 0; }
#endif
__attribute__((weak)) HRESULT IDirect3DDevice9::SetVertexDeclaration(IDirect3DVertexDeclaration9* pDecl) { d3dtrace_default("IDirect3DDevice9::SetVertexDeclaration"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetVertexDeclaration(IDirect3DVertexDeclaration9** ppDecl) { d3dtrace_default("IDirect3DDevice9::GetVertexDeclaration"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetFVF(DWORD FVF) { d3dtrace_default("IDirect3DDevice9::SetFVF"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetFVF(DWORD* pFVF) { d3dtrace_default("IDirect3DDevice9::GetFVF"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateVertexShader(const DWORD *byte_code, IDirect3DVertexShader9 **shader) { d3dtrace_default("IDirect3DDevice9::CreateVertexShader"); return 0; }
#if defined(__LP64__)
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateVertexShader(const DWORD *byte_code, PtrRt32<IDirect3DVertexShader9>*shader) { d3dtrace_default("IDirect3DDevice9::CreateVertexShader"); return 0; }
#endif
__attribute__((weak)) HRESULT IDirect3DDevice9::SetVertexShader(IDirect3DVertexShader9* pShader) { d3dtrace_default("IDirect3DDevice9::SetVertexShader"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetVertexShader(IDirect3DVertexShader9** ppShader) { d3dtrace_default("IDirect3DDevice9::GetVertexShader"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetVertexShaderConstantF(UINT reg_idx, const float *data, UINT count) { d3dtrace_default("IDirect3DDevice9::SetVertexShaderConstantF"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetVertexShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount) { d3dtrace_default("IDirect3DDevice9::GetVertexShaderConstantF"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetVertexShaderConstantI(UINT reg_idx, const int *data, UINT count) { d3dtrace_default("IDirect3DDevice9::SetVertexShaderConstantI"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetVertexShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount) { d3dtrace_default("IDirect3DDevice9::GetVertexShaderConstantI"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetVertexShaderConstantB(UINT reg_idx, const WINBOOL *data, UINT count) { d3dtrace_default("IDirect3DDevice9::SetVertexShaderConstantB"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetVertexShaderConstantB(UINT StartRegister, WINBOOL* pConstantData, UINT BoolCount) { d3dtrace_default("IDirect3DDevice9::GetVertexShaderConstantB"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData, UINT OffsetInBytes, UINT Stride) { d3dtrace_default("IDirect3DDevice9::SetStreamSource"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9** ppStreamData, UINT* OffsetInBytes, UINT* pStride) { d3dtrace_default("IDirect3DDevice9::GetStreamSource"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetStreamSourceFreq(UINT StreamNumber, UINT Divider) { d3dtrace_default("IDirect3DDevice9::SetStreamSourceFreq"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetStreamSourceFreq(UINT StreamNumber, UINT* Divider) { d3dtrace_default("IDirect3DDevice9::GetStreamSourceFreq"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetIndices(IDirect3DIndexBuffer9* pIndexData) { d3dtrace_default("IDirect3DDevice9::SetIndices"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetIndices(IDirect3DIndexBuffer9** ppIndexData) { d3dtrace_default("IDirect3DDevice9::GetIndices"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::CreatePixelShader(const DWORD *byte_code, IDirect3DPixelShader9 **shader) { d3dtrace_default("IDirect3DDevice9::CreatePixelShader"); return 0; }
#if defined(__LP64__)
__attribute__((weak)) HRESULT IDirect3DDevice9::CreatePixelShader(const DWORD *byte_code, PtrRt32<IDirect3DPixelShader9>*shader) { d3dtrace_default("IDirect3DDevice9::CreatePixelShader"); return 0; }
#endif
__attribute__((weak)) HRESULT IDirect3DDevice9::SetPixelShader(IDirect3DPixelShader9* pShader) { d3dtrace_default("IDirect3DDevice9::SetPixelShader"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetPixelShader(IDirect3DPixelShader9** ppShader) { d3dtrace_default("IDirect3DDevice9::GetPixelShader"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetPixelShaderConstantF(UINT reg_idx, const float *data, UINT count) { d3dtrace_default("IDirect3DDevice9::SetPixelShaderConstantF"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetPixelShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount) { d3dtrace_default("IDirect3DDevice9::GetPixelShaderConstantF"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetPixelShaderConstantI(UINT reg_idx, const int *data, UINT count) { d3dtrace_default("IDirect3DDevice9::SetPixelShaderConstantI"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetPixelShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount) { d3dtrace_default("IDirect3DDevice9::GetPixelShaderConstantI"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::SetPixelShaderConstantB(UINT reg_idx, const WINBOOL *data, UINT count) { d3dtrace_default("IDirect3DDevice9::SetPixelShaderConstantB"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::GetPixelShaderConstantB(UINT StartRegister, WINBOOL* pConstantData, UINT BoolCount) { d3dtrace_default("IDirect3DDevice9::GetPixelShaderConstantB"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::DrawRectPatch(UINT handle, const float *segment_count, const D3DRECTPATCH_INFO *patch_info) { d3dtrace_default("IDirect3DDevice9::DrawRectPatch"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::DrawTriPatch(UINT handle, const float *segment_count, const D3DTRIPATCH_INFO *patch_info) { d3dtrace_default("IDirect3DDevice9::DrawTriPatch"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::DeletePatch(UINT Handle) { d3dtrace_default("IDirect3DDevice9::DeletePatch"); return 0; }
__attribute__((weak)) HRESULT IDirect3DDevice9::CreateQuery(D3DQUERYTYPE Type, IDirect3DQuery9** ppQuery) { d3dtrace_default("IDirect3DDevice9::CreateQuery"); return 0; }
