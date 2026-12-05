#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
version="0.13.10"
archive="$root/.runtime/uv-x86_64-unknown-linux-gnu.tar.gz"
expected="bf65ac1a0af10f92c522d91ac096c7c0a39657647b155577e7836c2cbbb4526c"
target="$root/tools/uv/uv"

if [[ -x "$target" ]]; then
  exit 0
fi
mkdir -p "$root/.runtime" "$root/tools/uv"
python3 - "$archive" "$version" <<'PY'
import pathlib, sys, urllib.request
target, version = pathlib.Path(sys.argv[1]), sys.argv[2]
url = f'https://github.com/astral-sh/uv/releases/download/{version}/uv-x86_64-unknown-linux-gnu.tar.gz'
with urllib.request.urlopen(url, timeout=60) as response, target.open('wb') as output:
    while chunk := response.read(1024 * 1024):
        output.write(chunk)
PY
actual="$(sha256sum "$archive" | cut -d' ' -f1)"
[[ "$actual" == "$expected" ]] || { rm -f -- "$archive"; echo 'uv checksum mismatch' >&2; exit 1; }
temporary="$(mktemp -d)"
trap 'rm -rf -- "$temporary"' EXIT
tar -xzf "$archive" -C "$temporary" --strip-components=1
install -m 755 "$temporary/uv" "$target"
printf '%s\n' "uv runtime: $target"
