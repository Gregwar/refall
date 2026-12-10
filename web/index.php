<?php
// Refall, the web version's page. Its threads need a cross-origin isolated page: these headers make it one (the
// service worker, sw.js, adds them where PHP's headers don't reach, e.g. a host serving only static files; it also
// keeps the game on the device, so it installs as an app and starts offline).
// Cross-Origin-Resource-Policy: cross-origin lets another site's isolated page frame the game (the itch.io page,
// tools/itch.sh: its frame then needs allow="cross-origin-isolated"; the opener policy only counts at the top level).
header('Cross-Origin-Opener-Policy: same-origin');
header('Cross-Origin-Embedder-Policy: require-corp');
header('Cross-Origin-Resource-Policy: cross-origin');
// PHP's own server (php -S HOST:PORT -t SITE SITE/index.php) runs this for every request: the other files go out
// from here with the headers too (the workers' refall.js needs them; Apache's come from .htaccess).
if (PHP_SAPI === 'cli-server') {
    $path = rawurldecode(parse_url($_SERVER['REQUEST_URI'], PHP_URL_PATH));
    $file = realpath(__DIR__ . $path);
    if ($path !== '/' && $file !== false && is_file($file) && strpos($file, __DIR__ . DIRECTORY_SEPARATOR) === 0
        && basename($file) !== 'index.php') {
        $types = ['js' => 'text/javascript', 'wasm' => 'application/wasm', 'data' => 'application/octet-stream',
                  'mp3' => 'audio/mpeg', 'png' => 'image/png', 'html' => 'text/html',
                  'webmanifest' => 'application/manifest+json'];
        $ext = strtolower(pathinfo($file, PATHINFO_EXTENSION));
        header('Cross-Origin-Resource-Policy: cross-origin');
        header('Content-Type: ' . ($types[$ext] ?? 'application/octet-stream'));
        header('Content-Length: ' . filesize($file));
        readfile($file);
        return;
    }
    if ($path !== '/' && $path !== '/index.php') {
        http_response_code(404);
        return;
    }
}
?>
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Refall</title>
<link rel="icon" href="icon.png">
<link rel="apple-touch-icon" href="icon-192.png">
<link rel="manifest" href="manifest.webmanifest">
<meta name="theme-color" content="#000000">
<meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-capable" content="yes">
<script>
  // The service worker (sw.js): the headers the threads need where the server sent none (the page then reloads once
  // under it), and the game kept on the device. A new version of the site waits until the next start; caught here
  // before the game runs, it takes over at once (the page reloads to it).
  if ("serviceWorker" in navigator && isSecureContext) {
    const sw = navigator.serviceWorker, had = !!sw.controller;
    const reload = (why) => { if (sessionStorage.getItem("refall-reload") !== why) { sessionStorage.setItem("refall-reload", why); location.reload(); } };
    if (crossOriginIsolated) sessionStorage.removeItem("refall-reload");
    sw.addEventListener("controllerchange", () => {
      if (!crossOriginIsolated) reload("isolate");
      else if (had && !window.refallStarted) reload("update");
    });
    sw.register("sw.js").then((reg) => {
      if (!crossOriginIsolated && sw.controller) reload("isolate");
      const take = (w) => { if (w && !window.refallStarted && sw.controller) w.postMessage("skipWaiting"); };
      take(reg.waiting);
      reg.addEventListener("updatefound", () => {
        const w = reg.installing;
        w && w.addEventListener("statechange", () => { if (w.state === "installed") take(w); });
      });
    }).catch((e) => console.warn("[web] service worker:", e));
  }
</script>
<style>
  html, body { margin: 0; height: 100%; background: #000; overflow: hidden; }
  canvas { display: block; position: fixed; inset: 0; width: 100vw; height: 100vh; outline: none; }
  #cover { position: fixed; inset: 0; display: flex; flex-direction: column; align-items: center; justify-content: center;
           gap: 28px; color: #fff; font: 15px/1.5 system-ui, sans-serif; background: #000; cursor: pointer; text-align: center; }
  #cover img { width: 128px; }
  #cover .title { font-size: 44px; letter-spacing: .35em; font-weight: 300; margin: -12px 0 8px .35em; }
  #cover .go { letter-spacing: .3em; font-size: 18px; }
  #cover .note { opacity: .55; max-width: 560px; padding: 0 16px; }
  #cover.loading { cursor: progress; }
  #cover .install { letter-spacing: .25em; font-size: 13px; padding: 10px 22px; border: 1px solid rgba(255,255,255,.45);
                    border-radius: 22px; opacity: .8; }
  #cover .install:hover { opacity: 1; background: rgba(255,255,255,.08); }
  #cover .install[hidden] { display: none; }
  #cover.hidden { display: none; }
  /* the touch pad: shown on touch screens once the game runs, over the canvas */
  #pad { position: fixed; inset: 0; pointer-events: none; display: none; user-select: none; -webkit-user-select: none;
         touch-action: none; font: 600 13px/1 system-ui, sans-serif; letter-spacing: .12em; color: rgba(255,255,255,.85); }
  #pad.on { display: block; }
  #pad .b { position: absolute; pointer-events: auto; touch-action: none; display: flex; align-items: center; justify-content: center;
            border: 2px solid rgba(255,255,255,.35); background: rgba(255,255,255,.08); border-radius: 50%;
            -webkit-tap-highlight-color: transparent; }
  #pad .b.down { background: rgba(255,255,255,.35); }
  #dpad { position: absolute; left: max(18px, env(safe-area-inset-left)); bottom: 18px; width: 168px; height: 168px;
          pointer-events: auto; touch-action: none; }
  #dpad div { position: absolute; width: 56px; height: 56px; border: 2px solid rgba(255,255,255,.35);
              background: rgba(255,255,255,.08); border-radius: 12px; display: flex; align-items: center; justify-content: center; }
  #dpad div.down { background: rgba(255,255,255,.35); }
  #dpad .u { left: 56px; top: 0; } #dpad .d { left: 56px; bottom: 0; } #dpad .l { left: 0; top: 56px; } #dpad .r { right: 0; top: 56px; }
  #pad .a { right: max(18px, env(safe-area-inset-right)); bottom: 70px; width: 72px; height: 72px; }
  #pad .bb { right: calc(max(18px, env(safe-area-inset-right)) + 84px); bottom: 22px; width: 72px; height: 72px; }
  #pad .x { right: calc(max(18px, env(safe-area-inset-right)) + 96px); bottom: 110px; width: 56px; height: 56px; font-size: 12px; }
  #pad .hold { right: calc(max(18px, env(safe-area-inset-right)) + 8px); bottom: 168px; width: 64px; height: 40px; border-radius: 20px; }
  #pad .start { right: calc(max(18px, env(safe-area-inset-right)) + 8px); bottom: 264px; width: 64px; height: 30px; border-radius: 15px; font-size: 11px; }
  #pad .full { right: max(10px, env(safe-area-inset-right)); top: 10px; width: 38px; height: 38px; border-radius: 10px; font-size: 18px; }
</style>
</head>
<body>
<canvas id="canvas" tabindex="0" oncontextmenu="event.preventDefault()"></canvas>
<div id="cover">
  <img src="icon.png" alt=""><div class="title">REFALL</div>
  <div class="go" id="status">LOADING...</div>
  <div class="install" id="install" hidden>INSTALL AS AN APP</div>
  <div class="note">The Voyage, in your browser. Keyboard, gamepad, or the touch pad on a phone; F for full screen.<br>
  Best in Chrome or Edge.</div>
</div>
<div id="pad">
  <div id="dpad"><div class="u">&#9650;</div><div class="l">&#9664;</div><div class="r">&#9654;</div><div class="d">&#9660;</div></div>
  <div class="b a" data-b="0">A</div>
  <div class="b bb" data-b="1">B</div>
  <div class="b x" data-b="2">X</div>
  <div class="b hold" data-b="4">HOLD</div>
  <div class="b start" data-b="9">PAUSE</div>
  <div class="b full" data-full>&#x26F6;</div>
</div>
<script>
  const cover = document.getElementById("cover"), status = document.getElementById("status");
  const canvas = document.getElementById("canvas");
  // where the device has several GPUs, the browser is asked for the fast one (a hint: it has the last word). GLFW's port
  // has no setting for it, so it is added to what the game asks of its context. A browser that can't honour the GPU's
  // choice (Chrome on Vulkan with two GPUs: no context at all) is asked again without it. (The canvas keeps its alpha:
  // the game copies its frame into RGBA textures, which an RGB canvas can't be copied into.)
  // OPTIONS > GRAPHICS > GPU: POWER SAVING asks for the low-power one instead (the game keeps the choice here).
  canvas.getContext = (type, attrs) => {
    const get = HTMLCanvasElement.prototype.getContext;
    let power = "high-performance";
    try { if (localStorage.getItem("refallGpu") === "low-power") power = "low-power"; } catch (e) {}
    return get.call(canvas, type, { ...attrs, powerPreference: power }) ||
           get.call(canvas, type, attrs);
  };
  let ready = false, started = false;
  // the browser lets a page play sound only after a click or a key: the game starts on one
  function start() {
    if (!ready || started) return;
    started = window.refallStarted = true;
    cover.classList.add("hidden");
    // (the saves and the songs kept on the device: asked not to be cleared when the browser runs short of space)
    if (navigator.storage && navigator.storage.persist) navigator.storage.persist().catch(() => {});
    canvas.focus();
    // (?args=...: the game's command line, for testing, e.g. ?args=--stage 2:1 --universe NOTEPAD)
    const args = new URLSearchParams(location.search).get("args");
    Module.callMain(args ? args.split(" ").filter((a) => a) : []);
    showPad();
  }

  // ---- The touch pad: a standard gamepad the page makes up (A rotates, B rotates back, X opens a Voyage stage on its
  // songs (and rotates back in play), the cross moves and drops,
  // HOLD, PAUSE), added to the browser's own gamepads, so the game reads it as any other.
  const touch = matchMedia("(pointer: coarse)").matches || "ontouchstart" in window;
  const vpad = { id: "Touch pad (STANDARD GAMEPAD)", index: 3, connected: true, mapping: "standard", timestamp: 0,
                 axes: [0, 0, 0, 0], buttons: Array.from({ length: 17 }, () => ({ pressed: false, touched: false, value: 0 })) };
  function setButton(b, on) {
    vpad.buttons[b] = { pressed: on, touched: on, value: on ? 1 : 0 };
    vpad.timestamp = performance.now();
  }
  if (touch && navigator.getGamepads) {
    const real = navigator.getGamepads.bind(navigator);
    navigator.getGamepads = () => { const l = Array.from(real()); while (l.length < 4) l.push(null); if (!l[3]) l[3] = vpad; return l; };
    const pad = document.getElementById("pad");
    pad.addEventListener("contextmenu", (e) => e.preventDefault());
    for (const el of pad.querySelectorAll(".b[data-b]")) {
      const b = +el.dataset.b;
      el.addEventListener("pointerdown", (e) => { e.preventDefault(); el.setPointerCapture(e.pointerId); el.classList.add("down"); setButton(b, true); });
      const up = () => { el.classList.remove("down"); setButton(b, false); };
      el.addEventListener("pointerup", up);
      el.addEventListener("pointercancel", up);
    }
    // the cross: one finger slides between its arms (the arm under it is held)
    const dpad = document.getElementById("dpad"), arms = { u: 12, d: 13, l: 14, r: 15 };
    let held = null;
    function aim(e) {
      const r = dpad.getBoundingClientRect(), x = e.clientX - r.left - r.width / 2, y = e.clientY - r.top - r.height / 2;
      const arm = Math.hypot(x, y) < 14 ? null : Math.abs(x) > Math.abs(y) ? (x < 0 ? "l" : "r") : (y < 0 ? "u" : "d");
      if (arm === held) return;
      if (held) { setButton(arms[held], false); dpad.querySelector("." + held).classList.remove("down"); }
      held = arm;
      if (held) { setButton(arms[held], true); dpad.querySelector("." + held).classList.add("down"); }
    }
    dpad.addEventListener("pointerdown", (e) => { e.preventDefault(); dpad.setPointerCapture(e.pointerId); aim(e); });
    dpad.addEventListener("pointermove", (e) => { if (e.buttons || e.pointerType === "touch") aim(e); });
    const release = () => { if (held) { setButton(arms[held], false); dpad.querySelector("." + held).classList.remove("down"); held = null; } };
    dpad.addEventListener("pointerup", release);
    dpad.addEventListener("pointercancel", release);
    pad.querySelector("[data-full]").addEventListener("click", () => {
      if (document.fullscreenElement) document.exitFullscreen();
      else document.documentElement.requestFullscreen().catch(() => {});
    });
  }
  function showPad() {
    if (!touch) return;
    document.getElementById("pad").classList.add("on");
    const e = new Event("gamepadconnected"); // (the game listens once it runs)
    e.gamepad = vpad;
    dispatchEvent(e);
    watchPads();
  }
  // a real gamepad in use (a button pressed, a stick pushed) hides the touch pad; touching the screen brings it back
  function watchPads() {
    const pad = document.getElementById("pad"), real = navigator.getGamepads ? () => Array.from(navigator.getGamepads()) : () => [];
    const seen = new Map();
    (function poll() {
      for (const g of real()) {
        if (!g || g === vpad) continue;
        const busy = g.buttons.some((b) => b.pressed) || g.axes.some((a) => Math.abs(a) > 0.5);
        if (busy && seen.get(g.index) !== g.timestamp && pad.classList.contains("on")) {
          // (release any touch button still held, so nothing sticks while the pad is hidden)
          for (let b = 0; b < vpad.buttons.length; b++) if (vpad.buttons[b].pressed) setButton(b, false);
          for (const el of pad.querySelectorAll(".down")) el.classList.remove("down");
          document.getElementById("dpad").dispatchEvent(new Event("pointercancel"));
          pad.classList.remove("on");
        }
        seen.set(g.index, g.timestamp);
      }
      requestAnimationFrame(poll);
    })();
    addEventListener("touchstart", () => pad.classList.add("on"), { passive: true, capture: true });
  }
  cover.addEventListener("click", start);
  // installing as an app (where the browser offers it: Chrome, Edge, Android), from the cover
  const install = document.getElementById("install");
  let installPrompt = null;
  addEventListener("beforeinstallprompt", (e) => { e.preventDefault(); installPrompt = e; install.hidden = false; });
  addEventListener("appinstalled", () => { installPrompt = null; install.hidden = true; });
  install.addEventListener("click", (e) => {
    e.stopPropagation();
    if (!installPrompt) return;
    installPrompt.prompt();
    installPrompt.userChoice.finally(() => { installPrompt = null; install.hidden = true; });
  });
  addEventListener("keydown", (e) => { if (!started) { e.preventDefault(); start(); } });
  var Module = {
    canvas,
    noInitialRun: true,
    // (?env=NAME=VALUE,...: the game's test hooks' environment variables, for testing, e.g. ?env=REFALL_FX=drop)
    preRun: [() => {
      const env = new URLSearchParams(location.search).get("env");
      if (env && Module.ENV)
        for (const kv of env.split(",")) { const i = kv.indexOf("="); if (i > 0) Module.ENV[kv.slice(0, i)] = kv.slice(i + 1); }
    }],
    print: (t) => console.log(t),
    printErr: (t) => console.warn(t),
    setStatus: (t) => { if (!ready && t) status.textContent = t.replace(/\(.*\)/, "").toUpperCase() || "LOADING..."; },
    onRuntimeInitialized: () => { ready = true; cover.classList.remove("loading"); status.textContent = touch ? "TAP TO START" : "CLICK OR PRESS A KEY TO START"; },
  };
  // ---- ?diag: what the browser offers and what goes wrong, on a panel over the game (for devices without developer
  // tools, e.g. a console's browser: photograph it): WebGL 2 and its limits, the extensions, the canvas, the game's
  // last lines, the GL errors, the framebuffers the game draws into that aren't complete, a lost context.
  if (new URLSearchParams(location.search).has("diag")) {
    const box = document.createElement("div");
    box.style.cssText = "position:fixed;left:0;top:0;right:0;max-height:100%;overflow:hidden;z-index:999;font:11px/1.25 monospace;" +
                        "color:#9f9;background:rgba(0,0,0,.8);padding:4px 6px;white-space:pre-wrap;word-break:break-all;pointer-events:none";
    document.body.appendChild(box);
    const info = [], lines = [], problems = [];
    const show = () => {
      const c = canvas;
      box.textContent = info.join("\n") + "\ncanvas " + c.width + "x" + c.height + " css " + c.clientWidth + "x" + c.clientHeight +
        " dpr " + (Module.refallDpr || devicePixelRatio) + " screen " + screen.width + "x" + screen.height +
        "\n-- problems --\n" + (problems.join("\n") || "none") + "\n-- last lines --\n" + lines.join("\n");
    };
    const note = (t) => { lines.push(String(t).slice(0, 160)); if (lines.length > 18) lines.shift(); show(); };
    const problem = (t) => { if (problems.length < 14 && !problems.includes(t)) problems.push(t); show(); };
    info.push(navigator.userAgent, "isolated " + crossOriginIsolated + "  SharedArrayBuffer " + (typeof SharedArrayBuffer) +
              "  touch " + touch + "  pads " + (navigator.getGamepads ? navigator.getGamepads().filter((p) => p).length : "n/a"));
    try {
      const t = document.createElement("canvas").getContext("webgl2");
      if (!t) info.push("NO WEBGL 2");
      else {
        const e = t.getExtension("WEBGL_debug_renderer_info");
        info.push("GPU " + (e ? t.getParameter(e.UNMASKED_RENDERER_WEBGL) : t.getParameter(t.RENDERER)) + "  " + t.getParameter(t.VERSION));
        info.push("max texture " + t.getParameter(t.MAX_TEXTURE_SIZE) + "  renderbuffer " + t.getParameter(t.MAX_RENDERBUFFER_SIZE) +
                  "  samples " + t.getParameter(t.MAX_SAMPLES) + "  3D " + t.getParameter(t.MAX_3D_TEXTURE_SIZE) +
                  "  draw buffers " + t.getParameter(t.MAX_DRAW_BUFFERS) + "  viewport " + t.getParameter(t.MAX_VIEWPORT_DIMS).join("x") +
                  "  frag uniforms " + t.getParameter(t.MAX_FRAGMENT_UNIFORM_VECTORS) + "  textures " + t.getParameter(t.MAX_TEXTURE_IMAGE_UNITS));
        info.push("ext " + (t.getSupportedExtensions() || []).join(" "));
        const l = t.getExtension("WEBGL_lose_context");
        if (l) l.loseContext();
      }
    } catch (err) { info.push("webgl2 test failed: " + err); }
    show();
    const print = Module.print, printErr = Module.printErr;
    Module.print = (t) => { note(t); print(t); };
    Module.printErr = (t) => { note("! " + t); printErr(t); };
    const warn = console.warn.bind(console), error = console.error.bind(console);
    console.warn = (...a) => { note("! " + a.join(" ")); warn(...a); };
    console.error = (...a) => { note("!! " + a.join(" ")); error(...a); };
    addEventListener("error", (e) => problem("error: " + e.message));
    addEventListener("unhandledrejection", (e) => problem("rejection: " + (e.reason && e.reason.message || e.reason)));
    canvas.addEventListener("webglcontextlost", () => problem("CONTEXT LOST"));
    canvas.addEventListener("webglcontextcreationerror", (e) => problem("context creation error: " + e.statusMessage));
    // the framebuffers the game draws into, checked at their first draws (each one once complete)
    const P = WebGL2RenderingContext.prototype, ok = new WeakSet(), names = {};
    for (const k in P) if (/^(FRAMEBUFFER_|INVALID_|OUT_OF_MEMORY|CONTEXT_LOST)/.test(k) && typeof P[k] !== "function") try { names[P[k]] = k; } catch (e) {}
    let fbChecks = 0;
    const check = (gl) => {
      if (fbChecks > 4000) return;
      const fb = gl.getParameter(gl.DRAW_FRAMEBUFFER_BINDING);
      if (!fb || ok.has(fb)) return;
      fbChecks++;
      const s = gl.checkFramebufferStatus(gl.DRAW_FRAMEBUFFER);
      if (s === gl.FRAMEBUFFER_COMPLETE) ok.add(fb);
      else problem("draw into an incomplete framebuffer: " + (names[s] || s));
    };
    for (const f of ["drawArrays", "drawElements", "drawArraysInstanced", "drawElementsInstanced", "clear", "blitFramebuffer"]) {
      const o = P[f];
      P[f] = function (...a) { check(this); return o.apply(this, a); };
    }
    setInterval(() => {
      const gl = window.GL && GL.currentContext && GL.currentContext.GLctx;
      if (gl) {
        if (gl.isContextLost()) problem("CONTEXT LOST");
        for (let i = 0, e; i < 8 && (e = gl.getError()); i++) problem("GL error " + (names[e] || e));
        if (!info.some((l) => l.startsWith("game context"))) {
          const a = gl.getContextAttributes() || {};
          info.push("game context: buffer " + gl.drawingBufferWidth + "x" + gl.drawingBufferHeight + " alpha " + a.alpha + " aa " + a.antialias +
                    " depth " + a.depth + " power " + a.powerPreference);
        }
      }
      show();
    }, 500);
  }
  if (!crossOriginIsolated && !navigator.serviceWorker)
    status.textContent = "THIS BROWSER CAN'T RUN IT HERE (NO SHAREDARRAYBUFFER)";
  cover.classList.add("loading");
</script>
<script async src="refall.js"></script>
</body>
</html>
