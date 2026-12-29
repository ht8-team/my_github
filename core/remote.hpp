#pragma once
#include "github.hpp"
#include <functional>

namespace mygh {
struct Transfer {
    std::atomic_bool cancel{false};
    // A manual fetch can be stopped up to, but never in the middle of,
    // publishing tracking refs. The UI and worker race for this single gate.
    enum class FetchPhase { Download, Stopping, Updating };
    std::atomic<FetchPhase> fetchPhase{FetchPhase::Download};
    void stopFetch() {
        auto phase=FetchPhase::Download;
        if(fetchPhase.compare_exchange_strong(phase,FetchPhase::Stopping))cancel=true;
    }
    std::atomic_uint64_t bytes{0};
    // Totals are reported independently. Object and file counts are not
    // comparable and must never be combined into a fabricated percentage.
    std::atomic_uint objects{0},received{0},indexed{0};
    std::atomic_size_t files{0},checkedOut{0};
#ifdef _WIN32
    // Only display metadata is passed to the platform, never signed actions.
    std::function<bool(const Json&)> confirmLfs;
    std::atomic_uint lfsTotal{0},lfsSent{0};
    std::atomic_uint64_t lfsBytes{0};
    std::atomic_bool lfsScanning{false};
#endif
};
Json remote(const std::string& folder,const Json& profile,const Json& request,
            Transfer& progress,const std::string& caFile={});
}
