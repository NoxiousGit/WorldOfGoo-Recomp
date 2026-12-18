package org.worldofgoo.recomp;
import android.app.*;
import android.os.Bundle;
import android.content.*;
import android.net.Uri;
import android.view.*;
import android.widget.*;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import java.io.*;
import java.nio.file.*;
import java.security.*;
import java.util.*;
import java.util.zip.*;
import static org.worldofgoo.recomp.LauncherText.*;

public class Launcher extends Activity {
    private Living living;

    SharedPreferences prefs;
    Path base,folder,localInput;
    Button play,choose,language;
    Switch wide,fast,hd;
    Button addPack,dropPack;
    TextView packInfo;
    boolean cached,installed;
    String tr(String french,String english){return Locale.getDefault().getLanguage().equals("fr")?french:english;}
    void pack(Uri uri,boolean remove){
        if(busy)return;
        busy=true;refresh();packInfo.setText("HD   …");
        new Thread(()->{
            String result="";boolean exists=false,valid=false;
            LocalArt.Labels labels=new LocalArt.Labels();
            try{
                HdStore store=Play.store(this);
                if(remove)store.remove();
                else if(uri!=null){
                    try(InputStream stream=getContentResolver().openInputStream(uri)){store.install(stream);}
                }
                result=store.labels(labels);valid=!result.isEmpty();exists=valid;
            }catch(Exception|OutOfMemoryError e){
                labels=new LocalArt.Labels();
                try{
                    HdStore store=Play.store(this);exists=Files.exists(store.dir.resolve("active"));
                    result=store.labels(labels);valid=!result.isEmpty();
                }catch(Exception|OutOfMemoryError ignored){}
                result="HD ✕   "+(valid?result:tr("Original conservé","Original retained"));
            }
            final LocalArt.Labels verified=valid?labels:new LocalArt.Labels();
            final boolean ok=valid,has=exists;final String name=result;
            runOnUiThread(()->{
                if(isDestroyed())return;
                living.labels(verified);
                installed=ok;cached=has;busy=false;
                if(!ok)hd.setChecked(false);
                packInfo.setText(name.isEmpty()?tr("Ressources de l’IPA","Original IPA graphics"):name);
                refresh();
            });
        },"HD").start();
    }
    LinearLayout pair(LinearLayout parent){
        LinearLayout row=new LinearLayout(this);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setOrientation(getResources().getConfiguration().fontScale>1.22f ||
            getResources().getConfiguration().screenWidthDp<660?LinearLayout.VERTICAL:LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);
        lp.bottomMargin=dp(3);parent.addView(row,lp);
        return row;
    }
    void slot(TextView v,float weight,int gap){
        LinearLayout parent=(LinearLayout)v.getParent();
        boolean row=parent.getOrientation()==LinearLayout.HORIZONTAL;
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(row?0:-1,-2,row?weight:0);
        if(row)p.leftMargin=dp(gap);else if(gap!=0)p.topMargin=dp(4);
        v.setLayoutParams(p);v.setMinHeight(dp(48));
        if(v instanceof Switch){v.setTextSize(14);((Switch)v).setSwitchPadding(dp(4));}
        else if(!(v instanceof Button)){
            v.setPadding(dp(4),dp(3),dp(4),dp(3));v.setGravity(Gravity.CENTER);
            v.setMinHeight(dp(25));
        }
    }
    Switch setting(LinearLayout panel,String text,String key){
        Switch c=new Switch(this);c.setText(text);c.setTextSize(15);c.setTextColor(Color.WHITE);
        c.setChecked(prefs.getBoolean(key,false));
        c.setOnCheckedChangeListener((button,v)->prefs.edit().putBoolean(key,v).apply());
        panel.addView(c,new LinearLayout.LayoutParams(-1,dp(46)));return c;
    }
    TextView status;
    boolean previewLogo,busy,ready,lab,recovering;
    int dp(int n){return Math.round(getResources().getDisplayMetrics().density*n);}
    TextView label(LinearLayout parent,String s,int size,int color){
        TextView t=new TextView(this);t.setText(s);t.setTextColor(color);t.setTextSize(size);
        t.setPadding(0,0,0,dp(8));parent.addView(t);return t;
    }
    Button action(LinearLayout parent,int color){
        Button b=new Button(this);b.setAllCaps(false);b.setTextSize(16);
        b.setTextColor(color==0xffd3f055?0xff182116:Color.WHITE);
        GradientDrawable g=new GradientDrawable();g.setColor(color);g.setCornerRadius(dp(12));
        b.setBackground(g);b.setPadding(dp(18),0,dp(18),0);
        if(parent!=null){
            LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,dp(50));
            p.bottomMargin=dp(4);parent.addView(b,p);
        }
        return b;
    }
    void refresh(){
        int i=prefs.getInt("lang",-1);
        language.setText(GAME.text()+"   ·   "+(i<0?AUTO.text():names[i]));
        if(living!=null)living.enable(ready||previewLogo);play.setEnabled(ready&&!busy);play.setAlpha(play.isEnabled()?1f:0.45f);
        if(hd!=null){hd.setEnabled(!busy&&installed);addPack.setEnabled(!busy&&ready);dropPack.setEnabled(!busy&&cached);}
        choose.setEnabled(!busy);language.setEnabled(!busy);
    }
    protected void onCreate(Bundle saved){
        super.onCreate(saved);
        // A launcher icon can create another root activity on top of the live
        // game. Return to that existing task before any import or settings I/O.
        Intent incoming=getIntent();
        if(!isTaskRoot()&&Intent.ACTION_MAIN.equals(incoming.getAction())&&incoming.hasCategory(Intent.CATEGORY_LAUNCHER)){
            android.util.Log.i("GooNative","resume existing task");
            finish();return;
        }
        prefs=getSharedPreferences("strict-launcher",0);
        base=getFilesDir().toPath();folder=base.resolve("bundle-105-v03");
        lab=(getApplicationInfo().flags&android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE)!=0;
        LinearLayout shell=new LinearLayout(this);shell.setOrientation(LinearLayout.HORIZONTAL);
        shell.setGravity(Gravity.CENTER_VERTICAL);shell.setPadding(dp(52),dp(12),dp(52),dp(12));
        shell.setBackground(new GradientDrawable(GradientDrawable.Orientation.TL_BR,new int[]{0xff20382f,0xff0c151b,0xff101b24}));
        LinearLayout left=new LinearLayout(this);
        left.setOrientation(LinearLayout.VERTICAL);
        shell.addView(left,new LinearLayout.LayoutParams(0,-1,1));
        Living.Menu right=new Living.Menu(this);
        ScrollView pane=new ScrollView(this);
        pane.setFillViewport(true);
        pane.addView(right,new ScrollView.LayoutParams(-1,-2));
        shell.addView(pane,new LinearLayout.LayoutParams(0,-1,1));
        left.setPadding(0,0,dp(24),0);
        label(left,"RECOMP    /    0.9     "+(lab?"LAB":""),13,0xffd3f055).setLetterSpacing(.13f);
        FrameLayout sky=new FrameLayout(this);
        living=new Living(this);
        sky.addView(living,new FrameLayout.LayoutParams(-1,-1));
        TextView mark=new TextView(this);
        mark.setText("World of Goo");mark.setTextColor(Color.WHITE);mark.setTextSize(32);
        mark.setTypeface(Typeface.DEFAULT_BOLD);mark.setGravity(Gravity.CENTER);
        mark.setShadowLayer(dp(3),0,dp(2),0xff07100a);
        FrameLayout.LayoutParams title=new FrameLayout.LayoutParams(-1,-2,Gravity.TOP);
        title.topMargin=dp(25);sky.addView(mark,title);living.mark=mark;
        left.addView(sky,new LinearLayout.LayoutParams(-1,0,1));
        
        play=action(null,0xffd3f055);play.setMinHeight(dp(50));right.action(play,0);play.setText(PLAY.text());play.setOnClickListener(v->{recovering=false;launch();});
        LinearLayout importRow=pair(right.above);
        choose=action(importRow,0xff2c4245);slot(choose,1,0);
        status=label(importRow,"IPA 1.6   ·   105",13,0xffbdd2cd);slot(status,1,8);choose.setText(IMPORT.text());
        choose.setOnClickListener(v->startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*").addCategory(Intent.CATEGORY_OPENABLE),1));
        language=action(right.above,0xff203137);
        language.setOnClickListener(v->{
            String[] options=new String[names.length+1];options[0]=AUTO.text();System.arraycopy(names,0,options,1,names.length);
            new AlertDialog.Builder(this).setTitle(GAME.text()).setSingleChoiceItems(options,prefs.getInt("lang",-1)+1,(d,i)->{
                prefs.edit().putInt("lang",i-1).apply();d.dismiss();refresh();
            }).show();
        });
        LinearLayout sizeRow=pair(right.above);
        wide=setting(sizeRow,WIDE.text(),"wide");slot(wide,1.26f,0);
        fast=setting(sizeRow,"120 FPS","fast");slot(fast,.74f,14);
        LinearLayout hdRow=pair(right.below);
        hd=setting(hdRow,tr("Graphismes HD","HD graphics"),"hd");
        slot(hd,1.1f,0);
        packInfo=label(hdRow,"HD  …",13,0xffbdd2cd);slot(packInfo,.9f,10);
        LinearLayout zipRow=pair(right.below);
        addPack=action(zipRow,0xff203137);addPack.setText(tr("Importer ou mettre à jour le ZIP","Import or update ZIP"));
        addPack.setOnClickListener(v->startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*").addCategory(Intent.CATEGORY_OPENABLE),3));
        dropPack=action(zipRow,0xff203137);dropPack.setText(tr("Retirer le pack","Remove pack"));
        dropPack.setOnClickListener(v->new AlertDialog.Builder(this).setTitle(tr("Retirer le pack HD ?","Remove HD pack?")).setNegativeButton(android.R.string.cancel,null).setPositiveButton(android.R.string.ok,(d,i)->pack(null,true)).show());
        slot(addPack,1.24f,0);slot(dropPack,.76f,7);
        for(Button b:new Button[]{addPack,dropPack}){
            LinearLayout.LayoutParams lp=(LinearLayout.LayoutParams)b.getLayoutParams();
            lp.height=-2;b.setMinHeight(dp(49));b.setTextSize(13);b.setPadding(dp(5),dp(6),dp(5),dp(6));
        }
        shell.setOnApplyWindowInsetsListener((v,ins)->{
            android.graphics.Insets area=ins.getInsets(WindowInsets.Type.displayCutout()|WindowInsets.Type.systemBars());
            v.setPadding(Math.max(dp(28),area.left),Math.max(dp(6),area.top),Math.max(dp(28),area.right),Math.max(dp(6),area.bottom));return ins;});
        previewLogo=Files.isDirectory(folder);setContentView(shell);PlayUI();refresh();
        File external=getExternalFilesDir(null);
        localInput=lab?base.resolve("input.ipa"):(external==null?null:external.toPath().resolve("import-105-0e6bd92c.ipa"));
        if(!Files.isDirectory(folder)&&localInput!=null&&Files.isRegularFile(localInput,LinkOption.NOFOLLOW_LINKS))verify(null,true);
        else if(Files.isDirectory(folder)||Files.isDirectory(base.resolve("staging-105-v03")))verify(null,false);
        else pack(null,false);
    }
    void PlayUI(){
        getWindow().setDecorFitsSystemWindows(false);
        WindowInsetsController c=getWindow().getInsetsController();
        if(c!=null){c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);c.hide(WindowInsets.Type.systemBars());}
    }
    protected void onResume(){
        super.onResume();
        if(living!=null)living.post(living::sync);
    }
    protected void onPause(){
        if(living!=null)living.stop();
        super.onPause();
    }
    public void onWindowFocusChanged(boolean f){
        super.onWindowFocusChanged(f);
        if(f){PlayUI();if(living!=null)living.sync();}
    }
    void launch(){
        if(!ready||busy)return;
        int i=prefs.getInt("lang",-1);
        living.stop();startActivityForResult(new Intent(this,Play.class).putExtra("hd",installed&&hd.isChecked()).putExtra("wide",wide.isChecked()).putExtra("fast",fast.isChecked()).putExtra("language",codes[i<0?system():i]),2);
    }
    protected void onActivityResult(int r,int result,Intent data){
        super.onActivityResult(r,result,data);
        if(r==3&&result==RESULT_OK&&data!=null&&data.getData()!=null)pack(data.getData(),false);
        if(r==1&&result==RESULT_OK&&data!=null&&data.getData()!=null)verify(data.getData(),false);
        if(r==2&&result==RESULT_FIRST_USER&&!recovering){
            recovering=true;
            play.postDelayed(()->{if(!isFinishing()&&hasWindowFocus())launch();},1500);
        }
        if(r==2&&result==RESULT_FIRST_USER+1)status.setText("Audio Android   ✕");
    }
    void files(Path dir,ZipFile zip)throws Exception{
        MessageDigest sha=MessageDigest.getInstance("SHA-256");byte[] buf=new byte[65536];int count=0;
        try(BufferedReader list=new BufferedReader(new InputStreamReader(getAssets().open("bundle.sha256"),"UTF-8"))){
            for(String line;(line=list.readLine())!=null;){
                String name=line.substring(65);Path p=dir.resolve(name).normalize();
                if(!p.startsWith(dir))throw new IOException();
                if(zip!=null)Files.createDirectories(p.getParent());
                try(InputStream in=zip==null?Files.newInputStream(p):zip.getInputStream(zip.getEntry("Payload/wog.app/"+name));
                    OutputStream out=zip==null?null:Files.newOutputStream(p)){
                    for(int n;(n=in.read(buf))!=-1;){sha.update(buf,0,n);if(out!=null)out.write(buf,0,n);}
                }
                if(!MessageDigest.isEqual(sha.digest(),hex(line.substring(0,64))))throw new IOException("SHA-256");
                count++;
            }
        }
        if(count!=2557)throw new IOException("manifest");
    }
    static byte[] hex(String s){
        byte[] bytes=new byte[32];
        for(int i=0;i<32;i++)bytes[i]=(byte)Integer.parseInt(s.substring(i*2,i*2+2),16);
        return bytes;
    }
    void verify(Uri uri,boolean staged){
        if(busy)return;busy=true;refresh();status.setText("SHA-256   …");
        new Thread(()->{
            Path temp=getCacheDir().toPath().resolve("strict-input.tmp");
            boolean success=false;
            try{
                if(uri!=null||staged){
                    try(InputStream cfg=getAssets().open("ipa.properties")){
                        IpaVerifier.Profile profile=new IpaVerifier.Profile(cfg);
                        try(InputStream in=staged?Files.newInputStream(localInput):getContentResolver().openInputStream(uri);OutputStream out=Files.newOutputStream(temp)){
                            long size=0;byte[] b=new byte[65536];
                            for(int n;(n=in.read(b))!=-1;){if((size+=n)>profile.size)throw new IOException();out.write(b,0,n);}
                        }
                        try(InputStream in=Files.newInputStream(temp)){IpaVerifier.verify(in,profile);}
                    }
                    boolean same=false;
                    if(Files.isDirectory(folder)){
                        try{files(folder,null);same=true;}catch(IOException invalid){/* retain until replacement validates */}
                    }
                    if(!same){
                        Path stage=base.resolve("staging-105-v03");
                        try(ZipFile zip=new ZipFile(temp.toFile())){files(stage,zip);}
                        files(stage,null);
                        if(Files.exists(folder))Files.move(folder,base.resolve("prior-105-"+System.nanoTime()),StandardCopyOption.ATOMIC_MOVE);
                        Files.move(stage,folder,StandardCopyOption.ATOMIC_MOVE);
                    }
                }else if(!Files.exists(folder)){
                    // Only a previously completed, fully verified stage is publishable.
                    Path stage=base.resolve("staging-105-v03");
                    files(stage,null);Files.move(stage,folder,StandardCopyOption.ATOMIC_MOVE);
                }else files(folder,null);
                success=true;
            }catch(Exception e){android.util.Log.e("GooNative","IPA verification failed "+e.getClass().getSimpleName());}
            finally{if(uri!=null||staged)try{Files.deleteIfExists(temp);}catch(IOException ignored){}}
            boolean ok=success;
            runOnUiThread(()->{
                if(isDestroyed())return;
                busy=false;previewLogo=false;ready=ok||ready;refresh();status.setText(ok?"IPA 1.6    ✓    "+OK.text():"IPA 1.6    ✕    SHA-256");
                android.util.Log.i("GooNative","cache "+ok);pack(null,false);
            });
        },"IPA").start();
    }
}
