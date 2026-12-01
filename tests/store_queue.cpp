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
}
