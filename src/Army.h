namespace army {
bool stage(int id){return id==33||id==34||id==35;}
bool mainIcon(const wstring& icon){return icon==L"t_hud_locationarrow_01_b";}
wstring labelFor(const wstring& icon,Point p){
 if(icon==L"t_hud_sidequest_statue_01")return L"Side mission. Statues";
 if(icon==L"t_hud_sidequest_drill_sergeant_01")return L"Side mission. Drill sergeant";
 if(icon==L"t_hud_sidequest_gun_deal_01"&&distance(p,{-2173,-2150})<30)return L"Side mission. Shooting range";
 if(mainIcon(icon))return L"Main objective marker";
 return L"Map marker";
}
// Door sensors lie at (-1208,-864) and (-1208,-831). The room itself
// is cut out of Recast. Approach from the hall, then cross the threshold.
int approach(Point pos,Point& goal,float& height){
 if(distance(goal,{-1244,-696})>40)return 0;
 height=102;
 if(fabs(pos.x+1208)<36&&pos.y>=-985&&pos.y< -627){
 goal={-1208,-750};return 2;
 }
 goal={-1208,-955};return 1;
}
struct Choice{
 Point goal{};float z=0;int count=0;
 void consider(Point p,float h,bool enabled,const wstring& icon){
 if(!enabled||!mainIcon(icon)||!sane(p)||!isfinite(h))return;
 if(count&&distance(goal,p)<5&&fabs(z-h)<10)return;
 count++;goal=p;z=h;
 }
 bool usable(int id)const{
 if(count!=1)return false;
 if(id==33)return distance(goal,{-1244,-696})<40;
 if(id==35)return distance(goal,{-1244,-696})>100;
 return false;
 }
};
}
