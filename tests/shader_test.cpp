// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <iostream>
#include <cstring>
#include "../src/image_shader.h"
int main(){using Microsoft::WRL::ComPtr;struct Entry{const char* name;const char* profile;};for(auto e:{Entry{"VS","vs_5_0"},Entry{"PS","ps_5_0"}}){ComPtr<ID3DBlob> code,errors;auto hr=D3DCompile(svr::ImageShader,strlen(svr::ImageShader),nullptr,nullptr,nullptr,e.name,e.profile,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,code.GetAddressOf(),errors.GetAddressOf());if(FAILED(hr)){std::cerr<<"Shader "<<e.name<<" failed: "<<std::hex<<(unsigned)hr<<"\n";if(errors)std::cerr<<(const char*)errors->GetBufferPointer()<<"\n";return 1;}}std::cout<<"Direct3D 11 shader compilation passed.\n";return 0;}
