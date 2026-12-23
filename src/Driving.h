struct Driving{
 bool automatic=false,terrain=false,scannerTrip=false;ULONGLONG depart=0;
 static int pedals(float forward,float pace,bool caution,float turn,float remaining,bool final){
 if(forward< -85)return 0;
 float limit=caution||turn>.35f?300.f:650.f;
 if(final)limit=min(limit,max(130.f,(remaining-400)*.55f));
 if(pace>limit+110&&forward>160)return 4;
 return pace<limit-35?1:0;
 }
 static bool arrived(float roadGap,bool final,float itemGap){
 return (final&&roadGap<450)||itemGap<550;
 }
 P car=0,objective=0;int id=0;bool enabled=false;
 scan::Walk keys;Point last{},destination{};float speed=0,pace=0;
 ULONGLONG stamp=0,speak=0,stuck=0,requested=0;
 unsigned ticket=0;roads::Route route;int replans=0;bool warning=false;
 void stop(){keys.set(0);enabled=automatic=terrain=scannerTrip=false;stuck=ticket=0;route={};warning=false;}
 void clear(){stop();car=0;stamp=speak=0;speed=pace=0;}
 void plan(Point pos,scan::Objective o,ULONGLONG now){
 keys.set(0);destination=o.goal;route={};route.origin=pos;
 depart=0;requested=now;ticket=roads::submit(car,o.goal,o.height);warning=false;
 }
 wstring tick(P vehicle,Point pos,float yaw,scan::Objective o,bool toggle,bool repeat,ULONGLONG now,wofstream& log,bool home=false,P world=0,bool mainDrive=false){
 wstring msg;
 if(car!=vehicle){clear();car=vehicle;msg=L"Driving. Home to drive to scanner selection. Shift N for road steering. ";repeat=true;}
 if(!sane(pos)||!isfinite(yaw)){stop();return repeat||toggle?L"Vehicle heading unavailable":L"";}
 if(!stamp){stamp=now;last=pos;}
 if(now-stamp>=160){
 float a=yaw*.01745329252f;
 speed=((pos.x-last.x)*cosf(a)+(pos.y-last.y)*sinf(a))*1000/(now-stamp);
 pace=distance(pos,last)*1000/(now-stamp);
 last=pos;stamp=now;
 }
 if(toggle){
 if(enabled){stop();return L"Steering off";}
 if(!o.available)return home?L"Choose an available object with Page Down":L"No active objective marker";
 if(home&&distance(pos,o.goal)<550)return L"Already nearby. "+bearing(pos,o.goal,yaw);
 scannerTrip=home;automatic=home||mainDrive;
 enabled=true;objective=o.quest;id=o.id;replans=0;
 plan(pos,o,now);return L"Finding vehicle route";
 }
 if(enabled){
 if(scannerTrip&&(!o.available||objective!=o.quest||id!=o.id)){stop();return L"Scanner item unavailable. Auto drive off";}
 if(automatic&&(pad::speed()||GetAsyncKeyState('W')<0||GetAsyncKeyState('S')<0)){stop();return L"Auto drive off";}
 if(!o.available||objective!=o.quest||id!=o.id||pad::steer()||GetAsyncKeyState('A')<0||GetAsyncKeyState('D')<0||GetAsyncKeyState(VK_ESCAPE)<0){
 stop();return L"Steering off";
 }
 if(ticket){
 roads::Reply answer;
 if(!roads::receive(ticket,answer)){
 if(now-requested<2500)return {};
 stop();return L"Route request timed out. Steering off";
 }
 ticket=0;
 terrain=answer.result==4;
 if(terrain){
 ground::Grid map(pos);
 map.collect(world,get<float>(ptr(car+352)+296));
 answer.path=map.plan(o.goal,yaw);
 log<<now<<L" Vehicle terrain fallback clearance "<<int(map.space[map.start])<<L" origin "<<pos.x<<L" "<<pos.y<<L" goal "<<o.goal.x<<L" "<<o.goal.y<<L" remaining "<<(answer.path.empty()?-1:distance(answer.path.back(),o.goal))<<endl;
 if(answer.path.empty()){stop();return L"No wide vehicle path found. Driving off";}
 answer.result=0;
 }
 log<<now<<L" Vehicle route result "<<answer.result<<L" points "<<answer.path.size()<<endl;
 if(answer.result||answer.path.empty()){
 stop();return answer.result==3?L"Vehicle map still loading. Try again shortly":L"No vehicle route. Steering off";
 }
 route.path=move(answer.path);repeat=true;
 msg=automatic?L"Auto drive on. Home or movement keys to stop. ":L"Road steering on. Control speed manually. ";
 if(terrain&&distance(route.path.back(),o.goal)>550){
 depart=now+1800;
 return L"Partial route. Ends "+to_wstring(int(round(distance(route.path.back(),o.goal)/100)))+L" metres short. "+msg;
 }
 }
 if(now<depart)return {};
 route.advance(pos,terrain?155.f:290.f);
 if(route.off(pos)||distance(destination,o.goal)>500){
 if(++replans>3){stop();return L"Brake. Lost route. Steering off";}
 plan(pos,o,now);return L"Brake. Recalculating road route";
 }
 Point target=route.path[route.index];
 bool final=route.index+1==route.path.size();
 float remaining=distance(pos,target);
 if(automatic&&arrived(remaining,final,distance(pos,o.goal))){
 if(speed>120){
 if(!stuck)stuck=now;
 if(now-stuck<700){keys.set(4);return {};}
 }
 stop();return L"End of road route. Auto drive off. "+bearing(pos,o.goal,yaw);
 }
 if(final&&remaining<400){
 stop();return L"Brake. End of vehicle route. Steering off. Objective "+bearing(pos,o.goal,yaw);
 }
 if((automatic||GetAsyncKeyState('W')<0)&&pace<40){
 if(!stuck)stuck=now;
 if(now-stuck>1700){stop();return L"Vehicle stuck. Steering off";}
 }else stuck=0;
 float turn=fabs(remainderf(angle({target.x-pos.x,target.y-pos.y},yaw),6.2831853f));
 bool approaching=remaining<650+pace*1.7f;
 bool caution=terrain||(approaching&&(final||route.bend(pos)>.55f))||turn>.65f;
 bool fast=(turn>.65f&&pace>490)||(turn>.27f&&pace>900);
 if(!automatic&&caution&&!warning){repeat=true;msg=final&&approaching?L"Brake soon. End of route. ":L"Slow down for turn. ";}
 warning=caution;
 if(automatic){
 if(!isfinite(turn)||turn>2.25f||speed< -100){stop();return L"Turn around manually. Auto drive off";}
 int pedal=pedals(speed,pace,caution,turn,remaining,final);
 int steer=fast?0:traffic::steering(pos,target,yaw,false);
 keys.set(steer|pedal);
 }else if(speed< -85||GetAsyncKeyState('S')<0){keys.set(0);}
 else if(fast){keys.set(0);if(repeat||now>=speak)msg=L"Brake. Too fast to steer. ";}
 else keys.set(traffic::steering(pos,target,yaw,false));
 if(repeat||now>=speak){
 msg+=wstring(final?L"Last road point. ":L"Next road point. ")+bearing(pos,target,yaw)+L". ";
 log<<now<<L" Road step "<<route.index<<L" of "<<route.path.size()<<L" distance "<<remaining<<L" turn "<<turn<<L" keys "<<keys.keys<<L" speed "<<speed<<L" position "<<pos.x<<L" "<<pos.y<<endl;
 }
 }
 if(repeat||(enabled&&now>=speak)){
 speak=now+2200;
 msg+=(speed< -45?L"Reversing. ":wstring())+to_wstring(int(round(pace*.0223694f)))+L" miles per hour. ";
 if(o.available&&!enabled)msg+=bearing(pos,o.goal,yaw);
 log<<now<<L" Driving heading "<<yaw<<L" speed "<<speed<<L" steering "<<keys.keys<<endl;
 }
 return msg;
 }
};
