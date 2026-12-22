CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude

TARGET := hospital_care
TEST_TARGET := test_hospital

HEADERS := include/patient.hpp include/supply.hpp include/emergency.hpp include/ambulance.hpp
CORE_SRCS := src/patient.cpp src/supply.cpp src/emergency.cpp src/ambulance.cpp
SRCS := $(CORE_SRCS) src/main.cpp
TEST_SRCS := $(CORE_SRCS) tests/test_hospital.cpp

.PHONY: all test demo clean

all: $(TARGET)

$(TARGET): $(SRCS) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET)

$(TEST_TARGET): $(TEST_SRCS) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(TEST_SRCS) -o $(TEST_TARGET)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

demo: $(TARGET)
	./$(TARGET) --demo

clean:
	rm -f $(TARGET) $(TEST_TARGET)
