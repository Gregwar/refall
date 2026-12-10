#!/bin/sh
# The itch.io upload: a zip holding only an index.html that frames the web version hosted elsewhere (tools/web.sh's
# site on your own server), so the game plays on the itch.io page while its files and songs stay on that server.
#   tools/itch.sh https://example.org/refall/ [out.zip]   (default out: build-web/refall-itch.zip)
# On itch.io: kind of project HTML, upload the zip, "This file will be played in the browser", and in the embed
# options tick "SharedArrayBuffer support" (the threads need every frame isolated: itch.io's frame, then this one,
# allowed "cross-origin-isolated", then the site, which sends the embedder and resource policies itself), 16:9 viewport
# (e.g. 1280x720) and the fullscreen button.
set -e
url=$1
out=${2:-build-web/refall-itch.zip}
case "$url" in
  https://*) ;;
  *) echo "usage: $0 https://your.site/refall/ [out.zip]  (HTTPS: the threads need a secure page)" >&2; exit 1 ;;
esac
case "$out" in /*) ;; *) out="$PWD/$out" ;; esac
dir=$(mktemp -d)
trap 'rm -r "$dir"' EXIT
cat > "$dir/index.html" <<EOF
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Refall</title>
<style>
  html, body { margin: 0; height: 100%; background: #000; overflow: hidden; }
  iframe { display: block; border: 0; width: 100%; height: 100%; }
</style>
</head>
<body>
<iframe id="game" src="$url" allow="cross-origin-isolated; fullscreen; autoplay; gamepad" allowfullscreen></iframe>
<script>
  // the keys go to the game without a first click into its frame
  const game = document.getElementById("game");
  game.addEventListener("load", () => game.focus());
  addEventListener("focus", () => game.focus());
</script>
</body>
</html>
EOF
rm -f "$out"
(cd "$dir" && zip -q -X "$out" index.html)
echo "itch.io zip: $out -> $url"
