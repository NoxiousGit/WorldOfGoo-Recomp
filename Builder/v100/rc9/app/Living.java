package org.worldofgoo.recomp;
import android.animation.ValueAnimator;
import android.app.ActivityManager;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.View;
import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.security.MessageDigest;
import java.util.Random;

// Living Launcher 1.3. No game services, GL surface or resident worker.
final class Living extends View implements SensorEventListener {
    // Center the primary action within the safe viewport. The two groups
    // keep their intrinsic size when the user needs to scroll at large fonts.
    static final class Menu extends android.widget.LinearLayout {
        final android.widget.LinearLayout above, below;
        private final android.widget.LinearLayout center;
        Menu(Context context) {
            super(context);
            setOrientation(VERTICAL);
            above = section(context);
            center = section(context);
            below = section(context);
        }
        private android.widget.LinearLayout section(Context context) {
            android.widget.LinearLayout group = new android.widget.LinearLayout(context);
            group.setOrientation(VERTICAL);
            group.setGravity(android.view.Gravity.CENTER_VERTICAL);
            addView(group, new LayoutParams(-1, -2));
            return group;
        }
        void action(android.widget.Button button, int inset) {
            int gap = Math.round(getResources().getDisplayMetrics().density * 4);
            center.setPadding(inset, gap, inset, gap);
            button.setGravity(android.view.Gravity.CENTER);
            center.addView(button, new LayoutParams(-1, -2));
        }
        @Override protected void onMeasure(int width, int height) {
            // First measure without constraining localized labels or forcing
            // scrolling. Equal halves are possible whenever the taller one fits.
            above.getLayoutParams().height = below.getLayoutParams().height = -2;
            super.onMeasure(width, MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED));
            int upper = above.getMeasuredHeight(), lower = below.getMeasuredHeight();
            int fixed = getMeasuredHeight() - upper - lower;
            int total = resolveSize(getMeasuredHeight(), height);
            int room = total - fixed;
            if (room < upper + lower) {
                // An outer ScrollView normally gives us at least the natural height.
                super.onMeasure(width, height);
                return;
            }
            int top = Math.max(upper, Math.min(room / 2, room - lower));
            above.getLayoutParams().height = top;
            below.getLayoutParams().height = room - top;
            super.onMeasure(width, MeasureSpec.makeMeasureSpec(total, MeasureSpec.EXACTLY));
        }
    }

    android.widget.TextView mark;
    android.view.VelocityTracker tracker;
    void recycleTracker(){if(tracker!=null){tracker.recycle();tracker=null;}}
    final boolean lite;
    Stage scene = new Stage();
    Thread loader;
    boolean ready, visible, running, failed, calibrated, sensing, windowFocused;
    long touched,deadline; int cadence;
    int generation, rotation;
    float zero, tilt;
    final Runnable frame = this::invalidate;
    final Runnable resync=this::sync;
    final android.database.ContentObserver motion = new android.database.ContentObserver(
        new android.os.Handler(android.os.Looper.getMainLooper())){
        @Override public void onChange(boolean self){
            // The settings provider and Android animation clock update independently.
            removeCallbacks(resync);postDelayed(resync,250);
        }
    };
    @Override protected void onAttachedToWindow(){
        super.onAttachedToWindow();
        getContext().getContentResolver().registerContentObserver(
            android.provider.Settings.Global.getUriFor(android.provider.Settings.Global.ANIMATOR_DURATION_SCALE),false,motion);
    }
    final SensorManager sensors;
    final Sensor gravity;
    Living(Context context) {
        super(context);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        lite = context.getSystemService(ActivityManager.class).isLowRamDevice();
        sensors = context.getSystemService(SensorManager.class);
        gravity = scene.gravity() && sensors != null ? sensors.getDefaultSensor(Sensor.TYPE_ACCELEROMETER) : null;
        scene.lite=lite;
    }
    private LocalArt.Labels pending;
    private Bitmap[] originals;
    private boolean checked, staticLogo;
    void labels(LocalArt.Labels value) {
        checked=true;
        if(!visible || !windowFocused || !ready)return;
        if(originals==null){pending=value;return;}
        value.apply(originals,scene.art);
        invalidate();
    }
    void enable(boolean value) {
        if(mark!=null)mark.setAlpha(value&&running&&!failed?0:1);if (ready!=value) { ready=value; failed=false; } sync();
    }
    @Override public void onVisibilityAggregated(boolean value) {
        super.onVisibilityAggregated(value); visible=value; sync();
    }
    @Override public void onWindowFocusChanged(boolean value) {
        super.onWindowFocusChanged(value); windowFocused=value; sync();
    }
    @Override protected void onDetachedFromWindow() {
        getContext().getContentResolver().unregisterContentObserver(motion);removeCallbacks(resync);visible=false; stop(); super.onDetachedFromWindow();
    }
    void sync() {
        if (!ready || !visible || !windowFocused || !isAttachedToWindow()) {
            stop(); return;
        }
        boolean still=!ValueAnimator.areAnimatorsEnabled();
        if(staticLogo!=still && (running || loader!=null))stop();
        if (running || failed || loader!=null) return;
        staticLogo=still;
        boolean reload=checked && pending==null;
        int token=++generation;
        File base=getContext().getFilesDir(), cache=getContext().getCacheDir();
        loader=new Thread(()->{
            Stage next=new Stage();next.lite=lite;Bitmap[] assets=null;
            try {assets=LocalArt.load(base,cache);next.prepare(base,cache);}
            catch(Exception | OutOfMemoryError problem){assets=null;android.util.Log.w("Living","Static fallback",problem);}
            if(Thread.currentThread().isInterrupted())return;
            LocalArt.Labels extra=new LocalArt.Labels();
            if(reload && assets!=null && new File(base,"graphics-v1/active").isFile()) {
                try { new HdStore(base.toPath(),getContext().getAssets().open("hd-keys.tsv")).labels(extra); }
                catch(Exception | OutOfMemoryError badPack) { extra=new LocalArt.Labels(); }
            }
            if(Thread.currentThread().isInterrupted())return;
            final LocalArt.Labels detail=extra;
            final Bitmap[] loaded=assets;
            new android.os.Handler(android.os.Looper.getMainLooper()).post(()->{
                if(token!=generation)return;
                loader=null;
                if(loaded==null){failed=true;if(mark!=null)mark.setAlpha(1);return;}
                scene=next;originals=loaded;scene.art=loaded.clone();
                (pending!=null?pending:detail).apply(originals,scene.art);pending=null;
                running=true;if(mark!=null)mark.setAlpha(0);
                deadline=lastNs=frameNs=simTicks=nextPoll=0;cadence=late=steps=0;touched=0;opened=SystemClock.uptimeMillis();
                residue=0; tilt=0; invalidate(); sense(!staticLogo);
            });
        },"Living-art");
        loader.start();
    }
    void stop(){
        if(mark!=null)mark.setAlpha(1);
        choreographer.removeFrameCallback(vsync);
        dragging=false;requestRate(0);
        recycleTracker();generation++;
        if(loader!=null){loader.interrupt();loader=null;}
        removeCallbacks(frame);sense(false);
        originals=null;pending=null;
        if(running){running=false;scene.release();scene.art=null;scene=new Stage();invalidate();}
    }
    void sense(boolean on){
        if(gravity==null || sensing==on)return;
        calibrated=false;
        if(on)sensing=sensors.registerListener(this,gravity,50000);
        else {sensors.unregisterListener(this);sensing=false;tilt=0;}
    }
    @Override public void onAccuracyChanged(Sensor sensor,int accuracy){}
    @Override public void onSensorChanged(SensorEvent e){
        if(!sensing || getDisplay()==null)return;
        int r=getDisplay().getRotation();
        float a=r==Surface.ROTATION_90?e.values[1]:r==Surface.ROTATION_270?-e.values[1]:r==Surface.ROTATION_180?e.values[0]:-e.values[0];
        if(!calibrated || r!=rotation){rotation=r;zero=a;tilt=0;calibrated=true;}
        float delta=a-zero;
        if(Math.abs(delta)<.28f)zero+=delta*.012f;
        float goal=Math.copySign(Math.max(0,Math.abs(delta)-.22f),delta)*.052f;
        tilt+=.095f*(BaseScene.limit(goal,-.155f,.155f)-tilt);
    }
    private final android.view.Choreographer choreographer=android.view.Choreographer.getInstance();
    private long opened,lastNs,frameNs,nextPoll,slowUntil,simTicks;
    private int steps,late,thermal;
    private float preferred,savedRate;
    private boolean requesting,eco,dragging;
    private double residue;
    private final android.view.Choreographer.FrameCallback vsync=this::present;
    private void requestRate(float hz){
        if(!(getContext() instanceof android.app.Activity))return;
        android.view.Window window=((android.app.Activity)getContext()).getWindow();
        android.view.WindowManager.LayoutParams params=window.getAttributes();
        if(hz>0){
            if(!requesting)savedRate=params.preferredRefreshRate;
            requesting=true;
        }else{
            if(!requesting)return;
            requesting=false;hz=savedRate;
        }
        if(Math.abs(params.preferredRefreshRate-hz)>.2f){
            params.preferredRefreshRate=hz;
            window.setAttributes(params);
        }
    }
    private void policy(long ms){
        android.os.PowerManager pm=getContext().getSystemService(android.os.PowerManager.class);
        eco=pm!=null&&pm.isPowerSaveMode();
        thermal=android.os.Build.VERSION.SDK_INT>=29&&pm!=null?pm.getCurrentThermalStatus():0;
        android.view.Display display=getDisplay();
        preferred=60;
        if(display!=null){
            android.view.Display.Mode active=display.getMode();
            preferred=active.getRefreshRate();
            for(android.view.Display.Mode mode:display.getSupportedModes()){
                if(mode.getPhysicalWidth()!=active.getPhysicalWidth()||mode.getPhysicalHeight()!=active.getPhysicalHeight())continue;
                float rate=mode.getRefreshRate();
                if(Math.abs(rate-120)<1){preferred=rate;break;}
                if(rate>preferred&&rate<=145)preferred=rate;
            }
        }
        nextPoll=ms+2000;
    }
    static int plan(float available,long quiet,boolean save,int heat,boolean overloaded){
        int max=Math.max(24,Math.round(available)),normal=max;
        while(normal>=116)normal=Math.round(normal*.5f);
        int rest=Math.round(max/(float)Math.max(1,Math.round(max/30f)));
        if(heat>=3)return Math.min(30,rest);
        if(save||heat>=2)return quiet>=30000?Math.min(rest,30):Math.min(60,normal);
        if(quiet>=30000)return rest;
        int peak=overloaded?normal:max;
        if(quiet<3000)return peak;
        if(quiet<3750){
            float t=(quiet-3000)/750f;
            return Math.round(peak+(normal-peak)*t*t*(3-2*t));
        }
        return overloaded?Math.max(rest,normal/2):normal;
    }
    private void present(long ns){
        if(!running)return;
        frameNs=ns;
        if(ns+450000L>=deadline)frame.run();
        else choreographer.postFrameCallback(vsync);
    }
    private void animate(Canvas canvas,long now,long ns){
        if(now>=nextPoll)policy(now);
        long idle=scene.held()||dragging?0:touched==0?Math.max(3750,now-opened):Math.max(0,now-touched);
        sense(idle<30000);
        float live=getDisplay()!=null?getDisplay().getRefreshRate():60;
        boolean overloaded=now<slowUntil;
        int desired=plan(preferred,idle,eco,thermal,overloaded);
        requestRate(idle>3000&&idle<3750&&!eco&&thermal<2&&!overloaded?preferred:desired);
        int hz=Math.min(desired,Math.max(24,Math.round(live)));
        if(!eco&&thermal<2&&!overloaded&&idle<30000&&hz==60&&live>85&&live<100)hz=Math.round(live);
        long elapsed=lastNs==0?0:Math.max(0,ns-lastNs);
        if(cadence==hz&&elapsed>0&&hz>=55&&!overloaded){
            if(elapsed>1550000000L/hz)late++;
            if(++steps>=hz*2){
                if(late*4>steps)slowUntil=now+5500;
                steps=late=0;
            }
        }else if(hz!=cadence)steps=late=0;
        residue+=Math.min(150000000L,elapsed)*.000000120;
        lastNs=ns;
        while(residue>=1){
            // Interpolation consumes only the pair around the final substep.
            if(residue<2.0)scene.remember();
            scene.time=(++simTicks)/120f;
            scene.tick(1f/120,tilt);
            residue--;
        }
        if(simTicks!=0)scene.mix((float)residue);
        scene.draw(canvas);
        if(simTicks!=0)scene.restore();
        long interval=1000000000L/hz;
        if(cadence!=hz||deadline<ns-interval||deadline>ns+500000L)deadline=ns;
        cadence=hz;
        deadline+=interval;
        choreographer.removeFrameCallback(vsync);
        long lead=(long)(900000000f/Math.max(24,live));
        long delay=(deadline-System.nanoTime()-lead)/1000000;
        if(delay<=0)choreographer.postFrameCallback(vsync);
        else choreographer.postFrameCallbackDelayed(vsync,delay);
    }
    @Override protected void onDraw(Canvas canvas){
        if(!running)return;
        if(staticLogo==ValueAnimator.areAnimatorsEnabled()){sync();return;}
        if(scene.w!=getWidth()||scene.h!=getHeight()){
            scene.release();scene.w=getWidth();scene.h=getHeight();scene.reset();scene.contour(mark);
            simTicks=lastNs=0;residue=0;
        }
        if(scene.w<=0||scene.h<=0)return;
        if(staticLogo){scene.drawLabel(canvas);return;}
        long now=SystemClock.uptimeMillis();
        long ns=frameNs>lastNs?frameNs:System.nanoTime();
        animate(canvas,now,ns);
    }

    @Override public boolean onTouchEvent(MotionEvent event){
        if(!running||staticLogo||scene.w<=0||scene.w!=getWidth()||scene.h!=getHeight())return false;
        int i=event.getActionIndex(),action=event.getActionMasked();
        if(action==MotionEvent.ACTION_DOWN||action==MotionEvent.ACTION_POINTER_DOWN){
            boolean caught=scene.down(event.getPointerId(i),event.getX(i),event.getY(i),event.getEventTime());
            if(!caught&&action==MotionEvent.ACTION_DOWN)return false;
            if(tracker==null)tracker=android.view.VelocityTracker.obtain();
            tracker.addMovement(event);
            getParent().requestDisallowInterceptTouchEvent(true);
        } else if(action==MotionEvent.ACTION_CANCEL){scene.release();recycleTracker();}
        else if(tracker!=null){
            tracker.addMovement(event);
            boolean end=(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_POINTER_UP);
            if(end)tracker.computeCurrentVelocity(1000);
            for(int j=0;j<event.getPointerCount();j++){
                int id=event.getPointerId(j);
                scene.drag(id,event.getX(j),event.getY(j),event.getEventTime(),false);
                if(end&&j==i)scene.fling(id,tracker.getXVelocity(id),tracker.getYVelocity(id));
            }
            if(action==MotionEvent.ACTION_UP)recycleTracker();
        }
        else for(int j=0;j<event.getPointerCount();j++)
            scene.drag(event.getPointerId(j),event.getX(j),event.getY(j),event.getEventTime(),
                j==i&&(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_POINTER_UP));
        dragging=action!=MotionEvent.ACTION_CANCEL&&action!=MotionEvent.ACTION_UP;
        touched=SystemClock.uptimeMillis();
        if(action==MotionEvent.ACTION_DOWN||action==MotionEvent.ACTION_POINTER_DOWN){
            deadline=0;requestRate(plan(preferred,0,eco,thermal,touched<slowUntil));
            choreographer.removeFrameCallback(vsync);
            choreographer.postFrameCallback(vsync);invalidate();
        }
        return true;
    }
}

abstract class BaseScene {
    final Random rnd=new Random();
    final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);
    final RectF dst=new RectF();
    final Rect src=new Rect();
    Bitmap[] art;
    float time,w,h;
    boolean lite;
    static float limit(float x,float lo,float hi){return Math.max(lo,Math.min(hi,x));}
    static float sin(double a){return (float)Math.sin(a);}
    static float cos(double a){return (float)Math.cos(a);}
    float range(float a,float b){return a+(b-a)*rnd.nextFloat();}
    void prepare(File base,File cache)throws Exception{}
    boolean gravity(){return false;}
    abstract void reset();
    abstract void remember();
    abstract void mix(float f);
    abstract void restore();
    abstract void tick(float dt,float tilt);
    abstract void draw(Canvas c);
    abstract boolean down(int id,float x,float y,long ms);
    void drag(int id,float x,float y,long ms,boolean up){}
    boolean held(){return false;}
    void release(){}
    void sprite(Canvas c,int k,float x,float y,float width,float height){
        dst.set(x-width/2,y-height/2,x+width/2,y+height/2);
        p.setColor(-1);c.drawBitmap(art[k],null,dst,p);
    }
    void part(Canvas c,int k,int x,int y,int a,int b,float cx,float cy,float s){
        src.set(x,y,x+a,y+b);
        dst.set(cx-a*s/2,cy-b*s/2,cx+a*s/2,cy+b*s/2);
        p.setColor(-1);c.drawBitmap(art[k],src,dst,p);
    }
    void oval(Canvas c,float x,float y,float a,float b,int color){
        p.setColor(color);c.drawOval(x-a,y-b,x+a,y+b,p);
    }
    void line(Canvas c,float x,float y,float a,float b,float stroke,int color){
        p.setColor(color);p.setStrokeWidth(stroke);p.setStrokeCap(Paint.Cap.ROUND);c.drawLine(x,y,a,b,p);
    }
}

