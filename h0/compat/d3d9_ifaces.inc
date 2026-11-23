// GENERADO por gen_d3d9.py desde las firmas de mingw-w64 d3d9.h. Clases concretas no virtuales, metodos stub.
struct IDirect3D9 : D3D9Unknown {
    HRESULT RegisterSoftwareDevice(void* pInitializeFunction) { return 0; }
    UINT GetAdapterCount() { return (UINT)0; }
    HRESULT GetAdapterIdentifier(UINT Adapter, DWORD Flags, D3DADAPTER_IDENTIFIER9* pIdentifier) { return 0; }
    UINT GetAdapterModeCount(UINT Adapter, D3DFORMAT Format) { return (UINT)0; }
    HRESULT EnumAdapterModes(UINT Adapter, D3DFORMAT Format, UINT Mode, D3DDISPLAYMODE* pMode) { return 0; }
    HRESULT GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE* pMode) { return 0; }
    HRESULT CheckDeviceType(UINT iAdapter, D3DDEVTYPE DevType, D3DFORMAT DisplayFormat, D3DFORMAT BackBufferFormat, WINBOOL bWindowed) { return 0; }
    HRESULT CheckDeviceFormat(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, DWORD Usage, D3DRESOURCETYPE RType, D3DFORMAT CheckFormat) { return 0; }
    HRESULT CheckDeviceMultiSampleType(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT SurfaceFormat, WINBOOL Windowed, D3DMULTISAMPLE_TYPE MultiSampleType, DWORD* pQualityLevels) { return 0; }
    HRESULT CheckDepthStencilMatch(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, D3DFORMAT RenderTargetFormat, D3DFORMAT DepthStencilFormat) { return 0; }
    HRESULT CheckDeviceFormatConversion(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT SourceFormat, D3DFORMAT TargetFormat) { return 0; }
    HRESULT GetDeviceCaps(UINT Adapter, D3DDEVTYPE DeviceType, D3DCAPS9* pCaps) { return 0; }
    HMONITOR GetAdapterMonitor(UINT Adapter) { return HMONITOR(); }
    HRESULT CreateDevice(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow, DWORD BehaviorFlags, D3DPRESENT_PARAMETERS* pPresentationParameters, struct IDirect3DDevice9** ppReturnedDeviceInterface) { return 0; }
};

struct IDirect3DVolume9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { return 0; }
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { return 0; }
    HRESULT FreePrivateData(REFGUID refguid) { return 0; }
    HRESULT GetContainer(REFIID riid, void** ppContainer) { return 0; }
    HRESULT GetDesc(D3DVOLUME_DESC* pDesc) { return 0; }
    HRESULT LockBox(D3DLOCKED_BOX *locked_box, const D3DBOX *box, DWORD flags) { return 0; }
    HRESULT UnlockBox() { return 0; }
};

struct IDirect3DSwapChain9 : D3D9Unknown {
    HRESULT Present(const RECT *src_rect, const RECT *dst_rect, HWND dst_window_override, const RGNDATA *dirty_region, DWORD flags) { return 0; }
    HRESULT GetFrontBufferData(struct IDirect3DSurface9 *pDestSurface) { return 0; }
    HRESULT GetBackBuffer(UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, struct IDirect3DSurface9 **ppBackBuffer) { return 0; }
    HRESULT GetRasterStatus(D3DRASTER_STATUS *pRasterStatus) { return 0; }
    HRESULT GetDisplayMode(D3DDISPLAYMODE *pMode) { return 0; }
    HRESULT GetDevice(struct IDirect3DDevice9 **ppDevice) { return 0; }
    HRESULT GetPresentParameters(D3DPRESENT_PARAMETERS *pPresentationParameters) { return 0; }
};

struct IDirect3DResource9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { return 0; }
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { return 0; }
    HRESULT FreePrivateData(REFGUID refguid) { return 0; }
    DWORD SetPriority(DWORD PriorityNew) { return (DWORD)0; }
    DWORD GetPriority() { return (DWORD)0; }
    void PreLoad() {}
    D3DRESOURCETYPE GetType() { return D3DRESOURCETYPE(); }
};

struct IDirect3DSurface9 : IDirect3DResource9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { return 0; }
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { return 0; }
    HRESULT FreePrivateData(REFGUID refguid) { return 0; }
    DWORD SetPriority(DWORD PriorityNew) { return (DWORD)0; }
    DWORD GetPriority() { return (DWORD)0; }
    void PreLoad() {}
    D3DRESOURCETYPE GetType() { return D3DRESOURCETYPE(); }
    HRESULT GetContainer(REFIID riid, void** ppContainer) { return 0; }
    HRESULT GetDesc(D3DSURFACE_DESC* pDesc) { return 0; }
    HRESULT LockRect(D3DLOCKED_RECT *locked_rect, const RECT *rect, DWORD flags) { return 0; }
    HRESULT UnlockRect() { return 0; }
    HRESULT GetDC(HDC* phdc) { return 0; }
    HRESULT ReleaseDC(HDC hdc) { return 0; }
};

struct IDirect3DVertexBuffer9 : IDirect3DResource9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { return 0; }
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { return 0; }
    HRESULT FreePrivateData(REFGUID refguid) { return 0; }
    DWORD SetPriority(DWORD PriorityNew) { return (DWORD)0; }
    DWORD GetPriority() { return (DWORD)0; }
    void PreLoad() {}
    D3DRESOURCETYPE GetType() { return D3DRESOURCETYPE(); }
    HRESULT Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags) { return 0; }
    HRESULT Unlock() { return 0; }
    HRESULT GetDesc(D3DVERTEXBUFFER_DESC* pDesc) { return 0; }
};

struct IDirect3DIndexBuffer9 : IDirect3DResource9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { return 0; }
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { return 0; }
    HRESULT FreePrivateData(REFGUID refguid) { return 0; }
    DWORD SetPriority(DWORD PriorityNew) { return (DWORD)0; }
    DWORD GetPriority() { return (DWORD)0; }
    void PreLoad() {}
    D3DRESOURCETYPE GetType() { return D3DRESOURCETYPE(); }
    HRESULT Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags) { return 0; }
    HRESULT Unlock() { return 0; }
    HRESULT GetDesc(D3DINDEXBUFFER_DESC* pDesc) { return 0; }
};

struct IDirect3DBaseTexture9 : IDirect3DResource9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { return 0; }
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { return 0; }
    HRESULT FreePrivateData(REFGUID refguid) { return 0; }
    DWORD SetPriority(DWORD PriorityNew) { return (DWORD)0; }
    DWORD GetPriority() { return (DWORD)0; }
    void PreLoad() {}
    D3DRESOURCETYPE GetType() { return D3DRESOURCETYPE(); }
    DWORD SetLOD(DWORD LODNew) { return (DWORD)0; }
    DWORD GetLOD() { return (DWORD)0; }
    DWORD GetLevelCount() { return (DWORD)0; }
    HRESULT SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType) { return 0; }
    D3DTEXTUREFILTERTYPE GetAutoGenFilterType() { return D3DTEXTUREFILTERTYPE(); }
    void GenerateMipSubLevels() {}
};

struct IDirect3DCubeTexture9 : IDirect3DBaseTexture9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { return 0; }
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { return 0; }
    HRESULT FreePrivateData(REFGUID refguid) { return 0; }
    DWORD SetPriority(DWORD PriorityNew) { return (DWORD)0; }
    DWORD GetPriority() { return (DWORD)0; }
    void PreLoad() {}
    D3DRESOURCETYPE GetType() { return D3DRESOURCETYPE(); }
    DWORD SetLOD(DWORD LODNew) { return (DWORD)0; }
    DWORD GetLOD() { return (DWORD)0; }
    DWORD GetLevelCount() { return (DWORD)0; }
    HRESULT SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType) { return 0; }
    D3DTEXTUREFILTERTYPE GetAutoGenFilterType() { return D3DTEXTUREFILTERTYPE(); }
    void GenerateMipSubLevels() {}
    HRESULT GetLevelDesc(UINT Level,D3DSURFACE_DESC* pDesc) { return 0; }
    HRESULT GetCubeMapSurface(D3DCUBEMAP_FACES FaceType, UINT Level, IDirect3DSurface9** ppCubeMapSurface) { return 0; }
    HRESULT LockRect(D3DCUBEMAP_FACES face, UINT level, D3DLOCKED_RECT *locked_rect, const RECT *rect, DWORD flags) { return 0; }
    HRESULT UnlockRect(D3DCUBEMAP_FACES FaceType, UINT Level) { return 0; }
    HRESULT AddDirtyRect(D3DCUBEMAP_FACES face, const RECT *dirty_rect) { return 0; }
};

struct IDirect3DTexture9 : IDirect3DBaseTexture9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { return 0; }
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { return 0; }
    HRESULT FreePrivateData(REFGUID refguid) { return 0; }
    DWORD SetPriority(DWORD PriorityNew) { return (DWORD)0; }
    DWORD GetPriority() { return (DWORD)0; }
    void PreLoad() {}
    D3DRESOURCETYPE GetType() { return D3DRESOURCETYPE(); }
    DWORD SetLOD(DWORD LODNew) { return (DWORD)0; }
    DWORD GetLOD() { return (DWORD)0; }
    DWORD GetLevelCount() { return (DWORD)0; }
    HRESULT SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType) { return 0; }
    D3DTEXTUREFILTERTYPE GetAutoGenFilterType() { return D3DTEXTUREFILTERTYPE(); }
    void GenerateMipSubLevels() {}
    HRESULT GetLevelDesc(UINT Level, D3DSURFACE_DESC* pDesc) { return 0; }
    HRESULT GetSurfaceLevel(UINT Level, IDirect3DSurface9** ppSurfaceLevel) { return 0; }
    HRESULT LockRect(UINT level, D3DLOCKED_RECT *locked_rect, const RECT *rect, DWORD flags) { return 0; }
    HRESULT UnlockRect(UINT Level) { return 0; }
    HRESULT AddDirtyRect(const RECT *dirty_rect) { return 0; }
};

struct IDirect3DVolumeTexture9 : IDirect3DBaseTexture9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags) { return 0; }
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) { return 0; }
    HRESULT FreePrivateData(REFGUID refguid) { return 0; }
    DWORD SetPriority(DWORD PriorityNew) { return (DWORD)0; }
    DWORD GetPriority() { return (DWORD)0; }
    void PreLoad() {}
    D3DRESOURCETYPE GetType() { return D3DRESOURCETYPE(); }
    DWORD SetLOD(DWORD LODNew) { return (DWORD)0; }
    DWORD GetLOD() { return (DWORD)0; }
    DWORD GetLevelCount() { return (DWORD)0; }
    HRESULT SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType) { return 0; }
    D3DTEXTUREFILTERTYPE GetAutoGenFilterType() { return D3DTEXTUREFILTERTYPE(); }
    void GenerateMipSubLevels() {}
    HRESULT GetLevelDesc(UINT Level, D3DVOLUME_DESC *pDesc) { return 0; }
    HRESULT GetVolumeLevel(UINT Level, IDirect3DVolume9** ppVolumeLevel) { return 0; }
    HRESULT LockBox(UINT level, D3DLOCKED_BOX *locked_box, const D3DBOX *box, DWORD flags) { return 0; }
    HRESULT UnlockBox(UINT Level) { return 0; }
    HRESULT AddDirtyBox(const D3DBOX *dirty_box) { return 0; }
};

struct IDirect3DVertexDeclaration9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT GetDeclaration(D3DVERTEXELEMENT9*, UINT* pNumElements) { return 0; }
};

struct IDirect3DVertexShader9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT GetFunction(void*, UINT* pSizeOfData) { return 0; }
};

struct IDirect3DPixelShader9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT GetFunction(void*, UINT* pSizeOfData) { return 0; }
};

struct IDirect3DStateBlock9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    HRESULT Capture() { return 0; }
    HRESULT Apply() { return 0; }
};

struct IDirect3DQuery9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice) { return 0; }
    D3DQUERYTYPE GetType() { return D3DQUERYTYPE(); }
    DWORD GetDataSize() { return (DWORD)0; }
    HRESULT Issue(DWORD dwIssueFlags) { return 0; }
    HRESULT GetData(void* pData, DWORD dwSize, DWORD dwGetDataFlags) { return 0; }
};

struct IDirect3DDevice9 : D3D9Unknown {
    HRESULT TestCooperativeLevel() { return 0; }
    UINT GetAvailableTextureMem() { return (UINT)0; }
    HRESULT EvictManagedResources() { return 0; }
    HRESULT GetDirect3D(IDirect3D9** ppD3D9) { return 0; }
    HRESULT GetDeviceCaps(D3DCAPS9* pCaps) { return 0; }
    HRESULT GetDisplayMode(UINT iSwapChain, D3DDISPLAYMODE* pMode) { return 0; }
    HRESULT GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS *pParameters) { return 0; }
    HRESULT SetCursorProperties(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface9* pCursorBitmap) { return 0; }
    void SetCursorPosition(int X,int Y, DWORD Flags) {}
    WINBOOL ShowCursor(WINBOOL bShow) { return WINBOOL(); }
    HRESULT CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* pPresentationParameters, IDirect3DSwapChain9** pSwapChain) { return 0; }
    HRESULT GetSwapChain(UINT iSwapChain, IDirect3DSwapChain9** pSwapChain) { return 0; }
    UINT GetNumberOfSwapChains() { return (UINT)0; }
    HRESULT Reset(D3DPRESENT_PARAMETERS* pPresentationParameters) { return 0; }
    HRESULT Present(const RECT *src_rect, const RECT *dst_rect, HWND dst_window_override, const RGNDATA *dirty_region) { return 0; }
    HRESULT GetBackBuffer(UINT iSwapChain, UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface9** ppBackBuffer) { return 0; }
    HRESULT GetRasterStatus(UINT iSwapChain, D3DRASTER_STATUS* pRasterStatus) { return 0; }
    HRESULT SetDialogBoxMode(WINBOOL bEnableDialogs) { return 0; }
    void SetGammaRamp(UINT swapchain_idx, DWORD flags, const D3DGAMMARAMP *ramp) {}
    void GetGammaRamp(UINT iSwapChain, D3DGAMMARAMP* pRamp) {}
    HRESULT CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture9** ppTexture, HANDLE* pSharedHandle) { return 0; }
#if defined(__LP64__)
    HRESULT CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DTexture9>* ppTexture, HANDLE* pSharedHandle) { return 0; }
#endif
    HRESULT CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DVolumeTexture9** ppVolumeTexture, HANDLE* pSharedHandle) { return 0; }
#if defined(__LP64__)
    HRESULT CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DVolumeTexture9>* ppVolumeTexture, HANDLE* pSharedHandle) { return 0; }
#endif
    HRESULT CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DCubeTexture9** ppCubeTexture, HANDLE* pSharedHandle) { return 0; }
#if defined(__LP64__)
    HRESULT CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DCubeTexture9>* ppCubeTexture, HANDLE* pSharedHandle) { return 0; }
#endif
    HRESULT CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE* pSharedHandle) { return 0; }
#if defined(__LP64__)
    HRESULT CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, PtrRt32<IDirect3DVertexBuffer9>* ppVertexBuffer, HANDLE* pSharedHandle) { return 0; }
#endif
    HRESULT CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** ppIndexBuffer, HANDLE* pSharedHandle) { return 0; }
#if defined(__LP64__)
    HRESULT CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DIndexBuffer9>* ppIndexBuffer, HANDLE* pSharedHandle) { return 0; }
#endif
    HRESULT CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, WINBOOL Lockable, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) { return 0; }
    HRESULT CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, WINBOOL Discard, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) { return 0; }
    HRESULT UpdateSurface(IDirect3DSurface9 *src_surface, const RECT *src_rect, IDirect3DSurface9 *dst_surface, const POINT *dst_point) { return 0; }
    HRESULT UpdateTexture(IDirect3DBaseTexture9* pSourceTexture, IDirect3DBaseTexture9* pDestinationTexture) { return 0; }
    HRESULT GetRenderTargetData(IDirect3DSurface9* pRenderTarget, IDirect3DSurface9* pDestSurface) { return 0; }
    HRESULT GetFrontBufferData(UINT iSwapChain, IDirect3DSurface9* pDestSurface) { return 0; }
    HRESULT StretchRect(IDirect3DSurface9 *src_surface, const RECT *src_rect, IDirect3DSurface9 *dst_surface, const RECT *dst_rect, D3DTEXTUREFILTERTYPE filter) { return 0; }
    HRESULT ColorFill(IDirect3DSurface9 *surface, const RECT *rect, D3DCOLOR color) { return 0; }
    HRESULT CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle) { return 0; }
    HRESULT SetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9* pRenderTarget) { return 0; }
    HRESULT GetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9** ppRenderTarget) { return 0; }
    HRESULT SetDepthStencilSurface(IDirect3DSurface9* pNewZStencil) { return 0; }
    HRESULT GetDepthStencilSurface(IDirect3DSurface9** ppZStencilSurface) { return 0; }
    HRESULT BeginScene() { return 0; }
    HRESULT EndScene() { return 0; }
    HRESULT Clear(DWORD rect_count, const D3DRECT *rects, DWORD flags, D3DCOLOR color, float z, DWORD stencil) { return 0; }
    HRESULT SetTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix) { return 0; }
    HRESULT GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix) { return 0; }
    HRESULT MultiplyTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix) { return 0; }
    HRESULT SetViewport(const D3DVIEWPORT9 *viewport) { return 0; }
    HRESULT GetViewport(D3DVIEWPORT9* pViewport) { return 0; }
    HRESULT SetMaterial(const D3DMATERIAL9 *material) { return 0; }
    HRESULT GetMaterial(D3DMATERIAL9* pMaterial) { return 0; }
    HRESULT SetLight(DWORD index, const D3DLIGHT9 *light) { return 0; }
    HRESULT GetLight(DWORD Index, D3DLIGHT9*) { return 0; }
    HRESULT LightEnable(DWORD Index, WINBOOL Enable) { return 0; }
    HRESULT GetLightEnable(DWORD Index, WINBOOL* pEnable) { return 0; }
    HRESULT SetClipPlane(DWORD index, const float *plane) { return 0; }
    HRESULT GetClipPlane(DWORD Index, float* pPlane) { return 0; }
    HRESULT SetRenderState(D3DRENDERSTATETYPE State, DWORD Value) { return 0; }
    HRESULT GetRenderState(D3DRENDERSTATETYPE State, DWORD* pValue) { return 0; }
    HRESULT CreateStateBlock(D3DSTATEBLOCKTYPE Type, IDirect3DStateBlock9** ppSB) { return 0; }
    HRESULT BeginStateBlock() { return 0; }
    HRESULT EndStateBlock(IDirect3DStateBlock9** ppSB) { return 0; }
    HRESULT SetClipStatus(const D3DCLIPSTATUS9 *clip_status) { return 0; }
    HRESULT GetClipStatus(D3DCLIPSTATUS9* pClipStatus) { return 0; }
    HRESULT GetTexture(DWORD Stage, IDirect3DBaseTexture9** ppTexture) { return 0; }
    HRESULT SetTexture(DWORD Stage, IDirect3DBaseTexture9* pTexture) { return 0; }
    HRESULT GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue) { return 0; }
    HRESULT SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value) { return 0; }
    HRESULT GetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue) { return 0; }
    HRESULT SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value) { return 0; }
    HRESULT ValidateDevice(DWORD* pNumPasses) { return 0; }
    HRESULT SetPaletteEntries(UINT palette_idx, const PALETTEENTRY *entries) { return 0; }
    HRESULT GetPaletteEntries(UINT PaletteNumber,PALETTEENTRY* pEntries) { return 0; }
    HRESULT SetCurrentTexturePalette(UINT PaletteNumber) { return 0; }
    HRESULT GetCurrentTexturePalette(UINT *PaletteNumber) { return 0; }
    HRESULT SetScissorRect(const RECT *rect) { return 0; }
    HRESULT GetScissorRect(RECT* pRect) { return 0; }
    HRESULT SetSoftwareVertexProcessing(WINBOOL bSoftware) { return 0; }
    WINBOOL GetSoftwareVertexProcessing() { return WINBOOL(); }
    HRESULT SetNPatchMode(float nSegments) { return 0; }
    float GetNPatchMode() { return (float)0; }
    HRESULT DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount) { return 0; }
    HRESULT DrawIndexedPrimitive(D3DPRIMITIVETYPE, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount) { return 0; }
    HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE primitive_type, UINT primitive_count, const void *data, UINT stride) { return 0; }
    HRESULT DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE primitive_type, UINT min_vertex_idx, UINT vertex_count, UINT primitive_count, const void *index_data, D3DFORMAT index_format, const void *data, UINT stride) { return 0; }
    HRESULT ProcessVertices(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, IDirect3DVertexBuffer9* pDestBuffer, IDirect3DVertexDeclaration9* pVertexDecl, DWORD Flags) { return 0; }
    HRESULT CreateVertexDeclaration(const D3DVERTEXELEMENT9 *elements, IDirect3DVertexDeclaration9 **declaration) { return 0; }
#if defined(__LP64__)
    HRESULT CreateVertexDeclaration(const D3DVERTEXELEMENT9 *elements, PtrRt32<IDirect3DVertexDeclaration9>*declaration) { return 0; }
#endif
    HRESULT SetVertexDeclaration(IDirect3DVertexDeclaration9* pDecl) { return 0; }
    HRESULT GetVertexDeclaration(IDirect3DVertexDeclaration9** ppDecl) { return 0; }
    HRESULT SetFVF(DWORD FVF) { return 0; }
    HRESULT GetFVF(DWORD* pFVF) { return 0; }
    HRESULT CreateVertexShader(const DWORD *byte_code, IDirect3DVertexShader9 **shader) { return 0; }
#if defined(__LP64__)
    HRESULT CreateVertexShader(const DWORD *byte_code, PtrRt32<IDirect3DVertexShader9>*shader) { return 0; }
#endif
    HRESULT SetVertexShader(IDirect3DVertexShader9* pShader) { return 0; }
    HRESULT GetVertexShader(IDirect3DVertexShader9** ppShader) { return 0; }
    HRESULT SetVertexShaderConstantF(UINT reg_idx, const float *data, UINT count) { return 0; }
    HRESULT GetVertexShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount) { return 0; }
    HRESULT SetVertexShaderConstantI(UINT reg_idx, const int *data, UINT count) { return 0; }
    HRESULT GetVertexShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount) { return 0; }
    HRESULT SetVertexShaderConstantB(UINT reg_idx, const WINBOOL *data, UINT count) { return 0; }
    HRESULT GetVertexShaderConstantB(UINT StartRegister, WINBOOL* pConstantData, UINT BoolCount) { return 0; }
    HRESULT SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData, UINT OffsetInBytes, UINT Stride) { return 0; }
    HRESULT GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9** ppStreamData, UINT* OffsetInBytes, UINT* pStride) { return 0; }
    HRESULT SetStreamSourceFreq(UINT StreamNumber, UINT Divider) { return 0; }
    HRESULT GetStreamSourceFreq(UINT StreamNumber, UINT* Divider) { return 0; }
    HRESULT SetIndices(IDirect3DIndexBuffer9* pIndexData) { return 0; }
    HRESULT GetIndices(IDirect3DIndexBuffer9** ppIndexData) { return 0; }
    HRESULT CreatePixelShader(const DWORD *byte_code, IDirect3DPixelShader9 **shader) { return 0; }
#if defined(__LP64__)
    HRESULT CreatePixelShader(const DWORD *byte_code, PtrRt32<IDirect3DPixelShader9>*shader) { return 0; }
#endif
    HRESULT SetPixelShader(IDirect3DPixelShader9* pShader) { return 0; }
    HRESULT GetPixelShader(IDirect3DPixelShader9** ppShader) { return 0; }
    HRESULT SetPixelShaderConstantF(UINT reg_idx, const float *data, UINT count) { return 0; }
    HRESULT GetPixelShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount) { return 0; }
    HRESULT SetPixelShaderConstantI(UINT reg_idx, const int *data, UINT count) { return 0; }
    HRESULT GetPixelShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount) { return 0; }
    HRESULT SetPixelShaderConstantB(UINT reg_idx, const WINBOOL *data, UINT count) { return 0; }
    HRESULT GetPixelShaderConstantB(UINT StartRegister, WINBOOL* pConstantData, UINT BoolCount) { return 0; }
    HRESULT DrawRectPatch(UINT handle, const float *segment_count, const D3DRECTPATCH_INFO *patch_info) { return 0; }
    HRESULT DrawTriPatch(UINT handle, const float *segment_count, const D3DTRIPATCH_INFO *patch_info) { return 0; }
    HRESULT DeletePatch(UINT Handle) { return 0; }
    HRESULT CreateQuery(D3DQUERYTYPE Type, IDirect3DQuery9** ppQuery) { return 0; }
};
