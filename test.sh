#!/bin/sh
# 自动冒烟测试：构建 + 版本 + 本地配置参数 + Lua 配置加载
set -eu

cd "$(dirname "$0")"

fails=0
pass() { printf 'ok   %s\n' "$1"; }
bad()  { printf 'FAIL %s\n' "$1"; fails=$((fails + 1)); }

make >/dev/null
pass "build"

[ -f assets/ghost-pet/0.xpm ] && pass "ghost pet assets exist" || bad "ghost pet assets missing"

want="dmenux-$(cat VERSION)"
[ "$(./dmenu -v)" = "$want" ] && pass "-v -> $want" || bad "-v"
[ "$(./dmenu --version)" = "$want" ] && pass "--version -> $want" || bad "--version"

./dmenu -h 2>&1 | grep -q -- '--config' && pass "-h lists --config" || bad "-h"

tmp=$(mktemp -d ./dmenu-test.XXXXXX)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
printf 'return {\n' > "$tmp/bad.lua"

for opt in -cfg --config; do
    err=$(timeout 5 env DISPLAY=:999 ./dmenu "$opt" "$tmp/bad.lua" </dev/null 2>&1 || true)
    case "$err" in
        *"$tmp/bad.lua"*) pass "$opt loads the given config" ;;
        *) bad "$opt loads the given config: $err" ;;
    esac
done

# 用不存在的 DISPLAY 让程序在加载配置后立即退出，不会抢占输入
err=$(timeout 5 env DISPLAY=:999 ./dmenu -cfg sample-config.lua </dev/null 2>&1 || true)
case "$err" in
    *"config:"*) bad "sample-config.lua failed to load: $err" ;;
    *) pass "sample-config.lua parses (incl. pet section)" ;;
esac

[ "$fails" -eq 0 ] || { printf '%d test(s) failed\n' "$fails" >&2; exit 1; }
printf 'all tests passed\n'
