namespace station {
int exitId(Point p){
 // Locator positions from the installed level script map. Use only a live enabled locator.
 static const Point exits[]={{-665,2798},{-528,2119},{-521,1498}};
 for(int i=0;i<3;i++)if(distance(p,exits[i])<24)return i+1;
 return 0;
}
struct Exit {
 P world=0;ULONGLONG refresh=0;vector<scan::Item> exits;int announced=0;
 void collect(P w,ULONGLONG now){
 world=w;refresh=now+1800;exits.clear();
 int levels=get<int>(w+272);P list=ptr(w+264);
 for(int i=0;list&&i<levels&&levels<=1024;i++){
 P level=ptr(list+8*i),actors=ptr(level+160);int count=get<int>(level+168);
 for(int j=0;actors&&j<count&&count<=250000;j++){
 P a=ptr(actors+j*8);if(!a||!ptr(a+352)||!exitId(scan::location(a)))continue;
 if(isa(a,L"HatredMiniMapLocator"))exits.push_back({a,get<int>(a+12),scan::Markers,L"Station exit",0});
 }}
 }
 int find(P w,ULONGLONG now,Point& goal,float& height){
 if(world!=w||now>=refresh)collect(w,now);
 int id=0;
 for(auto& item:exits){
 if(!scan::valid(item)||!get<unsigned char>(item.actor+840))continue;
 Point p=scan::location(item.actor);int candidate=exitId(p);
 if(!candidate)continue;
 if(id&&id!=candidate)return 0;
 id=candidate;goal=p;height=get<float>(ptr(item.actor+352)+296);
 }
 return id;
 }
};
}
