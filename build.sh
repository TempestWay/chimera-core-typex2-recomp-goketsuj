#!/bin/bash
set -eu
mb=kit/build/cpp
sr=$PWD/$mb/guest-sysroot
cpp="$sr/include/c++/$(gcc -dumpfullversion)"
mkdir -p build
rt=upstream/runtime
s=$rt/src
glad --quiet --reproducible --api gl:core=4.6 --out-path build/gl c
grep -ohE 'gl[A-Z][A-Za-z0-9_]+' "$s"/gfx/gfx_gl*.c guest.c | sort -u | grep -Fx -f kit/source/gl/gl-entry-points.txt > build/gl.list
echo glGetString >> build/gl.list
sort -u -o build/gl.list build/gl.list
python3 kit/source/gl/gen-gl-bridge.py build/gl/include/glad/gl.h kit/source/gl/gl-entry-points.txt build --only build/gl.list
sed -i 's@<GL/gl.h>@<glad/gl.h>@; /<GL\/glext.h>/d' "$s/gfx/gl.h"
sed -i '/#include <execinfo.h>/d; /\/\* Faults inside/,/^X2Thread \*x2_boot/{ /^X2Thread \*x2_boot/!d; }; /AddVectoredExceptionHandler/,/^#endif/{ /^#endif/!d; }' "$s/boot.c"
sed -i 's/^#ifdef _WIN32 .*no sampling profiler.*/#if 1/' "$s/prof.c"
sed -i 's/__linux__/X2_HOST_LINUX/g' "$s/thread.c"
sed -i '/^void x2_gil_yield(void) {/a\    if (!x2_gil_on) sched_yield();' "$s/dispatch.c"
cp restore.h "$s/gfx/"
sed -i '/^static void run_frame(Frame \*f) {/i#include "restore.h"
 /const void \*p = f->data + off + 8;/a\        remember(type,p,size-8);
 s/^    up_budget_ns = .*/    up_budget_ns = 0;/' "$s/gfx/gfx_gl.c"
sed -i '/^void gfx_gl_draw_release(void) {/a\    draw_inited = false; ring_pos[0] = ring_pos[1] = 0;' "$s/gfx/gfx_gl_draw.c"
# Load a Japanese font from the package instead of probing host paths.
(cd build && (apt-get download fonts-ipafont-gothic || (sudo apt-get update -qq && apt-get download fonts-ipafont-gothic)) && dpkg-deb -x fonts-ipafont-gothic*.deb ipa &&
 cp "$(find ipa -name ipag.ttf -print -quit)" ipag.ttf &&
 ld -r -b binary ipag.ttf -o ipag.o)
sed -i '/^static bool load_face(/,/^    int n = stbtt_GetNumberOfFonts/ {
 /^static bool load_face(/b
 /^    int n = stbtt_GetNumberOfFonts/!d
 i\    extern unsigned char _binary_ipag_ttf_start[]; void *p = _binary_ipag_ttf_start; path = "IPA Gothic";
}
 /^    if (best < 0) {/,/^    }/c\    if (best < 0) return false;' "$s/font_stb.c"
flags=(-O2 -ffunction-sections -fdata-sections -ffp-contract=off -specs "$sr/lib/musl-gcc.specs"
  -fvisibility=hidden -mcmodel=large -fcf-protection=none -fno-stack-protector
  -mstack-protector-guard=global -fno-pic -fno-pie -DCHIMERA_GUEST
  -Ikit/extern/emulibc -Ikit/source/guest/include -Ikit/extern/jsmn
  -Ikit/source/gl -Ibuild/gl/include -I$rt/include -I$s -Izlib -Igen)
cxx=(-std=c++20 "${flags[@]}" -I"$cpp" -I"$cpp/x86_64-linux-musl")
compile() {
  local file=$1 out=build/$(basename "$1").o
  if [[ "$file" == *.cpp ]]; then g++ "${cxx[@]}" -c "$file" -o "$out"
  else gcc "${flags[@]}" -DX2_VERSION='"0.10.7"' -DZ_HAVE_UNISTD_H -c "$file" -o "$out"; fi
}
sources=$(sed -n '/add_library(x2rt_common OBJECT/,/hlsl_glsl.c)/p' "$rt/CMakeLists.txt" | grep -oE 'src/[a-z0-9_/]+\.c' | grep -vE 'font_coretext|video_ffmpeg' | sed "s@^@upstream/runtime/@")
mkdir -p build/gen
jobs=()
for file in gen/funcs_*.c; do
  obj=build/gen/$(basename "$file").o
  if [[ ! -s "$obj" ]]; then
    (gcc "${flags[@]}" -O1 -c "$file" -o "$obj.tmp" && mv "$obj.tmp" "$obj") &
    jobs+=("$!")
    if (( ${#jobs[@]} == 4 )); then
      for job in "${jobs[@]}"; do wait "$job"; done
      jobs=()
    fi
  fi
done
for job in "${jobs[@]}"; do wait "$job"; done
jobs=()
for file in $sources zlib/{adler32,compress,crc32,deflate,inflate,inftrees,inffast,trees,uncompr,zutil}.c build/gl/src/gl.c build/gl-bridge-guest.cpp guest.c zip.c; do
  (compile "$file" || touch build/failed) &
  jobs+=("$!")
  if (( ${#jobs[@]} == 4 )); then wait; jobs=(); fi
done
wait
test ! -f build/failed
python3 kit/source/guest/wbx-tp-rewrite.py -- g++ "${cxx[@]}" build/*.o build/gen/*.o \
  -static -no-pie -Wl,--gc-sections,--gc-keep-exported,--eh-frame-hdr,-O2,--no-relax,-z,stack-size=8388608 \
  -Wl,-u,pthread_once,-u,pthread_cond_wait,-u,pthread_cond_broadcast,-u,pthread_key_create -Wl,--wrap={fopen,open,close,read,pread,write,pwrite,lseek,fstat,stat,access,mkdir,unlink,rename,statvfs} -T kit/source/guest/linkscript.T "$mb/source/guest/"{cxxglue,emulibc}.c.o -L"$sr/lib" -lstdc++ -lgcc -lgcc_eh -lc -o build/core.wbx
python3 package.py
