cmake -S . -B build/Release -DCMAKE_BUILD_TYPE=Release -G Ninja
cmake --build build/Release -j$(nproc)
./build/Release/bin/main $*