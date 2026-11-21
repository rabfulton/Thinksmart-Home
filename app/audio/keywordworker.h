#pragma once
#include <array>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>

// The model belongs to this thread. Pausing drops queued audio and invalidates
// in-flight results; resuming resets streaming state before accepting fresh audio.
// Capture/AEC and provider audio have their own lifetime and keep running.
template<class Detector> class KeywordWorker {
    using Block=std::array<int16_t,160>;
    std::unique_ptr<Detector> detector;
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<Block> queue;
    bool quit=false,enabled=true,resetPending=false,fired=false,failed=false;
    uint64_t generation=0;
    std::atomic_uint decoded{0};
    std::thread thread;
    void run(){
        try {
            std::array<int16_t,640> batch{};size_t filled=0;
            bool first=true;auto lastWake=std::chrono::steady_clock::now();
            for(;;){
                Block block;uint64_t epoch;bool reset=false;
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    cv.wait(lock,[this](){return quit||(enabled&&(resetPending||!queue.empty()));});
                    if(quit)return;
                    epoch=generation;
                    if(resetPending){resetPending=false;reset=true;}
                    else {block=queue.front();queue.pop_front();}
                }
                if(reset){detector->reset();filled=0;first=true;continue;}
                std::copy(block.begin(),block.end(),batch.begin()+filled);filled+=block.size();
                if(filled<batch.size())continue;
                filled=0;const bool hit=detector->put(batch.data(),batch.size());
                if(hit)detector->resetKeyword();
                std::lock_guard<std::mutex> lock(mutex);
                if(!enabled||generation!=epoch)continue; // A paused result cannot leak into this session or the next.
                decoded.fetch_add(batch.size(),std::memory_order_relaxed);
                const auto now=std::chrono::steady_clock::now();
                if(hit&&(first||now-lastWake>std::chrono::seconds(2))){first=false;fired=true;lastWake=now;}
            }
        }catch(...){std::lock_guard<std::mutex> lock(mutex);failed=true;}
    }
public:
    explicit KeywordWorker(std::unique_ptr<Detector> model):detector(std::move(model)),thread([this](){run();}){}
    ~KeywordWorker(){{std::lock_guard<std::mutex> lock(mutex);quit=true;}cv.notify_one();thread.join();}
    void setEnabled(bool value){
        {std::lock_guard<std::mutex> lock(mutex);if(enabled==value)return;
            enabled=value;++generation;queue.clear();fired=false;decoded.store(0,std::memory_order_relaxed);
            if(value)resetPending=true;
        }
        cv.notify_one();
    }
    void put(const Block &block){
        {std::lock_guard<std::mutex> lock(mutex);
            if(failed)throw std::runtime_error("Keyword inference failed");
            if(!enabled)return;
            if(queue.size()>=100)throw std::runtime_error("Keyword inference fell behind");
            queue.push_back(block);
        }
        cv.notify_one();
    }
    bool wake(){std::lock_guard<std::mutex> lock(mutex);return std::exchange(fired,false);}
    unsigned processedFrames(){return decoded.exchange(0,std::memory_order_relaxed);}
};
