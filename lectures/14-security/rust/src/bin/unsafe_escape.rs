// unsafe_escape.rs - Rust is not magic: `unsafe` turns the checks off.
// run: cargo run --bin unsafe_escape
//      cargo +nightly miri run --bin unsafe_escape   (Miri finds the bug)
//
// In `unsafe` you may dereference raw pointers and call C (FFI).
// The rule: keep unsafe blocks tiny, wrap them in a safe API, and write
// a // SAFETY: comment that explains why it is correct.
fn main() {
    let buf = [1u8, 2, 3, 4];
    let p = buf.as_ptr();

    // SAFETY: index 3 is inside buf (len 4)
    let ok = unsafe { *p.add(3) };
    println!("in bounds : {ok}");

    // NOT safe: index 6 is outside buf. Undefined behaviour, exactly as in C.
    // The compiler accepts it because we promised (`unsafe`) it is fine.
    let bad = unsafe { *p.add(6) };
    println!("out of bounds (UB!): {bad}");
}
