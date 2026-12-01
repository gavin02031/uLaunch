#include <ul/glassnx/MusicQueue.hpp>
#include <cassert>
#include <set>
int main(){
    std::mt19937 rng(42);
    ul::glassnx::MusicQueue q;
    assert(q.Next()==-1&&q.Previous()==-1&&q.Restart(rng)==-1);
    for(int n:{1,2,16,512}){
        q.Reset(n,n-1,rng);
        assert(q.Matches(n,n-1));
        std::set<int> seen{n-1};
        for(int i=1;i<n;i++){int x=q.Next();assert(x>=0&&x<n&&seen.insert(x).second);}
        assert(q.Next()==-1&&seen.size()==static_cast<std::size_t>(n));
        const int last=q.Current();
        if(n>1){assert(q.Previous()>=0);assert(q.Next()==last);}
        int next=q.Restart(rng);assert(next>=0&&next<n&&(n==1||next!=last));
        assert(q.Matches(n,next));
    }
    q.Reset(513,0,rng);assert(q.Current()==-1);
    q.Reset(3,-1,rng);assert(q.Current()==-1);
    for(unsigned seed=0;seed<128;seed++){
        rng.seed(seed);
        for(int n=1;n<=512;n+=7){
            q.Reset(n,seed%n,rng);
            std::set<int> unique{q.Current()};
            for(int j=1;j<n;j++)assert(unique.insert(q.Next()).second);
            assert(q.Next()==-1&&unique.size()==static_cast<std::size_t>(n));
            const int old=q.Current(),next=q.Restart(rng);assert(n==1||next!=old);
        }
    }
}
