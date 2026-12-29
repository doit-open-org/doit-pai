cmake_minimum_required(VERSION 3.14)
project(run)

# 可执行文件名称
set(EXCUTABLE_NAME main)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED True)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

set(LVGL_VER_NUM 9) # lvgl8还是lvgl9

# 可执行文件输出目录
if("${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_HOME_DIRECTORY}/build/Debug/bin")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
elseif("${CMAKE_BUILD_TYPE}" STREQUAL "Release")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_HOME_DIRECTORY}/build/Release/bin")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
else()
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_HOME_DIRECTORY}/build/bin")
endif()


# 防止windows下编译时，汉字报错的问题
add_compile_options("$<$<C_COMPILER_ID:MSVC>:/utf-8>")
add_compile_options("$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# 如果当前系统安装了mold，使用mold加快链接速度
find_program(MOLD_PATH mold)
message("mold: ${MOLD_PATH}")
if((NOT ${MOLD_PATH} STREQUAL "MOLD_PATH-NOTFOUND") AND NOT CMAKE_CROSSCOMPILING)
    # 当找到的时候，且不是交叉编译时才使用
    add_link_options(-fuse-ld=mold)
endif()

# 使生成compile_commands.json文件，方便clangd识别
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# 复制compile_commands.json文件到build/文件夹下
set(COMPILE_COMMANDS_COPY_PATH ${CMAKE_BINARY_DIR}/compile_commands.json)
set(COMPILE_COMMANDS_COPY_DEST ${CMAKE_HOME_DIRECTORY}/build/)
# compile_commands.json是在配置完成后就生成的
# 但由于cmake没有设置在配置完成后执行的语句，所以只能通过添加目标，在编译完成后再复制
if(NOT CMAKE_C_COMPILER_ID STREQUAL "MSVC" AND NOT ANDROID)
    add_custom_target(
        copy_compile_commands
        WORKING_DIRECTORY ${CMAKE_HOME_DIRECTORY}
        COMMAND ${CMAKE_COMMAND} -E copy ${COMPILE_COMMANDS_COPY_PATH} ${COMPILE_COMMANDS_COPY_DEST}
        COMMENT "Copying compile_commands.json to build/"
    )
else()
    add_custom_target(copy_compile_commands)
endif()
# 如果compile_commands.json已经生成了，就直接复制上一次的，这样可以通过配置两次实现复制
if(EXISTS ${COMPILE_COMMANDS_COPY_PATH})
    file(COPY ${COMPILE_COMMANDS_COPY_PATH} DESTINATION ${COMPILE_COMMANDS_COPY_DEST})
endif()

# 开启SDL库的动态编译或静态编译
set(SDL_SHARED OFF)
set(SDL_STATIC ON)
# 当动态编译和静态编译都开时，优先选择静态编译的SDL3库
if(SDL_STATIC)
    set(SDL3_TARGET_NAME SDL3-static)
elseif(SDL_SHARED)
    set(SDL3_TARGET_NAME SDL3-shared)
endif()

# 先添加SDL子目录
add_subdirectory(component/SDL)

# include(ExternalProject)

# ExternalProject_Add(
#     libjpeg-turbo-build
#     SOURCE_DIR ${CMAKE_SOURCE_DIR}/component/libjpeg-turbo
#     CMAKE_ARGS
#     -DENABLE_STATIC=true -DENABLE_SHARED=false -DCMAKE_INSTALL_PREFIX=${CMAKE_BINARY_DIR}/install
#     INSTALL_DIR ${CMAKE_BINARY_DIR}/install
#     PREFIX ${CMAKE_BINARY_DIR}/component/libjpeg-turbo
# )

# add_library(libjpeg-turbo STATIC IMPORTED)
# set_target_properties(libjpeg-turbo PROPERTIES IMPORTED_LOCATION ${CMAKE_BINARY_DIR}/install/lib64/libturbojpeg.a)

# 不编译lvgl的例程
set(LV_BUILD_SET_CONFIG_OPTS ON CACHE BOOL "Read LVGL options from lv_conf.h" FORCE)
# 不编译thorvg
# set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON)
# lv_conf.h所在目录
include_directories(src/porting/v${LVGL_VER_NUM})
set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/porting/v${LVGL_VER_NUM}/lv_conf.h" CACHE FILEPATH "LVGL configuration" FORCE)
# set(LV_BUILD_CONF_DIR src/porting/v${LVGL_VER_NUM})
# lvgl库
add_subdirectory(component/lvgl)
include_directories(component/lvgl component)

file(GLOB lvgl_port_sources CONFIGURE_DEPENDS src/porting/v${LVGL_VER_NUM}/*.c src/porting/v${LVGL_VER_NUM}/*.cpp)
file(GLOB lvgl_port_headers CONFIGURE_DEPENDS src/porting/v${LVGL_VER_NUM}/*.h src/porting/v${LVGL_VER_NUM}/*.hpp)

file(GLOB_RECURSE app_sources CONFIGURE_DEPENDS src/app/*.c src/app/*.cpp src/emoji/*.c)
file(GLOB_RECURSE app_headers CONFIGURE_DEPENDS src/app/*.h src/app/*.hpp src/emoji/*.c)

file(GLOB common_sources src/*.c src/*.cpp)
file(GLOB common_headers src/*.h src/*.hpp)

if(ANDROID)
    # 如果是安卓，则将项目编译成.so库
    add_library(${EXCUTABLE_NAME} SHARED ${lvgl_port_sources} ${lvgl_port_headers} ${app_sources} ${app_headers} ${common_sources} ${common_headers})
else()
    # 如果不是安卓，则直接编译出可执行文件
    add_executable(${EXCUTABLE_NAME} ${lvgl_port_sources} ${lvgl_port_headers} ${app_sources} ${app_headers} ${common_sources} ${common_headers})
endif()

# 包含目录
target_include_directories(${EXCUTABLE_NAME} PUBLIC component/SDL/include)

# 设置依赖（防止编译顺序问题）
add_dependencies(${EXCUTABLE_NAME} ${SDL3_TARGET_NAME} lvgl)

target_link_libraries(${EXCUTABLE_NAME} ${SDL3_TARGET_NAME} lvgl)

if(NOT WIN32)
    # 只有不是windows系统才需要链接libm
    target_link_libraries(${EXCUTABLE_NAME} m)
endif()

if(WIN32)
    if(MINGW)
        target_link_libraries(${EXCUTABLE_NAME} -mwindows -static)
    endif()
    set_target_properties(${EXCUTABLE_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

# 为SDL添加编译优化选项
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_options(${SDL3_TARGET_NAME} PRIVATE
        $<$<C_COMPILER_ID:GNU>:-O3>
        $<$<C_COMPILER_ID:Clang>:-O3>
        $<$<C_COMPILER_ID:MSVC>:/O2>
    )
endif()
