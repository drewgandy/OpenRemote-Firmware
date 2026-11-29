#!/bin/sh
# Builds covers_widget.h against LVGL on the desktop, drags and taps it, checks
# the commands it sends, and writes a picture of each face to ./out.
#
#   LVGL_DIR=/path/to/lvgl-8.3.11 ARDUINOJSON_DIR=/path/to/ArduinoJson ./run.sh
set -e
here=$(cd "$(dirname "$0")" && pwd)
remote="$here/../../remote"
lvgl=${LVGL_DIR:-$remote/.pio/libdeps/openremote_rev5/lvgl}
json=${ARDUINOJSON_DIR:-$remote/.pio/libdeps/openremote_rev5/ArduinoJson}
build=${BUILD_DIR:-/tmp/covers_widget_test}
mkdir -p "$build/obj" "$here/out"

flags="-DLV_CONF_INCLUDE_SIMPLE -I$here -I$lvgl -I$json/src -g -O1 -fsanitize=address,undefined"
if [ ! -f "$build/liblvgl.a" ]; then
  for source in $(find "$lvgl/src" -name '*.c') "$remote"/lv_font_montserrat_1[0246]_latin.c; do
    object="$build/obj/$(echo "$source" | md5sum | cut -c1-12).o"
    gcc $flags -c "$source" -o "$object"
  done
  ar rcs "$build/liblvgl.a" "$build"/obj/*.o
fi
g++ -std=gnu++17 -Wall -Wno-unused-function $flags -I"$remote" "$here/test.cpp" \
  "$build/liblvgl.a" -o "$build/test"
"$build/test" "$here/out"
if command -v python3 >/dev/null && python3 -c 'import PIL' 2>/dev/null; then
  python3 - "$here/out" <<'EOF'
import sys, glob, os
from PIL import Image
for path in glob.glob(os.path.join(sys.argv[1], '*.ppm')):
    Image.open(path).save(path[:-4] + '.png')
    os.remove(path)
EOF
fi
