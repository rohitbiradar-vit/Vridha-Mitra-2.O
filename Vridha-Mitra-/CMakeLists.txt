cmake_minimum_required(VERSION 3.12)
project(VridhaMitraBackend VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ==============================================================================
# Locate MySQL C Client Library (libmysql / libmysqlclient)
# ==============================================================================
set(MYSQL_DIR "" CACHE PATH "Path to MySQL installation directory (e.g. C:/Program Files/MySQL/MySQL Server 8.0)")

set(MYSQL_SEARCH_INCLUDE_PATHS
    "${MYSQL_DIR}/include"
    "$ENV{MYSQL_DIR}/include"
    "C:/Program Files/MySQL/MySQL Server 8.0/include"
    "C:/Program Files/MySQL/MySQL Server 8.4/include"
    "C:/Program Files/MySQL/MySQL Server 9.0/include"
    "C:/Program Files/MySQL/MySQL Connector C 6.1/include"
    "/usr/include/mysql"
    "/usr/include/mariadb"
    "/usr/local/include/mysql"
    "/opt/homebrew/opt/mysql-client/include/mysql"
    "/usr/local/opt/mysql-client/include/mysql"
)

set(MYSQL_SEARCH_LIB_PATHS
    "${MYSQL_DIR}/lib"
    "$ENV{MYSQL_DIR}/lib"
    "C:/Program Files/MySQL/MySQL Server 8.0/lib"
    "C:/Program Files/MySQL/MySQL Server 8.4/lib"
    "C:/Program Files/MySQL/MySQL Server 9.0/lib"
    "C:/Program Files/MySQL/MySQL Connector C 6.1/lib"
    "/usr/lib/x86_64-linux-gnu"
    "/usr/lib/aarch64-linux-gnu"
    "/usr/lib64/mysql"
    "/usr/lib/mysql"
    "/usr/local/lib"
    "/opt/homebrew/opt/mysql-client/lib"
    "/usr/local/opt/mysql-client/lib"
)

find_path(MYSQL_INCLUDE_DIR
    NAMES mysql.h
    PATHS ${MYSQL_SEARCH_INCLUDE_PATHS}
)

find_library(MYSQL_LIBRARY
    NAMES libmysql mysqlclient mariadb
    PATHS ${MYSQL_SEARCH_LIB_PATHS}
)

set(USE_MYSQL_CLI_BRIDGE OFF)
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    # 32-bit Windows compiler (e.g. MinGW GCC 6.3.0 mingw32) cannot link 64-bit libmysql.lib
    set(USE_MYSQL_CLI_BRIDGE ON)
endif()

if(USE_MYSQL_CLI_BRIDGE)
    message(STATUS "32-bit Windows compiler detected -> building vridhamitra_server with MySQL 8.0 CLI Bridge")
    add_executable(vridhamitra_server backend/src/main.cpp)
    target_include_directories(vridhamitra_server PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/backend/include"
    )
    target_compile_definitions(vridhamitra_server PRIVATE VRIDHAMITRA_MYSQL_CLI)
    target_link_libraries(vridhamitra_server PRIVATE ws2_32)
    if(MSVC)
        target_compile_options(vridhamitra_server PRIVATE /W4 /EHsc)
    else()
        target_compile_options(vridhamitra_server PRIVATE -Wall -Wextra)
    endif()
elseif(MYSQL_INCLUDE_DIR AND MYSQL_LIBRARY)
    message(STATUS "Found MySQL headers : ${MYSQL_INCLUDE_DIR}")
    message(STATUS "Found MySQL library : ${MYSQL_LIBRARY}")

    add_executable(vridhamitra_server backend/src/main.cpp)
    target_include_directories(vridhamitra_server PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/backend/include"
        "${MYSQL_INCLUDE_DIR}"
    )

    if(WIN32)
        target_link_libraries(vridhamitra_server PRIVATE "${MYSQL_LIBRARY}" ws2_32)
        if(MSVC)
            target_compile_options(vridhamitra_server PRIVATE /W4 /EHsc)
        else()
            target_compile_options(vridhamitra_server PRIVATE -Wall -Wextra)
        endif()

        # Copy libmysql.dll next to the executable on Windows
        get_filename_component(MYSQL_LIB_DIR "${MYSQL_LIBRARY}" DIRECTORY)
        if(EXISTS "${MYSQL_LIB_DIR}/libmysql.dll")
            add_custom_command(TARGET vridhamitra_server POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${MYSQL_LIB_DIR}/libmysql.dll"
                    "$<TARGET_FILE_DIR:vridhamitra_server>/libmysql.dll"
                COMMENT "Copying libmysql.dll to output directory"
            )
        endif()
    else()
        find_package(Threads REQUIRED)
        target_link_libraries(vridhamitra_server PRIVATE "${MYSQL_LIBRARY}" Threads::Threads)
        target_compile_options(vridhamitra_server PRIVATE -Wall -Wextra)
    endif()
else()
    message(WARNING
        "MySQL C client library not found (MYSQL_INCLUDE_DIR=${MYSQL_INCLUDE_DIR}, MYSQL_LIBRARY=${MYSQL_LIBRARY}). "
        "Install MySQL Server / libmysqlclient-dev or pass -DMYSQL_DIR=<path>. "
        "Only building unit tests target (vridhamitra_tests)."
    )
endif()

# ==============================================================================
# Integration Tests (Mock DB + Live TCP HTTP Server)
# ==============================================================================
enable_testing()
add_executable(vridhamitra_tests backend/tests/test_server.cpp)
target_include_directories(vridhamitra_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/backend/include")
if(WIN32)
    target_link_libraries(vridhamitra_tests PRIVATE ws2_32)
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

add_test(NAME ApiIntegrationTests COMMAND vridhamitra_tests "${CMAKE_CURRENT_SOURCE_DIR}")
