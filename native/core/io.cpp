#include "io.h"
#include <filesystem>
#include <mutex>
#include <unordered_map>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#ifdef __ANDROID__
#include <unistd.h>
#elif defined(_WIN32)
#include <windows.h>
#endif
namespace sl {
namespace fs=std::filesystem;
struct Record {std::string location; uint64_t len=0;};
using Index=std::unordered_map<std::string,Record>;
#ifdef _WIN32
std::string nameSortKey(const std::string& value) {
 int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.c_str(),-1,nullptr,0);
 if(count<1)return value;
 std::wstring name(count,L'\0');
 MultiByteToWideChar(CP_UTF8,0,value.c_str(),-1,name.data(),count);
 auto flags=LCMAP_SORTKEY|NORM_IGNORECASE;
 int bytes=LCMapStringEx(L"zh-CN",flags,name.c_str(),-1,nullptr,0,nullptr,nullptr,0);
 if(bytes<=0)return value;
 std::vector<wchar_t> key((bytes+1)/2);
 if(!LCMapStringEx(L"zh-CN",flags,name.c_str(),-1,key.data(),bytes,nullptr,nullptr,0))return value;
 return std::string(reinterpret_cast<const char*>(key.data()),bytes);
}
#endif
bool lowMemoryDevice() {
 constexpr uint64_t threshold=2ULL*1024*1024*1024;
#ifdef _WIN32
 MEMORYSTATUSEX info{};
 info.dwLength=sizeof(info);
 return GlobalMemoryStatusEx(&info)&&info.ullTotalPhys>0&&info.ullTotalPhys<=threshold;
#elif defined(__ANDROID__)
 long pages=sysconf(_SC_PHYS_PAGES),pageSize=sysconf(_SC_PAGESIZE);
 return pages>0&&pageSize>0&&uint64_t(pages)*uint64_t(pageSize)<=threshold;
#else
 return false;
#endif
}
static Index table;
static std::mutex lock;
static std::atomic<unsigned> scanned{0};
unsigned fileCount(){return scanned.load();}
static bool allowed(const std::string& path) {
 auto p=path.rfind('.');
 if(p==std::string::npos||path.size()>4096||path.size()-p>12)return false;
 std::string s=path.substr(p);
 for(auto& c:s)if(c>='A'&&c<='Z')c+=32;
 static const std::string ext=" .slstory .json .aap .aap2 .ogg .opus .mp3 .flac .wav .m4a .jpg .jpeg .png .bmp .webp .skel .atlas .txt .yaml .yml .bytes .bin .ttf ";
 return ext.find(" "+s+" ")!=std::string::npos;
}
void mount(const Strings& roots){
 scanned=0;
 Index index;
 for(auto root:roots){
  if(root.empty())continue;
  bool mem=root.compare(0,4,"mem:")==0;
  if(mem)root.erase(0,4);
  auto add=[&](std::string key,const std::string& where,uint64_t bytes){
   if(!allowed(key)||index.size()>=250000)return;
   if(mem)key="memorial/"+key;
   index[std::move(key)]={where,bytes};scanned=(unsigned)index.size();
  };
#ifdef __ANDROID__
  if(root.find("content://")==0){
   for(auto& d:enumerateDocuments(root))add(d.path,d.uri,d.bytes);
   continue;
  }
#endif
  std::error_code e;
  fs::path p=fs::u8path(root).lexically_normal();
  if(fs::is_regular_file(p,e)){auto n=fs::file_size(p,e);if(!e)add(p.filename().u8string(),p.u8string(),n);continue;}
  auto it=fs::recursive_directory_iterator(p,fs::directory_options::skip_permission_denied,e);
  for(;!e&&it!=fs::recursive_directory_iterator();it.increment(e)){
   const auto& f=*it;std::error_code ec;
   if(f.is_symlink(ec)||it.depth()>20||f.path().filename().u8string().rfind(".",0)==0){it.disable_recursion_pending(); continue;}
   if(!f.is_regular_file(ec))continue;
   auto n=f.file_size(ec);
   if(!ec)add(f.path().lexically_relative(p).generic_u8string(),f.path().u8string(),n);
  }
 }
 std::lock_guard<std::mutex> guard(lock);table.swap(index);
}
Strings files(){
 Strings out;
 {std::lock_guard<std::mutex> guard(lock);out.reserve(table.size());for(auto& it:table)out.push_back(it.first);}
 std::sort(out.begin(),out.end());return out;
}
static Record findFile(const std::string& path,uint64_t& start){
 std::string name=path;
 bool embedded=path.rfind("@sls:",0)==0;
 uint64_t len=0;start=0;
 if(embedded){
  const char* q=path.c_str()+5;
  auto number=[&](uint64_t& x){
   if(*q<'0'||*q>'9')return false;
   while(*q>='0'&&*q<='9'){if(x>0xfffffffffffffULL)return false;x=x*10+(*q++-'0');}
   return *q++==':';
  };
  if(!number(start)||!number(len))return {};
  auto end=std::strrchr(q,':');if(!end||end==q)return {};
  name.assign(q,end-q);
 }
 std::lock_guard<std::mutex> guard(lock);
 auto it=table.find(name);if(it==table.end())return {};
 Record r=it->second;
 if(embedded){if(start>r.len||len>r.len-start)return {};r.len=len;}
 return r;
}
uint64_t size(const std::string& path){uint64_t pos;return findFile(path,pos).len;}
static Bytes load(const Record& r,uint64_t pos,uint64_t n){
 if(!n||n>128*1024*1024||pos>0x7fffffffffffffffULL)return {};
 Bytes b((size_t)n);
#ifdef __ANDROID__
 if(r.location.rfind("content://",0)==0){
  int fd=openDocument(r.location);if(fd<0)return {};
  size_t i=0;while(i<b.size()){auto got=pread64(fd,b.data()+i,b.size()-i,pos+i);if(got<=0)break;i+=(size_t)got;}
  close(fd);if(i!=n)return {};return b;
 }
#endif
#ifdef _WIN32
 FILE* f=_wfopen(fs::u8path(r.location).c_str(),L"rb");
 if(!f)return {};
 bool ok=!_fseeki64(f,pos,SEEK_SET);
#else
 FILE* f=fopen(r.location.c_str(),"rb");if(!f)return {};
 bool ok=!fseeko64(f,pos,SEEK_SET);
#endif
 ok=ok&&fread(b.data(),1,b.size(),f)==b.size();fclose(f);
 if(!ok)return {};return b;
}
Bytes localFile(const std::string& path,uint64_t limit){
 std::error_code e;auto n=fs::file_size(fs::u8path(path),e);
 if(e||!n||n>limit)return {};return load({path,n},0,n);
}
Bytes read(const std::string& path,uint64_t offset,uint64_t count){
 uint64_t start;Record r=findFile(path,start);
 if(offset>=r.len)return {};
 return load(r,start+offset,count?std::min(count,r.len-offset):r.len-offset);
}
}
