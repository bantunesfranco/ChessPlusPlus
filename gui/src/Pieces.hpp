#pragma once

#include <array>
#include <filesystem>
#include <memory>

#include "imgui.h"

#include "chess/types.hpp"

struct NSVGimage;
struct NSVGrasterizer;

/// The piece images. They are vector drawings, turned into textures of exactly the size
/// they are shown at, so they stay sharp however large the board is. Needs a current
/// OpenGL context for as long as it exists.
class Pieces {
public:
    /// Throws std::runtime_error if a drawing is missing or broken
    explicit Pieces(const std::filesystem::path& directory);
    ~Pieces();

    Pieces(const Pieces&) = delete;
    Pieces& operator=(const Pieces&) = delete;

    /// Redraw the textures if they do not have this size in pixels yet
    void set_size(int pixels);

    [[nodiscard]] ImTextureID texture(const chess::Piece piece) const { return textures[(int)piece]; }

private:
    struct Delete {
        void operator()(NSVGimage* image) const;
        void operator()(NSVGrasterizer* rasterizer) const;
    };

    std::unique_ptr<NSVGrasterizer, Delete> rasterizer;
    std::array<std::unique_ptr<NSVGimage, Delete>, 12> drawings;  // in the order of chess::Piece
    std::array<ImTextureID, 12> textures{};
    int size = 0;
};
