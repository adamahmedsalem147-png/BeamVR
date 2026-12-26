// Terrain heightfield, road, and rigid obstacles. Everything is generated; no asset files.
#pragma once
#include "vec.h"
#include "props_gen.h"
struct Contact{V3 n;float pen;float mu;};
struct Obstacle{ enum Kind{Box,Cyl}kind; Frame f; V3 h; int look=0; // Box: half extents. Cyl: h.x radius, h.y half height
  float radius()const{return kind==Box?len(h):sqrtf(h.x*h.x+h.y*h.y);}
  // Contact of a sphere (radius r, may be 0) with this obstacle.
  bool hit(V3 p,float r,Contact&c)const{
    V3 q=f.invPt(p);
    if(kind==Cyl){ if(fabsf(q.y)>h.y+r)return false; float d=sqrtf(q.x*q.x+q.z*q.z); float pen=h.x+r-d; if(pen<=0)return false;
      V3 n=d>1e-4f?V3{q.x/d,0,q.z/d}:V3{1,0,0}; c={f.dir(n),pen,0.5f};return true;}
    V3 a{fabsf(q.x)-h.x,fabsf(q.y)-h.y,fabsf(q.z)-h.z};
    if(a.x>r||a.y>r||a.z>r)return false;
    auto sg=[](float v){return v<0?-1.f:1.f;};
    if(a.x<=0&&a.y<=0&&a.z<=0){ V3 n; float pen;
      if(a.x>=a.y&&a.x>=a.z){n={sg(q.x),0,0};pen=-a.x;}else if(a.y>=a.z){n={0,sg(q.y),0};pen=-a.y;}else{n={0,0,sg(q.z)};pen=-a.z;}
      c={f.dir(n),pen+r,0.6f};return true;}
    V3 e{a.x>0?a.x*sg(q.x):0,a.y>0?a.y*sg(q.y):0,a.z>0?a.z*sg(q.z):0};float d=len(e); if(d>=r)return false;
    c={f.dir(e*(1/d)),r-d,0.6f};return true;}
};
struct Prop{int id;Frame f;float s=1;float seed=0;}; // something to look at; what it does to a car is in Obstacle
struct World{
  static constexpr int N=512; static constexpr float CELL=2, HALF=N*CELL/2; // 1024 m square
  static constexpr int RN=1024; // road distance map, 1 m texels
  static constexpr float PADX=75,PADZ=45;
  std::vector<Prop> props;std::vector<V3> lamps;std::vector<int> bends; // lamps: light positions. bends: path points in the middle of corners
  std::vector<float> h; std::vector<float> road; // road: signed, abs distance pairs in metres
  std::vector<V3> path; std::vector<Obstacle> obs; std::vector<std::vector<int>> grid; static constexpr int GN=64; bool flat=false;
  float H(int x,int z)const{return h[clampi(z)*(N+1)+clampi(x)];}
  static int clampi(int v){return v<0?0:v>N?N:v;}
  float height(float x,float z)const{ if(flat)return 0;
    float fx=clampf((x+HALF)/CELL,0,N-0.001f),fz=clampf((z+HALF)/CELL,0,N-0.001f);int ix=(int)fx,iz=(int)fz;fx-=ix;fz-=iz;
    const float*p=&h[iz*(N+1)+ix];return mixf(mixf(p[0],p[1],fx),mixf(p[N+1],p[N+2],fx),fz);}
  V3 normal(float x,float z)const{ if(flat)return{0,1,0}; const float e=0.5f;return norm({height(x-e,z)-height(x+e,z),2*e,height(x,z-e)-height(x,z+e)});}
  float roadDist(float x,float z)const{ if(flat)return 0; int ix=(int)(x+HALF),iz=(int)(z+HALF);if(ix<0||iz<0||ix>=RN||iz>=RN)return 16;return road[(iz*RN+ix)*2+1];}
  float grip(float x,float z)const{ if(flat||(fabsf(x)<PADX&&fabsf(z)<PADZ))return 1.05f; float d=roadDist(x,z);return d<4.6f?1.05f:d<6?0.72f:0.6f;}
  void add(Obstacle o){obs.push_back(o);}
  void index(){grid.assign(GN*GN,{});const float g=2*HALF/GN;for(int i=0;i<(int)obs.size();i++){float r=obs[i].radius();V3 c=obs[i].f.o;
      int x0=std::max(0,(int)((c.x-r+HALF)/g)),x1=std::min(GN-1,(int)((c.x+r+HALF)/g)),z0=std::max(0,(int)((c.z-r+HALF)/g)),z1=std::min(GN-1,(int)((c.z+r+HALF)/g));
      for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)grid[z*GN+x].push_back(i);}}
  void near_(V3 c,float r,std::vector<int>&out)const{out.clear();if(grid.empty())return;const float g=2*HALF/GN;
    int x0=std::max(0,(int)((c.x-r+HALF)/g)),x1=std::min(GN-1,(int)((c.x+r+HALF)/g)),z0=std::max(0,(int)((c.z-r+HALF)/g)),z1=std::min(GN-1,(int)((c.z+r+HALF)/g));
    for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)for(int i:grid[z*GN+x])if(len(obs[i].f.o-c)<r+obs[i].radius()&&std::find(out.begin(),out.end(),i)==out.end())out.push_back(i);}
  // True when a ridge hides point p from the eye: the culling pass uses this to skip whole chunks and trees.
  bool hidden(V3 eye,V3 p)const{V3 d=p-eye;float L=len(d);if(L<60)return false;int n=std::min(24,(int)(L/14));for(int i=1;i<n;i++){float t=(float)i/n;V3 q=eye+d*t;if(height(q.x,q.z)>q.y+1.0f)return true;}return false;}

  static float hills(float x,float z){float a=vnoise(x/210+7,z/210+3)*46+vnoise(x/85,z/85+9)*15+vnoise(x/30+4,z/30)*3.2f;float r=sqrtf(x*x+z*z);return (a-24)*smooth(60,330,r)+smooth(380,512,r)*34;}
  void generate(){
    const V3 cp[]={{-95,0,38},{0,0,38},{95,0,38},{190,0,60},{285,0,5},{330,0,-110},{250,0,-215},{150,0,-190},{70,0,-270},{-60,0,-330},{-190,0,-280},{-215,0,-165},{-325,0,-90},{-345,0,60},{-250,0,120},{-180,0,60}};
    const int C=sizeof(cp)/sizeof(*cp),S=110;
    for(int i=0;i<C;i++)for(int s=0;s<S;s++){float t=(float)s/S;V3 a=cp[(i+C-1)%C],b=cp[i],c=cp[(i+1)%C],d=cp[(i+2)%C];
      path.push_back((b*2+(c-a)*t+(a*2-b*5+c*4-d)*(t*t)+(b*3-a-c*3+d)*(t*t*t))*0.5f);}
    int P=(int)path.size();std::vector<float> ph(P),q;for(int i=0;i<P;i++)ph[i]=hills(path[i].x,path[i].z);
    for(int k=0;k<3;k++){q=ph;const int R=70;double s=0;for(int j=-R;j<=R;j++)s+=q[(j+P)%P];for(int i=0;i<P;i++){ph[i]=(float)(s/(2*R+1));s+=q[(i+R+1)%P]-q[(i-R+P)%P];}}
    for(int i=0;i<P;i++){V3&p=path[i];float pad=smooth(150,80,fabsf(p.x))*smooth(110,60,fabsf(p.z));p.y=mixf(ph[i],0,pad);}
    std::vector<float> dist((N+1)*(N+1),1e9f),rh((N+1)*(N+1));h.resize((N+1)*(N+1));road.assign(RN*RN*2,16.f);
    for(int i=0;i<P;i++){V3 p=path[i],n=path[(i+1)%P];
      int cx=(int)((p.x+HALF)/CELL),cz=(int)((p.z+HALF)/CELL);for(int z=cz-18;z<=cz+18;z++)for(int x=cx-18;x<=cx+18;x++){if(x<0||z<0||x>N||z>N)continue;float dx=x*CELL-HALF-p.x,dz=z*CELL-HALF-p.z,d=dx*dx+dz*dz;int k=z*(N+1)+x;if(d<dist[k]){dist[k]=d;rh[k]=p.y;}}
      V3 t=norm(V3{n.x-p.x,0,n.z-p.z});int rx=(int)(p.x+HALF),rz=(int)(p.z+HALF);for(int z=rz-16;z<=rz+16;z++)for(int x=rx-16;x<=rx+16;x++){if(x<0||z<0||x>=RN||z>=RN)continue;float dx=x+0.5f-HALF-p.x,dz=z+0.5f-HALF-p.z,along=dx*t.x+dz*t.z;along-=clampf(along,0,len(V3{n.x-p.x,0,n.z-p.z}));float lat=dx*t.z-dz*t.x,d=sqrtf(lat*lat+along*along);float*r=&road[(z*RN+x)*2];if(d<r[1]){r[1]=d;r[0]=lat<0?-d:d;}}}
    // Building plots are levelled into the hillside beside the road.
    struct Plot{V3 p;float yaw;int kind;};std::vector<Plot> plots;auto dirAt=[&](int i){V3 a=path[(i+P-6)%P],b=path[(i+6)%P];return norm(V3{b.x-a.x,0,b.z-a.z});};
    for(int i=0;i<P;i+=22){V3 p=path[i];bool village=(p.x>175&&p.z>-190)||(p.x<-120&&p.z<-60);if(!village)continue;V3 t=dirAt(i),r{-t.z,0,t.x};for(int s=-1;s<=1;s+=2){float off=17+rnd(i,s+4)*7;V3 c=p+r*(s*off);if(roadDist(c.x,c.z)<13.5f||rnd(i,s+9)<0.22f)continue;bool ok=true;for(auto&q:plots)ok=ok&&len(V3{q.p.x-c.x,0,q.p.z-c.z})>25;if(!ok)continue;c.y=p.y+0.25f;plots.push_back({c,atan2f(-r.x*s,-r.z*s),(int)(rnd(i,s+20)*2)});}}
    for(int z=0;z<=N;z++)for(int x=0;x<=N;x++){int k=z*(N+1)+x;float wx=x*CELL-HALF,wz=z*CELL-HALF,e=hills(wx,wz),d=sqrtf(dist[k]);for(auto&q:plots){float t=hypotf(wx-q.p.x,wz-q.p.z);if(t<26)e=mixf(q.p.y,e,smooth(11,25,t));}e=d<36?mixf(rh[k],e,smooth(6.5f,d<20?22.f:34.f,d)):e;
      float pd=std::max({fabsf(wx)-98,-wz-PADZ,wz-80});h[k]=mixf(0,e,smooth(4,42,pd));}
    auto onGround=[&](float x,float z,float up){return V3{x,height(x,z)+up,z};};auto put=[&](int id,Frame f,float s=1){props.push_back({id,f,s,rnd((int)(f.o.x*7),(int)(f.o.z*7))});};
    auto box=[&](const Frame&f,V3 c,V3 half){Frame g=f;g.o=f.pt(c);add({Obstacle::Box,g,half});};auto post=[&](const Frame&f,float x,float z,float rad,float tall){Frame g=f;g.o=f.pt({x,tall/2-0.2f,z});add({Obstacle::Cyl,g,{rad,tall/2+0.2f,rad}});};
    // Test pad
    {Frame f=yawFrame(0,{0,0,-38});put(G_wall,f);box(f,{0,1.3f,0},{7,1.3f,0.8f});f=yawFrame(0,{26,0,-30});put(G_pole,f);post(f,0,0,0.17f,3.6f);f=yawFrame(0,{-34,0,-14})*pitchFrame(0.21f);put(G_ramp,f);add({Obstacle::Box,f,{2.6f,0.55f,6.5f}});} // drive toward -z to climb
    for(V3 q:{V3{0,0.05f,-74},V3{-62,-0.3f,-72}}){Frame f=yawFrame(q.y,{q.x,0,q.z});put(G_shed,f);box(f,{0,3.1f,0},{17,3.1f,9});}
    {Frame f=yawFrame(PI,{34,0,64});put(G_dealer,f);box(f,{0,2.6f,-7.35f},{13,2.6f,0.15f});for(int s=-1;s<=1;s+=2){box(f,{s*12.85f,2.6f,0},{0.15f,2.6f,7.5f});box(f,{s*7.3f,2.6f,7.4f},{5.6f,2.6f,0.1f});post(f,s*10.5f,9.4f,0.09f,5);}
      f=yawFrame(PI,{-36,0,61});put(G_fuel,f);box(f,{0,1.7f,-7.2f},{6,1.75f,2});for(int s=-1;s<=1;s+=2)post(f,s*5.f,0,0.2f,4.6f);for(int x=-1;x<=1;x++)box(f,{x*5.f,0.9f,0},{0.4f,0.9f,1.5f});box(f,{11,3,5},{0.9f,3,0.15f});
      f=yawFrame(PI,{80,0,64});put(G_workshop,f);box(f,{0,2.5f,0},{10,2.5f,6});}
    for(auto&q:plots){Frame f=yawFrame(q.yaw,q.p);put(q.kind?G_house1:G_house0,f);if(q.kind){box(f,{0,1.5f,0},{4.5f,1.5f,3.5f});box(f,{-6.4f,1.35f,0.4f},{1.95f,1.35f,2.9f});}else box(f,{0,2.5f,0},{5.25f,2.5f,3.8f});for(int s=-1;s<=1;s+=2)for(int k=0;k<3;k++){V3 c=f.pt({s*9.5f,0,-6+k*4.2f});if(roadDist(c.x,c.z)<8)continue;Frame g=f;g.o=onGround(c.x,c.z,0);put(G_fence,g);g.o.y+=0.55f;add({Obstacle::Box,g,{0.06f,0.6f,2.05f}});}for(int k=0;k<3;k++){V3 c=f.pt({-3.5f+k*3.2f,0,5.2f+rnd(k,(int)f.o.x)});if(k!=1)put(G_bush,yawFrame(k*2.f,onGround(c.x,c.z,0)),0.8f+0.4f*rnd(k,5));}}
    for(int i=0;i<9;i++){put(G_cone,yawFrame(i*1.f,{14+i*4.5f,0,(i&1)?4.f:9.f}));}for(int i=0;i<7;i++){Frame f=yawFrame(PI/2,{-52,0,-34+i*1.32f});put(G_bale,f);box(f,{0,0.62f,0},{0.62f,0.62f,0.62f});}
    auto lampAt=[&](V3 c,V3 to){Frame f=frameFB(-to,{0,1,0},c);put(G_lamp,f);post(f,0,0,0.13f,7.4f);lamps.push_back(f.pt({0,7.6f,1.88f}));};
    for(int x=-90;x<=95;x+=30)lampAt(onGround((float)x+4,46.2f,0),{0,0,-1});for(int s=-1;s<=1;s+=2)for(int z=-34;z<=26;z+=30)lampAt({s*72.f,0,(float)z},{-(float)s,0,0});
    // Roadside
    for(int i=0;i<P;i+=6){V3 p=path[i],m=path[(i+40)%P],b=path[(i+P-40)%P];V3 t=dirAt(i),r{-t.z,0,t.x};if(fabsf(p.x)<125&&p.z>0&&p.z<62)continue;float turn=dot(cross(norm(p-b),norm(m-p)),V3{0,1,0});float s=turn>0?1.f:-1.f;auto clear=[&](V3 c,float need){for(auto&q:plots)if(len(V3{q.p.x-c.x,0,q.p.z-c.z})<need)return false;return true;};
      if(fabsf(turn)>0.26f){V3 c=p+r*(s*6.4f);if(roadDist(c.x,c.z)>5.5f&&(i/6)%2==0){Frame f=frameFB(s>0?t:-t,{0,1,0},onGround(c.x,c.z,0));f.r=-f.r;f.b=-f.b;put(G_rail,f);box(f,{0,0.42f,0},{0.10f,0.42f,2.42f});}if((i/6)%6==0){V3 q=p+r*(s*7.3f);if(roadDist(q.x,q.z)>6)put(G_chevron,frameFB(t,{0,1,0},onGround(q.x,q.z,0)));bends.push_back(i);}}
      if(i%60==0){V3 c=p+r*7.2f;if(roadDist(c.x,c.z)>6.2f&&clear(c,12))lampAt(onGround(c.x,c.z,0),-r);}if(i%180==90){V3 c=p-r*6.6f;if(roadDist(c.x,c.z)>5.8f){Frame f=frameFB(t,{0,1,0},onGround(c.x,c.z,0));put(G_sign,f);post(f,0,0,0.05f,2.5f);}}}
    int trees=0;for(int i=0;i<7600&&trees<1750;i++){float x=rnd(i,1)*980-490,z=rnd(i,2)*980-490;if(fabsf(x)<PADX+36&&z<96&&z>-PADZ-52)continue;float rd=roadDist(x,z);if(rd<9.0f)continue;bool ok=true;for(auto&q:plots)ok=ok&&hypotf(q.p.x-x,q.p.z-z)>11.5f;if(!ok)continue;float wood=vnoise(x/60+40,z/60);
      if(normal(x,z).y<0.80f||rnd(i,8)<0.035f){float s=0.5f+rnd(i,3)*1.4f;Frame f=yawFrame(rnd(i,4)*6.28f,onGround(x,z,-0.12f*s));put(G_rock,f,s);post(f,0,0,0.85f*s,1.1f*s);continue;}if(wood<0.45f&&rnd(i,12)>0.13f)continue;
      bool pine=vnoise(x/95+11,z/95+70)+(rnd(i,6)-0.5f)*0.3f>0.50f;float s=0.75f+rnd(i,3)*0.60f;Frame f=yawFrame(rnd(i,4)*6.28f,onGround(x,z,-0.05f));put(pine?G_pine0:G_oak0,f,s);post(f,0,0,(pine?0.19f:0.26f)*s,5*s);trees++;}
    index();
  }
};
