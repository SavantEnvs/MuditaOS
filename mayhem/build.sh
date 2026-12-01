#!/usr/bin/env bash
#
# mayhem/build.sh — MuditaOS fuzz harnesses + upstream unit tests.
#
# MuditaOS is FreeRTOS firmware built with CMake for the RT1051 board or a Linux simulator; the full
# build needs ~35 submodules, GTK and host tooling. The parsers fuzzed here are self-contained, so this
# script compiles exactly the upstream sources each harness needs (same files the CMake targets list)
# with explicit include paths, against the pinned submodule sources the Dockerfile caches under
# /opt/toolchains/deps (DEPS below). Logging goes to mayhem/harnesses/log_stub.cpp (upstream's
# test/mock-logs.cpp does the same for unit tests).
#
# Outputs (gitignored, mayhem/.gitignore): mayhem/out/fuzz_<t> (libFuzzer), mayhem/out/fuzz_<t>-standalone,
# mayhem/out/tests/<suite> (upstream Catch2 unit tests, normal flags) — run by mayhem/test.sh.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
: "${DEPS:=/opt/toolchains/deps}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
MAGIC_ENUM="$DEPS/magic_enum-25d7f64d/src"
MICROTAR="$DEPS/microtar-fc319e86/src"
GSL="$DEPS/gsl-b26f6d5e/src"
DATE="$DEPS/date-38d97712/src"
RE2="$DEPS/re2-bb42c962"
CATCH2="$DEPS/catch2-5ceb4ffc/src"
FREERTOS="$DEPS/freertos-kernel-c5d50b33/src"
PUGIXML="$DEPS/pugixml-3594fd01/src"
# Mudita's public font set (the PurePhone community assets: fontmap.json + dejavu_sans .mpf)
ASSETS="$DEPS/muditaos-public-assets-68e632f8/src/image/assets"

OUT="$SRC/mayhem/out"
mkdir -p "$OUT/obj-fuzz" "$OUT/obj-test" "$OUT/tests"

INCS=(
  -I"$SRC/module-utils/log/api" -I"$SRC/module-utils/utility" -I"$SRC/module-utils"
  -I"$SRC/module-utils/unicode/utf8" -I"$SRC/module-utils/unicode/ucs2" -I"$SRC/module-utils/unicode/ucs2/ucs2"
  -I"$SRC/module-utils/tar/include" -I"$MICROTAR/src" -I"$SRC/module-utils/time"
  -I"$SRC/module-cellular" -I"$SRC/module-cellular/at" -I"$SRC/module-cellular/modem/mux" -I"$SRC/module-cellular/modem" -I"$SRC/module-os/RTOSWrapper/include"
  -I"$SRC/module-services/service-cellular" -I"$SRC/module-services/service-cellular/service-cellular"
  -I"$SRC/module-services/service-cellular/include"
  -I"$SRC/third-party/json"
  -I"$SRC/module-services/service-appmgr/include" -I"$SRC" -I"$SRC/module-gui/gui" -I"$SRC/module-gui"
  -I"$MAGIC_ENUM/include" -I"$GSL/include" -I"$DATE/include" -I"$RE2/src"
  # header-only use of the bsp/FreeRTOS types (CellularMuxTypes.h -> bsp_cellular.hpp); nothing links FreeRTOS
  -I"$SRC/module-bsp" -I"$SRC/module-bsp/board/linux" -I"$SRC/module-bsp/board/linux/os" -I"$SRC/module-bsp/hal/include"
  -I"$SRC/module-utils/EventStore" -I"$SRC/module-os" -I"$SRC/module-sys"
  -I"$FREERTOS/include" -I"$FREERTOS/portable/ThirdParty/GCC/Posix" -I"$FREERTOS/portable/ThirdParty/GCC/Posix/utils"
)
# Split.hpp/Utils.hpp use uint32_t and std::remove/find_if without including <cstdint>/<algorithm>
# (upstream gets them transitively from its toolchain headers; force-include them instead of editing).
CXXSTD=(-std=c++20 -include cstdint -include algorithm)
# Target_Linux.cmake: add_compile_options(-funsigned-char) — the firmware (ARM) assumes unsigned char.
CXXSTD+=(-funsigned-char)
# cmake/modules/ProjectConfig.cmake PROJECT_CONFIG_DEFINITIONS (the ones these sources read)
CXXSTD+=(-DMAGIC_ENUM_RANGE_MAX=256 -DLOG_SENSITIVE_DATA_ENABLED=0)
# re2 (mudita fork) needs a mutex choice; upstream picks its FreeRTOS wrapper, the host build uses std::mutex.
CXXSTD+=(-DRE2_USE_STD_MUTEX)
# magic_enum at the pinned (2020) commit probes out-of-range enum values; clang 19 makes that an error
# by default (still downgradable in 19), GCC/older clang only warned.
CXXSTD+=(-Wno-error=enum-constexpr-conversion -Wno-enum-constexpr-conversion)
# SanCov on the PROJECT objects too (SANITIZER_FLAGS carries no coverage flags), unconditionally.
COV_FLAGS=-fsanitize=fuzzer-no-link

# Upstream sources per harness (the same files the module CMakeLists compile).
UTF8_SRCS=(module-utils/unicode/utf8/utf8/UTF8.cpp module-utils/unicode/ucs2/ucs2/UCS2.cpp)
declare -A SRCS=(
  [cellular_mux_frame]=""
  [sms_receive]="mayhem/harnesses/sms_parser_tu.cpp module-services/service-cellular/Pdu.cpp ${UTF8_SRCS[*]}"
  [pdu]="module-services/service-cellular/Pdu.cpp"
  [utf8]="${UTF8_SRCS[*]}"
  [tar]="module-utils/tar/tar.cpp $MICROTAR/src/microtar.cpp"
  [json11]="third-party/json/json11.cpp"
  [at_response]="module-cellular/at/response.cpp"
  [at_cmd]="module-cellular/at/cmd/src/CPBR.cpp module-cellular/at/cmd/src/CSQ.cpp module-cellular/at/cmd/src/QCFGUsbnet.cpp module-cellular/at/cmd/src/QNWINFO.cpp module-cellular/at/cmd/src/QSIMSTAT.cpp module-cellular/at/src/Cmd.cpp module-cellular/at/response.cpp"
  [database]="module-db/Database/Database.cpp module-db/Database/sqlite3vfs.cpp module-db/Database/QueryResult.cpp module-db/Database/Field.cpp module-db/Database/sqlite3.c mayhem/harnesses/freertos_stub.cpp"
  [at_stream]="module-cellular/modem/ATStream.cpp $OUT/gen/at_channel_constants.cpp"
  [rich_text]="$PUGIXML/src/pugixml.cpp ${UTF8_SRCS[*]} third-party/json/json11.cpp $(printf 'module-gui/gui/%s ' widgets/text/parsers/RichTextParser.cpp widgets/text/core/TextBlock.cpp widgets/text/core/TextDocument.cpp widgets/text/core/TextFormat.cpp widgets/text/core/cursors/TextBlockCursor.cpp widgets/Alignment.cpp core/Font.cpp core/FontManager.cpp core/FontInfo.cpp core/FontGlyph.cpp core/FontKerning.cpp core/RawFont.cpp core/Context.cpp core/BoundingBox.cpp core/renderers/LineRenderer.cpp core/renderers/RectangleRenderer.cpp core/renderers/PixelRenderer.cpp core/renderers/ArcRenderer.cpp)"
  [urc]="module-cellular/at/src/Urc.cpp module-cellular/at/src/UrcQind.cpp module-cellular/at/src/UrcCusd.cpp module-cellular/at/src/UrcCtze.cpp module-cellular/at/src/UrcCreg.cpp module-cellular/at/src/UrcCmti.cpp module-cellular/at/src/UrcClip.cpp module-cellular/at/src/UrcCpin.cpp module-cellular/at/src/UrcQiurc.cpp module-cellular/at/src/UrcPoweredDown.cpp module-cellular/at/src/UrcRing.cpp module-cellular/at/src/UrcQSimstat.cpp module-cellular/at/src/UrcResponse.cpp module-cellular/at/src/UrcFactory.cpp $RE2/lib/libre2.a"
)

# obj <flavor> <src> -> prints object path; compiles only when stale (re-runnable).
obj() {
  local flavor="$1" src="$2" o flags
  case "$src" in *.a) echo "$src"; return ;; esac
  case "$src" in /*) ;; *) src="$SRC/$src" ;; esac   # absolute: upstream tests locate data via __FILE__
  o="$OUT/obj-$flavor/$(echo "${src#/}" | tr '/' '_').o"
  if [ "$flavor" = fuzz ]; then flags=($SANITIZER_FLAGS $COV_FLAGS $DEBUG_FLAGS -O1); else flags=(-O1 -g $COVERAGE_FLAGS); fi
  if [ ! -f "$o" ] || [ "$src" -nt "$o" ]; then
    local std=("${CXXSTD[@]}")
    # UrcCtze.cpp: `stream >> date::parse(...)` is ambiguous with libstdc++-14's C++20
    # std::chrono::from_stream (upstream's gcc-10 has none); C++17 is all that file needs.
    case "$src" in */UrcCtze.cpp) std=("${std[@]/-std=c++20/-std=c++17}") ;; esac
    # module-db (CMakeLists): -D_HAVE_SQLITE_CONFIG_H everywhere, WAL autocheckpoint on sqlite3.c
    # module-gui (RichTextParser and the Font/TextBlock stack it formats with): the gui include dirs and
    # pugixml go first, before INCS, so gui's own headers (Common.hpp, Context.hpp, ...) win.
    case "$src" in */module-gui/*|*fuzz_rich_text*) std+=(-I"$SRC/module-gui/gui/core" -I"$SRC/module-gui/gui/widgets/text" -I"$SRC/module-gui/gui/widgets" -I"$SRC/module-gui/gui/widgets/text/core" -I"$SRC/module-gui/gui/core/renderers" -I"$SRC/module-utils/math" -I"$PUGIXML/src" -DMUDITA_ASSETS_DIR=\"$ASSETS\") ;; esac
    case "$src" in */module-db/*|*fuzz_database*) std+=(-D_HAVE_SQLITE_CONFIG_H -DSQLITE_DEFAULT_WAL_AUTOCHECKPOINT=1 -I"$SRC/module-db/Database") ;; esac
    case "$src" in
      # sqlite3.c's randomFill() (memory debug fill) stores ints through unaligned pointers on every
      # open, so UBSan's alignment check would abort every input; relax ONLY that check, ONLY there.
      *.c) $CC -funsigned-char -D_HAVE_SQLITE_CONFIG_H -DSQLITE_DEFAULT_WAL_AUTOCHECKPOINT=1 "${flags[@]}" $([ "$flavor" = fuzz ] && [ -n "$SANITIZER_FLAGS" ] && echo -fno-sanitize=alignment) -I"$SRC/module-db/Database" -c "$src" -o "$o" ;;
      *)   $CXX "${std[@]}" "${flags[@]}" "${INCS[@]}" -c "$src" -o "$o" ;;
    esac
  fi
  echo "$o"
}

# ATStream only needs the at::Channel status strings (OK/ERROR/+CME ERROR:/...) that ATCommon.cpp defines;
# the rest of ATCommon.cpp is the FreeRTOS channel (cpp_freertos::Mutex, AT factory, timers). Take those
# definitions verbatim from upstream's ATCommon.cpp at build time, so they always match the tree.
mkdir -p "$OUT/gen"
{ echo '#include "ATCommon.hpp"'; echo 'using namespace at;'; grep -E '^const std::string Channel::' "$SRC/module-cellular/modem/ATCommon.cpp"; } > "$OUT/gen/at_channel_constants.cpp.new"
cmp -s "$OUT/gen/at_channel_constants.cpp.new" "$OUT/gen/at_channel_constants.cpp" || mv "$OUT/gen/at_channel_constants.cpp.new" "$OUT/gen/at_channel_constants.cpp"
rm -f "$OUT/gen/at_channel_constants.cpp.new"

$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$OUT/obj-fuzz/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/obj-fuzz/standalone_main.o"
LOGSTUB_F=$(obj fuzz mayhem/harnesses/log_stub.cpp)
LOGSTUB_T=$(obj test mayhem/harnesses/log_stub.cpp)

# 1) fuzz harnesses (project sources instrumented with $SANITIZER_FLAGS, DWARF 3)
for t in "${!SRCS[@]}"; do
  objs=()
  for s in ${SRCS[$t]}; do objs+=("$(obj fuzz "$s")"); done
  h=$(obj fuzz "mayhem/harnesses/fuzz_$t.cpp")
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$h" "${objs[@]}" "$LOGSTUB_F" "$OUT/obj-fuzz/lsan_off.o" -o "$OUT/fuzz_$t"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $COV_FLAGS "$OUT/obj-fuzz/standalone_main.o" "$h" "${objs[@]}" "$LOGSTUB_F" "$OUT/obj-fuzz/lsan_off.o" -o "$OUT/fuzz_$t-standalone"
done

# 2) upstream Catch2 unit tests for the fuzzed code, normal flags
INCS+=(-I"$CATCH2/single_include" -I"$SRC/module-services" -I"$SRC" -I"$SRC/module-bsp")
CATCH_MAIN=$(obj test test/catch2_main.cpp)
declare -A TESTS=(
  [cellular-cmux]="module-cellular/test/unittest_cmux.cpp"
  [pdu]="module-services/service-cellular/tests/unittest_Pdu.cpp module-services/service-cellular/Pdu.cpp"
  [utf8]="module-utils/unicode/utf8/test/unittest_utf8.cpp ${UTF8_SRCS[*]}"
  [ucs2]="module-utils/unicode/ucs2/test/unittest_ucs2.cpp ${UTF8_SRCS[*]}"
  [tar]="module-utils/tar/test/test_tar.cpp module-utils/tar/tar.cpp $MICROTAR/src/microtar.cpp"
  [json11]="third-party/json/test/json11-test.cpp third-party/json/json11.cpp"
  [unittest_ATStream]="module-cellular/test/unittest_ATStream.cpp module-cellular/modem/ATStream.cpp $OUT/gen/at_channel_constants.cpp"
  [cellular-response]="module-cellular/test/unittest_response.cpp module-cellular/at/response.cpp"
)
for t in "${!TESTS[@]}"; do
  objs=()
  for s in ${TESTS[$t]}; do objs+=("$(obj test "$s")"); done
  $CXX $COVERAGE_FLAGS "$CATCH_MAIN" "${objs[@]}" "$LOGSTUB_T" -o "$OUT/tests/$t"
done
echo "build.sh: done"
