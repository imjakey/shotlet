#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"

# Windows PowerShell 5.1 按本地代码页读取无 BOM 的脚本，中文注释可能吞掉下一行命令。
if [[ "$(head -c 3 "$REPO_DIR/build.ps1")" != $'\xEF\xBB\xBF' ]]; then
    echo "build.ps1 必须保留 UTF-8 BOM" >&2
    exit 1
fi

HELP_OUTPUT="$("$REPO_DIR/build.sh" --help)"

grep -q -- "--app" <<< "$HELP_OUTPUT"
grep -q -- "--node" <<< "$HELP_OUTPUT"
grep -q -- "--sdk" <<< "$HELP_OUTPUT"
grep -q -- "--tests" <<< "$HELP_OUTPUT"
grep -q -- "--all" <<< "$HELP_OUTPUT"
grep -q -- "Commands:" <<< "$HELP_OUTPUT"
grep -q -- "Outputs:" <<< "$HELP_OUTPUT"
grep -q -- "build/native/darwin-arm64/shotlet.node" <<< "$HELP_OUTPUT"
grep -q -- "build/native/darwin-x64/shotlet.node" <<< "$HELP_OUTPUT"

if "$REPO_DIR/build.sh" --macos-arm64 >/tmp/shotlet-build-script-test.out 2>&1; then
    echo "expected --macos-arm64 to be rejected"
    exit 1
fi

grep -q -- "unknown argument '--macos-arm64'" /tmp/shotlet-build-script-test.out
