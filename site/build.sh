#!/usr/bin/env bash
# Builds the GitHub Pages site into the directory given as $1 (default: public).
# Needs pandoc and ziglang (pip install -r site/requirements.txt).
# Used by .github/workflows/static.yml; also runnable locally: make site
set -euo pipefail
OUT="${1:-public}"
cd "$(dirname "$0")/.."

VERSION="$(cat VERSION)"
rm -rf "$OUT"
mkdir -p "$OUT/assets/images"

# The demo is the real program, compiled for the browser.
python3 -m ziglang cc -target wasm32-wasi -mexec-model=reactor -O2 -s -DANARCHY_A_LIB src/anarchy-a.c -lm -o "$OUT/anarchy-a.wasm"

cp site/style.css site/term.js site/wall.js site/icon.svg site/bricks.webp "$OUT/"
cp -r site/fonts "$OUT/fonts"
cp assets/images/* "$OUT/assets/images/"
sed "s/@VERSION@/${VERSION}/g" site/index.html > "$OUT/index.html"

ICON='<link rel="icon" href="icon.svg" type="image/svg+xml">'
page() {  # page SOURCE OUTPUT TITLE [pandoc options]
  local src="$1" out="$2" title="$3"; shift 3
  pandoc "$src" -f gfm -s "$@" --metadata pagetitle="$title" --metadata lang=en \
    -V header-includes="$ICON" -M document-css=false -c style.css -B site/nav.html -o "$OUT/$out"
}
page README.md docs.html "anarchy-a documentation"
sed -i.bak "s#https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/#assets/#g" "$OUT/docs.html" && rm "$OUT/docs.html.bak"
page CHANGELOG.md changelog.html "anarchy-a changelog"

cp LICENSE "$OUT/LICENSE.txt"
touch "$OUT/.nojekyll"
echo "Built site for anarchy-a ${VERSION} in ${OUT}/"
