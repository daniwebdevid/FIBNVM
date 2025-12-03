# Tentukan versi CMake minimum yang dibutuhkan
cmake_minimum_required(VERSION 3.10)

# Beri nama project
project(MySimpleApp C)

# Tentukan program executable yang akan dibangun
# Nama executable: MySimpleApp
# Source file: main.cpp
add_executable(fibnvm src/main.c)