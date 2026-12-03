#include "platform/pads/extended/system_buttons.hpp"
#include <cassert>
#include <vector>
#include <algorithm>
using akira::platform::extended::SystemButtons;
static bool captured=false,blocked=false,held=false,available=true;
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
size_t hidGetHomeButtonStates(HidHomeButtonState* state,size_t){state->buttons=held;return available;}
int main(){
 for(failure=1;failure<=4;++failure){
  {SystemButtons b;assert(!b.activate());assert(!b.active());assert(!blocked);assert(!captured);}
  assert(refs==0);
 }
 failure=0;
 {
  SystemButtons b;assert(b.activate());assert(b.activate());assert(refs==1);assert(captured&&blocked);
  held=true;assert(!b.homeHeld());
  held=false;assert(!b.homeHeld());
  held=true;assert(b.homeHeld());
  available=false;assert(!b.homeHeld());available=true;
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
  assert(b.activate());assert(!b.homeHeld()); // Held HOME does not leak after resuming.
 }
 assert(!captured&&!blocked&&!hook);assert(refs==0);
 { SystemButtons b;failure=4;assert(b.activate(false,true));assert(captured&&!blocked);failure=0; }
 assert(!captured&&!blocked&&!hook);assert(refs==0);

}
