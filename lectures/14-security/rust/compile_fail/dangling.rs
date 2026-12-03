// rustc must REJECT this file: error[E0597] `s` does not live long enough
fn main() {
    let r: &String;
    {
        let s = String::from("temporary");
        r = &s;
    }                 // s is freed here
    println!("{r}");  // C++ string_view would compile this (pitfalls.cpp 2)
}
