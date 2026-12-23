CXX  ?= g++
ARCH ?= native
CXXFLAGS = -std=c++23 -O3 -march=$(ARCH) -Wall -Wextra -Isrc -MMD -MP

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

PROGRAMS := bin/play$(EXE) bin/match_nets$(EXE) bin/match_old$(EXE) bin/test_net$(EXE) bin/generate$(EXE) bin/bench$(EXE)
PYTHON   := bin/ut3_bot$(LIB)
PACKAGE  := dist/ut3

all: $(PROGRAMS) $(PYTHON)

bin/play$(EXE):       src/tools/main.cpp
bin/match_nets$(EXE): src/tools/match_nets.cpp
bin/match_old$(EXE):  src/tools/match_old.cpp
bin/test_net$(EXE):   src/tools/test_net.cpp
bin/generate$(EXE):   src/training/generate.cpp
bin/bench$(EXE):      src/tools/bench.cpp


$(PROGRAMS): Makefile | bin
	@echo building $@
	@$(CXX) $(CXXFLAGS) $(filter %.cpp,$^) -o $@ $(LIBS)

$(PYTHON): src/python/ut3_c.cpp Makefile | bin
	@echo building $@
	@$(CXX) $(CXXFLAGS) $(SHARED) $(filter %.cpp,$^) -o $@ $(LIBS)

$(PACKAGE)/ut3/ut3_bot_avx512$(LIB): ARCH := x86-64-v4
$(PACKAGE)/ut3/ut3_bot_avx2$(LIB):   ARCH := x86-64-v3

$(PACKAGE)/ut3/ut3_bot_%$(LIB): src/python/ut3_c.cpp Makefile | bin
	@mkdir -p $(dir $@)
	@echo building $@
	@$(CXX) $(CXXFLAGS) -MF bin/package_$*.d $(SHARED) $(filter %.cpp,$^) -o $@ $(LIBS)

$(PACKAGE)/ut3/__init__.py: src/python/ut3.py
	@mkdir -p $(dir $@)
	@cp $< $@

$(PACKAGE)/pyproject.toml: src/python/pyproject.toml
	@mkdir -p $(dir $@)
	@cp $< $@

package: $(PACKAGE)/ut3/ut3_bot_avx512$(LIB) $(PACKAGE)/ut3/ut3_bot_avx2$(LIB) $(PACKAGE)/ut3/__init__.py $(PACKAGE)/pyproject.toml
	@echo package is ready in $(PACKAGE)

bin:
	@mkdir -p bin

clean:
	@rm -f bin/*$(EXE) bin/*$(LIB) bin/*.d
	@rm -rf dist

.PHONY: all clean package

-include $(wildcard bin/*.d)





