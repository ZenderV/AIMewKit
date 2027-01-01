using System;
using System.IO;
using System.Collections.Generic;
using System.Diagnostics;
using System.Security.Cryptography;
using System.Windows.Forms;

// This program also runs on its own, after a Steam update or without the installer.
class PlayerUninstall {
    const string Title="卸载养猫助手";
    const string MainDll=@"mods\RoomCatList\RoomCatList.dll";
    const string Pantry=@"mods\MewKitPantry\MewKitPantry.dll";
    static readonly string[] Files={ @FILES@ };
    static readonly string[] Expected={ @EXPECTED@ };
    static readonly string[] PreviousPantry={ @OLD_PANTRY@ };
    static readonly string[] Previous={ @PREVIOUS@ };
    static readonly StringComparer IgnoreCase=StringComparer.OrdinalIgnoreCase;
    static void Require(bool ok,string why){
        if(!ok)throw new InvalidOperationException(why);
    }
    static void Closed(){
        Require(Process.GetProcessesByName("Mewgenics").Length==0,"请先保存并完全退出游戏。");
    }
    static string Hash(string path){
        using(var sha=SHA256.Create())
        using(var file=File.OpenRead(path))
            return BitConverter.ToString(sha.ComputeHash(file)).Replace("-","").ToLowerInvariant();
    }
    static bool Redirect(string path){
        return (File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0;
    }
    static string Target(string game,string relative){
        string full=Path.GetFullPath(Path.Combine(game,relative));
        Require(full.StartsWith(game+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase),
            "插件路径无效。");
        for(string p=full;!IgnoreCase.Equals(p,game);p=Path.GetDirectoryName(p)){
            if(File.Exists(p)||Directory.Exists(p))
                Require(!Redirect(p),"文件或目录已重定向，未执行卸载。\n"+p);
        }
        return full;
    }
    static bool Shared(string game,Dictionary<string,string> selected){
        if(!selected.ContainsKey("version.dll")||!selected.ContainsKey("chainloader.ini"))return true;
        var mods=Path.Combine(game,"mods");
        var dirs=new Stack<string>();dirs.Push(mods);
        while(dirs.Count>0){
            string dir=dirs.Pop();
            foreach(var entry in Directory.GetFileSystemEntries(dir)){
                if(Redirect(entry))return true;
                if(Directory.Exists(entry)){
                    if(dir==mods&&!IgnoreCase.Equals(Path.GetFileName(entry),"RoomCatList")
                        &&!IgnoreCase.Equals(Path.GetFileName(entry),"MewKitPantry"))return true;
                    dirs.Push(entry);
                }else if(entry.EndsWith(".dll",StringComparison.OrdinalIgnoreCase)
                    &&!selected.ContainsKey(entry.Substring(game.Length+1)))return true;
            }
        }
        return false;
    }
    static string Uninstall(string exe,bool gui){
        Closed();
        exe=Path.GetFullPath(exe);
        string game=Path.GetDirectoryName(exe);
        Require(IgnoreCase.Equals(Path.GetFileName(exe),"Mewgenics.exe")&&File.Exists(exe)
            &&File.Exists(Path.Combine(game,"resources.gpak")),"请选择游戏安装目录里的 Mewgenics.exe。");
        var selected=new Dictionary<string,string>(IgnoreCase);
        var kept=new List<string>();
        string main=Target(game,MainDll);
        if(!File.Exists(main)){
            foreach(string rel in Files)
                if(File.Exists(Target(game,rel)))
                    return "未检测到养猫助手主插件，但仍有配套文件。未移除任何文件。请按手动安装指南核对补粮插件和加载器，保留其他 Mod 共用的文件。";
            return "未检测到养猫助手主插件，无需卸载。";
        }
        for(int i=0;i<Files.Length;i++){
            string rel=Files[i],path=Target(game,rel);
            if(!File.Exists(path))continue;
            string hash=Hash(path);
            bool known=hash==Expected[i]||(rel==Pantry&&Array.IndexOf(PreviousPantry,hash)>=0)||(rel==MainDll&&Array.IndexOf(Previous,hash)>=0);
            if(rel==MainDll)Require(known,"主插件与已知玩家版不符，未改动任何文件。");
            if(known)selected.Add(rel,hash);
            else kept.Add(rel);
        }
        bool shared=Shared(game,selected);
        if(shared){
            selected.Remove("version.dll");
            selected.Remove("chainloader.ini");
        }
        string extra=shared?"\n保留可能共用的加载器及其配置。":"\n同时移除本包配套的独立加载器。";
        if(kept.Count>0)extra+="\n以下文件与安装包不一致，已排除在卸载范围外。\n"+String.Join("\n",kept);
        string summary="保留游戏存档、锁猫名单、设置、日志和旧版备份。"+extra;
        string question="从以下目录卸载养猫助手"+(selected.ContainsKey(Pantry)?"和补粮插件":"")+"？\n"+game+"\n\n"+summary;
        if(gui&&MessageBox.Show(question,Title,MessageBoxButtons.YesNo,MessageBoxIcon.Question,
                MessageBoxDefaultButton.Button2)!=DialogResult.Yes)return null;
        Closed();
        Require(shared||!Shared(game,selected),"检测到其他插件刚刚加入，请重新运行卸载程序。");
        string stage=Path.Combine(game,".MewKit-remove-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(stage);
        var moved=new List<KeyValuePair<string,string>>();
        try{
            foreach(string rel in Files){
                if(!selected.ContainsKey(rel))continue;
                string path=Target(game,rel);
                Require(Hash(path)==selected[rel],"文件在卸载期间发生变化。\n"+rel);
                string temp=Path.Combine(stage,moved.Count+".disabled");
                File.Move(path,temp);
                moved.Add(new KeyValuePair<string,string>(path,temp));
            }
        }catch(Exception error){
            moved.Reverse();
            bool restored=true;
            foreach(var f in moved){
                try{File.Move(f.Value,f.Key);}catch(Exception){restored=false;}
            }
            if(!restored)throw new IOException("部分文件未能恢复，请保留临时目录。\n"+stage+"\n"+error.Message);
            Directory.Delete(stage,false);
            throw;
        }
        try{
            foreach(var f in moved)File.Delete(f.Value);
            Directory.Delete(stage,false);
        }catch(Exception){summary+="\n部分已停用文件仍在临时目录中。\n"+stage;}
        return "养猫助手已卸载。\n"+summary;
    }
    [STAThread]
    static int Main(string[] args){
        bool gui=args.Length==0;
        try{
            string path;
            if(gui){
                Application.EnableVisualStyles();
                using(var dialog=new OpenFileDialog()){
                    dialog.Title=Title+"  请选择 Steam 游戏目录中的 Mewgenics.exe";
                    dialog.Filter="Mewgenics.exe|Mewgenics.exe";
                    if(dialog.ShowDialog()!=DialogResult.OK)return 0;
                    path=dialog.FileName;
                }
            }else{
                Require(args.Length==2&&args[0]=="--uninstall","请双击运行卸载程序。");
                path=args[1];
            }
            var status=Uninstall(path,gui);
            if(gui&&status!=null)MessageBox.Show(status,Title);
            return 0;
        }catch(Exception error){
            if(gui)MessageBox.Show(error.Message,Title+" · 未完成",MessageBoxButtons.OK,MessageBoxIcon.Warning);
            else Console.Error.WriteLine(error.Message);
            return 1;
        }
    }
}
