#pragma once
#include <cstddef>
#include <cstdint>
using Result=uint32_t;
using s64=int64_t;
#define R_SUCCEEDED(rc) ((rc)==0)
#define R_FAILED(rc) ((rc)!=0)
enum AppletHookType { AppletHookType_OnCaptureButtonShortPressed, AppletHookType_Other };
using AppletHookFn=void(*)(AppletHookType,void*);
struct AppletHookCookie { AppletHookFn callback{}; void* context{}; };
struct HidHomeButtonState { uint64_t sampling_number; uint64_t buttons; };
Result hidsysInitialize();
void hidsysExit();
Result hidsysActivateHomeButton();
Result appletSetRequiresCaptureButtonShortPressedMessage(bool);
Result appletBeginBlockingHomeButtonShortAndLongPressed(s64);
Result appletEndBlockingHomeButtonShortAndLongPressed();
void appletHook(AppletHookCookie*,AppletHookFn,void*);
void appletUnhook(AppletHookCookie*);
size_t hidGetHomeButtonStates(HidHomeButtonState*,size_t);
struct Event {};
#define CUR_THREAD_HANDLE 0
#define KERNELRESULT(name) 99
Result hidsysAcquireHomeButtonEventHandle(Event*,bool);
Result svcSetThreadPriority(int,int);
Result eventWait(Event*,uint64_t);
void eventClear(Event*);
void eventClose(Event*);
