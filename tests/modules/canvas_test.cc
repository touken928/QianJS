#include "modules/test_harness.h"

#include <gtest/gtest.h>

#include <cstdlib>

TEST(NativeCanvasModule, StandardCanvas2dPropertiesAndPaths) {
    (void)setenv("QIANJS_NULL_UI", "1", 1);

    const char* src = R"(
import * as canvas from 'canvas';
const c = canvas.createCanvas(64, 48, { title: 'test' });
const ctx = c.getContext('2d');
if (!ctx) throw new Error('no 2d');

ctx.fillStyle = 'rgb(10, 20, 30)';
ctx.strokeStyle = '#ff00aa';
ctx.lineWidth = 2.5;
ctx.font = '18px sans-serif';
ctx.globalAlpha = 0.75;
ctx.textAlign = 'center';
ctx.textBaseline = 'middle';
ctx.imageSmoothingEnabled = false;

if (ctx.lineWidth !== 2.5) throw new Error('lineWidth');
if (ctx.font !== '18px sans-serif') throw new Error('font');
if (Math.abs(ctx.globalAlpha - 0.75) > 1e-5) throw new Error('globalAlpha');
if (ctx.textAlign !== 'center') throw new Error('textAlign');
if (ctx.textBaseline !== 'middle') throw new Error('textBaseline');
if (ctx.imageSmoothingEnabled !== false) throw new Error('imageSmoothingEnabled');

ctx.clearRect(0, 0, 64, 48);
ctx.fillRect(2, 2, 10, 10);
ctx.strokeRect(4, 4, 12, 12);
ctx.beginPath();
ctx.moveTo(0, 0);
ctx.lineTo(10, 10);
ctx.quadraticCurveTo(15, 5, 20, 10);
ctx.bezierCurveTo(25, 0, 30, 20, 35, 10);
ctx.arc(32, 24, 8, 0, Math.PI * 2, false);
ctx.rect(1, 1, 5, 5);
ctx.closePath();
ctx.fill();
ctx.stroke();

ctx.save();
ctx.setTransform(1, 0, 0, 1, 4, 5);
ctx.fillText('hi', 10, 10);
ctx.strokeText('ho', 10, 20);
ctx.resetTransform();
ctx.restore();

const m = ctx.measureText('hello');
if (!(m.width > 0)) throw new Error('measureText');
globalThis.__canvas_std_ok = 1;
c.close();
)";

    qianjs::test::TestRuntime rt({"prog"}, {});
    ASSERT_TRUE(qianjs::test::run_module(rt.engine(), "canvas_std_test.js", src));
    rt.drain();

    bool ok = false;
    EXPECT_EQ(qianjs::test::global_int(rt.engine(), "__canvas_std_ok", &ok), 1);
    EXPECT_TRUE(ok);
}

TEST(NativeCanvasModule, RequestAnimationFrameLoopWithCanvas) {
    (void)setenv("QIANJS_NULL_UI", "1", 1);

    const char* src = R"(
import * as canvas from 'canvas';
import { requestAnimationFrame } from 'timers';

const c = canvas.createCanvas(80, 60, { title: 'raf' });
const ctx = c.getContext('2d');
let frames = 0;

function tick() {
  frames += 1;
  ctx.fillStyle = '#223344';
  ctx.fillRect(0, 0, c.width, c.height);
  globalThis.__raf_canvas_frames = frames;
  if (frames < 5) {
    requestAnimationFrame(tick);
  } else {
    c.close();
  }
}

requestAnimationFrame(tick);
)";

    qianjs::test::TestRuntime rt({"prog"}, {});
    ASSERT_TRUE(qianjs::test::run_module(rt.engine(), "canvas_raf_test.js", src));
    rt.drain();

    bool ok = false;
    EXPECT_EQ(qianjs::test::global_int(rt.engine(), "__raf_canvas_frames", &ok), 5);
    EXPECT_TRUE(ok);
}

TEST(NativeWebModule, AutoInstalledDomCanvasShim) {
    (void)setenv("QIANJS_NULL_UI", "1", 1);

    const char* src = R"(
if (typeof window !== 'object' || window !== globalThis) throw new Error('window');
if (typeof performance.now !== 'function') throw new Error('performance.now');

const cvs = document.createElement('canvas');
cvs.width = 120;
cvs.height = 90;
if (cvs.width !== 120 || cvs.height !== 90) throw new Error('resize');

const ctx = cvs.getContext('2d');
if (!ctx || ctx.canvas !== cvs) throw new Error('ctx.canvas');

let seen = 0;
window.addEventListener('custom', (ev) => { seen = ev.val; });
window.dispatchEvent({ type: 'custom', val: 7 });
if (seen !== 7) throw new Error('EventTarget');

let ticks = 0;
function loop() {
  ticks += 1;
  ctx.fillStyle = 'rgb(0, 128, 255)';
  ctx.beginPath();
  ctx.arc(40, 40, 10, 0, Math.PI * 2);
  ctx.fill();
  globalThis.__web_ticks = ticks;
  if (ticks < 3) {
    requestAnimationFrame(loop);
  } else {
    cvs.close();
  }
}
requestAnimationFrame(loop);
)";

    qianjs::test::TestRuntime rt({"prog"}, {});
    ASSERT_TRUE(qianjs::test::run_module(rt.engine(), "web_shim_test.js", src));
    rt.drain();

    bool ok = false;
    EXPECT_EQ(qianjs::test::global_int(rt.engine(), "__web_ticks", &ok), 3);
    EXPECT_TRUE(ok);
}
