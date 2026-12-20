// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#pragma once
#include <array>
#include <cmath>
#include <algorithm>

namespace svr {
struct Point { double x=0, y=0; };
using Quad=std::array<Point,4>; // TL, TR, BR, BL in source-normalized coordinates
struct Homography { std::array<double,9> m{}; };
inline Quad defaultQuad(double x=.25,double y=.25,double w=.5,double h=.5) {
    return {{{x,y},{x+w,y},{x+w,y+h},{x,y+h}}};
}
inline double cross(Point a, Point b, Point c) {
    return (b.x-a.x)*(c.y-b.y)-(b.y-a.y)*(c.x-b.x);
}
inline bool validQuad(const Quad& q) {
    for (auto p:q) if(!std::isfinite(p.x)||!std::isfinite(p.y)||p.x<0||p.x>1||p.y<0||p.y>1) return false;
    for (int i=0;i<4;i++) if(cross(q[i],q[(i+1)%4],q[(i+2)%4])<1e-7) return false;
    return true;
}
// Projective transform from unit output square to ordered points in the source.
inline bool makeHomography(const Quad& q, Homography& result) {
    if(!validQuad(q)) return false;
    const auto &a=q[0],&b=q[1],&c=q[2],&d=q[3];
    const double dx1=b.x-c.x,dx2=d.x-c.x,dx3=a.x-b.x+c.x-d.x;
    const double dy1=b.y-c.y,dy2=d.y-c.y,dy3=a.y-b.y+c.y-d.y;
    double g=0,h=0;
    if(std::abs(dx3)>1e-12||std::abs(dy3)>1e-12) {
        double det=dx1*dy2-dx2*dy1;
        if(std::abs(det)<1e-12) return false;
        g=(dx3*dy2-dx2*dy3)/det;
        h=(dx1*dy3-dx3*dy1)/det;
    }
    result.m={b.x-a.x+g*b.x,d.x-a.x+h*d.x,a.x,
              b.y-a.y+g*b.y,d.y-a.y+h*d.y,a.y,
              g,h,1.0};
    for(double z:result.m) if(!std::isfinite(z)) return false;
    // Denominator must be positive over the whole rectangle; no projective pole.
    return 1+g>1e-7 && 1+h>1e-7 && 1+g+h>1e-7;
}
inline Point transform(const Homography& H,Point p) {
    auto& m=H.m; double d=m[6]*p.x+m[7]*p.y+m[8];
    return {(m[0]*p.x+m[1]*p.y+m[2])/d,(m[3]*p.x+m[4]*p.y+m[5])/d};
}
}
