#pragma once
#include "paths.hpp"
#include "voyage_swim.hpp"
#include <fstream>
#include <stdexcept>
#include <vector>

namespace tank::voyage {
struct SkinVertex {
    V3 position, normal;
    float tangent[4], uv[2];
    uint8_t joints[4], weights[4];
};
static_assert(sizeof(SkinVertex) == 56 && sizeof(V3) == 12);

// Little-endian VMSH v1. Two tightly packed RGBA8 mip chains follow the skin.
struct TurtleMesh {
    std::array<V3, TurtleJointCount> pivots;
    std::vector<SkinVertex> vertices;
    std::vector<uint32_t> indices;
    uint32_t size{};
    std::vector<uint8_t> maps;
    bool loaded{};

    bool tryLoad() {
        loaded = false;
        vertices.clear();
        indices.clear();
        maps.clear();
        std::ifstream file;
        for (auto &dir : dataDirectories()) {
            file.open(dir / "voyage_turtle.vmesh", std::ios::binary);
            if (file)
                break;
        }
        if (!file)
            return false;
        auto read = [&](auto &dst) -> bool {
            return bool(file.read(reinterpret_cast<char *>(dst.data()), dst.size() * sizeof(dst[0])));
        };
        std::array<uint32_t, 6> header{};
        if (!read(header))
            return false;
        auto [magic, version, nv, ni, nj, width] = header;
        if (magic != 0x48534d56 || version != 1 || !nv || nv > 100000 || !ni || ni > 600000 || ni % 3 ||
            nj != pivots.size() || (width != 512 && width != 1024 && width != 2048 && width != 4096))
            return false;
        size = width;
        vertices.resize(nv);
        indices.resize(ni);
        if (!read(pivots) || !read(vertices) || !read(indices))
            return false;
        for (auto i : indices)
            if (i >= nv)
                return false;
        for (const auto &v : vertices)
            for (auto j : v.joints)
                if (j >= nj)
                    return false;
        size_t bytes = 0;
        for (auto dim : {width, width / 2})
            for (; dim; dim /= 2)
                bytes += size_t(dim) * dim * 4;
        maps.resize(bytes);
        if (!read(maps))
            return false;
        loaded = true;
        return true;
    }

    TurtleMesh() {
        if (!tryLoad())
            throw std::runtime_error("Cannot find or read data/voyage_turtle.vmesh");
    }
    struct OptionalTag {};
    explicit TurtleMesh(OptionalTag) { tryLoad(); }
};
} // namespace tank::voyage
