// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#include "../src/geometry.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include <random>
using namespace svr;
static void eq(Point a,Point b){assert(std::abs(a.x-b.x)<1e-8 && std::abs(a.y-b.y)<1e-8);}
int main(){
 Homography h; auto q=defaultQuad(.1,.2,.6,.5); assert(makeHomography(q,h));
 eq(transform(h,{0,0}),q[0]); eq(transform(h,{1,0}),q[1]); eq(transform(h,{1,1}),q[2]); eq(transform(h,{0,1}),q[3]); eq(transform(h,{.5,.5}),{.4,.45});
 q={{{.2,.1},{.8,.2},{.95,.85},{.1,.7}}}; assert(makeHomography(q,h));
 eq(transform(h,{0,0}),q[0]); eq(transform(h,{1,0}),q[1]); eq(transform(h,{1,1}),q[2]); eq(transform(h,{0,1}),q[3]);
 // A projective transformation maps each output edge onto its corresponding source line.
 auto mid=transform(h,{.5,0}); assert(std::abs(cross(q[0],mid,q[1]))<1e-9);
 auto bad=q; std::swap(bad[1],bad[2]); assert(!makeHomography(bad,h));
 bad=q; bad[1]=bad[0]; assert(!makeHomography(bad,h));
 bad=q; bad[1].x=2; assert(!makeHomography(bad,h));
 std::mt19937 rng(42); std::uniform_real_distribution<double> z(.02,.4);
 for(int i=0;i<10000;i++){Quad k={{{z(rng),z(rng)},{1-z(rng),z(rng)},{1-z(rng),1-z(rng)},{z(rng),1-z(rng)}}}; if(!validQuad(k))continue; assert(makeHomography(k,h)); eq(transform(h,{0,0}),k[0]); eq(transform(h,{1,0}),k[1]); eq(transform(h,{1,1}),k[2]); eq(transform(h,{0,1}),k[3]);}
 std::cout<<"Geometry tests passed (10,000 random quadrilaterals).\n";
}
