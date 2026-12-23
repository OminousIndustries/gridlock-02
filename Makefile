CXX = clang++
CXXFLAGS = -O2 -std=c++17
gridlock-linux: gridlock.cpp linux_graphics.h linux_window.h linux_stats.h
	$(CXX) $(CXXFLAGS) -I.linux-deps/usr/include gridlock.cpp -o $@ -pthread -l:libSDL2-2.0.so.0 -l:libGL.so.1 -l:libcairo.so.2 -ldl
