#pragma once
#include <XAudio2.h>
struct XAPO_REGISTRATION_PROPERTIES { GUID clsid; wchar_t FriendlyName[256]; wchar_t CopyrightInfo[256]; UINT32 MajorVersion, MinorVersion, Flags, MinInputBufferCount, MaxInputBufferCount, MinOutputBufferCount, MaxOutputBufferCount; };
struct XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS { const WAVEFORMATEX *pFormat; UINT32 MaxFrameCount; };
struct XAPO_PROCESS_BUFFER_PARAMETERS { void *pBuffer; UINT32 BufferFlags, ValidFrameCount; };
struct IXAPOParameters : IUnknown { virtual void SetParameters(const void *, UINT32) = 0; virtual void GetParameters(void *, UINT32) = 0; };
struct CXAPOBase : IUnknown { LONG m_lReferenceCount;
  HRESULT QueryInterface(REFIID, void **) { return E_FAIL; } ULONG AddRef() { return 1; } ULONG Release() { return 0; } };
