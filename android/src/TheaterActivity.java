package app.storylite.player;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.content.res.AssetManager;
import android.graphics.Color;
import android.graphics.Insets;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.webkit.*;
import android.widget.FrameLayout;
import android.widget.TextView;
import java.io.*;
import java.util.*;
import java.util.regex.*;

/** A single WebView. Only the bundled page may access the local document bridge. */
public final class TheaterActivity extends Activity {
    private static final String ORIGIN = "https://appassets.androidplatform.net/";
    private static final String HOME = ORIGIN+"index.html";
    private static final Pattern RANGE = Pattern.compile("bytes=(\\d*)-(\\d*)",Pattern.CASE_INSENSITIVE);
    private WebView player;
    private Documents docs;
    private boolean immersive=true;

    @SuppressLint("SetJavaScriptEnabled")
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        if(state!=null) immersive=state.getBoolean("fullscreen",true);
        FrameLayout frame=new FrameLayout(this);
        frame.setBackgroundColor(Color.rgb(229,244,255));
        setContentView(frame);
        if(Build.VERSION.SDK_INT>=30) {
            getWindow().setDecorFitsSystemWindows(false);
            frame.setOnApplyWindowInsetsListener((v,w)->{
                int types=WindowInsets.Type.displayCutout()|WindowInsets.Type.ime();
                if(!immersive) types|=WindowInsets.Type.systemBars();
                Insets i=w.getInsets(types);
                v.setPadding(i.left,i.top,i.right,i.bottom);
                return WindowInsets.CONSUMED;
            });
        }
        try {
            player=new WebView(this);
        } catch (RuntimeException e) {
            TextView info=new TextView(this);
            info.setText("此设备的系统 WebView 不可用，请启用系统 WebView 后重新打开StoryLite。");
            info.setPadding(48,140,48,48);info.setTextSize(18);frame.addView(info);return;
        }
        frame.addView(player,FrameLayout.LayoutParams.MATCH_PARENT,FrameLayout.LayoutParams.MATCH_PARENT);
        player.setBackgroundColor(Color.TRANSPARENT);
        player.setOverScrollMode(View.OVER_SCROLL_NEVER);
        player.setKeepScreenOn(true);
        WebSettings s=player.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setMediaPlaybackRequiresUserGesture(false);
        s.setBlockNetworkLoads(true);
        s.setAllowFileAccess(false);
        s.setAllowContentAccess(false);
        s.setAllowFileAccessFromFileURLs(false);
        s.setAllowUniversalAccessFromFileURLs(false);
        s.setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);
        s.setCacheMode(WebSettings.LOAD_NO_CACHE);
        s.setTextZoom(100);
        s.setSupportZoom(false);
        s.setGeolocationEnabled(false);
        docs=new Documents(this,player);
        player.addJavascriptInterface(docs,"StoryDevice");
        player.setWebViewClient(new WebViewClient(){
            @Override public WebResourceResponse shouldInterceptRequest(WebView v,WebResourceRequest req){
                return serve(req);
            }
            @Override public boolean shouldOverrideUrlLoading(WebView v,WebResourceRequest req){
                if(req.isForMainFrame() && "storylite:bars".equals(req.getUrl().toString()) && HOME.equals(v.getUrl())){
                    immersive=!immersive;bars();
                }
                return true;
            }
            @Override public void onPageFinished(WebView v,String url){
                if(HOME.equals(url))v.evaluateJavascript(
                    "document.getElementById('screen').onclick=()=>{location.href='storylite:bars'};",null);
            }
        });
        player.setWebChromeClient(new WebChromeClient());
        bars();
        player.loadUrl(HOME);
    }
    @Override protected void onActivityResult(int code,int result,android.content.Intent data){
        super.onActivityResult(code,result,data);
        if(docs!=null)docs.result(code,result,data);
    }
    private void bars(){
        View decor=getWindow().getDecorView();
        if(Build.VERSION.SDK_INT>=30){
            WindowInsetsController ctl=getWindow().getInsetsController();
            if(ctl!=null){
                ctl.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                if(immersive)ctl.hide(WindowInsets.Type.systemBars());else ctl.show(WindowInsets.Type.systemBars());
            }
            decor.requestApplyInsets();
        } else {
            decor.setSystemUiVisibility(immersive?View.SYSTEM_UI_FLAG_FULLSCREEN|View.SYSTEM_UI_FLAG_HIDE_NAVIGATION|
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY:View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR);
        }
    }
    @Override public void onWindowFocusChanged(boolean focus){
        super.onWindowFocusChanged(focus);if(focus)bars();
    }
    @Override protected void onSaveInstanceState(Bundle b){
        super.onSaveInstanceState(b);b.putBoolean("fullscreen",immersive);
    }
    @Override public void onBackPressed(){
        if(player==null){finish();return;}
        player.evaluateJavascript("(()=>{"+
            "const d=document.querySelector('dialog[open]');if(d){d.close();return true}"+
            "if(typeof view==='undefined')return false;if(view==='shelf'){$('closeShelf').click();return true}"+
            "if(view==='home'&&cat===0&&notice.hidden&&!hostDetail())return false;"+
            "function hostDetail(){return !$('homeBack').hidden}"+
            "if(view==='home'&&(cat===2||cat===3||cat===1&&!library[1]?.length)&&!hostDetail()&&notice.hidden){browse(0);return true}"+
            "(document.activeElement||document).dispatchEvent(new KeyboardEvent('keydown',{key:'Escape',bubbles:true}));"+
            "return true})()",handled->{if(!"true".equals(handled)&&!isFinishing())finish();});
    }
    @Override protected void onPause(){
        if(player!=null){player.onPause();player.setVisibility(View.INVISIBLE);}
        super.onPause();
    }
    @Override protected void onResume(){
        super.onResume();
        if(player!=null){player.setVisibility(View.VISIBLE);player.onResume();bars();}
    }
    @Override protected void onDestroy(){
        if(docs!=null)docs.close();
        if(player!=null){
            ((FrameLayout)player.getParent()).removeView(player);
            player.destroy();player=null;
        }
        super.onDestroy();
    }
    private static String mime(String name){
        switch(name.substring(name.lastIndexOf('.')+1)){
            case "html": return "text/html";
            case "js": return "application/javascript";
            case "css": return "text/css";
            case "webp": return "image/webp";
            case "jpg": return "image/jpeg";
            case "png": return "image/png";
            case "svg": return "image/svg+xml";
            case "mp3": return "audio/mpeg";
            case "ogg": return "audio/ogg";
            case "woff2": return "font/woff2";
            default: return "text/plain";
        }
    }
    private static WebResourceResponse error(int code,String reason){
        return new WebResourceResponse("text/plain","UTF-8",code,reason,Collections.emptyMap(),
            new ByteArrayInputStream(new byte[0]));
    }
    private WebResourceResponse serve(WebResourceRequest req){
        Uri u=req.getUrl();
        if(!"GET".equals(req.getMethod())||!u.toString().startsWith(ORIGIN))
            return error(403,"Forbidden");
        String path=u.getPath();
        if(path==null||path.length()<2||path.contains("..")||path.contains("\\")||path.contains("//"))
            return error(404,"Not Found");
        String name=path.substring(1),type=mime(name);
        if(name.startsWith("local/")||name.equals("picked.json"))return docs.serve(u);
        InputStream in=null;
        try {
            in=getAssets().open("theater/"+name,AssetManager.ACCESS_STREAMING);
            int size=in.available(),start=0,end=size-1;
            Map<String,String> headers=new HashMap<>();
            headers.put("Cache-Control","no-store");
            headers.put("X-Content-Type-Options","nosniff");
            boolean partial=false;
            if(type.startsWith("audio/")){
                headers.put("Accept-Ranges","bytes");
                for(Map.Entry<String,String> h:req.getRequestHeaders().entrySet()){
                    if(!h.getKey().equalsIgnoreCase("Range"))continue;
                    Matcher m=RANGE.matcher(h.getValue());
                    if(!m.matches())break;
                    if(m.group(1).isEmpty())start=Math.max(0,size-Integer.parseInt(m.group(2)));
                    else{
                        start=Integer.parseInt(m.group(1));
                        if(!m.group(2).isEmpty())end=Math.min(end,Integer.parseInt(m.group(2)));
                    }
                    if(start>end){in.close();return error(416,"Range Not Satisfiable");}
                    if(start>0&&in.skip(start)!=start)throw new IOException("seek");
                    headers.put("Content-Range","bytes "+start+"-"+end+"/"+size);
                    partial=true;
                    if(end<size-1)in=new Segment(in,end-start+1);
                    break;
                }
            }
            headers.put("Content-Length",String.valueOf(end-start+1));
            String encoding=(type.startsWith("text/")||type.equals("application/javascript"))?"UTF-8":null;
            return new WebResourceResponse(type,encoding,partial?206:200,partial?"Partial Content":"OK",headers,in);
        } catch(IOException|NumberFormatException ex){
            if(in!=null)try{in.close();}catch(IOException ignored){}
            return error(404,"Not Found");
        }
    }
    private static class Segment extends FilterInputStream {
        private int left;
        Segment(InputStream stream,int count){super(stream);left=count;}
        @Override public int available() throws IOException{return Math.min(left,in.available());}
        @Override public int read() throws IOException{
            if(left==0)return -1;
            int value=in.read();if(value!=-1)left--;return value;
        }
        @Override public int read(byte[] buf,int off,int len)throws IOException{
            if(left==0)return -1;
            int size=in.read(buf,off,Math.min(left,len));if(size>0)left-=size;return size;
        }
        @Override public long skip(long n)throws IOException{
            long size=in.skip(Math.min(n,left));left-=(int)size;return size;
        }
    }
}
