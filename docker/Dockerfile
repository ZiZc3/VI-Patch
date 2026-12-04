# Build image for vi-patch.elf and the radio parts, with the toolchain the releases use.
#
# The 1.9.2 ELFs name "Ubuntu clang version 18.1.8 (20ubuntu8)" and "Linker: Ubuntu LLD 18.1.8" in .comment: clang-18
# from Ubuntu 26.04. The SDK is the PS5 Payload SDK v0.42 release zip. The radio parts also need nasm and xxd
# (radiocustom), gcc and binutils (radioinject caves), cmake and ninja (vi-radio.elf in an OnionHEN tree) and rev from
# bsdextrautils (the SDK's prospero-ar).
#
# Used by docker/build.sh.
FROM ubuntu:26.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
      ca-certificates curl unzip make python3 file \
      clang-18 lld-18 llvm-18 llvm-18-dev \
      gcc libc6-dev binutils nasm xxd cmake ninja-build bsdextrautils \
 && rm -rf /var/lib/apt/lists/*

ARG SDK_TAG=v0.42
ARG SDK_SHA256=8cfbc7cd5811e719eb4f0c47eea668d3dc7b40bc8ab11c4a5031d40c23ec02da
RUN curl -fsSL -o /tmp/sdk.zip "https://github.com/ps5-payload-dev/sdk/releases/download/${SDK_TAG}/ps5-payload-sdk.zip" \
 && echo "${SDK_SHA256}  /tmp/sdk.zip" | sha256sum -c - \
 && unzip -q /tmp/sdk.zip -d /opt \
 && rm /tmp/sdk.zip \
 && test -x /opt/ps5-payload-sdk/bin/prospero-clang
ENV PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk LLVM_CONFIG=/usr/bin/llvm-config-18

# OnionHEN for vi-radio.elf: only source/ and third_party/cjson, and only the libraries the player links.
# 570dc82 (2026-10-02) is the revision the 1.9.2 player and speaker service rebuild from byte for byte.
# ONION is the path the release build used: vi-radio.elf carries it (DT_RUNPATH and one __FILE__), so keep it.
ARG ONION_COMMIT=570dc82ba69c46621f1c22ffbcb9d1c8d1a00bc4
ENV ONION=/home/chad/ps5/wallpaper/onionHEN
RUN mkdir -p "$ONION" \
 && curl -fsSL "https://github.com/aydencharles/onionHEN/archive/${ONION_COMMIT}.tar.gz" \
    | tar -xz -C "$ONION" --strip-components=1 --wildcards '*/source' '*/third_party/cjson' \
 && sed -i -E '/^add_subdirectory\(/{/\((libonion_proc|libonion_platform|libonion_elfldr|libNineS)\)/!d}' \
      "$ONION/source/CMakeLists.txt" \
 && echo 'add_subdirectory(vi_radio)' >> "$ONION/source/CMakeLists.txt"
COPY vi_radio.cmake $ONION/source/vi_radio/CMakeLists.txt
