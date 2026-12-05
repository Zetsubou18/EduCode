#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
llama_dir="${LLAMA_CPP_DIR:-$root/.runtime/llama.cpp}"
build_dir="$root/.runtime/inline-completion-linux"
commit="c82b7988662405e595b2ac5ac4bafd2915606db8"

if [[ ! -d "$llama_dir/.git" ]]; then
  mkdir -p "$(dirname "$llama_dir")"
  mkdir -p "$llama_dir"
  git -C "$llama_dir" init
  git -C "$llama_dir" remote add origin https://github.com/ggml-org/llama.cpp.git
fi
if git -C "$llama_dir" cat-file -e "$commit^{commit}" 2>/dev/null; then
  git -C "$llama_dir" checkout --detach "$commit"
else
  git -C "$llama_dir" fetch --depth 1 origin "$commit"
  git -C "$llama_dir" checkout --detach FETCH_HEAD
fi
cmake -S "$root/experiments/inline-completion" -B "$build_dir" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DLLAMA_CPP_DIR="$llama_dir"
cmake --build "$build_dir" --target InlineCompletion --parallel "${EDUCODE_BUILD_JOBS:-2}"
mkdir -p "$root/tools/ai-inline"
install -m 755 "$build_dir/InlineCompletion" "$root/tools/ai-inline/InlineCompletion"
printf '%s\n' "AI Inline Completion helper: $root/tools/ai-inline/InlineCompletion"
