#include "app.h"
#include "clickfx.h"
#include "draw.h"
#include "fx.h"
#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/bitmap.h>
#include <android/log.h>
#include <android/window.h>
#include <android/keycodes.h>
#include <EGL/egl.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <unordered_set>
#include <utility>

namespace sl {
namespace {
using Clock = std::chrono::steady_clock;
namespace fs = std::filesystem;
android_app* game = nullptr;
std::string home, library;
std::mutex inbox;
std::vector<std::pair<std::string, bool>> arrivals;
ALooper* loop = nullptr;
bool picker = false, full = true;
constexpr jint StoryTree = 1701, MemorialTree = 1702, StoryFiles = 1703;
constexpr jint SearchBox = 0x102041;
std::string searchInitial, searchResult;
bool searchReady = false;

// The Android main thread delivers picker results. Rendering, enumeration,
// texture loading and audio run on native threads, each with its own JNIEnv.
bool failed(JNIEnv* e) {
    if (!e->ExceptionCheck()) return false;
    e->ExceptionClear();
    return true;
}
struct Env {
    JNIEnv* env = nullptr;
    bool attached = false;
    Env() {
        auto vm = game->activity->vm;
        if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
            if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) { env = nullptr; return; }
            attached = true;
        }
        if (env->PushLocalFrame(48) != 0) { failed(env); env = nullptr; }
    }
    ~Env() {
        if (env) { failed(env); env->PopLocalFrame(nullptr); }
        if (attached) game->activity->vm->DetachCurrentThread();
    }
};
static void syncMotion(){
    Env frame;
    auto e=frame.env;
    if(!e)return;
    jclass animator=e->FindClass("android/animation/ValueAnimator");
    if(failed(e)||!animator)return;
    jmethodID enabled=e->GetStaticMethodID(animator,"areAnimatorsEnabled","()Z");
    if(failed(e)||!enabled)return;
    jboolean active=e->CallStaticBooleanMethod(animator,enabled);
    if(!failed(e))reducedMotion(!active);
}
struct Locals {
    JNIEnv* e;
    bool ok;
    explicit Locals(JNIEnv* e):e(e),ok(e->PushLocalFrame(16) == 0) {}
    ~Locals() { failed(e); if (ok) e->PopLocalFrame(nullptr); }
};
// Kept on the render thread. The attached JNI frame owns these references
// until shutdown, including across EGL surface recreation. draw.cpp caches
// the resulting glyphs in its atlas, so no Java objects are created per draw.
struct SystemText {
    Env owner;
    jobject bitmap = nullptr, paint = nullptr, canvas = nullptr;
    jcharArray letters = nullptr;
    jmethodID erase = nullptr, drawText = nullptr;
    AndroidBitmapInfo info{};
    bool ready = false;

    SystemText() {
        auto e = owner.env;
        if (!e) return;
        auto b = e->FindClass("android/graphics/Bitmap");
        auto cfg = e->FindClass("android/graphics/Bitmap$Config");
        auto p = e->FindClass("android/graphics/Paint");
        auto c = e->FindClass("android/graphics/Canvas");
        auto locale = e->FindClass("java/util/Locale");
        if (failed(e) || !b || !cfg || !p || !c || !locale) return;
        // ARGB_8888 is supported as a software Canvas target even on devices
        // without alpha-only Canvas support. Only alpha reaches the GL atlas.
        auto format = e->GetStaticObjectField(cfg,e->GetStaticFieldID(cfg,"ARGB_8888",
            "Landroid/graphics/Bitmap$Config;"));
        auto create = e->GetStaticMethodID(b,"createBitmap",
            "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;");
        bitmap = e->CallStaticObjectMethod(b,create,64,64,format);
        if (failed(e) || !bitmap || AndroidBitmap_getInfo(e,bitmap,&info) != ANDROID_BITMAP_RESULT_SUCCESS ||
            info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.width != 64 || info.height != 64) return;
        canvas = e->NewObject(c,e->GetMethodID(c,"<init>","(Landroid/graphics/Bitmap;)V"),bitmap);
        if (failed(e) || !canvas) return;
        paint = e->NewObject(p,e->GetMethodID(p,"<init>","(I)V"),1); // ANTI_ALIAS_FLAG
        if (failed(e) || !paint) return;
        e->CallVoidMethod(paint,e->GetMethodID(p,"setTextSize","(F)V"),40.f);
        e->CallVoidMethod(paint,e->GetMethodID(p,"setColor","(I)V"),-1);
        auto chinese = e->GetStaticObjectField(locale,e->GetStaticFieldID(locale,
            "SIMPLIFIED_CHINESE","Ljava/util/Locale;"));
        if (!failed(e) && chinese)
            e->CallVoidMethod(paint,e->GetMethodID(p,"setTextLocale","(Ljava/util/Locale;)V"),chinese);
        if (failed(e)) return;
        letters = e->NewCharArray(2);
        erase = e->GetMethodID(b,"eraseColor","(I)V");
        drawText = e->GetMethodID(c,"drawText","([CIIFFLandroid/graphics/Paint;)V");
        ready = !failed(e) && letters && erase && drawText;
    }
    bool glyph(int cp, unsigned char* alpha) {
        if (!ready) return false;
        auto e = owner.env;
        jchar chars[2] = {jchar(cp),0};
        int n = 1;
        if (cp >= 0x10000) {
            cp -= 0x10000;
            chars[0] = jchar(0xd800 + (cp >> 10));
            chars[1] = jchar(0xdc00 + (cp & 1023));
            n = 2;
        }
        e->SetCharArrayRegion(letters,0,n,chars);
        e->CallVoidMethod(bitmap,erase,0);
        if (failed(e)) return false;
        e->CallVoidMethod(canvas,drawText,letters,0,n,4.f,48.f,paint);
        if (failed(e)) return false;
        void* pixels = nullptr;
        if (AndroidBitmap_lockPixels(e,bitmap,&pixels) != ANDROID_BITMAP_RESULT_SUCCESS) {
            failed(e);
            return false;
        }
        for (unsigned y = 0; y < 64; ++y) {
            auto row = static_cast<const unsigned char*>(pixels) + y*info.stride;
            for (unsigned x = 0; x < 64; ++x) alpha[64*y+x] = row[4*x+3];
        }
        int r = AndroidBitmap_unlockPixels(e,bitmap);
        return !failed(e) && r == ANDROID_BITMAP_RESULT_SUCCESS;
    }
};
std::unique_ptr<SystemText> systemText;
jmethodID method(JNIEnv* e, const char* type, const char* name, const char* signature) {
    jclass cls = e->FindClass(type);
    return cls ? e->GetMethodID(cls, name, signature) : nullptr;
}
std::string text(JNIEnv* e, jstring s) {
    if (!s) return {};
    const char* p = e->GetStringUTFChars(s, nullptr);
    if (!p) return {};
    std::string ret(p);
    e->ReleaseStringUTFChars(s, p);
    return ret;
}
jobject resolver(JNIEnv* e, jobject activity) {
    auto get = method(e,"android/content/Context","getContentResolver","()Landroid/content/ContentResolver;");
    return e->CallObjectMethod(activity, get);
}
jobject uri(JNIEnv* e, const std::string& s) {
    auto cls = e->FindClass("android/net/Uri");
    return e->CallStaticObjectMethod(cls, e->GetStaticMethodID(cls,"parse",
        "(Ljava/lang/String;)Landroid/net/Uri;"), e->NewStringUTF(s.c_str()));
}
std::string asString(JNIEnv* e, jobject value, jmethodID toString) {
    if (!value) return {};
    return text(e, static_cast<jstring>(e->CallObjectMethod(value, toString)));
}
void JNICALL selected(JNIEnv* e, jobject activity, jint req, jint result, jobject intent) {
    if ((req != StoryTree && req != MemorialTree && req != StoryFiles) || result != -1 || !intent) return;
    auto cr = resolver(e, activity);
    if (failed(e) || !cr) return;
    auto persist = method(e,"android/content/ContentResolver","takePersistableUriPermission","(Landroid/net/Uri;I)V");
    auto stringify = method(e,"java/lang/Object","toString","()Ljava/lang/String;");
    auto data = e->CallObjectMethod(intent, method(e,"android/content/Intent","getData","()Landroid/net/Uri;"));
    if (failed(e)) return;
    auto clips = e->CallObjectMethod(intent, method(e,"android/content/Intent","getClipData","()Landroid/content/ClipData;"));
    if (failed(e)) return;
    int count = clips && req == StoryFiles ? e->CallIntMethod(clips,method(e,"android/content/ClipData","getItemCount","()I")) : 0;
    if (failed(e)) return;
    auto itemAt = method(e,"android/content/ClipData","getItemAt","(I)Landroid/content/ClipData$Item;");
    auto getUri = method(e,"android/content/ClipData$Item","getUri","()Landroid/net/Uri;");
    std::vector<std::string> results;
    for (int i=0; i<std::clamp(count,1,128); ++i) {
        Locals refs(e);
        if (!refs.ok) break;
        jobject root = data;
        if (count) {
            auto item = e->CallObjectMethod(clips,itemAt,i);
            if (failed(e) || !item) continue;
            root = e->CallObjectMethod(item,getUri);
        }
        if (failed(e) || !root) continue;
        auto s = asString(e,root,stringify);
        if (failed(e) || s.rfind("content://",0) != 0) continue;
        e->CallVoidMethod(cr,persist,root,1);
        if (failed(e)) trace("Document provider granted temporary access only");
        results.push_back(std::move(s));
    }
    std::lock_guard<std::mutex> guard(inbox);
    for(auto& s:results) arrivals.emplace_back(std::move(s), req == MemorialTree);
    if (loop) ALooper_wake(loop);
}

// Only touch Android views from the Activity thread. No global widget reference
// survives a cancellation, rotation or a dismissed keyboard.
void JNICALL searchDialog(JNIEnv* e,jobject activity) {
    Locals frame(e);
    if (!frame.ok) return;
    std::string value;
    { std::lock_guard<std::mutex> lock(inbox); value=searchInitial; }
    auto editClass=e->FindClass("android/widget/EditText");
    auto edit=e->NewObject(editClass,e->GetMethodID(editClass,"<init>","(Landroid/content/Context;)V"),activity);
    if (failed(e)||!edit) return;
    e->CallVoidMethod(edit,e->GetMethodID(editClass,"setId","(I)V"),SearchBox);
    e->CallVoidMethod(edit,e->GetMethodID(editClass,"setSingleLine","(Z)V"),JNI_TRUE);
    e->CallVoidMethod(edit,e->GetMethodID(editClass,"setImeOptions","(I)V"),0x12000006);
    e->CallVoidMethod(edit,e->GetMethodID(editClass,"setText","(Ljava/lang/CharSequence;)V"),e->NewStringUTF(value.c_str()));
    e->CallVoidMethod(edit,e->GetMethodID(editClass,"selectAll","()V"));
    if (failed(e)) return;
    auto b=e->FindClass("android/app/AlertDialog$Builder");
    auto builder=e->NewObject(b,e->GetMethodID(b,"<init>","(Landroid/content/Context;)V"),activity);
    if (failed(e)||!builder) return;
    e->CallObjectMethod(builder,e->GetMethodID(b,"setTitle","(Ljava/lang/CharSequence;)Landroid/app/AlertDialog$Builder;"),
        e->NewStringUTF("搜索姓名或编号"));
    e->CallObjectMethod(builder,e->GetMethodID(b,"setView","(Landroid/view/View;)Landroid/app/AlertDialog$Builder;"),edit);
    const char* button="(Ljava/lang/CharSequence;Landroid/content/DialogInterface$OnClickListener;)Landroid/app/AlertDialog$Builder;";
    e->CallObjectMethod(builder,e->GetMethodID(b,"setPositiveButton",button),e->NewStringUTF("搜索"),activity);
    e->CallObjectMethod(builder,e->GetMethodID(b,"setNegativeButton",button),e->NewStringUTF("取消"),nullptr);
    if (failed(e)) return;
    auto d=e->CallObjectMethod(builder,e->GetMethodID(b,"create","()Landroid/app/AlertDialog;"));
    if (failed(e)||!d) return;
    auto win=e->CallObjectMethod(d,method(e,"android/app/Dialog","getWindow","()Landroid/view/Window;"));
    if (!failed(e) && win) e->CallVoidMethod(win,method(e,"android/view/Window","setSoftInputMode","(I)V"),0x15);
    e->CallBooleanMethod(edit,e->GetMethodID(editClass,"requestFocus","()Z"));
    e->CallVoidMethod(d,method(e,"android/app/Dialog","show","()V"));
}
void JNICALL searchAccepted(JNIEnv* e,jobject,jobject dialog,jint which) {
    if(which!=-1||!dialog)return;
    auto ed=e->CallObjectMethod(dialog,method(e,"android/app/Dialog","findViewById","(I)Landroid/view/View;"),SearchBox);
    if(failed(e)||!ed)return;
    auto val=e->CallObjectMethod(ed,method(e,"android/widget/EditText","getText","()Landroid/text/Editable;"));
    if(failed(e)||!val)return;
    auto s=asString(e,val,method(e,"java/lang/Object","toString","()Ljava/lang/String;"));
    if(failed(e))return;
    std::lock_guard<std::mutex> lock(inbox);
    searchResult=std::move(s);searchReady=true;
    if(loop)ALooper_wake(loop);
}
void prepare() {
    auto* a = game->activity;
    home = a->internalDataPath ? a->internalDataPath : ".";
    std::string base = a->externalDataPath ? a->externalDataPath : home;
    Env scope;
    if (auto e = scope.env) {
        auto out = e->CallObjectMethod(a->clazz, method(e,"android/content/Context","getExternalFilesDir",
            "(Ljava/lang/String;)Ljava/io/File;"), nullptr);
        if (!failed(e) && out) {
            auto path = asString(e,out,method(e,"java/io/File","getAbsolutePath","()Ljava/lang/String;"));
            if (!path.empty()) base = path;
        }
        auto package = asString(e,a->clazz,method(e,"android/content/Context","getPackageName","()Ljava/lang/String;"));
        if (package == "app.storylite.cpp") {
            JNINativeMethod callback[]={
                {const_cast<char*>("onActivityResult"),const_cast<char*>("(IILandroid/content/Intent;)V"),reinterpret_cast<void*>(selected)},
                {const_cast<char*>("run"),const_cast<char*>("()V"),reinterpret_cast<void*>(searchDialog)},
                {const_cast<char*>("onClick"),const_cast<char*>("(Landroid/content/DialogInterface;I)V"),reinterpret_cast<void*>(searchAccepted)}
            };
            picker=e->RegisterNatives(e->GetObjectClass(a->clazz),callback,3)==JNI_OK;
            if (failed(e)) picker = false;
        }
    }
    library = base + "/Library";
    std::error_code ec;
    fs::create_directories(library + "/Memorial", ec);
    if (ec) trace("External library folder unavailable");
    const std::string font = home + "/AnthropicSans.ttf";
    auto asset = AAssetManager_open(a->assetManager,"AnthropicSans.ttf", AASSET_MODE_STREAMING);
    if (asset) {
        auto n = AAsset_getLength64(asset);
        if (n > 0 && fs::file_size(font, ec) != uint64_t(n)) {
            auto tmp = font + ".tmp";
            FILE* f = std::fopen(tmp.c_str(),"wb");
            if (f) {
                char chunk[16384];
                int bytes;
                while ((bytes = AAsset_read(asset,chunk,sizeof(chunk))) > 0) {
                    if (std::fwrite(chunk,1,bytes,f) != size_t(bytes)) break;
                    n -= bytes;
                }
                if (std::fclose(f) == 0 && !n) std::rename(tmp.c_str(),font.c_str());
            }
        }
        AAsset_close(asset);
    }
}
}

bool systemGlyph(int cp, unsigned char* alpha64) {
    if (!alpha64 || cp < 0 || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) return false;
    if (!systemText) systemText = std::make_unique<SystemText>();
    return systemText->glyph(cp,alpha64);
}
void trace(const std::string& msg) { __android_log_print(ANDROID_LOG_INFO,"StoryLite","%s",msg.c_str()); }
std::string workDir() { return home; }
std::string configPath() { return home + "/library.json"; }
void requestExit() { ANativeActivity_finish(game->activity); }
void fullscreen() {
    full = !full;
    ANativeActivity_setWindowFlags(game->activity, full ? AWINDOW_FLAG_FULLSCREEN : 0,
        full ? 0 : AWINDOW_FLAG_FULLSCREEN);
}
std::string exportDir(){return fs::path(library).parent_path().string()+"/Compiled";}
bool hasPicker(){return picker;}
std::string nameSortKey(const std::string& value) {
    Env owner;
    auto e=owner.env;
    if(!e)return value;
    auto locale=e->FindClass("java/util/Locale");
    auto cn=e->GetStaticObjectField(locale,e->GetStaticFieldID(locale,"CHINA","Ljava/util/Locale;"));
    auto cls=e->FindClass("java/text/Collator");
    auto factory=e->GetStaticMethodID(cls,"getInstance","(Ljava/util/Locale;)Ljava/text/Collator;");
    auto c=e->CallStaticObjectMethod(cls,factory,cn);
    if(failed(e)||!c)return value;
    auto key=e->CallObjectMethod(c,e->GetMethodID(cls,"getCollationKey","(Ljava/lang/String;)Ljava/text/CollationKey;"),
        e->NewStringUTF(value.c_str()));
    if(failed(e)||!key)return value;
    auto bytes=static_cast<jbyteArray>(e->CallObjectMethod(key,method(e,"java/text/CollationKey","toByteArray","()[B")));
    if(failed(e)||!bytes)return value;
    std::string ret(e->GetArrayLength(bytes),0);
    e->GetByteArrayRegion(bytes,0,ret.size(),reinterpret_cast<jbyte*>(ret.data()));
    return failed(e)?value:ret;
}
void chooseFolder(bool mem) {
    if (!picker) {
        directory(mem ? library + "/Memorial" : library, mem);
        return;
    }
    Env scope;
    auto e = scope.env;
    if (!e) return;
    auto cls = e->FindClass("android/content/Intent");
    auto intent = e->NewObject(cls, e->GetMethodID(cls,"<init>","(Ljava/lang/String;)V"),
        e->NewStringUTF("android.intent.action.OPEN_DOCUMENT_TREE"));
    // Read-only URI grant. Files remain in the folder chosen by the user.
    e->CallObjectMethod(intent,e->GetMethodID(cls,"addFlags","(I)Landroid/content/Intent;"),
        0x01 | 0x40 | 0x80);
    e->CallVoidMethod(game->activity->clazz, method(e,"android/app/Activity","startActivityForResult",
        "(Landroid/content/Intent;I)V"),intent,mem ? MemorialTree : StoryTree);
    if (failed(e)) trace("Unable to launch the system folder picker");
}

void chooseFiles() {
    if(!picker){directory(library);return;}
    Env scope;
    auto e=scope.env;
    if(!e)return;
    auto cls=e->FindClass("android/content/Intent");
    auto intent=e->NewObject(cls,e->GetMethodID(cls,"<init>","(Ljava/lang/String;)V"),
        e->NewStringUTF("android.intent.action.OPEN_DOCUMENT"));
    e->CallObjectMethod(intent,e->GetMethodID(cls,"setType","(Ljava/lang/String;)Landroid/content/Intent;"),e->NewStringUTF("*/*"));
    e->CallObjectMethod(intent,e->GetMethodID(cls,"addCategory","(Ljava/lang/String;)Landroid/content/Intent;"),
        e->NewStringUTF("android.intent.category.OPENABLE"));
    e->CallObjectMethod(intent,e->GetMethodID(cls,"putExtra","(Ljava/lang/String;Z)Landroid/content/Intent;"),
        e->NewStringUTF("android.intent.extra.ALLOW_MULTIPLE"),JNI_TRUE);
    e->CallObjectMethod(intent,e->GetMethodID(cls,"addFlags","(I)Landroid/content/Intent;"),0x01|0x40);
    e->CallVoidMethod(game->activity->clazz,method(e,"android/app/Activity","startActivityForResult",
        "(Landroid/content/Intent;I)V"),intent,StoryFiles);
    if(failed(e))trace("Unable to launch the system file picker");
}
bool askSearch(const std::string& current) {
    if(!picker)return false;
    Env scope;
    auto e=scope.env;
    if(!e)return false;
    { std::lock_guard<std::mutex> lock(inbox); searchInitial=current; }
    auto activity=game->activity->clazz;
    e->CallVoidMethod(activity,method(e,"android/app/Activity","runOnUiThread","(Ljava/lang/Runnable;)V"),activity);
    return !failed(e);
}

int openDocument(const std::string& location) {
    Env scope;
    auto e = scope.env;
    if (!e) return -1;
    auto cr = resolver(e,game->activity->clazz);
    auto fd = e->CallObjectMethod(cr, method(e,"android/content/ContentResolver","openFileDescriptor",
        "(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;"),
        uri(e,location),e->NewStringUTF("r"));
    if (failed(e) || !fd) return -1;
    int result = e->CallIntMethod(fd,method(e,"android/os/ParcelFileDescriptor","detachFd","()I"));
    return failed(e) ? -1 : result;
}

std::vector<Document> enumerateDocuments(const std::string& root) {
    std::vector<Document> files;
    Env scope;
    auto e = scope.env;
    if (!e) return files;
    auto cr = resolver(e,game->activity->clazz);
    auto tree = uri(e,root);
    auto dc = e->FindClass("android/provider/DocumentsContract");
    auto getTree = e->GetStaticMethodID(dc,"getTreeDocumentId","(Landroid/net/Uri;)Ljava/lang/String;");
    const char* form = "(Landroid/net/Uri;Ljava/lang/String;)Landroid/net/Uri;";
    auto children = e->GetStaticMethodID(dc,"buildChildDocumentsUriUsingTree",form);
    auto document = e->GetStaticMethodID(dc,"buildDocumentUriUsingTree",form);
    auto query = method(e,"android/content/ContentResolver","query",
        "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;");
    auto cursor = e->FindClass("android/database/Cursor");
    auto more = e->GetMethodID(cursor,"moveToNext","()Z");
    auto stringAt = e->GetMethodID(cursor,"getString","(I)Ljava/lang/String;");
    auto longAt = e->GetMethodID(cursor,"getLong","(I)J");
    auto close = e->GetMethodID(cursor,"close","()V");
    auto stringify = method(e,"java/lang/Object","toString","()Ljava/lang/String;");
    bool isTree=e->CallStaticBooleanMethod(dc,e->GetStaticMethodID(dc,"isTreeUri","(Landroid/net/Uri;)Z"),tree);
    if(failed(e))return files;
    if(!isTree) {
        auto cols=e->NewObjectArray(2,e->FindClass("java/lang/String"),nullptr);
        e->SetObjectArrayElement(cols,0,e->NewStringUTF("_display_name"));
        e->SetObjectArrayElement(cols,1,e->NewStringUTF("_size"));
        auto c=e->CallObjectMethod(cr,query,tree,cols,nullptr,nullptr,nullptr);
        if(failed(e)||!c)return files;
        if(e->CallBooleanMethod(c,more)){
            auto name=text(e,static_cast<jstring>(e->CallObjectMethod(c,stringAt,0)));
            jlong bytes=failed(e)?0:e->CallLongMethod(c,longAt,1);
            if(!failed(e)&&bytes>0&&!name.empty()&&name.size()<=1024&&name[0]!='.'&&name.find_first_of("/\\")==std::string::npos)
                files.push_back({name,root,uint64_t(bytes)});
        }
        failed(e);e->CallVoidMethod(c,close);
        return files;
    }
    auto columns = e->NewObjectArray(4,e->FindClass("java/lang/String"),nullptr);
    const char* fields[] = {"document_id","_display_name","mime_type","_size"};
    for (int i=0;i<4;++i) e->SetObjectArrayElement(columns,i,e->NewStringUTF(fields[i]));
    auto top = static_cast<jstring>(e->CallStaticObjectMethod(dc,getTree,tree));
    if (failed(e) || !top) return files;
    struct Folder { std::string id,prefix; int depth; };
    std::vector<Folder> stack{{text(e,top),{},0}};
    std::unordered_set<std::string> seen;
    while (!stack.empty() && files.size()<250000 && seen.size()<25000) {
        auto folder = std::move(stack.back());
        stack.pop_back();
        if (folder.depth > 20 || !seen.insert(folder.id).second) continue;
        Locals refs(e);
        if (!refs.ok) break;
        auto uri = e->CallStaticObjectMethod(dc,children,tree,e->NewStringUTF(folder.id.c_str()));
        if (failed(e) || !uri) continue;
        auto c = e->CallObjectMethod(cr,query,uri,columns,nullptr,nullptr,nullptr);
        if (failed(e) || !c) continue;
        while (files.size()<250000 && e->CallBooleanMethod(c,more)) {
            Locals row(e);
            if (!row.ok) break;
            auto id = static_cast<jstring>(e->CallObjectMethod(c,stringAt,0));
            if (failed(e) || !id) continue;
            auto name = text(e,static_cast<jstring>(e->CallObjectMethod(c,stringAt,1)));
            if (failed(e) || name.empty() || name.front()=='.' || name.find_first_of("/\\")!=std::string::npos) continue;
            auto type = text(e,static_cast<jstring>(e->CallObjectMethod(c,stringAt,2)));
            if (failed(e)) continue;
            auto path = folder.prefix + name;
            if (path.size()>4096) continue;
            if (type == "vnd.android.document/directory") {
                if (stack.size()<25000) stack.push_back({text(e,id),path+"/",folder.depth+1});
                continue;
            }
            jlong bytes = e->CallLongMethod(c,longAt,3);
            if (failed(e) || bytes <= 0) continue;
            auto item = e->CallStaticObjectMethod(dc,document,tree,id);
            if (failed(e) || !item) continue;
            auto url = asString(e,item,stringify);
            if (!failed(e) && !url.empty()) files.push_back({std::move(path),std::move(url),uint64_t(bytes)});
        }
        failed(e);
        e->CallVoidMethod(c,close);
    }
    return files;
}

namespace {
struct Player {
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    bool initialised = false, graphics = false, resumed = false, focused = false;
    int finger = -1, width = 1, height = 1, delay = 0;
    Clock::time_point last{}, due{};
    void cancel() {
        if (finger >= 0 && graphics) pointer(3,0,0);
        finger = -1;
    }
    void drop() {
        cancel();
        if (graphics) {
            if (initialised) surfaceLost();
            endGL();
            graphics = false;
        }
        if (display != EGL_NO_DISPLAY) {
            eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
            if (surface != EGL_NO_SURFACE) eglDestroySurface(display,surface);
            if (context != EGL_NO_CONTEXT) eglDestroyContext(display,context);
            eglTerminate(display);
        }
        display = EGL_NO_DISPLAY;
        context = EGL_NO_CONTEXT;
        surface = EGL_NO_SURFACE;
    }
    void resize() {
        if (!graphics) return;
        eglQuerySurface(display,surface,EGL_WIDTH,&width);
        eglQuerySurface(display,surface,EGL_HEIGHT,&height);
        width = std::max(1,width);
        height = std::max(1,height);
        invalidate();
    }
    bool open() {
        if (!game->window) return false;
        if (graphics) drop();
        display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (display == EGL_NO_DISPLAY || !eglInitialize(display,nullptr,nullptr)) return false;
        // Prefer a GLES 3 surface for the full effect. Keep the ES 2 UI path for older GPUs.
        constexpr EGLint es3Bit = 0x0040; // EGL_OPENGL_ES3_BIT_KHR
        EGLint attrs[] = { EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,es3Bit,
            EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,0,EGL_STENCIL_SIZE,0,EGL_NONE };
        EGLConfig config{};
        EGLint count=0,format=0;
        for(int version : {3,2}){
            attrs[3]=version==3?es3Bit:EGL_OPENGL_ES2_BIT;
            if(!eglChooseConfig(display,attrs,&config,1,&count)||!count)continue;
            const EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,version,EGL_NONE};
            context=eglCreateContext(display,config,EGL_NO_CONTEXT,ctx);
            if(context!=EGL_NO_CONTEXT)break;
            eglGetError();
        }
        if(context==EGL_NO_CONTEXT)return false;
        eglGetConfigAttrib(display,config,EGL_NATIVE_VISUAL_ID,&format);
        ANativeWindow_setBuffersGeometry(game->window,0,0,format);
        surface = eglCreateWindowSurface(display,config,game->window,nullptr);
        if (surface == EGL_NO_SURFACE ||
            !eglMakeCurrent(display,surface,surface,context)) return false;
        eglSwapInterval(display,1);
        initGL();
        graphics = true;
        resize();
        if (!initialised) { init({library}); initialised = true; }
        else surfaceRestored();
        update();
        return true;
    }
    void update() {
        if (!initialised) return;
        if (!focused || !resumed || !graphics) cancel();
        pause(!focused || !resumed || !graphics);
        last = Clock::now();
        invalidate();
    }
    void window() {
        if (!open()) {
            trace("Could not initialise the EGL window");
            drop();
            requestExit();
        }
    }
    static void command(android_app* app, int32_t cmd) {
        auto& p = *static_cast<Player*>(app->userData);
        switch(cmd) {
        case APP_CMD_INIT_WINDOW: p.window(); break;
        case APP_CMD_TERM_WINDOW: p.drop(); p.update(); break;
        case APP_CMD_RESUME: p.resumed = true; p.update(); break;
        case APP_CMD_PAUSE: p.resumed = false; p.update(); break;
        case APP_CMD_GAINED_FOCUS: syncMotion(); p.focused = true; p.update(); break;
        case APP_CMD_LOST_FOCUS: p.focused = false; p.update(); break;
        case APP_CMD_WINDOW_RESIZED: case APP_CMD_CONFIG_CHANGED:
        case APP_CMD_WINDOW_REDRAW_NEEDED: case APP_CMD_CONTENT_RECT_CHANGED: p.resize(); break;
        case APP_CMD_LOW_MEMORY: if (p.graphics) {clickfx::enable(false);clearPortraits();clearImages();invalidate();} break;
        }
    }
    static int32_t input(android_app* app, AInputEvent* event) {
        auto& p = *static_cast<Player*>(app->userData);
        if (!p.graphics || !p.resumed) return 0;
        if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_KEY) {
            int k = AKeyEvent_getKeyCode(event), c = 0;
            if (k == AKEYCODE_BACK || k == AKEYCODE_ESCAPE) c = 27;
            else if (k == AKEYCODE_DPAD_LEFT) c = 256;
            else if (k == AKEYCODE_DPAD_RIGHT) c = 257;
            else if (k == AKEYCODE_DEL) c=8;
            else if (k == AKEYCODE_ENTER || k == AKEYCODE_DPAD_CENTER) c=13;
            else if (k == AKEYCODE_SPACE) c=32;
            else if (k>=AKEYCODE_0 && k<=AKEYCODE_9) c='0'+k-AKEYCODE_0;
            else if (k>=AKEYCODE_A && k<=AKEYCODE_Z) c='A'+k-AKEYCODE_A;
            if (!c) return 0;
            if (AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN && !AKeyEvent_getRepeatCount(event)) {
                if(typing()&&c>=32&&c<127)inputText(std::string(1,(char)c));else key(c);
            }
            return 1;
        }
        if (AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION) return 0;
        int raw = AMotionEvent_getAction(event), action = raw & AMOTION_EVENT_ACTION_MASK;
        size_t index = (raw & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
        auto count = AMotionEvent_getPointerCount(event);
        if (action == AMOTION_EVENT_ACTION_CANCEL) { p.cancel();return 1; }
        if (index >= count) return 0;
        if (action == AMOTION_EVENT_ACTION_SCROLL) {
            wheel(-AMotionEvent_getAxisValue(event,AMOTION_EVENT_AXIS_VSCROLL,0)*112.f);return 1;
        }
        int type;
        if (action == AMOTION_EVENT_ACTION_DOWN) {
            p.finger = AMotionEvent_getPointerId(event,index);
            type = 0;
        } else if (action == AMOTION_EVENT_ACTION_MOVE) {
            for (index=0; index<count && AMotionEvent_getPointerId(event,index)!=p.finger; ++index) {}
            if (index == count) return 1;
            type = 1;
        } else if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_POINTER_UP) {
            if (AMotionEvent_getPointerId(event,index)!=p.finger) return 1;
            type = 2;
            p.finger = -1;
        } else if (action == AMOTION_EVENT_ACTION_HOVER_MOVE) type = 4;
        else return 1;
        pointer(type,AMotionEvent_getX(event,index)*W/p.width,AMotionEvent_getY(event,index)*H/p.height);
        return 1;
    }
    bool visible() const { return graphics && resumed; }
    int timeout() const {
        if (!visible()) return -1;
        if ((dirty && (delay<0||delay>33||!focused)) || delay == 0) return 0;
        if (delay < 0 || !focused) return -1;
        auto wait = std::chrono::ceil<std::chrono::milliseconds>(due - Clock::now()).count();
        return std::max(0,int(wait));
    }
    void render() {
        if (!visible()) return;
        std::vector<std::pair<std::string,bool>> received;
        { std::lock_guard<std::mutex> guard(inbox);
          received.swap(arrivals);
          if(searchReady){replaceSearch(searchResult);searchReady=false;searchResult.clear();}
        }
        Strings story,mem;
        for (const auto& item : received) (item.second?mem:story).push_back(item.first);
        if(!story.empty())directories(story);
        if(!mem.empty())directories(mem,true);
        if (timeout() != 0) return;
        auto now = Clock::now();
        auto dt = std::chrono::duration<float>(now-last).count();
        last = now;
        beginGL(width,height);
        delay = draw(std::clamp(dt,0.f,.1f));
        presentGL();
        auto period = std::chrono::microseconds(delay==16?16667:delay==33?33333:std::max(delay,0)*1000);
        due += period;
        if (due <= now || due > now+period) due=now+period;
        if (!eglSwapBuffers(display,surface)) {
            auto err = eglGetError();
            drop();
            if (err == EGL_CONTEXT_LOST && game->window) window();
        }
    }
};
}

void runAndroid(android_app* app) {
    game = app;
    picker = false;
    full = true;
    { std::lock_guard<std::mutex> guard(inbox); loop = game->looper; }
    prepare();
    ANativeActivity_setWindowFlags(app->activity,AWINDOW_FLAG_FULLSCREEN | AWINDOW_FLAG_KEEP_SCREEN_ON,0);
    Player player;
    app->userData = &player;
    app->onAppCmd = Player::command;
    app->onInputEvent = Player::input;
    while (!app->destroyRequested) {
        android_poll_source* source = nullptr;
        int id = ALooper_pollOnce(player.timeout(),nullptr,nullptr,reinterpret_cast<void**>(&source));
        if (id >= 0 && source) source->process(app,source);
        if (app->destroyRequested) break;
        player.render();
    }
    if (player.initialised) { stop(); player.initialised = false; }
    player.drop();
    systemText.reset();
    eglReleaseThread();
    { std::lock_guard<std::mutex> guard(inbox); loop = nullptr; arrivals.clear();searchReady=false;searchResult.clear();searchInitial.clear(); }
    game = nullptr;
}
}

extern "C" void android_main(android_app* app) { sl::runAndroid(app); }
