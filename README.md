# SAAR — Single-App Adaptive Runtime

A next-generation Windows communication runtime that runs Android APKs (WhatsApp) natively — no VM, no emulator, no website.

## Architecture

```
┌─────────────────────────────────────────────────────┐
│  Layer 5: Native UI Host (Rust)                      │
│  Window management, accounts, media                  │
├─────────────────────────────────────────────────────┤
│  Layer 4: Android Services Bridge (Rust)             │
│  Notifications→Toast, Storage→NTFS, Net→WinSock      │
├─────────────────────────────────────────────────────┤
│  Layer 3: Android Framework Shim (Java→DEX)          │
│  ~50-80 classes WhatsApp actually needs              │
├─────────────────────────────────────────────────────┤
│  Layer 2: ART Engine (C++ from AOSP)                 │
│  DEX loader, interpreter, JNI, GC                    │
├─────────────────────────────────────────────────────┤
│  Layer 1: Syscall Translation (C)                    │
│  pthread→Win32, mmap→VirtualAlloc, epoll→IOCP        │
└─────────────────────────────────────────────────────┘
```

## Building

### Prerequisites
- Rust (latest stable)
- MSVC Build Tools (Visual Studio 2022)
- CMake 3.20+
- LLVM/Clang (for ART compilation)
- JDK 17+ (for Android Framework shim)

### Build Steps
```powershell
# 1. Build syscall layer
cd syscall-layer
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release

# 2. Build ART engine
cd ../art-engine
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release

# 3. Build services bridge + native host
cd ../saar-core
cargo build --release
```

## Project Status
Phase 1: Syscall Translation Layer + ART Engine — **In Progress**
