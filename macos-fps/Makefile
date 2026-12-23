# make -j check   syntax only, 3 s: the first thing after an edit
# make -j dev     quick build (-O1) at build/dev; run it with GRIDLOCK_SAVES=/tmp/x to leave the real save alone
# make -j app     builds build/GRIDLOCK '02 FPS.app (-O2)
# make -j tests   builds the programs in tests/
CXX = clang++ -std=c++17 -arch arm64 -mmacosx-version-min=13.0
FW = -framework Cocoa -framework OpenGL -framework CoreText -framework CoreGraphics -framework AudioToolbox -framework Metal -framework MetalFX \
     -framework QuartzCore -framework ImageIO -framework GameController -framework CoreHaptics -lcompression
GAME = gridlock.cpp $(wildcard src/*.h)
SYS = build/gfx_metal.o build/pad.o
TESTS = $(patsubst tests/%.cpp,build/%,$(wildcard tests/*.cpp))
APP = build/GRIDLOCK '02 FPS.app
$(shell mkdir -p build)

app: build/game
	rm -rf "$(APP)"
	mkdir -p "$(APP)/Contents/MacOS" "$(APP)/Contents/Resources"
	cp build/game "$(APP)/Contents/MacOS/gridlock"
	cp Info.plist "$(APP)/Contents/Info.plist"
	cp Gridlock.icns assets/* "$(APP)/Contents/Resources/"
	codesign -s - --force "$(APP)"
	vtool -show-build "$(APP)/Contents/MacOS/gridlock"
dev: build/dev
check:
	$(CXX) -fsyntax-only gridlock.cpp
tests: $(TESTS)
build/game.o: $(GAME)
	$(CXX) -O2 -c gridlock.cpp -o $@
build/dev.o: $(GAME)
	$(CXX) -O1 -c gridlock.cpp -o $@
build/game build/dev: build/%: build/%.o $(SYS)
	$(CXX) $^ -o $@ $(FW)
build/%.o: src/%.mm src/gfx.h src/pad.h
	$(CXX) -O2 -fobjc-arc -c $< -o $@
build/%.o: tests/%.cpp $(GAME)
	$(CXX) -O1 -c $< -o $@
$(TESTS): build/%: build/%.o $(SYS)
	$(CXX) $^ -o $@ $(FW)
.PRECIOUS: build/%.o
.PHONY: tests app dev check
