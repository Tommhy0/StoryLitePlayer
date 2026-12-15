package app.storylite.player;

import android.app.*;
import android.content.*;
import android.database.Cursor;
import android.net.Uri;
import android.os.*;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.webkit.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.concurrent.*;
import org.json.*;

/** System document grants only. The page sees opaque IDs, not content URIs. */
public final class Documents {
    static { System.loadLibrary("storyio"); }
    private static final int FILES=61,TREE=62,SAVE=63,MEMORY=64;
    private final Activity parent;
    private final WebView view;
    private final ExecutorService io=Executors.newSingleThreadExecutor();
    private final File storage;
    private volatile byte[] picked="[]".getBytes(StandardCharsets.UTF_8);
    private volatile String pending;
    private final Map<String,List<String>> catalogs=new LinkedHashMap<String,List<String>>(4,.75f,true){
        @Override protected boolean removeEldestEntry(Map.Entry<String,List<String>> e){return size()>4;}
    };
    public Documents(Activity host, WebView web){
        parent=host;view=web;storage=new File(host.getFilesDir(),"local");
        storage.mkdirs();
    }
    private void js(String text){
        view.post(()->{if(!parent.isDestroyed())view.evaluateJavascript(text,null);});
    }
    private void message(String text){js("report("+JSONObject.quote(text)+")");}
    @JavascriptInterface public boolean lowMemory(){
        ActivityManager m=(ActivityManager)parent.getSystemService(Context.ACTIVITY_SERVICE);
        ActivityManager.MemoryInfo info=new ActivityManager.MemoryInfo();
        m.getMemoryInfo(info);
        return m.isLowRamDevice()||info.totalMem<=2304L*1024*1024;
    }
    private void picking(int code,String text){
        js((code==MEMORY?"memoryReport(":"report(")+JSONObject.quote(text)+")");
    }
    @JavascriptInterface public void pick(boolean folder){ request(folder?TREE:FILES); }
    @JavascriptInterface public void pickMemorial(){ request(MEMORY); }
    private void request(int code){
        boolean folder=code!=FILES;
        parent.runOnUiThread(()->{
            Intent i=new Intent(folder?Intent.ACTION_OPEN_DOCUMENT_TREE:Intent.ACTION_OPEN_DOCUMENT);
            if(!folder)i.setType("*/*").addCategory(Intent.CATEGORY_OPENABLE).putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true);
            i.putExtra(Intent.EXTRA_LOCAL_ONLY,true);
            i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
            try{parent.startActivityForResult(i,code);}catch(Exception e){picking(code,"设备缺少系统文件选择器");}
        });
    }
    @JavascriptInterface public void exportStory(String name,String data){
        if(data.length()>48*1024*1024||pending!=null||!name.toLowerCase(Locale.ROOT).endsWith(".slstory"))return;
        pending=data;
        parent.runOnUiThread(()->{
            Intent i=new Intent(Intent.ACTION_CREATE_DOCUMENT).setType("application/octet-stream");
            i.addCategory(Intent.CATEGORY_OPENABLE).putExtra(Intent.EXTRA_TITLE,new File(name).getName());
            try{parent.startActivityForResult(i,SAVE);}catch(Exception e){pending=null;message("无法保存，请检查系统文件管理器");}
        });
    }
    public void result(int code,int result,Intent data){
        if(result!=Activity.RESULT_OK||data==null){pending=null;return;}
        final Uri uri=data.getData();
        if(code==SAVE){
            final String text=pending;pending=null;
            if(text==null||uri==null)return;
            io.execute(()->{
                try(OutputStream out=parent.getContentResolver().openOutputStream(uri,"wt")){
                    byte[] bytes=android.util.Base64.decode(text,android.util.Base64.DEFAULT);
                    if(bytes.length<8||bytes[0]!='S'||bytes[1]!='L'||bytes[2]!='S'||bytes[3]!='2')throw new IOException();
                    out.write(bytes);message("已保存 .slstory");
                }catch(Exception e){message("保存失败");}
            });return;
        }
        if(code!=TREE&&code!=FILES&&code!=MEMORY)return;
        picking(code,"正在读取本地目录…");
        io.execute(()->{
            try{
                final Catalog cat=new Catalog();
                if(code==TREE||code==MEMORY){
                    grant(uri);
                    String root=DocumentsContract.getTreeDocumentId(uri);
                    Uri doc=DocumentsContract.buildDocumentUriUsingTree(uri,root);
                    String name=info(doc,cat,true);
                    if(name==null)throw new IOException();
                    children(uri,root,name+"/",cat,0);
                }else{
                    ClipData clip=data.getClipData();
                    if(clip!=null){
                        for(int i=0;i<clip.getItemCount();i++){
                            Uri u=clip.getItemAt(i).getUri();grant(u);info(u,cat,false);
                        }
                    }else{grant(uri);info(uri,cat,false);}
                }
                if(cat.uris.isEmpty()){picking(code,"没有找到支持的本地文件");return;}
                try(DataOutputStream out=new DataOutputStream(new BufferedOutputStream(new FileOutputStream(new File(storage,cat.id))))){
                    for(String s:cat.uris)out.writeUTF(s);
                }
                picked=cat.items.toString().getBytes(StandardCharsets.UTF_8);
                js("NativeLibrary.receive("+(code==MEMORY)+")");
            }catch(Exception e){picking(code,"读取失败，请从本机存储重新选择文件或文件夹。");}
        });
    }
    private void grant(Uri u) throws IOException {
        if(u==null||!"content".equals(u.getScheme()))throw new IOException();
        parent.getContentResolver().takePersistableUriPermission(u,Intent.FLAG_GRANT_READ_URI_PERMISSION);
    }
    private static final class Catalog{
        final String id=UUID.randomUUID().toString();
        final List<String> uris=new ArrayList<>();
        final Set<String> seen=new HashSet<>();
        final JSONArray items=new JSONArray();
        void add(String name,String path,long size,Uri u)throws Exception{
            if(size<=0||name==null||name.contains("/")||name.contains("\\")||name.equals(".."))return;
            String lower=name.toLowerCase(Locale.ROOT);
            int dot=lower.lastIndexOf('.');
            if(dot<0||(!lower.endsWith(".atlas.txt")&&!lower.equals("zh-cn.yaml")&&!lower.equals("zh-cn.yml")&&!"|slstory|aap|aap2|json|jpg|jpeg|png|webp|ogg|mp3|wav|m4a|woff2|skel|moc3|atlas|".contains("|"+lower.substring(dot+1)+"|")))return;
            if(uris.size()>=50000)throw new IOException();
            items.put(new JSONObject().put("id",id+"-"+uris.size()).put("name",name).put("size",size).put("path",path));
            uris.add(u.toString());
        }
    }
    private String info(Uri uri,Catalog cat,boolean folder)throws Exception{
        try(Cursor c=parent.getContentResolver().query(uri,new String[]{Document.COLUMN_DISPLAY_NAME,Document.COLUMN_SIZE},null,null,null)){
            if(c==null||!c.moveToFirst())return null;
            String name=c.getString(0);
            if(!folder)cat.add(name,name,c.getLong(1),uri);
            return name;
        }
    }
    private void children(Uri tree,String id,String prefix,Catalog cat,int depth)throws Exception{
        if(depth>20||!cat.seen.add(id))return;
        Uri parentUri=DocumentsContract.buildChildDocumentsUriUsingTree(tree,id);
        String[] cols={Document.COLUMN_DOCUMENT_ID,Document.COLUMN_DISPLAY_NAME,Document.COLUMN_MIME_TYPE,Document.COLUMN_SIZE};
        try(Cursor c=parent.getContentResolver().query(parentUri,cols,null,null,null)){
            if(c==null)throw new IOException();
            while(c.moveToNext()){
                String key=c.getString(0),name=c.getString(1);
                if(Document.MIME_TYPE_DIR.equals(c.getString(2)))children(tree,key,prefix+name+"/",cat,depth+1);
                else cat.add(name,prefix+name,c.getLong(3),DocumentsContract.buildDocumentUriUsingTree(tree,key));
            }
        }
    }
    private synchronized String resolve(String token)throws IOException{
        if(!token.matches("[a-f0-9-]{36}-[0-9]{1,5}"))throw new IOException();
        String batch=token.substring(0,36);
        List<String> list=catalogs.get(batch);
        if(list==null){
            list=new ArrayList<>();
            try(DataInputStream input=new DataInputStream(new BufferedInputStream(new FileInputStream(new File(storage,batch))))){
                while(input.available()>0)list.add(input.readUTF());
            }
            catalogs.put(batch,list);
        }
        return list.get(Integer.parseInt(token.substring(37)));
    }
    public WebResourceResponse serve(Uri uri){
        try{
            if(uri.getPath().equals("/picked.json")){
                byte[] body=picked;picked=new byte[0];
                return new WebResourceResponse("application/json","utf-8",new ByteArrayInputStream(body));
            }
            List<String> p=uri.getPathSegments();
            if(p.size()!=5)throw new IOException();
            long offset=Long.parseLong(p.get(2)),len=Long.parseLong(p.get(3));
            String type=p.get(4);
            if(!type.matches("image/(jpeg|webp|png)|audio/(mpeg|ogg|wav|mp4)|font/woff2|application/(json|octet-stream)"))throw new IOException();
            Uri src=Uri.parse(resolve(p.get(1)));
            ParcelFileDescriptor file=parent.getContentResolver().openFileDescriptor(src,"r");
            if(file==null)throw new IOException();
            long size=file.getStatSize();
            if(offset<0||len<=0||offset>size||len>size-offset){file.close();throw new IOException();}
            InputStream stream=new Segment(file,offset,len);
            Map<String,String> headers=new HashMap<>();
            headers.put("Content-Length",Long.toString(len));
            headers.put("X-Content-Type-Options","nosniff");headers.put("Cache-Control","no-store");
            return new WebResourceResponse(type,null,200,"OK",headers,stream);
        }catch(Exception e){
            return new WebResourceResponse("text/plain","utf-8",404,"Missing",Collections.emptyMap(),new ByteArrayInputStream(new byte[0]));
        }
    }
    private static native long createReader(int fd,long offset,long size);
    private static native void destroyReader(long reader);
    private static native int readAt(long reader,byte[] dst,int start,int length);
    private static final class Segment extends InputStream{
        private final ParcelFileDescriptor file;
        private long reader,left;
        Segment(ParcelFileDescriptor input,long start,long length)throws IOException{
            file=input;left=length;reader=createReader(input.getFd(),start,length);
            if(reader==0){file.close();throw new IOException();}
        }
        public synchronized int read(byte[] data,int offset,int count)throws IOException{
            if(count==0)return 0;
            if(left==0)return -1;
            int n=readAt(reader,data,offset,(int)Math.min(left,count));
            if(n<=0)throw new IOException("document changed");
            left-=n;if(left==0)close();return n;
        }
        public int read()throws IOException{byte[] b=new byte[1];return read(b,0,1)<0?-1:b[0]&255;}
        public int available(){return (int)Math.min(Integer.MAX_VALUE,left);}
        public synchronized void close()throws IOException{if(reader!=0){destroyReader(reader);reader=0;file.close();}}
    }
    public void close(){io.shutdownNow();pending=null;}
}
