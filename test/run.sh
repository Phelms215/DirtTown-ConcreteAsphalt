#!/bin/bash
# Tries src/mix without the game, and then the rest with a stand-in for the game (test/game). What has not changed is not compiled again; the tests run side by side.
set -e; cd "$(dirname "$0")/.."; B=build-test; mkdir -p $B/game
[ $B/game/concrete_models/figures.toml -nt tools/boards.py ] && [ $B/game/concrete_models/figures.toml -nt tools/models.py ] && [ $B/game/concrete_models/figures.toml -nt tools/machines.py ] && [ $B/game/concrete_models/figures.toml -nt tools/paving.py ] && [ $B/game/concrete_models/figures.toml -nt tools/pumper.py ] && [ $B/game/concrete_models/figures.toml -nt tools/bridge.py ] && [ $B/game/concrete_models/figures.toml -nt tools/road.py ] || python3 tools/models.py $B/game/concrete_models $B/game/items > /dev/null
cat > $B/Makefile <<'M'
F := -std=c++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined -MMD -MP
CORE := $(patsubst src/mix/%.cpp,build-test/%.o,$(wildcard src/mix/*.cpp))
REST := $(patsubst src/%.cpp,build-test/game/%.o,$(wildcard src/*.cpp)) build-test/game/play.o
all: $(patsubst test/%.cpp,build-test/t_%,$(wildcard test/*.cpp)) build-test/t_play
build-test/%.o: src/mix/%.cpp
	g++ $(F) -c $< -o $@
build-test/t_%.o: test/%.cpp
	g++ $(F) -c $< -o $@
build-test/t_%: build-test/t_%.o $(CORE)
	g++ -fsanitize=address,undefined $^ -o $@
build-test/game/%.o: src/%.cpp
	g++ $(F) -Wno-unused-parameter -Itest/game -include windows.h -c $< -o $@
build-test/game/play.o: test/game/play.cpp
	g++ $(F) -Itest/game -include windows.h -c $< -o $@
build-test/t_play: $(REST) $(CORE)
	g++ -fsanitize=address,undefined $^ -o $@
.SECONDARY:
-include $(wildcard build-test/*.d build-test/game/*.d)
M
make -s -j8 -f $B/Makefile
pids=(); for t in test/*.cpp test/game/play.cpp; do n=$(basename "$t" .cpp); $B/t_$n > $B/$n.txt 2>&1 & pids+=($!); done
bad=0; for p in "${pids[@]}"; do wait "$p" || bad=1; done
for t in test/*.cpp test/game/play.cpp; do n=$(basename "$t" .cpp); echo "== $n"; cat $B/$n.txt; done; exit $bad
