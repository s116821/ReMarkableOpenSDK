#!/bin/sh
# Build the owned application before its key-specific observation plugin.
# A target build only compiles. It has no installer or stock editor profile.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
shared="$root/../rm2_3_28_0_172"
out=${RM1_QT_FIXTURE_OUTPUT:?fresh output directory required}
test ! -e "$out" && test ! -L "$out" || exit 1
umask 077
mkdir "$out"
out=$(CDPATH= cd -- "$out" && pwd)
mkdir "$out/generic"
tmp=$(mktemp -d)
trap 'rm -f "$tmp/reader_selected_view_fixture.moc" "$tmp/moc_probe.cpp" "$tmp/plugin.moc" "$tmp/fixture.moc" "$tmp/binding.h"; rmdir "$tmp"' EXIT

if [ -n "${QT_PROBE_SDK_ENV:-}" ]; then
    . "$QT_PROBE_SDK_ENV"
    moc="$OECORE_NATIVE_SYSROOT/usr/libexec/moc"
    test "$(pkg-config --modversion Qt6Core)" = 6.10.3
    case "$($CXX -dumpmachine)" in arm*-linux-gnueabi*) ;; *) exit 1 ;; esac
    profile=rm1-arm-qt-fixture
else
    moc=${QT_HOST_MOC:-/usr/lib/qt6/libexec/moc}
    profile=hosted-qt-observation-fixture
fi

"$moc" "$shared/reader_selected_view_probe.h" -o "$tmp/moc_probe.cpp"
"$moc" -DREADER_SELECTED_VIEW_WITH_CREATION_WITNESS "$shared/reader_selected_view_fixture.cpp" -o "$tmp/reader_selected_view_fixture.moc"
"$moc" $(pkg-config --cflags-only-I Qt6Gui) -I"$root" "$root/plugin.cpp" -o "$tmp/plugin.moc"
"$moc" "$root/fixture.cpp" -o "$tmp/fixture.moc"
compile() {
    ${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -O1 -fPIC -pthread -fvisibility=hidden \
        -I"$tmp" -I"$shared" -ffile-prefix-map="$tmp"=generated -ffile-prefix-map="$root"=observer \
        -Wl,-z,defs,-z,relro,-z,now "$@" "$tmp/moc_probe.cpp" \
        $(pkg-config --cflags --libs Qt6Network Qt6Qml Qt6Gui Qt6Quick) -ldl
}
compile -pie "$root/fixture.cpp" -o "$out/fixture"
app=$(sha256sum "$out/fixture" | cut -d' ' -f1)
printf '{"schema":1,"profile":"%s","qt":"%s","executable_sha256":"%s","plugin":"buddyobserve","wire":4}\n' \
    "$profile" "$(pkg-config --modversion Qt6Core)" "$app" > "$out/profile.json"
identity=$(sha256sum "$out/profile.json" | cut -d' ' -f1)
printf 'namespace binding { constexpr char profile[]="%s"; constexpr char editor[]="%s"; }\n' \
    "$identity" "$app" > "$tmp/binding.h"
compile -shared "$root/plugin.cpp" -o "$out/generic/libbuddyobserve.so"
cd "$out"
sha256sum fixture profile.json generic/libbuddyobserve.so > SHA256SUMS
if [ "$profile" = hosted-qt-observation-fixture ]; then
    export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QT_PLUGIN_PATH="$out"
    timeout --kill-after=1s 60s "$out/fixture" "$out"
    reply=$(timeout --kill-after=1s 30s "$out/fixture" --observe-once "$out")
    test "$reply" = 'observed synthetic page 18 of 20, complete order verified'

    # A crash, timeout or late failure inside Qt is not a pre-launch refusal.
    expect_refusal() {
        expected=$1
        shift
        status=0
        reply=$(timeout --kill-after=1s 5s "$@" 2>&1) || status=$?
        test "$status" = 1 && test "$reply" = "FAIL $expected" || exit 1
    }
    arguments='fixture [--observe-once] ABSOLUTE_OUTPUT_DIRECTORY'
    rendering='offscreen software rendering required'
    expect_refusal "$arguments" "$out/fixture" --observe-once .
    expect_refusal "$arguments" "$out/fixture" --observe-once "$out" -platform invalid
    expect_refusal "$arguments" "$out/fixture" --child -plugin buddyobserve:/tmp -platform invalid
    expect_refusal "$rendering" env -u QT_QPA_PLATFORM "$out/fixture" --observe-once "$out"
    expect_refusal "$rendering" env QT_QPA_PLATFORM=invalid "$out/fixture" --observe-once "$out"
    expect_refusal "$rendering" env -u QT_QUICK_BACKEND "$out/fixture" --observe-once "$out"
    expect_refusal "$rendering" env QT_QUICK_BACKEND=invalid "$out/fixture" --observe-once "$out"
    echo 'PASS hosted RM1 single observation and pre-launch refusals'
fi
