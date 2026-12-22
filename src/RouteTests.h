void testMesh(){
 struct Tile{unsigned salt,pad;P header,polys,verts,links;char rest[136];};
 struct Poly{unsigned link;unsigned short vi[6],nearby[6],flags;unsigned char n,type;};
 struct Link{P ref;unsigned next;unsigned char edge,side,lo,hi;};
 static_assert(sizeof(Tile)==176&&sizeof(Poly)==32&&sizeof(Link)==16);
 P mesh[21]={};int header[29]={};header[6]=4;header[7]=16;header[8]=3;float lower=-1000;memcpy(header+21,&lower,4);memcpy(header+23,&lower,4);
 Poly polys[4]={};float verts[48]={};Link links[4]={};
 Tile tile{1,0,(P)header,(P)polys,(P)verts,(P)links};
 mesh[6]=1;mesh[18]=(P)&tile;mesh[20]=4;
 int x[]={0,0,500,500},y[]={0,500,500,0};
 for(int i=0;i<4;i++){
 auto& a=polys[i];a.link=i;a.n=4;a.flags=1;
 for(int k=0;k<4;k++){
 int j=4*i+k;a.vi[k]=j;
 verts[3*j]=-x[i]-(k==1||k==2?500:0);
 verts[3*j+2]=-y[i]-(k>1?500:0);
 }}
 links[0]={17,~0u,2,255};links[1]={18,~0u,1,255};links[2]={19,~0u,0,255};
 Mesh m((P)mesh);
 auto path=m.route({250,250},0,{750,250},0);
 assert(path.size()==4&&path[0].x==250&&path[0].y==500&&path[1].x==500&&path[1].y==750&&path[2].x==750);
 assert(m.route({250,250},0,{350,250},0).size()==1);
 links[3]={19,~0u,1,255};links[0].next=3;header[8]=4;
 assert(m.route({250,250},0,{750,250},0).size()==2);
 vector<Point> blocked{{500,250}};
 assert(m.route({250,250},0,{750,250},0,&blocked).size()==4);
 links[0].next=~0u;header[8]=3;
 links[1].ref=0;assert(m.route({250,250},0,{750,250},0).empty());
 shelter::Spot chosen;
 vector<shelter::Spot> shelters{{{560,250},0,true,0}};
 assert(!shelter::choose(m,{250,250},0,shelters,chosen));
 shelters.push_back({{250,800},0,true,0});
 assert(shelter::choose(m,{250,250},0,shelters,chosen)&&chosen.p.y==800);
 cout<<"Passed unreachable cover rejection and alternate reachable cover tests"<<endl;
 bool partial=false;int explored=0;
 auto reachable=m.route({250,250},0,{750,250},0,nullptr,&partial,&explored);
 assert(partial&&explored==2&&!reachable.empty()&&reachable.back().x<501);
 auto distant=m.route({250,250},0,{1800,800},0,nullptr,&partial);
 assert(partial&&!distant.empty()&&distant.back().x<=500);
 links[1].ref=34;assert(m.route({250,250},0,{750,250},0).empty());
 assert(m.route({250,250},0,{750,250},1200).empty());
}

