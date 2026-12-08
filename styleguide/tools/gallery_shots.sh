# Take screenshots of the StyleGallery and compare them with the original.
#
#   bash styleguide/tools/gallery_shots.sh [python-with-Pillow]
#
# Expects the built gallery (preview/build_windows.cmd) and the reference screenshots
# in screenshots/original (tools/refshots.sh). Writes screenshots/gallery and
# screenshots/compare and prints the number of differing pixels per region.
HERE=$(cd "$(dirname "$0")" && pwd)
SG=$(cd "$HERE/.." && pwd)
PY=${1:-python}
EXE="$SG/preview/build/stylegallery.exe"
export PATH=/c/Qt/6.8.3/msvc2022_64/bin:$PATH
mkdir -p "$SG/screenshots/gallery" "$SG/screenshots/compare"
for t in dark light; do
  c=dunkel; [ $t = light ] && c=hell
  "$EXE" --theme $c --page main --size 1280x1000 --screenshot "$SG/screenshots/gallery/main_${t}_tx.png" --after 2000
  "$EXE" --theme $c --page components --size 1400x1300 --screenshot "$SG/screenshots/gallery/components_${t}_1.png" --after 2500
  "$EXE" --theme $c --page components --size 1400x1300 --scroll 1240 --screenshot "$SG/screenshots/gallery/components_${t}_2.png" --after 2500
  "$PY" -I "$HERE/compare_shots.py" "$SG/screenshots/original/main_${t}_tx.png" \
        "$SG/screenshots/gallery/main_${t}_tx.png" "$SG/screenshots/compare" "main_${t}_tx"
done
