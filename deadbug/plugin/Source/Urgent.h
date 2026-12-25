// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Tells the computer that this thread makes sound and can't wait
#ifdef _WIN32
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
 #undef near
 #undef far
namespace rosin { inline void urgent()      // the class Windows keeps for audio, if it will have us
{
    SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); if (auto* dll = LoadLibraryW (L"avrt.dll")) if (auto* ask = (HANDLE (WINAPI*) (LPCWSTR, LPDWORD)) (void*) GetProcAddress (dll, "AvSetMmThreadCharacteristicsW")) { DWORD task = 0; ask (L"Pro Audio", &task); }
} }
#elif defined (__APPLE__)
 #include <pthread.h>
 #include <pthread/qos.h>
namespace rosin { inline void urgent() { pthread_set_qos_class_self_np (QOS_CLASS_USER_INTERACTIVE, 0); } }
#else
namespace rosin { inline void urgent() {} }
#endif
