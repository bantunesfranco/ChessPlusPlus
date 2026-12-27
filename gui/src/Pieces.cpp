#include "Pieces.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#define GLFW_INCLUDE_GLEXT
#include <GLFW/glfw3.h>

#define NANOSVG_IMPLEMENTATION
#include "nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"

void Pieces::Delete::operator()(NSVGimage* image) const { nsvgDelete(image); }
void Pieces::Delete::operator()(NSVGrasterizer* rasterizer) const { nsvgDeleteRasterizer(rasterizer); }

Pieces::Pieces(const std::filesystem::path& directory) : rasterizer(nsvgCreateRasterizer()) {
    for (int i = 0; i < 12; ++i) {
        const std::string name = std::string(i < 6 ? "w" : "b") + "pnbrqk"[i % 6] + ".svg";
        drawings[i].reset(nsvgParseFromFile((directory / name).c_str(), "px", 96));
        if (!drawings[i] || !drawings[i]->shapes) throw std::runtime_error("Cannot load " + (directory / name).string());
    }
    for (ImTextureID& id : textures) {
        GLuint texture = 0;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        // Smooth where a texture is used at another size, as in the promotion window
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        id = texture;
    }
}

Pieces::~Pieces() {
    for (const ImTextureID id : textures) {
        const auto texture = (GLuint)id;
        glDeleteTextures(1, &texture);
    }
}

void Pieces::set_size(const int pixels) {
    if (pixels == size || pixels < 1) return;
    size = pixels;

    std::vector<unsigned char> image(static_cast<size_t>(size) * size * 4);
    for (int i = 0; i < 12; ++i) {
        const float scale = (float)size / std::max(drawings[i]->width, drawings[i]->height);
        std::ranges::fill(image, 0);
        nsvgRasterize(rasterizer.get(), drawings[i].get(), 0, 0, scale, image.data(), size, size, size * 4);
        glBindTexture(GL_TEXTURE_2D, (GLuint)textures[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.data());
    }
}
