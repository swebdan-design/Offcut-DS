#include <stdint.h>
typedef struct{const int16_t*s;uint32_t pos,rate;int32_t gl,gr,dl,dr,f,q,lp,bp;}V;
/* 0: ETCH FOUNDRY's inner loop shape (calibration) */
void k0_etch(V*v,int32_t*L,int32_t*R,uint32_t n,uint32_t len,int32_t gain,int32_t fade){const int16_t*s=v->s;uint32_t pos=v->pos,rate=v->rate,i;int32_t gl=v->gl,gr=v->gr;
 for(i=0;i<n;i++){uint32_t ip=pos>>16;int32_t a,b,x,m;if(ip+1>=len)break;a=s[ip];b=s[ip+1];x=a+(((b-a)*(int32_t)((pos>>1)&0x7FFF))>>15);pos+=rate;m=(x*gain)>>15;L[i]+=(m*gl)>>15;R[i]+=(m*gr)>>15;if(fade){gain-=fade;if(gain<=0)break;}}v->pos=pos;}
/* 1: raw, no interpolation, ramped stereo gain */
void k1_nearest(V*v,int32_t*L,int32_t*R,uint32_t n){const int16_t*s=v->s;uint32_t pos=v->pos,rate=v->rate;int32_t gl=v->gl,gr=v->gr,dl=v->dl,dr=v->dr;
 do{int32_t x=s[pos>>14];pos+=rate;*L++ +=(x*gl)>>15;*R++ +=(x*gr)>>15;gl+=dl;gr+=dr;}while(--n);v->pos=pos;v->gl=gl;v->gr=gr;}
/* 2: linear interpolation, ramped stereo gain */
void k2_linear(V*v,int32_t*L,int32_t*R,uint32_t n){const int16_t*s=v->s;uint32_t pos=v->pos,rate=v->rate;int32_t gl=v->gl,gr=v->gr,dl=v->dl,dr=v->dr;
 do{const int16_t*p=s+(pos>>14);int32_t a=p[0],b=p[1];int32_t x=a+(((b-a)*(int32_t)(pos&0x3FFF))>>14);pos+=rate;*L++ +=(x*gl)>>15;*R++ +=(x*gr)>>15;gl+=dl;gr+=dr;}while(--n);v->pos=pos;v->gl=gl;v->gr=gr;}
/* 3: linear + resonant 2-pole state-variable filter */
void k3_linear_svf(V*v,int32_t*L,int32_t*R,uint32_t n){const int16_t*s=v->s;uint32_t pos=v->pos,rate=v->rate;int32_t gl=v->gl,gr=v->gr,dl=v->dl,dr=v->dr,f=v->f,q=v->q,lp=v->lp,bp=v->bp;
 do{const int16_t*p=s+(pos>>14);int32_t a=p[0],b=p[1];int32_t h,x=a+(((b-a)*(int32_t)(pos&0x3FFF))>>14);pos+=rate;lp+=(bp*f)>>14;h=x-lp-((bp*q)>>14);bp+=(h*f)>>14;*L++ +=(lp*gl)>>15;*R++ +=(lp*gr)>>15;gl+=dl;gr+=dr;}while(--n);v->pos=pos;v->gl=gl;v->gr=gr;v->lp=lp;v->bp=bp;}
/* 4: import resampler, one 16-tap output sample = 1 pass of this loop x16 */
int32_t k4_fir(const int16_t*x,const int16_t*c,uint32_t n){int32_t a=0;do{a+=*x++**c++;}while(--n);return a;}
