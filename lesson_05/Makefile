CXX = g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wpedantic

TARGET := matrix_tests
SOURCES := matrix.cpp matrix_test.cpp

# Необязательный путь к установленному Google Test.
ifneq ($(strip $(GTEST_PREFIX)),)
GTEST_LIBDIR ?= $(if $(wildcard $(GTEST_PREFIX)/lib64/libgtest*),$(GTEST_PREFIX)/lib64,$(GTEST_PREFIX)/lib)
GTEST_CPPFLAGS := -I"$(GTEST_PREFIX)/include"
GTEST_LDFLAGS := -L"$(GTEST_LIBDIR)" -Wl,-rpath,"$(GTEST_LIBDIR)"
endif

.PHONY: all test clean
.DELETE_ON_ERROR:

all: $(TARGET)

$(TARGET): $(SOURCES) matrix.h Makefile
	$(CXX) $(CPPFLAGS) $(GTEST_CPPFLAGS) $(CXXFLAGS) -pthread $(SOURCES) $(LDFLAGS) $(GTEST_LDFLAGS) -lgtest_main -lgtest $(LDLIBS) -o $@

test: $(TARGET)
	./$(TARGET) $(TEST_ARGS)

clean:
	$(RM) $(TARGET)
