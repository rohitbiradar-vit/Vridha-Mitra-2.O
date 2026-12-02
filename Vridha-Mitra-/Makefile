# VridhaMitra C++14 Backend Makefile (Windows MinGW 32/64-bit, Linux, macOS)

CXX      ?= g++
CXXFLAGS := -std=c++14 -O2 -Wall -Wextra -Ibackend/include

ifeq ($(OS),Windows_NT)
    TARGET      := vridhamitra_server.exe
    TEST_TARGET := vridhamitra_tests.exe
    TARGET_ARCH := $(strip $(shell $(CXX) -dumpmachine 2>NUL))
    MYSQL_DIR   ?= C:/Program Files/MySQL/MySQL Server 8.0
    SYS_LIBS    := -lws2_32
    RM          = cmd /C del /F /Q
    ifeq ($(findstring 64,$(TARGET_ARCH)),64)
        MYSQL_FLAGS := -I"$(MYSQL_DIR)/include"
        MYSQL_LIB   := -L"$(MYSQL_DIR)/lib" -lmysql
        COPY_DLL    = copy /Y "$(subst /,\,$(MYSQL_DIR)\lib\libmysql.dll)" . >NUL 2>&1 || true
    else
        # 32-bit MinGW (e.g. GCC 6.3.0 mingw32) talking to 64-bit MySQL 8.0 via CLI Bridge
        MYSQL_FLAGS := -DVRIDHAMITRA_MYSQL_CLI
        MYSQL_LIB   :=
        COPY_DLL    = @echo [INFO] Built in 32-bit MinGW MySQL 8.0 CLI Bridge mode.
    endif
else
    TARGET      := vridhamitra_server
    TEST_TARGET := vridhamitra_tests
    UNAME_S     := $(shell uname -s)
    ifeq ($(UNAME_S),Darwin)
        MYSQL_PREFIX ?= $(shell brew --prefix mysql-client 2>/dev/null || echo /opt/homebrew/opt/mysql-client)
        MYSQL_FLAGS  ?= -I$(MYSQL_PREFIX)/include/mysql
        MYSQL_LIB    ?= -L$(MYSQL_PREFIX)/lib -lmysqlclient
    else
        MYSQL_FLAGS  ?= $(shell mysql_config --cflags 2>/dev/null || echo -I/usr/include/mysql)
        MYSQL_LIB    ?= $(shell mysql_config --libs 2>/dev/null || echo -lmysqlclient)
    endif
    SYS_LIBS    := -pthread
    COPY_DLL    = @true
    RM          = rm -f
endif

.PHONY: all test run clean

all: $(TARGET)

$(TARGET): backend/src/main.cpp backend/include/api_routes.hpp backend/include/database.hpp backend/include/http_server.hpp backend/include/json.hpp
	$(CXX) $(CXXFLAGS) $(MYSQL_FLAGS) backend/src/main.cpp -o $(TARGET) $(MYSQL_LIB) $(SYS_LIBS)
	$(COPY_DLL)
	@echo Built $(TARGET) successfully.

$(TEST_TARGET): backend/tests/test_server.cpp backend/include/api_routes.hpp backend/include/database.hpp backend/include/http_server.hpp backend/include/json.hpp
	$(CXX) $(CXXFLAGS) backend/tests/test_server.cpp -o $(TEST_TARGET) $(SYS_LIBS)

test: $(TEST_TARGET)
	./$(TEST_TARGET) .

run: $(TARGET)
	./$(TARGET)

clean:
ifeq ($(OS),Windows_NT)
	-cmd /C if exist $(TARGET) del /F /Q $(TARGET)
	-cmd /C if exist $(TEST_TARGET) del /F /Q $(TEST_TARGET)
else
	$(RM) $(TARGET) $(TEST_TARGET)
endif
