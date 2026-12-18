package org.worldofgoo.recomp;
import java.io.*;
import java.nio.ByteBuffer;
import java.security.MessageDigest;
import java.util.zip.*;

// The verified, open ZIP belongs to one game process. Do not retain decoded
// copies after the transfer or share partially validated output with GL.
final class HdPayload {
    static final int DIRECT=512*1024, MAX=16*1024*1024, WINDOW=21*1024*1024;
    static Object read(ZipFile z,String hash,int n) throws Exception {
        if(n<=0||n>MAX||hash==null||hash.length()!=64)throw new IOException("Size or identity");
        ZipEntry item=z.getEntry("objects/"+hash);
        if(item==null||item.isDirectory()||item.getSize()!=n)throw new IOException("Object size");
        MessageDigest sha=MessageDigest.getInstance("SHA-256");
        CRC32 crc=new CRC32();
        ByteBuffer out=n>=DIRECT?ByteBuffer.allocateDirect(n):ByteBuffer.allocate(n);
        byte[] scratch=out.isDirect()?new byte[65536]:out.array();
        try(InputStream in=z.getInputStream(item)){
            int total=0;
            while(total<n){
                int at=out.isDirect()?0:total;
                int k=in.read(scratch,at,Math.min(scratch.length,n-total));
                if(k<=0)throw new EOFException("Incomplete HD object");
                sha.update(scratch,at,k);
                crc.update(scratch,at,k);
                if(out.isDirect())out.put(scratch,at,k);
                total+=k;
            }
            if(in.read()!=-1||crc.getValue()!=item.getCrc())throw new IOException("HD CRC");
        }
        byte[] sum=sha.digest();
        for(int i=0;i<sum.length;i++){
            int a=Character.digit(hash.charAt(i*2),16),b=Character.digit(hash.charAt(i*2+1),16);
            if(a<0||b<0||(a*16+b)!=(sum[i]&255))throw new IOException("HD digest");
        }
        if(!out.isDirect())return scratch;
        out.flip();
        return out;
    }
}
