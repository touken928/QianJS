/**
 * 弹球打砖块 — Kontra.js 示例（内置 `'kontra'`）。
 *
 * 控制：鼠标或 A/D / 左右方向键移动挡板，R 重开，Esc 退出
 * 运行：`qianjs run examples/breakout.js`
 * 无头：`QIANJS_NULL_UI=1 qianjs run examples/breakout.js 128`
 */
import {
    init,
    Sprite,
    GameLoop,
    Text,
    initKeys,
    keyPressed,
    onKey,
    initPointer,
    getPointer,
    collides,
} from 'kontra';
import { argv as argvFn } from 'process';

const W = 480;
const H = 420;
const PADDLE_W = 88;
const PADDLE_H = 10;
const PADDLE_Y = H - 36;
const BALL_R = 6;
const BRICK_ROWS = 5;
const BRICK_COLS = 10;
const BRICK_H = 20;
const BRICK_TOP = 56;
const BRICK_GAP = 4;
const BRICK_MARGIN = 16;
const BRICK_W = (W - 2 * BRICK_MARGIN - (BRICK_COLS - 1) * BRICK_GAP) / BRICK_COLS;
const ROW_COLORS = ['#f87171', '#fb923c', '#facc15', '#4ade80', '#38bdf8'];

const argv = argvFn();
const maxFrames = argv.length > 1 ? parseInt(argv[1], 10) : -1;
const cap = Number.isFinite(maxFrames) && maxFrames > 0 ? maxFrames : -1;

const { canvas, context } = init();
canvas.width = W;
canvas.height = H;

initKeys();
initPointer();
const pointer = getPointer();
let lastPointerX = pointer.x;

const paddle = Sprite({
    x: (W - PADDLE_W) / 2,
    y: PADDLE_Y,
    width: PADDLE_W,
    height: PADDLE_H,
    color: '#38bdf8',
});

const ball = Sprite({
    x: W / 2 - BALL_R,
    y: PADDLE_Y - BALL_R * 2 - 8,
    width: BALL_R * 2,
    height: BALL_R * 2,
    radius: BALL_R,
    color: '#fde047',
    dx: 3.6,
    dy: -4.3,
    render() {
        const c = this.context;
        c.beginPath();
        c.arc(this.radius, this.radius, this.radius, 0, Math.PI * 2);
        c.fillStyle = this.color;
        c.fill();
    },
});

const hudText = Text({
    text: 'Score: 0',
    font: '16px sans-serif',
    color: '#e2e8f0',
    x: 16,
    y: 14,
});

const statusText = Text({
    text: '',
    font: '20px sans-serif',
    color: '#f8fafc',
    x: W / 2,
    y: H * 0.52,
    anchor: { x: 0.5, y: 0.5 },
    textAlign: 'center',
});

let bricks = [];
let score = 0;
let phase = 'play';
let running = true;
let frame = 0;

function reset() {
    bricks = [];
    for (let row = 0; row < BRICK_ROWS; row++) {
        for (let col = 0; col < BRICK_COLS; col++) {
            bricks.push(Sprite({
                x: BRICK_MARGIN + col * (BRICK_W + BRICK_GAP),
                y: BRICK_TOP + row * (BRICK_H + BRICK_GAP),
                width: BRICK_W,
                height: BRICK_H,
                color: ROW_COLORS[row % ROW_COLORS.length],
            }));
        }
    }
    paddle.x = (W - PADDLE_W) / 2;
    ball.x = W / 2 - BALL_R;
    ball.y = PADDLE_Y - BALL_R * 2 - 8;
    ball.dx = 3.6;
    ball.dy = -4.3;
    score = 0;
    phase = 'play';
    hudText.text = 'Score: 0';
    statusText.text = '';
}

function stop() {
    if (!running) return;
    running = false;
    loop.stop();
    canvas.close();
}

window.addEventListener('close', stop);
window.addEventListener('quit', stop);
onKey('esc', stop);
onKey('r', reset);

function updatePaddle() {
    const speed = 7;
    if (keyPressed('arrowleft') || keyPressed('a')) paddle.x -= speed;
    if (keyPressed('arrowright') || keyPressed('d')) paddle.x += speed;
    if (pointer.x !== lastPointerX) {
        lastPointerX = pointer.x;
        paddle.x = pointer.x - PADDLE_W / 2;
    }
    paddle.x = Math.max(0, Math.min(W - PADDLE_W, paddle.x));
}

function resolveBrickBounce(b) {
    const cx = ball.x + BALL_R;
    const cy = ball.y + BALL_R;
    const overlapL = (cx + BALL_R) - b.x;
    const overlapR = (b.x + b.width) - (cx - BALL_R);
    const overlapT = (cy + BALL_R) - b.y;
    const overlapB = (b.y + b.height) - (cy - BALL_R);
    if (Math.min(overlapL, overlapR) < Math.min(overlapT, overlapB)) {
        ball.dx *= -1;
    } else {
        ball.dy *= -1;
    }
}

reset();

const loop = GameLoop({
    update() {
        if (!running) return;

        updatePaddle();

        if (phase === 'play') {
            ball.update();

            if (ball.x < 0) {
                ball.x = 0;
                ball.dx *= -1;
            } else if (ball.x + ball.width > W) {
                ball.x = W - ball.width;
                ball.dx *= -1;
            }
            if (ball.y < 0) {
                ball.y = 0;
                ball.dy *= -1;
            }

            if (ball.dy > 0 && collides(ball, paddle)) {
                ball.y = paddle.y - ball.height - 0.1;
                const offset = ((ball.x + BALL_R) - (paddle.x + PADDLE_W / 2)) / (PADDLE_W / 2);
                const speed = Math.hypot(ball.dx, ball.dy) || 5.5;
                const angle = Math.max(-1, Math.min(1, offset)) * (0.35 * Math.PI);
                ball.dx = Math.sin(angle) * speed;
                ball.dy = -Math.abs(Math.cos(angle) * speed);
            }

            for (let i = 0; i < bricks.length; i++) {
                const b = bricks[i];
                if (!b.isAlive()) continue;
                if (collides(ball, b)) {
                    resolveBrickBounce(b);
                    b.ttl = 0;
                    score += 10;
                    hudText.text = `Score: ${score}`;
                    break;
                }
            }

            bricks = bricks.filter((b) => b.isAlive());
            if (bricks.length === 0) {
                phase = 'won';
                statusText.text = 'YOU WIN! Press R to restart';
            } else if (ball.y > H) {
                phase = 'lost';
                statusText.text = 'GAME OVER — Press R to restart';
            }
        }

        frame += 1;
        if (cap > 0 && frame >= cap) {
            stop();
        }
    },
    render() {
        context.fillStyle = '#141720';
        context.fillRect(0, 0, W, H);
        context.fillStyle = '#1e2433';
        context.fillRect(0, 0, W, 44);

        for (let i = 0; i < bricks.length; i++) {
            bricks[i].render();
        }
        paddle.render();
        ball.render();
        hudText.render();

        if (phase !== 'play') {
            context.fillStyle = 'rgba(10, 12, 18, 0.65)';
            context.fillRect(0, BRICK_TOP - 8, W, H - BRICK_TOP + 8);
            statusText.render();
        }
    },
});

loop.start();
