#pragma once
// Publish the promise before waking EUI. Posting from inside std::async before
// returning leaves a race with the final event-driven frame on an idle window.
template <typename T> class BackgroundJob {
    std::thread worker;
    std::future<T> future;
  public:
    ~BackgroundJob() { stop(); }
    bool busy() const { return future.valid(); }
    bool ready() const {
        return busy() && future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
    }
    T take() { return future.get(); }
    void stop() {
        if (worker.joinable()) worker.join();
        future = {};
    }
    template <typename Job> void start(Job job) {
        if (busy()) throw std::logic_error("操作正在进行中，请等待完成。");
        stop();
        std::promise<T> promise;
        auto pending = promise.get_future();
        worker = std::thread([promise = std::move(promise), job = std::move(job)]() mutable {
            try {
                promise.set_value(job());
            } catch (...) {
                promise.set_exception(std::current_exception());
            }
            app::requestUpdate();
        });
        future = std::move(pending);
    }
};
struct DataWrite {
    Json receipt, settings;
    std::shared_ptr<const msa::ExportStudyState> identity;
    std::filesystem::path path;
};
BackgroundJob<DataWrite> dataWrite;
