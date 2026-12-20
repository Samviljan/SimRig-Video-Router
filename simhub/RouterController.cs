// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
using System;
using System.Collections.Concurrent;
using System.Diagnostics;
using System.IO;
using System.Threading;

namespace SimRigVideoRouter.SimHub
{
    public sealed class RouterSettings
    {
        public string RouterPath { get; set; } = "";
        public bool AutoStart { get; set; }
        public bool AutoStop { get; set; }
    }
    internal sealed class GameSnapshot
    {
        internal readonly bool Online;
        internal readonly string Game, CarId, Model;
        internal readonly long Stamp = Stopwatch.GetTimestamp();
        internal GameSnapshot(bool online, string game, string carId, string model)
        { Online = online; Game = game ?? ""; CarId = carId ?? ""; Model = model ?? ""; }
        internal bool Fresh { get { return (Stopwatch.GetTimestamp() - Stamp) / (double)Stopwatch.Frequency <= 6; } }
    }
    internal sealed class RouterController : IDisposable
    {
        private readonly BridgeClient bridge = new BridgeClient();
        private readonly ConcurrentQueue<string> queue = new ConcurrentQueue<string>();
        private readonly Timer timer;
        private RouterSettings settings;
        private GameSnapshot snapshot;
        private int disposed, working;
        private volatile string state = "Waiting for Router";
        private volatile string game = "", car = "";
        private volatile bool connected, running, loaded;
        private bool wasOnline, autoConsumed, pendingStart, pendingShow, pendingStop;
        private DateTime retryLaunch = DateTime.MinValue, startDeadline;
        private string activeGame = "";
        internal string State { get { return state; } }
        internal string Game { get { return game; } }
        internal string Car { get { return car; } }
        internal bool Connected { get { return connected; } }
        internal bool Running { get { return running; } }
        internal bool ProfileActive { get { return loaded; } }

        internal RouterController(RouterSettings initial)
        {
            UpdateSettings(initial);
            timer = new Timer(Work, null, 0, 750);
        }
        internal void UpdateSettings(RouterSettings value)
        {
            Volatile.Write(ref settings, new RouterSettings {RouterPath = value.RouterPath, AutoStart = value.AutoStart, AutoStop = value.AutoStop});
        }
        internal void SetTelemetry(GameSnapshot value) { Volatile.Write(ref snapshot, value); }
        internal void Enqueue(string command)
        {
            if (Volatile.Read(ref disposed) != 0 || queue.Count >= 16) return;
            queue.Enqueue(command);
        }

        private bool Launch(RouterSettings options)
        {
            if (bridge.WindowExists) return true;
            if (DateTime.UtcNow < retryLaunch) return false;
            retryLaunch = DateTime.UtcNow.AddSeconds(12);
            string file = options.RouterPath ?? "";
            if (!Path.IsPathRooted(file) || !File.Exists(file) ||
                !String.Equals(Path.GetFileName(file), "SimRigVideoRouter.exe", StringComparison.OrdinalIgnoreCase))
            { state = "Select the v1.1.0 Router executable"; return false; }
            try
            {
                using (Process process = Process.Start(new ProcessStartInfo
                {
                    FileName = file, Arguments = "--simhub",
                    WorkingDirectory = Path.GetDirectoryName(file), UseShellExecute = false
                })) { }
                state = "Starting Router...";
                return true;
            }
            catch (Exception ex) { state = "Could not start Router: " + ex.Message; return false; }
        }
        private void UpdateStatus(uint? flags)
        {
            connected = flags.HasValue;
            running = flags.HasValue && (flags.Value & BridgeClient.Running) != 0;
            loaded = flags.HasValue && (flags.Value & BridgeClient.ProfileActive) != 0;
            if (!flags.HasValue) state = bridge.WindowExists ? "Router unavailable or older than v1.1.0" : "Router not running";
            else if ((flags.Value & BridgeClient.Enabled) == 0) state = "Enable SimHub link in Router";
            else if ((flags.Value & BridgeClient.Busy) != 0) state = "Router editing / busy";
            else if (running) state = loaded ? "Outputs running — car profile active" : "Outputs running";
            else state = loaded ? "Ready — car profile active" : "Connected — waiting for car profile";
        }

        private void Work(object unused)
        {
            if (Volatile.Read(ref disposed) != 0 || Interlocked.Exchange(ref working, 1) != 0) return;
            try
            {
                var options = Volatile.Read(ref settings);
                var data = Volatile.Read(ref snapshot);
                bool online = data != null && data.Online && data.Fresh && !String.IsNullOrWhiteSpace(data.Game);
                bool explicitOffline = data != null && !data.Online;
                game = online ? data.Game : ""; car = online ? data.Model : "";
                if (online && (!wasOnline || activeGame != data.Game))
                { autoConsumed = false; activeGame = data.Game; }
                if (explicitOffline && wasOnline)
                {
                    if (options.AutoStop) pendingStop = true;
                    autoConsumed = false;
                    wasOnline = false;
                }
                else if (online) wasOnline = true;
                string command;
                bool reload = false;
                while (queue.TryDequeue(out command))
                {
                    if (command == "OPEN") { pendingShow = true; Launch(options); }
                    else if (command == "START")
                    {
                        pendingStart = true; pendingStop = false;
                        autoConsumed = true; startDeadline = DateTime.UtcNow.AddSeconds(20);
                        Launch(options);
                    }
                    else if (command == "STOP")
                    {
                        pendingStop = true; pendingStart = false; autoConsumed = true;
                    }
                    else if (command == "RELOAD") reload = true;
                }
                if (pendingStart && DateTime.UtcNow > startDeadline) pendingStart = false;
                if (online && options.AutoStart && !autoConsumed && !bridge.WindowExists) Launch(options);
                if (!bridge.WindowExists)
                {
                    connected = running = loaded = false;
                    if (DateTime.UtcNow >= retryLaunch) state = "Router not running";
                    pendingStop = false;
                    return;
                }
                uint? flags = bridge.Send(online ? BridgeClient.Online(data.Game, data.CarId, data.Model) : "OFFLINE");
                UpdateStatus(flags);
                if (!flags.HasValue || (flags.Value & BridgeClient.Enabled) == 0) return;
                if ((flags.Value & BridgeClient.Busy) != 0) return;
                if (pendingShow) { bridge.Send("SHOW"); pendingShow = false; }
                if (pendingStop)
                {
                    pendingStop = false; autoConsumed = true;
                    UpdateStatus(bridge.Send("STOP")); return;
                }
                if (reload) UpdateStatus(bridge.Send("RELOAD"));
                if (pendingStart)
                {
                    pendingStart = false;
                    var result = bridge.Send("START"); UpdateStatus(result);
                    if (result.HasValue && (result.Value & BridgeClient.Rejected) != 0)
                        state = "Start failed — check source, destination and crop in Router";
                    return;
                }
                if (online && options.AutoStart && !autoConsumed)
                {
                    // Start once per game session; never undo a manual stop/hotkey.
                    if (running) { autoConsumed = true; return; }
                    if (loaded && (flags.Value & BridgeClient.AutoSelect) != 0)
                    {
                        var result = bridge.Send("AUTOSTART"); UpdateStatus(result);
                        if (running) autoConsumed = true;
                        else if (result.HasValue && (result.Value & BridgeClient.Rejected) != 0)
                        { autoConsumed = true; state = "Auto-start declined — check Router settings"; }
                    }
                }
            }
            catch (Exception ex) { state = "Router link: " + ex.Message; }
            finally { Interlocked.Exchange(ref working, 0); }
        }
        public void Dispose()
        {
            if (Interlocked.Exchange(ref disposed, 1) != 0) return;
            timer.Dispose();
            // The application is independent: do not kill it when SimHub reloads a plugin.
            // If no more telemetry comes, the Router expires it automatically.
        }
    }
}
