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

final class Stage extends BaseScene {
    static final class Ball { float lastX,lastY,saveX,saveY;
        float x,y,u,v,r,angle,impact,birth,anchor,dx,dy,blink;
        long stamp;
        int id=-1,skin,index;float freeAt;
        boolean tether,sleep;
    }
    final Ball[] balls=new Ball[10];
    float focusX,focusY,attention;
    float anchorY,logo;
    final float[] rest=new float[100];
    int bonds,broken;
    void drawLabel(Canvas c){
        float center=w*.5f,logoY=h*.217f;
        sprite(c,4,center-191*logo,logoY,425*logo,171*logo);
        sprite(c,5,center+67*logo,logoY+4*logo,45*logo,45*logo);
        sprite(c,6,center+255*logo,logoY,296*logo,138*logo);
    }
    void contour(android.widget.TextView mark){
        logo=Math.min(w*.75f/807,h*.362f/171);
        anchorY=h*.267f;
    }
    int key(Ball a,Ball b){
        return Math.min(a.index,b.index)*10+Math.max(a.index,b.index);
    }
    float distance(Ball a,Ball b){
        float x=b.x-a.x,y=b.y-a.y;return (float)Math.sqrt(x*x+y*y);
    }
    void join(Ball a,Ball b,float length){
        int q=key(a,b);
        if(rest[q]==0){rest[q]=Math.max(a.r+b.r,length);bonds++;a.sleep=b.sleep=false;}
    }
    void cut(int q){
        if(rest[q]>0){rest[q]=0;bonds--;broken++;}
    }
    int first,second;
    boolean preview(Ball b){
        first=second=-1;
        float f=Float.MAX_VALUE,g=Float.MAX_VALUE;
        for(Ball a:balls){
            if(a==b||a.id>=0||time<a.birth||a.y<a.r)continue;
            float l=distance(a,b)/(a.r+b.r);
            if(l>2.12f||l<.81f)continue;
            if(l<f){second=first;g=f;first=a.index;f=l;}
            else if(l<g){second=a.index;g=l;}
        }
        return second>=0;
    }
    void elasticity(Ball a,Ball b,int index,float dt){
        float length=distance(a,b),normal=rest[index];
        if(length>normal*1.78f){cut(index);return;}
        if(length<.01f)return;
        float x=(b.x-a.x)/length,y=(b.y-a.y)/length;
        float speed=(b.u-a.u)*x+(b.v-a.v)*y;
        float pull=limit(275*(length-normal)+9.1f*speed,-h*32,h*32)*dt;
        if(Math.abs(pull)>.06f)a.sleep=b.sleep=false;
        if(a.id<0){a.u+=x*pull;a.v+=y*pull;}
        if(b.id<0){b.u-=x*pull;b.v-=y*pull;}
    }
    boolean formed;
    void fling(int id,float vx,float vy){
        for(Ball b:balls)if(b.id==id){
            if(Math.abs(vx)+Math.abs(vy)<h*1.24f&&preview(b)){
                Ball a=balls[first],c=balls[second];
                join(b,a,distance(b,a));join(b,c,distance(b,c));
                if(distance(a,c)<(a.r+c.r)*2.25f)join(a,c,distance(a,c));
                vx*=.22f;vy*=.22f;b.tether=false;
            }else if(b.y<h*.41f&&Math.abs(b.x-w*.5f)<w*.283f&&Math.abs(vx)+Math.abs(vy)<h*.8f){
                b.tether=true;b.anchor=b.x;
            }
            b.id=-1;b.u=limit(vx,-w*2,w*2);b.v=limit(vy,-h*3.6f,h*3.6f);
            b.sleep=false;
        }
    }
    boolean gravity(){return true;}

    void remember(){for(Ball a:balls){a.lastX=a.x;a.lastY=a.y;}}
    void mix(float f){
        for(Ball a:balls){
            a.saveX=a.x;a.saveY=a.y;
            if(a.id>=0)continue;
            a.x=a.lastX+f*(a.x-a.lastX);
            a.y=a.lastY+f*(a.y-a.lastY);
        }
    }
    void restore(){for(Ball a:balls){a.x=a.saveX;a.y=a.saveY;}}
    void reset(){
        time=0;attention=-1;formed=false;bonds=broken=0;anchorY=h*.267f;
        java.util.Arrays.fill(rest,0);
        for(int i=0;i<balls.length;i++){
            Ball b=balls[i]=new Ball();
            b.r=Math.min(w*.047f,h*.096f)*range(.89f,1.1f);
            b.index=i;b.birth=.13f+i*.177f+range(0,.108f);
            b.x=(.082f+.092f*((i*7)%10)+range(-.025f,.025f))*w;
            b.y=-b.r;b.u=range(-.12f,.12f)*w;b.v=range(.2f,.7f)*h;
            b.skin=i==1||i==6?1:i==4?2:0;
            b.tether=i==2||i==5||i==7;
            b.anchor=(i==2?.245f:i==7?.478f:.734f)*w;
            if(b.tether){b.x=b.anchor+w*range(-.089f,.089f);b.u*=.6f;}
            if(i==8||i==9||i==6){
                b.x=w*.535f+(i==8?-.141f:i==6?.141f:.009f)*h;b.u*=.04f;
                b.birth=i==9?1.79f:i==8?1.24f:1.09f;
            }
            b.angle=range(-1,1);b.blink=range(1,5);
        }
    }
    void tick(float d,float tilt){
        if(!formed&&time>1.78f&&balls[9].y>=h*.58f){
            formed=true;
            Ball a=balls[8],b=balls[9],c=balls[6];
            if(a.id<0&&b.id<0&&c.id<0&&a.stamp==0&&b.stamp==0&&c.stamp==0){
                // Catch two neighbours on arrival. The third node is still in flight.
                join(a,c,(a.r+c.r)*1.51f);join(b,c,(b.r+c.r)*1.48f);
                join(a,b,(a.r+b.r)*1.42f);
            }
        }
        if(bonds>0)for(int i=0;i<10;i++)for(int j=i+1;j<10;j++)
            if(rest[i*10+j]>0)elasticity(balls[i],balls[j],i*10+j,d);
        for(int i=0;i<balls.length;i++){
            Ball b=balls[i];
            if(time<b.birth)continue;
            b.impact*=.89f;
            if(time>b.blink+.16f)b.blink=time+range(1.6f,6.5f);
            if(b.id>=0)continue;
            if(b.sleep&&Math.abs(tilt)<.014f)continue;
            b.sleep=false;
            b.v+=h*4.7f*d;b.u+=h*(Math.abs(tilt)>.014f?tilt:0)*4.8f*d;
            if(b.tether&&b.y>anchorY){
                float hang=h*(i==2?.57f:i==7?.482f:.643f);
                b.u+=((b.anchor-b.x)*31-b.u*3.25f+h*.51f*sin(time*(1.47f+.093f*i)+i))*d;
                b.v+=((hang-b.y)*138-b.v*8.5f)*d;
            }
            b.x+=b.u*d;b.y+=b.v*d;b.angle+=(b.u+d*b.v)*d/b.r;
        }
        for(int loop=0;loop<5;loop++)for(int i=0;i<balls.length;i++){
            Ball b=balls[i];if(time<b.birth)continue;
            for(int j=0;j<i;j++){
                Ball a=balls[j];
                if(time<a.birth||a.id>=0&&b.id>=0)continue;
                float x=b.x-a.x,y=b.y-a.y,rr=b.r+a.r;
                if(Math.abs(x)>rr||Math.abs(y)>rr)continue;
                float l=(float)Math.sqrt(x*x+y*y),over=rr-l;
                if(over<=0)continue;
                if(l<.001f){x=1;y=0;}else{x/=l;y/=l;}
                float closing=Math.max(0,(a.u-b.u)*x+(a.v-b.v)*y);
                float hit=closing*(closing>h*.24f?1.38f:1);
                float f=a.id>=0?1:b.id>=0?0:.5f;
                a.x-=x*over*(1-f);a.y-=y*over*(1-f);b.x+=x*over*f;b.y+=y*over*f;
                a.u-=x*hit*(1-f);a.v-=y*hit*(1-f);b.u+=x*hit*f;b.v+=y*hit*f;
                if(hit>h*.6f){b.impact=a.impact=.13f;}
                if(hit>1||over>.1f){b.sleep=a.sleep=false;}
            }
            if(b.id>=0)continue;
            float r=b.r;
            if(b.x<r||b.x>w-r){b.x=limit(b.x,r,w-r);b.u*=-.52f;}
            if(b.y<r&&(b.v<0||time>b.birth+.65f)){b.y=r;b.v=Math.abs(b.v)*.42f;}
            if(b.y>=h-r){
                b.y=h-r;
                if(b.v>h*.7f)b.impact=.18f;
                b.v=b.v>h*.13f?-b.v*.36f:Math.min(0,b.v);
                if(loop==0)b.u*=.943f;
                if(Math.abs(b.u)<h*.013f&&b.v==0&&!b.tether&&Math.abs(tilt)<.014f){b.sleep=true;b.u=0;}
            }
        }
    }
    void thread(Canvas c,float x,float y,Ball b,boolean hint){
        float width=b.r*limit(.34f-distanceTo(x,y,b)/h*.41f,.099f,.245f);
        line(c,x,y,b.x,b.y,width*1.52f,hint?0x659fe2bd:0x995c7869);
        line(c,x,y,b.x,b.y,width,hint?0xa7deffbd:0xff0d1714);
    }
    float distanceTo(float x,float y,Ball b){return (float)Math.hypot(b.x-x,b.y-y);}
    void draw(Canvas c){
        for(int i=0;i<10;i++){
            Ball b=balls[i];
            if(b.id>=0&&preview(b)){
                thread(c,balls[first].x,balls[first].y,b,true);
                thread(c,balls[second].x,balls[second].y,b,true);
            }
            for(int j=i+1;j<10;j++)if(rest[10*i+j]>0)thread(c,balls[j].x,balls[j].y,b,false);
        }
        for(Ball b:balls)if(b.tether&&b.y>anchorY)thread(c,b.anchor,anchorY,b,false);
        drawLabel(c);
        for(int i=0;i<balls.length;i++){
            Ball b=balls[i];if(time<b.birth)continue;

            oval(c,b.x,h-b.r*.12f,b.r*.93f,b.r*.14f,0x50000000);
        }
        for(int i=0;i<balls.length;i++){
            Ball b=balls[i];if(time<b.birth)continue;
            float r=b.r*(b.id>=0?1.09f:1);
            c.save();c.translate(b.x,b.y);c.scale(1+b.impact,1-b.impact);
            oval(c,0,-r*.042f,r*.969f,r*.972f,0x508dc4aa);
            c.save();c.rotate(b.angle*57);sprite(c,b.skin,0,0,r*2,r*2);c.restore();
            oval(c,-r*.34f,-r*.673f,r*.165f,r*.064f,0x4cffffff);
            c.rotate(10*sin(i+time*1.3)+limit(b.u/h*15,-24,24));
            float gaze=time<attention?limit((focusX-b.x)/r,-1,1):sin(time+i);
            float dy=time<attention?limit((focusY-b.y)/r,-1,1):-.2f;
            float blink=1-Math.min(.67f,b.impact*3.7f);blink*=limit(Math.abs(time-b.blink)*13,.06f,1);
            for(int side=-1;side<=1;side+=2){
                float x=side*r*.31f,y=-r*(side==1?.14f:.24f),radius=r*(side==1?.37f:.32f);
                oval(c,x,y,radius*1.08f,radius*blink*1.08f,0xff182020);
                oval(c,x,y,radius,radius*blink,0xfffffce8);
                if(blink>.45f){
                    float cx=x+gaze*r*.125f,cy=y+dy*r*.115f*blink;
                    oval(c,cx,cy,r*.148f,r*.16f*blink,0xff080a09);
                    oval(c,cx-.045f*r,cy-.06f*r,r*.042f,r*.045f*blink,0xffffffff);
                }
            }
            c.restore();
        }
    }
    boolean down(int id,float x,float y,long ms){
        Ball best=null;float distance=Float.MAX_VALUE;
        for(Ball b:balls){
            float l=(float)Math.hypot(x-b.x,y-b.y);
            if(b.id<0&&time>=b.birth&&l<b.r*1.65f&&l<distance){best=b;distance=l;}
        }
        if(best==null)return false;
        for(Ball a:balls)if(a!=best)cut(key(best,a));
        best.id=id;best.dx=best.x-x;best.dy=best.y-y;best.u=best.v=0;
        best.sleep=false;best.impact=.08f;best.stamp=ms;
        drag(id,x,y,ms,false);return true;
    }
    void drag(int id,float x,float y,long ms,boolean up){
        focusX=x;focusY=y;attention=time+1;
        for(Ball b:balls)if(b.id==id){
            float nx=limit(x+b.dx,b.r,w-b.r),ny=limit(y+b.dy,b.r,h-b.r);
            if(ms>b.stamp&&(!up||ms-b.stamp>65)){
                float inv=1000f/Math.max(6,ms-b.stamp);
                b.u=limit(b.u*.35f+(nx-b.x)*inv*.65f,-w*2,w*2);
                b.v=limit(b.v*.35f+(ny-b.y)*inv*.65f,-h*3,h*3);
            }
            if(b.tether&&Math.hypot(nx-b.anchor,ny-h*.66f)>b.r*2.55f)b.tether=false;
            b.angle+=(nx-b.x)*.54f/b.r;b.stamp=ms;b.x=nx;b.y=ny;if(up)b.id=-1;
        }
    }
    boolean held(){for(Ball b:balls)if(b!=null&&b.id>=0)return true;return false;}
    void release(){for(Ball b:balls)if(b!=null&&b.id>=0){b.id=-1;b.u=b.v=0;}}
}
