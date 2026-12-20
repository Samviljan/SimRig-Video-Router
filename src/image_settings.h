// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#pragma once
#include "geometry.h"
namespace svr {
enum class Filter {Bilinear=0,Bicubic=1,Lanczos=2};
enum class Aspect {Stretch=0,Fit=1,Fill=2};
struct ImageSettings {Filter filter=Filter::Bilinear; Aspect aspect=Aspect::Stretch; int brightness=100,contrast=100,gamma=100,sharpness=0;};
inline bool validImage(const ImageSettings&s){return int(s.filter)>=0&&int(s.filter)<=2&&int(s.aspect)>=0&&int(s.aspect)<=2&&s.brightness>=50&&s.brightness<=150&&s.contrast>=50&&s.contrast<=150&&s.gamma>=50&&s.gamma<=200&&s.sharpness>=0&&s.sharpness<=100;}
inline double estimateAspect(const Quad&q,double w,double h){auto d=[&](Point a,Point b){return std::hypot((a.x-b.x)*w,(a.y-b.y)*h);};double width=d(q[0],q[1])+d(q[3],q[2]),height=d(q[0],q[3])+d(q[1],q[2]);return height>1e-7?width/height:1.;}
// Output UV remap about the center. Fit produces black bars; Fill center-crops.
inline Point aspectFactors(Aspect mode,double source,double target){if(source<=0||target<=0||mode==Aspect::Stretch)return {1,1};if(mode==Aspect::Fit)return source>=target?Point{1,source/target}:Point{target/source,1};return source>=target?Point{target/source,1}:Point{1,source/target};}
}
