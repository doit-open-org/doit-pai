cmake -S . -B build\Release -DCMAKE_BUILD_TYPE=Release
for /f "tokens=2 delims==" %%i in ('wmic CPU get NumberOfLogicalProcessors /value') do @set MAX_THREADS=%%i
cmake --build build\Release --config Release -j%MAX_THREADS%
build\Release\bin\main.exe