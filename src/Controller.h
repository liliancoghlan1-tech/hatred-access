#include <Xinput.h>

namespace pad {
constexpr WORD up=XINPUT_GAMEPAD_DPAD_UP, down=XINPUT_GAMEPAD_DPAD_DOWN;
constexpr WORD left=XINPUT_GAMEPAD_DPAD_LEFT, right=XINPUT_GAMEPAD_DPAD_RIGHT;
constexpr WORD cross=XINPUT_GAMEPAD_A, circle=XINPUT_GAMEPAD_B;
constexpr WORD square=XINPUT_GAMEPAD_X, triangle=XINPUT_GAMEPAD_Y;
constexpr WORD l1=XINPUT_GAMEPAD_LEFT_SHOULDER, r1=XINPUT_GAMEPAD_RIGHT_SHOULDER;
constexpr WORD l3=XINPUT_GAMEPAD_LEFT_THUMB, r3=XINPUT_GAMEPAD_RIGHT_THUMB;
constexpr WORD options=XINPUT_GAMEPAD_START, create=XINPUT_GAMEPAD_BACK;
constexpr WORD l2=0x0400, r2=0x0800; // Reserved XInput button bits used internally for digital trigger edges.

enum Action : unsigned {
 Health=1<<0, Objective=1<<1, Guide=1<<2, Prompt=1<<3, Cursor=1<<4,
 Steps=1<<5, AimMode=1<<6, Execute=1<<7, Vehicle=1<<8, Remote=1<<9,
 Cover=1<<10, Invincible=1<<11, Previous=1<<12, Next=1<<13, Travel=1<<14
};
constexpr unsigned scannerShift=12;
enum Menu { None, Up, Down, Left, Right, Confirm, Back, Repeat, Rebind };
enum Screen { Outside, Gameplay, MenuScreen, Survival };
struct Commands {
 unsigned normal=0, alternate=0;
 Menu menu=None;
};
struct Binding {WORD button; Action action; bool alternate=false;};
constexpr Binding primary[]={
 {up,Previous},{down,Next},{left,Previous,true},{right,Next,true},
 {cross,Travel},{circle,Prompt},{square,Objective},{triangle,Health},
 {r1,Guide},{r3,Cursor},{l3,Vehicle},{options,Guide,true},{create,Cover}
};
constexpr Binding secondary[]={
 {up,Health,true},{down,Steps},{left,Objective,true},{right,AimMode,true},
 {cross,Travel,true},{circle,Cover,true},{square,AimMode},{triangle,Invincible},
 {r1,Execute},{r2,Remote},{r3,Execute,true},{l3,Vehicle,true}
};

struct Pad {
 WORD previous=0, blocked=0;
 bool ready=false, chord=false, connected=false, announced=false;
 ULONGLONG started=0;
 XINPUT_GAMEPAD last{};
 DWORD packet=0;

 Commands filter(XINPUT_STATE& state, Screen screen, ULONGLONG now){
  auto& game=state.Gamepad;
  WORD buttons=game.wButtons&~(l2|r2);
  if(game.bLeftTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD)buttons|=l2;
  if(game.bRightTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD)buttons|=r2;
  Commands command;
  if(!connected){packet=state.dwPacketNumber;last=game;connected=true;ready=!(buttons&l1);}
  bool held=(buttons&l1)!=0;
  bool wasHeld=(previous&l1)!=0;
  if(screen==Outside){
   ready=false;
   blocked&=buttons;
   if(held)blocked|=buttons;
   chord=true;
  }else if(!ready&&held){
   blocked=buttons;
   chord=true;
  }else{
   ready=true;
   blocked&=buttons;
   WORD pressed=buttons&~previous&~blocked;
   if(held){
    if(!wasHeld){started=now;chord=false;}
    if(buttons&~l1)chord=true;
    if(screen==Gameplay){
     auto apply=[&](const auto& bindings){
      for(auto binding:bindings)if(pressed&binding.button)
       (binding.alternate?command.alternate:command.normal)|=binding.action;
     };
     if(buttons&l2)apply(secondary);else apply(primary);
    }else if(!(buttons&l2)){
     if(pressed&triangle)command.menu=Repeat;
     if(screen==MenuScreen&&(pressed&cross))command.menu=Rebind;
    }
    blocked|=buttons;
   }else if(wasHeld&&!chord&&now-started<=300){
    game.wButtons|=l1;
   }else if(screen==Survival){
    if(pressed&up)command.menu=Up;
    else if(pressed&down)command.menu=Down;
    else if(pressed&left)command.menu=Left;
    else if(pressed&right)command.menu=Right;
    else if(pressed&cross)command.menu=Confirm;
    else if(pressed&circle)command.menu=Back;
   }
   if(screen==Survival)blocked|=buttons&(up|down|left|right|cross|circle);
  }
  previous=buttons;
  game.wButtons&=~(blocked&~(l2|r2));
  if(blocked&l2)game.bLeftTrigger=0;
  if(blocked&r2)game.bRightTrigger=0;
  if(memcmp(&last,&game,sizeof game)!=0){last=game;++packet;}
  state.dwPacketNumber=packet;
  return command;
 }
};

static atomic<unsigned> motion{0};
constexpr unsigned steering=1, throttle=2, aiming=4, pedals=8;
bool moving(){return (motion.load()&(steering|throttle))!=0;}
bool steer(){return (motion.load()&steering)!=0;}
bool speed(){return (motion.load()&(throttle|pedals))!=0;}
bool aim(){return (motion.load()&aiming)!=0;}

#ifndef TEST
using ReadState=DWORD (WINAPI*)(DWORD,XINPUT_STATE*);
static ReadState original=nullptr;
static SRWLOCK lock=SRWLOCK_INIT;
static Pad controllers[XUSER_MAX_COUNT];
static unsigned movements[XUSER_MAX_COUNT]{};
static Commands pending;
static Screen screen=Outside;
static bool reported=false;

DWORD WINAPI readState(DWORD index,XINPUT_STATE* state){
 DWORD result=original(index,state);
 if(index>=XUSER_MAX_COUNT||!state)return result;
 AcquireSRWLockExclusive(&lock);
 auto& controller=controllers[index];
 unsigned& movement=movements[index];
 movement=0;
 if(result!=ERROR_SUCCESS){
  controller={};
 }else{
  DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
  Screen current=pid==GetCurrentProcessId()?screen:Outside;
  // Use the physical trigger for the lock chord and the filtered trigger for native Aim.
  auto physical=state->Gamepad;
  auto event=controller.filter(*state,current,GetTickCount64());
  if(!controller.announced&&current!=Outside){controller.announced=true;reported=true;}
  if(current==Gameplay){
   auto& game=state->Gamepad;
   if(abs(int(game.sThumbLX))>XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE)movement|=steering;
   if(abs(int(game.sThumbLY))>XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE)movement|=throttle;
   bool lockChord=controller.ready&&(physical.wButtons&l1)&&physical.bLeftTrigger<=XINPUT_GAMEPAD_TRIGGER_THRESHOLD
       &&physical.bRightTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
   if(game.bLeftTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD||lockChord)movement|=aiming;
   if(game.bLeftTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD||game.bRightTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD)movement|=pedals;
  }
  pending.normal|=event.normal;pending.alternate|=event.alternate;
  if(event.menu!=None)pending.menu=event.menu;
 }
 unsigned all=0;for(auto flags:movements)all|=flags;
 motion=all;
 ReleaseSRWLockExclusive(&lock);
 return result;
}

Commands poll(Screen next,wofstream& log){
 AcquireSRWLockExclusive(&lock);
 auto event=next==screen?pending:Commands{};
 if(next!=screen){
  if(next==Outside)for(auto& controller:controllers)controller.ready=false;
  screen=next;
  motion=0;
 }
 pending={};
 bool announce=reported;reported=false;
 ReleaseSRWLockExclusive(&lock);
 if(announce)log<<L"XInput controller detected"<<endl;
 return event;
}

bool install(P base){
 // Build 20919581 imports XInputGetState from XINPUT1_3.dll by ordinal 2.
 auto dll=GetModuleHandleW(L"XINPUT1_3.dll");
 if(!dll)return false;
 auto expected=reinterpret_cast<ReadState>(GetProcAddress(dll,MAKEINTRESOURCEA(2)));
 auto slot=reinterpret_cast<void**>(base+0x1bcff88);
 if(!expected||get<P>(P(slot))!=reinterpret_cast<P>(expected))return false;
 original=expected;
 DWORD old=0;
 if(!VirtualProtect(slot,sizeof *slot,PAGE_READWRITE,&old))return false;
 auto before=InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(readState),reinterpret_cast<void*>(expected));
 DWORD unused=0;VirtualProtect(slot,sizeof *slot,old,&unused);
 return before==reinterpret_cast<void*>(expected);
}
#endif
}
