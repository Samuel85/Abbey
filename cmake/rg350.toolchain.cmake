# Toolchain of the RG350 (OpenDingux, MIPS)

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR mipsel)

set(RG350_TOOLCHAIN /opt/gcw0-toolchain/usr CACHE PATH "Folder of the gcw0 toolchain")
# also for the projects that CMake makes to test the compiler
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES RG350_TOOLCHAIN)

set(CMAKE_C_COMPILER   ${RG350_TOOLCHAIN}/bin/mipsel-gcw0-linux-uclibc-gcc)
set(CMAKE_CXX_COMPILER ${RG350_TOOLCHAIN}/bin/mipsel-gcw0-linux-uclibc-g++)

set(CMAKE_FIND_ROOT_PATH ${RG350_TOOLCHAIN}/mipsel-gcw0-linux-uclibc/sysroot)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
