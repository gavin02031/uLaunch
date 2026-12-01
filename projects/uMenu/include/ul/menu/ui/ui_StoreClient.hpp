#pragma once
#include <switch.h>
#include <atomic>
#include <string>
#include <ul/glassnx/StoreCatalog.hpp>
namespace ul::menu::store {
    bool LoadCatalog(ul::glassnx::StoreCatalog &out,std::string &error);
    std::string SavedSource();
    std::string DownloadPath(const ul::glassnx::StoreItem &item);
    class Job {
        Thread thread{};
        bool started=false,catalog=false;
        std::string url;
        ul::glassnx::StoreItem item;
        static void Run(void *arg);
        void Execute();
        bool Start();
    public:
        std::atomic<bool> cancel{false},done{false};
        std::atomic<u64> received{0},total{0};
        bool success=false;
        std::string message;
        Job()=default;
        Job(const Job&)=delete;
        Job& operator=(const Job&)=delete;
        ~Job(){Stop();}
        bool StartCatalog(const std::string &source);
        bool StartDownload(const ul::glassnx::StoreItem &entry);
        void Stop();
        void Join();
        bool IsCatalog()const{return catalog;}
    };
}
