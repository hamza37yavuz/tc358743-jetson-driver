# JetPack 6.2 (L4T 36.4.3) Cross-Compilation Setup Guide

## Background

Direct development and compilation on embedded Jetson devices is extremely slow and inefficient. Cross-compilation leverages powerful x86_64 host machines to build applications for ARM64 targets, reducing build times by 10-20x. This guide establishes a reliable, standardized development environment for all team members.

**Hardware:**
- Target: Jetson Orin NX + Xavier NX carrier board
- Host: Ubuntu 22.04 LTS
- Software: JetPack 6.2 (L4T 36.4.3)

---
## Quick Start 

### Prerequisites
```bash
Ubuntu 22.04 LTS host machine
Internet connection
At least 50 GB free disk space
Jetson Orin NX flashed with JetPack 6.2 (L4T 36.4.3)
```

### Step 1: Create Working Directory
```bash
mkdir -p ~/jetson_dev
cd ~/jetson_dev
export TOP=$(pwd)
```

### Step 2: Download and Install Toolchain
```bash
cd $TOP
wget https://developer.nvidia.com/downloads/embedded/l4t/r36_release_v3.0/toolchain/aarch64--glibc--stable-2022.08-1.tar.bz2
tar -xjf aarch64--glibc--stable-2022.08-1.tar.bz2
mv aarch64--glibc--stable-2022.08-1 toolchain

# Verify installation
export CROSS_COMPILE=$TOP/toolchain/bin/aarch64-buildroot-linux-gnu-
${CROSS_COMPILE}gcc --version
# Expected output: aarch64-buildroot-linux-gnu-gcc.br_real (Buildroot 2022.08) 11.3.0
```

### Step 3: Setup Environment Variables
```bash
export TOP=~/jetson_dev
export TOOLCHAIN=$TOP/toolchain
export PATH=$TOOLCHAIN/bin:$PATH
export CROSS_COMPILE=$TOOLCHAIN/bin/aarch64-buildroot-linux-gnu-
export ARCH=arm64

# Verify
echo "CROSS_COMPILE: $CROSS_COMPILE"
${CROSS_COMPILE}gcc --version
```

### Step 4: Test with Hello World

Create test directory:
```bash
mkdir -p $TOP/examples/hello_world
cd $TOP/examples/hello_world
```

Create hello_world.cpp:
```cpp
#include <iostream>
#include <cstring>
#include <unistd.h>

int main(int argc, char* argv[]) {
    std::cout << "==================================\n";
    std::cout << "Hello World from Jetson Orin NX!\n";
    std::cout << "==================================\n\n";
    
    std::cout << "Application Information:\n";
    std::cout << "  - Program Name: " << argv[0] << "\n";
    std::cout << "  - Process ID: " << getpid() << "\n";
    std::cout << "  - Parent ID: " << getppid() << "\n";
    
    int result = 0;
    for (int i = 1; i <= 5; i++) {
        result += i;
        std::cout << "  - Loop " << i << ": Sum = " << result << "\n";
    }
    
    std::cout << "\nProgram completed successfully!\n";
    return 0;
}
```

Create CMakeLists.txt:
```cmake
cmake_minimum_required(VERSION 3.10)
project(HelloWorld)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

add_executable(hello_world hello_world.cpp)

target_compile_options(hello_world PRIVATE -O2 -march=armv8-a)

install(TARGETS hello_world DESTINATION bin)
```

Create toolchain.cmake:
```cmake
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(CMAKE_C_COMPILER $ENV{CROSS_COMPILE}gcc)
set(CMAKE_CXX_COMPILER $ENV{CROSS_COMPILE}g++)
set(CMAKE_AR $ENV{CROSS_COMPILE}ar)
set(CMAKE_RANLIB $ENV{CROSS_COMPILE}ranlib)
set(CMAKE_STRIP $ENV{CROSS_COMPILE}strip)

set(CMAKE_C_FLAGS "-march=armv8-a -O2")
set(CMAKE_CXX_FLAGS "-march=armv8-a -O2")
```

Build:
```bash
cd $TOP/examples/hello_world
mkdir build && cd build
cmake -DCMAKE_TOOLCHAIN_FILE=../toolchain.cmake ..
make -j$(nproc)
```

Expected build output:
```
-- The C compiler identification is GNU 11.3.0
-- The CXX compiler identification is GNU 11.3.0
-- Detecting C compiler ABI info - done
-- Check for working C compiler: /home/amna/hmz/AIL-534/toolchain/bin/aarch64-buildroot-linux-gnu-gcc - skipped
-- Configuring done
-- Generating done
[ 50%] Building CXX object CMakeFiles/hello_world.dir/hello_world.cpp.o
[100%] Linking CXX executable hello_world
[100%] Built target hello_world
```

Verify ARM64 architecture:
```bash
file hello_world
# Expected: ELF 64-bit LSB pie executable, ARM aarch64, version 1 (SYSV), dynamically linked, for GNU/Linux 3.7.0
```

Deploy to Jetson:
```bash
scp hello_world <USER>@<JETSON_IP>:/tmp/
ssh <USER>@<JETSON_IP> "chmod +x /tmp/hello_world && /tmp/hello_world"
```

Verified output from Jetson Orin NX:
```
==================================
Hello World from Jetson Orin NX!
==================================

Application Information:
  - Program Name: ./hello_world
  - Process ID: 3223
  - Parent ID: 3210
  - Loop 1: Sum = 1
  - Loop 2: Sum = 3
  - Loop 3: Sum = 6
  - Loop 4: Sum = 10
  - Loop 5: Sum = 15

Program completed successfully!
```
For teams with CUDA development requirements, the same cross-compilation methodology applies to CUDA applications. The provided Hello World example demonstrates the fundamental cross-compilation workflow. CUDA-based projects follow an identical build process: create source files, configure CMakeLists.txt with CUDA language support, use the cross-compile toolchain, and deploy to Jetson.

Important Note: The CUDA example requires NVIDIA CUDA Toolkit 12.2+ installed on the host Ubuntu 22.04 machine. The CUDA compiler (nvcc) must be available on the host for cross-compiling CUDA kernels targeting the Jetson's GPU architecture (Compute Capability 8.7 for Orin NX). If CUDA is not installed on the host, the same cross-compilation framework demonstrated in this Hello World guide can still be applied to pure C/C++ projects, which covers most application development scenarios. For organizations planning GPU-accelerated development, installing CUDA on the host is a recommended setup step, though the fundamental cross-compilation principles remain consistent regardless of language or library dependencies.

---
## Key Files

| Component | Location | Purpose |
|-----------|----------|---------|
| Toolchain | ~/jetson_dev/toolchain/ | Cross-compiler binaries |
| Environment | Export commands | PATH and compiler settings |
| Examples | ~/jetson_dev/examples/ | Test applications |
| CMakeLists.txt | Project root | Build configuration |
| toolchain.cmake | Project root | Cross-compile settings |
