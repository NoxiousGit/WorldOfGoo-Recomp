package org.worldofgoo.recomp;
import android.app.*;
import android.media.*;
import android.os.*;
import android.graphics.Bitmap;
import android.graphics.PixelFormat;
import android.content.*;
import android.view.MotionEvent;
import java.util.*;
import java.io.*;
import java.nio.file.*;
import java.util.concurrent.atomic.AtomicInteger;
// Lab APK only. Exercises a real Android BufferQueue, never claims a physical display.
public final class Bench extends Instrumentation {
    static native void observe(int rate,boolean trace,String route);
    Bundle args;
    static void inject(Play game,long down,int action,float x1,float y1,float x2,float y2,int count){
        MotionEvent.PointerProperties[] ids=new MotionEvent.PointerProperties[count];
        MotionEvent.PointerCoords[] coords=new MotionEvent.PointerCoords[count];
        for(int i=0;i<count;i++){
            ids[i]=new MotionEvent.PointerProperties();ids[i].id=i==0?2:7;
            ids[i].toolType=MotionEvent.TOOL_TYPE_FINGER;
            coords[i]=new MotionEvent.PointerCoords();coords[i].pressure=1;
            coords[i].x=i==0?x1:x2;coords[i].y=i==0?y1:y2;
        }
        MotionEvent event=MotionEvent.obtain(down,SystemClock.uptimeMillis(),action,count,ids,coords,0,0,1,1,0,0,android.view.InputDevice.SOURCE_TOUCHSCREEN,0);
        game.transport(event);event.recycle();
    }
    public void onCreate(Bundle b){args=b;start();}
    public void onStart(){
        try{
            Context ctx=getTargetContext();
            Path base=ctx.getFilesDir().toPath(),folder=base.resolve("bundle-105-v03");
            Path input=base.resolve("input.ipa");
            Launcher[] helper=new Launcher[1];
            runOnMainSync(()->helper[0]=new Launcher(){
                public android.content.res.AssetManager getAssets(){return ctx.getAssets();}
            });
            Launcher importer=helper[0];
            if(Files.exists(input)){
                try(InputStream in=Files.newInputStream(input);InputStream cfg=ctx.getAssets().open("ipa.properties")){
                    IpaVerifier.verify(in,new IpaVerifier.Profile(cfg));
                }
                try(java.util.zip.ZipFile zip=new java.util.zip.ZipFile(input.toFile())){importer.files(folder,zip);}
            }
            importer.files(folder,null);
            if(Files.exists(input))Files.delete(input);
            int canvas=Integer.parseInt(args.getString("inspectWidth",args.getString("wide","0").equals("1")?"1664":"1024"));
            if(canvas<1024||canvas>1664||canvas%2!=0)throw new IOException("LAB width");
            boolean fast=args.getString("fast","0").equals("1");
            boolean perf=args.getString("perf","0").equals("1");
            boolean paired=fast&&args.getString("rate","0").equals("120");
            int multiple=paired?2:1;
            int burst=Integer.parseInt(args.getString("burst","0"));
            Path sandbox=base.resolve("lab05").resolve(args.getString("domain","scratch"));
            if(!sandbox.normalize().getParent().equals(base.resolve("lab05")))throw new IOException("LAB path");
            File docs=sandbox.resolve("original-105").toFile();docs.mkdirs();
            android.util.Log.i("GooNative","cache verified LAB");
            for(int i=0;i<=9000;i+=180){
                Files.deleteIfExists(base.resolve("test-"+Math.max(1,i)+".png"));
                Files.deleteIfExists(docs.toPath().resolve("check-"+Math.max(1,i)+".rgba"));
            }
            for(int k:new int[]{521,566})Files.deleteIfExists(base.resolve("test-"+k+".png"));
            HandlerThread reader=new HandlerThread("BufferQueue");reader.start();
            Handler handler=new Handler(reader.getLooper());
            AtomicInteger n=new AtomicInteger();
            boolean screen=args.getString("screen","0").equals("1");
            int width=screen?2340:canvas,height=screen?1080:768;
            ImageReader images=ImageReader.newInstance(width,height,PixelFormat.RGBA_8888,5);
            images.setOnImageAvailableListener(r->{
                try(Image img=r.acquireNextImage()){
                    if(img==null)return;
                    int i=(int)(img.getTimestamp()%10000);n.set(i);
                    if(burst>0&&i>=burst&&i<burst+240){
                        java.util.zip.CRC32 crc=new java.util.zip.CRC32();
                        Image.Plane plane=img.getPlanes()[0];
                        if(plane.getRowStride()!=width*4)throw new IllegalStateException("stride");
                        crc.update(plane.getBuffer().duplicate());
                        android.util.Log.i("GooNative","CRC "+i+" "+crc.getValue());
                    }
                    if(!perf&&(i==1||i==521||i==566||i%(180*multiple)==0)){
                        Image.Plane plane=img.getPlanes()[0];
                        Bitmap bmp=Bitmap.createBitmap(plane.getRowStride()/4,height,Bitmap.Config.ARGB_8888);
                        bmp.copyPixelsFromBuffer(plane.getBuffer());
                        try(OutputStream os=Files.newOutputStream(base.resolve("test-"+i+".png"))){
                            Bitmap.createBitmap(bmp,0,0,width,height).compress(Bitmap.CompressFormat.PNG,100,os);
                        }
                    }
                }catch(Exception e){android.util.Log.e("GooNative","capture",e);}
            },handler);
            Play[] p=new Play[1];runOnMainSync(()->p[0]=new Play());Play game=p[0];
            String choice=args.getString("hd","off");
            HdStore store=Play.store(ctx);
            if(choice.equals("install")||choice.equals("update")){
                Path pack=base.resolve("test-hd.zip");
                try(InputStream stream=Files.newInputStream(pack)){store.install(stream);}
                Files.delete(pack);
            }
            if(choice.equals("remove"))store.remove();
            if(choice.equals("corrupt")){
                Path archive=store.generation(store.state()[0]);
                try(RandomAccessFile f=new RandomAccessFile(archive.toFile(),"rw")){f.seek(100);int c=f.read();f.seek(100);f.write(c^1);}
            }
            boolean loaded=Play.prepare(ctx,!choice.equals("off")&&!choice.equals("remove"));
            android.util.Log.i("GooNative","HD mode="+choice+" loaded="+loaded+" generation="+store.state()[0]);
            observe(Integer.parseInt(args.getString("rate","0")),!perf,args.getString("route",""));
            game.surface(images.getSurface());game.state(true,false,false);
            new Thread(()->game.boot(folder.toString(),docs.toString(),"fr","FR",args.getString("protect","0").equals("1")?-canvas:canvas,fast),"LabSurface").start();
            int limit=Integer.parseInt(args.getString("frames","420"));
            String tape=args.getString("tape","");
            String[] inputs=tape.isEmpty()?new String[0]:tape.split(",");
            int cursor=0;long down=0;
            int step=0;long end=SystemClock.elapsedRealtime()+275000;
            while(n.get()<limit&&SystemClock.elapsedRealtime()<end){
                if(inputs.length>0){
                    while(cursor<inputs.length){
                        String[] row=inputs[cursor].split(":");
                        if(n.get()/multiple<Integer.parseInt(row[0]))break;
                        int phase=Integer.parseInt(row[1]);
                        long now=SystemClock.uptimeMillis();
                        if(phase==0)down=now;
                        MotionEvent e=MotionEvent.obtain(down,now,phase==0?0:phase==1?2:phase==3?1:3,Float.parseFloat(row[2]),Float.parseFloat(row[3]),0);
                        game.transport(e);e.recycle();cursor++;
                    }
                    Thread.sleep(2);continue;
                }
                if(args.getString("idle","0").equals("1")){Thread.sleep(10);continue;}
                if(n.get()>=230&&step==0){
                    long stamp=SystemClock.uptimeMillis();
                    int l=(width-height*canvas/768)/2,r=width-l-1;
                    inject(game,stamp,0,l,0,0,0,1);
                    inject(game,stamp,5|(1<<8),l,0,r,height-1,2);
                    inject(game,stamp,2,r,0,l,height-1,2);
                    inject(game,stamp,3,r,0,l,height-1,2);
                    if(l>0){
                        inject(game,stamp,0,l-1,80,0,0,1);inject(game,stamp,1,l-1,80,0,0,1);
                        inject(game,stamp,0,r+1,80,0,0,1);inject(game,stamp,1,r+1,80,0,0,1);
                    }
                    inject(game,stamp,0,width/2,height/2,0,0,1);step++;
                }
                if(n.get()>=300&&step==1){
                    game.state(false,false,false);Thread.sleep(120);game.state(false,true,false);
                    game.surface(null);Thread.sleep(6500);
                    game.surface(images.getSurface());game.state(true,false,false);step++;
                }
                Thread.sleep(5);
            }
            android.util.Log.i("GooNative","LAB buffers "+n.get());
            game.state(false,true,false);Thread.sleep(200);game.surface(null);
            Bundle result=new Bundle();result.putInt("buffers",n.get());finish(n.get()>=limit?-1:0,result);
        }catch(Throwable e){android.util.Log.e("GooNative","LAB failure",e);finish(0,new Bundle());}
    }
}
