// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
using System;
using System.Collections.Concurrent;
using System.Diagnostics;
using System.Threading;

namespace SimRigVideoRouter.SimHub
{
    public sealed class RouterSettings
    {
        public bool AutoStart {get;set;}
        public bool AutoStop {get;set;}
    }
    internal sealed class GameSnapshot
    {
        internal readonly bool Online;
        internal readonly string Game, CarId, Model;
        internal readonly long Stamp=Stopwatch.GetTimestamp();
        internal GameSnapshot(bool online,string game,string carId,string model)
        {Online=online;Game=game??"";CarId=carId??"";Model=model??"";}
        internal bool Fresh {get{return (Stopwatch.GetTimestamp()-Stamp)/(double)Stopwatch.Frequency<=6;}}
    }
    internal sealed class RouterController:IDisposable
    {
        private readonly ConcurrentQueue<string> queue=new ConcurrentQueue<string>();
        private readonly object gate=new object();
        private readonly Timer timer;
        private NativeEngine engine;
        private RouterSettings settings;
        private GameSnapshot snapshot;
        private volatile EngineState current;
        private int disposed,working;
        private volatile string state="Loading integrated DirectX engine...";
        private volatile string game="",car="";
        private bool wasOnline,autoConsumed,pendingStop;
        private string activeGame="";
        private DateTime retryAt=DateTime.MinValue,lastTelemetry=DateTime.MinValue;
        internal string State {get{return state;}}
        internal string Game {get{return game;}}
        internal string Car {get{return car;}}
        internal EngineState Current {get{return current;}}
        internal bool Connected {get{return current!=null;}}
        internal bool Running {get{var s=current;return s!=null&&s.Running;}}
        internal bool ProfileActive {get{var s=current;return s!=null&&s.Matched;}}
        internal RouterController(RouterSettings initial)
        {UpdateSettings(initial);timer=new Timer(Work,null,0,350);}
        internal void UpdateSettings(RouterSettings options)
        {Volatile.Write(ref settings,new RouterSettings{AutoStart=options.AutoStart,AutoStop=options.AutoStop});}
        internal void SetTelemetry(GameSnapshot value){Volatile.Write(ref snapshot,value);}
        internal void Enqueue(string command)
        {if(Volatile.Read(ref disposed)==0&&queue.Count<64)queue.Enqueue(command);}
        private void Work(object unused)
        {
            if(Volatile.Read(ref disposed)!=0||Interlocked.Exchange(ref working,1)!=0)return;
            lock(gate)
            {
                try
                {
                    if(Volatile.Read(ref disposed)!=0)return;
                    var now=DateTime.UtcNow;
                    if(engine==null){if(now<retryAt)return;retryAt=now.AddSeconds(5);engine=NativeEngine.Load();retryAt=now;}
                    string error;var s=engine.Poll(out error);current=s;
                    if(s==null)
                    {
                        if(now>=retryAt){retryAt=now.AddSeconds(2);engine.Initialize();}
                        state=String.IsNullOrEmpty(error)?"Starting integrated DirectX engine...":error;return;
                    }
                    state=s.Status;
                    var options=Volatile.Read(ref settings);
                    var data=Volatile.Read(ref snapshot);
                    bool online=data!=null&&data.Online&&data.Fresh&&!String.IsNullOrWhiteSpace(data.Game);
                    bool explicitOffline=data!=null&&!data.Online;
                    game=online?data.Game:"";car=online?data.Model:"";
                    if(online&&(!wasOnline||activeGame!=data.Game)){autoConsumed=false;activeGame=data.Game;}
                    if(explicitOffline&&wasOnline){if(options.AutoStop)pendingStop=true;autoConsumed=false;wasOnline=false;}
                    else if(online)wasOnline=true;
                    if(now-lastTelemetry>=TimeSpan.FromMilliseconds(700))
                    {
                        engine.Send(online?NativeEngine.Online(data.Game,data.CarId,data.Model):"OFFLINE");lastTelemetry=now;
                    }
                    string cmd;bool manual=false;
                    while(queue.TryDequeue(out cmd))
                    {
                        if(cmd=="START"||cmd=="STOP"||cmd.StartsWith("SELECT\t",StringComparison.Ordinal)){autoConsumed=true;manual=true;pendingStop=false;}
                        if(!engine.Send(cmd))state="Engine busy; retry the operation.";
                    }
                    if(pendingStop){if(engine.Send("AUTO_STOP"))pendingStop=false;return;}
                    if(!manual&&online&&options.AutoStart&&!autoConsumed)
                    {
                        if(s.Running){autoConsumed=true;return;}
                        if(!s.Busy&&s.Matched&&s.Auto&&engine.Send("AUTOSTART"))autoConsumed=true;
                    }
                }
                catch(Exception ex){state="Integrated engine: "+ex.Message;current=null;retryAt=DateTime.UtcNow.AddSeconds(5);}
                finally{Interlocked.Exchange(ref working,0);}
            }
        }
        public void Dispose()
        {
            if(Interlocked.Exchange(ref disposed,1)!=0)return;timer.Dispose();
            // The only native calls under this gate copy a small queue/snapshot.
            // Shutdown signals the dedicated thread, not SimHub's UI or telemetry thread.
            lock(gate){if(engine!=null)engine.Shutdown();current=null;}
        }
    }
}
