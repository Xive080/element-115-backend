#pragma once
#include <Windows.h>
struct WAVEFORMATEX { WORD wFormatTag, nChannels; DWORD nSamplesPerSec, nAvgBytesPerSec; WORD nBlockAlign, wBitsPerSample, cbSize; };
struct IXAudio2; struct IXAudio2Voice; struct IXAudio2SourceVoice; struct IXAudio2SubmixVoice; struct IXAudio2MasteringVoice;
// H6a (sonido): tipos minimos para que compile sound/snd_driver_xaudio2.h tal cual. El driver XAudio2 NO se compila:
// harness2/h5_audio.cpp implementa SD_* con su propio mezclador (miniaudio). Estos tipos solo dan forma a g_sd/StreamVoice.
#ifndef H0_XAUDIO2_H6A
#define H0_XAUDIO2_H6A
#ifndef STDMETHOD_
#define STDMETHOD_(t, m) virtual t m
#endif
#ifndef THIS_
#define THIS_
#define THIS void
#endif
static inline void OutputDebugStringA(const char *) {}
struct ADPCMCOEFSET { short iCoef1, iCoef2; };
struct WAVEFORMATEXTENSIBLE { WAVEFORMATEX Format; union { WORD wValidBitsPerSample; WORD wSamplesPerBlock; WORD wReserved; } Samples; DWORD dwChannelMask; GUID SubFormat; };
struct XAUDIO2_BUFFER { UINT32 Flags, AudioBytes; const unsigned char *pAudioData; UINT32 PlayBegin, PlayLength, LoopBegin, LoopLength, LoopCount; void *pContext; };
struct XAUDIO2_BUFFER_WMA { const UINT32 *pDecodedPacketCumulativeBytes; UINT32 PacketCount; };
struct XAUDIO2_DEVICE_DETAILS { wchar_t DeviceID[256]; wchar_t DisplayName[256]; int Role; WAVEFORMATEXTENSIBLE OutputFormat; };
struct XAUDIO2_VOICE_DETAILS { UINT32 CreationFlags, InputChannels, InputSampleRate; };
struct XAUDIO2_PERFORMANCE_DATA { UINT64 AudioCyclesSinceLastQuery, TotalCyclesSinceLastQuery; UINT32 MinimumCyclesPerQuantum, MaximumCyclesPerQuantum, MemoryUsageInBytes, CurrentLatencyInSamples, GlitchesSinceEngineStarted, ActiveSourceVoiceCount, TotalSourceVoiceCount, ActiveSubmixVoiceCount, ActiveResamplerCount, ActiveMatrixMixCount, ActiveXmaSourceVoices, ActiveXmaStreams; };
typedef UINT32 XAUDIO2_WINDOWS_PROCESSOR_SPECIFIER;
struct XAUDIO2_VOICE_STATE { void *pCurrentBufferContext; UINT32 BuffersQueued; UINT64 SamplesPlayed; };
struct IXAudio2VoiceCallback { virtual ~IXAudio2VoiceCallback() {} };
#endif
