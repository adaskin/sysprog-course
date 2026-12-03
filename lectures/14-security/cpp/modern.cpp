// modern.cpp - the same jobs as the C demos, written with modern C++ (C++20).
// build: make   (g++ or clang++ with -std=c++20)
//
//  - std::string        grows by itself: no strcpy overflow
//  - std::unique_ptr    frees exactly once, when it goes out of scope
//  - std::array::at()   bounds-checked access (throws std::out_of_range)
//  - std::span (C++20)  pointer + length together, instead of (int *p, size_t n)
#include <array>
#include <iostream>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

struct User {
    std::string name;      // no fixed-size char[8]
    bool is_admin = false;
};

// span knows its size, so the loop cannot run past the end
int sum(std::span<const int> xs)
{
    int s = 0;
    for (int x : xs)
        s += x;
    return s;
}

int main()
{
    // 1. string instead of char[8] + strcpy
    User u;
    u.name = "AAAAAAAAAAAAAAAAAAAAAAAA";
    std::cout << "name.size() = " << u.name.size()
              << ", is_admin = " << u.is_admin << "\n";

    // 2. unique_ptr: one owner, freed automatically, cannot be copied
    auto p = std::make_unique<User>();
    p->name = "alice";
    // auto q = p;               // ❌ compile error: unique_ptr is not copyable
    auto q = std::move(p);       // ownership moves; p is now nullptr
    std::cout << "p is " << (p ? "set" : "nullptr")
              << ", q->name = " << q->name << "\n";

    // 3. shared_ptr: many owners, freed when the last one goes away
    auto s1 = std::make_shared<User>();
    auto s2 = s1;
    std::cout << "use_count = " << s1.use_count() << "\n";

    // 4. bounds-checked access
    std::array<int, 4> a{1, 2, 3, 4};
    try {
        std::cout << a.at(10) << "\n";
    } catch (const std::out_of_range &e) {
        std::cout << "at(10): out_of_range caught\n";
    }

    // 5. span works with arrays, vectors and C arrays alike
    std::vector<int> v{10, 20, 30};
    int c[] = {1, 1, 1};
    std::cout << "sum(a) = " << sum(a) << ", sum(v) = " << sum(v)
              << ", sum(c) = " << sum(c) << "\n";
    return 0;
}
