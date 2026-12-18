package org.worldofgoo.recomp;
import android.app.*;
import android.os.Bundle;
import android.view.*;
import android.media.*;
import android.content.*;
import java.io.*;
import java.util.Locale;

public final class Play extends Activity implements SurfaceHolder.Callback {
    static { System.loadLibrary("goo"); }
    native void boot(String folder,String docs,String lang,String country,int canvas,boolean fast);
    private static native byte[] hdSource(String path,int w,int h);
    private static native boolean hdAdd(int w,int h,int scale,byte[] base);
    private static native void hdReset();
    static HdStore store(Context c)throws Exception{
        return new HdStore(c.getFilesDir().toPath(),c.getAssets().open("hd-keys.tsv"));
    }
    // Generation and digests are local to the one-shot render process.
    static final String[] hashes=new String[HdStore.ENTRIES];
    static java.nio.file.Path packFile;
    // The game lives in its own process. One immutable generation per session.
    private static volatile java.util.zip.ZipFile generation;
    static final String[] keys=new String[HdStore.ENTRIES];
    static final byte[][] sourceHashes=new byte[HdStore.ENTRIES][];
    static int entries;
    static final int[] sourceWidths=new int[HdStore.ENTRIES],sourceHeights=new int[HdStore.ENTRIES];
    static boolean prefetch=true;
    // Only files already requested by the native program. Three workers, no queue.
    // Only the render thread updates the book-keeping. All fallback reads still
    // require a match of the guest pixels and a validated object digest.
    private static final class Read extends java.util.concurrent.FutureTask<Object> {
        final int key,size;
        Read(int k,int n){super(()->readPixels(k,n));key=k;size=n;}
    }
    private static final Read[] pending=new Read[4];
    private static final java.util.concurrent.ThreadPoolExecutor warm=new java.util.concurrent.ThreadPoolExecutor(
        0,3,600,java.util.concurrent.TimeUnit.MILLISECONDS,new java.util.concurrent.SynchronousQueue<>(),
        (Runnable r)->new Thread(r,"Texture read"));
    static void requested(String file,int bytes){
        if(!prefetch||bytes<131072)return;
        int k=0;
        while(k<entries&&!file.equals(keys[k]))++k;
        if(k==entries)return;
        final int size=outputSizes[k];
        if(size<524288||size>16777216)return;
        int used=0,free=-1;
        for(int j=0;j<pending.length;++j){
            Read task=pending[j];
            if(task==null){free=j;continue;}
            if(task.key==k)return;
            used+=task.size;
        }
        for(int j=0;j<pending.length&&(free==-1||used+size>HdPayload.WINDOW);++j){
            Read task=pending[j];
            if(task!=null&&task.isDone()){free=j;used-=task.size;pending[j]=null;}
        }
        if(free<0||used+size>HdPayload.WINDOW)return;
        try{
            Read task=new Read(k,size);
            warm.execute(task);
            pending[free]=task;
        }catch(java.util.concurrent.RejectedExecutionException|OutOfMemoryError ignored){}
    }
    static final int[] outputSizes=new int[HdStore.ENTRIES];
    static int identify(int w,int h,java.nio.ByteBuffer bytes)throws Exception{
        java.security.MessageDigest d=java.security.MessageDigest.getInstance("SHA-256");
        d.update(bytes);byte[] hash=d.digest();
        for(int i=0;i<entries;i++)if(java.util.Arrays.equals(sourceHashes[i],hash))return i;
        return -1;
    }
    static Object inflate(int index,int size){
        for(int j=0;j<pending.length;++j){
            Read task=pending[j];
            if(task==null||task.key!=index||task.size!=size)continue;
            pending[j]=null;
            try{return task.get();}
            catch(Exception ignored){return null;}
        }
        return readPixels(index,size);
    }
    static Object readPixels(int index,int size){
        try{
            // Full install verifies premultiplication. Validate the exact bytes again
            // on use. Never trust an unchecked or truncated object.
            return HdPayload.read(generation,hashes[index],size);
        }catch(Exception|OutOfMemoryError failed){return null;}
    }
    static boolean prepare(Context ctx,boolean enabled){
        if(generation!=null){try{generation.close();}catch(IOException ignored){} generation=null;}
        entries=0;
        if(!enabled)return false;
        try{
            HdStore cache=store(ctx);
            String label=cache.load(new HdStore.Deferred(){
              int index;
              public void register(java.nio.file.Path zip,String path,int w,int h,int scale,String digest)throws Exception{
                packFile=zip;
                File src=new File(new File(ctx.getFilesDir(),"bundle-105-v03"),path);
                HdStore.require(HdStore.sha(new FileInputStream(src)).equals(cache.allowed.get(path).split("\t")[1]));
                byte[] pixels=hdSource(src.getPath(),w,h);
                HdStore.require(pixels!=null&&pixels.length==w*h*4);
                byte[] hash=java.security.MessageDigest.getInstance("SHA-256").digest(pixels);
                    for(int i=0;i<entries;i++)if(sourceWidths[i]==w&&sourceHeights[i]==h&&java.util.Arrays.equals(sourceHashes[i],hash)){
                        if(!hashes[i].equals(digest)||outputSizes[i]!=w*h*4*scale*scale)throw new IOException("Ambiguous HD identity: "+path+" / "+keys[i]);
                        android.util.Log.i("GooNative","HD identical alias "+path);
                        return;
                    }
                    HdStore.require(hdAdd(w,h,scale,hash));
                    hashes[entries]=digest;sourceWidths[entries]=w;sourceHeights[entries]=h;
                    sourceHashes[entries]=hash;keys[entries]=path;outputSizes[entries]=w*h*4*scale*scale;
                    entries++;

              }
            });
            HdStore.require(!label.isEmpty());
            generation=new java.util.zip.ZipFile(packFile.toFile());
            android.util.Log.i("GooNative","HD verified "+label);
            return true;
        }catch(Exception|OutOfMemoryError e){
            hdReset();
            android.util.Log.w("GooNative","HD fallback "+e.getClass().getSimpleName(),e);
            return false;
        }
    }
    int canvas=1024;
    boolean fast;
    static int logicalWidth(int w,int h,boolean wide){
        if(!wide||h<=0)return 1024;
        return Math.max(1024,Math.min(2048,2*Math.round(384f*w/h)));
    }
    native void surface(Surface surface);
    native void state(boolean active,boolean background,boolean quit);
    native void sample(int id,int phase,float x,float y,long at);
    AudioManager audio;
    AudioFocusRequest request;
    boolean started,foreground,bg,closing;
    volatile boolean focus;
    SurfaceView screen;
    static void immerse(Activity a){
        Window w=a.getWindow();
        w.setDecorFitsSystemWindows(false);
        WindowManager.LayoutParams params=w.getAttributes();
        if(params.layoutInDisplayCutoutMode!=WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS){
            params.layoutInDisplayCutoutMode=WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
            w.setAttributes(params);
        }
        WindowInsetsController c=w.getInsetsController();
        if(c!=null){
            c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            c.hide(WindowInsets.Type.systemBars());
        }
    }
    boolean windowActive;
    // Window focus belongs to input. A visible screenshot overlay does not
    // retire the renderer. Activity and audio lifecycle still suspend it.
    void update(){android.util.Log.i("GooLife","state foreground="+foreground+" window="+windowActive+" audio="+focus+" background="+bg+" closing="+closing);state(foreground&&focus,bg,closing);}
    native void inputFocus(boolean focused);
    @Override public void onCreate(Bundle saved){
        super.onCreate(saved);
        audio=getSystemService(AudioManager.class);
        request=new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
            .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
            .setAcceptsDelayedFocusGain(true).setWillPauseWhenDucked(true)
            .setOnAudioFocusChangeListener(v->{
                focus=v==AudioManager.AUDIOFOCUS_GAIN;
                android.util.Log.i("GooNative","focus "+v);
                update();
                if(v==AudioManager.AUDIOFOCUS_LOSS&&foreground)finish();
            }).build();
        screen=new SurfaceView(this);
        screen.setKeepScreenOn(false);
        screen.getHolder().addCallback(this);
        screen.setOnTouchListener((view,e)->transport(e));
        setContentView(screen);
        immerse(this);
    }
    boolean transport(MotionEvent e){
            int a=e.getActionMasked(),i=e.getActionIndex();
            if(a==MotionEvent.ACTION_MOVE||a==MotionEvent.ACTION_CANCEL){
                for(int j=0;j<e.getPointerCount();j++)
                    sample(e.getPointerId(j),a==MotionEvent.ACTION_CANCEL?4:1,e.getX(j),e.getY(j),e.getEventTime()*1000000L);
            }else if(a==0||a==1||a==5||a==6){
                sample(e.getPointerId(i),(a==0||a==5)?0:3,e.getX(i),e.getY(i),e.getEventTime()*1000000L);
            }
            return true;
    }
    public void onWindowFocusChanged(boolean v){super.onWindowFocusChanged(v);windowActive=v;inputFocus(v);if(v)immerse(this);update();}
    public void surfaceCreated(SurfaceHolder h){}
    public void surfaceChanged(SurfaceHolder h,int format,int w,int height){
        android.util.Log.i("GooLife","surface "+w+"x"+height);
        if(!started){
            canvas=logicalWidth(w,height,getIntent().getBooleanExtra("wide",false));
            if(canvas>1024&&new File(getFilesDir(),"preserve-frame-08").isFile())canvas=-canvas;
            fast=getIntent().getBooleanExtra("fast",false);
            if(fast){
                WindowManager.LayoutParams params=getWindow().getAttributes();
                params.preferredRefreshRate=120;
                getWindow().setAttributes(params);
            }
        }
        h.getSurface().setFrameRate(fast?120:60,Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
        surface(h.getSurface());
        if(!started){
            started=true;
            File docs=new File(getFilesDir(),"original-105");
            if(!docs.isDirectory()&&!docs.mkdir()){finish();return;}
            String region=Locale.getDefault().getCountry();
            String code=getIntent().getStringExtra("language");
            boolean active=getIntent().getBooleanExtra("hd",false);
            new Thread(()->{if(active&&!prepare(this,true))runOnUiThread(()->android.widget.Toast.makeText(this,"HD \u2715  \u00b7  IPA \u2713",android.widget.Toast.LENGTH_LONG).show());
                boot(new File(getFilesDir(),"bundle-105-v03").getPath(),docs.getPath(),code,region.length()==2?region:"US",canvas,fast);},"Original").start();
        }
    }
    public void surfaceDestroyed(SurfaceHolder h){android.util.Log.i("GooLife","surface retired");surface(null);}
    public void idle(boolean disabled){runOnUiThread(()->{if(screen!=null)screen.setKeepScreenOn(disabled);});}
    public boolean hasAudioSession(){return request!=null&&focus;}
    public void recover(){runOnUiThread(()->{setResult(RESULT_FIRST_USER);finish();});}
    protected void onResume(){
        super.onResume();foreground=true;bg=false;
        int result=audio.requestAudioFocus(request);
        focus=result==AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        update();
        if(result==AudioManager.AUDIOFOCUS_REQUEST_FAILED){setResult(RESULT_FIRST_USER+1);finish();}
    }
    protected void onPause(){
        foreground=false;focus=false;update();
        audio.abandonAudioFocusRequest(request);super.onPause();
    }
    protected void onStop(){bg=true;update();super.onStop();}
    protected void onDestroy(){
        closing=true;update();super.onDestroy();
        new android.os.Handler(getMainLooper()).postDelayed(()->android.os.Process.killProcess(android.os.Process.myPid()),1200);
    }
}
