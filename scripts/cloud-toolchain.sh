#!/bin/sh
# Fork: installs the exact compiler and Node.js the app is built with, without Docker.
#
# CI and the app build run inside the ghcr.io/ootmm/toolchain image (see
# .github/workflows/ci.yml). This script downloads that image's compiler layer
# (mips64-ultra-elf gcc) and its Node.js layer straight from the registry and
# unpacks them, so a cloud session or a Linux machine builds the same bytes as
# the app. See docs/custom/cloud-toolchain.md.
#
#   sudo ./scripts/cloud-toolchain.sh          # or as root in a cloud session
#   export PATH=/opt/ootmm-toolchain/node/bin:$PATH   # optional: CI's Node.js
#
# The compiler goes to $PREFIX (default /opt/ootmm-toolchain) and is linked into
# $BINDIR (default /usr/local/bin). Node.js stays in $PREFIX/node and is only
# used when it is put first on PATH. Running it again does nothing unless the
# image tag in ci.yml changed.
#
# Needs curl, tar and node (for the JSON). In a cloud session the network must
# allow ghcr.io and pkg-containers.githubusercontent.com.
set -eu

cd "$(dirname "$0")/.."
PREFIX=${PREFIX:-/opt/ootmm-toolchain}
BINDIR=${BINDIR:-/usr/local/bin}
IMAGE=ootmm/toolchain
TAG=$(sed -n 's#.*container: ghcr.io/ootmm/toolchain:\([^ ]*\).*#\1#p' .github/workflows/ci.yml | head -n 1)
[ -n "$TAG" ] || { echo "No ghcr.io/ootmm/toolchain tag in .github/workflows/ci.yml" >&2; exit 1; }

if [ -f "$PREFIX/.tag" ] && [ "$(cat "$PREFIX/.tag")" = "$TAG" ] && command -v mips64-ultra-elf-gcc >/dev/null 2>&1; then
  echo "Toolchain $IMAGE:$TAG is already installed in $PREFIX"
  exit 0
fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

TOKEN=$(curl -fsS "https://ghcr.io/token?scope=repository:$IMAGE:pull" | node -e 'let s="";process.stdin.on("data",d=>s+=d).on("end",()=>console.log(JSON.parse(s).token))')
get() { curl -fsSL -H "Authorization: Bearer $TOKEN" "$@"; }

# The manifest, or the linux/amd64 one if the tag is a multi-platform index
get -H "Accept: application/vnd.docker.distribution.manifest.v2+json, application/vnd.oci.image.manifest.v1+json, application/vnd.docker.distribution.manifest.list.v2+json, application/vnd.oci.image.index.v1+json" \
  "https://ghcr.io/v2/$IMAGE/manifests/$TAG" > "$TMP/manifest.json"
AMD64=$(node -e 'const m=require(process.argv[1]); const p=(m.manifests||[]).find(x=>x.platform&&x.platform.os==="linux"&&x.platform.architecture==="amd64"); console.log(p?p.digest:"")' "$TMP/manifest.json")
if [ -n "$AMD64" ]; then
  get -H "Accept: application/vnd.docker.distribution.manifest.v2+json, application/vnd.oci.image.manifest.v1+json" \
    "https://ghcr.io/v2/$IMAGE/manifests/$AMD64" > "$TMP/manifest.json"
fi
CONFIG=$(node -e 'console.log(require(process.argv[1]).config.digest)' "$TMP/manifest.json")
get "https://ghcr.io/v2/$IMAGE/blobs/$CONFIG" > "$TMP/config.json"

# The layer made by the image step whose command mentions $1 (history entries
# without a layer of their own are skipped when counting)
layer() {
  node -e '
    const [m, c, word] = [require(process.argv[1]), require(process.argv[2]), process.argv[3]];
    const steps = c.history.filter(h => !h.empty_layer);
    const i = steps.findIndex(h => (h.created_by || "").includes(word));
    if (i < 0 || !m.layers[i]) { console.error(`No layer for ${word} in the image`); process.exit(1); }
    console.log(m.layers[i].digest);
  ' "$TMP/manifest.json" "$TMP/config.json" "$1"
}
fetch() {
  get -o "$TMP/layer.tgz" "https://ghcr.io/v2/$IMAGE/blobs/$1"
  [ "sha256:$(sha256sum "$TMP/layer.tgz" | cut -d ' ' -f 1)" = "$1" ] || { echo "Checksum mismatch for $1" >&2; exit 1; }
}

GCC_LAYER=$(layer mips64-ultra-elf-gcc)
NODE_LAYER=$(layer NODE_VERSION)

echo "Downloading the compiler from $IMAGE:$TAG"
fetch "$GCC_LAYER"
rm -rf "$PREFIX/usr" "$PREFIX/node"
mkdir -p "$PREFIX" "$BINDIR"
tar -xzf "$TMP/layer.tgz" -C "$PREFIX" --wildcards 'usr/bin/mips64-ultra-elf-*' 'usr/lib/gcc/mips64-ultra-elf' 'usr/mips64-ultra-elf'
for f in "$PREFIX"/usr/bin/mips64-ultra-elf-*; do
  ln -sf "$f" "$BINDIR/"
done

echo "Downloading Node.js from $IMAGE:$TAG"
fetch "$NODE_LAYER"
mkdir -p "$TMP/node"
tar -xzf "$TMP/layer.tgz" -C "$TMP/node" 'usr/local'
mv "$TMP/node/usr/local" "$PREFIX/node"

echo "$TAG" > "$PREFIX/.tag"
echo "Installed $("$BINDIR/mips64-ultra-elf-gcc" --version | head -n 1) in $PREFIX, linked into $BINDIR"
echo "CI's Node.js $("$PREFIX/node/bin/node" --version) is in $PREFIX/node/bin (put it first on PATH to use it)"
