#include "gfx/image.h"

#include "nanovg.h"
#include "stb_image.h"

namespace qianjs::gfx {

uint64_t ImageStore::decode(const uint8_t* bytes, size_t len, int& out_width, int& out_height) {
    out_width = 0;
    out_height = 0;
    if (!bytes || len == 0) {
        return 0;
    }

    int w = 0;
    int h = 0;
    int comp = 0;
    unsigned char* pixels = stbi_load_from_memory(bytes, static_cast<int>(len), &w, &h, &comp, 4);
    if (!pixels || w <= 0 || h <= 0) {
        if (pixels) {
            stbi_image_free(pixels);
        }
        return 0;
    }

    const size_t byte_count = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
    ImageData data;
    data.id = next_id_++;
    data.width = w;
    data.height = h;
    data.rgba.assign(pixels, pixels + byte_count);
    stbi_image_free(pixels);

    out_width = w;
    out_height = h;
    const uint64_t id = data.id;
    images_[id] = std::move(data);
    return id;
}

const ImageData* ImageStore::get(uint64_t id) const {
    auto it = images_.find(id);
    return it == images_.end() ? nullptr : &it->second;
}

int ImageStore::get_or_create_nvg_handle(uint64_t id, NVGcontext* vg, bool smooth) {
    if (!vg) {
        return 0;
    }
    auto it = images_.find(id);
    if (it == images_.end()) {
        return 0;
    }
    ImageData& img = it->second;
    auto hit = img.nvg_handles.find(vg);
    if (hit != img.nvg_handles.end()) {
        return hit->second;
    }
    const int flags = smooth ? 0 : NVG_IMAGE_NEAREST;
    const int handle = nvgCreateImageRGBA(vg, img.width, img.height, flags, img.rgba.data());
    if (handle > 0) {
        img.nvg_handles[vg] = handle;
    }
    return handle;
}

void ImageStore::release_context(NVGcontext* vg) {
    if (!vg) {
        return;
    }
    for (auto& [_, img] : images_) {
        auto it = img.nvg_handles.find(vg);
        if (it != img.nvg_handles.end()) {
            if (it->second > 0) {
                nvgDeleteImage(vg, it->second);
            }
            img.nvg_handles.erase(it);
        }
    }
}

void ImageStore::clear() {
    for (auto& [_, img] : images_) {
        for (auto& [vg, handle] : img.nvg_handles) {
            if (vg && handle > 0) {
                nvgDeleteImage(vg, handle);
            }
        }
        img.nvg_handles.clear();
    }
    images_.clear();
}

} // namespace qianjs::gfx
