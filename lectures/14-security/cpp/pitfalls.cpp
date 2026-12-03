// pitfalls.cpp - modern C++ still compiles all of these. 😬
// build: make pitfalls_asan && ./pitfalls_asan 1   (or 2, 3, 4)
//
//  1  operator[] is NOT checked      -> catch it with -D_GLIBCXX_ASSERTIONS
//                                       (libstdc++) or, 🍎 on macOS (libc++),
//                                       -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST
//  2  string_view to a dead string   -> stack/heap-use-after-free
//  3  iterator invalidation          -> push_back while holding a reference
//  4  use after move                 -> *p on a moved-from unique_ptr (null)
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

std::string make_name() { return "a name that is longer than SSO buffer"; }

int main(int argc, char *argv[])
{
    int which = argc > 1 ? std::atoi(argv[1]) : 0;

    if (which == 1) {
        std::vector<int> v{1, 2, 3};
        std::cout << "v[10] = " << v[10] << "\n";           // no check!
    } else if (which == 2) {
        std::string_view sv = make_name();   // temporary string dies here
        std::cout << "sv = " << sv << "\n";  // reads freed memory
    } else if (which == 3) {
        std::vector<int> v{1, 2, 3};
        int &first = v[0];
        for (int i = 0; i < 100; i++)
            v.push_back(i);                  // reallocates: `first` dangles
        std::cout << "first = " << first << "\n";
    } else if (which == 4) {
        auto p = std::make_unique<int>(42);
        auto q = std::move(p);
        std::cout << "*p = " << *p << "\n";  // p is nullptr now
    } else {
        std::cout << "usage: " << argv[0] << " 1|2|3|4\n";
    }
    return 0;
}
