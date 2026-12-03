# C++20 demos.  🍎 macOS: CXX=clang++ (the default c++), libc++ instead of libstdc++.
CXX      ?= c++
CXXFLAGS ?= -std=c++20 -g -O0 -Wall -Wextra
ASAN      = -std=c++20 -g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer

# turn on bounds checks in the standard library (both names are harmless
# on the other library)
HARDEN    = -D_GLIBCXX_ASSERTIONS -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST

all: modern pitfalls pitfalls_asan pitfalls_hardened

modern: modern.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<
pitfalls: pitfalls.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<
pitfalls_asan: pitfalls.cpp
	$(CXX) $(ASAN) -o $@ $<
pitfalls_hardened: pitfalls.cpp
	$(CXX) $(CXXFLAGS) $(HARDEN) -o $@ $<

clean:
	rm -rf modern pitfalls pitfalls_asan pitfalls_hardened *.dSYM
.PHONY: all clean
