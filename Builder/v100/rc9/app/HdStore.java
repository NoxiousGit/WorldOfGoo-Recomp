package org.worldofgoo.recomp;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.security.MessageDigest;
import java.util.*;
import java.util.zip.*;

// Pure Java. Neither the game profile nor the IPA cache is writable here.
final class HdStore {
    static final int LIMIT=1792*1024*1024, ZIP_LIMIT=512*1024*1024, ENTRIES=2048;
    static final String ABI="WOG105-GL1-RGBA8-PM-1", HEX="[0-9a-f]{64}";
    final Path dir;
    final Map<String,String> allowed=new HashMap<>();
    interface Sink {void copy(String path,int w,int h,int scale,byte[] rgba) throws Exception;}
    interface Deferred extends Sink {
        void register(Path zip,String path,int w,int h,int scale,String digest) throws Exception;
        default void copy(String path,int w,int h,int scale,byte[] rgba){throw new AssertionError();}
    }
    static byte[] pixels(ZipFile z,String digest,int size)throws Exception{
        byte[] rgba=read(z,z.getEntry("objects/"+digest),size);
        require(rgba.length==size&&sha(new ByteArrayInputStream(rgba)).equals(digest));
        for(int k=0;k<rgba.length;k+=4){
            int a=rgba[k+3]&255;
            require((rgba[k]&255)<=a&&(rgba[k+1]&255)<=a&&(rgba[k+2]&255)<=a);
        }
        return rgba;
    }
    HdStore(Path root,InputStream keys)throws Exception{
        dir=root.resolve("graphics-v1");
        Files.createDirectories(dir);
        try(BufferedReader in=new BufferedReader(new InputStreamReader(keys,StandardCharsets.UTF_8))){
            for(String line;(line=in.readLine())!=null;){
                String[] f=line.split("\t",-1);
                require(f.length==4&&f[0].startsWith("res/")&&f[1].matches(HEX)&&allowed.put(f[0],line)==null);
            }
        }
    }
    static void require(boolean ok)throws IOException{if(!ok)throw new IOException("HD pack invalid");}
    static String sha(InputStream input)throws Exception{
        try(InputStream stream=input){
            MessageDigest h=MessageDigest.getInstance("SHA-256");
            byte[] b=new byte[65536];
            for(int n;(n=stream.read(b))!=-1;)h.update(b,0,n);
            StringBuilder s=new StringBuilder();
            for(byte x:h.digest())s.append(Integer.toHexString(256+(x&255)).substring(1));
            return s.toString();
        }
    }
    static byte[] read(ZipFile z,ZipEntry e,int max)throws Exception{
        require(e!=null&&e.getSize()>0&&e.getSize()<=max);
        byte[] b=new byte[(int)e.getSize()];
        try(DataInputStream stream=new DataInputStream(z.getInputStream(e))){
            stream.readFully(b);require(stream.read()==-1);
        }
        CRC32 crc=new CRC32();crc.update(b);require(e.getCrc()==crc.getValue());
        return b;
    }
    String verify(Path zip,Sink consumer)throws Exception{
        require(!(consumer instanceof Deferred));return inspect(zip,consumer);
    }
    private String inspect(Path zip,Sink consumer)throws Exception{
        require(Files.isRegularFile(zip,LinkOption.NOFOLLOW_LINKS)&&Files.size(zip)<=ZIP_LIMIT);
        try(ZipFile z=new ZipFile(zip.toFile())){
            require(z.size()>=2&&z.size()<=ENTRIES+1);
            Set<String> members=new HashSet<>(),paths=new HashSet<>();
            Enumeration<? extends ZipEntry> it=z.entries();
            while(it.hasMoreElements()){
                ZipEntry e=it.nextElement();String n=e.getName();
                require(!e.isDirectory()&&(n.equals("index.tsv")||n.matches("objects/"+HEX))&&members.add(n));
            }
            String[] lines=new String(read(z,z.getEntry("index.tsv"),524288),StandardCharsets.UTF_8).split("\n",-1);
            require(lines.length>=3&&lines.length<=ENTRIES+2&&lines[lines.length-1].isEmpty());
            String[] head=lines[0].split("\t",-1);
            require(head.length==4&&ABI.equals(head[0])&&head[1].matches("[a-zA-Z0-9 ._-]{1,48}")&&head[2].matches("[0-9]{1,6}(\\.[0-9]{1,6}){1,3}")&&head[3].equals("private-local"));
            members.remove("index.tsv");int total=0;
            for(int i=1;i<lines.length-1;++i){
                String[] f=lines[i].split("\t",-1);
                require(f.length==6&&paths.add(f[0])&&String.join("\t",Arrays.copyOf(f,4)).equals(allowed.get(f[0]))&&f[4].matches("[24]")&&f[5].matches(HEX));
                int w=Integer.parseInt(f[2]),h=Integer.parseInt(f[3]),s=Integer.parseInt(f[4]);
                long size=4L*w*h*s*s;
                require(w>0&&h>0&&w*s<=4096&&h*s<=4096&&size<=16*1024*1024&&size<=LIMIT-total);
                total+=(int)size;
                String member="objects/"+f[5];members.remove(member);
                ZipEntry e=z.getEntry(member);
                require(e!=null&&e.getSize()==size);
                // install always checks every object. Only a SHA-pinned generation can defer inflation.
                if(consumer instanceof Deferred){
                    ((Deferred)consumer).register(zip,f[0],w,h,s,f[5]);
                }else{
                    byte[] rgba=pixels(z,f[5],(int)size);
                    if(consumer!=null)consumer.copy(f[0],w,h,s,rgba);
                }
            }
            require(members.isEmpty());
            return head[1]+"  \u00b7  "+head[2];
        }
    }
    String[] state()throws IOException{
        Path p=dir.resolve("active");
        if(!Files.exists(p))return new String[]{"",""};
        require(Files.size(p)<=130);
        String[] pair=new String(Files.readAllBytes(p),StandardCharsets.US_ASCII).split("\n",-1);
        require(pair.length==2&&pair[0].matches(HEX)&&(pair[1].isEmpty()||pair[1].matches(HEX)));
        return pair;
    }
    Path generation(String h)throws IOException{require(h.matches(HEX));return dir.resolve(h+".zip");}
    void publish(String a,String b)throws IOException{
        Path stage=dir.resolve("next");
        try(FileOutputStream out=new FileOutputStream(stage.toFile())){
            out.write((a+"\n"+b).getBytes(StandardCharsets.US_ASCII));out.getFD().sync();
        }
        Files.move(stage,dir.resolve("active"),StandardCopyOption.ATOMIC_MOVE,StandardCopyOption.REPLACE_EXISTING);
    }
    String load(Sink sink)throws Exception{
        String[] pair=state();
        if(pair[0].isEmpty())return "";
        Path p=generation(pair[0]);
        require(Files.size(p)<=ZIP_LIMIT&&sha(Files.newInputStream(p)).equals(pair[0]));
        return inspect(p,sink);
    }
    String labels(Sink consumer)throws Exception{
        return load(new Deferred(){
            public void register(Path zip,String path,int w,int h,int scale,String digest)throws Exception{
                if(!path.equals("res/levels/MapWorldView/title_WORLD.png") &&
                   !path.equals("res/levels/MapWorldView/title_GOO.png") &&
                   !path.equals("res/levels/MapWorldView/title_OF.png"))return;
                try(ZipFile z=new ZipFile(zip.toFile())){
                    consumer.copy(path,w,h,scale,pixels(z,digest,4*w*h*scale*scale));
                }
            }
        });
    }
    void prune(String a,String b)throws IOException{
        try(DirectoryStream<Path> it=Files.newDirectoryStream(dir)){
            for(Path p:it){
                String name=p.getFileName().toString();
                if(name.matches(HEX+"\\.zip")&&!name.equals(a+".zip")&&!name.equals(b+".zip"))Files.deleteIfExists(p);
            }
        }
    }
    synchronized String install(InputStream input)throws Exception{
        Path tmp=Files.createTempFile(dir,"incoming-",".part");
        try{
            try(InputStream in=input;FileOutputStream f=new FileOutputStream(tmp.toFile())){
                byte[] b=new byte[65536];int count=0;
                for(int n;(n=in.read(b))!=-1;){require(n>0&&(count+=n)<=ZIP_LIMIT);f.write(b,0,n);}
                f.getFD().sync();
            }
            String label=verify(tmp,null),key=sha(Files.newInputStream(tmp));
            String[] last;
            try{last=state();}catch(IOException e){last=new String[]{"",""};}
            String prev=key.equals(last[0])?last[1]:last[0];
            Files.move(tmp,generation(key),StandardCopyOption.ATOMIC_MOVE,StandardCopyOption.REPLACE_EXISTING);
            publish(key,prev);
            try{prune(key,prev);}catch(IOException ignored){}
            return label;
        }finally{Files.deleteIfExists(tmp);}
    }
    synchronized void remove()throws IOException{
        Files.deleteIfExists(dir.resolve("active"));prune("","");
    }
}
