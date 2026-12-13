// A WebView may request very small chunks. Read ahead once per document slice,
// keep no JVM array pinned across blocking I/O, and never read past a story block.
#include <jni.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <new>
#include <algorithm>
struct Reader {
    int fd;
    int64_t offset, remaining;
    unsigned char data[64*1024];
    int start=0, end=0;
    int read(JNIEnv* j, jbyteArray out, int at, int count) {
        if(at<0 || count<0 || count>j->GetArrayLength(out)-at) return -1;
        if(start==end){
            if(remaining<=0)return -1;
            auto size=std::min<int64_t>(remaining,sizeof(data));
            ssize_t n;
            do {n=pread64(fd,data,size,offset);}while(n<0&&errno==EINTR);
            if(n<=0)return -1;
            offset+=n;remaining-=n;start=0;end=int(n);
        }
        int n=std::min(count,end-start);
        j->SetByteArrayRegion(out,at,n,reinterpret_cast<jbyte*>(data+start));
        start+=n;
        return n;
    }
};
extern "C" JNIEXPORT jlong JNICALL Java_app_storylite_player_Documents_createReader(
    JNIEnv*,jclass,jint fd,jlong off,jlong len){
    if(fd<0||off<0||len<=0||len>INT64_MAX-off)return 0;
    auto r=new(std::nothrow) Reader;
    if(!r)return 0;
    r->fd=fd;r->offset=off;r->remaining=len;
    return reinterpret_cast<jlong>(r);
}
extern "C" JNIEXPORT jint JNICALL Java_app_storylite_player_Documents_readAt(
    JNIEnv* env,jclass,jlong ptr,jbyteArray dst,jint start,jint length){
    return ptr?reinterpret_cast<Reader*>(ptr)->read(env,dst,start,length):-1;
}
extern "C" JNIEXPORT void JNICALL Java_app_storylite_player_Documents_destroyReader(JNIEnv*,jclass,jlong ptr){
    delete reinterpret_cast<Reader*>(ptr);
}
