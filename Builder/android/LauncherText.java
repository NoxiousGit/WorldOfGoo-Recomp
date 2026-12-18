package org.worldofgoo.recomp;
import java.io.IOException;
import java.util.Locale;
enum LauncherText {
    PLAY("Play","Jouer","Spielen","Jugar","Gioca","プレイ","Spelen","Graj","Játék","플레이","开始"),
    IMPORT("Import IPA","Importer l’IPA","IPA importieren","Importar IPA","Importa IPA","IPAを読み込む","IPA importeren","Importuj IPA","IPA importálása","IPA 가져오기","导入 IPA"),
    GAME("Game language","Langue du jeu","Spielsprache","Idioma del juego","Lingua di gioco","ゲーム言語","Speltaal","Język gry","Játék nyelve","게임 언어","游戏语言"),
    AUTO("Automatic","Automatique","Automatisch","Automático","Automatica","自動","Automatisch","Automatycznie","Automatikus","자동","自动"),
    WIDE("Expanded fullscreen","Plein écran élargi","Breitbild","Pantalla ampliada","Schermo esteso","ワイド画面","Breedbeeld","Szeroki ekran","Szélesvásznú","와이드 화면","宽屏"),
    LAB("Levels","Niveaux","Level","Niveles","Livelli","ステージ","Levels","Poziomy","Pályák","레벨","关卡"),
    RESUME("Resume","Reprendre","Fortsetzen","Continuar","Riprendi","続きから","Hervatten","Wznów","Folytatás","이어하기","继续"),
    NEXT("Next","Suivant","Weiter","Siguiente","Avanti","次へ","Volgende","Dalej","Tovább","다음","下一关"),
    MOVES("Moves","Coups","Züge","Movimientos","Mosse","手数","Zetten","Ruchy","Lépések","이동","步数"),
    MUSIC("Music","Musique","Musik","Música","Musica","音楽","Muziek","Muzyka","Zene","음악","音乐"),
    HD("HD pack · later","Pack HD · à venir","HD-Paket · später","Pack HD · próximamente","Pack HD · in arrivo","HDパック・準備中","HD-pakket · later","Pakiet HD · wkrótce","HD csomag · később","HD 팩 · 예정","高清包 · 敬请期待"),
    RETRY("Restart","Rejouer","Neustart","Reiniciar","Ricomincia","やり直す","Opnieuw","Od nowa","Újra","다시","重试"),
    BEST("Best","Record","Rekord","Récord","Record","最高","Beste","Rekord","Rekord","최고","最佳"),
    OK("Imported","Importé","Importiert","Importada","Importata","読み込み完了","Geïmporteerd","Zaimportowano","Importálva","완료","已导入"),
    BAD_HASH("IPA 1.6 ✕"),TOO_SMALL("IPA 1.6 ✕"),TOO_LARGE("IPA 1.6 ✕"),SHA("SHA-256"),PROFILE_READ("IPA ✕"),PROFILE_SHORT("IPA ✕");
    final String[] translations;
    LauncherText(String... values){translations=values;}
    static final String[] codes={"en","fr","de","es","it","ja","nl","pl","hu","ko","zh"};
    static final String[] names={"English","Français","Deutsch","Español","Italiano","日本語","Nederlands","Polski","Magyar","한국어","中文"};
    static int system(){
        String lang=Locale.getDefault().getLanguage();
        for(int i=0;i<codes.length;i++)if(codes[i].equals(lang))return i;
        return 0;
    }
    String text(){int i=system();return translations[i<translations.length?i:0];}
    String format(Object value){return text();}
    static final class Failure extends IOException {
        Failure(String s){super(s);}
        Failure(String s,Throwable t){super(s,t);}
    }
}
