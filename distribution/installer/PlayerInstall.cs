using System;
using System.IO;
using System.IO.Compression;
using System.Diagnostics;
using System.Collections.Generic;
using System.Security.Cryptography;
using System.Text;
using System.Windows.Forms;

// Built by distribution.package_portable. The only game data in this program is a sidebar delta.
class PlayerInstall {
    const string GameHash = "@GAME@", BaseHash = "@BASE@", SideHash = "@SIDE@";
    const string Title = "养猫助手 v@VERSION@";
    static readonly string[] Files = { @FILES@ };
    static readonly string[] PreviousPantry = { @OLD_PANTRY@ };
    static readonly string[] Previous = { @PREVIOUS@ };
    static readonly string[] Expected = { @EXPECTED@ };
    static readonly string[] Changes = { @CHANGES@ };
    static string Hash(byte[] data) {
        using (var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(data)).Replace("-","").ToLowerInvariant();
    }
    static void Require(bool ok, string why) {
        if (!ok) throw new InvalidOperationException(why);
    }
    static byte[] Sidebar(string path) {
        byte[] swf;
        using (var r = new BinaryReader(File.OpenRead(path))) {
            int count=r.ReadInt32();
            Require(count==20015,"资源包版本不匹配。");
            long size=0, offset=-1;
            int length=0;
            for(int i=0;i<count;i++){
                var name=Encoding.UTF8.GetString(r.ReadBytes(r.ReadUInt16()));
                int n=r.ReadInt32();
                Require(n>=0,"资源目录损坏。");
                if(name=="swfs/house.swf"){offset=size;length=n;}
                size+=n;
            }
            Require(offset>=0 && length>10 && length<32000000 && size+r.BaseStream.Position==r.BaseStream.Length,
                "无法核对家园资源。请先通过 Steam 验证游戏文件。");
            r.BaseStream.Position+=offset;
            swf=r.ReadBytes(length);
        }
        if (swf[0]==67) {
            // CWS is zlib-wrapped DEFLATE after the eight-byte SWF header.
            using(var raw=new MemoryStream())
            using(var input=new MemoryStream(swf,10,swf.Length-14))
            using(var inflater=new DeflateStream(input,CompressionMode.Decompress)){
                swf[0]=70;raw.Write(swf,0,8);
                byte[] buffer=new byte[65536];int n;
                while((n=inflater.Read(buffer,0,buffer.Length))>0){
                    Require(raw.Length+n<=26168129,"家园资源大小不符。");
                    raw.Write(buffer,0,n);
                }
                swf=raw.ToArray();
            }
        }
        Require(Hash(swf)==BaseHash,"家园文件版本不同。请使用 Steam 构建 27561992。");
        using(var result=new MemoryStream()){
            int pos=0;
            foreach(string entry in Changes){
                string[] parts=entry.Split(',');
                int start=int.Parse(parts[0]);
                result.Write(swf,pos,start-pos);
                pos=start+int.Parse(parts[1]);
                byte[] add=Convert.FromBase64String(parts[2]);
                result.Write(add,0,add.Length);
            }
            result.Write(swf,pos,swf.Length-pos);
            byte[] data=result.ToArray();
            Require(Hash(data)==SideHash,"侧栏生成失败。");
            return data;
        }
    }
    static void Closed(){
        Require(Process.GetProcessesByName("Mewgenics").Length==0,"请先保存并完全退出游戏。");
    }
    static void Install(string exe) {
        Closed();
        string game=Path.GetDirectoryName(Path.GetFullPath(exe));
        Require(string.Equals(Path.GetFileName(exe),"Mewgenics.exe",StringComparison.OrdinalIgnoreCase)
            && File.Exists(exe) && Hash(File.ReadAllBytes(exe))==GameHash,"游戏版本不匹配。仅支持 Steam Windows 构建 27561992。");
        Require(File.Exists(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Fonts),"msyh.ttc"))
            || File.Exists(Path.Combine(game,@"mods\RoomCatList\assets\native-ui.ttf")),"请先在 Windows 安装简体中文语言字体（微软雅黑）。");
        var upgrades=new List<int>();
        var previous=new Dictionary<int,string>();
        var pending=new List<int>();
        var files=new List<byte[]>();
        string source=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"files");
        for(int i=0;i<Files.Length;++i) {
            string rel=Files[i],dest=Path.Combine(game,rel);
            string parent=Path.GetDirectoryName(dest);
            while(!String.Equals(parent,game,StringComparison.OrdinalIgnoreCase)) {
                Require(!File.Exists(parent)&&(!Directory.Exists(parent)||(File.GetAttributes(parent)&FileAttributes.ReparsePoint)==0),
                        "目标子目录存在冲突或重定向。\n"+parent);
                parent=Path.GetDirectoryName(parent);
            }
            byte[] data=rel.EndsWith(".swf")?Sidebar(Path.Combine(game,"resources.gpak")):File.ReadAllBytes(Path.Combine(source,rel));
            Require(Hash(data)==Expected[i],"安装包不完整，请重新解压。\n"+rel);
            files.Add(data);
            Require(!Directory.Exists(dest),"目标文件与目录冲突。\n"+rel);
            if(File.Exists(dest)){
                string old=Hash(File.ReadAllBytes(dest));
                if(old==Expected[i])continue;
                if((rel==@"mods\MewKitPantry\MewKitPantry.dll"&&Array.IndexOf(PreviousPantry,old)>=0)||
                   (rel==@"mods\RoomCatList\RoomCatList.dll"&&Array.IndexOf(Previous,old)>=0)){
                    upgrades.Add(i);previous[i]=old;continue;
                }
                // Keep the player's existing, verified stock two-mod load order.
                if(rel=="chainloader.ini"&&old=="4a189ddb7a94adca19fc3010509dd4b91f3005c9e034b2604af6b908c2e66266")continue;
                Require(false,"已有不同版本的文件，未覆盖。请备份并移走冲突文件后再安装。\n"+dest);
            }
            pending.Add(i);
        }
        Closed();
        var created=new List<string>();
        var backups=new List<KeyValuePair<string,string>>();
        try {
            foreach(int i in pending){
                string file=Path.Combine(game,Files[i]);
                Directory.CreateDirectory(Path.GetDirectoryName(file));
                using(var output=new FileStream(file,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                    created.Add(file);
                    output.Write(files[i],0,files[i].Length);
                }
                Require(Hash(File.ReadAllBytes(file))==Expected[i],"写入校验失败。\n"+file);
            }
            foreach(int upgrade in upgrades){
                Closed();
                string dll=Path.Combine(game,Files[upgrade]);
                string staged=dll+"."+Guid.NewGuid().ToString("N")+".tmp";
                string bak=dll+".before-020-"+Guid.NewGuid().ToString("N")+".bak";
                try{
                    using(var writer=new FileStream(staged,FileMode.CreateNew,FileAccess.Write,FileShare.None))
                        writer.Write(files[upgrade],0,files[upgrade].Length);
                    Require(Hash(File.ReadAllBytes(staged))==Expected[upgrade]&&Hash(File.ReadAllBytes(dll))==previous[upgrade],"插件文件已变化，请关闭游戏后再试。");
                    File.Replace(staged,dll,bak);
                    backups.Add(new KeyValuePair<string,string>(dll,bak));
                    Require(Hash(File.ReadAllBytes(dll))==Expected[upgrade],"升级校验失败。");
                }finally{if(File.Exists(staged))File.Delete(staged);}
            }
        }catch{
            bool restored=true;
            backups.Reverse();
            foreach(var pair in backups){
                try {File.Replace(pair.Value,pair.Key,null);}
                catch(IOException){restored=false;}
                catch(UnauthorizedAccessException){restored=false;}
            }
            created.Reverse();
            foreach(string file in created)try{File.Delete(file);}catch(IOException){}catch(UnauthorizedAccessException){}
            if(!restored)throw new IOException("升级未完成，请保留插件目录下的 .bak 备份并核对两份插件。");
            throw;
        }
    }
    [STAThread]
    static int Main(string[] args) {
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
            }else path=args[0];
            Install(path);
            if(gui)MessageBox.Show("已安装并校验。请从 Steam 正常启动游戏，进家园查看“一键布置”和“选猫出征”。\n\n点击“分房 / 锁猫”即可手动分房或打开设置。",Title);
            return 0;
        }catch(Exception error){
            if(gui)MessageBox.Show(error.Message,Title+" · 安装未完成",MessageBoxButtons.OK,MessageBoxIcon.Warning);
            else Console.Error.WriteLine(error.Message);
            return 1;
        }
    }
}
