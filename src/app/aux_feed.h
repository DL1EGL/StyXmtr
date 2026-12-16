// The speaker's share of the memory receive windows (DESIGN.md K24).
#pragma once

#include <algorithm>
#include <cstddef>
#include <exception>
#include <string>

#include "app/rig_client.h"
#include "wire/value.h"

namespace styxmtr::app {

// While a memory receive window is heard: the speaker gets its audio instead
// of the main receiver's, block by block in the same length. The auxiliary
// receiver keeps up to 2 s that nobody fetched; that backlog is dropped on
// switching over, then playback starts once one and a half blocks are there
// (again after running dry).
// Both come from the same IQ stream at 48 kHz, so the reserve stays.
// Feed thread of the speaker only.
class AuxFeed {
public:
    std::string replace(RigClient& client, int slot, std::string pcm) {
        if (slot != slot_) {
            slot_ = slot;
            buffer_.clear();
            primed_ = false;
            if (slot >= 0) {
                fetch(client); // the backlog
                buffer_.clear();
            }
        }
        if (slot < 0 || pcm.empty()) {
            return pcm;
        }
        fetch(client);
        if (buffer_.size() > kMaxBytes) {
            buffer_.erase(0, buffer_.size() - kMaxBytes);
        }
        if (!primed_ && buffer_.size() < pcm.size() * 3 / 2) {
            std::fill(pcm.begin(), pcm.end(), '\0');
            return pcm;
        }
        primed_ = true;
        const std::size_t n = std::min(buffer_.size(), pcm.size());
        std::copy_n(buffer_.begin(), n, pcm.begin());
        std::fill(pcm.begin() + std::ptrdiff_t(n), pcm.end(), '\0');
        buffer_.erase(0, n);
        if (n < pcm.size()) {
            primed_ = false; // ran dry: build the reserve up again
        }
        return pcm;
    }

private:
    static constexpr std::size_t kMaxBytes = 48'000; // 0.5 s at 16 bit

    void fetch(RigClient& client) {
        try {
            const wire::Value pcm = client.call("aux_read_audio",
                                                {wire::Value::integer(slot_), wire::Value::number(0.0)});
            if (pcm.kind() == wire::Value::Kind::Bytes) {
                buffer_ += pcm.asString();
            }
        } catch (const std::exception&) {
            // Closed meanwhile or the connection is gone: silence until the
            // user interface switches back.
        }
    }

    int slot_ = -1;
    std::string buffer_;
    bool primed_ = false;
};

} // namespace styxmtr::app
