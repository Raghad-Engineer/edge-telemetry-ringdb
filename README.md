# edge-telemetry-ringdb

Zero-allocation, lock-free single-producer single-consumer (SPSC) ring buffer in pure C++20 designed for embedded and IoT telemetry pipelines.

## Key Features
- **Zero heap allocations** at runtime using a fixed power-of-two `std::array` storage buffer.
- **Cache-line aligned atomic indices** (`alignas(64)`) with acquire-release memory ordering.
- **Delta encoding** (`int16_t` deltas for temperature and acceleration) to keep frames compact (`16 bytes`).
- **CRC32 frame integrity verification** computed on the producer side and validated on the consumer side.

## Repository Structure
```text
edge-telemetry-ringdb/
├── src/
│   └── main.cpp
├── CMakeLists.txt
├── LICENSE
├── .gitignore
└── README.md
```

## Build & Run

### Using g++
```bash
g++ -std=c++20 -O2 -pthread src/main.cpp -o edge_ringdb
./edge_ringdb
```

### Using CMake
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/edge_ringdb
```

## Sample Output
```text
Verified frames : 100000
Corrupted frames: 0
Dropped frames  : 29
Frame size      : 16 bytes (zero heap allocs)
```

## License
Released under the [MIT License](LICENSE).
