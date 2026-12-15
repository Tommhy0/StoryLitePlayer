// Standalone Windows console test. The output directory must not already contain any of the test files.
#include "data.h"
#include "io.h"
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
using namespace sl;
struct Trace {
    std::vector<std::string> result;
    bool read(Data& d,int id,bool last){
        if(!d.start(id,0))return false;
        for(int n=0;n<2000&&d.frame.kind!="end";++n){
            auto& f=d.frame;
            result.push_back(f.kind+f.text+f.speaker+f.screen+f.effect+f.transition+f.markup);
            for(auto& choice:f.choices)result.push_back(choice);
            int k=f.choices.empty()?-1:last?int(f.choices.size()-1):f.defaultChoice>=0?f.defaultChoice:0;
            if(!d.next(k))return false;
        }
        return d.frame.kind=="end";
    }
};
int wmain(int argc,wchar_t** argv){
    if(argc<3)return 2;
    auto out=fs::path(argv[1]);fs::create_directories(out);
    for(int i=2;i<argc;++i){
        auto file=fs::path(argv[i]);sl::mount({file.u8string()});
        Data d;d.scan();if(d.books.size()!=1)return 3;
        if(!d.compile(-1).empty()||!d.compile(1).empty())return 4;
        auto bytes=d.compile(0);
        if(file.filename().u8string().rfind("reject",0)==0){
            if(!bytes.empty())return 5;
            std::cout<<"expected rejection "<<file.filename().u8string()<<std::endl;continue;
        }
        if(bytes.empty())return 6;
        Trace aa;
        if(!aa.read(d,0,false)||!aa.read(d,0,true))return 7;
        auto path=out/(std::to_string(i-2)+".slstory");
        if(fs::exists(path))return 8;
        std::ofstream stream(path,std::ios::binary);stream.write((char*)bytes.data(),bytes.size());stream.close();
        if(!stream)return 9;
        sl::mount({path.u8string()});
        Data again;again.scan();Trace sls;
        if(again.books.size()!=1||!again.compile(0).empty()||!sls.read(again,0,false)||!sls.read(again,0,true)||aa.result!=sls.result)return 10;
        std::cout<<"passed "<<file.filename().u8string()<<" bytes "<<bytes.size()<<" frames + choices "<<sls.result.size()<<std::endl;
    }
    return 0;
}
