#include <cmath>
#include <cstring>

#include "internal/Bitboard.hpp"

namespace chess::internal {

    void init_knight_attacks() {
        for (int sq = 0; sq < 64; ++sq) {
            Bitboard attacks = 0;
            // Knight can move to 8 relative positions: ±2 files ±1 rank or ±1 file ±2 ranks
            const int file = sq % 8;
            const int rank = sq / 8;

            constexpr int knight_offsets[8][2] = {{2, 1}, {2, -1}, {-2, 1}, {-2, -1},
                                                  {1, 2}, {1, -2}, {-1, 2}, {-1, -2}};

            for (const auto& [df, dr] : knight_offsets)
            {
                const int target_file = file + df;
                const int target_rank = rank + dr;

                if (target_file >= 0 && target_file < 8 &&
                    target_rank >= 0 && target_rank < 8) {
                    const int target_sq = target_file + target_rank * 8;
                    toggle_bit(attacks, (Square)target_sq);
                }
            }
            // KNIGHT_ATTACKS[sq] = attacks;
            memcpy(&KNIGHT_ATTACKS[sq] , &attacks, sizeof(Bitboard) );
        }
    }

    void init_king_attacks() {
        for (int sq = 0; sq < 64; ++sq) {
            Bitboard attacks = 0;
            const int file = sq % 8;
            const int rank = sq / 8;

            // King can move one square in all 8 directions
            for (int df = -1; df <= 1; ++df) {
                for (int dr = -1; dr <= 1; ++dr) {
                    if (df == 0 && dr == 0) continue;

                    const int target_file = file + df;
                    const int target_rank = rank + dr;

                    if (target_file >= 0 && target_file < 8 &&
                        target_rank >= 0 && target_rank < 8) {
                        const int target_sq = target_file + target_rank * 8;
                        toggle_bit(attacks, (Square)target_sq);
                    }
                }
            }
            // KING_ATTACKS[sq] = attacks;
            memcpy(&KING_ATTACKS[sq] , &attacks, sizeof(Bitboard) );
        }
    }

    void init_pawn_attacks() {
        for (int sq = 0; sq < 64; ++sq) {
            const int file = sq % 8;
            const int rank = sq / 8;

            // White pawn attacks (moving up, rank increases)
            Bitboard white_attacks = 0;
            if (rank < 7) {  // Not on rank 8
                if (file > 0) toggle_bit(white_attacks, (Square)(sq + 7));   // Left diagonal
                if (file < 7) toggle_bit(white_attacks, (Square)(sq + 9));   // Right diagonal
            }
            // PAWN_ATTACKS[0][sq] = white_attacks;
            memcpy(&PAWN_ATTACKS[0][sq] , &white_attacks, sizeof(Bitboard) );

            // Black pawn attacks (moving down, rank decreases)
            Bitboard black_attacks = 0;
            if (rank > 0) {  // Not on rank 1
                if (file > 0) toggle_bit(black_attacks, (Square)(sq - 9));   // Left diagonal
                if (file < 7) toggle_bit(black_attacks, (Square)(sq - 7));   // Right diagonal
            }
            // PAWN_ATTACKS[1][sq] = black_attacks;
            memcpy(&PAWN_ATTACKS[1][sq] , &black_attacks, sizeof(Bitboard) );
        }
    }

    namespace {

        // Found by trying random numbers until one had no collisions
        constexpr Bitboard BISHOP_FACTORS[64] = {
            0x4940140124420080ULL, 0x0844242800510400ULL, 0x80220aac00812100ULL, 0x2008086100030221ULL,
            0x8044042000020000ULL, 0x0440886009000000ULL, 0x10022801145040a0ULL, 0x2042032402182460ULL,
            0x4000610202080308ULL, 0xa000110208010820ULL, 0x00041000c0810000ULL, 0x1010040400920810ULL,
            0x1010040420022000ULL, 0x8800008210410101ULL, 0x0080090119a02028ULL, 0x0800002101101000ULL,
            0x01100920a0020080ULL, 0x8050020410424040ULL, 0x1050800808001021ULL, 0x0108010082084000ULL,
            0x800a00ec00940020ULL, 0x0405004080414028ULL, 0x8421000200822086ULL, 0x0002010100410421ULL,
            0x0008040008210800ULL, 0x06020200a0280a48ULL, 0x0881a80024024c04ULL, 0x0002002008008220ULL,
            0x40e0840000802020ULL, 0x0010004004090804ULL, 0x090102000c482400ULL, 0x20a6510000809800ULL,
            0x0002021022212012ULL, 0x2004100800252940ULL, 0x0044004400880020ULL, 0x0000200800890250ULL,
            0x0040020200002080ULL, 0x0004080420021004ULL, 0x0010010054010440ULL, 0x0001004900008400ULL,
            0xa51c042044060a00ULL, 0x01c608014414a802ULL, 0x0207002110000100ULL, 0x4800002018011104ULL,
            0x0002680104400404ULL, 0x022044b002400080ULL, 0x9044100289294608ULL, 0x0201040c02444290ULL,
            0x000544100818c010ULL, 0x0031008210820000ULL, 0x8000030480900010ULL, 0x0006881904882000ULL,
            0x0800180890240108ULL, 0x0102400802042000ULL, 0x00c0020294011040ULL, 0x4082100400808a80ULL,
            0x0080420050080420ULL, 0x0049802108021100ULL, 0x1800002880484800ULL, 0x2012000894420200ULL,
            0x8108300020042408ULL, 0x0400222120020089ULL, 0x4070c00428008110ULL, 0x0082442404044600ULL,
        };
        constexpr Bitboard ROOK_FACTORS[64] = {
            0x1080004000801020ULL, 0x0240200010004000ULL, 0x0200081202208240ULL, 0x02000a0040201004ULL,
            0x9200080200041020ULL, 0x2200048102001048ULL, 0x04001009d4080203ULL, 0x0200060400aa8041ULL,
            0x012a800440082080ULL, 0x0420402000401000ULL, 0x0412004200201081ULL, 0x100b002410010008ULL,
            0x0800800800800400ULL, 0x8402000804100200ULL, 0xe010800200800100ULL, 0x8c02000082040041ULL,
            0x5040008000802041ULL, 0x0300810020400102ULL, 0xc220010019002040ULL, 0x0108008008100480ULL,
            0x6004010100100800ULL, 0x1085010008820400ULL, 0x0200040010020801ULL, 0x260302000400508dULL,
            0x0020400080008038ULL, 0x2040008180200040ULL, 0x9000100080200080ULL, 0x1002210300100008ULL,
            0x0004080080040080ULL, 0x0c82000280800400ULL, 0x4009001100420004ULL, 0x0800008200004104ULL,
            0x0181400021800180ULL, 0x1020004020401003ULL, 0x0100802004801000ULL, 0x0400080080801001ULL,
            0x8920041101000800ULL, 0x0244008004800200ULL, 0xa030810804000210ULL, 0x000400d0a2000304ULL,
            0x0418400680218000ULL, 0x2400200050004004ULL, 0x0410080024002000ULL, 0x0004100100090020ULL,
            0x0010050008010011ULL, 0x1226401004480120ULL, 0x020a0d9048040012ULL, 0x0808808041220004ULL,
            0x88028000c4310100ULL, 0x1080822000400380ULL, 0x0000200010008080ULL, 0x1144100221000900ULL,
            0x1600801800240280ULL, 0x4010020004008080ULL, 0x08201a0910a80400ULL, 0x8000440485004a00ULL,
            0x40008004c4122101ULL, 0x0000402600108102ULL, 0x10a6200010420903ULL, 0x02092d500008a101ULL,
            0x0102000410200866ULL, 0x0001000400020801ULL, 0x8910020800811004ULL, 0x4460641500884022ULL,
        };

        // One entry for every arrangement of blockers on every square
        Bitboard bishop_table[5248];
        Bitboard rook_table[102400];

        void init_magics(Magic* magics, const Bitboard* factors, Bitboard* table,
                         Bitboard (*walk)(Square, Bitboard)) {
            for (int i = 0; i < 64; ++i) {
                const auto sq = (Square)i;
                // A blocker on the edge changes nothing, unless the piece is on that edge
                constexpr Bitboard FILES_AH = 0x8181818181818181ULL, RANKS_18 = 0xFF000000000000FFULL;
                const Bitboard own_file = 0x0101010101010101ULL << (i % 8), own_rank = 0xFFULL << (i / 8 * 8);
                const Bitboard edges = (FILES_AH & ~own_file) | (RANKS_18 & ~own_rank);

                Magic& magic = magics[i];
                magic.mask = walk(sq, 0) & ~edges;
                magic.factor = factors[i];
                magic.shift = 64 - popcount(magic.mask);
                magic.attacks = table;

                // Visits every subset of the mask
                Bitboard occupancy = 0;
                do {
                    table[magic.index(occupancy)] = walk(sq, occupancy);
                    occupancy = (occupancy - magic.mask) & magic.mask;
                } while (occupancy);
                table += 1ULL << popcount(magic.mask);
            }
        }

    }  // namespace

    void init_attacks() {
        static const bool initialized = [] {
            init_knight_attacks();
            init_king_attacks();
            init_pawn_attacks();
            init_magics(BISHOP_MAGICS, BISHOP_FACTORS, bishop_table, walk_bishop_attacks);
            init_magics(ROOK_MAGICS, ROOK_FACTORS, rook_table, walk_rook_attacks);
            return true;
        }();
        (void)initialized;
    }

}  // namespace chess::internal