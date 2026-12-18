package org.worldofgoo.recomp;
import android.app.*;
import android.os.Bundle;
import java.io.*;
import java.util.Locale;
// Android app shortcut only. No game data and no launch or configuration by intent.
public final class Framing extends Activity {
    public void onCreate(Bundle state) {
        super.onCreate(state);
        boolean fr=Locale.getDefault().getLanguage().equals("fr");
        File f=new File(getFilesDir(),"preserve-frame-08");
        new AlertDialog.Builder(this).setTitle(fr?"Cadrage en plein écran":"Expanded framing")
          .setSingleChoiceItems(fr?new String[]{"Panoramique original","Cadrage 4:3 et décors latéraux"}:
            new String[]{"Original widescreen","4:3 framing with side scenery"},f.exists()?1:0,(dlg,i)->{
            try {
                if(i==1)f.createNewFile();
                else if(f.isFile()&&!f.delete())throw new IOException();
            }catch(IOException e){android.widget.Toast.makeText(this,fr?"Réglage impossible":"Unable to save",1).show();}
            finish();
          }).setNegativeButton(android.R.string.cancel,(d,i)->finish()).setOnCancelListener(d->finish()).show();
    }
}
