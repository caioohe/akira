#include "platform/pads/extended/system_buttons.hpp"
#include <cassert>
#include <vector>
#include <algorithm>
#include <atomic>
#include <thread>
#include <chrono>
using akira::platform::extended::SystemButtons;
static bool captured=false,blocked=false;
static std::atomic<bool> edge{false};
static int opened=0;
static int failure=0,refs=0;
static AppletHookCookie* hook=nullptr;
static std::vector<AppletHookCookie*> hooks;
Result hidsysInitialize(){ if(failure==1)return 1; ++refs;return 0; }
void hidsysExit(){--refs;}
Result hidsysActivateHomeButton(){return failure==2;}
Result appletSetRequiresCaptureButtonShortPressedMessage(bool value){if(value&&failure==3)return 1;captured=value;return 0;}
Result appletBeginBlockingHomeButtonShortAndLongPressed(s64){if(failure==4)return 1;blocked=true;return 0;}
Result appletEndBlockingHomeButtonShortAndLongPressed(){blocked=false;return 0;}
void appletHook(AppletHookCookie* c,AppletHookFn f,void* ctx){c->callback=f;c->context=ctx;hooks.push_back(c);hook=c;}
void appletUnhook(AppletHookCookie* c){std::erase(hooks,c);hook=hooks.empty()?nullptr:hooks.back();}
Result hidsysAcquireHomeButtonEventHandle(Event*,bool){if(failure==2)return 1;++opened;return 0;}
Result svcSetThreadPriority(int,int){return failure==5?1:0;}
Result eventWait(Event*,uint64_t){
 for(int i=0;i<50;++i){if(edge.load())return 0;std::this_thread::sleep_for(std::chrono::milliseconds(1));}
 return KERNELRESULT(TimedOut);
}
void eventClear(Event*){edge.store(false);}
void eventClose(Event*){--opened;}
void emit(){edge.store(true);for(int i=0;i<500&&edge.load();++i)std::this_thread::sleep_for(std::chrono::milliseconds(1));assert(!edge.load());std::this_thread::sleep_for(std::chrono::milliseconds(2));}
int main(){
 for(failure=1;failure<=5;++failure){
  {SystemButtons b;assert(!b.activate());assert(!b.active());assert(!blocked);assert(!captured);}
  assert(refs==0);assert(opened==0);
 }
 failure=0;
 {
  SystemButtons b;assert(b.activate());assert(b.activate());assert(refs==1);assert(captured&&blocked);
  assert(!b.homeHeld());
  emit();assert(b.homeHeld());assert(b.homeHeld());
  emit();assert(!b.homeHeld());
  emit();emit();assert(b.homeHeld());assert(!b.homeHeld()); // A quick tap survives between polls.
  assert(!b.takeMenuRequest());
  hook->callback(AppletHookType_Other,hook->context);assert(!b.takeMenuRequest());
  hook->callback(AppletHookType_OnCaptureButtonShortPressed,hook->context);assert(b.takeMenuRequest());assert(!b.takeMenuRequest());
  assert(b.activate(false,true));assert(captured&&!blocked);assert(!b.homeHeld());
  hook->callback(AppletHookType_OnCaptureButtonShortPressed,hook->context);assert(b.takeMenuRequest());
  { SystemButtons editor;assert(editor.activate());assert(captured&&blocked); }
  assert(captured&&!blocked&&hook);
  hook->callback(AppletHookType_OnCaptureButtonShortPressed,hook->context);assert(b.takeMenuRequest());
  b.deactivate();b.deactivate();assert(!captured&&!blocked&&!hook);
  assert(!b.homeHeld());
  assert(b.activate());assert(!b.homeHeld());assert(opened==1); // Old edges do not leak after resuming.
 }
 assert(!captured&&!blocked&&!hook);assert(refs==0);assert(opened==0);
 { SystemButtons b;failure=4;assert(b.activate(false,true));assert(captured&&!blocked);failure=0; }
 assert(!captured&&!blocked&&!hook);assert(refs==0);assert(opened==0);

}
