#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

#include "../include/chess/types.hpp"
#include <string>

#include "chess/internal/Bitboard.hpp"

namespace chess
{
    /*
        Gets the square index for the given square *name*
        (e.g., ``a1`` returns ``0``).
        throws `std::out_of_range` if the square name is invalid.
    */
    Square parse_square(const std::string& name)
    {
        const auto it = std::ranges::find(SQUARE_NAMES, name);
        if (it == SQUARE_NAMES.end())
            throw std::out_of_range("Square name not found");
        const auto idx = std::distance(SQUARE_NAMES.begin(), it);
        return SQUARES[idx];
    }

    /*
        Gets the name of the square, like ``a3``.
    */
    const std::string& square_name(const Square square)
    {
        return SQUARE_NAMES[square];
    }

    /*
        Gets a square number by file and rank index.
    */
    Square square(const File file_index, const Rank rank_index)
    {
        return (Square)(rank_index * 8 + file_index);
    }

    /*
        Gets the file index for the given file *name*
        (e.g., ``a`` returns ``0``).
        throws `std::out_of_range` if the file name is invalid.
    */
    File parse_file(const std::string& name)
    {
        const auto it = std::ranges::find(FILE_NAMES, name);
        if (it == FILE_NAMES.end())
            throw std::out_of_range("File name not found");
        const auto idx = std::ranges::distance(FILE_NAMES.begin(), it);
        return FILES[idx];
    }

    /*
        Gets the name of the square, like ``a``.
    */
    const std::string& file_name(const File file)
    {
        return FILE_NAMES[file];
    }

    /*
        Gets the rank index for the given rank *name*
        (e.g., ``1`` returns ``0``).
        throws `std::out_of_range` if the rank name is invalid.
    */
    Rank parse_rank(const std::string& name)
    {
        const auto it = std::ranges::find(RANK_NAMES, name);
        if (it == RANK_NAMES.end())
            throw std::out_of_range("Rank name not found");
        const auto idx = std::distance(RANK_NAMES.begin(), it);
        return RANKS[idx];
    }

    /*
        Gets the name of the rank, like ``1``.
    */
    const std::string& rank_name(const Rank rank)
    {
        return RANK_NAMES[rank];
    }

    /*
        Gets the file index of the square where ``0`` is the a-file.
    */
    File square_file(const Square square)
    {
        return (File)(square & 7);
    }

    /*
        Gets the rank index of the square where ``0`` is the first rank.
    */
    Rank square_rank(const Square square)
    {
        return (Rank)(square >> 3);
    }

    /*
        Gets the Chebyshev distance (i.e., the number of king steps) from square *a* to *b*.
    */
    int square_distance(const Square a, const Square b)
    {
        return std::max(abs(square_file(a) - square_file(b)), abs(square_rank(a) - square_rank(b)));
    }



    /*
        Gets the Manhattan/Taxicab distance (i.e., the number of orthogonal king steps) from square *a* to *b*.
    */
    int square_manhattan_distance(const Square a, const Square b)
    {
        return abs(square_file(a) - square_file(b)) + abs(square_rank(a) - square_rank(b));
    }



    /*
        Gets the Knight distance (i.e., the number of knight moves) from square *a* to *b*.
    */
    int square_knight_distance(const Square a, const Square b) {
        using namespace chess::internal;
        const int dx = abs(square_file(a) - square_file(b));
        const int dy = abs(square_rank(a) - square_rank(b));

        if (dx + dy == 1)
            return 3;
        if (dx == dy && dx == 2)
            return 4;
        if (dx == dy && dx == 1) {
            if (BB_SQUARES[a] & BB_CORNERS or BB_SQUARES[b] & BB_CORNERS)  // Special case only for corner squares
                return 4;
        }
        const int m = std::ceil(std::max(std::max(dx / 2, dy / 2), (dx + dy) / 3));
        return m + ((m + dx + dy) % 2);
    }


    // [docs]
    // def square_mirror(square: Square) -> Square:
    //     """Mirrors the square vertically."""
    //     return square ^ 0x38

}
