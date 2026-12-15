#pragma once
#include <string>
#include <vector>
#include <cstdint>
namespace sl {
using Bytes=std::vector<unsigned char>;
using Strings=std::vector<std::string>;
Bytes read(const std::string& path, uint64_t offset=0,uint64_t count=0);
uint64_t size(const std::string& path);
Strings files();
std::string nameSortKey(const std::string& utf8);
Bytes localFile(const std::string& path,uint64_t limit=64*1024*1024);
void mount(const Strings& roots);
unsigned fileCount();
bool lowMemoryDevice();
std::string workDir();
std::string configPath();
std::string exportDir();
bool hasPicker();
void chooseFolder(bool memorial);
void chooseFiles();
#ifdef __ANDROID__
bool askSearch(const std::string& current);
#endif
void fullscreen();
void requestExit();
void trace(const std::string&);
#ifdef __ANDROID__
struct Document{std::string path,uri; uint64_t bytes;};
std::vector<Document> enumerateDocuments(const std::string& root);
int openDocument(const std::string& uri);
#endif
}
