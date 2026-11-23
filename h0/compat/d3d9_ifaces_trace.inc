// GENERADO por gen_d3d9.py desde las firmas de mingw-w64 d3d9.h. Clases concretas no virtuales, metodos stub.
struct IDirect3D9 : D3D9Unknown {
    HRESULT RegisterSoftwareDevice(void* pInitializeFunction);
    UINT GetAdapterCount();
    HRESULT GetAdapterIdentifier(UINT Adapter, DWORD Flags, D3DADAPTER_IDENTIFIER9* pIdentifier);
    UINT GetAdapterModeCount(UINT Adapter, D3DFORMAT Format);
    HRESULT EnumAdapterModes(UINT Adapter, D3DFORMAT Format, UINT Mode, D3DDISPLAYMODE* pMode);
    HRESULT GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE* pMode);
    HRESULT CheckDeviceType(UINT iAdapter, D3DDEVTYPE DevType, D3DFORMAT DisplayFormat, D3DFORMAT BackBufferFormat, WINBOOL bWindowed);
    HRESULT CheckDeviceFormat(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, DWORD Usage, D3DRESOURCETYPE RType, D3DFORMAT CheckFormat);
    HRESULT CheckDeviceMultiSampleType(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT SurfaceFormat, WINBOOL Windowed, D3DMULTISAMPLE_TYPE MultiSampleType, DWORD* pQualityLevels);
    HRESULT CheckDepthStencilMatch(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, D3DFORMAT RenderTargetFormat, D3DFORMAT DepthStencilFormat);
    HRESULT CheckDeviceFormatConversion(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT SourceFormat, D3DFORMAT TargetFormat);
    HRESULT GetDeviceCaps(UINT Adapter, D3DDEVTYPE DeviceType, D3DCAPS9* pCaps);
    HMONITOR GetAdapterMonitor(UINT Adapter);
    HRESULT CreateDevice(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow, DWORD BehaviorFlags, D3DPRESENT_PARAMETERS* pPresentationParameters, struct IDirect3DDevice9** ppReturnedDeviceInterface);
};

struct IDirect3DVolume9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags);
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData);
    HRESULT FreePrivateData(REFGUID refguid);
    HRESULT GetContainer(REFIID riid, void** ppContainer);
    HRESULT GetDesc(D3DVOLUME_DESC* pDesc);
    HRESULT LockBox(D3DLOCKED_BOX *locked_box, const D3DBOX *box, DWORD flags);
    HRESULT UnlockBox();
};

struct IDirect3DSwapChain9 : D3D9Unknown {
    HRESULT Present(const RECT *src_rect, const RECT *dst_rect, HWND dst_window_override, const RGNDATA *dirty_region, DWORD flags);
    HRESULT GetFrontBufferData(struct IDirect3DSurface9 *pDestSurface);
    HRESULT GetBackBuffer(UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, struct IDirect3DSurface9 **ppBackBuffer);
    HRESULT GetRasterStatus(D3DRASTER_STATUS *pRasterStatus);
    HRESULT GetDisplayMode(D3DDISPLAYMODE *pMode);
    HRESULT GetDevice(struct IDirect3DDevice9 **ppDevice);
    HRESULT GetPresentParameters(D3DPRESENT_PARAMETERS *pPresentationParameters);
};

struct IDirect3DResource9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags);
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData);
    HRESULT FreePrivateData(REFGUID refguid);
    DWORD SetPriority(DWORD PriorityNew);
    DWORD GetPriority();
    void PreLoad();
    D3DRESOURCETYPE GetType();
};

struct IDirect3DSurface9 : IDirect3DResource9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags);
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData);
    HRESULT FreePrivateData(REFGUID refguid);
    DWORD SetPriority(DWORD PriorityNew);
    DWORD GetPriority();
    void PreLoad();
    D3DRESOURCETYPE GetType();
    HRESULT GetContainer(REFIID riid, void** ppContainer);
    HRESULT GetDesc(D3DSURFACE_DESC* pDesc);
    HRESULT LockRect(D3DLOCKED_RECT *locked_rect, const RECT *rect, DWORD flags);
    HRESULT UnlockRect();
    HRESULT GetDC(HDC* phdc);
    HRESULT ReleaseDC(HDC hdc);
};

struct IDirect3DVertexBuffer9 : IDirect3DResource9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags);
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData);
    HRESULT FreePrivateData(REFGUID refguid);
    DWORD SetPriority(DWORD PriorityNew);
    DWORD GetPriority();
    void PreLoad();
    D3DRESOURCETYPE GetType();
    HRESULT Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags);
    HRESULT Unlock();
    HRESULT GetDesc(D3DVERTEXBUFFER_DESC* pDesc);
};

struct IDirect3DIndexBuffer9 : IDirect3DResource9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags);
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData);
    HRESULT FreePrivateData(REFGUID refguid);
    DWORD SetPriority(DWORD PriorityNew);
    DWORD GetPriority();
    void PreLoad();
    D3DRESOURCETYPE GetType();
    HRESULT Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags);
    HRESULT Unlock();
    HRESULT GetDesc(D3DINDEXBUFFER_DESC* pDesc);
};

struct IDirect3DBaseTexture9 : IDirect3DResource9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags);
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData);
    HRESULT FreePrivateData(REFGUID refguid);
    DWORD SetPriority(DWORD PriorityNew);
    DWORD GetPriority();
    void PreLoad();
    D3DRESOURCETYPE GetType();
    DWORD SetLOD(DWORD LODNew);
    DWORD GetLOD();
    DWORD GetLevelCount();
    HRESULT SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType);
    D3DTEXTUREFILTERTYPE GetAutoGenFilterType();
    void GenerateMipSubLevels();
};

struct IDirect3DCubeTexture9 : IDirect3DBaseTexture9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags);
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData);
    HRESULT FreePrivateData(REFGUID refguid);
    DWORD SetPriority(DWORD PriorityNew);
    DWORD GetPriority();
    void PreLoad();
    D3DRESOURCETYPE GetType();
    DWORD SetLOD(DWORD LODNew);
    DWORD GetLOD();
    DWORD GetLevelCount();
    HRESULT SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType);
    D3DTEXTUREFILTERTYPE GetAutoGenFilterType();
    void GenerateMipSubLevels();
    HRESULT GetLevelDesc(UINT Level,D3DSURFACE_DESC* pDesc);
    HRESULT GetCubeMapSurface(D3DCUBEMAP_FACES FaceType, UINT Level, IDirect3DSurface9** ppCubeMapSurface);
    HRESULT LockRect(D3DCUBEMAP_FACES face, UINT level, D3DLOCKED_RECT *locked_rect, const RECT *rect, DWORD flags);
    HRESULT UnlockRect(D3DCUBEMAP_FACES FaceType, UINT Level);
    HRESULT AddDirtyRect(D3DCUBEMAP_FACES face, const RECT *dirty_rect);
};

struct IDirect3DTexture9 : IDirect3DBaseTexture9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags);
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData);
    HRESULT FreePrivateData(REFGUID refguid);
    DWORD SetPriority(DWORD PriorityNew);
    DWORD GetPriority();
    void PreLoad();
    D3DRESOURCETYPE GetType();
    DWORD SetLOD(DWORD LODNew);
    DWORD GetLOD();
    DWORD GetLevelCount();
    HRESULT SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType);
    D3DTEXTUREFILTERTYPE GetAutoGenFilterType();
    void GenerateMipSubLevels();
    HRESULT GetLevelDesc(UINT Level, D3DSURFACE_DESC* pDesc);
    HRESULT GetSurfaceLevel(UINT Level, IDirect3DSurface9** ppSurfaceLevel);
    HRESULT LockRect(UINT level, D3DLOCKED_RECT *locked_rect, const RECT *rect, DWORD flags);
    HRESULT UnlockRect(UINT Level);
    HRESULT AddDirtyRect(const RECT *dirty_rect);
};

struct IDirect3DVolumeTexture9 : IDirect3DBaseTexture9 {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT SetPrivateData(REFGUID guid, const void *data, DWORD data_size, DWORD flags);
    HRESULT GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData);
    HRESULT FreePrivateData(REFGUID refguid);
    DWORD SetPriority(DWORD PriorityNew);
    DWORD GetPriority();
    void PreLoad();
    D3DRESOURCETYPE GetType();
    DWORD SetLOD(DWORD LODNew);
    DWORD GetLOD();
    DWORD GetLevelCount();
    HRESULT SetAutoGenFilterType(D3DTEXTUREFILTERTYPE FilterType);
    D3DTEXTUREFILTERTYPE GetAutoGenFilterType();
    void GenerateMipSubLevels();
    HRESULT GetLevelDesc(UINT Level, D3DVOLUME_DESC *pDesc);
    HRESULT GetVolumeLevel(UINT Level, IDirect3DVolume9** ppVolumeLevel);
    HRESULT LockBox(UINT level, D3DLOCKED_BOX *locked_box, const D3DBOX *box, DWORD flags);
    HRESULT UnlockBox(UINT Level);
    HRESULT AddDirtyBox(const D3DBOX *dirty_box);
};

struct IDirect3DVertexDeclaration9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT GetDeclaration(D3DVERTEXELEMENT9*, UINT* pNumElements);
};

struct IDirect3DVertexShader9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT GetFunction(void*, UINT* pSizeOfData);
};

struct IDirect3DPixelShader9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT GetFunction(void*, UINT* pSizeOfData);
};

struct IDirect3DStateBlock9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    HRESULT Capture();
    HRESULT Apply();
};

struct IDirect3DQuery9 : D3D9Unknown {
    HRESULT GetDevice(struct IDirect3DDevice9** ppDevice);
    D3DQUERYTYPE GetType();
    DWORD GetDataSize();
    HRESULT Issue(DWORD dwIssueFlags);
    HRESULT GetData(void* pData, DWORD dwSize, DWORD dwGetDataFlags);
};

struct IDirect3DDevice9 : D3D9Unknown {
    HRESULT TestCooperativeLevel();
    UINT GetAvailableTextureMem();
    HRESULT EvictManagedResources();
    HRESULT GetDirect3D(IDirect3D9** ppD3D9);
    HRESULT GetDeviceCaps(D3DCAPS9* pCaps);
    HRESULT GetDisplayMode(UINT iSwapChain, D3DDISPLAYMODE* pMode);
    HRESULT GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS *pParameters);
    HRESULT SetCursorProperties(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface9* pCursorBitmap);
    void SetCursorPosition(int X,int Y, DWORD Flags);
    WINBOOL ShowCursor(WINBOOL bShow);
    HRESULT CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* pPresentationParameters, IDirect3DSwapChain9** pSwapChain);
    HRESULT GetSwapChain(UINT iSwapChain, IDirect3DSwapChain9** pSwapChain);
    UINT GetNumberOfSwapChains();
    HRESULT Reset(D3DPRESENT_PARAMETERS* pPresentationParameters);
    HRESULT Present(const RECT *src_rect, const RECT *dst_rect, HWND dst_window_override, const RGNDATA *dirty_region);
    HRESULT GetBackBuffer(UINT iSwapChain, UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface9** ppBackBuffer);
    HRESULT GetRasterStatus(UINT iSwapChain, D3DRASTER_STATUS* pRasterStatus);
    HRESULT SetDialogBoxMode(WINBOOL bEnableDialogs);
    void SetGammaRamp(UINT swapchain_idx, DWORD flags, const D3DGAMMARAMP *ramp);
    void GetGammaRamp(UINT iSwapChain, D3DGAMMARAMP* pRamp);
    HRESULT CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture9** ppTexture, HANDLE* pSharedHandle);
#if defined(__LP64__)
    HRESULT CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DTexture9>* ppTexture, HANDLE* pSharedHandle);
#endif
    HRESULT CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DVolumeTexture9** ppVolumeTexture, HANDLE* pSharedHandle);
#if defined(__LP64__)
    HRESULT CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DVolumeTexture9>* ppVolumeTexture, HANDLE* pSharedHandle);
#endif
    HRESULT CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DCubeTexture9** ppCubeTexture, HANDLE* pSharedHandle);
#if defined(__LP64__)
    HRESULT CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DCubeTexture9>* ppCubeTexture, HANDLE* pSharedHandle);
#endif
    HRESULT CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE* pSharedHandle);
#if defined(__LP64__)
    HRESULT CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, PtrRt32<IDirect3DVertexBuffer9>* ppVertexBuffer, HANDLE* pSharedHandle);
#endif
    HRESULT CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** ppIndexBuffer, HANDLE* pSharedHandle);
#if defined(__LP64__)
    HRESULT CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, PtrRt32<IDirect3DIndexBuffer9>* ppIndexBuffer, HANDLE* pSharedHandle);
#endif
    HRESULT CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, WINBOOL Lockable, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle);
    HRESULT CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, WINBOOL Discard, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle);
    HRESULT UpdateSurface(IDirect3DSurface9 *src_surface, const RECT *src_rect, IDirect3DSurface9 *dst_surface, const POINT *dst_point);
    HRESULT UpdateTexture(IDirect3DBaseTexture9* pSourceTexture, IDirect3DBaseTexture9* pDestinationTexture);
    HRESULT GetRenderTargetData(IDirect3DSurface9* pRenderTarget, IDirect3DSurface9* pDestSurface);
    HRESULT GetFrontBufferData(UINT iSwapChain, IDirect3DSurface9* pDestSurface);
    HRESULT StretchRect(IDirect3DSurface9 *src_surface, const RECT *src_rect, IDirect3DSurface9 *dst_surface, const RECT *dst_rect, D3DTEXTUREFILTERTYPE filter);
    HRESULT ColorFill(IDirect3DSurface9 *surface, const RECT *rect, D3DCOLOR color);
    HRESULT CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle);
    HRESULT SetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9* pRenderTarget);
    HRESULT GetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9** ppRenderTarget);
    HRESULT SetDepthStencilSurface(IDirect3DSurface9* pNewZStencil);
    HRESULT GetDepthStencilSurface(IDirect3DSurface9** ppZStencilSurface);
    HRESULT BeginScene();
    HRESULT EndScene();
    HRESULT Clear(DWORD rect_count, const D3DRECT *rects, DWORD flags, D3DCOLOR color, float z, DWORD stencil);
    HRESULT SetTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix);
    HRESULT GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix);
    HRESULT MultiplyTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix);
    HRESULT SetViewport(const D3DVIEWPORT9 *viewport);
    HRESULT GetViewport(D3DVIEWPORT9* pViewport);
    HRESULT SetMaterial(const D3DMATERIAL9 *material);
    HRESULT GetMaterial(D3DMATERIAL9* pMaterial);
    HRESULT SetLight(DWORD index, const D3DLIGHT9 *light);
    HRESULT GetLight(DWORD Index, D3DLIGHT9*);
    HRESULT LightEnable(DWORD Index, WINBOOL Enable);
    HRESULT GetLightEnable(DWORD Index, WINBOOL* pEnable);
    HRESULT SetClipPlane(DWORD index, const float *plane);
    HRESULT GetClipPlane(DWORD Index, float* pPlane);
    HRESULT SetRenderState(D3DRENDERSTATETYPE State, DWORD Value);
    HRESULT GetRenderState(D3DRENDERSTATETYPE State, DWORD* pValue);
    HRESULT CreateStateBlock(D3DSTATEBLOCKTYPE Type, IDirect3DStateBlock9** ppSB);
    HRESULT BeginStateBlock();
    HRESULT EndStateBlock(IDirect3DStateBlock9** ppSB);
    HRESULT SetClipStatus(const D3DCLIPSTATUS9 *clip_status);
    HRESULT GetClipStatus(D3DCLIPSTATUS9* pClipStatus);
    HRESULT GetTexture(DWORD Stage, IDirect3DBaseTexture9** ppTexture);
    HRESULT SetTexture(DWORD Stage, IDirect3DBaseTexture9* pTexture);
    HRESULT GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue);
    HRESULT SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value);
    HRESULT GetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue);
    HRESULT SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value);
    HRESULT ValidateDevice(DWORD* pNumPasses);
    HRESULT SetPaletteEntries(UINT palette_idx, const PALETTEENTRY *entries);
    HRESULT GetPaletteEntries(UINT PaletteNumber,PALETTEENTRY* pEntries);
    HRESULT SetCurrentTexturePalette(UINT PaletteNumber);
    HRESULT GetCurrentTexturePalette(UINT *PaletteNumber);
    HRESULT SetScissorRect(const RECT *rect);
    HRESULT GetScissorRect(RECT* pRect);
    HRESULT SetSoftwareVertexProcessing(WINBOOL bSoftware);
    WINBOOL GetSoftwareVertexProcessing();
    HRESULT SetNPatchMode(float nSegments);
    float GetNPatchMode();
    HRESULT DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount);
    HRESULT DrawIndexedPrimitive(D3DPRIMITIVETYPE, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount);
    HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE primitive_type, UINT primitive_count, const void *data, UINT stride);
    HRESULT DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE primitive_type, UINT min_vertex_idx, UINT vertex_count, UINT primitive_count, const void *index_data, D3DFORMAT index_format, const void *data, UINT stride);
    HRESULT ProcessVertices(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, IDirect3DVertexBuffer9* pDestBuffer, IDirect3DVertexDeclaration9* pVertexDecl, DWORD Flags);
    HRESULT CreateVertexDeclaration(const D3DVERTEXELEMENT9 *elements, IDirect3DVertexDeclaration9 **declaration);
#if defined(__LP64__)
    HRESULT CreateVertexDeclaration(const D3DVERTEXELEMENT9 *elements, PtrRt32<IDirect3DVertexDeclaration9>*declaration);
#endif
    HRESULT SetVertexDeclaration(IDirect3DVertexDeclaration9* pDecl);
    HRESULT GetVertexDeclaration(IDirect3DVertexDeclaration9** ppDecl);
    HRESULT SetFVF(DWORD FVF);
    HRESULT GetFVF(DWORD* pFVF);
    HRESULT CreateVertexShader(const DWORD *byte_code, IDirect3DVertexShader9 **shader);
#if defined(__LP64__)
    HRESULT CreateVertexShader(const DWORD *byte_code, PtrRt32<IDirect3DVertexShader9>*shader);
#endif
    HRESULT SetVertexShader(IDirect3DVertexShader9* pShader);
    HRESULT GetVertexShader(IDirect3DVertexShader9** ppShader);
    HRESULT SetVertexShaderConstantF(UINT reg_idx, const float *data, UINT count);
    HRESULT GetVertexShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount);
    HRESULT SetVertexShaderConstantI(UINT reg_idx, const int *data, UINT count);
    HRESULT GetVertexShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount);
    HRESULT SetVertexShaderConstantB(UINT reg_idx, const WINBOOL *data, UINT count);
    HRESULT GetVertexShaderConstantB(UINT StartRegister, WINBOOL* pConstantData, UINT BoolCount);
    HRESULT SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData, UINT OffsetInBytes, UINT Stride);
    HRESULT GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9** ppStreamData, UINT* OffsetInBytes, UINT* pStride);
    HRESULT SetStreamSourceFreq(UINT StreamNumber, UINT Divider);
    HRESULT GetStreamSourceFreq(UINT StreamNumber, UINT* Divider);
    HRESULT SetIndices(IDirect3DIndexBuffer9* pIndexData);
    HRESULT GetIndices(IDirect3DIndexBuffer9** ppIndexData);
    HRESULT CreatePixelShader(const DWORD *byte_code, IDirect3DPixelShader9 **shader);
#if defined(__LP64__)
    HRESULT CreatePixelShader(const DWORD *byte_code, PtrRt32<IDirect3DPixelShader9>*shader);
#endif
    HRESULT SetPixelShader(IDirect3DPixelShader9* pShader);
    HRESULT GetPixelShader(IDirect3DPixelShader9** ppShader);
    HRESULT SetPixelShaderConstantF(UINT reg_idx, const float *data, UINT count);
    HRESULT GetPixelShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount);
    HRESULT SetPixelShaderConstantI(UINT reg_idx, const int *data, UINT count);
    HRESULT GetPixelShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount);
    HRESULT SetPixelShaderConstantB(UINT reg_idx, const WINBOOL *data, UINT count);
    HRESULT GetPixelShaderConstantB(UINT StartRegister, WINBOOL* pConstantData, UINT BoolCount);
    HRESULT DrawRectPatch(UINT handle, const float *segment_count, const D3DRECTPATCH_INFO *patch_info);
    HRESULT DrawTriPatch(UINT handle, const float *segment_count, const D3DTRIPATCH_INFO *patch_info);
    HRESULT DeletePatch(UINT Handle);
    HRESULT CreateQuery(D3DQUERYTYPE Type, IDirect3DQuery9** ppQuery);
};
