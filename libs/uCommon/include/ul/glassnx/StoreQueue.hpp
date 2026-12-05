#pragma once
#include <ul/glassnx/StoreCatalog.hpp>
#include <algorithm>
namespace ul::glassnx {
    constexpr std::size_t StoreMaxQueue=64;
    struct StoreQueueRow {StoreItem item;std::string status="Queued";};
    inline bool SameStoreItem(const StoreItem &a,const StoreItem &b){return a.id==b.id&&a.sha256==b.sha256;}
    inline std::string RestoreStoreStatus(const std::string &status,bool exists){
        if(status=="Verified"||status=="Saved (unchecked)")return exists?"Saved (unchecked)":"Queued";
        if(status=="Downloading")return "Interrupted";
        if(status=="Queued"||status=="Failed"||status=="Canceled"||status=="Interrupted"||status=="Paused")return status;
        return "Queued";
    }
    enum class StoreQueueFilter { All, Active, Queued, Finished, Errors };
    inline bool StoreQueueMatches(const std::string &status,StoreQueueFilter filter){
        switch(filter){
            case StoreQueueFilter::All:return true;
            case StoreQueueFilter::Active:return status=="Downloading";
            case StoreQueueFilter::Queued:return status=="Queued"||status=="Paused"||status=="Interrupted";
            case StoreQueueFilter::Finished:return status=="Verified"||status=="Saved (unchecked)";
            case StoreQueueFilter::Errors:return status=="Failed"||status=="Canceled";
        }
        return false;
    }
    inline std::vector<int> StoreQueueIndices(const std::vector<StoreQueueRow> &queue,StoreQueueFilter filter){
        std::vector<int> result;
        for(std::size_t i=0;i<queue.size();++i)if(StoreQueueMatches(queue[i].status,filter))result.push_back(static_cast<int>(i));
        return result;
    }
    inline int StoreQueueFocus(const std::vector<int> &indices,int current,int delta=0){
        if(indices.empty())return -1;
        const auto it=std::find(indices.begin(),indices.end(),current);
        const int pos=it==indices.end()?0:static_cast<int>(it-indices.begin());
        return indices[std::clamp(pos+delta,0,static_cast<int>(indices.size())-1)];
    }
    inline int NextStoreItem(const std::vector<StoreQueueRow> &queue){
        for(std::size_t i=0;i<queue.size();++i)if(queue[i].status=="Queued")return static_cast<int>(i);
        return -1;
    }
    inline bool StoreRetryable(const std::string &status){
        return status=="Paused"||status=="Interrupted"||status=="Failed"||status=="Canceled";
    }
    inline bool StorePrioritize(std::vector<StoreQueueRow> &queue,std::size_t index){
        if(index>=queue.size()||queue[index].status!="Queued")return false;
        const int first=NextStoreItem(queue);
        if(first<0||static_cast<std::size_t>(first)==index)return false;
        std::rotate(queue.begin()+first,queue.begin()+index,queue.begin()+index+1);
        return true;
    }
    inline std::size_t StoreRetryAll(std::vector<StoreQueueRow> &queue){
        std::size_t changed=0;
        for(auto &row:queue)if(StoreRetryable(row.status)){row.status="Queued";++changed;}
        return changed;
    }
    template<class Json>
    std::string EncodeStoreQueue(const std::vector<StoreQueueRow> &queue){
        Json items=Json::array();
        if(queue.size()>StoreMaxQueue)return {};
        for(const auto &q:queue){
            const auto &i=q.item;
            items.push_back(Json{{"id",i.id},{"name",i.name},{"type",i.type},{"version",i.version},
                {"description",i.description},{"sha256",i.sha256},{"url",i.url},{"artwork",i.artwork},
                {"bytes",i.bytes},{"status",q.status}});
        }
        return Json{{"version",1},{"name","GlassNX Downloads"},{"items",items}}.dump();
    }
    template<class Json,class Exists>
    bool DecodeStoreQueue(const std::string &body,std::vector<StoreQueueRow> &out,Exists exists){
        if(!StoreBoundedJson(body))return false;
        const auto j=Json::parse(body,nullptr,false);
        if(!j.is_object()||!j.contains("version")||j["version"]!=1||!j.contains("items")||
            !j["items"].is_array()||j["items"].size()>StoreMaxQueue)return false;
        std::vector<StoreQueueRow> result;
        for(const auto &entry:j["items"]){
            // Reuse the same validated item schema, including safe IDs, URL and hash.
            StoreCatalog c;std::string err;
            const Json single={{"version",1},{"name","Queue"},{"items",Json::array({entry})}};
            if(!ParseStoreCatalog<Json>(single.dump(),c,err)||c.items.size()!=1)return false;
            auto item=std::move(c.items.front());
            for(const auto &q:result)if(SameStoreItem(q.item,item))return false;
            if(!entry.contains("status")||!entry["status"].is_string())return false;
            auto status=RestoreStoreStatus(entry["status"].template get<std::string>(),exists(item));
            result.push_back({std::move(item),std::move(status)});
        }
        out=std::move(result);return true;
    }
}
