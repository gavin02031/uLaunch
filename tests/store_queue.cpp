#include <json.hpp>
#include <ul/glassnx/StoreQueue.hpp>
#include <cassert>
using namespace ul::glassnx;
using Json=nlohmann::json;
int main(){
    StoreItem item;item.id="demo";item.name="Demo";item.type="homebrew";item.version="1";item.url="https://example.org/demo";item.sha256=std::string(64,'a');item.bytes=32;
    std::vector<StoreQueueRow> q{{item,"Downloading"}},out;
    assert(DecodeStoreQueue<Json>(EncodeStoreQueue<Json>(q),out,[](const auto&){return false;}));
    assert(out.size()==1&&out[0].status=="Interrupted"&&NextStoreItem(out)==-1);
    q[0].status="Verified";
    assert(DecodeStoreQueue<Json>(EncodeStoreQueue<Json>(q),out,[](const auto&){return true;}));
    assert(out[0].status=="Saved (unchecked)");
    assert(DecodeStoreQueue<Json>(EncodeStoreQueue<Json>(q),out,[](const auto&){return false;}));
    assert(out[0].status=="Queued"&&NextStoreItem(out)==0);
    q.push_back(q.front());assert(!DecodeStoreQueue<Json>(EncodeStoreQueue<Json>(q),out,[](const auto&){return false;}));
    assert(!DecodeStoreQueue<Json>("{}",out,[](const auto&){return false;}));
    q.resize(65);assert(EncodeStoreQueue<Json>(q).empty());
    auto a=item,b=item,c=item;a.id="a";b.id="b";c.id="c";
    std::vector<StoreQueueRow> order{{a,"Verified"},{b,"Queued"},{c,"Queued"}};
    assert(StorePrioritize(order,2)&&order[0].item.id=="a"&&order[1].item.id=="c"&&NextStoreItem(order)==1);
    assert(!StorePrioritize(order,0)&&!StorePrioritize(order,1)&&!StorePrioritize(order,3));
    order[1].status="Interrupted";order[2].status="Paused";
    assert(StoreRetryAll(order)==2&&order[0].status=="Verified"&&NextStoreItem(order)==1);
    assert(StoreRetryAll(order)==0);
    assert(!StoreRetryable("Verified")&&!StoreRetryable("Downloading"));

    {
        using namespace ul::glassnx;
        std::vector<StoreQueueRow> rows(8);
        const char *states[]={"Queued","Downloading","Verified","Paused","Failed","Saved (unchecked)","Interrupted","Canceled"};
        for(int i=0;i<8;++i)rows[i].status=states[i];
        assert((StoreQueueIndices(rows,StoreQueueFilter::Queued)==std::vector<int>{0,3,6}));
        assert((StoreQueueIndices(rows,StoreQueueFilter::Finished)==std::vector<int>{2,5}));
        assert((StoreQueueIndices(rows,StoreQueueFilter::Errors)==std::vector<int>{4,7}));
        assert((StoreQueueIndices(rows,StoreQueueFilter::Active)==std::vector<int>{1}));
        auto filtered=StoreQueueIndices(rows,StoreQueueFilter::Queued);
        assert(StoreQueueFocus(filtered,3,1)==6&&StoreQueueFocus(filtered,3,-1)==0);
        assert(StoreQueueFocus(filtered,7)==0&&StoreQueueFocus({},3)==-1);
    }
}
