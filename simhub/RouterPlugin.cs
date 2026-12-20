// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
using System;
using System.Diagnostics;
using System.Globalization;
using System.Reflection;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using GameReaderCommon;
using SimHub.Plugins;

namespace SimRigVideoRouter.SimHub
{
    [PluginName("SimRig Video Router")]
    [PluginDescription("Control the independent GPU video router and select game/car profiles using SimHub telemetry.")]
    [PluginAuthor("Samviljan")]
    public sealed class RouterPlugin : IPlugin, IDataPlugin, IWPFSettingsV2
    {
        public PluginManager PluginManager { get; set; }
        public string LeftMenuTitle { get { return "Video Router"; } }
        public ImageSource PictureIcon
        {
            get
            {
                var group = new DrawingGroup();
                group.Children.Add(new GeometryDrawing(Brushes.Transparent,new Pen(Brushes.White,1.8),new RectangleGeometry(new Rect(1,3,22,12),2,2)));
                group.Children.Add(new GeometryDrawing(Brushes.White,null,new RectangleGeometry(new Rect(9,17,6,3))));
                var image = new DrawingImage(group); image.Freeze(); return image;
            }
        }
        public RouterSettings Settings { get; private set; }
        private RouterController controller;
        private long nextSample;
        private string lastGame = "";
        private Type dataType, carType;
        private MemberInfo gameProperty, carIdProperty, modelProperty;
        private static MemberInfo Find(Type type, params string[] names)
        {
            foreach (var name in names)
            {
                var p = type.GetProperty(name, BindingFlags.Public | BindingFlags.Instance | BindingFlags.IgnoreCase);
                if (p != null && p.CanRead) return p;
                var f = type.GetField(name, BindingFlags.Public | BindingFlags.Instance | BindingFlags.IgnoreCase);
                if (f != null) return f;
            }
            return null;
        }
        private static string Read(MemberInfo member, object value)
        {
            if (member == null || value == null) return "";
            object result = member is PropertyInfo ? ((PropertyInfo)member).GetValue(value, null) : ((FieldInfo)member).GetValue(value);
            return (Convert.ToString(result, CultureInfo.InvariantCulture) ?? "").Trim();
        }
        public void Init(PluginManager pluginManager)
        {
            Settings = this.ReadCommonSettings<RouterSettings>("GeneralSettings", () => new RouterSettings()) ?? new RouterSettings();
            controller = new RouterController(Settings);
            this.AttachDelegate(name: "Connected", valueProvider: () => controller != null && controller.Connected);
            this.AttachDelegate(name: "OutputsRunning", valueProvider: () => controller != null && controller.Running);
            this.AttachDelegate(name: "ProfileActive", valueProvider: () => controller != null && controller.ProfileActive);
            this.AttachDelegate(name: "DetectedGame", valueProvider: () => controller == null ? "" : controller.Game);
            this.AttachDelegate(name: "DetectedCar", valueProvider: () => controller == null ? "" : controller.Car);
            this.AddAction(actionName: "StartOutputs", actionStart: (a,b) => Queue("START"));
            this.AddAction(actionName: "StopOutputs", actionStart: (a,b) => Queue("STOP"));
            this.AddAction(actionName: "OpenRouter", actionStart: (a,b) => Queue("OPEN"));
            this.AddAction(actionName: "ReloadCarProfile", actionStart: (a,b) => Queue("RELOAD"));
        }
        public void DataUpdate(PluginManager pluginManager, ref GameData data)
        {
            // SimHub's critical data path: sample at 2 Hz; no disk or Windows IPC here.
            var now = Stopwatch.GetTimestamp();
            if (now < Interlocked.Read(ref nextSample)) return;
            Interlocked.Exchange(ref nextSample, now + Stopwatch.Frequency / 2);
            var active = controller;
            if (active == null) return;
            try
            {
                if (!data.GameRunning) { active.SetTelemetry(new GameSnapshot(false,"","","")); return; }
                object boxed = data;
                Type type = boxed.GetType();
                if (type != dataType) { dataType = type; gameProperty = Find(type,"GameName","GameId"); }
                string game = Read(gameProperty, boxed);
                if (!String.IsNullOrWhiteSpace(game)) lastGame = game;
                else game = lastGame;
                object car = data.NewData;
                if (car == null) { active.SetTelemetry(new GameSnapshot(true,game,"","")); return; }
                type = car.GetType();
                if (type != carType)
                {
                    carType = type;
                    carIdProperty = Find(type,"CarId","CarID");
                    modelProperty = Find(type,"CarModel","CarName");
                }
                string model = Read(modelProperty,car), id = Read(carIdProperty,car);
                // SimHub games do not all expose a stable numeric ID. Fall back
                // to the full model string, keeping the game namespace separate.
                if (String.IsNullOrWhiteSpace(id) || id == "-1" || id == "Unknown") id = model;
                active.SetTelemetry(new GameSnapshot(true,game,id,model.Length == 0 ? id : model));
            }
            catch { /* Do not propagate telemetry exceptions into SimHub. */ }
        }
        internal void Queue(string cmd) { var c=controller; if(c!=null)c.Enqueue(cmd); }
        internal void SaveSettings()
        {
            var c=controller;if(c!=null)c.UpdateSettings(Settings);
            this.SaveCommonSettings("GeneralSettings", Settings);
        }
        internal string Status { get { return controller == null ? "Plugin stopped" : controller.State; } }
        internal string Detected { get { return controller == null ? "" : controller.Game + "  /  " + controller.Car; } }
        public System.Windows.Controls.Control GetWPFSettingsControl(PluginManager pluginManager) { return new RouterSettingsPanel(this); }
        public void End(PluginManager pluginManager)
        {
            var c=controller;controller=null;
            if(c!=null)c.Dispose();
            if(Settings!=null)this.SaveCommonSettings("GeneralSettings", Settings);
        }
    }
}
