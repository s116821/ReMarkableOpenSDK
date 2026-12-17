#!/bin/sh
# Build a development component. Only Qt in an explicitly opted-in application
# creates the plugin. No system plugin directories or services are changed here.
set -eu
out=${BUDDY_EDITOR_OUTPUT:?fresh output directory required}
test ! -e "$out" && test ! -L "$out" || exit 1
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
shared="$root/../rm2_3_28_0_172"
if [ -n "${QT_PROBE_SDK_ENV:-}" ]; then
    test -z "${BUDDY_EDITOR_TEST_APP:-}"
    . "$QT_PROBE_SDK_ENV"
    moc="$OECORE_NATIVE_SYSROOT/usr/libexec/moc"
    test "$(pkg-config --modversion Qt6Core)" = 6.10.3
    case "$($CXX -dumpmachine)" in arm*-linux-gnueabi*) ;; *) exit 1 ;; esac
    editor=dec257e07b443685a612a058119a88ede6dcba5365b81e265180785851ada6cc
    target=rm2-3.29.2.1-qt-editor-development-v1
else
    # The hosted integration job binds a separate build to its own Qt fixture.
    test "${BUDDY_EDITOR_TEST_APP:-}" = "$(dirname -- "$out")/fixture"
    test -x "$BUDDY_EDITOR_TEST_APP"
    moc=${QT_HOST_MOC:-/usr/lib/qt6/libexec/moc}
    editor=$(sha256sum "$BUDDY_EDITOR_TEST_APP" | cut -d' ' -f1)
    target=hosted-qt-fixture
fi

mkdir -p "$out/generic"
tmp=$(mktemp -d)
trap 'rm -f "$tmp/binding.h" "$tmp/plugin.moc" "$tmp/qt_qml_creation_bridge.moc" "$tmp/moc_reader_joined_creation_witness.cpp" "$tmp/moc_reader_selected_view_probe.cpp"; rmdir "$tmp"' EXIT
printf '{"schema":1,"profile":"%s","qt":"%s","executable_sha256":"%s","plugin":"buddyeditor","wire":4}\n' \
    "$target" "$(pkg-config --modversion Qt6Core)" "$editor" > "$out/profile.json"
profile=$(sha256sum "$out/profile.json" | cut -d' ' -f1)
printf 'namespace binding { constexpr char profile[]="%s"; constexpr char editor[]="%s"; }\n' \
    "$profile" "$editor" > "$tmp/binding.h"
"$moc" $(pkg-config --cflags-only-I Qt6Gui) -I"$root" "$root/plugin.cpp" -o "$tmp/plugin.moc"
"$moc" "$shared/qt_qml_creation_bridge.h" -o "$tmp/qt_qml_creation_bridge.moc"
for header in reader_joined_creation_witness reader_selected_view_probe; do
    "$moc" "$shared/$header.h" -o "$tmp/moc_$header.cpp"
done
${CXX:-c++} -std=c++17 -O2 -fPIC -shared -fvisibility=hidden -Wall -Wextra -Werror \
    -ffile-prefix-map="$tmp"=generated -ffile-prefix-map="$root"=qt_editor -Wl,-z,defs,-z,relro,-z,now -I"$tmp" -I"$shared" "$root/plugin.cpp" \
    "$shared/qt_qml_creation_bridge.cpp" "$tmp"/moc_*.cpp \
    $(pkg-config --cflags --libs Qt6Network Qt6Quick Qt6Qml Qt6Gui) -ldl \
    -o "$out/generic/libbuddyeditor.so"
chmod 0755 "$out/generic/libbuddyeditor.so"
cp "$root/../../LICENSE" "$out/LICENSE"
cd "$out"
sha256sum profile.json generic/libbuddyeditor.so LICENSE > SHA256SUMS
if [ "$target" != hosted-qt-fixture ]; then
    bundle=remarkable-open-sdk-rm2-3.29.2.1-qt-editor.tar
    tar --format=ustar --mtime=@0 --owner=0 --group=0 --numeric-owner --mode=u=rw,go=r \
        -cf "$bundle" LICENSE SHA256SUMS generic/libbuddyeditor.so profile.json
    gzip -n "$bundle"
    sha256sum "$bundle.gz"
fi
