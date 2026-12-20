// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Threading;
using Microsoft.Win32;

namespace SimRigVideoRouter.SimHub
{
    internal sealed class RouterSettingsPanel : UserControl
    {
        private readonly RouterPlugin plugin;
        private readonly TextBlock status, detected;
        private readonly TextBox path;
        private readonly DispatcherTimer timer;
        internal RouterSettingsPanel(RouterPlugin plugin)
        {
            this.plugin=plugin;
            var root=new StackPanel { Margin=new Thickness(22), MaxWidth=760 };
            root.Children.Add(new TextBlock {Text="SimRig Video Router",FontSize=24,Margin=new Thickness(0,0,0,12)});
            status=new TextBlock {Text=plugin.Status,FontSize=17,TextWrapping=TextWrapping.Wrap,Margin=new Thickness(0,0,0,6)};
            detected=new TextBlock {Text=plugin.Detected,TextWrapping=TextWrapping.Wrap,Margin=new Thickness(0,0,0,18)};
            root.Children.Add(status);root.Children.Add(detected);
            root.Children.Add(new TextBlock {Text="Router executable (v1.1.0 or later)",Margin=new Thickness(0,0,0,5)});
            var input=new DockPanel {LastChildFill=true,Margin=new Thickness(0,0,0,18)};
            var browse=new Button {Content="Browse...",Padding=new Thickness(14,6,14,6),Margin=new Thickness(8,0,0,0)};
            DockPanel.SetDock(browse,Dock.Right);input.Children.Add(browse);
            path=new TextBox {Text=plugin.Settings.RouterPath??"",IsReadOnly=true,VerticalContentAlignment=VerticalAlignment.Center};
            input.Children.Add(path);root.Children.Add(input);
            browse.Click+=(sender,args)=>{
                var dlg=new OpenFileDialog {Filter="Video Router|SimRigVideoRouter.exe",CheckFileExists=true,Multiselect=false};
                if(dlg.ShowDialog()==true){path.Text=dlg.FileName;plugin.Settings.RouterPath=dlg.FileName;plugin.SaveSettings();}
            };
            var autoStart=new CheckBox {Content="Auto-launch and start outputs when a saved car profile matches",IsChecked=plugin.Settings.AutoStart,Margin=new Thickness(0,0,0,10)};
            var autoStop=new CheckBox {Content="Stop outputs when SimHub reports that the game has stopped",IsChecked=plugin.Settings.AutoStop,Margin=new Thickness(0,0,0,16)};
            autoStart.Checked+=(s,e)=>{plugin.Settings.AutoStart=true;plugin.SaveSettings();};
            autoStart.Unchecked+=(s,e)=>{plugin.Settings.AutoStart=false;plugin.SaveSettings();};
            autoStop.Checked+=(s,e)=>{plugin.Settings.AutoStop=true;plugin.SaveSettings();};
            autoStop.Unchecked+=(s,e)=>{plugin.Settings.AutoStop=false;plugin.SaveSettings();};
            root.Children.Add(autoStart);root.Children.Add(autoStop);
            var buttons=new WrapPanel();
            AddButton(buttons,"Open Router","OPEN");
            AddButton(buttons,"Start outputs","START");
            AddButton(buttons,"Stop outputs","STOP");
            AddButton(buttons,"Reload car profile","RELOAD");
            root.Children.Add(buttons);
            root.Children.Add(new TextBlock {Text="Configure displays, four-point capture, filters, and Save for this car in the Router window. Enable SimHub link there if the Router is already open. Automatic start requires an active matched profile.",TextWrapping=TextWrapping.Wrap,Margin=new Thickness(0,14,0,0)});
            Content=new ScrollViewer {Content=root,VerticalScrollBarVisibility=ScrollBarVisibility.Auto};
            timer=new DispatcherTimer {Interval=TimeSpan.FromSeconds(1)};
            timer.Tick+=(s,e)=>{status.Text=plugin.Status;detected.Text=plugin.Detected;};
            Loaded+=(s,e)=>timer.Start();Unloaded+=(s,e)=>timer.Stop();
        }
        private void AddButton(Panel panel,string title,string action)
        {
            var button=new Button {Content=title,Padding=new Thickness(14,8,14,8),Margin=new Thickness(0,0,8,8)};
            button.Click+=(s,e)=>plugin.Queue(action);panel.Children.Add(button);
        }
    }
}
