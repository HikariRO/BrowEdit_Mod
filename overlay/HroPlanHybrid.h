#pragma once
// Python receives only immutable numeric snapshots. No map objects or game
// resources cross the process boundary. A failed audit never edits the map.
#include "HroPlanRock.h"
#include <windows.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <random>
#include <thread>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <vector>
#include <string>

namespace hro_hybrid {
namespace fs=std::filesystem;
using Bytes=std::vector<unsigned char>;
template<class T> inline void append(Bytes& data,T value){
    const auto* p=reinterpret_cast<const unsigned char*>(&value);
    data.insert(data.end(),p,p+sizeof(value));
}
inline fs::path installation(){
    std::wstring name(32768,L'\0');
    DWORD n=GetModuleFileNameW(nullptr,name.data(),DWORD(name.size()));
    if(!n||n>=name.size())throw std::runtime_error("Ruta del ejecutable no disponible");
    name.resize(n);
    return fs::path(name).parent_path()/L"hybrid";
}
struct Temporary {
    fs::path path;
    Temporary(){
        auto base=fs::temp_directory_path();
        std::random_device random;
        for(int i=0;i<32;++i){
            auto candidate=base/("HRO_audit_"+std::to_string(random())+"_"+std::to_string(random()));
            if(fs::create_directory(candidate)){path=candidate;return;}
        }
        throw std::runtime_error("No se pudo crear directorio temporal");
    }
    ~Temporary(){std::error_code e;fs::remove_all(path,e);}
};
struct Handle {
    HANDLE value;
    ~Handle(){if(value&&value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
};
inline std::wstring quote(const fs::path& p){return L"\""+p.wstring()+L"\"";}
inline Bytes process(Bytes data,bool banks,std::size_t maxOutput){
    const auto root=installation();
    const auto exe=root/L"runtime"/L"python.exe",script=root/L"worker.py";
    if(!fs::is_regular_file(exe)||!fs::is_regular_file(script))
        throw std::runtime_error("Python no disponible");
    Temporary temp;
    auto input=temp.path/L"snapshot.bin",output=temp.path/L"result.bin";
    {
        std::ofstream f(input,std::ios::binary);
        f.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));
        if(!f)throw std::runtime_error("No se pudo escribir snapshot");
    }
    std::wstring command=quote(exe)+L" -I -B "+quote(script)+(banks?L" --banks ":L" ")+quote(input)+L" "+quote(output);
    STARTUPINFOW startup{};startup.cb=sizeof(startup);
    PROCESS_INFORMATION process{};
    if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                       nullptr,root.c_str(),&startup,&process))
        throw std::runtime_error("No se pudo iniciar Python incluido");
    Handle child{process.hProcess},thread{process.hThread};
    if(WaitForSingleObject(child.value,30000)!=WAIT_OBJECT_0){
        TerminateProcess(child.value,1);
        WaitForSingleObject(child.value,2000);
        throw std::runtime_error("Tiempo limite agotado");
    }
    DWORD code=1;
    if(!GetExitCodeProcess(child.value,&code)||code!=0||!fs::is_regular_file(output)||fs::file_size(output)>maxOutput)
        throw std::runtime_error("Respuesta Python invalida");
    std::ifstream f(output,std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());
}
inline std::string run(Bytes data){
    auto start=std::chrono::steady_clock::now();
    try{
        auto bytes=process(std::move(data),false,16384);
        std::string report(bytes.begin(),bytes.end());
        if(report.compare(0,9,"HROAUD01\n")!=0)throw std::runtime_error("Protocolo Python incompatible");
        auto millis=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
        return report.substr(9)+"Tiempo total Python (inicio, datos y auditoria): "+std::to_string(millis)+" ms";
    }catch(const std::exception&){return "Auditoria Python fallida o no disponible. El mapa C++ no se ha modificado.";}
}
struct BankResult {
    hro_rock::Banks banks;
    bool python=false;
    long long millis=0;
};
inline BankResult computeBanks(Bytes mask,int w,int h,int width){
    auto start=std::chrono::steady_clock::now();
    auto native=hro_rock::build(mask,w,h,width);
    try{
        Bytes input{'H','R','O','B','A','N','K','1'};
        append(input,std::uint32_t(w));append(input,std::uint32_t(h));append(input,std::uint32_t(width));
        input.insert(input.end(),mask.begin(),mask.end());
        auto reply=process(std::move(input),true,8+native.distance.size());
        if(reply.size()!=8+native.distance.size()||std::memcmp(reply.data(),"HROBANK1",8)!=0)
            throw std::runtime_error("Respuesta ladera invalida");
        std::vector<int> distances(reply.begin()+8,reply.end());
        // Experimental rollout: require bit-exact native parity before use.
        if(distances!=native.distance)throw std::runtime_error("Divergencia C++/Python");
        native.distance=std::move(distances);
        return {std::move(native),true,std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()};
    }catch(...){return {std::move(native),false,0};}
}
struct BankJob {
    Bytes mask;
    int w=0,h=0,width=0;
    std::future<BankResult> future;
    bool matches(const Bytes& data,int x,int y,int b)const{
        return w==x&&h==y&&width==b&&mask==data;
    }
};
inline BankJob& bankJob(){static BankJob j;return j;}
inline void scheduleBanks(Bytes mask,int w,int h,int width){
    MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);
    if(std::thread::hardware_concurrency()<2||!GlobalMemoryStatusEx(&memory)||
       memory.ullAvailPhys<256ULL*1024*1024)return;
    auto& j=bankJob();
    if(j.future.valid()){
        if(j.matches(mask,w,h,width)||j.future.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        j.future.get();
    }
    j.mask=mask;j.w=w;j.h=h;j.width=width;
    j.future=std::async(std::launch::async,[mask=std::move(mask),w,h,width]() mutable{
        return computeBanks(std::move(mask),w,h,width);
    });
}
inline BankResult takeBanks(const Bytes& mask,int w,int h,int width){
    auto& j=bankJob();
    if(j.matches(mask,w,h,width)&&j.future.valid()&&j.future.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        try{return j.future.get();}catch(...){/* Native fallback. */}
    }
    // Never block map creation waiting for Python.
    return {hro_rock::build(mask,w,h,width),false,0};
}
struct Job {
    std::future<std::string> future;
    unsigned long long id=0;
};
inline Job& job(){static Job j;return j;}
inline unsigned long long launch(Bytes data){
    MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);
    if(!GlobalMemoryStatusEx(&memory)||memory.ullAvailPhys<128ULL*1024*1024)return 0;
    auto& j=job();
    if(j.future.valid()){
        if(j.future.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return 0;
        j.future.get();
    }
    j.future=std::async(std::launch::async,[data=std::move(data)]() mutable {return run(std::move(data));});
    return ++j.id;
}
inline bool poll(unsigned long long id,std::string& value){
    auto& j=job();
    if(!id||j.id!=id||!j.future.valid())return false;
    if(j.future.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return false;
    try{value=j.future.get();}catch(...){value="Auditoria Python no disponible.";}
    return true;
}
}
