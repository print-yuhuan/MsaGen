#include "task.hpp"
#include <chrono>
namespace msa {
SearchTask::~SearchTask() { stop(); }
void SearchTask::stop() {
    cancel_ = true;
    if (worker_.joinable())
        worker_.join();
}
void SearchTask::cancel() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_.status == TaskStatus::Running) {
        state_.status = TaskStatus::Cancelling;
        cancel_ = true;
    }
}
std::uint64_t SearchTask::start(const Json &config, std::function<void()> notify) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_.status == TaskStatus::Running || state_.status == TaskStatus::Cancelling)
            throw std::logic_error("已有生成任务运行中");
    }
    if (worker_.joinable())
        worker_.join();
    Json snapshot = validate_request(config);
    std::uint64_t id;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        id = state_.id + 1;
        state_ = TaskView{};
        state_.id = id;
        cancel_ = false;
        state_.status = TaskStatus::Running;
        started_ = std::chrono::steady_clock::now();
    }
    try {
        worker_ = std::thread([this, snapshot = std::move(snapshot), id,
                               notify = std::move(notify)] {
            auto notified = std::chrono::steady_clock::now();
            const auto wake = [&]() noexcept {
                if (notify)
                    try { notify(); } catch (...) { /* A closing view cannot invalidate a study. */ }
            };
            auto finish = [&](TaskStatus s, std::string e, std::optional<Result> r = {},
                              Json diagnostics = {}) {
                std::lock_guard<std::mutex> lock(mutex_);
                if (id != state_.id)
                    return;
                if (s != TaskStatus::Cancelled && cancel_) {
                    s = TaskStatus::Cancelled;
                    e = "已取消，未导出数据。";
                    r.reset();
                    diagnostics = nullptr;
                }
                state_.status = s;
                state_.error = std::move(e);
                state_.result = std::move(r);
                state_.diagnostics = std::move(diagnostics);
                state_.elapsed =
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - started_)
                        .count();
                if (state_.result) {
                    state_.attempts = state_.result->attempts;
                    state_.found = true;
                }
            };
            try {
                auto result = generate(snapshot, &cancel_, [&](int n, double elapsed, bool found) {
                    {
                        std::lock_guard<std::mutex> lock(mutex_);
                        if (id != state_.id)
                            return;
                        state_.attempts = n;
                        state_.elapsed = elapsed;
                        state_.found = found;
                    }
                    const auto now = std::chrono::steady_clock::now();
                    if (now - notified >= std::chrono::milliseconds(50)) {
                        notified = now;
                        wake();
                    }
                });
                finish(TaskStatus::Success, "", std::move(result));
            } catch (const CancelledError &e) {
                finish(TaskStatus::Cancelled, e.what());
            } catch (const ConfigError &e) {
                finish(TaskStatus::ConfigError, e.what());
            } catch (const InfeasibleError &e) {
                finish(TaskStatus::Infeasible, e.what());
            } catch (const SearchError &e) {
                finish(TaskStatus::SearchFailed, e.what(), {}, e.diagnostics);
            } catch (const std::exception &e) {
                finish(TaskStatus::Failed, e.what());
            }
            wake();
        });
    } catch (const std::exception &e) {
        std::lock_guard<std::mutex> lock(mutex_);
        state_.status = TaskStatus::Failed;
        state_.error = e.what();
        throw;
    }
    return id;
}
TaskView SearchTask::poll() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_.status == TaskStatus::Running || state_.status == TaskStatus::Cancelling) {
        state_.elapsed =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - started_).count();
        return state_;
    }
    auto finished = std::move(state_);
    state_ = TaskView{};
    state_.id = finished.id;
    return finished;
}
} // namespace msa
