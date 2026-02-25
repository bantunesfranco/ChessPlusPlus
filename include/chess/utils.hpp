#pragma once

#include "types.hpp"

namespace std {
    template<>
    struct tuple_size<chess::Piece> : std::integral_constant<std::size_t, 2> {};

    template<>
    struct tuple_element<0, chess::Piece> {
        using type = chess::Color;
    };

    template<>
    struct tuple_element<1, chess::Piece> {
        using type = chess::PieceType;
    };

    template<std::size_t I>
    constexpr decltype(auto) get(chess::Piece& piece) noexcept {
        if constexpr (I == 0) return (piece.color);
        else if constexpr (I == 1) return (piece.type);
    }

    template<std::size_t I>
    constexpr decltype(auto) get(const chess::Piece& piece) noexcept {
        if constexpr (I == 0) return (piece.color);
        else if constexpr (I == 1) return (piece.type);
    }

    template<std::size_t I>
    constexpr decltype(auto) get(chess::Piece&& piece) noexcept {
        if constexpr (I == 0) return (std::move(piece.color));
        else if constexpr (I == 1) return (std::move(piece.type));
    }

    template<std::size_t I>
    constexpr decltype(auto) get(const chess::Piece&& piece) noexcept {
        if constexpr (I == 0) return (std::move(piece.color));
        else if constexpr (I == 1) return (std::move(piece.type));
    }
}
