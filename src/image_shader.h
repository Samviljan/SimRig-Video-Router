// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#pragma once
namespace svr {
inline constexpr char ImageShader[]=R"HLSL(
Texture2D sourceTex : register(t0);
SamplerState linearClamp : register(s0);
cbuffer Params : register(b0) { float4 a; float4 b; float4 c; float4 flags; float4 image0; float4 image1; float4 image2; };
// image0: source width/height, filter, sharpening; image1: brightness, contrast, gamma, reserved;
// image2: output aspect remap x/y, reserved.
struct V { float4 pos:SV_POSITION; float2 uv:TEXCOORD0; };
V VS(uint id:SV_VertexID) { V o; float2 uv=float2((id<<1)&2,id&2); o.uv=uv; o.pos=float4(uv*float2(2,-2)+float2(-1,1),0,1); return o; }
float cubic(float x) { x=abs(x); if(x<1) return ((1.5*x-2.5)*x)*x+1; if(x<2) return ((-0.5*x+2.5)*x-4)*x+2; return 0; }
float sinc(float x) { if(abs(x)<0.00001) return 1; float p=3.14159265359*x; return sin(p)/p; }
float lanczos(float x) { x=abs(x); return x<3 ? sinc(x)*sinc(x/3) : 0; }
float3 loadPixel(int2 xy) { return sourceTex.Load(int3(clamp(xy,int2(0,0),int2(image0.xy)-1),0)).rgb; }
float3 filtered(float2 uv) {
  int method=(int)image0.z;
  [branch] if(method==0) return sourceTex.SampleLevel(linearClamp,uv,0).rgb;
  float2 px=uv*image0.xy-0.5; int2 base=int2(floor(px)); float2 f=frac(px); float3 sum=0; float den=0;
  [branch] if(method==1){
    [unroll] for(int y=-1;y<=2;++y) {float wy=cubic(y-f.y); [unroll] for(int x=-1;x<=2;++x){float w=wy*cubic(x-f.x);sum+=loadPixel(base+int2(x,y))*w;den+=w;}}
  } else {
    float wx[6];float wy[6]; [unroll] for(int j=0;j<6;++j){wx[j]=lanczos(j-2-f.x);wy[j]=lanczos(j-2-f.y);}
    [unroll] for(int y=0;y<6;++y) { [unroll] for(int x=0;x<6;++x){float w=wx[x]*wy[y];sum+=loadPixel(base+int2(x-2,y-2))*w;den+=w;}}
  }
  return saturate(sum/max(den,0.00001));
}
float4 PS(V i):SV_TARGET {
  float2 p=(i.uv-0.5)*image2.xy+0.5;
  if(any(p<0)||any(p>1))return float4(0,0,0,1);
  if(flags.x>0.5)p.x=1-p.x;float3 v=float3(p,1);float d=dot(c.xyz,v);float2 q=float2(dot(a.xyz,v),dot(b.xyz,v))/d;if(flags.y>0.5)q=1-q;
  float3 rgb=filtered(q);
  [branch] if(image0.w>0.0001){float2 t=1/image0.xy;float3 avg=(sourceTex.SampleLevel(linearClamp,q+float2(t.x,0),0).rgb+sourceTex.SampleLevel(linearClamp,q-float2(t.x,0),0).rgb+sourceTex.SampleLevel(linearClamp,q+float2(0,t.y),0).rgb+sourceTex.SampleLevel(linearClamp,q-float2(0,t.y),0).rgb)*0.25;float3 mid=sourceTex.SampleLevel(linearClamp,q,0).rgb;rgb+=image0.w*(mid-avg);}
  rgb=saturate((rgb*image1.x-0.5)*image1.y+0.5);rgb=pow(rgb,1.0/max(image1.z,0.01));return float4(rgb,1);
}
)HLSL";
}
