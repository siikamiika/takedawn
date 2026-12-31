# Takedawn for Windows x64 and Linux x86-64, built in containers with podman
# (or docker buildx). The North America (NTSC-U) disc only. From this folder,
# with the toolkit checkout beside it and your own disc's folder:
#
#   podman build --build-context toolkit=../xboxrecomp \
#       --build-context disc="Burnout 3 - Takedown" -o dist/container .
#
#   dist/container/Takedawn-<version>-windows-x64.zip
#   dist/container/Takedawn-<version>-linux-x86_64.AppImage
#
# One of them alone: --target windows or --target linux.
#
#   toolkit   the xboxrecomp checkout, as it is on disk
#   disc      a folder with your default.xbe; nothing else in it is read
#
#   --build-arg JOBS=<n>            compiler jobs of each build (default 8;
#                                   podman builds one after the other)
#   --build-arg GAME_COMMIT=<id>    what --version and SOURCE.txt say it was
#   --build-arg TOOLKIT_COMMIT=<id> built from (default: unknown)
#
# The sources are the working trees, changes that are not committed included.
# The images hold C made from your default.xbe: do not push or share them.
# The files in dist/container hold no game data.

# As SNIPER_SDK_IMAGE in tools/release/pins.env (linux-build checks it).
ARG SNIPER_SDK_IMAGE=registry.gitlab.steamos.cloud/steamrt/sniper/sdk@sha256:1c33c507bc75d012e77df5727f93b0d5b8c3f7c8d4142ba5f7a16882cc92e014

# Stand-ins, so that a forgotten --build-context fails here and is not looked
# up as an image in a registry.
FROM scratch AS toolkit
FROM scratch AS disc

# ── tools: everything but the compilers ──────────────────────────────
# sh is bash here: the RUN lines source tools/release/common.sh. (SHELL would
# not reach the later stages in the OCI format, podman's default.)
FROM docker.io/library/debian:trixie-slim AS tools
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        binutils ca-certificates cmake curl git libglib2.0-0t64 librsvg2-bin \
        ninja-build python3 python3-venv rsync squashfs-tools unzip xz-utils zip \
    && rm -rf /var/lib/apt/lists/* && ln -sf bash /bin/sh \
    && python3 -m venv /opt/venv \
    && /opt/venv/bin/pip install --no-cache-dir capstone==5.0.7
ENV TAKEDAWN_REGIONS=NTSC-U XBOXRECOMP_DIR=/src/toolkit \
    TAKEDAWN_DEPS=/opt/deps BO3_WINDEPS=/opt/windeps
WORKDIR /src/game

# ── gen: default.xbe translated to C ─────────────────────────────────
# Only what the regen reads, so that other changes do not run it again.
FROM tools AS gen
COPY --from=toolkit tools /src/toolkit/tools
COPY --from=toolkit templates /src/toolkit/templates
COPY VERSION regen.sh ./
COPY cmake cmake
COPY config config
COPY src/game/recomp src/game/recomp
COPY tools/install/supported.json tools/install/
COPY tools/release/common.sh tools/release/gen.sh tools/release/
COPY --from=disc ["default.xbe", "/src/game/Burnout 3 Takedown/default.xbe"]
RUN ln -s /opt/venv .venv && NICE=0 tools/release/gen.sh

# ── downloads, all pinned by tools/release/pins.env ──────────────────
FROM tools AS downloads
COPY VERSION ./
COPY tools/release/common.sh tools/release/pins.env tools/release/
COPY tools/release/upscaler tools/release/upscaler
RUN mkdir -p /src/toolkit/tools/recomp /dl/sdl /dl/qt \
    && source tools/release/common.sh && source tools/release/pins.env \
    && fetch() { curl -fsSL --retry 3 -o "$3" "$1" && echo "$2  $3" | sha256sum -c -; } \
    && fetch "$SDL3_URL" "$SDL3_SHA256" /dl/sdl/SDL3.tar.gz \
    && fetch "$SDL2COMPAT_URL" "$SDL2COMPAT_SHA256" /dl/sdl/sdl2-compat.tar.gz \
    && fetch "$QTBASE_SRC_URL" "$QTBASE_SRC_SHA256" /dl/qt/qtbase.tar.xz \
    && fetch "$APPIMAGE_RUNTIME_URL" "$APPIMAGE_RUNTIME_SHA256" /dl/appimage-runtime \
    && stage_upscaler linux /tmp/up /tmp/up/models \
    && stage_upscaler windows /tmp/up /tmp/up/models \
    && rm -rf /tmp/up

# ── sources: both trees and the generated code ───────────────────────
FROM tools AS sources
ARG GAME_COMMIT=unknown
ARG TOOLKIT_COMMIT=unknown
COPY --from=toolkit . /src/toolkit
COPY . /src/game
COPY --from=gen /src/game/src/game/recomp/gen /src/game/src/game/recomp/gen
RUN rm -rf /src/toolkit/.git \
    && echo "$GAME_COMMIT" > BUILD_COMMIT \
    && echo "$TOOLKIT_COMMIT" > /src/toolkit/BUILD_COMMIT

# ── Windows: cross-built with llvm-mingw ─────────────────────────────
FROM downloads AS windows-deps
COPY tools/win/fetch-deps.sh tools/win/
COPY cmake/llvm-mingw-x86_64.cmake cmake/
RUN tools/win/fetch-deps.sh \
    && rm -rf /opt/windeps/dl /opt/windeps/glslang-src /opt/windeps/glslang-build
# Qt for the setup window: the Windows kit, and the Linux one of the same
# version for its moc and rcc, with the ICU those are linked to.
RUN source tools/release/common.sh && source tools/release/pins.env \
    && qt_kit windows desktop win64_llvm_mingw \
    && qt_kit linux desktop linux_gcc_64 \
    && cd /tmp && /opt/deps/aqt-venv/bin/aqt install-qt linux desktop "$QT_VERSION" linux_gcc_64 \
        --archives icu -O /opt/deps/qt

FROM windows-deps AS windows-build
ARG JOBS=8
COPY --from=sources /src /src
RUN JOBS="$JOBS" NICE=0 tools/release/build-windows.sh --no-setup \
    && source tools/release/common.sh \
    && mkdir /out && cd build/release/windows \
    && zip -qr "/out/Takedawn-$VERSION-windows-x64.zip" Takedawn

# ── Linux: in the Steam Runtime SDK, for its old glibc ───────────────
FROM ${SNIPER_SDK_IMAGE} AS linux-sdl
ARG JOBS=8
COPY --from=downloads /dl/sdl /sdlsrc
COPY tools/release/linux/patches /sdlsrc/patches
COPY tools/release/linux/build-sdl.sh /
RUN mkdir -p /sdlout /sdlbuild && JOBS="$JOBS" NICE=0 sh /build-sdl.sh

FROM ${SNIPER_SDK_IMAGE} AS linux-qt
ARG JOBS=8
COPY --from=downloads /dl/qt /qtsrc
COPY tools/release/linux/build-qt.sh /
RUN mkdir -p /qtout /qtbuild && JOBS="$JOBS" NICE=0 sh /build-qt.sh

# What goes into the AppDir beside the program, as tools/release/build-linux.sh
# makes it: the SDK has no SVG renderer.
FROM downloads AS linux-stage
COPY --from=sources /src /src
RUN source tools/release/common.sh && source tools/release/pins.env && assert_gen_all \
    && mkdir -p /stage/glyphs /stage/icons \
    && cp tools/release/linux/AppRun tools/release/linux/takedawn.desktop /stage/ \
    && render_icon assets/icon/takedawn.svg 256 /stage/takedawn-256.png \
    && for s in 16 32 64 128 256 512; do \
           render_icon assets/icon/takedawn.svg "$s" "/stage/icons/icon-$s.png"; done \
    && python3 tools/glyphs/build.py assets/glyphs \
           /stage/glyphs/bo3_glyph_art.c /stage/glyphs/bo3_glyph_art.h \
    && sed -e "s/@VERSION@/$VERSION/g" -e "s/@DISC@/$DISC_NAME/g" \
           tools/release/linux/README.txt > /stage/README.txt \
    && printf '%s' "$QT_VERSION" > /stage/qt-version \
    && copy_licenses /stage/licenses qt \
    && stage_upscaler linux /stage/upscaler /stage/upscaler/models

FROM ${SNIPER_SDK_IMAGE} AS linux-build
ARG SNIPER_SDK_IMAGE
ARG JOBS=8
COPY --from=sources /src /src
COPY --from=linux-stage /stage /stage
COPY --from=linux-sdl /sdlout /sdl
COPY --from=linux-qt /qtout /qt
RUN grep -qxF "SNIPER_SDK_IMAGE=$SNIPER_SDK_IMAGE" /src/game/tools/release/pins.env \
        || { echo "SNIPER_SDK_IMAGE is not the one in tools/release/pins.env" >&2; exit 1; }
RUN mkdir -p /out \
    && JOBS="$JOBS" NICE=0 BO3_REGIONS=NTSC-U sh /src/game/tools/release/linux/in-container.sh

FROM linux-stage AS linux-pack
COPY --from=linux-build /out/AppDir /AppDir
RUN source tools/release/common.sh && assert_gen_all \
    && mkdir /out && app="/out/Takedawn-$VERSION-linux-x86_64.AppImage" \
    && mksquashfs /AppDir /tmp/fs.squashfs -root-owned -noappend -comp zstd \
           -Xcompression-level 19 -b 1M -quiet -no-progress \
    && cat /dl/appimage-runtime /tmp/fs.squashfs > "$app" && chmod 755 "$app" \
    && rm /tmp/fs.squashfs && mkdir /tmp/home \
    && HOME=/tmp/home "$app" --appimage-extract-and-run --version > /tmp/version.txt \
    && check_version /tmp/version.txt "the AppImage"

# ── what -o writes ───────────────────────────────────────────────────
FROM scratch AS windows
COPY --from=windows-build /out /

FROM scratch AS linux
COPY --from=linux-pack /out /

FROM scratch AS all
COPY --from=windows-build /out /
COPY --from=linux-pack /out /
