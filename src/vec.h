// Small math kit. Convention everywhere: metres, right-handed, x right, y up, -z forward (same as OpenXR).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
struct V3 { float x=0,y=0,z=0; };
inline V3 operator+(V3 a,V3 b){return{a.x+b.x,a.y+b.y,a.z+b.z};}
inline V3 operator-(V3 a,V3 b){return{a.x-b.x,a.y-b.y,a.z-b.z};}
inline V3 operator-(V3 a){return{-a.x,-a.y,-a.z};}
inline V3 operator*(V3 a,float s){return{a.x*s,a.y*s,a.z*s};}
inline V3& operator+=(V3&a,V3 b){a.x+=b.x;a.y+=b.y;a.z+=b.z;return a;}
inline V3& operator-=(V3&a,V3 b){a.x-=b.x;a.y-=b.y;a.z-=b.z;return a;}
inline float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V3 cross(V3 a,V3 b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float len(V3 a){return sqrtf(dot(a,a));}
inline V3 norm(V3 a){float l=len(a);return l>1e-9f?a*(1/l):V3{0,1,0};}
inline V3 mix(V3 a,V3 b,float t){return a+(b-a)*t;}
inline float mixf(float a,float b,float t){return a+(b-a)*t;}
inline float clampf(float v,float a,float b){return v<a?a:v>b?b:v;}
inline float smooth(float a,float b,float x){float t=clampf((x-a)/(b-a),0,1);return t*t*(3-2*t);}
constexpr float PI=3.14159265f;

struct Quat{float x=0,y=0,z=0,w=1;};
// Orthonormal frame + origin. Columns are right, up, back (+z).
struct Frame{ V3 r{1,0,0},u{0,1,0},b{0,0,1},o{};
  V3 dir(V3 v)const{return r*v.x+u*v.y+b*v.z;}
  V3 pt(V3 v)const{return o+dir(v);}
  V3 invDir(V3 v)const{return{dot(v,r),dot(v,u),dot(v,b)};}
  V3 invPt(V3 v)const{return invDir(v-o);}
  Frame operator*(const Frame&c)const{return{dir(c.r),dir(c.u),dir(c.b),pt(c.o)};} };
inline Frame frameFB(V3 fwd,V3 up,V3 o){Frame f;f.b=norm(-fwd);f.r=norm(cross(up,f.b));f.u=cross(f.b,f.r);f.o=o;return f;}
inline Frame frameQ(Quat q,V3 o){Frame f;
  f.r={1-2*(q.y*q.y+q.z*q.z),2*(q.x*q.y+q.z*q.w),2*(q.x*q.z-q.y*q.w)};
  f.u={2*(q.x*q.y-q.z*q.w),1-2*(q.x*q.x+q.z*q.z),2*(q.y*q.z+q.x*q.w)};
  f.b={2*(q.x*q.z+q.y*q.w),2*(q.y*q.z-q.x*q.w),1-2*(q.x*q.x+q.y*q.y)};f.o=o;return f;}
inline Frame yawFrame(float a,V3 o){return{{cosf(a),0,-sinf(a)},{0,1,0},{sinf(a),0,cosf(a)},o};}
inline Frame pitchFrame(float a,V3 o={}){return{{1,0,0},{0,cosf(a),sinf(a)},{0,-sinf(a),cosf(a)},o};}
inline Frame rollFrame(float a,V3 o={}){return{{cosf(a),sinf(a),0},{-sinf(a),cosf(a),0},{0,0,1},o};}

struct M4{float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};};
inline M4 operator*(const M4&a,const M4&b){M4 r;for(int c=0;c<4;c++)for(int i=0;i<4;i++){float s=0;for(int k=0;k<4;k++)s+=a.m[k*4+i]*b.m[c*4+k];r.m[c*4+i]=s;}return r;}
inline M4 toM4(const Frame&f,V3 s={1,1,1}){M4 r;V3 c[4]={f.r*s.x,f.u*s.y,f.b*s.z,f.o};for(int i=0;i<4;i++){r.m[i*4]=c[i].x;r.m[i*4+1]=c[i].y;r.m[i*4+2]=c[i].z;r.m[i*4+3]=i==3;}return r;}
inline M4 viewOf(const Frame&f){Frame i{{f.r.x,f.u.x,f.b.x},{f.r.y,f.u.y,f.b.y},{f.r.z,f.u.z,f.b.z},{-dot(f.r,f.o),-dot(f.u,f.o),-dot(f.b,f.o)}};return toM4(i);}
// Asymmetric projection from half-angle tangents, GL clip space.
inline M4 projTan(float l,float r,float u,float d,float n,float f){M4 p;memset(p.m,0,64);p.m[0]=2/(r-l);p.m[5]=2/(u-d);p.m[8]=(r+l)/(r-l);p.m[9]=(u+d)/(u-d);p.m[10]=-(f+n)/(f-n);p.m[11]=-1;p.m[14]=-2*f*n/(f-n);return p;}
inline M4 ortho(float h,float n,float f){M4 p;p.m[0]=p.m[5]=1/h;p.m[10]=-2/(f-n);p.m[14]=-(f+n)/(f-n);return p;}

inline uint32_t hash2(int x,int y){uint32_t h=(uint32_t)x*374761393u+(uint32_t)y*668265263u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
inline float rnd(int x,int y){return (hash2(x,y)&0xffffff)/16777216.f;}
inline float vnoise(float x,float y,int wrap=0){int ix=(int)floorf(x),iy=(int)floorf(y);float fx=x-ix,fy=y-iy;fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);
  auto g=[&](int a,int b){if(wrap){a=((a%wrap)+wrap)%wrap;b=((b%wrap)+wrap)%wrap;}return rnd(a,b);};
  return mixf(mixf(g(ix,iy),g(ix+1,iy),fx),mixf(g(ix,iy+1),g(ix+1,iy+1),fx),fy);}
