# Builds the desktop bench simulator from the same core code the ESP32 runs. Then: node run-tests.js
CXXFLAGS ?= -std=c++17 -O1 -Wall -Wextra -Werror
CORE = ../src/core/frame.cpp ../src/core/sequencer.cpp ../src/core/controller.cpp
sim: sim.cpp $(CORE) $(wildcard ../src/core/*.h)
	$(CXX) $(CXXFLAGS) -o $@ sim.cpp $(CORE)
clean:
	rm -f sim
