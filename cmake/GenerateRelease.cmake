file(SHA256 "${MODULE}" DLL_HASH)
file(SIZE "${MODULE}" DLL_SIZE)
file(MAKE_DIRECTORY "${OUTPUT}")
file(
    WRITE "${OUTPUT}/release.generated.h"
    "#pragma once\nnamespace release {\ninline constexpr wchar_t sha256[] = L\"${DLL_HASH}\";\ninline constexpr unsigned long long size = ${DLL_SIZE};\ninline constexpr wchar_t filename[] = L\"RobrunOverlay-${VERSION}.dll\";\n}\n"
)
file(WRITE "${OUTPUT}/manifest.txt" "ROBRUN-XT-1\n${DLL_HASH}\n${DLL_SIZE}\nRobrunOverlay-${VERSION}.dll\n")
file(COPY_FILE "${MODULE}" "${OUTPUT}/RobrunOverlay-${VERSION}.dll" ONLY_IF_DIFFERENT)
