# Keep Windows 7 dependency builds separate from the generic static triplet.
# These flags set the minimum Windows API declarations available to ports
# using vcpkg's C/C++ compiler settings; the final executable still needs an
# import audit and a real Windows 7 test.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE static)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_C_FLAGS "-DWINVER=0x0601 -D_WIN32_WINNT=0x0601")
set(VCPKG_CXX_FLAGS "-DWINVER=0x0601 -D_WIN32_WINNT=0x0601")
