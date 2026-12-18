# OpenAL Soft 1.24.3

Dynamically linked unmodified library under LGPL-2.0-or-later. Corresponding source is supplied as openal-soft-1.24.3.tar.bz2 (SHA-256 cb5e6197a1c0da0edcf2a81024953cc8fa8545c3b9474e48c852af709d587892). See ../OPENAL-COPYING.txt and the upstream source notices.

Use strict/provider.py with the pinned source copied to work/strict, Android NDK r29, CMake 3.22.1/Ninja, ABI arm64-v8a, API 30, c++_static, Release, LIBTYPE=SHARED, ALSOFT_REQUIRE_OPENSL=ON, ALSOFT_BACKEND_WAVE=OFF, ALSOFT_UTILS=OFF, ALSOFT_EXAMPLES=OFF, ALSOFT_INSTALL=OFF, ALSOFT_EMBED_HRTF_DATA=OFF, ALSOFT_UPDATE_BUILD_VERSION=OFF. Set WOG_NDK and WOG_TOOLS to your local tool directories. Strip debug symbols with the same NDK llvm-strip --strip-debug. Replace work/strict/libopenal.so and refresh its fingerprint in evidence/strict/build.json to build with your replacement; this changes the library-equivalence check intentionally. Local signing remains yours. No original game library is distributed.
