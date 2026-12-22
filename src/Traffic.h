namespace traffic {
inline atomic<bool> protect{true};
inline atomic<int> response{-1};
inline atomic<int> changes{0};
// Only the hero's capsule, only ECC_Vehicle. Leave world, pawn and trigger channels alone.
int desired(int original,bool enable,bool applied){
 if(enable&&original==2)return 1;
 if(!enable&&applied&&original==1)return 2;
 return original;
}
inline void update(P me){
 static P saved=0;static bool applied=false;static ULONGLONG check=0;
 P capsule=ptr(me+960);
 if(ptr(me+3400))return;
 if(!capsule||ptr(me+352)!=capsule){response=-2;return;}
 auto now=GetTickCount64();if(now<check)return;check=now+180;
 if(saved!=capsule){saved=capsule;applied=false;}
 if(!isa(capsule,L"CapsuleComponent")||get<unsigned>(base+0xf346e0)!=0x83485340){response=-2;return;}
 int original=get<unsigned char>(capsule+638);
 bool enable=protect.load();
 int wanted=desired(original,enable,applied);
 if(wanted!=original){
 ((void(*)(P,int,int))(base+0xf346e0))(capsule,6,wanted);
 applied=enable;changes++;
 }
 int readback=get<unsigned char>(capsule+638);
 response=(readback==wanted&&readback<=2)?readback:-2;
}
bool available(P a){
 return get<unsigned char>(a+1554)&&!ptr(a+1392)&&!ptr(a+1408)&&get<float>(a+968)>0;
}
float heading(P root){
 float x=get<float>(root+272),y=get<float>(root+276),z=get<float>(root+280),w=get<float>(root+284);
 if(!(fabs(x*x+y*y+z*z+w*w-1)<.05f))return NAN;
 return atan2f(2*(w*z+x*y),1-2*(y*y+z*z))*57.29578f;
}
int steering(Point from,Point goal,float yaw,bool reversing){
 float delta=remainderf(angle({goal.x-from.x,goal.y-from.y},yaw),6.2831853f);
 if(!isfinite(delta)||fabs(delta)<.125f)return 0;
 return (delta>0)!=reversing?2:8;
}
}
