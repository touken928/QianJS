#include "modules/test_harness.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

namespace fs = std::filesystem;

constexpr unsigned char kPng1x1[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a,
    0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x02, 0x00, 0x00, 0x00, 0x90, 0x77, 0x53,
    0xde, 0x00, 0x00, 0x00, 0x0c, 0x49, 0x44, 0x41,
    0x54, 0x08, 0xd7, 0x63, 0xf8, 0xcf, 0xc0, 0x00,
    0x00, 0x03, 0x01, 0x01, 0x00, 0x18, 0xdd, 0x8d,
    0xb0, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e,
    0x44, 0xae, 0x42, 0x60, 0x82
};

fs::path make_temp_dir(const char* prefix) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    fs::path p = fs::temp_directory_path() / (std::string(prefix) + "_" + std::to_string(stamp));
    std::error_code ec;
    fs::create_directories(p, ec);
    return p;
}

} // namespace

TEST(KontraModule, InitSpriteGameLoopTextPoolQuadtree) {
    (void)setenv("QIANJS_NULL_UI", "1", 1);

    const char* src = R"(
import {
    init, Sprite, GameLoop, Vector, Pool, Quadtree, Text, Scene,
    initKeys, keyPressed, onKey, initPointer, setStoreItem, getStoreItem
} from 'kontra';

const { canvas, context } = init();
if (!canvas || !context) throw new Error('kontra init failed');

initKeys();
initPointer();

setStoreItem('highScore', 123);
if (getStoreItem('highScore') !== 123) throw new Error('store failed');

let boundHit = 0;
onKey('space', () => { boundHit += 1; });
window.dispatchEvent({ type: 'keydown', code: 'ArrowRight', preventDefault() {} });
window.dispatchEvent({ type: 'keydown', code: 'Space', preventDefault() {} });
if (!keyPressed('arrowright')) throw new Error('arrowright not pressed');
if (boundHit !== 1) throw new Error('onKey failed');

const v = Vector(3, 4);
if (Math.abs(v.length() - 5) > 1e-5) throw new Error('Vector');

const pool = Pool({ create: () => Sprite({ x: 0, y: 0, width: 4, height: 4, color: 'red' }) });
const pObj = pool.get({ x: 10, y: 12 });

const qt = Quadtree();
qt.add(pObj);
if (qt.get({ x: 10, y: 12, width: 4, height: 4 }).length === 0) throw new Error('Quadtree');

const label = Text({
    text: 'Kontra',
    font: '16px sans-serif',
    color: 'white',
    x: 20,
    y: 20,
});

const sprite = Sprite({
    x: 0,
    y: 50,
    dx: 2,
    width: 20,
    height: 20,
    color: '#00ff88',
});

const scene = Scene({
    id: 'main',
    objects: [sprite, label],
});

let frames = 0;
const loop = GameLoop({
    update() {
        scene.update();
        frames += 1;
        globalThis.__kontra_frames = frames;
        globalThis.__kontra_x = sprite.x;
        if (frames >= 5) {
            loop.stop();
            canvas.close();
        }
    },
    render() {
        scene.render();
    },
});
loop.start();
)";

    qianjs::test::TestRuntime rt({"prog"}, {});
    ASSERT_TRUE(qianjs::test::run_module(rt.engine(), "kontra_core_test.mjs", src));
    rt.drain();

    bool ok = false;
    EXPECT_EQ(qianjs::test::global_int(rt.engine(), "__kontra_frames", &ok), 5);
    EXPECT_TRUE(ok);
    EXPECT_EQ(qianjs::test::global_int(rt.engine(), "__kontra_x", &ok), 10);
    EXPECT_TRUE(ok);
}

TEST(KontraModule, LoadImageLoadDataAndSpriteSheetDrawImage) {
    (void)setenv("QIANJS_NULL_UI", "1", 1);

    const fs::path root = make_temp_dir("qianjs_kontra_assets");
    const fs::path png_path = root / "pixel.png";
    const fs::path json_path = root / "level.json";

    {
        FILE* f = std::fopen(png_path.string().c_str(), "wb");
        ASSERT_NE(f, nullptr);
        ASSERT_EQ(std::fwrite(kPng1x1, 1, sizeof(kPng1x1), f), sizeof(kPng1x1));
        std::fclose(f);
    }
    {
        FILE* f = std::fopen(json_path.string().c_str(), "wb");
        ASSERT_NE(f, nullptr);
        const char json_str[] = R"({"level":42,"name":"stage1"})";
        ASSERT_EQ(std::fwrite(json_str, 1, sizeof(json_str) - 1, f), sizeof(json_str) - 1);
        std::fclose(f);
    }

    const std::string png_lit = qianjs::test::js_string_literal(png_path.string());
    const std::string json_lit = qianjs::test::js_string_literal(json_path.string());

    const std::string js =
        "import { init, loadImage, loadData, Sprite, SpriteSheet } from 'kontra';\n"
        "const { canvas } = init();\n"
        "Promise.all([loadImage(" + png_lit + "), loadData(" + json_lit + ")])\n"
        "  .then(([img, data]) => {\n"
        "    globalThis.__img_w = img.width;\n"
        "    globalThis.__img_h = img.height;\n"
        "    globalThis.__data_level = data.level;\n"
        "    const sheet = SpriteSheet({\n"
        "      image: img,\n"
        "      frameWidth: 1,\n"
        "      frameHeight: 1,\n"
        "      animations: { idle: { frames: 0, frameRate: 1 } },\n"
        "    });\n"
        "    const s = Sprite({ x: 10, y: 10, animations: sheet.animations });\n"
        "    s.render();\n"
        "    const s2 = Sprite({ x: 20, y: 20, image: img });\n"
        "    s2.render();\n"
        "    globalThis.__kontra_assets_ok = 1;\n"
        "    canvas.close();\n"
        "  });\n";

    qianjs::test::TestRuntime rt({"prog"}, {});
    ASSERT_TRUE(qianjs::test::run_module(rt.engine(), "kontra_assets_test.mjs", js));
    rt.drain();

    bool ok = false;
    EXPECT_EQ(qianjs::test::global_int(rt.engine(), "__img_w", &ok), 1);
    EXPECT_TRUE(ok);
    EXPECT_EQ(qianjs::test::global_int(rt.engine(), "__img_h", &ok), 1);
    EXPECT_TRUE(ok);
    EXPECT_EQ(qianjs::test::global_int(rt.engine(), "__data_level", &ok), 42);
    EXPECT_TRUE(ok);
    EXPECT_EQ(qianjs::test::global_int(rt.engine(), "__kontra_assets_ok", &ok), 1);
    EXPECT_TRUE(ok);

    std::error_code ec;
    fs::remove_all(root, ec);
}
