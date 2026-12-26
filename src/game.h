#pragma once
#include "gfx.h"
#include "audio.h"
#include <chrono>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
struct Input{Frame head;Frame hand[2],aim[2];bool handOk[2]={};float trig[2]={},grip[2]={},sx[2]={},sy[2]={};bool a=false,b=false,x=false,y=false,menu=false,click=false;}; // index 0 = left
struct Settings{int steer=0,horizon=0,aids=1,mph=0,haptics=1,sound=3,hz=0;int body=0,paint=0,clock=0;int testKmh=56;};
enum MType{MRoute,MClean,MTrap,MWreck,MKiss,MJump,MDrift};
// gold/silver/bronze limits; seconds for routes, km/h for the trap, kJ, metres, metres of air, points
struct Mission{const char*name,*brief;MType type;float lim[3];int coins;float hour;int from,len;};
inline const Mission MISSIONS[]={
  {"First shift","Drive the marked gates to the village before the clock runs out.",MRoute,{34,42,56},300,13,170,430},
  {"Fragile goods","Same road, but every scrape counts. Arrive without a mark.",MClean,{2,60,900},500,16.8f,170,430},
  {"Kiss the wall","Pass the first gate above 60, then stop as close to the target wall as you dare. No touching.",MKiss,{0.6f,1.8f,4.5f},450,10,0,0},
  {"Speed trap","Hit the camera on the straight as fast as you can.",MTrap,{170,145,115},600,12,0,0},
  {"Air time","Take the ramp and stay off the ground.",MJump,{26,17,9},700,18.2f,0,0},
  {"Sideways","Forty seconds on the pad. Slide as long and as wide as you can.",MDrift,{2600,1500,650},800,19,0,0},
  {"Write-off","Forty seconds to do as much damage to your car as possible.",MWreck,{420,260,120},900,12,0,0},
  {"Night lap","All the way round in the dark. Mind the bends.",MRoute,{92,112,145},1600,23,170,1690}};
constexpr int NMISSION=8;
struct Save{uint32_t magic=0x34535059;Settings set;int coins=0;uint32_t owned=1;int paints[NSHAPE]={};int medal[NMISSION]={};};

struct Game{
  enum Scr{Main,Tests,Garage,Setup,Pause,Drive,Jobs,Dealer,Report};enum Test{TNone,TWall,TPole,THead,TSide,TRamp};
  Sim sim;Save sv;Settings&set=sv.set;Audio audio;Scene scene;float tod=13;int lampKey=0;std::string toast;float toastT=0;int seenHits[3]={};int preview=-1,sure=-1;
  // mission in progress
  int job=-1,jobStep=0,jobMedal=0,jobPay=0;float jobT=0,jobVal=0,jobAir=0;bool jobDone=false,jobArmed=false;std::vector<int> gates;V3 jobV0;
  Scr scr=Main;std::vector<Scr> back;int sel=0;Test test=TNone;int view=0;float slow=1;bool quit=false,wantRecentre=true,inDrive=false;std::string savePath;
  std::vector<CarSnap> cars;Frame rig,headRef,chase;Input prev;float time=0,repeat=0,wheelAng=0,steerIn=0,cruise=0,haptic[2]={},testClock=0;bool grab[2]={},navReady=true;float grabA[2]={};int fps=90;float gpuMs=0;V3 hitSpot;
  Batch ground,smoke,ui;std::vector<Inst> hands,wheelsS,loose;struct Bit{V3 p,v,s;float a,w,life;};std::vector<Bit> bits;std::vector<float> glassWas[3];int brokeWas[3]={};
  struct Puff{V3 p,v;float life,max,size;float c[4];};std::vector<Puff> puffs;struct Skid{V3 a,b;float s;bool cut;};std::vector<Skid> skid[4];int skidAt[4]={};V3 skidLast[4];
  // ---- physics runs on its own thread, one frame ahead of the picture ----
  std::thread th;std::mutex mu;std::condition_variable cv;bool busy=false,stop=false;float jobDt=0;float simMs=0;
  void worker(){for(;;){std::unique_lock<std::mutex> k(mu);cv.wait(k,[&]{return busy||stop;});if(stop)return;k.unlock();auto t=std::chrono::steady_clock::now();sim.step(jobDt);simMs=mixf(simMs,std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-t).count(),0.05f);k.lock();busy=false;cv.notify_all();}}
  void waitSim(){std::unique_lock<std::mutex> k(mu);cv.wait(k,[&]{return !busy;});}
  void kick(float dt){{std::lock_guard<std::mutex> k(mu);jobDt=dt;busy=true;}cv.notify_all();}
  ~Game(){{std::lock_guard<std::mutex> k(mu);stop=true;}cv.notify_all();if(th.joinable())th.join();}

  void load(){if(FILE*f=fopen(savePath.c_str(),"rb")){Save s;bool ok=fread(&s,sizeof s,1,f)==1;fclose(f);const int*q=(const int*)&s.set;const int n=sizeof(Settings)/4;const int hi[n]={1,1,1,1,1,4,1,NSHAPE-1,NPAINT-1,5,200};ok=ok&&s.magic==Save().magic&&s.coins>=0&&(s.owned&1);for(int i=0;ok&&i<n;i++)ok=q[i]>=0&&q[i]<=hi[i];for(int p:s.paints)ok=ok&&p>=0&&p<NPAINT;for(int m:s.medal)ok=ok&&m>=0&&m<=3;if(ok&&s.set.testKmh>=20&&(s.owned>>s.set.body&1))sv=s;}}
  void save(){if(savePath.empty())return;std::string t=savePath+".new";if(FILE*f=fopen(t.c_str(),"wb")){bool ok=fwrite(&sv,sizeof sv,1,f)==1;ok=fclose(f)==0&&ok;if(ok){remove(savePath.c_str());rename(t.c_str(),savePath.c_str());}}}
  bool owns(int i)const{return sv.owned>>i&1;}
  void init(){for(int i=0;i<NSHAPE;i++)sv.paints[i]=(i*3)%NPAINT;load();sim.world.generate();sim.cars.resize(3);showroom();cars.resize(3+3);for(size_t i=0;i<3;i++)snap(sim.cars[i],cars[i]);
    for(int i=0;i<3;i++){auto c=std::make_unique<Car>();c->build(3+i);c->paint=(i*4+5)%NPAINT;c->reset(yawFrame(PI+(i-1)*0.5f,{34-(i-1)*8.6f,0.02f,i==1?68.6f:64.f}));snap(*c,cars[3+i]);}th=std::thread([this]{worker();});}
  void dress(int i){Car&c=sim.cars[i];if(i==0){int b=preview>=0?preview:set.body;if(c.shape!=b||c.beams.empty())c.build(b);c.paint=preview>=0?sv.paints[b]:set.paint;c.assists=set.aids;}else{if(c.beams.empty())c.build(i==1?1:2);c.paint=(i*2+1)%NPAINT;}}
  void showroom(){test=TNone;job=-1;inDrive=false;preview=-1;for(int i=0;i<3;i++)dress(i);place(0,{0,0,6},2.45f,0);place(1,{9,0,1},0.5f,0);place(2,{-14,0,-12},1.2f,0);for(auto&s:skid)s.clear();puffs.clear();bits.clear();}
  void place(int i,V3 p,float yaw,float speed){p.y=sim.world.height(p.x,p.z)+0.015f;sim.cars[i].reset(yawFrame(yaw,p),speed);sim.cars[i].asleep=i!=0&&speed==0;seenHits[i]=0;}
  // Puts the car back on its wheels, mended, where it stands.
  void resetHere(){Car&c=sim.cars[0];Frame f=c.frame();V3 d=-f.b;if(fabsf(d.y)>0.9f)d=f.u;float yaw=atan2f(-d.x,-d.z);place(0,f.o,yaw,0);for(auto&s:skid)s.clear();}
  void swapCar(int i){if(!owns(i))return;Frame f=sim.cars[0].frame();V3 d=-f.b;float yaw=atan2f(-d.x,-d.z);sv.paints[set.body]=set.paint;set.body=i;set.paint=sv.paints[i];dress(0);place(0,f.o,yaw,0);chase=sim.cars[0].frame();chase.o+=V3{0,2,0};save();}
  void start(Test t){ // scenario setup: positions, headings, speeds
    test=t;job=-1;preview=-1;inDrive=true;scr=Drive;back.clear();for(int i=0;i<3;i++)dress(i);cruise=0;testClock=0;wheelAng=steerIn=0;float v=set.testKmh/3.6f,run=std::min(v*2.2f+4,74.f);place(1,{58,0,8},0.4f,0);place(2,{64,0,-6},1.9f,0);
    if(t==TNone)place(0,{-58,0,39.9f},-PI/2,0);else cruise=v;
    if(t==TWall)place(0,{0,0,-35+run},0,v);if(t==TPole)place(0,{25.65f,0,-27.6f+run},0,v);
    if(t==THead){float d=std::min(run,36.f);place(0,{-14,0,2+d},0,v);place(1,{-14.75f,0,-2-d},PI,v);}
    if(t==TSide){place(0,{12,0,-4+run},0,v);place(1,{12,0,-7},PI/2,0);}
    if(t==TRamp){place(0,{-34,0,-4+run},0,v);place(1,{-34,0,-34},PI/2,0);}
    for(auto&s:skid)s.clear();puffs.clear();bits.clear();chase=sim.cars[0].frame();chase.o+=V3{0,2,0};wantRecentre=true;}

  // ---- missions ----
  Frame gateAt(int i)const{const auto&P=sim.world.path;int n=(int)P.size();V3 a=P[((i-5)%n+n)%n],b=P[(i+5)%n];V3 d=norm(V3{b.x-a.x,0,b.z-a.z});return frameFB(d,{0,1,0},P[i%n]);}
  void startJob(int j){start(TNone);job=j;const Mission&m=MISSIONS[j];jobStep=0;jobT=-3;jobVal=0;jobAir=0;jobDone=jobArmed=false;jobMedal=jobPay=0;gates.clear();tod=m.hour;
    if(m.type==MRoute||m.type==MClean){for(int k=m.from+60;k<m.from+m.len;k+=62)gates.push_back(k);gates.push_back(m.from+m.len);Frame f=gateAt(m.from-14);place(0,f.pt({2.0f,0,0}),atan2f(f.b.x,f.b.z),0);}
    if(m.type==MKiss)place(0,{0,0,36},0,0);if(m.type==MJump)place(0,{-34,0,43},0,0);if(m.type==MDrift)place(0,{-10,0,20},0.6f,0);if(m.type==MWreck)place(0,{0,0,28},0,0);if(m.type==MTrap){gates={330};Frame f=gateAt(20);place(0,f.pt({2.0f,0,0}),atan2f(f.b.x,f.b.z),0);}
    if(m.type==MKiss||m.type==MJump||m.type==MDrift||m.type==MWreck){place(1,{58,0,8},0.4f,0);place(2,{64,0,-6},1.9f,0);}chase=sim.cars[0].frame();chase.o+=V3{0,2,0};wantRecentre=true;}
  void endJob(float v,bool lowGood,bool fail=false){const Mission&m=MISSIONS[job];jobDone=true;jobVal=v;jobMedal=0;if(!fail)for(int k=0;k<3;k++)if(lowGood?v<=m.lim[k]:v>=m.lim[k]){jobMedal=3-k;break;}
    int best=sv.medal[job];static const float part[4]={0,0.4f,0.7f,1.f};jobPay=(int)(m.coins*(jobMedal>best?part[jobMedal]-part[best]*0.6f:part[jobMedal]*0.4f)/10+0.5f)*10;sv.coins+=jobPay;sv.medal[job]=std::max(best,jobMedal);if(jobMedal)audio.chime=1;save();testClock=0;}
  float marks()const{float e=0;for(auto&h:cars[0].hits)e+=h.joules;return e;}
  void runJob(float dt){const Mission&m=MISSIONS[job];const CarSnap&c=cars[0];if(jobDone){testClock+=dt;if(testClock>2.2f&&scr==Drive){scr=Report;sel=0;back.clear();}return;}jobT+=dt;if(jobT<0)return;V3 p=c.body.o;
    if(!gates.empty()&&jobStep<(int)gates.size()){Frame f=gateAt(gates[jobStep]);V3 q=f.invPt(p);if(q.z<0&&q.z>-9&&fabsf(q.x)<8){jobStep++;audio.chime=1;if(m.type==MTrap)endJob(fabsf(c.speed)*3.6f,false);else if(jobStep==(int)gates.size())endJob(m.type==MClean?marks():jobT,true,m.type==MClean&&jobT>75);}}
    if((m.type==MRoute||m.type==MClean)&&!jobDone&&jobT>m.lim[2]*1.35f&&m.type==MRoute)endJob(jobT,true,true);if(m.type==MClean&&!jobDone){jobVal=marks();if(jobT>75)endJob(jobVal,true,true);}
    if(m.type==MKiss){float d=p.z+SHAPES[c.shape].nose+37.2f;jobVal=std::max(0.f,d);if(!jobArmed&&p.z<12){if(c.speed*3.6f<58)endJob(9,true,true);jobArmed=true;}if(!jobDone&&jobArmed&&!c.hits.empty())endJob(0,true,true);else if(!jobDone&&jobArmed&&fabsf(c.speed)<0.05f)endJob(jobVal,true,fabsf(p.x)>7);}
    if(m.type==MJump){bool air=true;for(int i=0;i<4;i++)air=air&&c.load[i]<1;if(air&&p.y>0.35f){if(!jobArmed){jobArmed=true;jobV0=p;}V3 d=p-jobV0;d.y=0;jobAir=len(d);jobVal=std::max(jobVal,jobAir);}else if(jobArmed&&!air){if(jobVal>2.5f)endJob(jobVal,false);jobArmed=false;}if(!jobDone&&jobT>40)endJob(jobVal,false,jobVal<1);}
    if(m.type==MDrift){V3 v=c.body.invDir(c.vel);float a=len(v)>5?fabsf(atan2f(v.x,-v.z)):0;if(a>0.18f&&a<2.2f)jobVal+=dt*len(v)*a*22;if(jobT>40)endJob(jobVal,false);}
    if(m.type==MWreck){jobVal=marks()/1000;if(jobT>40)endJob(jobVal,false);}}
  std::string jobLine()const{const Mission&m=MISSIONS[job];switch(m.type){case MRoute:return num(std::max(0.f,jobT),1)+" s   gate "+std::to_string(jobStep)+"/"+std::to_string(gates.size());case MClean:return "Marks "+num(jobVal)+" J   gate "+std::to_string(jobStep)+"/"+std::to_string(gates.size());case MTrap:return spd(cars[0].speed);case MKiss:return "Wall "+num(jobVal,1)+" m";case MJump:return num(jobVal,1)+" m";case MDrift:return num(jobVal)+" pts   "+num(std::max(0.f,40-jobT))+" s";default:return num(jobVal)+" kJ   "+num(std::max(0.f,40-jobT))+" s";}}
  std::string limText(const Mission&m,int k)const{switch(m.type){case MRoute:return num(m.lim[k])+" s";case MClean:return num(m.lim[k])+" J";case MTrap:return spd(m.lim[k]/3.6f);case MKiss:case MJump:return num(m.lim[k],1)+" m";case MDrift:return num(m.lim[k]);default:return num(m.lim[k])+" kJ";}}
  static const char*medalName(int k){static const char*n[]={"-","Bronze","Silver","Gold"};return n[k];}
  static std::string placeName(const Shape&s,V3 p){if(p.y>beltY(s,p.z)+0.15f&&p.z>s.cowl)return "roof";std::string a=p.z<s.axf+0.35f?"front":p.z>s.axr-0.35f?"rear":"",b=fabsf(p.x)>0.35f?(p.x<0?"left":"right"):"";if(a.empty()&&b.empty())return "middle";return a.empty()?b+" side":b.empty()?a:a+" "+b;}

  // ---- UI drawing: 2D units on a board frame, 1 unit = `mm` metres ----
  Frame brd;float mm=0.001f;
  V3 bp(float x,float y,float z=0)const{return brd.pt({x*mm,-y*mm,z});}
  void rect(float x,float y,float w,float h,const float*c){float u=(FONT_W-24.f)/FONT_W,v=(FONT_H-24.f)/FONT_H;ui.quad(bp(x,y),bp(x+w,y),bp(x+w,y+h),bp(x,y+h),u,v,u,v,0,c);}
  float textW(const std::string&s,float px,int f){float w=0;for(char c:s)if(c>=32&&c<127)w+=GLYPHS[f][c-32].adv;return w*px/FONT_PX;}
  void text(float x,float y,float px,const std::string&s,const float*c,int f=0,int al=0){float k=px/FONT_PX;if(al)x-=textW(s,px,f)*(al==1?0.5f:1);for(char ch:s){if(ch<32||ch>126)continue;const Glyph&g=GLYPHS[f][ch-32];float X=x-4*k,W=g.w*k,H=FONT_LINE*k;ui.quad(bp(X,y),bp(X+W,y),bp(X+W,y+H),bp(X,y+H),(float)g.x/FONT_W,(float)g.y/FONT_H,(float)(g.x+g.w)/FONT_W,(float)(g.y+FONT_LINE)/FONT_H,0,c);x+=g.adv*k;}}
  void target(float x,float y,float s,const float*c){ui.quad(bp(x,y),bp(x+s,y),bp(x+s,y+s),bp(x,y+s),12.f/FONT_W,(FONT_H-128.f)/FONT_H,128.f/FONT_W,(FONT_H-12.f)/FONT_H,0,c);}
  static std::string num(float v,int d=0){char b[32];snprintf(b,32,"%.*f",d,v);return b;}
  std::string spd(float ms)const{return num(fabsf(ms)*(set.mph?2.23694f:3.6f))+(set.mph?" mph":" km/h");}

  struct Item{std::string label,value,help;std::function<void()> go;std::function<void(int)> turn;};
  void open(Scr s){back.push_back(scr);scr=s;sel=0;}
  void again(){if(job>=0)startJob(job);else if(test)start(test);else{resetHere();scr=Drive;}}
  void goBack(){if(scr==Pause||scr==Report){if(scr==Report){job=-1;gates.clear();}scr=Drive;return;}if(back.empty()){return;}scr=back.back();back.pop_back();sel=0;save();}
  template<class N>static void cyc(int&v,int d,N n){v=(v+d+(int)n)%(int)n;}
  std::vector<Item> items(){std::vector<Item> r;auto opt=[&](const char*l,std::string v,const char*h,std::function<void(int)> t){r.push_back({l,v,h,[t]{t(1);},t});};
    const Shape&cs=SHAPES[set.body];
    auto money=[](int v){std::string s=std::to_string(v);for(int i=(int)s.size()-3;i>0;i-=3)s.insert(i,",");return s;};auto carPick=[&](const char*help){opt("Car",cs.name,help,[=](int d){int i=set.body;do i=(i+d+NSHAPE)%NSHAPE;while(!owns(i));if(i!=set.body)swapCar(i);});};
    static const char*CLOCK[]={"Moving, a day in 24 min","Dawn","Midday","Dusk","Night","Stopped"};auto clockOpt=[&]{opt("Time of day",CLOCK[set.clock],"Lamps come on by themselves after dark. Y switches yours.",[=](int d){cyc(set.clock,d,6);static const float h[]={-1,6.6f,13,18.6f,23.5f,-1};if(h[set.clock]>=0)tod=h[set.clock];});};
    switch(scr){
      case Main:r.push_back({"Drive","","Open road and test pad. Right trigger is throttle, left trigger brakes, then reverses.",[this]{start(TNone);},{}});{int n=0;for(int m:sv.medal)n+=m>0;r.push_back({"Missions",std::to_string(n)+"/"+std::to_string(NMISSION),"Earn coins. Better medals pay more.",[this]{open(Jobs);},{}});}r.push_back({"Dealership",money(sv.coins)+" coins","Spend them on something quicker, or heavier.",[this]{open(Dealer);sel=set.body;},{}});r.push_back({"Crash tests","","Set-piece impacts at a speed you choose.",[this]{open(Tests);},{}});r.push_back({"Garage",cs.name,"Swap between your cars and paint them.",[this]{open(Garage);},{}});r.push_back({"Settings","","Steering, comfort, sound and units.",[this]{open(Setup);},{}});r.push_back({"Quit","","Close the app.",[this]{save();quit=true;},{}});break;
      case Jobs:for(int i=0;i<NMISSION;i++){const Mission&m=MISSIONS[i];r.push_back({m.name,sv.medal[i]?medalName(sv.medal[i]):money(m.coins),std::string(m.brief)+" Gold: "+limText(m,0)+", silver: "+limText(m,1)+", bronze: "+limText(m,2)+".",[this,i]{startJob(i);},{}});}break;
      case Dealer:for(int i=0;i<NSHAPE;i++){const Shape&s=SHAPES[i];static const char*dr[]={"rear","front","all-wheel"};std::string info=std::string(s.blurb)+". "+num(s.torque*s.peakRpm/9549*1.12f)+" kW, "+num(s.mass)+" kg, "+dr[s.drive]+" drive.";bool can=sv.coins>=s.price;r.push_back({s.name,owns(i)?(set.body==i?"Yours, in use":"Yours"):sure==i?"Press again to buy":money(s.price),owns(i)?info:can?info:info+" You need "+money(s.price-sv.coins)+" more coins.",[this,i,can]{if(owns(i)){sv.paints[set.body]=set.paint;set.body=i;set.paint=sv.paints[i];sure=-1;}else if(!can)sure=-1;else if(sure!=i)sure=i;else{sv.coins-=SHAPES[i].price;sv.owned|=1u<<i;sv.paints[set.body]=set.paint;set.body=i;set.paint=sv.paints[i];sure=-1;audio.chime=1;}},{}});}break;
      case Report:r.push_back({"Try again","","",[this]{startJob(job);},{}});r.push_back({"Keep driving","","",[this]{job=-1;gates.clear();scr=Drive;},{}});r.push_back({"Missions","","",[this]{scr=Main;showroom();back.clear();open(Jobs);wantRecentre=true;},{}});r.push_back({"Dealership",money(sv.coins)+" coins","",[this]{scr=Main;showroom();back.clear();open(Dealer);sel=set.body;wantRecentre=true;},{}});break;
      case Tests:opt("Impact speed",spd(set.testKmh/3.6f),"Push the stick left or right to change it.",[this](int d){set.testKmh+=d*4;if(set.testKmh>200)set.testKmh=20;if(set.testKmh<20)set.testKmh=200;});
        r.push_back({"Full-width wall","","Square into concrete. The nose should fold and the cabin should not.",[this]{start(TWall);},{}});r.push_back({"Offset pole","","All the load on one strip of the car.",[this]{start(TPole);},{}});r.push_back({"Head-on","","Two cars, partial overlap, same speed.",[this]{start(THead);},{}});r.push_back({"Side impact","","Into the doors of a parked car.",[this]{start(TSide);},{}});r.push_back({"Ramp","","Off the ramp, onto a parked car if you are quick enough.",[this]{start(TRamp);},{}});break;
      case Garage:carPick("Only cars you own. More are at the dealership.");opt("Paint",PAINTS[set.paint].name,"",[=](int d){cyc(set.paint,d,NPAINT);sv.paints[set.body]=set.paint;sim.cars[0].paint=set.paint;});clockOpt();break;
      case Setup:opt("Steering",set.steer?"Hands on wheel":"Thumbstick",set.steer?"Hold a grip near the wheel and turn it.":"Left stick steers.",[this](int d){cyc(set.steer,d,2);});opt("Horizon",set.horizon?"Locked to car":"Steady","Steady keeps your view level and is easier on the stomach.",[this](int d){cyc(set.horizon,d,2);});opt("Driver aids",set.aids?"On":"Off","Anti-lock brakes and traction control.",[this](int d){cyc(set.aids,d,2);sim.cars[0].assists=set.aids;});clockOpt();opt("Speed units",set.mph?"mph":"km/h","",[this](int d){cyc(set.mph,d,2);});opt("Vibration",set.haptics?"On":"Off","Controller rumble for impacts and tyre slip.",[this](int d){cyc(set.haptics,d,2);});opt("Sound",num(set.sound*25)+"%","",[this](int d){cyc(set.sound,d,5);});opt("Refresh rate",set.hz?"72 Hz":"90 Hz","Drop to 72 Hz to save battery.",[this](int d){cyc(set.hz,d,2);});r.push_back({"Recentre view","","Sit how you like, look ahead, then press.",[this]{wantRecentre=true;},{}});break;
      case Pause:r.push_back({"Resume","","",[this]{scr=Drive;},{}});r.push_back({job>=0?"Restart mission":test?"Run test again":"Reset car here","",job>=0||test?"Also on the A button.":"Mended and back on its wheels. Also on the A button.",[this]{again();},{}});if(job<0&&!test)carPick("Swaps on the spot between cars you own.");opt("Time",slow>0.9f?"Full speed":slow>0.2f?"Quarter speed":"Tenth speed","Watch the metal move.",[this](int d){int i=slow>0.9f?0:slow>0.2f?1:2;cyc(i,d,3);slow=i==0?1:i==1?0.25f:0.1f;});opt("View",view?"Chase":"Driver's seat","Also on the B button.",[this](int d){cyc(view,d,2);wantRecentre=true;});clockOpt();r.push_back({"Settings","","",[this]{open(Setup);},{}});r.push_back({"Leave","","Back to the test pad and the main menu.",[this]{back.clear();scr=Main;sel=0;showroom();wantRecentre=true;},{}});break;
      default:break;}
    if(scr!=Main&&scr!=Pause&&scr!=Drive&&scr!=Report)r.push_back({"Back","","",[this]{goBack();},{}});return r;}

  static constexpr float BW=780,ROW=66,TOP=146;
  void board(const Input&in,float dt){ // the menu: a test sheet you point at, or drive with the stick
    static const float paper[4]={0.018f,0.040f,0.047f,0.965f},ink[4]={0.80f,0.77f,0.68f,1},dim[4]={0.36f,0.42f,0.42f,1},rule[4]={0.10f,0.16f,0.17f,1},mark[4]={0.86f,0.52f,0.02f,1},dark[4]={0.012f,0.02f,0.022f,1};
    auto it=items();sel=std::min(sel,(int)it.size()-1);float H=std::max(TOP+ROW*it.size()+136,inDrive?860.f:0.f);bool drive=inDrive;float full=drive?BW+500:BW;
    Frame b=headRef;b.o=headRef.o;Frame p=drive?yawFrame(0,{-full*0.0005f,0.33f,-1.25f}):yawFrame(0.50f,{-1.30f,0.52f,-1.42f});mm=0.001f;brd=rig*b*p;ui.over=ui.v.size();
    bool press=false,hov=false;int turn=0;V3 ray0,ray1;for(int h=0;h<2;h++)if(in.handOk[h]){Frame a=rig*in.aim[h];V3 o=brd.invPt(a.o),d=brd.invDir(-a.b);if(d.z<-0.05f){float t=-o.z/d.z,x=(o.x+d.x*t)/mm,y=-(o.y+d.y*t)/mm;if(t>0&&x>-40&&x<full+40&&y>-40&&y<H+40&&(h==1||!hov)){hov=true;ray0=a.o;ray1=brd.pt(o+d*t);int i=(int)floorf((y-TOP)/ROW);if(i>=0&&i<(int)it.size()&&x>0&&x<BW){if(len(ray1-hitSpot)>0.004f)sel=i;if(in.trig[h]>0.6f&&prev.trig[h]<=0.6f){sel=i;press=true;}}hitSpot=ray1;}}}
    float ny=fabsf(in.sy[0])>fabsf(in.sy[1])?in.sy[0]:in.sy[1],nx=fabsf(in.sx[0])>fabsf(in.sx[1])?in.sx[0]:in.sx[1];repeat-=dt;if(fabsf(nx)<0.4f&&fabsf(ny)<0.4f)repeat=0;else if(repeat<=0){if(fabsf(ny)>fabsf(nx))sel=(sel+(ny<0?1:-1)+(int)it.size())%(int)it.size();else turn=nx>0?1:-1;repeat=0.24f;}
    if((in.a&&!prev.a)||(in.x&&!prev.x))press=true;
    rect(0,0,full,H,paper);rect(0,0,full,6,mark);const char*T[]={"YIELD POINT","CRASH TESTS","GARAGE","SETTINGS","PAUSED","","MISSIONS","DEALERSHIP",job>=0?MISSIONS[job].name:""};text(40,38,scr==Main?82.f:64.f,T[scr],ink,1);if(scr==Main||scr==Dealer||scr==Jobs)text(BW-40,scr==Main?74.f:58.f,30,std::to_string(sv.coins)+" coins",mark,0,2);if(scr==Report){text(BW-40,40,30,jobMedal?medalName(jobMedal):"No medal",jobMedal?mark:dim,0,2);text(BW-40,82,26,jobMedal?"+"+std::to_string(jobPay)+" coins":"so close",dim,0,2);}
    for(size_t i=0;i<it.size();i++){float y=TOP+i*ROW;bool s=(int)i==sel;if(s){rect(0,y,BW,ROW,mark);target(28,y+13,40,dark);}else rect(40,y+ROW-1,BW-80,1.5f,rule);text(s?86.f:40.f,y+12,33,it[i].label,s?dark:ink,0);std::string v=it[i].value;if(s&&it[i].turn)v="<  "+v+"  >";text(BW-40,y+14,29,v,s?dark:dim,0,2);}
    {const std::string&h=it[sel].help;float y=H-98;std::string ln;size_t i=0;while(i<h.size()){size_t e=h.find(' ',i);if(e==std::string::npos)e=h.size();std::string w=h.substr(i,e-i);if(textW(ln+w,26,0)>BW-80){text(40,y,26,ln,dim);y+=36;ln.clear();}ln+=w+" ";i=e+1;}text(40,y,26,ln,dim);}
    if(drive&&!cars.empty()){ // damage sheet: the lattice seen from above, what is broken inside, and the last few knocks
      const CarSnap&c=cars[0];const Shape&S=SHAPES[c.shape];float X=BW+120,Y=TOP+190,k0=66;rect(BW,30,1.5f,H-60,rule);text(BW+36,42,30,"Damage",ink);auto heat=[&](float d,float*k){k[0]=mixf(0.14f,0.80f,d);k[1]=mixf(0.30f,0.12f,d);k[2]=mixf(0.30f,0.03f,d);k[3]=0.9f;};for(int i=0;i<ST*COL*LAY;i++){V3 q=c.body.invPt(c.n[i]);if(fabsf(q.x)>2||fabsf(q.z)>3.4f)continue;float d=clampf(c.d[i]*1.1f,0,1),k[4];heat(d,k);float s=7+6*d;rect(X+q.x*k0-s/2,Y+q.z*k0-s/2,s,s,k);}
      for(auto&h:c.hits){static const float hc[4]={0.95f,0.60f,0.05f,1};float s=5;rect(X+h.at.x*k0-s/2,Y+h.at.z*k0-s/2,s,s,hc);}(void)S;
      float y=TOP-10;for(int i=0;i<NPART;i++){float k[4];heat(1-c.part[i],k);text(BW+232,y,21,PARTS[i],c.part[i]<0.6f?ink:dim);rect(full-92,y+9,56,9,rule);rect(full-92,y+9,56*c.part[i],9,k);y+=26;}
      y=TOP+400;auto row=[&](const char*a,std::string b){text(BW+36,y,23,a,dim);text(full-36,y,23,b,ink,0,2);y+=30;};row("Peak load",num(c.peak,1)+" g");row("Coolant",num(c.temp)+" C, "+num(c.coolant*100)+"%");row("Flat tyres",num((float)c.flats));y+=8;text(BW+36,y,23,"Last knocks",ink);y+=30;int n=0;for(size_t i=c.hits.size();i-->0&&n<4;n++){const Hit&h=c.hits[i];row((placeName(S,h.at)+", "+HITS[h.kind]).c_str(),h.joules<1000?num(h.joules)+" J":num(h.joules/1000,1)+" kJ");}if(!n)row("Not a mark on it","");}
    if(hov){V3 d=ray1-ray0,s=norm(cross(d,camAt()-ray1))*0.0016f;const float lc[4]={0.8f,0.6f,0.2f,0.5f};float u=(FONT_W-24.f)/FONT_W,v=(FONT_H-24.f)/FONT_H;ui.quad(ray0-s,ray0+s,ray1+s,ray1-s,u,v,u,v,0,lc);V3 r=brd.r*0.006f,q=brd.u*0.006f;ui.quad(ray1-r+q,ray1+r+q,ray1+r-q,ray1-r-q,u,v,u,v,0,ink);}
    if(press&&it[sel].go){it[sel].go();save();}else if(turn&&it[sel].turn){it[sel].turn(turn);}else if(in.b&&!prev.b)goBack();}
  V3 camAt()const{return (rig*headRef).o;}

  static float cabX(const Shape&s){return std::min(1.10f,(halfW(s,s.cowl+0.4f)-0.10f)/0.80f);} // cabin stretch, as in art/cars.py
  static V3 eyeOf(const Shape&s){return {-0.36f*cabX(s),1.155f+s.cabY,0.19f+s.cabZ};}
  void cluster(const CarSnap&c){ // instruments on the binnacle; they bend out of place with the dash
    const Shape&S=SHAPES[c.shape];if(c.part[CBattery]<0.3f)return;brd=c.body*Frame{{1,0,0},{0,1,0},{0,0,1},{-0.36f*cabX(S)-0.155f,0.968f+S.cabY,-0.431f+S.cabZ}};mm=0.00031f;static const float bg[4]={0.004f,0.006f,0.007f,1},w[4]={0.85f,0.86f,0.82f,1},d[4]={0.25f,0.29f,0.30f,1},y[4]={0.95f,0.55f,0.02f,1},r[4]={0.9f,0.05f,0.02f,1},gr[4]={0.10f,0.62f,0.20f,1};
    rect(0,0,1000,300,bg);float red=S.redline,k=clampf(c.rpm/(red*1.06f),0,1);for(int i=0;i<35;i++){float t=i/35.f;rect(40+t*920,30,19,46,t<k?(t>0.93f?r:t>0.82f?y:w):d);}text(500,92,170,num(fabsf(c.speed)*(set.mph?2.23694f:3.6f)),w,1,1);text(690,196,44,set.mph?"mph":"km/h",d);text(60,100,140,c.reverse?"R":c.part[CGearbox]<0.05f?"-":num((float)c.gear),y,1);text(60,232,34,num(c.rpm)+" rpm",d);
    text(800,240,28,num(c.temp)+" C",c.temp>112?r:d);rect(800,226,150,8,d);rect(800,226,150*clampf((c.temp-40)/100,0,1),8,c.temp>112?r:w);if(scene.lights)text(330,238,30,"LAMPS",gr,1);
    std::vector<std::pair<const char*,const float*>> m;if(c.part[CEngine]<0.75f)m.push_back({"ENGINE",r});if(c.temp>112)m.push_back({"HOT",r});if(c.part[CGearbox]<0.55f)m.push_back({"GEARBOX",y});if(c.part[CSteer]<0.7f)m.push_back({"STEERING",y});if(c.fuel<0.15f)m.push_back({"FUEL",y});if(c.flats)m.push_back({"TYRE",r});for(int i=0;i<4;i++)if(c.part[CSusFL+i]<0.6f){m.push_back({"AXLE",y});break;}if(c.slip[2]>0.2f||c.slip[3]>0.2f)m.push_back({"SLIP",y});for(size_t i=0;i<m.size()&&i<3;i++)text(950,96+i*42.f,36,m[i].first,m[i].second,1,2);}
  void hud(){ // a small line of text low in the windscreen
    static const float w[4]={0.92f,0.90f,0.82f,1},y[4]={0.95f,0.60f,0.05f,1},p[4]={0.01f,0.02f,0.024f,0.55f};if(job<0&&toastT<=0)return;Frame f=yawFrame(0,{-0.31f,0.30f,-1.5f});brd=rig*headRef*f;mm=0.00062f;
    if(job>=0){const Mission&m=MISSIONS[job];rect(0,0,1000,112,p);text(24,10,34,m.name,y);text(976,10,30,std::string("Gold ")+limText(m,0),w,0,2);if(jobT<0&&!jobDone){text(500,46,52,jobT>-0.6f?"Go":num(ceilf(-jobT)),w,1,1);}else if(jobDone)text(24,54,42,jobMedal?std::string(medalName(jobMedal))+"  +"+std::to_string(jobPay)+" coins":"Missed it",w,1);else text(24,54,42,jobLine(),w,1);}
    if(toastT>0){float a=clampf(toastT*2,0,1),c[4]={0.95f,0.60f,0.05f,a},q[4]={0.01f,0.02f,0.024f,0.55f*a};float x=textW(toast,32,0)+48;rect(0,126,x,52,q);text(24,132,32,toast,c);}}

  void puff(V3 p,V3 v,float life,float size,float r,float g,float b,float a){if(puffs.size()<260)puffs.push_back({p,v,life,life,size,{r,g,b,a}});}
  void effects(float dt,const Frame&eye){ground.v.clear();smoke.v.clear();static uint32_t s=7;auto R=[&]{s=s*1664525u+1013904223u;return (s>>8)/16777216.f-0.5f;};
    if(!cars.empty()&&dt>0){for(size_t n=0;n<3;n++){auto&c=cars[n];const Shape&S=SHAPES[c.shape];float v=len(c.vel);for(int i=0;i<4;i++){if(!c.wheelOn[i]||c.load[i]<300)continue;V3 q=c.contact[i];bool road=sim.world.grip(q.x,q.z)>1;if(c.slip[i]>0.24f&&R()+0.5f<dt*(road?38:26))puff(q+V3{R()*0.2f,0.1f,R()*0.2f},c.vel*0.25f+V3{R(),0.7f+R(),R()},road?1.3f:1.9f,0.35f,road?.55f:.30f,road?.55f:.22f,road?.56f:.14f,road?0.11f:0.24f);if(!road&&v>6&&R()+0.5f<dt*v*0.7f)puff(q,c.vel*0.12f+V3{R(),0.5f,R()},1.6f,0.4f,.30f,.22f,.14f,0.22f);
          if(n==0){if(road&&c.slip[i]>0.17f&&v>1.5f){V3 a=c.wheel[i].r*0.085f;a.y=0;if(skid[i].empty()||len(q-skidLast[i])>0.28f){bool cut=skid[i].empty()||len(q-skidLast[i])>1.2f;Skid k{q-a+V3{0,0.012f,0},q+a+V3{0,0.012f,0},clampf(c.slip[i]*2-0.2f,0,0.75f),cut};if(skid[i].size()<220)skid[i].push_back(k);else skid[i][skidAt[i]++%220]=k;skidLast[i]=q;}}}}
        V3 bay=(c.n[Car::id(S.mid?9:1,1,2)]+c.n[Car::id(S.mid?10:2,3,2)])*0.5f,nose=c.body.pt({0,S.bumpY,S.nose+0.25f});if(c.part[CRadiator]<0.75f&&c.coolant>0.02f&&R()+0.5f<dt*30*(1.1f-c.part[CRadiator]))puff((c.dmg>4?nose:bay)+V3{R()*0.7f,0,R()*0.4f},c.vel*0.5f+V3{R()*0.5f,1.3f,R()*0.5f},2.2f,0.30f,.74f,.75f,.77f,0.26f); // steam
        if(((c.engine<0.6f&&c.engine>0.02f)||c.temp>122)&&R()+0.5f<dt*22)puff(bay+V3{R()*0.6f,0.05f,R()*0.5f},c.vel*0.5f+V3{R()*0.4f,1.1f,R()*0.4f},2.6f,0.36f,.16f,.155f,.15f,0.30f);
        if(c.g>14){V3 p=c.n[Car::id(0,2,1)];for(int i=0;i<8;i++)puff(p+V3{R()*1.4f,R()*0.5f,R()},c.vel*0.3f+V3{R()*7,2+R()*4,R()*7},0.55f,0.16f,.36f,.34f,.31f,0.22f);}}}
    // glass and metal fragments: they fly, bounce and settle
    for(size_t n=0;n<cars.size()&&n<3;n++){auto&c=cars[n];auto&g=glassWas[n];if(g.empty()||c.dmg==0){g.assign(NNODE,0);brokeWas[n]=0;}if(dt<=0)continue;auto fling=[&](V3 p,int k,V3 s){for(int i=0;i<k&&bits.size()<260;i++)bits.push_back({p+V3{R()*0.4f,R()*0.2f,R()*0.4f},c.vel*0.6f+V3{R()*5,1.5f+R()*3,R()*5},s*(0.6f+R()),R()*6,R()*30,9});};
      for(int i=ST*COL*2;i<NBODY;i++){if(g[i]<0.28f&&c.d[i]>=0.28f&&(i>=ST*COL*LAY||((i-ST*COL*2)/COL>=3&&(i-ST*COL*2)/COL<=10))){fling(c.n[i],7,{0.012f,0.003f,0.010f});audio.glass=audio.glass+0.5f;}g[i]=c.d[i];}if(c.broken>brokeWas[n])fling(c.n[Car::id(c.speed>=0?0:ST-1,2,1)],std::min(6,(c.broken-brokeWas[n])*2),{0.035f,0.004f,0.02f});brokeWas[n]=c.broken;}
    loose.clear();for(size_t i=0;i<bits.size();){Bit&b=bits[i];b.life-=dt;if(b.life<=0){b=bits.back();bits.pop_back();continue;}b.v.y-=9.81f*dt;b.p+=b.v*dt;float y=sim.world.height(b.p.x,b.p.z)+0.004f;if(b.p.y<y){b.p.y=y;b.v=V3{b.v.x*0.55f,fabsf(b.v.y)>0.8f?-b.v.y*0.3f:0,b.v.z*0.55f};b.w*=0.5f;if(b.v.y==0)b.a=0;}b.a+=b.w*dt;loose.push_back(inst(yawFrame((float)i,b.p)*pitchFrame(b.a),b.s,0));i++;}
    if(scene.tod>=0){float nt=lightAt(scene.tod).night;if(nt>0.1f)for(V3 q:sim.world.lamps){V3 d=q-eye.o;float D=len(d);if(D>260||dot(d,eye.b)>0)continue;V3 z=d*(1/D),x=norm(cross(z,{0,1,0})),y=cross(x,z);float s=0.55f+D*0.010f,c[4]={1.5f,1.05f,0.60f,0.55f*nt*smooth(260,160,D)};V3 o=q-z*0.3f;smoke.quad(o-x*s+y*s,o+x*s+y*s,o+x*s-y*s,o-x*s-y*s,0,0,1,1,4,c);}}
    if(job>=0&&!jobDone)for(int k=0;k<2&&jobStep+k<(int)gates.size();k++){Frame f=gateAt(gates[jobStep+k]);float a=k?0.12f:0.40f,c[4]={1.0f,0.62f,0.06f,a};f.o.y+=0.05f;for(int s=-1;s<=1;s+=2)smoke.quad(f.pt({s*4.6f,3.4f,0.5f}),f.pt({s*4.6f,3.4f,-0.5f}),f.pt({s*4.6f,0,-0.5f}),f.pt({s*4.6f,0,0.5f}),0,0,1,1,3,c);c[3]*=0.45f;smoke.quad(f.pt({-4.6f,3.4f,0}),f.pt({4.6f,3.4f,0}),f.pt({4.6f,0,0}),f.pt({-4.6f,0,0}),0,0,1,1,3,c);}
    for(size_t i=0;i<puffs.size();){Puff&p=puffs[i];p.life-=dt;if(p.life<=0){p=puffs.back();puffs.pop_back();continue;}p.v+=(V3{0.6f,0.5f,0.3f}-p.v)*(1.6f*dt);p.p+=p.v*dt;p.size+=dt*0.6f;i++;}
    std::vector<std::pair<float,int>> o;for(int i=0;i<(int)puffs.size();i++)o.push_back({-dot(puffs[i].p-eye.o,-eye.b),i});std::sort(o.begin(),o.end());for(auto&e:o){const Puff&p=puffs[e.second];float a=p.life/p.max;for(auto&k:cars){V3 q=k.body.invPt(p.p);float d=std::max({fabsf(q.x)-0.95f,fabsf(q.z)-2.2f,q.y-1.3f-SHAPES[k.shape].cabY});a*=clampf(d/(p.size*0.7f)+0.15f,0,1);}if(a<0.02f)continue;float c[4]={p.c[0],p.c[1],p.c[2],p.c[3]*std::min(1.f,(1-a)*6)*a};V3 z=norm(p.p-eye.o),r=norm(cross(z,{0,1,0}))*p.size,u=norm(cross(r,z))*p.size;V3 o=p.p-z*std::min(p.size*0.8f,len(p.p-eye.o)*0.15f),q[4]={o-r+u,o+r+u,o+r-u,o-r-u};size_t n=smoke.v.size();smoke.quad(q[0],q[1],q[2],q[3],0,0,1,1,1,c);for(int k=0;k<4;k++)smoke.v[n+k].c[3]*=k>1?clampf((q[k].y-sim.world.height(q[k].x,q[k].z))/0.3f+0.1f,0,1):1; // fade where the sprite would cut into the ground
      }
    for(int w=0;w<4;w++){int n=(int)skid[w].size();for(int i=1;i<n;i++){auto&a=skid[w][i-1],&b=skid[w][i];if(b.cut||len(a.a-b.a)>1.3f)continue;float c[4]={0,0,0,b.s};ground.quad(a.a,a.b,b.b,b.a,0,0,1,1,2,c);}}}

  void drive(const Input&in,float dt){Car&c=sim.cars[0];float vf=c.forwardSpeed();
    if(in.a&&!prev.a){again();return;}if(in.y&&!prev.y)lampKey=scene.lights?2:1;if(in.b&&!prev.b){view^=1;wantRecentre=true;}if(in.click&&!prev.click)slow=slow<1?1:0.1f;
    Frame W=wheelFrame(c.frame(),c.shape);float tgt;
    if(set.steer&&view==0){int held=0;float dA=0;for(int h=0;h<2;h++){V3 q=W.invPt((rig*in.hand[h]).o);float r=sqrtf(q.x*q.x+q.y*q.y),a=atan2f(q.y,q.x);bool g=in.handOk[h]&&in.grip[h]>0.5f&&(grab[h]||(r<0.30f&&r>0.07f&&fabsf(q.z)<0.18f));if(g&&grab[h]){float d=a-grabA[h];if(d>PI)d-=2*PI;if(d<-PI)d+=2*PI;dA+=d;held++;}grab[h]=g;grabA[h]=a;}
      if(held)wheelAng=clampf(wheelAng+dA/held,-3.6f,3.6f);else wheelAng*=expf(-dt*std::min(6.f,fabsf(vf)*0.6f));steerIn=-wheelAng/3.6f;}
    else{float s=in.sx[0];s=fabsf(s)<0.08f?0:(s-copysignf(0.08f,s))/0.92f;s=copysignf(powf(fabsf(s),1.5f),s);tgt=s/(1+vf*vf/420);steerIn+=clampf(tgt-steerIn,-dt*2.6f,dt*2.6f);wheelAng=-steerIn*3.6f;}
    float thr=in.trig[1],br=in.trig[0];Controls k;k.steer=steerIn;k.hand=in.x; // not the grips: people hold those all the time
    testClock+=dt;if(cruise>0){if(thr>0.2f||br>0.2f||c.totalDmg>0.02f||testClock>6)cruise=0;else{k.throttle=clampf((cruise-vf)*0.6f,0,1);}}
    if(!cruise){bool rev=c.in.reverse;if(br>0.1f&&vf<0.8f)rev=true;if(thr>0.1f&&vf>-0.8f)rev=false;k.reverse=rev;k.throttle=rev?br:thr;k.brake=rev?thr:br;if(rev&&vf>1)k={0,br,steerIn,k.hand,true};if(thr<0.05f&&br<0.05f&&fabsf(vf)<0.6f)k.hand=1;}
    if(job>=0&&(jobT<0||jobDone)){k.throttle=0;k.brake=1;k.hand=1;k.reverse=false;}c.in=k;if(test==THead&&sim.cars[1].totalDmg<0.02f){Car&o=sim.cars[1];Controls q;q.throttle=clampf((set.testKmh/3.6f-o.forwardSpeed())*0.6f,0,1);o.in=q;}else sim.cars[1].in=Controls{0,test==THead?0.3f:0.f,0,test==THead?0.f:1.f};}
  static Frame wheelFrame(const Frame&b,int shape){const Shape&s=SHAPES[shape];return b*pitchFrame(-0.40f,{-0.36f*cabX(s),0.845f+s.cabY,-0.375f+s.cabZ});}

  // Once per displayed frame. dt is display time since the last frame.
  void update(const Input&in,float dt){waitSim();time+=dt;float rub=0,crush=0;for(size_t i=0;i<sim.cars.size();i++){snap(sim.cars[i],cars[i]);rub+=sim.cars[i].rubNow;crush+=sim.cars[i].crushNow;}const CarSnap&c=cars[0];const Shape&S=SHAPES[c.shape];bool run=scr==Drive;
    float imp=0;for(auto&k:sim.cars){imp+=k.impact;k.impact=0;}if(imp>0.01f)audio.hit=std::max<float>(audio.hit,clampf(imp*0.35f,0,1));
    if(c.hitCount<seenHits[0])seenHits[0]=c.hitCount;if(inDrive&&c.hitCount>seenHits[0]&&!c.hits.empty()){const Hit&h=c.hits.back();audio.hit=std::max<float>(audio.hit,clampf(h.force/26000,0.03f,1));toast=std::string(1,(char)toupper(HITS[h.kind][0]))+(HITS[h.kind]+1)+", "+placeName(S,h.at)+(h.joules>=1?h.joules<1000?", "+num(h.joules)+" J":", "+num(h.joules/1000,1)+" kJ":"");if(h.t>0||c.hitCount>seenHits[0]+1){seenHits[0]=c.hitCount;}toastT=2.6f;}toastT-=dt;
    if(wantRecentre&&(in.head.o.x!=0||in.head.o.y!=0||in.head.b.z!=0)){V3 f=-in.head.b;f.y=0;headRef=frameFB(f,{0,1,0},in.head.o);wantRecentre=false;}
    if(run&&job<0&&set.clock==0)tod=fmodf(tod+dt*slow/60,24);const float night=lightAt(tod).night;scene.lights=lampKey==1||(lampKey==0&&night>0.35f);if(lampKey==2&&night<0.05f)lampKey=0;
    if(!inDrive){int want=scr==Dealer?std::min(sel,NSHAPE-1):-1;if(want!=preview){preview=want;dress(0);if(want>=0)place(0,{34.2f,0,62.2f},0.75f,0);else place(0,{0,0,6},2.45f,0);snap(sim.cars[0],cars[0]);}}
    Frame seat;if(!inDrive){seat=scr==Dealer?frameFB(norm(V3{3.6f,0,4.5f}),{0,1,0},{29.4f,1.55f,57.9f}):yawFrame(-0.30f,{-3.1f,1.55f+sim.world.height(-3,10),10.6f});}
    else if(view==0){seat=c.body;if(!set.horizon){V3 u=norm(mix(V3{0,1,0},c.body.u,0.45f));if(c.body.u.y<0.2f)u={0,1,0};V3 f=-c.body.b;if(fabsf(dot(norm(f),u))<0.95f)seat=frameFB(f-u*(dot(f,u)*0.55f),u,{});}seat.o=c.body.pt(eyeOf(S));}
    else{V3 f=-c.body.b;f.y=0;V3 of=-chase.b;V3 nf=norm(mix(of,norm(f),1-expf(-dt*2.2f)));V3 t=c.body.o-nf*(5.6f+0.3f*(S.tail-2))+V3{0,S.style==2?2.5f:2.0f,0};float gy=sim.world.height(t.x,t.z)+1;t.y=std::max(t.y,gy);chase=frameFB(nf,{0,1,0},{t.x,mixf(chase.o.y,t.y,1-expf(-dt*5)),t.z});seat=chase;}
    Frame inv{{headRef.r.x,headRef.u.x,headRef.b.x},{headRef.r.y,headRef.u.y,headRef.b.y},{headRef.r.z,headRef.u.z,headRef.b.z},headRef.invPt({})};rig=seat*inv;
    if(run&&in.menu&&!prev.menu){scr=Pause;sel=0;back.clear();run=false;}else if(!run&&inDrive&&in.menu&&!prev.menu&&scr!=Report){scr=Drive;back.clear();run=true;}
    ui.v.clear();ui.over=~(size_t)0;if(inDrive)cluster(c);if(run){drive(in,dt);if(job>=0)runJob(dt*slow);hud();}else board(in,dt);
    scene.time=time;scene.tod=tod;scene.focus=cars[0].body.o;scene.mirror=inDrive&&view==0;scene.running=inDrive||scr==Dealer;
    run=scr==Drive;effects(run?dt*slow:0,rig*in.head);hands.clear();wheelsS.clear();for(int h=0;h<2;h++)if(in.handOk[h]){Frame f=rig*in.hand[h];hands.push_back(inst(f,{1,1,1},0));}for(size_t i=0;i<cars.size();i++)wheelsS.push_back(inst(wheelFrame(cars[i].body,cars[i].shape)*rollFrame(i?0:wheelAng),{1,1,1},0));
    audio.on=run||scr==Main?1.f:0.f;audio.cyl=S.cyl;audio.turbo=S.turbo;audio.boost=c.boost;audio.health=c.engine;audio.rpm=inDrive?c.rpm:850;audio.load=inDrive?c.throttle*std::min(1.f,c.engine*2):0;float sl=0;for(int i=0;i<4;i++)if(c.load[i]>300)sl=std::max(sl,c.slip[i]);float v=len(c.vel);audio.slip=clampf((sl-0.13f)*5,0,1)*clampf(v*0.2f,0,1);audio.wind=clampf(v/60,0,1);audio.speed=v;audio.rough=inDrive&&sim.world.grip(c.body.o.x,c.body.o.z)<1?1.f:0.f;audio.rub=run?clampf(rub/9000,0,1):0;audio.crunch=run?clampf(crush/300000,0,1):0;audio.cabin=inDrive&&view==0?1.f:0.f;audio.volume=set.sound*0.25f;audio.pace=run?0.35f+0.65f*slow:1;
    float hv=run&&set.haptics?std::max(clampf(c.g/12-0.15f,0,1),clampf((sl-0.15f)*1.2f,0,0.35f)):0;if(run&&set.haptics&&rub>40)hv=std::max(hv,clampf(rub/12000,0.08f,0.5f));haptic[0]=haptic[1]=hv;prev=in;
    bool settle=!inDrive;kick(run?dt*slow:settle?dt:0);}
};
