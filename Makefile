# ERL-HUB - Post-Earthquake Multi-Agency Emergency Relief Logistics Hub (CIC-211)
# Works with GCC / MinGW (mingw32-make or make) and on Linux/macOS.
#   make         build the application (erl-hub / erl-hub.exe)
#   make run     build and start it
#   make test    build and run the three test programs
#   make clean   remove build outputs
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2 -Iinclude
# GCC 8 only: run  make LDLIBS=-lstdc++fs
LDLIBS   ?=

ifeq ($(OS),Windows_NT)
  EXE   := .exe
  RUN   :=
  RM    := del /Q /F
else
  EXE   :=
  RUN   := ./
  RM    := rm -f
endif

LIB_SRC := $(filter-out src/main.cpp,$(wildcard src/*.cpp))
HEADERS := $(wildcard include/*.h)
TARGET  := erl-hub$(EXE)
TESTS   := test_sarthak$(EXE) test_rishi$(EXE) test_dispatch$(EXE)

.PHONY: all run test clean help
all: $(TARGET)

$(TARGET): src/main.cpp $(LIB_SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) src/main.cpp $(LIB_SRC) -o $@ $(LDLIBS)

run: $(TARGET)
	$(RUN)$(TARGET)

# Each test links only the modules it exercises plus (for the last one) everything.
test_sarthak$(EXE): tests/test_sarthak.cpp src/ReliefCargo.cpp src/TransportManifest.cpp src/DispatchRecord.cpp src/Mission.cpp src/DistributionDepot.cpp src/IncidentCommander.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) tests/test_sarthak.cpp src/ReliefCargo.cpp src/TransportManifest.cpp src/DispatchRecord.cpp src/Mission.cpp src/DistributionDepot.cpp src/IncidentCommander.cpp -o $@ $(LDLIBS)

test_rishi$(EXE): tests/test_rishi.cpp src/Mission.cpp src/VehicleComponents.cpp src/ReliefVehicle.cpp src/VehicleTypes.cpp src/VehicleFleet.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) tests/test_rishi.cpp src/Mission.cpp src/VehicleComponents.cpp src/ReliefVehicle.cpp src/VehicleTypes.cpp src/VehicleFleet.cpp -o $@ $(LDLIBS)

test_dispatch$(EXE): tests/test_dispatch.cpp $(LIB_SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) tests/test_dispatch.cpp $(LIB_SRC) -o $@ $(LDLIBS)

test: $(TESTS)
	$(RUN)test_sarthak$(EXE)
	$(RUN)test_rishi$(EXE)
	$(RUN)test_dispatch$(EXE)

clean:
	-$(RM) erl-hub$(EXE) test_sarthak$(EXE) test_rishi$(EXE) test_dispatch$(EXE)

help:
	@echo "make | make run | make test | make clean"
