// Car and prop meshes. They are modelled in Blender (art/), tied to the soft-body lattice and given baked shading here.
#pragma once
#include "sim.h"
#include "props_gen.h"
struct CarVert{V3 rest;V3 uvw;uint16_t idx[8];V3 nu;float aoIn;float mat;float ea,eb;float ao;}; // ea/eb: damage-map position outside, texture position inside; -1 = none
struct Mesh{std::vector<CarVert> v;std::vector<uint32_t> i;uint32_t part[4]={};}; // index ranges end at: near opaque, near glass, far opaque, far glass
struct SVert{V3 p;int8_t n[4];float u,v;};                                  // rigid props; n[3] = material
struct SMesh{std::vector<SVert> v;std::vector<uint32_t> i;};
struct SrcVert{V3 p,n;float u,v,mat,panel;};struct SrcMesh{std::vector<SrcVert> v;std::vector<uint32_t> i;};
inline bool readSource(const std::vector<uint8_t>&d,std::vector<SrcMesh>&out){size_t o=0;auto u=[&](uint32_t&x){if(o+4>d.size())return false;memcpy(&x,&d[o],4);o+=4;return true;};uint32_t m,n;if(!u(m)||m!=0x4d435059||!u(n)||n>200)return false;out.assign(n,{});for(auto&s:out){uint32_t a,b;if(!u(a)||!u(b)||a>3000000||b>3000000||o+(size_t)a*40+(size_t)b*12>d.size())return false;s.v.resize(a);s.i.resize(b*3);if(a)memcpy(s.v.data(),&d[o],a*40);o+=(size_t)a*40;if(b)memcpy(s.i.data(),&d[o],b*12);o+=(size_t)b*12;for(uint32_t k:s.i)if(k>=a)return false;}return true;}
inline bool outerSkin(int m){return m==M_paint||m==M_trim||m==M_gloss||m==M_lens||m==M_redlens;}
inline bool seeThrough(int m){return m==M_glass||m==M_lens||m==M_redlens;}

struct Tri3{V3 a,b,c;};
struct Bvh{struct N{V3 lo,hi;int l,r,s,e;};std::vector<Tri3> t;std::vector<N> n;
  int make(int s,int e){N k;k.lo={1e9f,1e9f,1e9f};k.hi={-1e9f,-1e9f,-1e9f};for(int i=s;i<e;i++)for(V3 p:{t[i].a,t[i].b,t[i].c}){k.lo={std::min(k.lo.x,p.x),std::min(k.lo.y,p.y),std::min(k.lo.z,p.z)};k.hi={std::max(k.hi.x,p.x),std::max(k.hi.y,p.y),std::max(k.hi.z,p.z)};}k.s=s;k.e=e;k.l=k.r=-1;int id=(int)n.size();n.push_back(k);if(e-s>6){V3 d=k.hi-k.lo;int ax=d.x>d.y&&d.x>d.z?0:d.y>d.z?1:2;auto c=[ax](const Tri3&q){return (&q.a.x)[ax]+(&q.b.x)[ax]+(&q.c.x)[ax];};int m=(s+e)/2;std::nth_element(t.begin()+s,t.begin()+m,t.begin()+e,[&](const Tri3&x,const Tri3&y){return c(x)<c(y);});int l=make(s,m),r=make(m,e);n[id].l=l;n[id].r=r;}return id;}
  bool hit(V3 o,V3 d,float mx)const{int st[64],k=0;st[k++]=0;V3 iv{1/d.x,1/d.y,1/d.z};while(k){const N&q=n[st[--k]];float a=0,b=mx;for(int e=0;e<3;e++){float u=((&q.lo.x)[e]-(&o.x)[e])*(&iv.x)[e],v=((&q.hi.x)[e]-(&o.x)[e])*(&iv.x)[e];a=std::max(a,std::min(u,v));b=std::min(b,std::max(u,v));}if(a>b)continue;if(q.l>=0){st[k++]=q.l;st[k++]=q.r;continue;}
      for(int i=q.s;i<q.e;i++){V3 e1=t[i].b-t[i].a,e2=t[i].c-t[i].a,p=cross(d,e2);float det=dot(e1,p);if(fabsf(det)<1e-9f)continue;float f=1/det;V3 s=o-t[i].a;float u=dot(s,p)*f;if(u<0||u>1)continue;V3 w=cross(s,e1);float v=dot(d,w)*f;if(v<0||u+v>1)continue;float x=dot(e2,w)*f;if(x>1e-4f&&x<mx)return true;}}return false;}};
inline void bakeAO(Mesh&m,const std::vector<V3>&nrm){Bvh b;for(size_t i=0;i+2<m.part[0];i+=3)b.t.push_back({m.v[m.i[i]].rest,m.v[m.i[i+1]].rest,m.v[m.i[i+2]].rest});b.make(0,(int)b.t.size());
  for(size_t i=0;i<m.v.size();i++)for(int s=0;s<2;s++){V3 n=s?-nrm[i]:nrm[i],t=norm(fabsf(n.y)<0.9f?cross(n,{0,1,0}):cross(n,{1,0,0})),u=cross(n,t);float sum=0;const int R=48;for(int k=0;k<R;k++){float a=k*2.39996f+rnd((int)i,3)*6.28f,r=sqrtf((k+0.5f)/R),h=sqrtf(1-r*r);V3 d=n*h+t*(r*cosf(a))+u*(r*sinf(a));V3 o=m.v[i].rest+n*0.004f;float g=1;for(float mx:{0.12f,0.7f})if(b.hit(o,d,mx)){g=mx<0.2f?0.f:0.45f;break;}sum+=g;}(s?m.v[i].aoIn:m.v[i].ao)=sum/R;}}

// Ties a Blender mesh (near and far version) to the lattice of its car.
inline Mesh bindCar(const Car&car,const std::vector<SrcMesh>&src,std::vector<V3>*nrmOut=nullptr){Mesh m;std::vector<V3> nrm;const Shape&s=*car.S;
  for(int l=0;l<2;l++){const SrcMesh&q=src[l];std::vector<uint32_t> solid,glass;std::vector<int> copy(q.v.size()*6,-1);
    auto vert=[&](uint32_t k,int side){int&c=copy[k*6+side+1];if(c>=0)return (uint32_t)c;c=(int)m.v.size();const SrcVert&r=q.v[k];CarVert v{};v.rest=r.p;v.mat=r.mat;v.ao=v.aoIn=1;v.ea=r.u;v.eb=r.v;if(side>=0)damageUV(s,side,r.p,v.ea,v.eb);else if((int)r.mat!=M_screen)v.ea=v.eb=-1;const Cell*b=nullptr;V3 u{},J[3];int pn=(int)r.panel;if(!car.locate(pn<0?car.cells:car.pcells[pn],r.p,0.6f,b,u,J)&&!car.locate(car.cells,r.p,1.2f,b,u,J)){b=&car.cells[0];J[0]={1,0,0};J[1]={0,1,0};J[2]={0,0,1};}v.uvw=u;memcpy(v.idx,b->n,sizeof v.idx);v.nu={dot(J[0],r.n),dot(J[1],r.n),dot(J[2],r.n)};m.v.push_back(v);nrm.push_back(r.n);return (uint32_t)c;};
    for(size_t t=0;t+2<q.i.size();t+=3){const uint32_t*k=&q.i[t];int mt=(int)q.v[k[0]].mat,side=-1;if(outerSkin(mt)){V3 n=q.v[k[0]].n+q.v[k[1]].n+q.v[k[2]].n;V3 a{fabsf(n.x),fabsf(n.y)*1.05f,fabsf(n.z)};side=a.y>a.x&&a.y>a.z?STop:a.x>a.z?(n.x<0?SLeft:SRight):(n.z<0?SFront:SRear);if(n.y<0&&side==STop)side=-1;}auto&o=seeThrough(mt)?glass:solid;for(int e=0;e<3;e++)o.push_back(vert(k[e],side));}
    m.i.insert(m.i.end(),solid.begin(),solid.end());m.part[l*2]=(uint32_t)m.i.size();m.i.insert(m.i.end(),glass.begin(),glass.end());m.part[l*2+1]=(uint32_t)m.i.size();}
  if(nrmOut)*nrmOut=nrm;return m;}
struct CarFile{uint32_t magic,verts,indices,part[4],nodes,stride;};
constexpr uint32_t CARMAGIC=0x33435059;
inline bool readCar(const std::vector<uint8_t>&d,Mesh&m){CarFile h;if(d.size()<sizeof h)return false;memcpy(&h,d.data(),sizeof h);if(h.magic!=CARMAGIC||h.nodes!=NNODE||h.stride!=sizeof(CarVert)||h.verts>400000||h.indices>2000000||h.part[3]!=h.indices||h.part[0]>h.part[1]||h.part[1]>h.part[2]||h.part[2]>h.part[3]||d.size()!=sizeof h+(size_t)h.verts*h.stride+(size_t)h.indices*4)return false;m.v.resize(h.verts);m.i.resize(h.indices);memcpy(m.part,h.part,sizeof h.part);memcpy(m.v.data(),d.data()+sizeof h,h.verts*sizeof(CarVert));memcpy(m.i.data(),d.data()+sizeof h+h.verts*sizeof(CarVert),h.indices*4);return true;}
inline SMesh propOf(const SrcMesh&q){SMesh m;m.i=q.i;for(auto&r:q.v){V3 n=norm(r.n);m.v.push_back({r.p,{(int8_t)(n.x*127),(int8_t)(n.y*127),(int8_t)(n.z*127),(int8_t)r.mat},r.u,r.v});}return m;}
