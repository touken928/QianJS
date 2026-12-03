#include "modules/web.h"

#include <qjs/module.h>
#include <qjs/value.h>

#include <functional>

namespace {

constexpr const char* kWebShimModule = R"JS(
import * as consoleMod from 'console';
import * as timersMod from 'timers';
import * as canvasMod from 'canvas';
import * as fsMod from 'fs';
import * as processMod from 'process';

if (!globalThis.__qianjsWebInstalled) {
    globalThis.__qianjsWebInstalled = true;

    class EventTarget {
        constructor() {
            this._listeners = new Map();
        }
        addEventListener(type, fn) {
            if (typeof fn !== 'function') return;
            let list = this._listeners.get(type);
            if (!list) {
                list = [];
                this._listeners.set(type, list);
            }
            if (!list.includes(fn)) {
                list.push(fn);
            }
        }
        removeEventListener(type, fn) {
            const list = this._listeners.get(type);
            if (!list) return;
            const idx = list.indexOf(fn);
            if (idx >= 0) {
                list.splice(idx, 1);
            }
        }
        dispatchEvent(event) {
            if (!event || !event.type) return true;
            const list = this._listeners.get(event.type);
            if (!list) return true;
            for (const fn of list.slice()) {
                fn.call(this, event);
            }
            return true;
        }
    }

    function normalizeSlash(p) {
        return String(p || '').replace(/\\/g, '/');
    }

    function cwdBaseUrl() {
        let c = normalizeSlash(processMod.cwd());
        if (!c.startsWith('/')) c = '/' + c;
        if (!c.endsWith('/')) c += '/';
        return 'file://' + c;
    }

    function resolvePathSegments(rawPath) {
        const parts = String(rawPath || '').split('/');
        const out = [];
        for (let i = 0; i < parts.length; i++) {
            const seg = parts[i];
            if (!seg || seg === '.') continue;
            if (seg === '..') {
                if (out.length > 0) out.pop();
            } else {
                out.push(seg);
            }
        }
        return '/' + out.join('/');
    }

    class URLShim {
        constructor(input, base) {
            const str = String(input || '');
            if (/^data:/i.test(str)) {
                this.protocol = 'data:';
                this.pathname = '';
                this.search = '';
                this.hash = '';
                this.href = str;
                return;
            }
            const schemeMatch = str.match(/^([a-zA-Z][a-zA-Z0-9+.-]*:)\/\/(.*)$/);
            if (schemeMatch) {
                this.protocol = schemeMatch[1].toLowerCase();
                const rest = normalizeSlash(schemeMatch[2]);
                this.pathname = resolvePathSegments(rest);
                this.search = '';
                this.hash = '';
                this.href = this.protocol + '//' + this.pathname;
                return;
            }
            const baseUrl = base ? new URLShim(base) : new URLShim(cwdBaseUrl());
            this.protocol = baseUrl.protocol;
            const norm = normalizeSlash(str);
            if (norm.startsWith('/')) {
                this.pathname = resolvePathSegments(norm);
            } else {
                const baseDir = baseUrl.pathname.endsWith('/')
                    ? baseUrl.pathname
                    : baseUrl.pathname.slice(0, baseUrl.pathname.lastIndexOf('/') + 1);
                this.pathname = resolvePathSegments(baseDir + norm);
            }
            this.search = '';
            this.hash = '';
            this.href = this.protocol + '//' + this.pathname;
        }
        toString() {
            return this.href;
        }
    }

    function resolveLocalPath(raw) {
        let s = String(raw || '');
        if (s.startsWith('file://')) {
            s = s.slice(7);
            if (/^\/[A-Za-z]:\//.test(s)) {
                s = s.slice(1);
            }
        }
        try {
            s = decodeURIComponent(s);
        } catch (_) {
        }
        return s;
    }

    function decodeDataUrlBytes(uri) {
        const comma = uri.indexOf(',');
        if (comma < 0) return new Uint8Array(0);
        const meta = uri.slice(0, comma);
        const body = uri.slice(comma + 1);
        if (meta.indexOf(';base64') >= 0) {
            const chars = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';
            const clean = body.replace(/[^A-Za-z0-9+/=]/g, '');
            const bytes = [];
            for (let i = 0; i < clean.length; i += 4) {
                const a = chars.indexOf(clean[i]);
                const b = chars.indexOf(clean[i + 1]);
                const c = clean[i + 2] === '=' ? -1 : chars.indexOf(clean[i + 2]);
                const d = clean[i + 3] === '=' ? -1 : chars.indexOf(clean[i + 3]);
                const n = (a << 18) | (b << 12) | ((c < 0 ? 0 : c) << 6) | (d < 0 ? 0 : d);
                bytes.push((n >> 16) & 255);
                if (c >= 0) bytes.push((n >> 8) & 255);
                if (d >= 0) bytes.push(n & 255);
            }
            return new Uint8Array(bytes);
        }
        const decoded = decodeURIComponent(body);
        const arr = new Uint8Array(decoded.length);
        for (let i = 0; i < decoded.length; i++) {
            arr[i] = decoded.charCodeAt(i) & 255;
        }
        return arr;
    }

    class ImageShim extends EventTarget {
        constructor() {
            super();
            this._src = '';
            this._imageId = 0;
            this.width = 0;
            this.height = 0;
            this.naturalWidth = 0;
            this.naturalHeight = 0;
            this.complete = false;
            this.onload = null;
            this.onerror = null;
        }
        get src() {
            return this._src;
        }
        set src(value) {
            this._src = String(value || '');
            this.complete = false;
            const finishOk = (bytes) => {
                try {
                    const info = canvasMod.decodeImage(bytes);
                    this._imageId = info.id;
                    this.width = info.width;
                    this.height = info.height;
                    this.naturalWidth = info.width;
                    this.naturalHeight = info.height;
                    this.complete = true;
                    const ev = { type: 'load', target: this };
                    if (typeof this.onload === 'function') this.onload(ev);
                    this.dispatchEvent(ev);
                } catch (err) {
                    const ev = { type: 'error', target: this, error: err };
                    if (typeof this.onerror === 'function') this.onerror(ev);
                    this.dispatchEvent(ev);
                }
            };
            const finishErr = (err) => {
                const ev = { type: 'error', target: this, error: err };
                if (typeof this.onerror === 'function') this.onerror(ev);
                this.dispatchEvent(ev);
            };
            if (this._src.startsWith('data:')) {
                Promise.resolve().then(() => finishOk(decodeDataUrlBytes(this._src)));
                return;
            }
            const path = resolveLocalPath(this._src);
            fsMod.readFileBytes(path).then(finishOk, finishErr);
        }
    }

    class AudioShim extends EventTarget {
        constructor(src) {
            super();
            this.src = src || '';
            this.readyState = 0;
        }
        canPlayType() { return ''; }
        load() {}
        play() { return Promise.resolve(); }
        pause() {}
    }

    const storageMap = new Map();
    const localStorageObj = {
        getItem(k) {
            const key = String(k);
            return storageMap.has(key) ? storageMap.get(key) : null;
        },
        setItem(k, v) {
            storageMap.set(String(k), String(v));
        },
        removeItem(k) {
            storageMap.delete(String(k));
        },
        clear() {
            storageMap.clear();
        },
        get length() {
            return storageMap.size;
        },
    };

    function makeFetchResponse(url, path, buf) {
        return {
            ok: true,
            status: 200,
            url: String(url),
            clone() {
                return makeFetchResponse(url, path, buf);
            },
            arrayBuffer() {
                return Promise.resolve(buf);
            },
            text() {
                return fsMod.readFile(path);
            },
            json() {
                return fsMod.readFile(path).then((s) => JSON.parse(s));
            },
        };
    }

    function fetchShim(url) {
        const path = resolveLocalPath(url);
        return fsMod.readFileBytes(path).then((buf) => makeFetchResponse(url, path, buf));
    }

    const winTarget = new EventTarget();
    const docTarget = new EventTarget();
    let primaryCanvas = null;

    function toDomEvent(ev, target) {
        const base = Object.assign({
            target,
            currentTarget: target,
            preventDefault() {},
            stopPropagation() {},
        }, ev);
        if (ev.type === 'mousemove') {
            base.clientX = ev.x;
            base.clientY = ev.y;
            base.offsetX = ev.x;
            base.offsetY = ev.y;
            base.pageX = ev.x;
            base.pageY = ev.y;
        } else if (ev.type === 'mousedown' || ev.type === 'mouseup') {
            base.clientX = ev.x;
            base.clientY = ev.y;
            base.offsetX = ev.x;
            base.offsetY = ev.y;
            base.pageX = ev.x;
            base.pageY = ev.y;
            base.button = ev.buttonId > 0 ? ev.buttonId - 1 : 0;
        } else if (ev.type === 'keydown' || ev.type === 'keyup') {
            if (!base.code) base.code = ev.key;
            base.keyCode = ev.sym;
            base.which = ev.sym;
        }
        return base;
    }

    function attachDomMethods(node, et) {
        node.attributes = node.attributes || {};
        node.children = node.children || [];
        if (node.isConnected === undefined) node.isConnected = false;
        node.setAttribute = function(name, value) {
            this.attributes[String(name)] = String(value === undefined ? '' : value);
        };
        node.removeAttribute = function(name) {
            delete this.attributes[String(name)];
        };
        node.getAttribute = function(name) {
            const k = String(name);
            return Object.prototype.hasOwnProperty.call(this.attributes, k) ? this.attributes[k] : null;
        };
        node.hasAttribute = function(name) {
            return Object.prototype.hasOwnProperty.call(this.attributes, String(name));
        };
        node.appendChild = function(el) {
            if (el && typeof el === 'object') {
                if (el.parentNode && el.parentNode !== this && typeof el.parentNode.removeChild === 'function') {
                    el.parentNode.removeChild(el);
                }
                el.parentNode = this;
                el.isConnected = !!this.isConnected;
                if (!this.children.includes(el)) {
                    this.children.push(el);
                }
            }
            return el;
        };
        node.append = function(...nodes) {
            for (const el of nodes) {
                this.appendChild(el);
            }
        };
        node.after = function(...nodes) {
            const parent = this.parentNode || bodyObj;
            if (!parent || !Array.isArray(parent.children)) return;
            for (const el of nodes) {
                if (el && typeof el === 'object') {
                    if (el.parentNode && typeof el.parentNode.removeChild === 'function') {
                        el.parentNode.removeChild(el);
                    }
                    el.parentNode = parent;
                    el.isConnected = !!parent.isConnected;
                    let idx = parent.children.indexOf(this);
                    if (idx < 0) idx = parent.children.length - 1;
                    parent.children.splice(idx + 1, 0, el);
                }
            }
        };
        node.removeChild = function(el) {
            const idx = this.children.indexOf(el);
            if (idx >= 0) this.children.splice(idx, 1);
            if (el && typeof el === 'object') {
                el.parentNode = null;
                el.isConnected = false;
            }
            return el;
        };
        node.remove = function() {
            if (this.parentNode && typeof this.parentNode.removeChild === 'function') {
                this.parentNode.removeChild(this);
            }
            this.isConnected = false;
        };
        node.querySelectorAll = function(sel) {
            const s = String(sel || '');
            if (s.includes('data-kontra')) {
                return this.children.filter((c) => c && typeof c.hasAttribute === 'function' && c.hasAttribute('data-kontra'));
            }
            return [];
        };
        node.querySelector = function(sel) {
            const list = this.querySelectorAll(sel);
            return list.length > 0 ? list[0] : null;
        };
        if (et) {
            node.addEventListener = (type, fn) => et.addEventListener(type, fn);
            node.removeEventListener = (type, fn) => et.removeEventListener(type, fn);
            node.dispatchEvent = (ev) => et.dispatchEvent(ev);
        }
        return node;
    }

    const bodyObj = attachDomMethods({
        style: {},
        nodeName: 'BODY',
        isConnected: true,
        contains() { return true; },
    }, docTarget);

    function makeDomStub(tag) {
        const et = new EventTarget();
        return attachDomMethods({
            nodeName: String(tag || 'DIV').toUpperCase(),
            style: {},
            parentNode: null,
            isConnected: false,
            textContent: '',
            tabIndex: 0,
            focus() { documentObj.activeElement = this; },
            blur() {},
        }, et);
    }

    function wrapCanvas(raw) {
        const et = new EventTarget();
        let cachedCtx = null;
        const wrapper = attachDomMethods({
            nodeName: 'CANVAS',
            dir: 'ltr',
            parentNode: bodyObj,
            isConnected: true,
            tabIndex: 0,
            style: {},
            get width() { return raw.width; },
            set width(v) { raw.width = v; },
            get height() { return raw.height; },
            set height(v) { raw.height = v; },
            getContext(type) {
                if (type !== '2d') return null;
                if (!cachedCtx) {
                    cachedCtx = raw.getContext('2d');
                    cachedCtx.canvas = wrapper;
                }
                return cachedCtx;
            },
            getBoundingClientRect() {
                return { left: 0, top: 0, right: raw.width, bottom: raw.height, width: raw.width, height: raw.height };
            },
            focus() { documentObj.activeElement = wrapper; },
            blur() {},
            present() { raw.present(); },
            close() { raw.close(); },
            isKeyDown(k) { return raw.isKeyDown(k); },
            _raw: raw,
        }, et);
        bodyObj.appendChild(wrapper);
        raw.onEvent((ev) => {
            const domEv = toDomEvent(ev, wrapper);
            et.dispatchEvent(domEv);
            winTarget.dispatchEvent(domEv);
            docTarget.dispatchEvent(domEv);
            if (ev.type === 'resize') {
                globalThis.innerWidth = raw.width;
                globalThis.innerHeight = raw.height;
            }
        });
        if (!primaryCanvas) {
            primaryCanvas = wrapper;
            globalThis.innerWidth = raw.width;
            globalThis.innerHeight = raw.height;
        }
        return wrapper;
    }

    const documentObj = {
        body: bodyObj,
        activeElement: bodyObj,
        createElement(tag) {
            if (String(tag).toLowerCase() === 'canvas') {
                return wrapCanvas(canvasMod.createCanvas(480, 320, { title: 'QianJS' }));
            }
            return makeDomStub(tag);
        },
        querySelector(sel) {
            if (!primaryCanvas && String(sel || '').toLowerCase().indexOf('canvas') >= 0) {
                return wrapCanvas(canvasMod.createCanvas(480, 320, { title: 'QianJS' }));
            }
            return primaryCanvas;
        },
        getElementById() {
            if (!primaryCanvas) {
                return wrapCanvas(canvasMod.createCanvas(480, 320, { title: 'QianJS' }));
            }
            return primaryCanvas;
        },
        addEventListener(type, fn) { docTarget.addEventListener(type, fn); },
        removeEventListener(type, fn) { docTarget.removeEventListener(type, fn); },
        dispatchEvent(ev) { return docTarget.dispatchEvent(ev); },
    };

    globalThis.EventTarget = EventTarget;
    globalThis.Image = ImageShim;
    globalThis.Audio = AudioShim;
    globalThis.URL = URLShim;
    globalThis.fetch = fetchShim;
    globalThis.localStorage = localStorageObj;
    globalThis.console = consoleMod;
    globalThis.setTimeout = timersMod.setTimeout;
    globalThis.clearTimeout = timersMod.clearTimeout;
    globalThis.setInterval = timersMod.setInterval;
    globalThis.clearInterval = timersMod.clearInterval;
    globalThis.requestAnimationFrame = timersMod.requestAnimationFrame;
    globalThis.cancelAnimationFrame = timersMod.cancelAnimationFrame;
    globalThis.performance = { now: timersMod.now };
    globalThis.devicePixelRatio = 1;
    if (globalThis.innerWidth === undefined) globalThis.innerWidth = 480;
    if (globalThis.innerHeight === undefined) globalThis.innerHeight = 320;
    globalThis.location = { href: cwdBaseUrl() };
    globalThis.getComputedStyle = () => ({ getPropertyValue() { return '0px'; } });
    globalThis.addEventListener = (type, fn) => winTarget.addEventListener(type, fn);
    globalThis.removeEventListener = (type, fn) => winTarget.removeEventListener(type, fn);
    globalThis.dispatchEvent = (ev) => winTarget.dispatchEvent(ev);
    globalThis.window = globalThis;
    globalThis.self = globalThis;
    globalThis.document = documentObj;
    globalThis.navigator = { userAgent: 'QianJS' };
}
export {};
)JS";

} // namespace

namespace qianjs::modules {

bool install_web_globals(qjs::Engine& engine) {
    return engine.evalModule("__qianjs_web_shim__.mjs", kWebShimModule).success;
}

} // namespace qianjs::modules

const char* WebPlugin::name() const {
    return "web";
}

void WebPlugin::install(qjs::Context& ctx, qjs::Module& root) {
    qjs::Engine& eng = ctx.engine();
    auto& m = root.module("web");

    m.func("installGlobals", std::function<qjs::Value()>([&eng]() -> qjs::Value {
        if (!qianjs::modules::install_web_globals(eng)) {
            return eng.throwTypeError("installGlobals failed");
        }
        return eng.undefined();
    }));
}
