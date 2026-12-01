# syntax=docker/dockerfile:1.7
#
# Commit-image Dockerfile (SMALL form, PREFERRED) — builds ON TOP of the org C/C++ base
# image (ghcr.io/savantenvs/base). The base already provides debian + clang/llvm +
# libFuzzer/afl++ + the identities + the build-contract ENV, so this only adds the
# per-commit build (built on top of the prebuilt base, rather than building the toolchain in-image).
#
# Build (from the repo root):
#   DOCKER_BUILDKIT=1 docker build -f mayhem/Dockerfile \
#       --build-arg COMMIT=$(git rev-parse HEAD) \
#       [--build-arg SOURCE_DATE_EPOCH=$(date +%s)] \
#       -t mytag .

# The org base, pinned to a fixed DATE-tagged base (YYYYMMDD; shared by all integrations
# minted against it). Use the current dated tag; pin by digest in production: ...base@sha256:<digest>.
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
# SOURCE_DATE_EPOCH stays an ARG (available to build.sh); do NOT bake it as an ENV — an
# empty value breaks clang ("must be a non-negative decimal integer") both here and for
# any in-image rebuild. build.sh unsets it when empty.
ARG SOURCE_DATE_EPOCH

# Sanitizer override: the base exports SANITIZER_FLAGS (ASan+UBSan, halting) as the default.
# To change it for a build (e.g. ASan-only, or add MSan): --build-arg SANITIZER_FLAGS="...".
# Declare it WITHOUT a default (no '='): an undefaulted ARG lets the base ENV flow through to
# build.sh when not passed, and an explicit --build-arg overrides it. (An empty default — `=` —
# would instead shadow the base ENV and silently wipe the sanitizers.)
ARG SANITIZER_FLAGS
# Coverage (optional, off by default): instrument the TEST build to measure how much of the project
# the suite exercises — --build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping".
# Empty by default (no effect on the normal oracle build); build.sh appends it to the test build only.
ARG COVERAGE_FLAGS=
# Build parallelism (optional). build.sh falls back to nproc when unset: --build-arg MAYHEM_JOBS=8
ARG MAYHEM_JOBS=

# The parsers compile against a handful of upstream's git submodules (magic_enum, microtar, GSL, date,
# FreeRTOS-Kernel headers, Catch2 for the unit tests, pugixml for the rich-text markup). The CI checkout does not carry them and the
# PATCH re-run is offline, so each is fetched ONCE here at the exact commit the superproject pins
# (`git submodule status`), sha256-verified, into /opt/toolchains/deps/<name>-<sha8>/src (read-only).
# All are header-only for these targets or compiled by build.sh itself (microtar.cpp), except re2 (the
# URC parsers' regex engine), built here once, uninstrumented, into re2-<sha8>/lib/libre2.a, the same
# source list as its CMakeLists RE2_SOURCES; RE2_USE_STD_MUTEX replaces upstream's FreeRTOS mutex wrapper.
# The rich-text target formats with real fonts: the font files are not in the tree, upstream's PurePhone build
# downloads them (products/PurePhone/CMakeLists.txt: MuditaOSPublicAssets 0.0.11 release, assets_community.json).
# Same files, from the tag publicassets_0.0.11-pure (commit 68e632f8), keeping only image/assets/fonts.
USER root
RUN set -eu; fetch() { name=$1 repo=$2 rev=$3 sum=$4; d=/opt/toolchains/deps/$name-$(echo $rev | cut -c1-8)/src; \
      mkdir -p "$d"; curl -fsSL -o /tmp/dep.tgz "https://codeload.github.com/$repo/tar.gz/$rev"; \
      echo "$sum  /tmp/dep.tgz" | sha256sum -c -; tar -xzf /tmp/dep.tgz --strip-components=1 -C "$d"; rm -f /tmp/dep.tgz; }; \
    fetch magic_enum Neargye/magic_enum 25d7f64dfb13ea17f149bd53c684edbb920638ac e35a8204785b578cc0980cf8e6a553996fda09e0c7456272757ce65334ad3b68; \
    fetch microtar mudita/microtar fc319e86e4710fa636af06cfdc98235c0088635b b9e56b07ef812a9b822b0c63f04e714faf94fb4e0ac1d5e0b4d65df3cf52d2e8; \
    fetch gsl microsoft/GSL b26f6d5ec7b043f9d459c1dfdd6da4d930d4e9b4 75d941a32c599caab8bb06afdec672df0e741b2bf8b459ea269087a8e9740fdc; \
    fetch date mudita/date 38d9771211f09adfece42e2b2a24fc256c197383 0e984cb270de35d58b098e96ba432e6336cd72a9983994b8d8b3b67221b0de49; \
    fetch freertos-kernel mudita/FreeRTOS-Kernel c5d50b33033b8496fcf631b6a183198511454dc0 86e5fb9e8d13a6d7f001b689f49a0ab0ba5114720649ab1742346bc5029776b4; \
    fetch catch2 mudita/Catch2 5ceb4ffc7d2dfe292ae77023acc7f6582f4fdeca 2b81761ae3802ed765797b2a5c4e10b125ab9633f02752620bbf14f8d4e73155; \
    fetch re2 mudita/re2 bb42c9623e4b60e13b76e7c34ac28cd84929bb86 4f87255f389df0ae18f622d17874278034f92cdbbe23477662700fb7f3463c04; \
    fetch pugixml mudita/pugixml 3594fd01041663c4a2f3f149e47d71835863fb02 4bbe1675d7504436cd3813a15d7ccd65d7901a988d63941ff644ccc4daae623a; \
    d=/opt/toolchains/deps/muditaos-public-assets-68e632f8/src; mkdir -p "$d"; \
    curl -fsSL -o /tmp/assets.tgz https://codeload.github.com/mudita/MuditaOSPublicAssets/tar.gz/68e632f83bfa08fb44f5183237e4fa15e1e77eec; \
    echo "1ea3239c4ceacd7e68b864604d955d24f384999381df8de530d3d99f3eaf2cf4  /tmp/assets.tgz" | sha256sum -c -; \
    tar -xzf /tmp/assets.tgz --strip-components=1 -C "$d" --wildcards '*/image/assets/fonts/*'; rm -f /tmp/assets.tgz; \
    test -f "$d/image/assets/fonts/fontmap.json"; \
    d=/opt/toolchains/deps/re2-bb42c962; mkdir -p "$d/lib" /tmp/re2-build; cd /tmp/re2-build; \
    for f in re2/bitstate re2/compile re2/dfa re2/filtered_re2 re2/mimics_pcre re2/nfa re2/onepass re2/parse \
             re2/perl_groups re2/prefilter re2/prefilter_tree re2/prog re2/re2 re2/regexp re2/set re2/simplify \
             re2/stringpiece re2/tostring re2/unicode_casefold re2/unicode_groups util/rune util/strutil; do \
      clang++ -std=c++17 -O2 -g -gdwarf-3 -DRE2_USE_STD_MUTEX -I"$d/src" -c "$d/src/$f.cc" -o "$(echo $f | tr / _).o"; \
    done; llvm-ar rcs "$d/lib/libre2.a" *.o; cd /; rm -rf /tmp/re2-build; \
    chmod -R a+rX,go-w /opt/toolchains/deps

# Source enters from the build CONTEXT (the CI checkout): the FULL repo (incl. .git
# history) is copied to /mayhem as `mayhem`; build.sh builds in place.
USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

# Anything a Dockerfile step materializes into the tree (downloaded fixtures, generated headers,
# vendored deps) MUST be committed or (re)created by build.sh: rlenv's patch grader runs
# `git clean -ffdX` before every graded build, so a gitignored, untracked file is gone by then and
# every honest patch scores zero (SPEC §6.2 item 16; verify-repo.sh checks it).
#
# OPTIONAL compile-cache pre-fill (SPEC §6.2 item 18). Bases minted with /opt/mayhem/ccache/prefill
# run the build under rlenv's pinned ccache, so the patch grader's first (otherwise cold) rebuild is
# warm — this is what keeps large C/C++ targets inside the build time limit. Older bases fall back to
# the plain build; a missing or stale pre-fill only costs a cold cache. Never enable ccache in
# build.sh or via ENV/PATH, and keep the compiler resolving by name (CC=clang) or nothing is cached.
RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

# Run the project's functional tests at build time IF the repo ships them (mayhem/test.sh is
# optional — omit it only when the repo has no tests meaningful for RL). A failing suite fails the
# image build, so the commit image is guaranteed to build AND pass its own tests.
RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh — repo ships no functional tests"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
