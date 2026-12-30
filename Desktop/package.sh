#!/bin/sh
# Run from anywhere; never install anything on the build host.
set -eu
umask 022
cd "$(dirname "$0")/.."
cmake -S Desktop -B build -DCMAKE_BUILD_TYPE=Release -DWITH_NAUTILUS=ON -DBUILD_TESTING=ON "$@"
cmake --build build --parallel 4
desktop-file-validate Desktop/7zip-desktop.desktop
DESKTOP_SCREENSHOTS=1 ctest --test-dir build --output-on-failure
cpack --config build/CPackConfig.cmake -B build/packages
mkdir -p dist
version=$(awk -F '"' '/^#define MY_VERSION_NUMBERS / {print $2}' C/7zVersion.h)
package="7zip-desktop_${version}-1_$(dpkg --print-architecture).deb"
cp "build/packages/$package" dist/
cp build/desktop.png build/selection.png build/extract.png build/success.png dist/
(cd dist && sha256sum "$package" > "$package.sha256")
printf '安装包：dist/%s\n' "$package"
