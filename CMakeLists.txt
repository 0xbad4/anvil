cmake_minimum_required(VERSION 3.20)

project(Anvil
    VERSION 1.0.0
    DESCRIPTION "Classic BPF assembler"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)

add_library(anvil_headers INTERFACE)
target_include_directories(anvil_headers INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

add_executable(cli src/app/main.cpp)
set_target_properties(cli PROPERTIES
    OUTPUT_NAME anvil-asm
)
target_link_libraries(cli PRIVATE anvil_headers)

target_compile_options(cli PRIVATE
    -O3
    -march=native
    -mtune=native
    -flto
)
target_link_options(cli PRIVATE -flto)

install(TARGETS cli
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

add_custom_target(lib
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/include/anvil"
            "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_INCLUDEDIR}/anvil"
    COMMENT "Installing Anvil headers"
)
