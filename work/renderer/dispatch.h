static HRESULT WINAPI api_QueryInterface(IDirect3D8 *self,REFIID riid,void** ppvObject);
static ULONG WINAPI api_AddRef(IDirect3D8 *self);
static ULONG WINAPI api_Release(IDirect3D8 *self);
static HRESULT WINAPI api_RegisterSoftwareDevice(IDirect3D8 *self,void * pInitializeFunction){Api *o=(Api*)self; return o->real->lpVtbl->RegisterSoftwareDevice(o->real,pInitializeFunction);}
static UINT WINAPI api_GetAdapterCount(IDirect3D8 *self){Api *o=(Api*)self; return o->real->lpVtbl->GetAdapterCount(o->real);}
static HRESULT WINAPI api_GetAdapterIdentifier(IDirect3D8 *self,UINT Adapter,DWORD Flags,D3DADAPTER_IDENTIFIER8 * pIdentifier){Api *o=(Api*)self; return o->real->lpVtbl->GetAdapterIdentifier(o->real,Adapter,Flags,pIdentifier);}
static UINT WINAPI api_GetAdapterModeCount(IDirect3D8 *self,UINT Adapter){Api *o=(Api*)self; return o->real->lpVtbl->GetAdapterModeCount(o->real,Adapter);}
static HRESULT WINAPI api_EnumAdapterModes(IDirect3D8 *self,UINT Adapter,UINT Mode,D3DDISPLAYMODE * pMode){Api *o=(Api*)self; return o->real->lpVtbl->EnumAdapterModes(o->real,Adapter,Mode,pMode);}
static HRESULT WINAPI api_GetAdapterDisplayMode(IDirect3D8 *self,UINT Adapter,D3DDISPLAYMODE * pMode){Api *o=(Api*)self; return o->real->lpVtbl->GetAdapterDisplayMode(o->real,Adapter,pMode);}
static HRESULT WINAPI api_CheckDeviceType(IDirect3D8 *self,UINT Adapter,D3DDEVTYPE CheckType,D3DFORMAT DisplayFormat,D3DFORMAT BackBufferFormat,WINBOOL Windowed){Api *o=(Api*)self; return o->real->lpVtbl->CheckDeviceType(o->real,Adapter,CheckType,DisplayFormat,BackBufferFormat,Windowed);}
static HRESULT WINAPI api_CheckDeviceFormat(IDirect3D8 *self,UINT Adapter,D3DDEVTYPE DeviceType,D3DFORMAT AdapterFormat,DWORD Usage,D3DRESOURCETYPE RType,D3DFORMAT CheckFormat){Api *o=(Api*)self; return o->real->lpVtbl->CheckDeviceFormat(o->real,Adapter,DeviceType,AdapterFormat,Usage,RType,CheckFormat);}
static HRESULT WINAPI api_CheckDeviceMultiSampleType(IDirect3D8 *self,UINT Adapter,D3DDEVTYPE DeviceType,D3DFORMAT SurfaceFormat,WINBOOL Windowed,D3DMULTISAMPLE_TYPE MultiSampleType){Api *o=(Api*)self; return o->real->lpVtbl->CheckDeviceMultiSampleType(o->real,Adapter,DeviceType,SurfaceFormat,Windowed,MultiSampleType);}
static HRESULT WINAPI api_CheckDepthStencilMatch(IDirect3D8 *self,UINT Adapter,D3DDEVTYPE DeviceType,D3DFORMAT AdapterFormat,D3DFORMAT RenderTargetFormat,D3DFORMAT DepthStencilFormat){Api *o=(Api*)self; return o->real->lpVtbl->CheckDepthStencilMatch(o->real,Adapter,DeviceType,AdapterFormat,RenderTargetFormat,DepthStencilFormat);}
static HRESULT WINAPI api_GetDeviceCaps(IDirect3D8 *self,UINT Adapter,D3DDEVTYPE DeviceType,D3DCAPS8 * pCaps){Api *o=(Api*)self; return o->real->lpVtbl->GetDeviceCaps(o->real,Adapter,DeviceType,pCaps);}
static HMONITOR WINAPI api_GetAdapterMonitor(IDirect3D8 *self,UINT Adapter){Api *o=(Api*)self; return o->real->lpVtbl->GetAdapterMonitor(o->real,Adapter);}
static HRESULT WINAPI api_CreateDevice(IDirect3D8 *self,UINT Adapter,D3DDEVTYPE DeviceType,HWND hFocusWindow,DWORD BehaviorFlags,D3DPRESENT_PARAMETERS * pPresentationParameters,struct IDirect3DDevice8 ** ppReturnedDeviceInterface);
static IDirect3D8Vtbl api_methods={api_QueryInterface,
api_AddRef,
api_Release,
api_RegisterSoftwareDevice,
api_GetAdapterCount,
api_GetAdapterIdentifier,
api_GetAdapterModeCount,
api_EnumAdapterModes,
api_GetAdapterDisplayMode,
api_CheckDeviceType,
api_CheckDeviceFormat,
api_CheckDeviceMultiSampleType,
api_CheckDepthStencilMatch,
api_GetDeviceCaps,
api_GetAdapterMonitor,
api_CreateDevice};
static HRESULT WINAPI dev_QueryInterface(IDirect3DDevice8 *self,REFIID riid,void** ppvObject);
static ULONG WINAPI dev_AddRef(IDirect3DDevice8 *self);
static ULONG WINAPI dev_Release(IDirect3DDevice8 *self);
static HRESULT WINAPI dev_TestCooperativeLevel(IDirect3DDevice8 *self){Dev *o=(Dev*)self; return o->real->lpVtbl->TestCooperativeLevel(o->real);}
static UINT WINAPI dev_GetAvailableTextureMem(IDirect3DDevice8 *self){Dev *o=(Dev*)self; return o->real->lpVtbl->GetAvailableTextureMem(o->real);}
static HRESULT WINAPI dev_ResourceManagerDiscardBytes(IDirect3DDevice8 *self,DWORD Bytes){Dev *o=(Dev*)self; return o->real->lpVtbl->ResourceManagerDiscardBytes(o->real,Bytes);}
static HRESULT WINAPI dev_GetDirect3D(IDirect3DDevice8 *self,IDirect3D8 ** ppD3D8);
static HRESULT WINAPI dev_GetDeviceCaps(IDirect3DDevice8 *self,D3DCAPS8 * pCaps){Dev *o=(Dev*)self; return o->real->lpVtbl->GetDeviceCaps(o->real,pCaps);}
static HRESULT WINAPI dev_GetDisplayMode(IDirect3DDevice8 *self,D3DDISPLAYMODE * pMode){Dev *o=(Dev*)self; return o->real->lpVtbl->GetDisplayMode(o->real,pMode);}
static HRESULT WINAPI dev_GetCreationParameters(IDirect3DDevice8 *self,D3DDEVICE_CREATION_PARAMETERS * pParameters){Dev *o=(Dev*)self; return o->real->lpVtbl->GetCreationParameters(o->real,pParameters);}
static HRESULT WINAPI dev_SetCursorProperties(IDirect3DDevice8 *self,UINT XHotSpot,UINT YHotSpot,IDirect3DSurface8 * pCursorBitmap){Dev *o=(Dev*)self; return o->real->lpVtbl->SetCursorProperties(o->real,XHotSpot,YHotSpot,pCursorBitmap);}
static void WINAPI dev_SetCursorPosition(IDirect3DDevice8 *self,UINT XScreenSpace,UINT YScreenSpace,DWORD Flags){Dev *o=(Dev*)self; o->real->lpVtbl->SetCursorPosition(o->real,XScreenSpace,YScreenSpace,Flags);}
static WINBOOL WINAPI dev_ShowCursor(IDirect3DDevice8 *self,WINBOOL bShow){Dev *o=(Dev*)self; return o->real->lpVtbl->ShowCursor(o->real,bShow);}
static HRESULT WINAPI dev_CreateAdditionalSwapChain(IDirect3DDevice8 *self,D3DPRESENT_PARAMETERS * pPresentationParameters,IDirect3DSwapChain8 ** pSwapChain){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateAdditionalSwapChain(o->real,pPresentationParameters,pSwapChain);}
static HRESULT WINAPI dev_Reset(IDirect3DDevice8 *self,D3DPRESENT_PARAMETERS * pPresentationParameters);
static HRESULT WINAPI dev_Present(IDirect3DDevice8 *self,const RECT *src_rect,const RECT *dst_rect,HWND dst_window_override,const RGNDATA *dirty_region);
static HRESULT WINAPI dev_GetBackBuffer(IDirect3DDevice8 *self,UINT BackBuffer,D3DBACKBUFFER_TYPE Type,IDirect3DSurface8 ** ppBackBuffer);
static HRESULT WINAPI dev_GetRasterStatus(IDirect3DDevice8 *self,D3DRASTER_STATUS * pRasterStatus){Dev *o=(Dev*)self; return o->real->lpVtbl->GetRasterStatus(o->real,pRasterStatus);}
static void WINAPI dev_SetGammaRamp(IDirect3DDevice8 *self,DWORD flags,const D3DGAMMARAMP *ramp){Dev *o=(Dev*)self; o->real->lpVtbl->SetGammaRamp(o->real,flags,ramp);}
static void WINAPI dev_GetGammaRamp(IDirect3DDevice8 *self,D3DGAMMARAMP * pRamp){Dev *o=(Dev*)self; o->real->lpVtbl->GetGammaRamp(o->real,pRamp);}
static HRESULT WINAPI dev_CreateTexture(IDirect3DDevice8 *self,UINT Width,UINT Height,UINT Levels,DWORD Usage,D3DFORMAT Format,D3DPOOL Pool,IDirect3DTexture8 ** ppTexture){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateTexture(o->real,Width,Height,Levels,Usage,Format,Pool,ppTexture);}
static HRESULT WINAPI dev_CreateVolumeTexture(IDirect3DDevice8 *self,UINT Width,UINT Height,UINT Depth,UINT Levels,DWORD Usage,D3DFORMAT Format,D3DPOOL Pool,IDirect3DVolumeTexture8 ** ppVolumeTexture){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateVolumeTexture(o->real,Width,Height,Depth,Levels,Usage,Format,Pool,ppVolumeTexture);}
static HRESULT WINAPI dev_CreateCubeTexture(IDirect3DDevice8 *self,UINT EdgeLength,UINT Levels,DWORD Usage,D3DFORMAT Format,D3DPOOL Pool,IDirect3DCubeTexture8 ** ppCubeTexture){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateCubeTexture(o->real,EdgeLength,Levels,Usage,Format,Pool,ppCubeTexture);}
static HRESULT WINAPI dev_CreateVertexBuffer(IDirect3DDevice8 *self,UINT Length,DWORD Usage,DWORD FVF,D3DPOOL Pool,IDirect3DVertexBuffer8 ** ppVertexBuffer){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateVertexBuffer(o->real,Length,Usage,FVF,Pool,ppVertexBuffer);}
static HRESULT WINAPI dev_CreateIndexBuffer(IDirect3DDevice8 *self,UINT Length,DWORD Usage,D3DFORMAT Format,D3DPOOL Pool,IDirect3DIndexBuffer8 ** ppIndexBuffer){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateIndexBuffer(o->real,Length,Usage,Format,Pool,ppIndexBuffer);}
static HRESULT WINAPI dev_CreateRenderTarget(IDirect3DDevice8 *self,UINT Width,UINT Height,D3DFORMAT Format,D3DMULTISAMPLE_TYPE MultiSample,WINBOOL Lockable,IDirect3DSurface8 ** ppSurface){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateRenderTarget(o->real,Width,Height,Format,MultiSample,Lockable,ppSurface);}
static HRESULT WINAPI dev_CreateDepthStencilSurface(IDirect3DDevice8 *self,UINT Width,UINT Height,D3DFORMAT Format,D3DMULTISAMPLE_TYPE MultiSample,IDirect3DSurface8 ** ppSurface){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateDepthStencilSurface(o->real,Width,Height,Format,MultiSample,ppSurface);}
static HRESULT WINAPI dev_CreateImageSurface(IDirect3DDevice8 *self,UINT Width,UINT Height,D3DFORMAT Format,IDirect3DSurface8 ** ppSurface){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateImageSurface(o->real,Width,Height,Format,ppSurface);}
static HRESULT WINAPI dev_CopyRects(IDirect3DDevice8 *self,IDirect3DSurface8 *src_surface,const RECT *src_rects,UINT rect_count,IDirect3DSurface8 *dst_surface,const POINT *dst_points){Dev *o=(Dev*)self; return o->real->lpVtbl->CopyRects(o->real,src_surface,src_rects,rect_count,dst_surface,dst_points);}
static HRESULT WINAPI dev_UpdateTexture(IDirect3DDevice8 *self,IDirect3DBaseTexture8 * pSourceTexture,IDirect3DBaseTexture8 * pDestinationTexture){Dev *o=(Dev*)self; return o->real->lpVtbl->UpdateTexture(o->real,pSourceTexture,pDestinationTexture);}
static HRESULT WINAPI dev_GetFrontBuffer(IDirect3DDevice8 *self,IDirect3DSurface8 * pDestSurface){Dev *o=(Dev*)self; return o->real->lpVtbl->GetFrontBuffer(o->real,pDestSurface);}
static HRESULT WINAPI dev_SetRenderTarget(IDirect3DDevice8 *self,IDirect3DSurface8 * pRenderTarget,IDirect3DSurface8 * pNewZStencil);
static HRESULT WINAPI dev_GetRenderTarget(IDirect3DDevice8 *self,IDirect3DSurface8 ** ppRenderTarget){Dev *o=(Dev*)self; return o->real->lpVtbl->GetRenderTarget(o->real,ppRenderTarget);}
static HRESULT WINAPI dev_GetDepthStencilSurface(IDirect3DDevice8 *self,IDirect3DSurface8 ** ppZStencilSurface){Dev *o=(Dev*)self; return o->real->lpVtbl->GetDepthStencilSurface(o->real,ppZStencilSurface);}
static HRESULT WINAPI dev_BeginScene(IDirect3DDevice8 *self){Dev *o=(Dev*)self; return o->real->lpVtbl->BeginScene(o->real);}
static HRESULT WINAPI dev_EndScene(IDirect3DDevice8 *self){Dev *o=(Dev*)self; return o->real->lpVtbl->EndScene(o->real);}
static HRESULT WINAPI dev_Clear(IDirect3DDevice8 *self,DWORD rect_count,const D3DRECT *rects,DWORD flags,D3DCOLOR color,float z,DWORD stencil){Dev *o=(Dev*)self; return o->real->lpVtbl->Clear(o->real,rect_count,rects,flags,color,z,stencil);}
static HRESULT WINAPI dev_SetTransform(IDirect3DDevice8 *self,D3DTRANSFORMSTATETYPE state,const D3DMATRIX *matrix);
static HRESULT WINAPI dev_GetTransform(IDirect3DDevice8 *self,D3DTRANSFORMSTATETYPE State,D3DMATRIX * pMatrix){Dev *o=(Dev*)self; return o->real->lpVtbl->GetTransform(o->real,State,pMatrix);}
static HRESULT WINAPI dev_MultiplyTransform(IDirect3DDevice8 *self,D3DTRANSFORMSTATETYPE state,const D3DMATRIX *matrix){Dev *o=(Dev*)self; return o->real->lpVtbl->MultiplyTransform(o->real,state,matrix);}
static HRESULT WINAPI dev_SetViewport(IDirect3DDevice8 *self,const D3DVIEWPORT8 *viewport);
static HRESULT WINAPI dev_GetViewport(IDirect3DDevice8 *self,D3DVIEWPORT8 * pViewport);
static HRESULT WINAPI dev_SetMaterial(IDirect3DDevice8 *self,const D3DMATERIAL8 *material){Dev *o=(Dev*)self; return o->real->lpVtbl->SetMaterial(o->real,material);}
static HRESULT WINAPI dev_GetMaterial(IDirect3DDevice8 *self,D3DMATERIAL8 *pMaterial){Dev *o=(Dev*)self; return o->real->lpVtbl->GetMaterial(o->real,pMaterial);}
static HRESULT WINAPI dev_SetLight(IDirect3DDevice8 *self,DWORD index,const D3DLIGHT8 *light){Dev *o=(Dev*)self; return o->real->lpVtbl->SetLight(o->real,index,light);}
static HRESULT WINAPI dev_GetLight(IDirect3DDevice8 *self,DWORD Index,D3DLIGHT8 * pLight){Dev *o=(Dev*)self; return o->real->lpVtbl->GetLight(o->real,Index,pLight);}
static HRESULT WINAPI dev_LightEnable(IDirect3DDevice8 *self,DWORD Index,WINBOOL Enable){Dev *o=(Dev*)self; return o->real->lpVtbl->LightEnable(o->real,Index,Enable);}
static HRESULT WINAPI dev_GetLightEnable(IDirect3DDevice8 *self,DWORD Index,WINBOOL * pEnable){Dev *o=(Dev*)self; return o->real->lpVtbl->GetLightEnable(o->real,Index,pEnable);}
static HRESULT WINAPI dev_SetClipPlane(IDirect3DDevice8 *self,DWORD index,const float *plane){Dev *o=(Dev*)self; return o->real->lpVtbl->SetClipPlane(o->real,index,plane);}
static HRESULT WINAPI dev_GetClipPlane(IDirect3DDevice8 *self,DWORD Index,float * pPlane){Dev *o=(Dev*)self; return o->real->lpVtbl->GetClipPlane(o->real,Index,pPlane);}
static HRESULT WINAPI dev_SetRenderState(IDirect3DDevice8 *self,D3DRENDERSTATETYPE State,DWORD Value){Dev *o=(Dev*)self; return o->real->lpVtbl->SetRenderState(o->real,State,Value);}
static HRESULT WINAPI dev_GetRenderState(IDirect3DDevice8 *self,D3DRENDERSTATETYPE State,DWORD * pValue){Dev *o=(Dev*)self; return o->real->lpVtbl->GetRenderState(o->real,State,pValue);}
static HRESULT WINAPI dev_BeginStateBlock(IDirect3DDevice8 *self){Dev *o=(Dev*)self; return o->real->lpVtbl->BeginStateBlock(o->real);}
static HRESULT WINAPI dev_EndStateBlock(IDirect3DDevice8 *self,DWORD * pToken){Dev *o=(Dev*)self; return o->real->lpVtbl->EndStateBlock(o->real,pToken);}
static HRESULT WINAPI dev_ApplyStateBlock(IDirect3DDevice8 *self,DWORD Token){Dev *o=(Dev*)self; return o->real->lpVtbl->ApplyStateBlock(o->real,Token);}
static HRESULT WINAPI dev_CaptureStateBlock(IDirect3DDevice8 *self,DWORD Token){Dev *o=(Dev*)self; return o->real->lpVtbl->CaptureStateBlock(o->real,Token);}
static HRESULT WINAPI dev_DeleteStateBlock(IDirect3DDevice8 *self,DWORD Token){Dev *o=(Dev*)self; return o->real->lpVtbl->DeleteStateBlock(o->real,Token);}
static HRESULT WINAPI dev_CreateStateBlock(IDirect3DDevice8 *self,D3DSTATEBLOCKTYPE Type,DWORD * pToken){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateStateBlock(o->real,Type,pToken);}
static HRESULT WINAPI dev_SetClipStatus(IDirect3DDevice8 *self,const D3DCLIPSTATUS8 *clip_status){Dev *o=(Dev*)self; return o->real->lpVtbl->SetClipStatus(o->real,clip_status);}
static HRESULT WINAPI dev_GetClipStatus(IDirect3DDevice8 *self,D3DCLIPSTATUS8 * pClipStatus){Dev *o=(Dev*)self; return o->real->lpVtbl->GetClipStatus(o->real,pClipStatus);}
static HRESULT WINAPI dev_GetTexture(IDirect3DDevice8 *self,DWORD Stage,IDirect3DBaseTexture8 ** ppTexture){Dev *o=(Dev*)self; return o->real->lpVtbl->GetTexture(o->real,Stage,ppTexture);}
static HRESULT WINAPI dev_SetTexture(IDirect3DDevice8 *self,DWORD Stage,IDirect3DBaseTexture8 * pTexture);
static HRESULT WINAPI dev_GetTextureStageState(IDirect3DDevice8 *self,DWORD Stage,D3DTEXTURESTAGESTATETYPE Type,DWORD * pValue){Dev *o=(Dev*)self; return o->real->lpVtbl->GetTextureStageState(o->real,Stage,Type,pValue);}
static HRESULT WINAPI dev_SetTextureStageState(IDirect3DDevice8 *self,DWORD Stage,D3DTEXTURESTAGESTATETYPE Type,DWORD Value);
static HRESULT WINAPI dev_ValidateDevice(IDirect3DDevice8 *self,DWORD * pNumPasses){Dev *o=(Dev*)self; return o->real->lpVtbl->ValidateDevice(o->real,pNumPasses);}
static HRESULT WINAPI dev_GetInfo(IDirect3DDevice8 *self,DWORD DevInfoID,void * pDevInfoStruct,DWORD DevInfoStructSize){Dev *o=(Dev*)self; return o->real->lpVtbl->GetInfo(o->real,DevInfoID,pDevInfoStruct,DevInfoStructSize);}
static HRESULT WINAPI dev_SetPaletteEntries(IDirect3DDevice8 *self,UINT palette_idx,const PALETTEENTRY *entries){Dev *o=(Dev*)self; return o->real->lpVtbl->SetPaletteEntries(o->real,palette_idx,entries);}
static HRESULT WINAPI dev_GetPaletteEntries(IDirect3DDevice8 *self,UINT PaletteNumber,PALETTEENTRY * pEntries){Dev *o=(Dev*)self; return o->real->lpVtbl->GetPaletteEntries(o->real,PaletteNumber,pEntries);}
static HRESULT WINAPI dev_SetCurrentTexturePalette(IDirect3DDevice8 *self,UINT PaletteNumber){Dev *o=(Dev*)self; return o->real->lpVtbl->SetCurrentTexturePalette(o->real,PaletteNumber);}
static HRESULT WINAPI dev_GetCurrentTexturePalette(IDirect3DDevice8 *self,UINT * PaletteNumber){Dev *o=(Dev*)self; return o->real->lpVtbl->GetCurrentTexturePalette(o->real,PaletteNumber);}
static HRESULT WINAPI dev_DrawPrimitive(IDirect3DDevice8 *self,D3DPRIMITIVETYPE PrimitiveType,UINT StartVertex,UINT PrimitiveCount);
static HRESULT WINAPI dev_DrawIndexedPrimitive(IDirect3DDevice8 *self,D3DPRIMITIVETYPE PrimitiveType,UINT minIndex,UINT NumVertices,UINT startIndex,UINT primCount);
static HRESULT WINAPI dev_DrawPrimitiveUP(IDirect3DDevice8 *self,D3DPRIMITIVETYPE primitive_type,UINT primitive_count,const void *data,UINT stride);
static HRESULT WINAPI dev_DrawIndexedPrimitiveUP(IDirect3DDevice8 *self,D3DPRIMITIVETYPE primitive_type,UINT min_vertex_idx,UINT vertex_count,UINT primitive_count,const void *index_data,D3DFORMAT index_format,const void *data,UINT stride);
static HRESULT WINAPI dev_ProcessVertices(IDirect3DDevice8 *self,UINT SrcStartIndex,UINT DestIndex,UINT VertexCount,IDirect3DVertexBuffer8 * pDestBuffer,DWORD Flags){Dev *o=(Dev*)self; return o->real->lpVtbl->ProcessVertices(o->real,SrcStartIndex,DestIndex,VertexCount,pDestBuffer,Flags);}
static HRESULT WINAPI dev_CreateVertexShader(IDirect3DDevice8 *self,const DWORD *declaration,const DWORD *byte_code,DWORD *shader,DWORD usage){Dev *o=(Dev*)self; return o->real->lpVtbl->CreateVertexShader(o->real,declaration,byte_code,shader,usage);}
static HRESULT WINAPI dev_SetVertexShader(IDirect3DDevice8 *self,DWORD Handle){Dev *o=(Dev*)self; return o->real->lpVtbl->SetVertexShader(o->real,Handle);}
static HRESULT WINAPI dev_GetVertexShader(IDirect3DDevice8 *self,DWORD * pHandle){Dev *o=(Dev*)self; return o->real->lpVtbl->GetVertexShader(o->real,pHandle);}
static HRESULT WINAPI dev_DeleteVertexShader(IDirect3DDevice8 *self,DWORD Handle){Dev *o=(Dev*)self; return o->real->lpVtbl->DeleteVertexShader(o->real,Handle);}
static HRESULT WINAPI dev_SetVertexShaderConstant(IDirect3DDevice8 *self,DWORD reg_idx,const void *data,DWORD count){Dev *o=(Dev*)self; return o->real->lpVtbl->SetVertexShaderConstant(o->real,reg_idx,data,count);}
static HRESULT WINAPI dev_GetVertexShaderConstant(IDirect3DDevice8 *self,DWORD Register,void * pConstantData,DWORD ConstantCount){Dev *o=(Dev*)self; return o->real->lpVtbl->GetVertexShaderConstant(o->real,Register,pConstantData,ConstantCount);}
static HRESULT WINAPI dev_GetVertexShaderDeclaration(IDirect3DDevice8 *self,DWORD Handle,void * pData,DWORD * pSizeOfData){Dev *o=(Dev*)self; return o->real->lpVtbl->GetVertexShaderDeclaration(o->real,Handle,pData,pSizeOfData);}
static HRESULT WINAPI dev_GetVertexShaderFunction(IDirect3DDevice8 *self,DWORD Handle,void * pData,DWORD * pSizeOfData){Dev *o=(Dev*)self; return o->real->lpVtbl->GetVertexShaderFunction(o->real,Handle,pData,pSizeOfData);}
static HRESULT WINAPI dev_SetStreamSource(IDirect3DDevice8 *self,UINT StreamNumber,IDirect3DVertexBuffer8 * pStreamData,UINT Stride){Dev *o=(Dev*)self; return o->real->lpVtbl->SetStreamSource(o->real,StreamNumber,pStreamData,Stride);}
static HRESULT WINAPI dev_GetStreamSource(IDirect3DDevice8 *self,UINT StreamNumber,IDirect3DVertexBuffer8 ** ppStreamData,UINT * pStride){Dev *o=(Dev*)self; return o->real->lpVtbl->GetStreamSource(o->real,StreamNumber,ppStreamData,pStride);}
static HRESULT WINAPI dev_SetIndices(IDirect3DDevice8 *self,IDirect3DIndexBuffer8 * pIndexData,UINT BaseVertexIndex){Dev *o=(Dev*)self; return o->real->lpVtbl->SetIndices(o->real,pIndexData,BaseVertexIndex);}
static HRESULT WINAPI dev_GetIndices(IDirect3DDevice8 *self,IDirect3DIndexBuffer8 ** ppIndexData,UINT * pBaseVertexIndex){Dev *o=(Dev*)self; return o->real->lpVtbl->GetIndices(o->real,ppIndexData,pBaseVertexIndex);}
static HRESULT WINAPI dev_CreatePixelShader(IDirect3DDevice8 *self,const DWORD *byte_code,DWORD *shader){Dev *o=(Dev*)self; return o->real->lpVtbl->CreatePixelShader(o->real,byte_code,shader);}
static HRESULT WINAPI dev_SetPixelShader(IDirect3DDevice8 *self,DWORD Handle){Dev *o=(Dev*)self; return o->real->lpVtbl->SetPixelShader(o->real,Handle);}
static HRESULT WINAPI dev_GetPixelShader(IDirect3DDevice8 *self,DWORD * pHandle){Dev *o=(Dev*)self; return o->real->lpVtbl->GetPixelShader(o->real,pHandle);}
static HRESULT WINAPI dev_DeletePixelShader(IDirect3DDevice8 *self,DWORD Handle){Dev *o=(Dev*)self; return o->real->lpVtbl->DeletePixelShader(o->real,Handle);}
static HRESULT WINAPI dev_SetPixelShaderConstant(IDirect3DDevice8 *self,DWORD reg_idx,const void *data,DWORD count){Dev *o=(Dev*)self; return o->real->lpVtbl->SetPixelShaderConstant(o->real,reg_idx,data,count);}
static HRESULT WINAPI dev_GetPixelShaderConstant(IDirect3DDevice8 *self,DWORD Register,void * pConstantData,DWORD ConstantCount){Dev *o=(Dev*)self; return o->real->lpVtbl->GetPixelShaderConstant(o->real,Register,pConstantData,ConstantCount);}
static HRESULT WINAPI dev_GetPixelShaderFunction(IDirect3DDevice8 *self,DWORD Handle,void * pData,DWORD * pSizeOfData){Dev *o=(Dev*)self; return o->real->lpVtbl->GetPixelShaderFunction(o->real,Handle,pData,pSizeOfData);}
static HRESULT WINAPI dev_DrawRectPatch(IDirect3DDevice8 *self,UINT handle,const float *segment_count,const D3DRECTPATCH_INFO *patch_info){Dev *o=(Dev*)self; return o->real->lpVtbl->DrawRectPatch(o->real,handle,segment_count,patch_info);}
static HRESULT WINAPI dev_DrawTriPatch(IDirect3DDevice8 *self,UINT handle,const float *segment_count,const D3DTRIPATCH_INFO *patch_info){Dev *o=(Dev*)self; return o->real->lpVtbl->DrawTriPatch(o->real,handle,segment_count,patch_info);}
static HRESULT WINAPI dev_DeletePatch(IDirect3DDevice8 *self,UINT Handle){Dev *o=(Dev*)self; return o->real->lpVtbl->DeletePatch(o->real,Handle);}
static IDirect3DDevice8Vtbl dev_methods={dev_QueryInterface,
dev_AddRef,
dev_Release,
dev_TestCooperativeLevel,
dev_GetAvailableTextureMem,
dev_ResourceManagerDiscardBytes,
dev_GetDirect3D,
dev_GetDeviceCaps,
dev_GetDisplayMode,
dev_GetCreationParameters,
dev_SetCursorProperties,
dev_SetCursorPosition,
dev_ShowCursor,
dev_CreateAdditionalSwapChain,
dev_Reset,
dev_Present,
dev_GetBackBuffer,
dev_GetRasterStatus,
dev_SetGammaRamp,
dev_GetGammaRamp,
dev_CreateTexture,
dev_CreateVolumeTexture,
dev_CreateCubeTexture,
dev_CreateVertexBuffer,
dev_CreateIndexBuffer,
dev_CreateRenderTarget,
dev_CreateDepthStencilSurface,
dev_CreateImageSurface,
dev_CopyRects,
dev_UpdateTexture,
dev_GetFrontBuffer,
dev_SetRenderTarget,
dev_GetRenderTarget,
dev_GetDepthStencilSurface,
dev_BeginScene,
dev_EndScene,
dev_Clear,
dev_SetTransform,
dev_GetTransform,
dev_MultiplyTransform,
dev_SetViewport,
dev_GetViewport,
dev_SetMaterial,
dev_GetMaterial,
dev_SetLight,
dev_GetLight,
dev_LightEnable,
dev_GetLightEnable,
dev_SetClipPlane,
dev_GetClipPlane,
dev_SetRenderState,
dev_GetRenderState,
dev_BeginStateBlock,
dev_EndStateBlock,
dev_ApplyStateBlock,
dev_CaptureStateBlock,
dev_DeleteStateBlock,
dev_CreateStateBlock,
dev_SetClipStatus,
dev_GetClipStatus,
dev_GetTexture,
dev_SetTexture,
dev_GetTextureStageState,
dev_SetTextureStageState,
dev_ValidateDevice,
dev_GetInfo,
dev_SetPaletteEntries,
dev_GetPaletteEntries,
dev_SetCurrentTexturePalette,
dev_GetCurrentTexturePalette,
dev_DrawPrimitive,
dev_DrawIndexedPrimitive,
dev_DrawPrimitiveUP,
dev_DrawIndexedPrimitiveUP,
dev_ProcessVertices,
dev_CreateVertexShader,
dev_SetVertexShader,
dev_GetVertexShader,
dev_DeleteVertexShader,
dev_SetVertexShaderConstant,
dev_GetVertexShaderConstant,
dev_GetVertexShaderDeclaration,
dev_GetVertexShaderFunction,
dev_SetStreamSource,
dev_GetStreamSource,
dev_SetIndices,
dev_GetIndices,
dev_CreatePixelShader,
dev_SetPixelShader,
dev_GetPixelShader,
dev_DeletePixelShader,
dev_SetPixelShaderConstant,
dev_GetPixelShaderConstant,
dev_GetPixelShaderFunction,
dev_DrawRectPatch,
dev_DrawTriPatch,
dev_DeletePatch};
