#pragma once

#include <bit>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "chess/Move.hpp"
#include "chess/types.hpp"

namespace chess::internal {

    /// What a stored score says about the real one
    enum class Bound : uint8_t { EXACT, LOWER, UPPER };

    struct TTEntry {
        Hash key = 0;                 // 64-bit Zobrist hash for position verification
        Score score = 0;              // Evaluation score
        int16_t depth = -1;           // Search depth of this entry, -1 if unused
        Bound bound = Bound::EXACT;
        Move best_move;               // Best move found at this position
    };

    class TranspositionTable {
    private:
        std::vector<TTEntry> table;
        size_t mask = 0;

    public:
        explicit TranspositionTable(const int mb_size) { resize(mb_size); }

        void store(const TTEntry& entry) { table[entry.key & mask] = entry; }

        /// The entry for this position at any depth, or nullptr
        [[nodiscard]] const TTEntry* lookup(const Hash h) const {
            const TTEntry& entry = table[h & mask];
            return entry.key == h && entry.depth >= 0 ? &entry : nullptr;
        }

        /// Also clears the table
        void resize(const int mb_size) {
            if (mb_size <= 0) throw std::invalid_argument("Transposition table size must be positive");
            // Round down to a power of 2 so that a mask can pick the entry
            const size_t entries = std::bit_floor(static_cast<size_t>(mb_size) * 1024 * 1024 / sizeof(TTEntry));
            table.assign(entries, TTEntry{});
            mask = entries - 1;
        }

        void clear() { table.assign(table.size(), TTEntry{}); }
    };

}  // namespace chess::internal
