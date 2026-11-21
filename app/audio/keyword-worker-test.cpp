#include "keywordworker.h"
#include <cstdio>
#include <functional>

namespace {
struct State {std::atomic<int> calls{0},completed{0},resets{0},firstSample{0};std::atomic_bool blocked{false},hit{true};};
struct FakeDetector {
    std::shared_ptr<State> state;
    bool put(const int16_t *pcm,size_t count){
        if(count!=640)throw std::runtime_error("Unexpected inference batch");
        state->firstSample=pcm[0];++state->calls;
        while(state->blocked)std::this_thread::sleep_for(std::chrono::milliseconds(1));
        ++state->completed;return state->hit;
    }
    void reset(){++state->resets;}
    void resetKeyword(){}
};
void require(bool ok,const char *message){if(!ok)throw std::runtime_error(message);}
void wait(const std::function<bool()> &done){
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(3);
    while(!done()){require(std::chrono::steady_clock::now()<end,"Worker did not make progress");std::this_thread::sleep_for(std::chrono::milliseconds(1));}
}
}
int main(){
    try {
        auto state=std::make_shared<State>();
        KeywordWorker<FakeDetector> worker(std::make_unique<FakeDetector>(FakeDetector{state}));
        struct Release {std::shared_ptr<State> state;~Release(){state->blocked=false;}} release{state};
        auto put=[&](int blocks,int16_t tag){std::array<int16_t,160> block;block.fill(tag);for(int i=0;i<blocks;++i)worker.put(block);};
        // Pause during an inference that returns a positive result. The result
        // and queued audio must be discarded; the thread then sleeps.
        state->blocked=true;put(4,1);wait([&](){return state->calls==1;});worker.setEnabled(false);put(2000,2);
        state->blocked=false;wait([&](){return state->completed==1;});std::this_thread::sleep_for(std::chrono::milliseconds(25));
        require(!worker.wake(),"In-flight wake escaped a pause");require(worker.processedFrames()==0,"Paused inference counted as active");require(state->calls==1,"Inference continued while paused");
        // Resume does not reload the model; it resets its stream before new data.
        worker.setEnabled(true);put(4,7);wait([&](){return state->calls==2&&state->completed==2;});wait([&](){return worker.wake();});
        require(state->resets==1&&state->firstSample==7,"Resume did not reset before fresh audio");require(!worker.wake(),"Wake was delivered twice");require(worker.processedFrames()==640,"Fresh inference accounting changed");
        // A partial batch from the previous listening period cannot complete a
        // wake with audio captured after the conversation ends.
        put(3,3);std::this_thread::sleep_for(std::chrono::milliseconds(15));worker.setEnabled(false);worker.setEnabled(true);put(1,8);
        std::this_thread::sleep_for(std::chrono::milliseconds(25));require(state->calls==2,"Partial batch survived pause/resume");put(3,9);
        wait([&](){return state->calls==3&&state->completed==3;});wait([&](){return worker.wake();});require(state->firstSample==8,"Pre-conversation audio leaked into resumed inference");
        // Rapid connection/end cycles must not leak stale hits or fill a queue.
        for(int i=0;i<20;++i){worker.setEnabled(false);put(150,4);require(!worker.wake(),"Paused worker emitted wake");worker.setEnabled(true);}
        worker.setEnabled(false);const int calls=state->calls;std::this_thread::sleep_for(std::chrono::milliseconds(25));require(state->calls==calls,"Paused worker kept running");
        std::puts("PASS: paused inference, discarded late wakes/queues, fresh-state resume and repeated cycles");return 0;
    }catch(const std::exception &e){std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;}
}
