cmake -S . -B build/Debug -DCMAKE_BUILD_TYPE=Debug -G Ninja
cmake --build build/Debug -j$(nproc)
./build/Debug/bin/main $*