#pragma once
#include <cstddef>

namespace bs {
struct StoragePolicy {
    static constexpr unsigned sessionCount = 5;
    static constexpr std::size_t samples = 170000, raw = 48000, beats = 30000;
    static constexpr std::size_t reserve = 32768;
    static constexpr bool admit(unsigned count, std::size_t free) {
        return count < sessionCount && free >= samples + raw + beats + reserve;
    }
    static constexpr bool append(std::size_t written, std::size_t payload, std::size_t limit,
                                 std::size_t free) {
        return free >= reserve && written <= limit && payload <= limit - written;
    }
};
}
