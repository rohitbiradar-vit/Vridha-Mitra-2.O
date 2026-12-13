cmake_minimum_required(VERSION 3.12)
project(VridhaMitraBackend VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(VRIDHA_COMMON_SRCS
    backend/src/crypto.cpp
    backend/src/file_manager.cpp
    backend/src/veteran_manager.cpp
    backend/src/family_manager.cpp
    backend/src/auth_manager.cpp
    backend/src/dashboard_manager.cpp
    backend/src/token_manager.cpp
    backend/src/emergency_link_manager.cpp
    backend/src/dsa/linked_list.cpp
    backend/src/dsa/queue.cpp
    backend/src/dsa/stack.cpp
    backend/src/dsa/tree.cpp
    backend/src/dsa/graph.cpp
    backend/src/dsa/algorithms.cpp
)

add_executable(vridhamitra_server
    backend/src/main.cpp
    ${VRIDHA_COMMON_SRCS}
)
target_include_directories(vridhamitra_server PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/backend/include")

if(WIN32)
    target_link_libraries(vridhamitra_server PRIVATE ws2_32 advapi32)
    if(MSVC)
        target_compile_options(vridhamitra_server PRIVATE /W4 /EHsc)
    else()
        target_compile_options(vridhamitra_server PRIVATE -Wall -Wextra)
    endif()
else()
    find_package(Threads REQUIRED)
    target_link_libraries(vridhamitra_server PRIVATE Threads::Threads)
    target_compile_options(vridhamitra_server PRIVATE -Wall -Wextra)
endif()

enable_testing()
add_executable(vridhamitra_tests
    backend/tests/test_server.cpp
    ${VRIDHA_COMMON_SRCS}
)
target_include_directories(vridhamitra_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/backend/include")

if(WIN32)
    target_link_libraries(vridhamitra_tests PRIVATE ws2_32 advapi32)
    if(MSVC)
        target_compile_options(vridhamitra_tests PRIVATE /W4 /EHsc)
    else()
        target_compile_options(vridhamitra_tests PRIVATE -Wall -Wextra)
    endif()
else()
    find_package(Threads REQUIRED)
    target_link_libraries(vridhamitra_tests PRIVATE Threads::Threads)
    target_compile_options(vridhamitra_tests PRIVATE -Wall -Wextra)
endif()

add_test(NAME Phase1IntegrationTests COMMAND vridhamitra_tests "${CMAKE_CURRENT_SOURCE_DIR}")
