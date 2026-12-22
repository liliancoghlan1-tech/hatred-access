enum class CursorResult:int {idle,pressed,empty,blocked,window,failed,moved,matched,released,waiting,unknown};
const wchar_t* cursorLabel(CursorResult r){
 switch(r){
 case CursorResult::pressed:return L"Checking cursor";
 case CursorResult::empty:return L"No board in view";
 case CursorResult::blocked:return L"Board obstructed";
 case CursorResult::window:return L"Cursor outside the game";
 case CursorResult::failed:return L"Cursor move failed";
 case CursorResult::moved:return L"Cursor moved. Game position unconfirmed";
 case CursorResult::matched:return L"Board selected";
 case CursorResult::released:return L"Released";
 case CursorResult::waiting:return L"Release Aim or L and try again";
 default:return L"Cursor not responding";
 }}
bool cursorNear(Point p,Point target,float tolerance){
 return sane(p)&&sane(target)&&distance(p,target)<=tolerance;
}
struct CursorCheck{
 atomic<CursorResult> result{CursorResult::idle};
 atomic<int> gameError{-1},systemError{-1};
 P actor=0;Point expected{};ULONGLONG since=0;bool pressed=false;
 void begin(bool down){
 if(!down){if(pressed)result=CursorResult::released;actor=0;pressed=false;return;}
 if(!pressed){pressed=true;result=CursorResult::pressed;gameError=-1;systemError=-1;}
 }
 void verify(P id,Point target,Point win,Point game,ULONGLONG now){
 if(actor!=id){since=now;actor=id;result=CursorResult::pressed;}
 systemError=sane(win)?int(distance(win,target)):-1;
 if(!cursorNear(win,target,2)){result=CursorResult::failed;actor=0;return;}
 if(now>since){
 gameError=sane(game)?int(distance(game,expected)):-1;
 if(cursorNear(game,expected,16))result=CursorResult::matched;
 else result=now-since>=400?CursorResult::moved:CursorResult::pressed;
 }
 expected=target;
 }
};
