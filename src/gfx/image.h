#pragma once

struct NVGcontext;

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace qianjs::gfx {

struct ImageData {
    uint64_t id = 0;
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba;
    std::unordered_map<NVGcontext*, int> nvg_handles;
};

/** Decodes and caches RGBA images, lazily creating per-NVGcontext GPU textures. */
class ImageStore {
public:
    uint64_t decode(const uint8_t* bytes, size_t len, int& out_width, int& out_height);
    const ImageData* get(uint64_t id) const;
    int get_or_create_nvg_handle(uint64_t id, NVGcontext* vg, bool smooth);
    void release_context(NVGcontext* vg);
    void clear();

private:
    uint64_t next_id_ = 1;
    std::unordered_map<uint64_t, ImageData> images_;
};

} // namespace qianjs::gfx
