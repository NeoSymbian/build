# SPDX-License-Identifier: Apache-2.0
# images.sh -- the Docker image every NeoSymbian build runs in, pinned by digest (sourced by build.sh, neo).
# docker/toolchain -> .github/workflows/toolchain.yml publishes.
# To move a pin: run the workflow, take the digest from its summary, change it here.
BUILD_IMAGE="${BUILD_IMAGE:-ghcr.io/neosymbian/toolchain@sha256:087179608b0aeaea9ac9940c31de05d440f2c6b32ca3fe7ec7c1c22d24a4f04b}"
