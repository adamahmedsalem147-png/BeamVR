// Everything you hear is synthesised here; no sound files. Each cylinder fires into a modelled exhaust pipe.
#pragma once
#include <atomic>
#include "vec.h"
struct Audio{
  // written by the game once a frame
  std::atomic<float> rpm{900},load{0},slip{0},wind{0},volume{0.8f},on{0},pace{1},boost{0},turbo{0.5f},rough{0},speed{0},rub{0},crunch{0},cabin{1},health{1};std::atomic<int> cyl{4};
  std::atomic<float> hit{0},glass{0},chime{0};
  static constexpr int DL=2048;static constexpr float F=48000;
  struct Pipe{float d[DL]={};int p=0;float lp=0;float run(float x,float len,float refl,float damp){float r=p-len;if(r<0)r+=DL;int i=(int)r;float f=r-i,y=d[i]*(1-f)+d[(i+1)%DL]*f;lp+=(y-lp)*damp;float o=x-lp*refl;d[p]=o;p=(p+1)%DL;return o;}};
  struct Mode{float a=0,ph=0,f=300,k=0.9995f;};
  Pipe ex[2],in;Mode ring[12],tink[8];float ph=0,r=900,l=0,sl=0,w=0,gate=0,bo=0,last=0,pulse[2]={},env[2]={},body=0,wl=0,wl2=0,rg=0,sq=0,sqp=0,wh=0,gear=0,blow=0,pop=0,th=0,thp=0,ru=0,rb1=0,rb2=0,nl=0,cr=0,cab[2]={},dc[2]={},dcx[2]={},ch_=0,chp=0,sp=0;int prevCyl=-1;uint32_t seed=1;
  float noise(){seed=seed*1664525u+1013904223u;return (int32_t)seed/2147483648.f;}
  void render(float*out,int frames,int ch){
    const int n=cyl;const float tr=std::max(rpm.load(),0.f),tl=load,ts=slip,tw=wind,vol=volume,g=on,pc=pace,tb=boost,tu=turbo,ro=rough,sd=speed,tb2=rub,cn=crunch,ca=cabin,hp=health;
    float h=hit.exchange(0),gl=glass.exchange(0),ci=chime.exchange(0);if(ci>0){ch_=1;chp=0;}
    if(h>0.01f){th=std::min(1.6f,th+h*1.2f);for(auto&m:ring)if(m.a<h){m.f=140+fabsf(noise())*2600;m.a=std::max(m.a,h*(0.5f+0.5f*fabsf(noise()))*(m.f>900?0.45f:1));m.k=1-(0.00012f+0.00034f*fabsf(noise())+m.f*1.2e-7f);}}
    if(gl>0)for(auto&m:tink){m.f=3200+fabsf(noise())*6500;m.a=std::max(m.a,0.20f*std::min(1.f,gl)*fabsf(noise()));m.k=1-(0.0004f+0.0012f*fabsf(noise()));}
    if(l-tl>0.30f&&tr>3000){if(bo*tu>0.25f)blow=std::max(blow,bo*tu);if(n>=8||tu>0.6f)pop=1;}
    static const uint8_t bank8[8]={0,1,0,0,1,0,1,1};const float pipe=n==8?430.f:n==6?330.f:300.f,edge=n==8?0.90f:1.15f;
    for(int i=0;i<frames;i++){const float k=0.0011f;r+=(tr-r)*k;l+=(tl-l)*0.0022f;sl+=(ts-sl)*0.002f;w+=(tw-w)*k;gate+=(g-gate)*0.0008f;bo+=(tb-bo)*k;rg+=(ro-rg)*k;ru+=(tb2-ru)*0.004f;cr+=(cn-cr)*0.003f;sp+=(sd-sp)*k;const float nz=noise();nl+=(nz-nl)*0.22f; // nl: air rushing through pipes has no hiss
      // cylinders: a sharp blow-down, longer and louder under load, each a touch different
      ph+=r/120/F*pc;if(ph>=1)ph-=1;int c=(int)(ph*n);if(c!=prevCyl&&r>250){prevCyl=c;int b=n==8?bank8[c&7]:n==6?(c&1):0;float miss=hp<0.55f&&fabsf(noise())<(0.55f-hp)*1.2f?0.1f:1;float amp=(0.20f+0.80f*l)*(0.90f+0.16f*noise()+0.10f*(c==1)-0.07f*(c==2))*miss;pulse[b]=amp;}
      if(pop>0){pop-=1/(F*0.55f);if(fabsf(noise())>0.99965f)pulse[(int)(seed>>20)&1]+=1.1f*pop;}
      float e[2];const float dec=1-(0.0085f*edge+r*1.5e-6f)*pc;for(int b=0;b<2;b++){pulse[b]*=dec;env[b]+=(pulse[b]-env[b])*0.18f;e[b]=ex[b].run(env[b]*(1+nl*(0.22f+0.95f*l)),pipe*(b?1.07f:1),0.62f,0.20f+0.35f*l);}
      if(n!=8&&n!=6)e[1]=e[0];float mono=(e[0]+e[1])*0.5f;const float gain=0.42f*(n==8?1.15f:1);
      float it=in.run((nl*1.7f+mono)*l*(0.35f+r*6e-5f)*(0.6f+0.4f*sinf(ph*6.2832f*n)),96,0.55f,0.45f)*0.10f; // intake roar
      float tick=nz*nz*nz*(fmodf(ph*n*2,1.f)<0.08f?0.05f:0)*(1-0.6f*l);wh+=(2600+6200*bo+r*0.12f)/F*pc;if(wh>=1)wh-=1;float whistle=sinf(wh*6.2832f)*bo*bo*tu*0.020f;gear+=r*0.31f/F*pc;if(gear>=1)gear-=1;float whine=sinf(gear*6.2832f)*0.010f*l*clampf(sp*0.03f,0,1);
      blow*=0.99990f;float bl=(nz-wl)*blow*(0.10f+0.04f*sinf(blow*60));
      // tyres, road, wind
      wl+=(nz-wl)*0.045f;wl2+=(wl-wl2)*0.02f;float road=(wl2*(1.6f+5.0f*rg)+wl*0.35f*rg*(1+nz))*clampf(sp*0.035f,0,1.3f),air=wl*w*0.75f+(nz-wl)*w*w*0.05f;
      sqp+=(620+230*sl+60*wl*8)/F*pc;if(sqp>=1)sqp-=1;float tri=fabsf(sqp*4-2)-1;sq=(tri+0.35f*sinf(sqp*12.566f)+0.25f*sinf(sqp*20.6f)+nz*0.35f)*sl*(1-0.75f*rg)*0.085f+wl*sl*rg*1.1f;
      // metal: thump, ringing panels, grinding, tinkling glass
      th*=0.99978f;thp+=(46+60*th)/F*pc;if(thp>=1)thp-=1;float bang=sinf(thp*6.2832f)*th*0.55f+wl*th*th*2.2f;if(cr>0.01f&&fabsf(noise())<cr*0.0035f){Mode&m=ring[(seed>>8)%12];m.f=260+fabsf(noise())*3000;m.a=std::max(m.a,cr*(0.12f+0.30f*fabsf(noise())));m.k=0.9991f;}float metal=0;for(auto&m:ring)if(m.a>1e-4f){m.ph+=m.f/F*pc;if(m.ph>=1)m.ph-=1;metal+=sinf(m.ph*6.2832f+1.4f*sinf(m.ph*17.3f)*m.a)*m.a;m.a*=m.k;}
      float crackle=(nz-wl)*cr*0.22f*(fabsf(noise())>0.6f);const float q=0.26f;rb1+=q*rb2;float hpv=nz-rb1-0.18f*rb2;rb2+=q*hpv;float grind=rb2*ru*0.16f*(0.6f+wl2*14);float gt=0;for(auto&m:tink)if(m.a>1e-4f){m.ph+=m.f/F*pc;if(m.ph>=1)m.ph-=1;gt+=sinf(m.ph*6.2832f)*m.a;m.a*=m.k;}
      float bell=0;if(ch_>0.001f){chp+=1/F;bell=(sinf(chp*6.2832f*784)+(chp>0.11f?sinf(chp*6.2832f*1175):0))*ch_*0.10f;ch_*=0.99991f;}
      float common=it+tick+whistle+whine+bl+bang+metal*0.30f+crackle+grind+gt+road*0.55f+air+sq;
      for(int b=0;b<ch;b++){int s=b&1;float x=(e[s]*0.7f+e[1-s]*0.3f)*gain+common;float y=x-dcx[s]+0.9975f*dc[s];dcx[s]=x;dc[s]=y;cab[s]+=(y-cab[s])*0.20f;x=mixf(y,cab[s]*1.10f+(y-cab[s])*0.16f,ca);out[i*ch+b]=(tanhf(x*1.35f)*gate+bell)*vol;}}}
};
