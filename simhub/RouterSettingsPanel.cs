// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
using System;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Threading;
using System.Windows.Interop;
using System.Globalization;
using Microsoft.Win32;
using Forms=System.Windows.Forms;

namespace SimRigVideoRouter.SimHub
{
    internal sealed class RouterSettingsPanel:UserControl
    {
        private readonly RouterPlugin plugin;
        private readonly TextBlock status,detected,carStatus,folder;
        private readonly ComboBox source,fps;
        private readonly CheckBox delay,autoCar;
        private readonly Button start,stop,refresh,saveCar,open,saveAs,saveDefault,chooseFolder,reload;
        private readonly OutputPanel[] outputs;
        private readonly DispatcherTimer timer;
        private bool updating;
        private DateTime holdUntil=DateTime.MinValue;
        private string monitorsKey=null,carKey="";
        internal RouterSettingsPanel(RouterPlugin plugin)
        {
            this.plugin=plugin;
            var root=new StackPanel{Margin=new Thickness(22),MaxWidth=980};
            root.Children.Add(new TextBlock{Text="SimRig Video Router · 1.2.1 Preview",FontSize=24,Margin=new Thickness(0,0,0,10)});
            status=Text(plugin.Status);status.FontSize=16;root.Children.Add(status);
            var actions=new WrapPanel();
            start=Button(actions,"Start outputs",()=>Send("START"));stop=Button(actions,"Stop outputs",()=>Send("STOP"));
            root.Children.Add(actions);
            var autoStart=new CheckBox{Content="Automatically start outputs when a saved car profile matches",IsChecked=plugin.Settings.AutoStart,Margin=new Thickness(0,5,0,5)};
            var autoStop=new CheckBox{Content="Stop outputs when SimHub reports that the game has stopped",IsChecked=plugin.Settings.AutoStop,Margin=new Thickness(0,0,0,10)};
            autoStart.Checked+=(s,e)=>{plugin.Settings.AutoStart=true;plugin.SaveSettings();};autoStart.Unchecked+=(s,e)=>{plugin.Settings.AutoStart=false;plugin.SaveSettings();};
            autoStop.Checked+=(s,e)=>{plugin.Settings.AutoStop=true;plugin.SaveSettings();};autoStop.Unchecked+=(s,e)=>{plugin.Settings.AutoStop=false;plugin.SaveSettings();};
            root.Children.Add(autoStart);root.Children.Add(autoStop);
            var capture=Section(root,"Capture source");
            source=Combo(capture,"Game display");source.SelectionChanged+=(s,e)=>{var d=source.SelectedItem as DisplayItem;if(!updating&&d!=null)Send("SOURCE\t"+d.Device);};
            fps=Combo(capture,"Maximum output FPS","30","60","120");fps.SelectionChanged+=(s,e)=>{if(!updating&&fps.SelectedIndex>=0)Send("FPS\t"+fps.SelectedIndex);};
            delay=new CheckBox{Content="3-second delay before selecting points",Margin=new Thickness(0,6,0,6)};
            delay.Checked+=(s,e)=>{if(!updating)Send("DELAY\t1");};delay.Unchecked+=(s,e)=>{if(!updating)Send("DELAY\t0");};capture.Children.Add(delay);
            var displayActions=new WrapPanel();refresh=Button(displayActions,"Refresh displays",()=>Send("REFRESH"));capture.Children.Add(displayActions);
            outputs=new[]{new OutputPanel(this,root,0,"Output 1 – Virtual mirror"),new OutputPanel(this,root,1,"Output 2 – Rear camera")};
            var profile=Section(root,"Car profiles");
            detected=Text("Waiting for car data");profile.Children.Add(detected);carStatus=Text("");profile.Children.Add(carStatus);
            autoCar=new CheckBox{Content="Automatically select the detected car's profile",Margin=new Thickness(0,6,0,6)};
            autoCar.Checked+=(s,e)=>{if(!updating)Send("AUTO\t1");};autoCar.Unchecked+=(s,e)=>{if(!updating)Send("AUTO\t0");};profile.Children.Add(autoCar);
            var profileActions=new WrapPanel();
            saveCar=Button(profileActions,"Save for this car",()=>{
                var s=plugin.Current;if(s==null||String.IsNullOrEmpty(s.CarKey))return;
                if(MessageBox.Show("Save both outputs' applied crop and image settings for "+s.Car+"? Existing car settings will be replaced.","Save car profile",MessageBoxButton.YesNo,MessageBoxImage.Question)==MessageBoxResult.Yes)
                    Send("SAVE_CAR\t"+s.CarKey);
            });
            reload=Button(profileActions,"Reload car profile",()=>Send("RELOAD"));profile.Children.Add(profileActions);
            var profiles=Section(root,"Profile folder");
            folder=Text("");profiles.Children.Add(folder);
            var files=new WrapPanel();
            chooseFolder=Button(files,"Choose folder...",BrowseFolder);
            open=Button(files,"Open profile...",()=>BrowseProfile(false));
            saveAs=Button(files,"Save profile as...",()=>BrowseProfile(true));
            saveDefault=Button(files,"Save default",()=>Send("SAVE_DEFAULT"));profiles.Children.Add(files);
            Content=new ScrollViewer{Content=root,VerticalScrollBarVisibility=ScrollBarVisibility.Auto,HorizontalScrollBarVisibility=ScrollBarVisibility.Disabled};
            timer=new DispatcherTimer{Interval=TimeSpan.FromMilliseconds(400)};timer.Tick+=(s,e)=>Update();
            Loaded+=(s,e)=>{Update();timer.Start();};Unloaded+=(s,e)=>timer.Stop();
            Update();
        }
        private void BrowseFolder()
        {
            var s=plugin.Current;if(s==null)return;
            using(var dialog=new Forms.FolderBrowserDialog{Description="Choose the folder for default and car profiles",SelectedPath=s.Folder,ShowNewFolderButton=true})
            {
                if(dialog.ShowDialog()!=Forms.DialogResult.OK)return;
                var result=MessageBox.Show("Copy existing INI profiles to the selected folder without overwriting existing files?\nYes: copy profiles. No: use folder as it is. Existing default settings in the selected folder will be loaded.","Profile folder",MessageBoxButton.YesNoCancel,MessageBoxImage.Question);
                if(result!=MessageBoxResult.Cancel)Send("FOLDER\t"+(result==MessageBoxResult.Yes?"1":"0")+"\t"+dialog.SelectedPath);
            }
        }
        private void BrowseProfile(bool save)
        {
            var s=plugin.Current;if(s==null)return;
            FileDialog dialog=save?(FileDialog)new SaveFileDialog{OverwritePrompt=true}:new OpenFileDialog{CheckFileExists=true};
            dialog.Filter="SimRig profile (*.ini)|*.ini";dialog.DefaultExt=".ini";dialog.AddExtension=true;
            if(Directory.Exists(s.Folder))dialog.InitialDirectory=s.Folder;
            if(dialog.ShowDialog()==true)Send((save?"SAVE_AS":"OPEN")+"\t"+dialog.FileName);
        }
        private void Send(string command){holdUntil=DateTime.UtcNow.AddMilliseconds(850);plugin.Queue(command);}
        private void SelectPoints(int output)
        {
            var host=PresentationSource.FromVisual(this) as HwndSource;
            IntPtr hwnd=host==null?IntPtr.Zero:host.Handle;
            ulong handle=IntPtr.Size==4?unchecked((uint)hwnd.ToInt32()):unchecked((ulong)hwnd.ToInt64());
            Send("SELECT\t"+output+"\t"+handle.ToString(CultureInfo.InvariantCulture));
        }
        private void Update()
        {
            var s=plugin.Current;updating=true;
            try
            {
                status.Text=plugin.Status;
                bool ready=s!=null;bool editable=ready&&!s.Running&&!s.Busy;bool imageEditable=ready&&!s.Busy;
                start.IsEnabled=editable;stop.IsEnabled=ready&&(s.Running||s.Busy);
                source.IsEnabled=fps.IsEnabled=delay.IsEnabled=refresh.IsEnabled=editable;
                chooseFolder.IsEnabled=open.IsEnabled=saveAs.IsEnabled=saveDefault.IsEnabled=editable;
                saveCar.IsEnabled=editable&&!String.IsNullOrEmpty(s.CarKey);
                autoCar.IsEnabled=imageEditable;reload.IsEnabled=imageEditable;
                foreach(var o in outputs)o.Enable(editable,imageEditable,ready&&s.Busy,plugin.Status);
                if(!ready)return;
                detected.Text=s.Car;carStatus.Text=s.CarStatus;folder.Text=s.Folder;
                if(DateTime.UtcNow<holdUntil)return;
                string newKey=String.Join("|",s.Displays.Select(d=>d.Device+"="+d.Name));
                if(monitorsKey!=newKey)
                {
                    monitorsKey=newKey;source.ItemsSource=s.Displays;
                    foreach(var o in outputs)o.SetDisplays(s);
                }
                source.SelectedIndex=s.Source;
                fps.SelectedIndex=s.Fps==30?0:s.Fps==120?2:1;
                delay.IsChecked=s.Delay;autoCar.IsChecked=s.Auto;
                bool carChanged=carKey!=s.CarKey;carKey=s.CarKey;
                for(int i=0;i<2;++i)outputs[i].Update(s.Outputs[i],carChanged);
            }
            finally{updating=false;}
        }
        private static TextBlock Text(string text){return new TextBlock{Text=text,TextWrapping=TextWrapping.Wrap,Margin=new Thickness(0,2,0,5)};}
        private static StackPanel Section(Panel parent,string title)
        {
            var p=new StackPanel{Margin=new Thickness(0,8,0,10)};
            var group=new GroupBox{Header=title,Content=p,Margin=new Thickness(0,6,0,6),Padding=new Thickness(12,6,12,8)};
            parent.Children.Add(group);return p;
        }
        private static ComboBox Combo(Panel parent,string label,params string[] items)
        {
            parent.Children.Add(Text(label));
            var combo=new ComboBox{Margin=new Thickness(0,0,0,8),MinHeight=26};
            foreach(var x in items)combo.Items.Add(x);parent.Children.Add(combo);return combo;
        }
        private static Button Button(Panel parent,string title,Action action)
        {var b=new Button{Content=title,Padding=new Thickness(12,6,12,6),Margin=new Thickness(0,3,7,3)};b.Click+=(s,e)=>action();parent.Children.Add(b);return b;}
        private sealed class OutputPanel
        {
            private readonly RouterSettingsPanel owner;
            private readonly int index;
            private readonly ComboBox display,filter,aspect;
            private readonly CheckBox flip;
            private readonly Button select,showEditor,cancelSelection,apply,reset;
            private readonly Slider[] sliders=new Slider[4];
            private readonly TextBlock[] values=new TextBlock[4];
            private readonly TextBlock region,help,selectionStatus;
            private bool dirty;
            private DateTime applyUntil=DateTime.MinValue;
            internal OutputPanel(RouterSettingsPanel owner,Panel root,int index,string title)
            {
                this.owner=owner;this.index=index;
                var section=Section(root,title);display=Combo(section,"Destination display");
                display.SelectionChanged+=(s,e)=>{var d=display.SelectedItem as DisplayItem;if(!owner.updating&&d!=null)owner.Send("DEST\t"+index+"\t"+d.Device);};
                flip=new CheckBox{Content="Flip image horizontally",Margin=new Thickness(0,3,0,3)};
                flip.Checked+=(s,e)=>{if(!owner.updating)owner.Send("FLIP\t"+index+"\t1");};flip.Unchecked+=(s,e)=>{if(!owner.updating)owner.Send("FLIP\t"+index+"\t0");};section.Children.Add(flip);
                region=Text("");section.Children.Add(region);
                var buttons=new WrapPanel();select=Button(buttons,"Select 4 points",()=>{selectionStatus.Text="Requesting frozen preview...";selectionStatus.Visibility=Visibility.Visible;owner.SelectPoints(index);});
                showEditor=Button(buttons,"Show point editor",()=>owner.Send("SHOW_EDITOR"));
                cancelSelection=Button(buttons,"Cancel selection",()=>owner.Send("STOP"));section.Children.Add(buttons);
                selectionStatus=Text("");selectionStatus.Visibility=Visibility.Collapsed;section.Children.Add(selectionStatus);
                var p=new StackPanel{Margin=new Thickness(0,8,0,8)};
                var expander=new Expander{Header="Image settings",IsExpanded=false,Content=p,Margin=new Thickness(0,6,0,0)};section.Children.Add(expander);
                filter=Combo(p,"Scaling method","Bilinear — smooth, very low GPU load","Bicubic — sharper, medium GPU load","Lanczos3 — detail, higher GPU load");
                help=Text("");p.Children.Add(help);
                filter.SelectionChanged+=(s,e)=>{UpdateHelp();Changed();};
                aspect=Combo(p,"Aspect ratio","Stretch — fill entire display","Fit — keep aspect ratio (black bars)","Fill — keep aspect ratio (center crop)");
                aspect.SelectionChanged+=(s,e)=>Changed();
                string[] labs={"Brightness","Contrast","Gamma","Sharpness"};int[] lo={50,50,50,0},hi={150,150,200,100};
                for(int i=0;i<4;i++)
                {
                    int n=i;var line=new DockPanel{Margin=new Thickness(0,3,0,3)};
                    var lab=Text(labs[i]);lab.Width=105;DockPanel.SetDock(lab,Dock.Left);line.Children.Add(lab);
                    values[i]=Text("");values[i].Width=50;DockPanel.SetDock(values[i],Dock.Right);line.Children.Add(values[i]);
                    sliders[i]=new Slider{Minimum=lo[i],Maximum=hi[i],TickFrequency=1,IsSnapToTickEnabled=true,IsMoveToPointEnabled=true};
                    sliders[i].ValueChanged+=(s,e)=>{Value(n);Changed();};line.Children.Add(sliders[i]);p.Children.Add(line);
                }
                var actions=new WrapPanel();
                apply=Button(actions,"Apply image settings",Apply);
                reset=Button(actions,"Reset defaults",()=>{filter.SelectedIndex=0;aspect.SelectedIndex=0;sliders[0].Value=100;sliders[1].Value=100;sliders[2].Value=100;sliders[3].Value=0;Apply();});
                p.Children.Add(actions);
                p.Children.Add(Text("Apply changes while outputs run. Sharpening increases GPU work."));
            }
            private void UpdateHelp()
            {
                if(help==null)return;
                help.Text=filter.SelectedIndex==1?"16 samples per pixel. Sharper edges than bilinear.":filter.SelectedIndex==2?"36 samples per pixel. Best detail in many cases, highest GPU cost.":"One filtered sample per pixel. Recommended for minimal GPU load.";
            }
            private void Changed(){if(!owner.updating)dirty=true;}
            private void Value(int i){if(values[i]!=null&&sliders[i]!=null)values[i].Text=i==2?(sliders[i].Value/100d).ToString("0.00"):((int)sliders[i].Value)+"%";}
            private void Apply()
            {
                if(filter.SelectedIndex<0||aspect.SelectedIndex<0)return;
                owner.Send("IMAGE\t"+index+"\t"+filter.SelectedIndex+"\t"+aspect.SelectedIndex+"\t"+String.Join("\t",sliders.Select(x=>((int)x.Value).ToString())));
                dirty=false;applyUntil=DateTime.UtcNow.AddMilliseconds(1200);
            }
            internal void SetDisplays(EngineState s)
            {display.ItemsSource=new[]{new DisplayItem("","Disabled")}.Concat(s.Displays).ToList();}
            internal void Enable(bool routing,bool image,bool busy,string message)
            {
                display.IsEnabled=flip.IsEnabled=select.IsEnabled=routing;
                showEditor.Visibility=cancelSelection.Visibility=busy?Visibility.Visible:Visibility.Collapsed;
                showEditor.IsEnabled=message!=null&&message.StartsWith("Point selection: editor open",StringComparison.Ordinal);
                cancelSelection.IsEnabled=busy;
                bool notice=!String.IsNullOrEmpty(message)&&(message.StartsWith("Point selection",StringComparison.Ordinal)||message.StartsWith("Four points saved",StringComparison.Ordinal));
                selectionStatus.Text=notice?message:"";selectionStatus.Visibility=notice?Visibility.Visible:Visibility.Collapsed;
                filter.IsEnabled=aspect.IsEnabled=apply.IsEnabled=reset.IsEnabled=image;
                foreach(var slider in sliders)slider.IsEnabled=image;
            }
            internal void Update(OutputState s,bool carChanged)
            {
                display.SelectedIndex=s.Display+1;flip.IsChecked=s.Flip;region.Text=s.Region;
                if(carChanged)dirty=false;
                if(dirty||DateTime.UtcNow<applyUntil)return;
                filter.SelectedIndex=s.Filter;aspect.SelectedIndex=s.Aspect;
                int[] v={s.Brightness,s.Contrast,s.Gamma,s.Sharpness};for(int i=0;i<4;i++){sliders[i].Value=v[i];Value(i);}UpdateHelp();
            }
        }
    }
}
