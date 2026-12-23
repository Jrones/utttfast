CXX      ?= g++
ARCH     ?= native
CXXFLAGS := -std=c++23 -O3 -march=$(ARCH) -Wall -Wextra -Isrc -MMD -MP

ifeq ($(OS),Windows_NT)
    EXE  := .exe
    LIB  := .dll
    LIBS := -lstdc++exp
    SHARED := -shared -static
else
    EXE  :=
    LIB  := .so
    LIBS :=
    SHARED := -shared -fPIC
endif

PROGRAMS := bin/play$(EXE) bin/match_nets$(EXE) bin/match_old$(EXE) bin/test_net$(EXE) bin/generate$(EXE)
PYTHON   := bin/ut3_bot$(LIB)

all: $(PROGRAMS) $(PYTHON)

bin/play$(EXE):       src/tools/main.cpp
bin/match_nets$(EXE): src/tools/match_nets.cpp
bin/match_old$(EXE):  src/tools/match_old.cpp
bin/test_net$(EXE):   src/tools/test_net.cpp
bin/generate$(EXE):   src/training/generate.cpp

$(PROGRAMS): Makefile | bin
	@echo building $@
	@$(CXX) $(CXXFLAGS) $(filter %.cpp,$^) -o $@ $(LIBS)

$(PYTHON): src/python/ut3_c.cpp Makefile | bin
	@echo building $@
	@$(CXX) $(CXXFLAGS) $(SHARED) $(filter %.cpp,$^) -o $@ $(LIBS)

bin:
	@mkdir -p bin

clean:
	@rm -f bin/*$(EXE) bin/*$(LIB) bin/*.d

.PHONY: all clean

-include $(wildcard bin/*.d)





