// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

namespace SimRigVideoRouter.SimHub
{
    internal sealed class DisplayItem
    {
        internal readonly string Device, Name;
        internal DisplayItem(string device,string name) { Device=device;Name=name; }
        public override string ToString() { return Name; }
    }
    internal sealed class OutputState
    {
        internal int Display, Filter, Aspect, Brightness, Contrast, Gamma, Sharpness;
        internal bool Flip;
        internal string Region;
        internal static OutputState Parse(string s)
        {
            var a=s.Split('\t');
            return new OutputState{Display=int.Parse(a[0]),Flip=a[1]=="1",Filter=int.Parse(a[2]),Aspect=int.Parse(a[3]),
                Brightness=int.Parse(a[4]),Contrast=int.Parse(a[5]),Gamma=int.Parse(a[6]),Sharpness=int.Parse(a[7]),Region=a[8]};
        }
    }
    internal sealed class EngineState
    {
        internal const uint RunningFlag=2, BusyFlag=4, DetectedFlag=8, ProfileFlag=16, AutoFlag=32;
        internal uint Flags;
        internal int Source,Fps;
        internal bool Auto,Delay;
        internal string Status,Car,CarStatus,CarKey,Folder;
        internal OutputState[] Outputs;
        internal List<DisplayItem> Displays;
        internal bool Running {get{return (Flags&RunningFlag)!=0;}}
        internal bool Busy {get{return (Flags&BusyFlag)!=0;}}
        internal bool Matched {get{return (Flags&ProfileFlag)!=0;}}
        internal static EngineState Parse(string packet)
        {
            string[] a=packet.Split('\n'); if(a.Length<10||a[0]!="SVR2")return null;
            var general=a[2].Split('\t');
            var state=new EngineState{Flags=uint.Parse(a[1]),Source=int.Parse(general[0]),Fps=int.Parse(general[1]),Auto=general[2]=="1",Delay=general[3]=="1",
                Outputs=new[]{OutputState.Parse(a[3]),OutputState.Parse(a[4])},Status=a[5],Car=a[6],CarStatus=a[7],CarKey=a[8],Folder=a[9],
                Displays=new List<DisplayItem>()};
            for(int i=10;i<a.Length;i++){var line=a[i].Split('\t');if(line.Length==2)state.Displays.Add(new DisplayItem(line[0],line[1]));}
            return state;
        }
    }
    // Load only the matching bundled architecture, using its absolute path.
    // The DLL is intentionally retained until process exit, avoiding unload
    // while the rendering thread is still releasing its D3D resources.
    internal sealed class NativeEngine
    {
        [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
        private static extern IntPtr LoadLibraryEx(string path,IntPtr file,uint flags);
        [DllImport("kernel32.dll",CharSet=CharSet.Ansi,ExactSpelling=true)]
        private static extern IntPtr GetProcAddress(IntPtr module,string name);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int InitDelegate();
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate void StopDelegate();
        [UnmanagedFunctionPointer(CallingConvention.Cdecl,CharSet=CharSet.Unicode)]
        private delegate int CommandDelegate([MarshalAs(UnmanagedType.LPWStr)]string text,int length);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl,CharSet=CharSet.Unicode)]
        private delegate int StateDelegate([Out,MarshalAs(UnmanagedType.LPWStr)]StringBuilder buffer,int capacity);
        private readonly InitDelegate init;
        private readonly StopDelegate stop;
        private readonly CommandDelegate command;
        private readonly StateDelegate state;
        private readonly StringBuilder buffer=new StringBuilder(65536);
        private static readonly object LoadGate=new object();
        private static NativeEngine shared;
        internal static NativeEngine Load()
        {
            lock(LoadGate){if(shared==null)shared=new NativeEngine();return shared;}
        }
        private T Bind<T>(IntPtr module,string name) where T:class
        {
            IntPtr f=GetProcAddress(module,name);if(f==IntPtr.Zero)f=GetProcAddress(module,"_"+name);
            if(f==IntPtr.Zero)throw new EntryPointNotFoundException(name);
            return (T)(object)Marshal.GetDelegateForFunctionPointer(f,typeof(T));
        }
        private NativeEngine()
        {
            string arch=Environment.Is64BitProcess?"x64":"x86";
            string path=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"SimRigVideoRouter",arch,"SimRigVideoRouter.Engine.dll");
            if(!File.Exists(path))throw new FileNotFoundException("Missing integrated engine: "+path);
            var module=LoadLibraryEx(Path.GetFullPath(path),IntPtr.Zero,0x1100);
            if(module==IntPtr.Zero)throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
            init=Bind<InitDelegate>(module,"SVR_Initialize");stop=Bind<StopDelegate>(module,"SVR_Shutdown");
            command=Bind<CommandDelegate>(module,"SVR_Command");state=Bind<StateDelegate>(module,"SVR_GetState");
        }
        internal int Initialize(){return init();}
        internal void Shutdown(){stop();}
        internal bool Send(string text){return !String.IsNullOrEmpty(text)&&text.Length<=4096&&command(text,text.Length)==1;}
        internal EngineState Poll(out string error)
        {
            error="";buffer.Clear();if(state(buffer,buffer.Capacity)<=0)return null;
            string packet=buffer.ToString();
            if(packet.StartsWith("ERROR\n",StringComparison.Ordinal)){error=packet.Substring(6);return null;}
            return EngineState.Parse(packet);
        }
        internal static string Hex(string value)
        {return BitConverter.ToString(Encoding.UTF8.GetBytes(value??"")).Replace("-","").ToLowerInvariant();}
        internal static string Online(string game,string car,string model)
        {
            if(String.IsNullOrWhiteSpace(game)||Encoding.UTF8.GetByteCount(game)>128||Encoding.UTF8.GetByteCount(car??"")>256||
                Encoding.UTF8.GetByteCount(model??"")>256)return "OFFLINE";
            return "GAME\t"+Hex(game)+"\t"+Hex(car)+"\t"+Hex(model);
        }
    }
}
