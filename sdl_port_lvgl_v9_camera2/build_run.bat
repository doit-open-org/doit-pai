cmake -S . -B build\Debug -DCMAKE_BUILD_TYPE=Debug
for /f "tokens=2 delims==" %%i in ('wmic CPU get NumberOfLogicalProcessors /value') do @set MAX_THREADS=%%i
cmake --build build\Debug --config Debug -j%MAX_THREADS%
build\Debug\bin\main.exe