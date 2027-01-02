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
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Refall</title>
<link rel="icon" href="icon.png">
<link rel="apple-touch-icon" href="icon-maskable.png">
<link rel="manifest" href="manifest.webmanifest">
<meta name="theme-color" content="#000000">
<meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-capable" content="yes">
<script>
  // The service worker (sw.js): the headers the threads need where the server sent none (the page then reloads once
  // under it), and the game kept on the device. A new version of the site is fetched behind the page; the cover
  // then shows UPDATE, which reloads the page to it (pressed before it is all there, as soon as it is); the game's OPTIONS
  // look for one too (CHECK FOR UPDATE).
  if ("serviceWorker" in navigator && isSecureContext) {
    const sw = navigator.serviceWorker, had = !!sw.controller;
    let wanted = false; // (UPDATE pressed)
    const reload = (why) => { if (sessionStorage.getItem("refall-reload") !== why) { sessionStorage.setItem("refall-reload", why); location.reload(); } };
    if (crossOriginIsolated) sessionStorage.removeItem("refall-reload");
    sw.addEventListener("controllerchange", () => {
      if (!crossOriginIsolated) reload("isolate");
      else if (wanted) location.reload();
      else if (had && !window.refallStarted) reload("update");
    });
    sw.register("sw.js").then((reg) => {
      if (!crossOriginIsolated && sw.controller) reload("isolate");
      let newer = null, says = 0, saidAt = 0; // (says: web.hpp's UpdateState)
      const button = () => document.getElementById("update");
      const idle = () => !window.refallStarted || window.refallIdle; // (never in the middle of a game)
      const say = (n) => { says = n; saidAt = Date.now(); };
      const show = () => {
        if (!button()) return;
        button().hidden = !newer;
        button().textContent = wanted ? "UPDATING..." : "UPDATE";
      };
      const take = () => {
        if (!wanted || !idle() || !newer || newer.state !== "installed") return;
        const w = newer, go = () => w.postMessage("skipWaiting");
        if (window.refallSave) window.refallSave(go); else go();
      };
      const offer = (w) => {
        if (!w || w === newer || !reg.active) return; // (none before it: a first visit)
        newer = w;
        w.addEventListener("statechange", () => {
          if (w.state === "redundant" && newer === w) { // (not all of it came, or a newer one did)
            newer = null;
            if (wanted || says === 2) say(5);
            wanted = false;
          }
          show();
          take();
        });
        show();
      };
      const want = () => { wanted = true; say(4); show(); take(); };
      const check = () => {
        if (wanted || says === 2) return;
        if (newer) { want(); return; }
        say(2);
        reg.update().then(() => setTimeout(() => {
          offer(reg.installing || reg.waiting);
          if (newer) want(); else if (says === 2) say(3); // (else it failed meanwhile)
        }, 300)).catch(() => say(5));
      };
      // (what came of it told for a while)
      const state = () => {
        if ((says === 3 || says === 5) && Date.now() - saidAt > 8000) says = 0;
        return says || (newer ? 1 : 0);
      };
      window.refallUpdate = { state, check, take };
      const ready = () => {
        button().addEventListener("click", (e) => { e.stopPropagation(); want(); });
        show();
      };
      if (document.readyState === "loading") addEventListener("DOMContentLoaded", ready); else ready();
      offer(reg.installing || reg.waiting);
      reg.addEventListener("updatefound", () => offer(reg.installing));
      // (a page or an app left open: looked for again when it is back in front)
      document.addEventListener("visibilitychange", () => { if (!document.hidden && idle()) reg.update().catch(() => {}); });
    }).catch((e) => console.warn("[web] service worker:", e));
  }
</script>
<style>
  /* Josefin Sans, the menu's (SIL Open Font License, src/embed/OFL-JosefinSans.txt), its plain letters only */
  @font-face { font-family: Josefin; font-weight: 300; src: url(data:font/woff2;base64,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) format("woff2"); }
  @font-face { font-family: Josefin; font-weight: 400; src: url(data:font/woff2;base64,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) format("woff2"); }
  /* (viewport-fit=cover: the page goes up to the screen's edges, else the system paints the camera's strip in a colour of its
     own; the picture stays under that strip, which the page paints as the menu's ground: refall_touch_mode) */
  :root { --safe-top: env(safe-area-inset-top, 0px); --safe-left: env(safe-area-inset-left, 0px); --safe-right: env(safe-area-inset-right, 0px); --safe-bottom: env(safe-area-inset-bottom, 0px); }
  html, body { margin: 0; height: 100%; background: #000; overflow: hidden; }
  body { overscroll-behavior: none; }
  /* the picture's place: the whole page, or in play on an upright phone what the touch pad leaves over it (stage()); the canvas follows its size */
  #stage { position: fixed; inset: var(--safe-top) 0 0 0; pointer-events: none; visibility: hidden; }
  canvas { display: block; position: fixed; left: 0; top: var(--safe-top); width: 100vw; height: calc(100vh - var(--safe-top)); height: calc(100dvh - var(--safe-top)); outline: none; touch-action: none;
           user-select: none; -webkit-user-select: none; -webkit-touch-callout: none; -webkit-tap-highlight-color: transparent; }
  #cover { position: fixed; inset: 0; display: flex; flex-direction: column; align-items: center; justify-content: center;
           gap: min(28px, 6vh); --k: min(5.4px, 1vw, .72vh); color: #fff; font: 400 15px/1.5 Josefin, system-ui, sans-serif; background: #000; cursor: pointer; text-align: center; }
  /* (the menu's proportions: its word 1.6 times as wide as the planet, close under it) */
  #cover img { width: calc(67 * var(--k)); margin-bottom: calc(-8 * var(--k) - min(28px, 6vh)); }
  #cover .title { font-size: calc(10.7 * var(--k)); line-height: 1; letter-spacing: .37em; font-weight: 300; margin: 0 0 calc(3 * var(--k)) .37em; }
  #cover .go { letter-spacing: .22em; font-size: 17px; }
  #cover.loading { cursor: progress; }
  #cover .install { letter-spacing: .25em; font-size: 13px; padding: 10px 22px; border: 1px solid rgba(255,255,255,.45);
                    border-radius: 22px; opacity: .8; }
  #cover .install:hover { opacity: 1; background: rgba(255,255,255,.08); }
  #cover .update { color: #ffcf6b; border-color: #ffcf6b; opacity: 1; }
  #cover .install[hidden] { display: none; }
  #cover.hidden { display: none; }
  /* the touch pad: on touch screens, in play and in the menus (which are touched directly too); laid out by placePad: a cross of four
     keys for the left thumb, two large round keys set slantwise for the right one, SLOW and HOLD over them */
  #pad { position: fixed; inset: 0; pointer-events: none; display: none; user-select: none; -webkit-user-select: none;
         touch-action: none; font: 400 13px/1 Josefin, system-ui, sans-serif; letter-spacing: .14em; color: rgba(255,255,255,.88); }
  #pad.on { display: block; }
  #pad .hand, #pad .b { position: absolute; pointer-events: auto; touch-action: none; -webkit-tap-highlight-color: transparent; opacity: 0;
             visibility: hidden; transition: opacity .25s, visibility .25s; }
  #pad > .in, #pad.play > .start, #pad.break > .start, #pad.word > .start, #pad.play.skips > .next, #pad.home > .full, #pad.pause > .full { opacity: 1; visibility: visible; }
  #pad.word:not(.under) > .in { opacity: 0; } /* (held flat: CLEARED across the screen, not under the keys; they still answer) */
  #pad .b { display: flex; align-items: center; justify-content: center; box-sizing: border-box; border-radius: 50%; }
  #pad .k { position: absolute; }
  #pad .k i { position: absolute; inset: 0; display: flex; align-items: center; justify-content: center; font-style: normal; box-sizing: border-box;
              border-radius: 10px; border: 2px solid rgba(255,255,255,.38); background: rgba(24,24,30,.72); }
  #pad .k.round i { border-radius: 50%; }
  #pad .cw i, #pad .ccw i { font: 600 24px/1 Josefin, system-ui, sans-serif; letter-spacing: 0; padding-top: 4px; }
  #pad .k.pill i { border-radius: 30px; font-weight: 700; letter-spacing: .1em; }
  #pad .k.down i { background: rgba(150,152,190,.75); }
  #pad .k svg { width: 46%; height: 46%; }
  #pad svg { fill: none; stroke: currentColor; stroke-width: 1.8; stroke-linecap: round; stroke-linejoin: round; }
  #pad .slow i { color: rgba(255,255,255,.5); font-size: 12px; letter-spacing: .06em; }
  #pad.menus .slow i { color: inherit; font-size: 18px; }
  #pad:not(.menus) .up, #pad.menus .drop, #pad.menus .hold { display: none; }
  #pad .slow.back i { color: inherit; }
  #pad .slow.ready i { color: #ffcf6b; border-color: #ffcf6b; }
  #pad .start, #pad .full, #pad .next { width: 44px; height: 44px; top: calc(var(--safe-top) + 6px); right: max(8px, env(safe-area-inset-right)); filter: drop-shadow(0 0 1.5px rgba(0,0,0,.75)); }
  #pad .next { right: calc(max(8px, env(safe-area-inset-right)) + 46px); }
  #pad.pause .full { top: calc(var(--safe-top) + 52px); } /* (not where the pause's own key was, under the finger; under the song's title) */
  #pad .start, #pad .next, #pad .full { transition: none; } /* (one takes the other's place: never two in a fade) */
  #pad .start svg, #pad .full svg, #pad .next svg { width: 20px; height: 20px; }
</style>
</head>
<body>
<div id="stage"></div>
<canvas id="canvas" tabindex="0" oncontextmenu="event.preventDefault()"></canvas>
<div id="cover">
  <img src="logo.png" alt=""><div class="title">REFALL</div>
  <div class="go" id="status">LOADING...</div>
  <div class="install update" id="update" hidden>UPDATE</div>
  <div class="install" id="install" hidden>INSTALL AS AN APP</div>
</div>
<div id="pad">
  <div class="hand in" id="moves">
    <div class="k l" data-b="14"><i><svg viewBox="0 0 24 24"><path d="M15 4l-8 8 8 8"/></svg></i></div>
    <div class="k r" data-b="15"><i><svg viewBox="0 0 24 24"><path d="M9 4l8 8-8 8"/></svg></i></div>
    <div class="k d" data-b="13"><i><svg viewBox="0 0 24 24"><path d="M4 8.5l8 8 8-8"/></svg></i></div>
    <div class="k u once" data-b="12"><i><svg viewBox="0 0 24 24"><path class="drop" d="M12 3v12M6 9.5l6 6 6-6M5 20.5h14"/><path class="up" d="M4 15.5l8-8 8 8"/></svg></i></div>
  </div>
  <div class="hand in" id="turns">
    <div class="k round ccw" data-b="1"><i>B</i></div>
    <div class="k round cw" data-b="0"><i>A</i></div>
    <div class="k round slow"><i>SLOW</i></div>
    <div class="k pill hold" data-b="4"><i>HOLD</i></div>
  </div>
  <div class="b start" data-b="9" aria-label="Pause"><svg viewBox="0 0 24 24"><path d="M8 5v14M16 5v14" stroke-width="2.4"/></svg></div>
  <div class="b next" data-b="8" aria-label="Next song"><svg viewBox="0 0 24 24"><path d="M6 5.5l9.5 6.5L6 18.5zM18.5 5.5v13" stroke-width="2.2"/></svg></div>
  <div class="b full" data-full aria-label="Full screen"><svg viewBox="0 0 24 24"><path d="M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5"/></svg></div>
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
  function start(e) {
    if (!ready || started) return;
    if (touch && e && e.type === "click" && e.pointerType !== "mouse") touching(true);
    started = window.refallStarted = true;
    cover.classList.add("hidden");
    // (the saves and the songs kept on the device: asked not to be cleared when the browser runs short of space)
    if (navigator.storage && navigator.storage.persist) navigator.storage.persist().catch(() => {});
    canvas.focus();
    // (?args=...: the game's command line, for testing, e.g. ?args=--voyage-level 5 --world NOTEPAD)
    const args = new URLSearchParams(location.search).get("args");
    Module.callMain(args ? args.split(" ").filter((a) => a) : []);
    showPad();
  }

  // ---- A touch screen. In the menus the touches on the picture go to the game (web.cpp's refall_touch), which knows what is
  // under a finger. In play, the pad: a standard gamepad the page makes up (left hand: left, right, faster down, the drop above them;
  // right hand: both turns, SLOW, the bonus, HOLD; the pause, free play's next song), added to the browser's own gamepads, so the game reads it as any other.
  const touch = matchMedia("(pointer: coarse)").matches || "ontouchstart" in window;
  const vpad = { id: "Touch pad (STANDARD GAMEPAD)", index: 3, connected: true, mapping: "standard", timestamp: 0,
                 axes: [0, 0, 0, 0], buttons: Array.from({ length: 17 }, () => ({ pressed: false, touched: false, value: 0 })) };
  // The game looks at it once a frame: a press, and the button back up before the next one, each last a couple of frames, or a
  // quick tap, or the second of two, would go unseen. What comes sooner waits its turn.
  const LEAST = 34, since = new Array(17).fill(-1e4), asked = Array.from({ length: 17 }, () => []), later = new Array(17).fill(0);
  function setNow(b, on) {
    since[b] = vpad.timestamp = performance.now();
    vpad.buttons[b] = { pressed: on, touched: on, value: on ? 1 : 0 };
  }
  function pump(b) {
    later[b] = 0;
    while (asked[b].length) {
      const left = since[b] + LEAST - performance.now();
      if (left > 0) { later[b] = setTimeout(pump, left + 0.5, b); return; }
      setNow(b, asked[b].shift());
    }
  }
  function setButton(b, on) {
    const q = asked[b];
    if ((q.length ? q[q.length - 1] : vpad.buttons[b].pressed) === on) return;
    q.push(on);
    if (!later[b]) pump(b);
  }
  // (let go at once, whatever was still to come)
  function dropButton(b) { clearTimeout(later[b]); later[b] = 0; asked[b].length = 0; if (vpad.buttons[b].pressed) setNow(b, false); }
  if (touch && navigator.getGamepads) {
    const real = navigator.getGamepads.bind(navigator);
    navigator.getGamepads = () => { const l = Array.from(real()); while (l.length < 4) l.push(null); if (!l[3]) l[3] = vpad; return l; };
    const pad = document.getElementById("pad");
    pad.addEventListener("contextmenu", (e) => e.preventDefault());
    const press = (el, on) => {
      el.classList.toggle("down", on);
      if (el.dataset.b) setButton(+el.dataset.b, on);
      else if (on) Module._refall_touch(5, 0, 0, 1, 0); // SLOW (straight to the game: a gamepad's triggers wait for one of its buttons)
    };
    for (const el of pad.querySelectorAll(".start, .next")) {
      el.addEventListener("pointerdown", (e) => { e.preventDefault(); el.setPointerCapture(e.pointerId); press(el, true); });
      for (const k of ["pointerup", "pointercancel"]) el.addEventListener(k, () => press(el, false));
    }
    // a hand's keys: each finger holds the one it is on, or just beside. Between left, right and faster down it may slide without
    // being lifted; on the others (the drop too: never by sliding) it presses once, where it came down
    for (const hand of pad.querySelectorAll(".hand")) {
      const keys = [...hand.querySelectorAll(".k")], fingers = new Map(), at = new Map(), slides = hand.id === "moves";
      const nearest = (e, among) => {
        let best = null, least = 22;
        for (const el of among) {
          const r = el.getBoundingClientRect();
          const d = el.classList.contains("round") ? Math.hypot(e.clientX - r.left - r.width / 2, e.clientY - r.top - r.height / 2) - r.width / 2 :
                    Math.hypot(Math.max(r.left - e.clientX, 0, e.clientX - r.right), Math.max(r.top - e.clientY, 0, e.clientY - r.bottom));
          if (d < least) { least = d; best = el; }
        }
        return best;
      };
      const move = (id, el) => {
        const was = fingers.get(id);
        if (was === el) return;
        if (el) fingers.set(id, el); else fingers.delete(id);
        if (was && ![...fingers.values()].includes(was)) press(was, false);
        if (el && !el.classList.contains("down")) press(el, true);
      };
      hand.addEventListener("pointerdown", (e) => { e.preventDefault(); hand.setPointerCapture(e.pointerId); at.set(e.pointerId, nearest(e, keys)); move(e.pointerId, at.get(e.pointerId)); });
      hand.addEventListener("pointermove", (e) => {
        if (!slides || !at.has(e.pointerId) || (at.get(e.pointerId) || hand).classList.contains("once")) return;
        const to = nearest(e, keys.filter((k) => !k.classList.contains("once")));
        if (to) move(e.pointerId, to); // (between two keys, the one it had)
      });
      for (const k of ["pointerup", "pointercancel"]) hand.addEventListener(k, (e) => { at.delete(e.pointerId); move(e.pointerId, null); });
      hand.letGo = () => { for (const id of [...fingers.keys()]) move(id, null); };
    }
    const full = pad.querySelector("[data-full]"), can = document.documentElement.requestFullscreen;
    if (!can) full.remove(); // (an iPhone's Safari)
    else {
      // (a tap begun on it alone: the pause's key gone under the finger, the end of its tap fell here)
      let own = false;
      full.addEventListener("pointerdown", () => { own = true; });
      full.addEventListener("click", () => {
        if (!own) return;
        own = false;
        if (document.fullscreenElement) document.exitFullscreen();
        else document.documentElement.requestFullscreen().catch(() => {});
      });
    }
  }
  // whether it is touched that one plays (a key or a real gamepad: no more, the pad gone, the menu back to its keys)
  let touched = false;
  function touching(on) {
    if (on === touched || (on && !touch)) return;
    touched = on;
    document.getElementById("pad").classList.toggle("on", on);
    if (!on) letGo();
    placePad();
    Module._refall_touching(on ? 1 : 0);
  }
  // (any touch button still held released, so nothing sticks while the pad is away)
  function letGo() {
    const pad = document.getElementById("pad");
    for (let b = 0; b < vpad.buttons.length; b++) dropButton(b);
    for (const hand of pad.querySelectorAll(".hand")) if (hand.letGo) hand.letGo();
    for (const el of pad.querySelectorAll(".down")) el.classList.remove("down");
  }
  // what the game shows (web.hpp's TouchMode): in the menus and the pause, SLOW is the pad's X, the drop an arrow up; trying the HANDLING, it is BACK (the pause's button, which leaves it)
  window.refallTouchMode = (mode, slowReady, skips, trying) => {
    const pad = document.getElementById("pad"), names = ["home", "menu", "play", "break", "pause", "word"];
    if (!pad.classList.contains(names[mode])) {
      pad.classList.remove(...names);
      pad.classList.add(names[mode]);
      const menus = mode < 2 || mode === 4, x = pad.querySelector(".slow");
      pad.classList.toggle("menus", menus);
      pad.querySelector(".u").classList.toggle("once", !menus);
      x.firstChild.textContent = menus ? "X" : trying ? "BACK" : "SLOW";
      x.classList.toggle("back", trying);
      if (menus) x.dataset.b = "2"; else if (trying) x.dataset.b = "9"; else delete x.dataset.b;
      letGo();
      placePad();
    }
    pad.querySelector(".slow").classList.toggle("ready", slowReady);
    pad.classList.toggle("skips", skips); // (free play: the next song's button)
  };
  // The pad's places. Upright, it lies over the foot of the picture, under the well (an aspect under 0.8: the game's compact layout).
  // Held flat, the bands on both sides of the well and its columns (22.4 of the 23.8 squares the height holds) are the hands'.
  function placePad() {
    const pad = document.getElementById("pad"), stage = document.getElementById("stage"), W = innerWidth;
    const cs = getComputedStyle(document.documentElement), safe = (n) => parseFloat(cs.getPropertyValue("--safe-" + n)) || 0;
    const T = safe("top"), H = innerHeight - T; // (the picture's height)
    const L = safe("left"), R = safe("right"), B = safe("bottom"), upright = W < 0.8 * H;
    const square = Math.min(H / 23.8, W / 24.68), band = W / 2 - 10.55 * square; // (flat: beside the columns, whose words reach that far)
    const menus = touched && ["home", "menu"].some((c) => pad.classList.contains(c));
    const flat = Math.max(0.8, Math.min(1.1, 0.88 * (band - Math.max(L, R) - 6) / 184)), k = upright ? Math.min(1.15, W / 396, 0.38 * H / 216) : flat * (menus ? 0.8 : 1); // (the keys' size; smaller over a flat menu)
    // The picture has the whole screen. Upright, the pad lies over its foot, as low as it goes, and the game is framed above it
    // (layout::area; the world goes on behind the keys); flat, the menus' lists stand right of the cross (layout::menuLeft).
    const foot = B + 8, on = touched && window.Module && Module._refall_area;
    if (on) Module._refall_area(upright ? (H - foot - 200 * k - 4) / H : 1, upright ? 0 : (L + 12 + 172 * 0.8 * flat) / W);
    const side = (n) => n + (upright ? 14 : menus ? 8 : Math.max(4, (band - n - 172 * k) / 2));
    Object.assign(stage.style, { left: "0", top: T + "px", right: "auto", bottom: "auto", width: W + "px", height: H + "px" });
    pad.classList.toggle("under", upright);
    // the cross 168 wide, its keys 58; the round keys 76, SLOW 56, HOLD over them; 200 high in all
    const low = upright ? foot : Math.max(H > 600 ? 0.08 * H : 38, B + 8); // (flat: just over the corner's lines)
    const box = (id, edge, from, y, a, b) =>
      Object.assign(document.getElementById(id).style, { [edge]: from + "px", bottom: y + "px", width: a * k + "px", height: b * k + "px" });
    const put = (sel, x, y, a, b) => Object.assign(pad.querySelector(sel).style, { left: x * k + "px", top: y * k + "px", width: a * k + "px", height: b * k + "px" });
    box("moves", "left", side(L), low + 14 * k, 172, 172);
    box("turns", "right", side(R), low, 172, 200);
    put(".u", 57, 0, 58, 58); put(".l", 0, 57, 58, 58); put(".r", 114, 57, 58, 58); put(".d", 57, 114, 58, 58);
    put(".cw", 96, 62, 76, 76); put(".ccw", 6, 118, 78, 78); put(".slow", 14, 48, 58, 58); put(".hold", 96, 4, 76, 44);
  }
  // Android may forget viewport-fit=cover when an installed app comes back to the front, and paint the camera's strip in its
  // own colour again: where that strip is lost, it is asked for anew (taken back, then set), a few times at most.
  {
    const meta = document.querySelector('meta[name="viewport"]'), cover = meta.content;
    const top = () => parseFloat(getComputedStyle(document.documentElement).getPropertyValue("--safe-top")) || 0;
    const upright = () => innerWidth < innerHeight, whole = matchMedia("(display-mode: fullscreen)");
    let strip = 0, placed = top(), tries = 0, timer = 0;
    const note = () => { // (the strip as it is; the picture put under it: it can change with no resize told)
      if (upright() && top()) strip = top();
      if (top() !== placed) { placed = top(); if (touch && started) placePad(); }
    };
    const lost = () => upright() && !top() && (strip > 0 || (whole.matches && innerHeight < screen.height - 8));
    const look = () => {
      timer = 0;
      if (document.hidden) return;
      note();
      if (!lost() || tries >= 5) return;
      tries++;
      meta.content = cover.replace("viewport-fit=cover", "viewport-fit=auto");
      setTimeout(() => { meta.content = cover; timer = setTimeout(look, 400 * tries); }, 80);
    };
    const back = () => { if (document.hidden) { note(); return; } if (timer) return; tries = 0; timer = setTimeout(look, 150); };
    document.addEventListener("visibilitychange", back);
    addEventListener("pageshow", back);
    addEventListener("focus", back);
    addEventListener("resize", note);
    note();
  }
  // The touches on the picture: one finger's way, or two brought together or apart (once a gesture).
  function watchTouches() {
    const send = (what, x, y) => {
      const r = canvas.getBoundingClientRect(), px = canvas.width / Math.max(1, r.width);
      Module._refall_touch(what, (x - r.left) * px, (y - r.top) * px, px, performance.now());
    };
    let id = null, apart = 0;
    const span = (e) => Math.hypot(e.touches[0].clientX - e.touches[1].clientX, e.touches[0].clientY - e.touches[1].clientY);
    canvas.addEventListener("touchstart", (e) => {
      e.preventDefault();
      if (e.touches.length === 1) {
        const t = e.changedTouches[0];
        id = t.identifier;
        send(0, t.clientX, t.clientY);
      } else { id = null; send(3, 0, 0); apart = e.touches.length === 2 ? span(e) : 0; }
    }, { passive: false });
    canvas.addEventListener("touchmove", (e) => {
      e.preventDefault();
      if (e.touches.length === 2 && apart > 0) {
        const k = span(e) / apart;
        if (k < 0.8 || k > 1.25) { send(4, k < 1 ? -1 : 1, 0); apart = 0; }
      }
      for (const t of e.changedTouches) if (t.identifier === id) send(1, t.clientX, t.clientY);
    }, { passive: false });
    canvas.addEventListener("touchend", (e) => { e.preventDefault(); for (const t of e.changedTouches) if (t.identifier === id) { id = null; send(2, 0, 0); } }, { passive: false });
    canvas.addEventListener("touchcancel", () => { id = null; send(3, 0, 0); });
  }
  function showPad() {
    if (!touch) return;
    watchTouches();
    placePad();
    addEventListener("resize", placePad);
    addEventListener("touchstart", () => touching(true), { passive: true, capture: true });
    addEventListener("keydown", () => touching(false), true);
    const e = new Event("gamepadconnected"); // (the game listens once it runs)
    e.gamepad = vpad;
    dispatchEvent(e);
    watchPads();
  }
  // a real gamepad in use (a button pressed, a stick pushed) puts the touch pad away; touching the screen brings it back
  function watchPads() {
    const real = navigator.getGamepads ? () => Array.from(navigator.getGamepads()) : () => [], seen = new Map();
    (function poll() {
      for (const g of real()) {
        if (!g || g === vpad) continue;
        const busy = g.buttons.some((b) => b.pressed) || g.axes.some((a) => Math.abs(a) > 0.5);
        if (busy && seen.get(g.index) !== g.timestamp) touching(false);
        seen.set(g.index, g.timestamp);
      }
      requestAnimationFrame(poll);
    })();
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
