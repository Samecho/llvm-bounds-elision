FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends clang-18 llvm-18 llvm-18-dev llvm-18-tools cmake ninja-build g++ python3 && rm -rf /var/lib/apt/lists/*
WORKDIR /work
