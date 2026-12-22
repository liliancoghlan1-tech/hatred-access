// Only use the viewport interface verified against this build's PDB.
struct Viewport {
 P view=0;
 bool supported()const{
 P table=ptr(view);
 return view&&table==base+0x20bcbb8&&ptr(table+24*8)==base+0x1276fc0&&ptr(table+27*8)==base+0x1283590;
 }
 bool place(POINT client,POINT desktop)const{
 if(!supported())return SetCursorPos(desktop.x,desktop.y)!=0;
 using Set=void(*)(P,int,int);
 ((Set)(base+0x1283590))(view,client.x,client.y);
 return true;
 }
 Point read()const{
 if(!supported())return {-1,-1};
 POINT local{-1,-1};
 using Get=void(*)(P,POINT*,bool);
 ((Get)(base+0x1276fc0))(view,&local,true);
 return {float(local.x),float(local.y)};
 }
};
struct LockSession {
 ULONGLONG lostAt=0;
 bool held=false,announced=false;
 void release(){held=false;announced=false;lostAt=0;}
 bool searching(bool down,ULONGLONG now){
 if(!down){release();return false;}
 if(!lostAt)lostAt=now;
 if(!announced&&now-lostAt>=320){announced=true;return true;}
 return false;
 }
 void acquired(){held=true;lostAt=0;announced=false;}
};
