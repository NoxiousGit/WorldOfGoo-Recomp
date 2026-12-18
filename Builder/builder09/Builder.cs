using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Text;
using System.Windows.Forms;
using System.Threading.Tasks;
using System.Collections.Generic;

sealed class Builder : Form {
    static readonly string BaseDir=AppDomain.CurrentDomain.BaseDirectory;
    static readonly string Root=Path.GetFullPath(Path.Combine(BaseDir,".."));
    static readonly string Script=Path.Combine(BaseDir,"produce.py");
    readonly Color accent=Color.FromArgb(207,237,113), ink=Color.FromArgb(22,34,31), dim=Color.FromArgb(173,191,184);
    readonly TextBox ipa=new TextBox(), folder=new TextBox(), journal=new TextBox();
    readonly Button choose=new Button(), dest=new Button(), check=new Button(), run=new Button(), copy=new Button();
    readonly Label input=new Label(), output=new Label(), safety=new Label(), status=new Label();
    readonly CheckBox apk=new CheckBox(),pack=new CheckBox();
    readonly ComboBox lang=new ComboBox();
    bool busy;
    bool FR {get{return lang.SelectedIndex==1;}}
    string T(string e,string f){return FR?f:e;}
    void Place(Control c,int x,int y,int w,int h) {
        c.Bounds=new Rectangle(x,y,w,h);
        c.ForeColor=ForeColor; c.BackColor=BackColor;
        Button b=c as Button;
        if(b!=null){b.FlatStyle=FlatStyle.Flat;b.FlatAppearance.BorderColor=Color.FromArgb(76,96,85);b.Cursor=Cursors.Hand;}
        TextBox t=c as TextBox;
        if(t!=null){t.BorderStyle=BorderStyle.FixedSingle;t.BackColor=Color.FromArgb(18,28,26);}
        Controls.Add(c);
    }
    Builder() {
        Text="World of Goo  /  Private Builder";StartPosition=FormStartPosition.CenterScreen;
        AutoScaleDimensions=new SizeF(96,96);AutoScaleMode=AutoScaleMode.Dpi;
        ClientSize=new Size(746,588);FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
        Font=new Font("Segoe UI",10);BackColor=Color.FromArgb(31,46,41);ForeColor=Color.FromArgb(241,246,237);
        var head=new Label{Text="World of Goo",Font=new Font("Segoe UI Semibold",23)};
        Place(head,29,17,372,50);
        var sub=new Label{Text="RECOMP    /    1.0     •     ARM64     /     LOCAL",Font=new Font("Segoe UI Semibold",9)};
        Place(sub,34,68,470,23);sub.ForeColor=accent;
        lang.Items.AddRange(new object[]{"English","Français"});lang.DropDownStyle=ComboBoxStyle.DropDownList;
        Place(lang,577,32,136,30);lang.BackColor=ink;
        Place(input,33,103,680,24);Place(ipa,34,130,533,30);Place(choose,577,126,136,33);
        Place(output,33,170,680,24);Place(folder,34,197,533,30);Place(dest,577,193,136,33);
        Place(apk,34,239,257,32);Place(pack,307,239,395,32);apk.Checked=pack.Checked=true;
        Place(safety,33,280,675,50);safety.ForeColor=dim;
        Place(check,34,337,205,43);Place(run,251,337,462,43);
        run.BackColor=accent;run.ForeColor=ink;run.Font=new Font("Segoe UI Semibold",11);
        Place(status,33,402,490,26);Place(copy,550,394,163,32);
        journal.Multiline=true;journal.ReadOnly=true;journal.ScrollBars=ScrollBars.Both;journal.WordWrap=false;
        Place(journal,34,438,679,123);journal.Font=new Font("Consolas",9);
        folder.Text=Path.Combine(Root,"BuilderOutput","1.0");
        lang.SelectedIndexChanged+=(s,e)=>Localize();lang.SelectedIndex=0;
        choose.Click+=(s,e)=>{using(var d=new OpenFileDialog{Filter="iOS (*.ipa)|*.ipa",CheckFileExists=true,InitialDirectory=Root})if(d.ShowDialog()==DialogResult.OK)ipa.Text=d.FileName;};
        dest.Click+=(s,e)=>{using(var d=new FolderBrowserDialog{SelectedPath=Root})if(d.ShowDialog()==DialogResult.OK)folder.Text=d.SelectedPath;};
        copy.Click+=(s,e)=>{try{if(journal.TextLength>0)Clipboard.SetText(journal.Text);}catch(Exception err){status.Text=err.Message;}};
        check.Click+=(s,e)=>Start(true);run.Click+=(s,e)=>Start(false);
        FormClosing+=(s,e)=>{if(busy){status.Text=T("Wait for the build to finish.","Attendre la fin de la génération.");e.Cancel=true;}};
    }
    void Localize(){
        input.Text=T("Local IPA   /   1.6   •   build 105","IPA locale   /   1.6   •   build 105");
        output.Text=T("Destination","Dossier de sortie");choose.Text=dest.Text=T("Browse…","Parcourir…");
        apk.Text=T("Signed Android APK","APK Android signé");pack.Text=T("Separate HD pack   /   World of Goo HD IA","Pack HD séparé   /   World of Goo HD IA");
        safety.Text=T("Checking or building an APK may download 1.1 GB of tools. Your IPA stays local. Keep your key in BuilderData. A different key cannot update an existing app.","Contrôle ou création de l’APK avec téléchargement possible de 1,1 Go d’outils. IPA locale. Gardez la clé de BuilderData. Une autre clé empêche la mise à jour.");
        check.Text=T("Check requirements","Vérifier les prérequis");run.Text=T("Build locally","Générer en local");
        status.Text=T("Build log","Journal de génération");copy.Text=T("Copy log","Copier le journal");
    }
    static string Quote(string file){
        if(file.IndexOf('"')>=0)throw new ArgumentException("Path");
        string s=Path.GetFullPath(file);return "\""+s+(s.EndsWith("\\")?"\\":"")+"\"";
    }
    public static int Produce(string source,string target,string mode,bool french,Action<string> echo) {
        var py=Path.Combine(BaseDir,"runtime","python.exe");
        if(!File.Exists(py))throw new FileNotFoundException("Portable runtime");
        if(!File.Exists(source))throw new FileNotFoundException(french?"Choisir une IPA":"Select an IPA");
        string args="-I -B -X utf8 "+Quote(Script)+" "+Quote(source)+" "+Quote(target)+" --home "+Quote(Path.Combine(Root,"BuilderData"))+" --mode "+mode+" --lang "+(french?"fr":"en");
        var si=new ProcessStartInfo(py,args){WorkingDirectory=Root,UseShellExecute=false,CreateNoWindow=true,RedirectStandardOutput=true,RedirectStandardError=true,StandardOutputEncoding=Encoding.UTF8,StandardErrorEncoding=Encoding.UTF8};
        si.EnvironmentVariables["PYTHONUNBUFFERED"]="1";
        using(var p=new Process{StartInfo=si}){
            DataReceivedEventHandler msg=(s,e)=>{if(e.Data!=null)echo(e.Data);};
            p.ErrorDataReceived+=msg;p.OutputDataReceived+=msg;
            p.Start();p.BeginOutputReadLine();p.BeginErrorReadLine();p.WaitForExit();return p.ExitCode;
        }
    }
    void Lock(bool b){
        busy=b;foreach(Control c in new Control[]{ipa,folder,choose,dest,check,run,lang,apk,pack})c.Enabled=!b;
    }
    async void Start(bool preflight) {
        if(!preflight&&!apk.Checked&&!pack.Checked){status.Text=T("Select an output.","Choisir une sortie.");return;}
        if(string.IsNullOrWhiteSpace(folder.Text)){status.Text=T("Choose a directory.","Choisir un dossier.");return;}
        string mode=preflight?"check":apk.Checked?(pack.Checked?"both":"apk"):"pack",src=ipa.Text,dst=folder.Text;bool fr=FR;
        Lock(true);journal.Clear();status.Text=T("Working…","En cours…");
        try{
            int code=await Task.Run(()=>Produce(src,dst,mode,fr,line=>BeginInvoke((Action)(()=>journal.AppendText(line+Environment.NewLine)))));
            status.Text=code==0?T("Completed","Terminé"):T("Check the log","Vérifier le journal");
        }catch(Exception e){status.Text=T("Build failed","Échec de la génération");journal.AppendText(e.Message);}
        finally{Lock(false);}
    }
    [STAThread] static int Main(string[] args) {
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        using(Builder f=new Builder()){
            if(args.Length==2 && args[0]=="--check"){
                if(IntPtr.Size!=8||f.FR||!f.run.Text.Contains("Build"))return 2;
                f.lang.SelectedIndex=1;if(!f.run.Text.Contains("local"))return 3;
                return Produce(args[1],Path.Combine(Root,"BuilderOutput","1.0"),"check",true,s=>{});
            }
            Application.Run(f);return 0;
        }
    }
}
