// HLSL as far as the looks and lines of art_fx*.py use it, for clang's vectors: see_fx.py puts it before what it draws.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>
typedef float float2 __attribute__((ext_vector_type(2)));typedef float float3 __attribute__((ext_vector_type(3)));typedef float float4 __attribute__((ext_vector_type(4)));
typedef unsigned uint;
#define I static inline
I float2 mk2(float a,float b){float2 r={a,b};return r;} I float2 mk2(float a){return mk2(a,a);} I float2 mk2(float2 a){return a;}
I float3 mk3(float a,float b,float c){float3 r={a,b,c};return r;} I float3 mk3(float a){return mk3(a,a,a);} I float3 mk3(float2 a,float b){return mk3(a.x,a.y,b);} I float3 mk3(float a,float2 b){return mk3(a,b.x,b.y);} I float3 mk3(float3 a){return a;}
I float4 mk4(float a,float b,float c,float d){float4 r={a,b,c,d};return r;} I float4 mk4(float3 a,float b){return mk4(a.x,a.y,a.z,b);} I float4 mk4(float2 a,float b,float c){return mk4(a.x,a.y,b,c);} I float4 mk4(float a){return mk4(a,a,a,a);} I float4 mk4(float2 a,float2 b){return mk4(a.x,a.y,b.x,b.y);} I float4 mk4(float a,float3 b){return mk4(a,b.x,b.y,b.z);} I float4 mk4(float4 a){return a;} I float4 mk4(float a,float2 b,float c){return mk4(a,b.x,b.y,c);}
#define U1(n,e) I float n(float x){return e;} I float2 n(float2 v){float2 r;for(int i=0;i<2;i++){float x=v[i];r[i]=e;}return r;} I float3 n(float3 v){float3 r;for(int i=0;i<3;i++){float x=v[i];r[i]=e;}return r;} I float4 n(float4 v){float4 r;for(int i=0;i<4;i++){float x=v[i];r[i]=e;}return r;}
#define U2(n,e) I float n(float x,float y){return e;} I float2 n(float2 v,float2 w){float2 r;for(int i=0;i<2;i++){float x=v[i],y=w[i];r[i]=e;}return r;} I float3 n(float3 v,float3 w){float3 r;for(int i=0;i<3;i++){float x=v[i],y=w[i];r[i]=e;}return r;} I float4 n(float4 v,float4 w){float4 r;for(int i=0;i<4;i++){float x=v[i],y=w[i];r[i]=e;}return r;}
#define MIX(n,T,a,b) I T n(T x,float y){return n(x,a(y));}
namespace H{
U1(saturate,x<0?0:x>1?1:x) U1(frac,x-floorf(x)) U1(abs,fabsf(x)) U1(floor,floorf(x)) U1(round,roundf(x)) U1(exp,expf(x)) U1(exp2,exp2f(x)) U1(log,logf(x)) U1(log2,log2f(x)) U1(sin,sinf(x)) U1(cos,cosf(x)) U1(tan,tanf(x)) U1(acos,acosf(x)) U1(asin,asinf(x)) U1(atan,atanf(x)) U1(sqrt,sqrtf(x)) U1(sign,x>0?1.f:x<0?-1.f:0.f) U1(ceil,ceilf(x)) U1(rcp,1/x) U1(rsqrt,1/sqrtf(x)) U1(trunc,truncf(x))
U2(min,x<y?x:y) U2(max,x>y?x:y) U2(pow,powf(x,y)) U2(fmod,fmodf(x,y)) U2(step,y>=x?1.f:0.f) U2(atan2,atan2f(x,y))
#define SC(n) I float2 n(float2 a,float b){return n(a,mk2(b));} I float3 n(float3 a,float b){return n(a,mk3(b));} I float4 n(float4 a,float b){return n(a,mk4(b));} I float2 n(float a,float2 b){return n(mk2(a),b);} I float3 n(float a,float3 b){return n(mk3(a),b);} I float4 n(float a,float4 b){return n(mk4(a),b);}
SC(min) SC(max) SC(pow) SC(fmod) SC(step)
#define NM(n) template<class A,class B> requires(std::is_arithmetic_v<A>&&std::is_arithmetic_v<B>&&!(std::is_same_v<A,float>&&std::is_same_v<B,float>)) I float n(A a,B b){return n((float)a,(float)b);}
NM(min) NM(max) NM(pow) NM(fmod) NM(step) NM(atan2)
#define N1(n) I float n(int a){return n((float)a);} I float n(double a){return n((float)a);} I float n(uint a){return n((float)a);} I float n(bool a){return n((float)a);}
N1(saturate) N1(frac) N1(abs) N1(floor) N1(sin) N1(cos) N1(exp) N1(sqrt) N1(round)
template<class T,class U,class V> I auto clamp(T a,U b,V c){return min(max(a,(float)b),(float)c);} I float3 clamp(float3 a,float3 b,float3 c){return min(max(a,b),c);} I float2 clamp(float2 a,float2 b,float2 c){return min(max(a,b),c);}
I float lerp(float a,float b,float t){return a+(b-a)*t;} I float2 lerp(float2 a,float2 b,float t){return a+(b-a)*t;} I float3 lerp(float3 a,float3 b,float t){return a+(b-a)*t;} I float4 lerp(float4 a,float4 b,float t){return a+(b-a)*t;} I float3 lerp(float3 a,float3 b,float3 t){return a+(b-a)*t;} I float2 lerp(float2 a,float2 b,float2 t){return a+(b-a)*t;} I float4 lerp(float4 a,float4 b,float4 t){return a+(b-a)*t;} I float3 lerp(float a,float3 b,float t){return lerp(mk3(a),b,t);} I float3 lerp(float3 a,float b,float t){return lerp(a,mk3(b),t);}
I float smoothstep(float a,float b,float x){float t=saturate((x-a)/(b-a));return t*t*(3-2*t);} I float3 smoothstep(float a,float b,float3 v){return mk3(smoothstep(a,b,v.x),smoothstep(a,b,v.y),smoothstep(a,b,v.z));}
I float dot(float2 a,float2 b){return a.x*b.x+a.y*b.y;} I float dot(float3 a,float3 b){return a.x*b.x+a.y*b.y+a.z*b.z;} I float dot(float4 a,float4 b){return a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w;}
template<class T> I float length(T a){return sqrtf(dot(a,a));} template<class T> I T normalize(T a){return a/sqrtf(dot(a,a));} template<class T> I float distance(T a,T b){return length(a-b);} I float3 cross(float3 a,float3 b){return a.yzx*b.zxy-a.zxy*b.yzx;} I float3 reflect(float3 i,float3 n){return i-2*dot(i,n)*n;}
template<class T> I T ddx(T a){T r=0.002f;return r;} template<class T> I T ddy(T a){T r=0.002f;return r;} template<class T> I T fwidth(T a){T r=0.004f;return r;}
typedef int i3 __attribute__((ext_vector_type(3))); I bool any(i3 a){return a.x||a.y||a.z;} I bool any(float3 a){return a.x||a.y||a.z;} I bool isfinite1(float a){return std::isfinite(a);}
struct float2x2{float2 r[2];float2x2(float a,float b,float c,float d){r[0]=mk2(a,b);r[1]=mk2(c,d);} float2x2(float2 a,float2 b){r[0]=a;r[1]=b;}}; I float2 mul(float2x2 m,float2 v){return mk2(dot(m.r[0],v),dot(m.r[1],v));} I float2 mul(float2 v,float2x2 m){return m.r[0]*v.x+m.r[1]*v.y;}
struct SamplerState{};
struct Texture2D{int w=1,h=1;const unsigned char*d=nullptr;
 float4 at(int x,int y)const{x=(x%w+w)%w;y=(y%h+h)%h;const unsigned char*p=d+4*(size_t(y)*w+x);return mk4(p[0],p[1],p[2],p[3])/255.f;}
 float4 Sample(SamplerState,float2 u)const{if(!d)return mk4(0.5f);float x=u.x*w-.5f,y=u.y*h-.5f;int a=floorf(x),b=floorf(y);x-=a;y-=b;return lerp(lerp(at(a,b),at(a+1,b),x),lerp(at(a,b+1),at(a+1,b+1),x),y);}
 template<class L> float4 SampleLevel(SamplerState s,float2 u,L)const{return Sample(s,u);} float4 SampleGrad(SamplerState s,float2 u,float2,float2)const{return Sample(s,u);}};
#define Texture2DSample(t,s,u) t.Sample(s,u)
#define Texture2DSampleLevel(t,s,u,l) t.SampleLevel(s,u,l)
#define Texture2DSampleGrad(t,s,u,a,b) t.SampleGrad(s,u,a,b)
#define Texture2DSampleBias(t,s,u,b) t.Sample(s,u)
struct M44{}; struct RV{M44 TranslatedWorldToView;float4 ViewSizeAndInvSize=mk4(800,800,1/800.f,1/800.f);float3 PreViewTranslation;float4 AtmosphereLightDirection[2]={mk4(.4f,-.3f,.6f,0),mk4(0)},AtmosphereLightIlluminanceOnGroundPostTransmittance[2]={mk4(0),mk4(0)};float ViewToClip[4][4]={{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}};}; static RV ResolvedView,View;
static float3 VR,VU,VF; I float4 mul(float4 v,M44){float3 a=v.xyz;return mk4(dot(a,VR),dot(a,VU),dot(a,VF),0);}
static unsigned seed=7; I float rnd(){seed=seed*1664525u+1013904223u;unsigned x=seed^(seed>>15);x*=2654435761u;x^=x>>13;return (x>>8)/16777216.f;}
I float rand(float a){return rnd()*a;} I float3 rand(float3 a){return mk3(rnd(),rnd(),rnd())*a;} I float2 rand(float2 a){return mk2(rnd(),rnd())*a;}
}

#define float2(...) mk2(__VA_ARGS__)
#define float3(...) mk3(__VA_ARGS__)
#define float4(...) mk4(__VA_ARGS__)
#define sincos(a,s,c) {float a_=a;s=sinf(a_);c=cosf(a_);}
#undef I
