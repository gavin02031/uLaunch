#pragma once
#include <switch.h>
#include <atomic>
#include <map>
#include <ul/glassnx/StoreUpdates.hpp>
#include <string>
#include <ul/glassnx/StoreQueue.hpp>
#include <ul/glassnx/StoreSources.hpp>
#include <ul/glassnx/Browser.hpp>
namespace ul::menu::store {
    bool LoadCatalog(ul::glassnx::StoreCatalog &out,std::string &error,int slot=0);
    std::string SavedSource(int slot=0);
    std::string BrowserBookmark(int slot);
    bool SaveBrowserBookmark(int slot,const std::string &url);
    std::vector<std::string> BrowserHistory();
    bool SaveBrowserHistory(const std::vector<std::string> &history);
    unsigned BrowserFilters();
    bool SaveBrowserFilters(unsigned flags);
    bool BrowserStrict();
    bool SaveBrowserStrict(bool strict);
    bool SaveBrowserSite(int slot,const std::string &url,int mode);
    bool BrowserRequest(std::string &url);
    bool ClearBrowserRequest();
    int ActiveSource();
    bool SaveActiveSource(int slot);
    std::string SourceLabel(int slot);
    std::string DownloadPath(const ul::glassnx::StoreItem &item);
    bool LoadQueue(std::vector<ul::glassnx::StoreQueueRow> &out);
    bool SaveQueue(const std::vector<ul::glassnx::StoreQueueRow> &queue);
    class Job {
        Thread thread{};
        bool started=false,catalog=false,artwork=false,queue_artwork=false,cache_only=false;
        bool update_scan=false;
        std::vector<std::pair<std::string,std::string>> scan_items;
        std::string url;
        int source_slot=0;
        ul::glassnx::StoreItem item;
        static void Run(void *arg);
        void Execute();
        bool Start();
    public:
        std::atomic<bool> cancel{false},done{false},rehashing{false};
        bool resumable=false;
        std::atomic<u64> received{0},total{0},network_received{0};
        bool success=false;
        std::string message,artwork_data;
        Job()=default;
        Job(const Job&)=delete;
        Job& operator=(const Job&)=delete;
        ~Job(){Stop();}
        std::map<std::string,ul::glassnx::StoreUpdateState> updates;
        bool StartUpdateScan(const ul::glassnx::StoreCatalog &source);
        bool IsUpdateScan()const{return update_scan;}
        bool StartCatalog(const std::string &source,int slot=0);
        bool StartArtwork(const std::string &source);
        bool StartQueueArtwork(const ul::glassnx::StoreItem &entry,bool local_only=false);
        bool StartDownload(const ul::glassnx::StoreItem &entry);
        void Stop();
        void Join();
        bool IsCatalog()const{return catalog;}
        bool IsArtwork()const{return artwork;}
        bool IsQueueArtwork()const{return queue_artwork;}
        bool IsCacheOnly()const{return cache_only;}
        std::string ArtworkKey()const{return item.sha256;}
        bool IsDownload()const{return !catalog&&!artwork&&!update_scan;}
    };
}
