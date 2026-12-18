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

final class LocalArt {
    // HD data are premultiplied RGBA8. Read only the three label layers
    // through the normal pack verifier, and keep at most 2x for this small panel.
    static final class Labels implements HdStore.Sink {
        final Bitmap[] images = new Bitmap[3];
        @Override public void copy(String path,int w,int h,int scale,byte[] pm) {
            int i;
            switch (path) {
                case "res/levels/MapWorldView/title_WORLD.png": i=0;break;
                case "res/levels/MapWorldView/title_OF.png": i=1;break;
                case "res/levels/MapWorldView/title_GOO.png": i=2;break;
                default:return;
            }
            try {
                if (scale==4) {
                    int stride=w*16, dst=0;
                    for(int y=0;y<2*h;y++)for(int x=0;x<2*w;x++) {
                        int k=2*y*stride+x*8;
                        for(int c=0;c<4;c++,k++)pm[dst++]=(byte)(((pm[k]&255)+(pm[k+4]&255)
                                +(pm[k+stride]&255)+(pm[k+stride+4]&255)+2)/4);
                    }
                }
                Bitmap target=Bitmap.createBitmap(2*w,2*h,Bitmap.Config.ARGB_8888);
                target.copyPixelsFromBuffer(java.nio.ByteBuffer.wrap(pm,0,w*h*16));
                images[i]=target;
            } catch (RuntimeException | OutOfMemoryError ignored) { images[i]=null; }
        }
        void apply(Bitmap[] src,Bitmap[] dst) {
            for(int i=0;i<3;i++)dst[4+i]=images[i]!=null?images[i]:src[4+i];
        }
    }
    static Bitmap[] load(File base,File cache)throws Exception {
        return new Bitmap[]{
        read(base,cache,"bundle-105-v03/res/balls/common/body.png",0,6655,0,0,"8a4c997d4e78e872554c1bc72fa832baf3d9a7d64b6ff329c7628e73706e0dcc"),
        read(base,cache,"bundle-105-v03/res/balls/Ivy/body.png",0,4202,0,0,"8eedfd27e32dd96ea2a2d8aa30b2958951f3a21d3755f9361a09cf940318e649"),
        read(base,cache,"bundle-105-v03/res/balls/Fuse/body.png",0,11144,0,0,"fdab7ac26647358c150844a9f1a33d4abdd978c13984a31116f981d55a847cf2"),
        read(base,cache,"bundle-105-v03/res/balls/Beauty/pupil.png",0,3215,0,0,"e7c61885dbc2c6460bc56bdffa128f3f20ca6c8ae557e7c000824d309749c2a5"),
        read(base,cache,"bundle-105-v03/res/levels/MapWorldView/title_WORLD.png",0,51955,0,0,"caad07790bf3d220ab9074ab28989d24aa257b883ffc0bd2b54dac20ee888d8b"),
        read(base,cache,"bundle-105-v03/res/levels/MapWorldView/title_OF.png",0,2866,0,0,"93373a26e2878f1ef9e74f1d39fa2c65c4a78ba91ec39d24f982ec63af698e0d"),
        read(base,cache,"bundle-105-v03/res/levels/MapWorldView/title_GOO.png",0,32478,0,0,"ed43213d49f1909c0646f0dc02c20c55e5c5cc74120fd37d99c49945770dfe24")
        };
    }
    static Bitmap read(File base,File cache,String name,int offset,int size,int w,int h,String hash)throws Exception{
        if(Thread.interrupted())throw new InterruptedException();
        byte[] b=new byte[size];
        try(RandomAccessFile f=new RandomAccessFile(new File(base,name),"r")){
            f.seek(offset);f.readFully(b);
        }
        byte[] digest=MessageDigest.getInstance("SHA-256").digest(b);
        for(int i=0;i<32;i++)if((digest[i]&255)!=Integer.parseInt(hash.substring(i*2,i*2+2),16))throw new IOException(name);
        if(w==0){
            Bitmap image=BitmapFactory.decodeByteArray(b,0,size);
            if(image==null)throw new IOException(name);
            return image;
        }
        File cached=new File(cache,"living1-"+hash);
        if(cached.length()==w*h*4+32){
            byte[] data=new byte[w*h*4],check=new byte[32];
            try(RandomAccessFile f=new RandomAccessFile(cached,"r")){
                f.readFully(check);f.readFully(data);
                if(MessageDigest.isEqual(check,MessageDigest.getInstance("SHA-256").digest(data))){
                    Bitmap result=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888);
                    result.copyPixelsFromBuffer(java.nio.ByteBuffer.wrap(data));return result;
                }
            }catch(IOException ignored){}
        }
        byte[] rgba=new byte[w*h*2];
        if(b.length==rgba.length)rgba=b;
        else{
            int pos=0;
            for(int j=12;j<b.length;){
                int n=b[j++]&255,v=b[j++]&255;
                if(n>0){java.util.Arrays.fill(rgba,pos,pos+n,(byte)v);pos+=n;}
                else{System.arraycopy(b,j,rgba,pos,v);pos+=v;j+=v;}
            }
            if(pos!=rgba.length)throw new IOException(name);
        }
        int[] pixels=new int[w*h];
        for(int j=0;j<pixels.length;j++){
            int v=(rgba[2*j]&255)|((rgba[2*j+1]&255)<<8);
            pixels[j]=((v&15)*17<<24)|((v>>12)*17<<16)|(((v>>8)&15)*17<<8)|((v>>4)&15)*17;
        }
        Bitmap result=Bitmap.createBitmap(pixels,w,h,Bitmap.Config.ARGB_8888);
        try{
            byte[] data=new byte[w*h*4];result.copyPixelsToBuffer(java.nio.ByteBuffer.wrap(data));
            File temp=File.createTempFile("living","part",cache);
            try(java.io.FileOutputStream stream=new java.io.FileOutputStream(temp)){
                stream.write(MessageDigest.getInstance("SHA-256").digest(data));stream.write(data);
            }
            if(!temp.renameTo(cached))temp.delete();
        }catch(IOException ignored){}
        return result;
    }
}
