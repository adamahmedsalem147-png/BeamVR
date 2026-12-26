#pragma once
// Shared by every pass. One sun or moon, a sky that follows the clock, two shadow maps, a live reflection cube and a few lamps.
static const char*GLSL_COMMON=R"(
layout(std140) uniform Frame{ mat4 vp[2]; vec4 eye[2]; mat4 sh; mat4 sh2; vec4 sun; vec4 misc; vec4 sunC; vec4 skyT; vec4 skyH; vec4 skyG; vec4 disc; vec4 lampP[4]; vec4 headP[2]; vec4 headD; vec4 carP[4]; vec4 carF[4]; };
layout(std140) uniform Mats{ vec4 mA[NM]; vec4 mB[NM]; };
)"; // misc: time, fog, exposure, 1 = reflection pass. sunC.w: night 0..1. lampP.w, headP.w: strength. disc: sun in the sky
static const char*GLSL_FRAG=R"(
uniform sampler2D uNoise;uniform mediump sampler2DArray uMat;uniform sampler2D uRear;uniform highp sampler2DShadow uShadow;uniform highp sampler2DShadow uFar;uniform mediump samplerCube uEnv;
vec3 skyBase(vec3 d){float h=clamp(d.y,0.,1.);vec3 c=mix(skyH.rgb,skyT.rgb,1.-exp(-h*3.4));float s=max(dot(d,disc.xyz),0.);return c+disc.w*vec3(1.,.62,.32)*(.30*pow(s,5.)*(1.-h)*(1.-h)+.35*pow(s,50.));}
vec3 envMap(vec3 d,float r){vec3 q=textureLod(uEnv,d,r*5.5).rgb;return q*q*8.;}
vec3 ambient(vec3 n){return mix(skyG.rgb,mix(skyT.rgb,skyH.rgb,.45)*.95,n.y*.5+.5);}
float pcf(highp sampler2DShadow m,vec3 p,float o){return (texture(m,vec3(p.xy+vec2(-o,-o*.4),p.z))+texture(m,vec3(p.xy+vec2(o*.4,-o),p.z))+texture(m,vec3(p.xy+vec2(o,o*.4),p.z))+texture(m,vec3(p.xy+vec2(-o*.4,o),p.z)))*.25;}
float shadow(vec3 w,vec3 n){vec4 q=sh*vec4(w+n*.03,1.);vec2 e=abs(q.xy);float k=max(e.x,e.y);if(k<.96)return pcf(uShadow,q.xyz*.5+.5,.75/2048.);
  q=sh2*vec4(w+n*.18,1.);e=abs(q.xy);k=max(e.x,e.y);if(k>=1.)return 1.;return mix(pcf(uFar,q.xyz*.5+.5,.7/1536.),1.,smoothstep(.85,1.,k));}
float carAO(vec3 w){float a=1.;for(int i=0;i<4;i++){vec3 d=w-carP[i].xyz;if(dot(d,d)>16.)continue;vec2 f=carF[i].xz;vec2 l=abs(vec2(dot(d.xz,vec2(-f.y,f.x)),dot(d.xz,f)))-vec2(.62,1.8);float k=length(max(l,0.));a*=1.-.78*smoothstep(.75,0.,k)*smoothstep(1.4,.1,abs(d.y));}return a;}
float ggx(vec3 n,vec3 v,vec3 l,float r){vec3 h=normalize(v+l);float a=r*r,nh=max(dot(n,h),0.),d=nh*nh*(a*a-1.)+1.;return a*a/(3.14*d*d)*.25/max(.1,dot(l,h)*dot(l,h));}
float fres(float c,float f){float x=1.-max(c,0.);x*=x*x*x*x;return f+(1.-f)*x;}
// Street lamps and your own headlights. Returns light arriving, adds a highlight into sp.
vec3 lamps(vec3 w,vec3 n,vec3 v,float ro,inout vec3 sp){vec3 r=vec3(0.);if(sunC.w<.03&&lampP[0].w<=0.&&headP[0].w+headP[1].w<=0.)return r;
  for(int i=0;i<4;i++){if(lampP[i].w<=0.)continue;vec3 d=lampP[i].xyz-w;float q=dot(d,d);if(q>900.)continue;vec3 l=d/sqrt(q);float a=lampP[i].w*smoothstep(900.,300.,q)*smoothstep(.05,.45,l.y)/(q+4.);vec3 c=vec3(1.,.74,.42)*a*max(dot(n,l),0.);r+=c;sp+=c*ggx(n,v,l,max(ro,.12));}
  for(int i=0;i<2;i++){if(headP[i].w<=0.)continue;vec3 d=w-headP[i].xyz;float z=dot(d,headD.xyz);if(z<.15||z>140.)continue;vec3 t=d-headD.xyz*z;float up=t.y/z,sd=length(t.xz)/z;float b=smoothstep(.62,.05,sd)*smoothstep(.075,-.01,up)*smoothstep(-.60,-.06,up);b+=1.6*exp(-sd*sd*22.)*smoothstep(.075,.0,up)*smoothstep(-.12,-.02,up);vec3 l=-normalize(d);vec3 c=vec3(1.,.95,.86)*headP[i].w*b/(z*z*.035+z*.25+9.)*(.12+.88*max(dot(n,l),0.));r+=c;sp+=c*ggx(n,v,l,max(ro,.15));}return r;}
vec3 tone(vec3 c){c*=misc.z;return clamp(c*(2.51*c+.03)/(c*(2.43*c+.59)+.14),0.,1.);}
vec3 finish(vec3 c,vec3 w,vec3 e){vec3 d=w-e;float l=length(d);float f=1.-exp(-l*l*misc.y);c=mix(c,skyBase(vec3(d.x,.02*l,d.z)/max(l,.01)),f*.93);if(misc.w>.5)return sqrt(clamp(c*.125,0.,1.));return tone(c);}
)";
static const char*VS_TERRAIN=R"(layout(location=0) in vec3 p;layout(location=1) in vec4 n;out highp vec3 w;out vec3 N;out highp vec3 E;
void main(){w=p;N=n.xyz;E=eye[VID].xyz;gl_Position=vp[VID]*vec4(p,1.);})";
static const char*FS_TERRAIN=R"(in highp vec3 w;in vec3 N;in highp vec3 E;out vec4 o;uniform sampler2D uRoad;
void main(){float dist=length(w-E);vec4 a=texture(uNoise,w.xz*.21),b=texture(uNoise,w.xz*.013),c=texture(uNoise,w.zx*1.37);float near=1./(1.+dist*.03);
 vec2 rd=texture(uRoad,w.xz/1024.+.5).xy;vec2 pd=abs(w.xz)-vec2(75.,45.);float pad=max(pd.x,pd.y);float wob=(a.r-.5)*.5;
 vec4 e2=texture(uNoise,w.zx*.0037+.2);vec3 g=mix(vec3(.046,.066,.021),vec3(.128,.118,.050),smoothstep(.30,.72,b.r*.55+e2.r*.45+(a.r-.5)*.45));g=mix(g,vec3(.060,.052,.030),smoothstep(.55,.8,a.r+(b.g-.5)*.4)*.5);g*=.55+.6*a.g+.7*(c.g-.5)*near;
 vec4 m0=texture(uMat,vec3(w.xz*.62,2.)),m1=texture(uMat,vec3(w.xz*.45,3.)),m9=texture(uMat,vec3(vec2(w.x+w.z,w.y*1.4)*.14,9.));g*=.35+1.75*m0.r*m0.g;vec3 dirt=vec3(.30,.225,.155)*(.25+1.45*m1.r)*(.5+.5*m1.g);vec3 rock=vec3(.30,.285,.26)*(.2+1.3*m9.r)*m9.g;
 float slope=smoothstep(.80,.66,normalize(N).y+(a.r-.5)*.12);vec3 col=mix(g,rock,slope);float edge=min(rd.y-4.6,pad);
 col=mix(col,dirt,smoothstep(1.7,.35,edge+wob)*(1.-slope*.5));float rough=.95;float dk=smoothstep(1.7,.35,edge+wob);vec2 mn=mix(mix(m0.ba,m1.ba,dk),m9.ba,slope)-.5;vec3 n=normalize(N+(vec3(a.b-.5,0.,a.a-.5)*.7*(.4+slope)+vec3(mn.x,0.,mn.y)*(1.5+slope))*near);
 float road=smoothstep(.10,-.08,rd.y-4.6+wob*.28),pd2=smoothstep(.05,-.05,pad);
 if(road+pd2>0.){vec4 ma=texture(uMat,vec3(w.xz*.71,0.)),mc=texture(uMat,vec3(w.xz*.33,1.));vec3 as=vec3(.080,.080,.083)*(.35+1.25*ma.r)*(.55+.45*ma.g)*(.80+.35*b.g+.25*(a.r-.5));float trk=smoothstep(.55,.0,abs(abs(abs(rd.x)-2.05)-.78));as*=1.-.18*trk;as*=1.-.35*smoothstep(.62,.66,texture(uNoise,w.xz*.045+.4).g)*smoothstep(.60,.55,a.r);
  float fw=max(fwidth(rd.x),.02);float wear=.55+.45*smoothstep(.35,.6,a.r+c.g*.25);float ln=smoothstep(fw,-fw,abs(abs(rd.x)-4.1)-.07);float ctr=abs(rd.x)<2.?smoothstep(fw,-fw,abs(abs(rd.x)-.13)-.055):0.;
  as=mix(as,vec3(.55),ln*wear*(1.-pd2));as=mix(as,vec3(.56,.38,.06),ctr*wear*(1.-pd2));
  vec3 co=vec3(.235,.229,.215)*(.30+1.25*mc.r)*(.80+.40*b.r)*mc.g;vec2 j=abs(fract(w.xz/7.5)-.5)*7.5;float jf=smoothstep(.02+dist*.0012,0.,3.75-max(j.x,j.y)-.012);co*=1.-.55*jf*near;co*=1.-.20*smoothstep(.45,.95,b.g*.6+a.r*.5);co=mix(co,vec3(.05),.35*smoothstep(.74,.9,a.r+(c.g-.5)*.3));
  float box=max(abs(w.x)-4.,-w.z-36.5);float bw=smoothstep(.09,.05,abs(box))*step(-37.,w.z)*step(w.z,30.);co=mix(co,vec3(.62,.44,.05),bw*wear);
  vec3 q=mix(as,co,pd2);float k=max(road,pd2);col=mix(col,q,k);rough=mix(rough,.55+.15*(1.-trk),k);vec2 rn=mix(ma.ba,mc.ba,pd2)-.5;n=normalize(mix(n,normalize(N+vec3(rn.x,0.,rn.y)*1.25*near),k));}
 vec3 v=normalize(E-w),l=sun.xyz;float s=shadow(w,vec3(0.,1.,0.))*max(dot(n,l),0.);float ao=carAO(w);vec3 sp=vec3(0.),lp=lamps(w,n,v,rough,sp);vec3 r=col*(sunC.rgb*s*mix(1.,ao,.4)+ambient(n)*ao+lp*3.14);
 r+=sunC.rgb*s*ggx(n,v,l,rough)*.035+sp*.05;if(misc.w<.5)r+=envMap(reflect(-v,n),rough)*fres(dot(n,v),.03)*(1.-rough)*.45*ao;o=vec4(finish(r,w,E),1.);})";
static const char*VS_SKY=R"(layout(location=0) in vec3 p;out vec3 d;void main(){d=p;vec4 q=vp[VID]*vec4(p*900.+eye[VID].xyz,1.);gl_Position=vec4(q.xy,q.w*.99999,q.w);})";
static const char*FS_SKY=R"(in vec3 d;out vec4 o;void main(){vec3 v=normalize(d);vec3 c=skyBase(v);float nt=sunC.w;
 if(nt>.02&&v.y>0.){vec3 q=v*170.;vec3 i=floor(q),f=fract(q)-.5;float h=fract(sin(dot(i,vec3(12.98,78.23,37.72)))*43758.5);if(h>.985){vec3 j=vec3(fract(h*913.),fract(h*517.),fract(h*271.))-.5;c+=vec3(.8,.9,1.)*smoothstep(.16,.02,length(f-j*.5))*(h-.985)*20.*nt*smoothstep(0.,.25,v.y)*(.7+.3*sin(misc.x*3.+h*900.));}
  float md=dot(v,sun.xyz);c+=vec3(.75,.82,.95)*smoothstep(.99965,.99978,md)*(.55+.45*texture(uNoise,v.xy*5.).r)*nt*1.3+vec3(.10,.13,.18)*pow(max(md,0.),90.)*nt;}
 if(v.y>.015){vec2 q=v.xz/(v.y+.12);float n=texture(uNoise,q*.045+misc.x*.0004).r*.62+texture(uNoise,q*.16+misc.x*.0008).r*.28+texture(uNoise,q*.6).r*.10;float k=smoothstep(.50,.72,n)*smoothstep(.02,.22,v.y);float lit=texture(uNoise,(q+sun.xz*.5)*.045).r;vec3 cl=mix(sunC.rgb*.21+skyH.rgb*.35,mix(skyT.rgb,skyH.rgb,.6)*.85,smoothstep(.45,.7,lit));c=mix(c,cl,k*.82);}
 c+=vec3(12.,9.5,6.5)*disc.w*smoothstep(.99965,.99985,dot(v,disc.xyz));
 float a=atan(v.x,v.z)/6.2832;for(int i=0;i<2;i++){float f=float(i);float h=texture(uNoise,vec2(a*(2.+f*2.),.13+f*.37)).r*(.17-.06*f)-(.03+.012*f)+texture(uNoise,vec2(a*14.,.7+f*.1)).r*.012;c=mix(c,mix(skyH.rgb*vec3(.62,.67,.74),skyH.rgb*vec3(.40,.47,.47),f),smoothstep(.0025,-.0025,v.y-h)*(.75+.15*f));}
 o=vec4(misc.w>.5?sqrt(clamp(c*.125,0.,1.)):tone(c),1.);})";
// Rigid props: per-instance frame columns; the w lane carries scale xyz and a tint seed.
static const char*VS_PROP=R"(layout(location=0) in vec3 p;layout(location=1) in vec4 n;layout(location=2) in vec2 t;layout(location=3) in vec4 r;layout(location=4) in vec4 u;layout(location=5) in vec4 b;layout(location=6) in vec4 c;
out highp vec3 w;out vec3 N;out highp vec3 L;out vec3 LN;out vec2 uv;flat out int mat;out highp vec3 E;flat out float seed;
void main(){vec3 s=vec3(r.w,u.w,b.w);L=p*s;w=r.xyz*L.x+u.xyz*L.y+b.xyz*L.z+c.xyz;vec3 m=n.xyz/s;LN=n.xyz;N=normalize(r.xyz*m.x+u.xyz*m.y+b.xyz*m.z);mat=int(n.w*127.+.5);uv=t;seed=c.w;
#ifdef SHADOW
 E=vec3(0.);gl_Position=(uView==0?sh:sh2)*vec4(w,1.);
#else
 E=eye[VID].xyz;gl_Position=vp[VID]*vec4(w,1.);
#endif
})";
static const char*FS_DEPTH=R"(void main(){})";
static const char*FS_PROP=R"(uniform sampler2D uLeaf;in highp vec3 w;in vec3 N;in highp vec3 L;in vec3 LN;in vec2 uv;flat in int mat;in highp vec3 E;flat in float seed;out vec4 o;
void main(){vec3 n=normalize(N),v=normalize(E-w);if(dot(n,v)<0.&&(mat==PANES))n=-n;vec4 A=mA[mat*2],B=mA[mat*2+1];float glow=mB[mat].x;vec3 c=A.rgb,em=vec3(0.);float ro=A.a,me=B.x,coat=B.y,ao=1.;vec3 q3=abs(LN);if(mat>=LEAF0&&mat<PANES){vec4 t=texture(uLeaf,uv);if(t.a<.5)discard;c=t.rgb;}vec2 q=q3.y>.7?L.xz:q3.x>q3.z?L.zy:L.xy;
 if(B.z>=0.){vec4 mt=texture(uMat,vec3(q*B.w,B.z));c*=(.30+1.35*mt.r)*mix(1.,mt.g,.8);vec3 T=normalize(cross(vec3(.13,1.,.21),n)),K=cross(n,T);n=normalize(n+(T*(mt.b-.5)+K*(mt.a-.5))*(1.1/(1.+length(w-E)*.03)));}
 if(mat>=BLD){float gr=texture(uNoise,w.xz*.11+w.y*.07).r;c*=.78+.44*gr;c=mix(c,c*vec3(.55,.5,.42),smoothstep(.7,0.,L.y+.3*gr)*step(0.,L.y)*.55);}
 if(glow>7.5&&glow<8.5){float lit=step(.45,fract(sin(dot(floor(L*.42+.5),vec3(12.7,31.1,7.3))+seed*40.)*4375.5));em=vec3(1.,.66,.30)*(.55+.45*texture(uNoise,L.xy*.23).r)*lit*sunC.w*.55;}
 else if(glow>8.5&&glow<9.5)em=vec3(1.,.78,.46)*(.05+3.2*sunC.w);else if(glow>9.5)em=A.rgb*(.55+.55*sunC.w);
 float nl=max(dot(n,sun.xyz),0.),s=nl>0.?shadow(w,n)*nl:0.;vec3 f0=mix(vec3(.04),c,me),sp=vec3(0.);vec3 lp=lamps(w,n,v,ro,sp);vec3 r=c*(1.-me)*(sunC.rgb*s+ambient(n)*ao+lp*3.14);r+=sunC.rgb*s*ggx(n,v,sun.xyz,max(ro,.1))*f0+sp*f0*2.;
 if(misc.w<.5&&ro<.7){vec3 R=reflect(-v,n);r+=envMap(R,ro)*(f0*me+(1.-f0)*fres(dot(n,v),.04)*(1.-ro)*max(coat,.35))*ao;}else r+=ambient(n)*f0*me;float al=1.;if(mat==PANES){al=clamp(fres(dot(n,v),.06)+.16,0.,1.);}o=vec4(finish(r+em,w,E),al);})";
static const char*FS_TREE=R"(in highp vec3 w;in vec3 N;in highp vec3 L;in vec3 LN;in vec2 uv;flat in int mat;in highp vec3 E;flat in float seed;uniform sampler2D uLeaf;
#ifdef SHADOW
void main(){if(mat>=LEAF0&&texture(uLeaf,uv).a<.45)discard;}
#else
out vec4 o;void main(){vec3 c;float al=1.;vec3 n=normalize(N);bool lf=mat>=LEAF0;if(lf){vec4 t=texture(uLeaf,uv);al=clamp((t.a-.42)/max(fwidth(t.a),.0001)+.5,0.,1.);if(al<.02)discard;c=t.rgb*(.62+.75*seed)*mix(vec3(1.),vec3(1.28,1.02,.62),step(.86,fract(seed*7.3))*.6);if(mat==LEAF0+1)c*=.62;if(mat==LEAF0+2)c*=vec3(.50,.60,.52);if(mat==LEAF0+2)c*=.30+.95*clamp((.995-uv.y)*2.3,0.,1.);else c*=.42+.70*clamp(length(L.xz)*.30+(L.y-1.)*.045,0.,1.);}else{vec4 mt=texture(uMat,vec3(atan(L.x,L.z)*.9,L.y*.35,9.));c=mA[mat*2].rgb*(.3+1.3*mt.r)*mt.g;}
 vec3 v=normalize(E-w);float wrap=clamp(dot(n,sun.xyz)*.6+.4,0.,1.);float s=shadow(w,n);float back=pow(max(dot(-v,sun.xyz),0.),4.)*.7*(lf?1.:0.);vec3 sp=vec3(0.),lp=lamps(w,normalize(n+v),v,.9,sp);vec3 r=c*(sunC.rgb*s*(wrap+back)+ambient(n)*.95+lp*2.2);o=vec4(finish(r,w,E),al);}
#endif
)";
// Deformable car: eight lattice nodes per vertex, trilinear. Normals use the cofactor of the deformed cell Jacobian.
static const char*VS_CAR=R"(layout(location=0) in vec3 p;layout(location=1) in vec3 q;layout(location=2) in uvec4 i0;layout(location=3) in uvec4 i1;layout(location=4) in vec4 nu;layout(location=5) in vec4 z;
layout(std140) uniform Nodes{vec4 nd[NN];};uniform mediump sampler2DArray uHurt;uniform float uLay;out highp vec3 w;out vec3 N;out highp vec3 P;out vec2 uv;out highp vec3 E;out vec2 dm;out vec2 occ;flat out int mat;
void main(){vec4 a=nd[i0.x],b=nd[i0.y],c=nd[i0.z],d=nd[i0.w],e=nd[i1.x],f=nd[i1.y],g=nd[i1.z],h=nd[i1.w];
 vec4 x00=mix(a,b,q.x),x10=mix(c,d,q.x),x01=mix(e,f,q.x),x11=mix(g,h,q.x),y0=mix(x00,x10,q.y),y1=mix(x01,x11,q.y),r=mix(y0,y1,q.z);
 vec3 J0=mix(mix((b-a).xyz,(d-c).xyz,q.y),mix((f-e).xyz,(h-g).xyz,q.y),q.z),J1=mix((x10-x00).xyz,(x11-x01).xyz,q.z),J2=(y1-y0).xyz;
 vec3 n=nu.x*cross(J1,J2)+nu.y*cross(J2,J0)+nu.z*cross(J0,J1);N=n*(1./max(length(n),1e-9));w=r.xyz;P=p;mat=int(z.x+.5);uv=z.yz;occ=vec2(z.w,nu.w);
 float k=clamp((r.w-.05)*1.3,0.,1.);if(uv.x>=0.&&mat<16){float dn=textureLod(uHurt,vec3(uv,uLay),1.).r;w-=N*dn*.030;if(k>0.){vec3 s=sin(p.yzx*23.+p.zxy*17.)+.5*sin(p.zxy*51.+p.yzx*37.);float rg=1.-2.*abs(fract(dot(p,vec3(1.3,2.1,4.7))*1.35+.15*s.y)-.5);w+=N*((s.x*s.y+s.z*.4)*.016+(rg-.5)*.050)*k-N*.012*k;}} // creased sheet metal
 dm=vec2(k,max(length(J0)/.45,length(J2)/.42));
#ifdef SHADOW
 E=vec3(0.);gl_Position=(uView==0?sh:sh2)*vec4(w,1.);
#else
 E=eye[VID].xyz;gl_Position=vp[VID]*vec4(w,1.);
#endif
})";
static const char*FS_CAR=R"(in highp vec3 w;in vec3 N;in highp vec3 P;in vec2 uv;in highp vec3 E;in vec2 dm;in vec2 occ;flat in int mat;uniform vec4 uPaint;uniform vec4 uMir[3];uniform vec4 uGlow;uniform vec4 uGlow2;uniform vec4 uLit;uniform vec4 uTrimCol;uniform mediump sampler2DArray uHurt;uniform float uLay;uniform sampler2D uLeaf;
#ifndef SHADOW
out vec4 o;
#endif
float ln(float d,float t){float f=fwidth(d);return smoothstep(t+f,t,abs(d))*min(1.,t*2.5/max(f,1e-4));}
void main(){if(dm.y>2.6)discard;
#ifndef SHADOW
 vec3 v=normalize(E-w),n=normalize(N);bool back=!gl_FrontFacing;float k=dm.x;vec2 hurt=uv.x>=0.&&mat<16?texture(uHurt,vec3(uv,uLay)).rg:vec2(0.);float lit=P.z<0.?(P.x<0.?uLit.x:uLit.y):(P.x<0.?uLit.z:uLit.w);
#ifdef GLASS
 if(back)n=-n;
 if(mat==M_lens||mat==M_redlens){bool rd=mat==M_redlens;float fr=fres(dot(n,v),.05);vec3 r=envMap(reflect(-v,n),0.)*fr+sunC.rgb*shadow(w,n)*ggx(n,v,sun.xyz,.08)*.05;float a=clamp(fr+(rd?.55:.07)+hurt.g*.35,0.,1.);if(rd)r+=(vec3(.16,.004,.005)*(ambient(n)+sunC.rgb*.3*max(dot(n,sun.xyz),0.))+vec3(.9,.03,.015)*(uGlow.y*.10+uGlow.z*.45)*lit)*.55;if(k>.22){float c=texture(uNoise,P.xy*5.+P.z*3.).g;if(c<.62)discard;r+=.12*ambient(n);}o=vec4(finish(r/max(a,.02),w,E)*a,a);return;}
 float cr=0.;if(k>.03){vec2 u=(abs(N.y)>.75?P.xz:vec2(P.z,P.y))*9.;vec2 i=floor(u),f=fract(u);float d1=9.,d2=9.;for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){vec2 c=vec2(float(x),float(y)),h=fract(sin(vec2(dot(i+c,vec2(127.1,311.7)),dot(i+c,vec2(269.5,183.3))))*43758.5);float d=length(c+h-f);if(d<d1){d2=d1;d1=d;}else d2=min(d2,d);}if(k>.30&&fract(sin(dot(i,vec2(12.9,78.2)))*43758.5)<(k-.30)*2.2)discard;cr=smoothstep(.07,.0,d2-d1)*smoothstep(.03,.12,k);}
 float fr=fres(dot(n,v),.05);float grime=texture(uNoise,P.xy*vec2(2.3,.7)+P.z).r;float inside=back?.22:1.;vec3 r=envMap(reflect(-v,n),0.)*fr*inside+sunC.rgb*shadow(w,n)*ggx(n,v,sun.xyz,.09)*.04*inside;vec3 am=ambient(n)+sunC.rgb*.25;r+=cr*am*.8;r+=am*.06*smoothstep(.5,.85,grime)*(back?.35:1.);float a=clamp(fr*inside+(back?.04:.30)+cr*.5,0.,1.);o=vec4(finish(r/max(a,.02),w,E)*a,a);
#else
 vec4 A=mA[mat*2],B=mA[mat*2+1];float gl=mB[mat].x;vec3 c=A.rgb,em=vec3(0.);float ro=A.a,me=B.x,coat=B.y,oc=back?occ.y:occ.x;bool pt=mat==M_paint,skin=mat<3;if(pt){c=uPaint.rgb*mix(.10,1.,smoothstep(.04,.24,oc));me=uPaint.a;}if(mat==M_accent)c*=uTrimCol.rgb;
 if(k>.02&&skin){vec3 fn=normalize(cross(dFdx(w),dFdy(w)));if(dot(fn,v)<0.)fn=-fn;vec3 m=back?-n:n;n=normalize(mix(n,dot(fn,m)<0.?n:(back?-fn:fn),min(.75,k*1.3)));}
 if(back)n=-n;
 if(hurt.r>.004&&!back){float h=hurt.r*(.8+.4*texture(uNoise,P.zy*3.+P.x).r)*.05;vec3 dx=dFdx(w),dy=dFdy(w),r1=cross(dy,n),r2=cross(n,dx);float det=dot(dx,r1);n=normalize(n+clamp((r1*dFdx(h)+r2*dFdy(h))*sign(det)/max(abs(det),1e-9),-1.,1.));}
 vec3 T=normalize(cross(vec3(.13,1.,.21),n)),K=cross(n,T);if(B.z>=0.){vec3 rn=abs(normalize(cross(dFdx(P),dFdy(P))+1e-12));vec2 q=rn.y>.7?P.xz:(rn.x>.6?P.zy:P.xy);vec4 mt=texture(uMat,vec3(q*B.w,B.z));c*=.45+1.2*mt.r;n=normalize(n+(T*(mt.b-.5)+K*(mt.a-.5))*(B.z>4.5?1.1:.75));}
 if(mat==M_fins)c*=.35+1.3*step(.35,fract(P.y*70.));if(mat==M_satin||mat==M_rim)ro+=.10*(texture(uNoise,vec2(P.x*3.,P.y*70.)).g-.5);
 if(mat==M_roofcloth&&P.y>1.)c*=.9;
 if(mat==M_mirror){vec3 R=reflect(-v,n);vec3 q=vec3(dot(R,uMir[0].xyz),dot(R,uMir[1].xyz),dot(R,uMir[2].xyz));vec2 m2=q.xy/max(q.z,.05)/vec2(uMir[0].w,uMir[1].w)*.5+.5;bool in_=m2.x>0.&&m2.x<1.&&m2.y>0.&&m2.y<1.&&q.z>.05&&uMir[2].w>.5;vec3 im=in_?texture(uRear,m2).rgb:tone(envMap(R,0.));if(k>.12)im*=.4+.6*step(.35,texture(uNoise,P.xy*9.).g);o=vec4(misc.w>.5?vec3(.2):im*.92,1.);return;}
 if(mat==M_screen){vec3 sc=vec3(.010,.016,.020);vec2 t=uv;float yy=t.y-.5;float rdl=abs(yy-.16*sin(t.x*7.+.6+uGlow2.w)*step(.3,t.x));if(t.x>.33){sc=mix(sc,vec3(.10,.12,.125),smoothstep(.034,.026,rdl));float gr=max(ln(fract(t.x*5.+t.y*1.3+uGlow2.w*.7)-.5,.010),ln(fract(t.y*4.-t.x*.8)-.5,.012));sc+=vec3(.018,.025,.028)*gr;float d=length((t-vec2(.66,.5+.16*sin(.66*7.+.6+uGlow2.w)))*vec2(1.8,1.));sc=mix(sc,vec3(.95,.55,.03),smoothstep(.040,.032,d));}else{for(int i=0;i<4;i++){float y=.80-.2*float(i);vec2 b=abs(t-vec2(.165,y))-vec2(.125,.072);if(max(b.x,b.y)<0.)sc=vec3(.030,.045,.050)+vec3(.05,.07,.07)*step(length((t-vec2(.075,y))*vec2(1.8,1.)),.035)+vec3(.09)*step(abs(t.y-y-.014),.010)*step(.12,t.x)*step(t.x,.25);}}if(min(min(t.x,1.-t.x)*1.8,min(t.y,1.-t.y))<.03)sc=vec3(0.);c=vec3(.004);em=sc*1.5*uGlow2.z*(k>.2?step(.5,texture(uNoise,t*3.).g):1.);}
 if(gl>.5&&gl<6.5){float g=gl<1.5?uGlow.x*1.6:gl<2.5?uGlow.w*3.5:gl<3.5?uGlow.y*1.1:gl<4.5?uGlow.z*2.6:gl<5.5?uGlow2.x*1.6:uGlow2.y*1.6;em=(gl<2.5?vec3(.93,.96,1.):gl<4.5?vec3(1.,.035,.015):gl<5.5?vec3(1.):vec3(1.,.42,.03))*g*lit;}
 float ao=1.;if(back&&skin){c=vec3(.030,.031,.033)+uPaint.rgb*.06;coat=0.;ro=.85;me=0.;}
 if(skin&&!back){float ns=texture(uNoise,P.zy*1.7+P.x*vec2(.9,.4)).r,ng=texture(uNoise,P.zy*vec2(1.3,5.)+P.xz*vec2(4.,1.)).g,dirt=smoothstep(.55,.24,P.y)*(.20+.45*ns);c=mix(c,vec3(.13,.105,.08),dirt*.55);coat*=1.-dirt*.6;
  float st=texture(uNoise,vec2(P.z*1.1+P.x*.7,P.y*26.+P.x*9.)).g,sc=clamp(smoothstep(.02,.35,hurt.g*(.35+1.3*st))+k*smoothstep(.45,.75,ng+k*.35)*.8,0.,1.);if(pt){c=mix(c,mix(vec3(.30,.30,.31),vec3(.42,.41,.40),step(.62,st)),sc*.8);me=mix(me,.55,sc);ro=mix(ro,.45,sc);}else c=mix(c,vec3(.12),sc*.6);coat*=1.-sc*.9;ao*=1.-k*.25;}
 float nl=max(dot(n,sun.xyz),0.),s=nl>0.?shadow(w,n)*nl:0.;bool inner=mat>=16&&mat<30;ao*=skin&&!back?mix(.40,1.,oc):oc*mix(.55,1.35,oc);if(back||inner)s*=smoothstep(.02,.25,oc);
 vec3 sp=vec3(0.),lp=vec3(0.);if(!inner)lp=lamps(w,n,v,ro,sp);else lp=vec3(.010,.012,.014)*uGlow2.z*sunC.w*(1.+smoothstep(1.2,.0,abs(P.z+.3)));
 vec3 f0=mix(vec3(.04),c,me);vec3 r=c*(1.-me*.75)*(sunC.rgb*s+ambient(n)*ao+lp*3.14);r+=sunC.rgb*s*ggx(n,v,sun.xyz,max(ro,.12))*f0*1.3+sp*mix(f0,vec3(.3),coat*.3);
 vec3 R=reflect(-v,n);float so=ao*mix(1.,smoothstep(-.3,.25,R.y+oc-.35),.6);if(me>.02)r+=envMap(R,ro)*f0*me*so*(pt?.9+.5*step(.72,texture(uNoise,P.xz*31.+P.yx*17.).g):1.);if(coat>.01){r+=envMap(R,.02)*fres(dot(n,v),.05)*coat*so;r+=sunC.rgb*s*ggx(n,v,sun.xyz,.07)*.05*coat;}
 o=vec4(finish(r+em,w,E),1.);
#endif
#endif
})";
static const char*VS_FX=R"(layout(location=0) in vec3 p;layout(location=1) in vec3 t;layout(location=2) in vec4 c;out vec3 uv;out vec4 C;out highp vec3 w;out highp vec3 E;void main(){uv=t;C=c;w=p;E=eye[VID].xyz;gl_Position=vp[VID]*vec4(p,1.);})";
static const char*FS_FX=R"(in vec3 uv;in vec4 C;in highp vec3 w;in highp vec3 E;out vec4 o;uniform sampler2D uFont;void main(){
 if(uv.z<.5){o=vec4(C.rgb,C.a*texture(uFont,uv.xy).r);o.rgb*=o.a;}
 else if(uv.z<1.5){vec2 q=uv.xy*2.-1.;float n=texture(uNoise,uv.xy*.35+C.rg).r;float a=C.a*smoothstep(1.,.15,length(q)+(n-.5)*.9);vec3 sp=vec3(0.);vec3 c=C.rgb*(sunC.rgb*.35+ambient(vec3(0.,1.,0.))+lamps(w,vec3(0.,1.,0.),normalize(E-w),1.,sp)*2.);o=vec4(finish(c,w,E)*a,a);}
 else if(uv.z<2.5){float a=C.a*smoothstep(1.,.7,abs(uv.x*2.-1.))*(.6+.5*texture(uNoise,w.xz*2.).g);o=vec4(vec3(.006)*a,a);}
 else if(uv.z<3.5){float a=C.a*uv.y*uv.y*(.55+.45*sin(uv.x*40.+misc.x*3.));o=vec4(C.rgb*a,a*.25);} // mission gate: a curtain of light
 else{float a=C.a*pow(clamp(1.-length(uv.xy*2.-1.),0.,1.),2.2);o=vec4(C.rgb*a,0.);}})"; // lamp glare, additive
