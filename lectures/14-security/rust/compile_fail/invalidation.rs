// rustc must REJECT this file: error[E0502] cannot borrow `v` as mutable
fn main() {
    let mut v = vec![1, 2, 3];
    let first = &v[0];  // shared borrow
    v.push(4);          // may reallocate -> error[E0502]
    println!("{first}"); // C++ compiles this (pitfalls.cpp 3)
}
