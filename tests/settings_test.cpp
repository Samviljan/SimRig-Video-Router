// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include "../src/car_info.h"
#include "../src/image_settings.h"
using namespace svr;
int main(){
const char* yaml="WeekendInfo:\r\n TrackName: test\r\nDriverInfo:\r\n DriverCarIdx: 7\r\n Drivers:\r\n - CarIdx: 3\r\n   CarID: 31\r\n   CarScreenName: Other car\r\n - CarIdx: 7\r\n   CarID: 145\r\n   CarPath: porsche992gt3r\r\n   CarScreenName: 'Porsche 911 GT3 R (992)'\r\nSessionInfo:\r\n DriverCarIdx: 3\r\n";
auto c=parseCar(yaml);assert(c&&c->id==145&&c->name=="Porsche 911 GT3 R (992)"&&c->path=="porsche992gt3r");
c=parseCar("DriverInfo:\n  Drivers:\n    - CarIdx: 9\n      CarPath: bmw\n      CarID: 22\n  DriverCarIdx: 9\n");assert(c&&c->id==22&&c->name=="bmw");
assert(!parseCar("DriverInfo:\n DriverCarIdx: -1\n Drivers:\n - CarIdx: 0\n   CarID: 1\n"));
assert(!parseCar("SessionInfo:\n DriverCarIdx: 1\n Drivers:\n - CarIdx: 1\n   CarID: 2\n"));
assert(!parseCar("DriverInfo:\n DriverCarIdx: 3\n Drivers:\n - CarIdx: 2\n   CarID: 99\n"));
assert(!parseCar("DriverInfo:\n DriverCarIdx: 3\n Drivers:\n - CarIdx: 3\n   CarID: bogus\n"));
assert(validImage(ImageSettings{}));ImageSettings s;s.gamma=0;assert(!validImage(s));s=ImageSettings{};s.filter=(Filter)99;assert(!validImage(s));
auto q=defaultQuad(0,0,1,1);assert(std::abs(estimateAspect(q,1920,1080)-16.0/9)<1e-8);
auto f=aspectFactors(Aspect::Fit,4,2);assert(f.x==1&&f.y==2);f=aspectFactors(Aspect::Fill,4,2);assert(f.x==.5&&f.y==1);f=aspectFactors(Aspect::Fit,1,2);assert(f.x==2&&f.y==1);f=aspectFactors(Aspect::Stretch,4,2);assert(f.x==1&&f.y==1);
std::cout << "Car parsing and image settings tests passed.\n";
}
