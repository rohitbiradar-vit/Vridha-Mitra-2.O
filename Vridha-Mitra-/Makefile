# VridhaMitra Phase 1 C++14 OOP + File Handling Backend Makefile
# Supports Windows MinGW, Linux, and macOS (No MySQL required)

CXX      ?= g++
CXXFLAGS := -std=c++14 -O2 -Wall -Wextra -Ibackend/include

COMMON_SRCS := \
	backend/src/crypto.cpp \
	backend/src/file_manager.cpp \
	backend/src/veteran_manager.cpp \
	backend/src/family_manager.cpp \
	backend/src/auth_manager.cpp \
	backend/src/dashboard_manager.cpp \
	backend/src/token_manager.cpp \
	backend/src/emergency_link_manager.cpp \
	backend/src/dsa/linked_list.cpp \
	backend/src/dsa/queue.cpp \
	backend/src/dsa/stack.cpp \
	backend/src/dsa/tree.cpp \
	backend/src/dsa/graph.cpp \
	backend/src/dsa/algorithms.cpp

HEADERS := \
	backend/include/person.hpp \
	backend/include/veteran.hpp \
	backend/include/family_member.hpp \
	backend/include/admin.hpp \
	backend/include/file_manager.hpp \
	backend/include/veteran_manager.hpp \
	backend/include/family_manager.hpp \
	backend/include/auth_manager.hpp \
	backend/include/dashboard_manager.hpp \
	backend/include/token_manager.hpp \
	backend/include/emergency_link_manager.hpp \
	backend/include/api_routes.hpp \
	backend/include/crypto.hpp \
	backend/include/http_server.hpp \
	backend/include/json.hpp \
	backend/include/platform_sync.hpp \
	backend/include/dsa/algorithms.hpp \
	backend/include/dsa/linked_list.hpp

ifeq ($(OS),Windows_NT)
    TARGET      := vridhamitra_server.exe
    TEST_TARGET := vridhamitra_tests.exe
    SYS_LIBS    := -lws2_32 -ladvapi32
else
    TARGET      := vridhamitra_server
    TEST_TARGET := vridhamitra_tests
    SYS_LIBS    := -pthread
endif

.PHONY: all test run clean

all: $(TARGET)

$(TARGET): backend/src/main.cpp $(COMMON_SRCS) $(HEADERS)
	$(CXX) $(CXXFLAGS) backend/src/main.cpp $(COMMON_SRCS) -o $(TARGET) $(SYS_LIBS)
	@echo Built $(TARGET) successfully (File-Handling OOP Mode, zero MySQL).

$(TEST_TARGET): backend/tests/test_server.cpp $(COMMON_SRCS) $(HEADERS)
	$(CXX) $(CXXFLAGS) backend/tests/test_server.cpp $(COMMON_SRCS) -o $(TEST_TARGET) $(SYS_LIBS)

test: $(TEST_TARGET)
	./$(TEST_TARGET) .

run: $(TARGET)
	./$(TARGET)

clean:
ifeq ($(OS),Windows_NT)
	-cmd /C if exist $(TARGET) del /F /Q $(TARGET)
	-cmd /C if exist $(TEST_TARGET) del /F /Q $(TEST_TARGET)
else
	rm -f $(TARGET) $(TEST_TARGET)
endif
