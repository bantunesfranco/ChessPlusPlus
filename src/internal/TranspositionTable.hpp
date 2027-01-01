#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <new>
#include <optional>
#include <stdexcept>
#include <vector>

#ifdef __linux__
#include <sys/mman.h>
#endif

#include "chess/Move.hpp"
#include "chess/types.hpp"

namespace chess::internal {

    /// What a stored score says about the real one
    enum class Bound : uint8_t { NONE, EXACT, LOWER, UPPER };  // NONE marks an unused entry

    struct TTEntry {
        Hash key = 0;                 // 64-bit Zobrist hash for position verification
        Move best_move;               // Best move found at this position
        int16_t score = 0;            // Evaluation score
        int8_t depth = 0;             // Search depth of this entry, 0 for capture search
        Bound bound : 2 = Bound::NONE;
        uint8_t generation : 6 = 0;   // Search that stored this entry
    };
    static_assert(sizeof(TTEntry) == 16);

    /// Memory for a big table that is read all over the place. Asks for large pages, where
    /// the system has them, so that finding the page takes less time.
    template <typename T>
    struct LargePageAllocator {
        using value_type = T;
        static constexpr std::align_val_t PAGE{2 * 1024 * 1024};

        LargePageAllocator() = default;
        template <typename U>
        LargePageAllocator(const LargePageAllocator<U>&) {}

        T* allocate(const size_t count) {
            void* memory = ::operator new(count * sizeof(T), PAGE);
#ifdef MADV_HUGEPAGE
            madvise(memory, count * sizeof(T), MADV_HUGEPAGE);  // only a wish, so it may fail
#endif
            return static_cast<T*>(memory);
        }
        void deallocate(T* memory, size_t) { ::operator delete(memory, PAGE); }

        bool operator==(const LargePageAllocator&) const { return true; }
    };

    /// Remembers positions that were already searched. Positions that compete for the
    /// same place share a bucket, where the least valuable entry makes room for a new one.
    class TranspositionTable {
    private:
        static constexpr int GENERATIONS = 64;  // as many as TTEntry has room for

        /// Being one search old counts as much against an entry as this many plies
        static constexpr int AGE_PENALTY = 4;

        /// One cache line, so looking through a bucket costs a single memory access
        struct alignas(64) Bucket {
            std::array<TTEntry, 4> entries;
        };

        std::vector<Bucket, LargePageAllocator<Bucket>> buckets;
        size_t mask = 0;
        uint8_t generation = 0;

        [[nodiscard]] int value(const TTEntry& entry) const {
            if (entry.bound == Bound::NONE) return -1000;
            const int age = (generation - entry.generation + GENERATIONS) % GENERATIONS;
            return entry.depth - AGE_PENALTY * age;
        }

    public:
        explicit TranspositionTable(const int mb_size) { resize(mb_size); }

        /// Call at the start of every search, so that older entries can be told apart
        void new_search() { generation = (generation + 1) % GENERATIONS; }

        void store(const Hash h, const Score score, const int depth, const Bound bound, Move best_move) {
            Bucket& bucket = buckets[h & mask];
            TTEntry* target = &bucket.entries[0];
            for (TTEntry& entry : bucket.entries) {
                if (entry.bound != Bound::NONE && entry.key == h) {
                    // Keep a much deeper result, unless it is old or the new one is exact
                    if (bound != Bound::EXACT && depth + 3 < entry.depth && entry.generation == generation) return;
                    if (best_move == Move()) best_move = entry.best_move;
                    target = &entry;
                    break;
                }
                if (value(entry) < value(*target)) target = &entry;
            }
            target->key = h;
            target->best_move = best_move;
            target->score = static_cast<int16_t>(score);
            target->depth = static_cast<int8_t>(depth);
            target->bound = bound;
            target->generation = generation;
        }

        /// The entry for this position at any depth
        [[nodiscard]] std::optional<TTEntry> lookup(const Hash h) const {
            for (const TTEntry& entry : buckets[h & mask].entries)
                if (entry.key == h && entry.bound != Bound::NONE) return entry;
            return std::nullopt;
        }

        /// Start loading a position's bucket from memory, because it will be needed soon
        void prefetch(const Hash h) const { __builtin_prefetch(&buckets[h & mask]); }

        /// Also clears the table
        void resize(const int mb_size) {
            if (mb_size <= 0) throw std::invalid_argument("Transposition table size must be positive");
            // Round down to a power of 2 so that a mask can pick the bucket
            const size_t count = std::bit_floor(static_cast<size_t>(mb_size) * 1024 * 1024 / sizeof(Bucket));
            decltype(buckets)().swap(buckets);  // gives the memory back first
            buckets.resize(count);
            mask = count - 1;
        }

        void clear() { buckets.assign(buckets.size(), Bucket{}); }
    };

}  // namespace chess::internal
