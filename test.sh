#!/bin/bash

# --- 1. Definisi Variabel Utama ---
ROOT_DIR="."
INCLUDE_DIR="$ROOT_DIR/include"
SRC_CORE_DIR="$ROOT_DIR/src/core"
SRC_IMPL_DIR="$ROOT_DIR/src/impl"
SRC_TOOLCHAIN_DIR="$ROOT_DIR/src/toolchain"
SRC_RUNTIME_DIR="$ROOT_DIR/src/runtime"

# --- 2. Membuat Semua Direktori Utama dan Subdirektori ---
echo "Membuat struktur direktori..."
mkdir -p $INCLUDE_DIR \
         $SRC_CORE_DIR \
         $SRC_IMPL_DIR \
         $SRC_TOOLCHAIN_DIR \
         $SRC_RUNTIME_DIR \
         $ROOT_DIR/build \
         $ROOT_DIR/cmake

# --- 3. Membuat File Header (include/) ---
echo "Membuat file header (.h)..."
touch $INCLUDE_DIR/fibnvm.h \
      $INCLUDE_DIR/cli.h \
      $INCLUDE_DIR/process.h \
      $INCLUDE_DIR/system.h \
      $INCLUDE_DIR/build.h

# --- 4. Membuat File Source (.c) ---
echo "Membuat file source (.c)..."

# Core files
touch $SRC_CORE_DIR/main.c \
      $SRC_CORE_DIR/cli.c

# Implementation files
touch $SRC_IMPL_DIR/process.c \
      $SRC_IMPL_DIR/system_utils.c \
      $SRC_IMPL_DIR/path_mgmt.c

# Toolchain files
touch $SRC_TOOLCHAIN_DIR/bootstrap.c

# Runtime files
touch $SRC_RUNTIME_DIR/node_build.c \
      $SRC_RUNTIME_DIR/bun_build.c

# --- 5. Membuat File Root Proyek ---
echo "Membuat file di root..."
touch $ROOT_DIR/install.sh \
      $ROOT_DIR/CMakeLists.txt \
      $ROOT_DIR/README.md

echo ""
echo "✅ Struktur proyek FIBNVM berhasil dibuat!"